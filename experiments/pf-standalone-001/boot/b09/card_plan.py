"""B09 SanDisk preflight. Only fixed-sector reads on the card. No apply mode."""
import hashlib
import json
import os
from pathlib import Path
import plistlib
import re
import struct
import subprocess
import sys
import tempfile

import preflight

LAB = preflight.LAB
SIZE = 31914983424
ORIGINAL = 15728640000
XML = "cubegm/cores/filelist.xml"
CSV = "FC/filelist.csv"
NES = "FC/PocketForge.nes"
CORE = "cubegm/cores/libemu_pocketforge.so"
CONFIG = "cubegm/cores/config.xml"
DT = "cubegm/dtb.bin"
LIBC = "cubegm/lib/libc.so.6"
STOCK = {CONFIG: preflight.CONFIG, XML: preflight.LIST,
         CSV: "04ee303729cc3b3b7fdf79820077b08c20250a0be9436e189a4c947698def365",
         DT: "1fe3c74f776ec2991cde0c13b041ab92cf04f744b33eb1fad2de9f32f66bf543"}
KNOWN = {
    CORE: "dea7604eb979c2a1d9422f94324db31de14743aab5de054f9ca9744262913c31",
    NES: "1f3040b36605020b6140ab90ee770341d8ca61ef55e977e0a113a86e07a7b6b8",
    XML: "e804e24fd9602fb36560b132382a27e8c6c0f7210ce5659f655abbfbb4083ef2",
}
ROW = b"PocketForge.nes,PocketForge,FC"
ENTRY = b'<file name="FC/PocketForge.nes" core="libemu_pocketforge.so" />'


def check(ok, why):
    if not ok:
        raise ValueError(why)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def identify(disk):
    check(re.fullmatch(r"disk[0-9]+", disk), "use a whole disk identifier")

    def query(*args):
        return plistlib.loads(subprocess.check_output(["/usr/sbin/diskutil", *args]))

    ext = query("list", "-plist", "external", "physical")
    check(ext.get("WholeDisks") == [disk], "expected exactly one external physical disk")
    items = ext.get("AllDisksAndPartitions", [])
    check(len(items) == 1 and items[0].get("DeviceIdentifier") == disk,
          "external disk listing does not match " + disk)
    info = query("info", "-plist", disk)
    # WholeDisks and the top-level entry establish whole-disk identity.
    # Some info plists omit Whole. Reject any contradictory optional flags.
    check(info.get("DeviceIdentifier") == disk, "disk identifier changed")
    for key in ("Whole", "WholeDisk"):
        if key in info:
            check(info[key] is True, "not a whole disk according to " + key)
    for key in ("ParentWholeDisk", "PartOfWhole"):
        if key in info:
            check(info[key] == disk, "unexpected " + key)
    check(info.get("Internal") is False, "expected Internal=false")
    check(info.get("RemovableMedia", info.get("Removable")) is True,
          "expected RemovableMedia or Removable=true")
    check(info.get("BusProtocol") == "USB", "expected USB BusProtocol")
    check(info.get("DeviceBlockSize") == 512, "expected DeviceBlockSize=512")
    check(info.get("TotalSize", info.get("Size")) == SIZE, "unexpected SanDisk byte capacity")
    check(not items[0].get("Partitions") and not items[0].get("MountPoint")
          and not info.get("MountPoint") and not info.get("Mounted"),
          "unexpected partitions or mounted disk")
    return disk, SIZE, info.get("MediaName", "")


def card_reader(disk):
    check(re.fullmatch(r"disk[0-9]+", disk), "invalid identifier")
    calls = 0

    def read(lba, count):
        nonlocal calls
        calls += 1
        check(calls <= 512 and 0 <= lba and 0 < count <= 32768 and
              (lba + count) * 512 <= ORIGINAL, "read outside lab bounds")
        # Only dd is privileged. No output file argument, mount, shell or user command.
        cmd = ["/usr/bin/sudo", "-n", "/bin/dd", "if=/dev/r" + disk, "bs=512",
               "skip=" + str(lba), "count=" + str(count)]
        result = subprocess.run(cmd, capture_output=True)
        check(result.returncode == 0 and len(result.stdout) == count * 512,
              "short read or sudo denied: " + result.stderr.decode(errors="replace")[:200])
        return result.stdout
    return read


def local_reader(f):
    def read(lba, count):
        f.seek(lba * 512)
        data = f.read(count * 512)
        check(len(data) == count * 512, "short local read")
        return data
    return read


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def partition(mbr):
    if mbr[-2:] != b"\x55\xaa":
        for key in (bytes.fromhex("efbeadde"), bytes.fromhex("deadbeef")):
            plain = bytes(b ^ key[i % 4] for i, b in enumerate(mbr))
            if plain[-2:] == b"\x55\xaa":
                mbr = plain
                break
    check(mbr[-2:] == b"\x55\xaa" and mbr[450] in (11, 12), "unexpected factory MBR")
    start, count = struct.unpack_from("<II", mbr, 454)
    check(start == 2048 and count > 0 and (start + count)*512 <= ORIGINAL,
          "unexpected factory partition bounds")
    return start, count


class Fat:
    """Narrow read-only FAT32 reader. Never uses card names for host writes."""
    def __init__(self, read, start, count):
        self.read = read
        boot = read(start, 1)
        self.spc = boot[13]
        reserved, copies, length = u16(boot, 14), boot[16], u32(boot, 36)
        sectors = u32(boot, 32)
        check(boot[-2:] == b"\x55\xaa" and u16(boot, 11) == 512
              and self.spc in (1, 2, 4, 8, 16, 32, 64, 128)
              and 0 < sectors <= count and reserved and copies in (1, 2)
              and u16(boot, 17) == 0 and u16(boot, 22) == 0
              and 0 < length <= 32768 and not u16(boot, 40) & 128, "unexpected FAT32 BPB")
        self.base = start + reserved + copies * length
        self.limit = (start + sectors - self.base) // self.spc + 2
        check(2 < self.limit <= length * 128, "FAT outside partition")
        self.fat = read(start + reserved, length)
        self.other = read(start + reserved + length, length) if copies == 2 else self.fat
        self.root = u32(boot, 44)
        self.dirs = {}

    def chain(self, cluster, size=None):
        blocks, seen = [], set()
        while cluster < 0x0ffffff8:
            check(2 <= cluster < self.limit and cluster not in seen, "broken FAT chain")
            seen.add(cluster)
            check(len(seen)*self.spc <= 32768, "oversize file or directory")
            lba = self.base + (cluster-2)*self.spc
            if blocks and blocks[-1][0] + blocks[-1][1] == lba:
                blocks[-1][1] += self.spc
            else:
                blocks.append([lba, self.spc])
            offset = cluster * 4
            cluster = u32(self.fat, offset) & 0x0fffffff
            check(cluster == u32(self.other, offset) & 0x0fffffff, "FAT copies disagree")
        check(blocks and (size is None or
              (len(seen)-1)*self.spc*512 < size <= len(seen)*self.spc*512), "invalid chain length")
        return b"".join(self.read(*block) for block in blocks)[:size]

    def directory(self, cluster):
        if cluster in self.dirs:
            return self.dirs[cluster]
        buf = self.chain(cluster)
        items, long_name = {}, []
        for offset in range(0, len(buf), 32):
            e = buf[offset:offset+32]
            if e[0] == 0:
                break
            if e[0] == 229:
                long_name.clear()
                continue
            if e[11] == 15:
                long_name.append(e)
                continue
            short = e[:8].rstrip() + (b"." + e[8:11].rstrip() if e[8:11].strip() else b"")
            names = [short.decode("ascii", "replace")]
            if long_name:
                checksum = 0
                for b in e[:11]:
                    checksum = (((checksum & 1) << 7) + (checksum >> 1) + b) & 255
                parts = []
                for i, piece in enumerate(reversed(long_name), 1):
                    check(i <= 20 and piece[0] == (i | (64 if i == len(long_name) else 0))
                          and piece[13] == checksum, "malformed FAT long name")
                    parts.append(piece[1:11] + piece[14:26] + piece[28:32])
                names.append(b"".join(parts).decode("utf-16le", "replace").split("\0")[0])
                long_name.clear()
            if e[11] & 8:
                continue
            for name in set(n.casefold() for n in names if n.isascii()):
                items.setdefault(name, []).append(e)
        self.dirs[cluster] = items
        return items

    def file(self, path, absent=False):
        cluster = self.root
        parts = path.split("/")
        for i, name in enumerate(parts):
            entries = self.directory(cluster).get(name.casefold(), [])
            last = i == len(parts)-1
            if absent and last:
                check(not entries, "existing destination " + path)
                return
            check(len(entries) == 1, "missing or ambiguous " + path)
            e = entries[0]
            check(bool(e[11] & 16) != last, "wrong entry type " + path)
            cluster = u16(e, 20) << 16 | u16(e, 26)
        return self.chain(cluster, u32(e, 28))


def inventory(source, card):
    mbr = source(0, 1)
    check(card(0, 1) == mbr, "sector 0 differs from original.img")
    start, count = partition(mbr)
    check(card(start, 1) == source(start, 1), "FAT boot sector differs from original.img")
    print("[PASS] factory MBR and FAT boot sector", start, count, flush=True)
    ref, live = Fat(source, start, count), Fat(card, start, count)
    before = {}
    for path in (CONFIG, DT, LIBC, XML, CSV):
        data = live.file(path)
        check(data == ref.file(path), "differs from original.img: " + path)
        if path in STOCK:
            check(sha(data) == STOCK[path], "stock digest mismatch " + path)
        print("[PASS]", path, sha(data), flush=True)
        if path in (XML, CSV):
            check(b"pocketforge" not in data.lower(), "existing catalog entry")
            before[path] = data
    for path in (CORE, NES):
        live.file(path, absent=True)
    return before


def proposals(original, addition):
    # Preserve vendor bytes, including encodings and line endings.
    for sep in (b"\r\n", b"\n"):
        yield addition + sep + original
        if addition == ENTRY:
            at = original.find(b"<file ")
            if at >= 0:
                yield original[:at] + addition + sep + original[at:]
        for pad in (b"", b"\t", b"  ", b"    ", b"        "):
            for gap in (b"", sep):
                for tail in (sep, b""):
                    yield original + gap + pad + addition + tail
            close = original.rfind(b"</")
            if close >= 0:
                yield original[:close] + pad + addition + sep + original[close:]


def archived_file(historical, path):
    if historical.is_file() and not historical.is_symlink():
        with historical.open("rb") as f:
            read = local_reader(f)
            mbr = read(0, 1)
            if mbr[-2:] == b"\x55\xaa" and mbr[450] in (11, 12):
                start, count = struct.unpack_from("<II", mbr, 454)
                check(start and count and (start+count)*512 <= os.fstat(f.fileno()).st_size,
                      "unexpected backup layout")
                data = Fat(read, start, count).file(path)
                if sha(data) == KNOWN[path]:
                    return data
    return None


def fixture(folders, historical):
    for folder in folders:
        if not folder.is_dir() or folder.is_symlink():
            continue
        for root, dirs, names in os.walk(folder):
            dirs[:] = [d for d in dirs if not d.startswith(".") and d != "node_modules"]
            for name in names:
                path = Path(root) / name
                if path.is_symlink() or not path.is_file() or path.stat().st_size != 16400:
                    continue
                data = path.read_bytes()
                if sha(data) == KNOWN[NES]:
                    return data
    # Recovery source is an existing local backup, never the retained physical card.
    data = archived_file(historical, NES)
    if data:
        return data
    raise ValueError("verified synthetic PocketForge.nes not located in local lab")


def extended_xml(old):
    extended = None
    addition = ENTRY
    for candidate in proposals(old, addition):
        if sha(candidate) == KNOWN[XML]:
            extended = candidate
            break
    if extended is None:
        # The historical local bundle may have used a different whitespace style.
        for folder in (LAB / "staging/pf000-hardware-v1", LAB / "staging/pf000-baseline-v1"):
            if not folder.is_dir() or folder.is_symlink():
                continue
            for item in folder.rglob("*"):
                if (item.is_file() and not item.is_symlink() and
                        len(old) < item.stat().st_size <= len(old) + 256):
                    data = item.read_bytes()
                    if sha(data) == KNOWN[XML]:
                        extended = data
                        break
    if extended is None:
        data = archived_file(LAB / "bliksem2-pre-standalone.img", XML)
        if data:
            extended = data
    check(extended is not None, "cannot reproduce historical " + XML + " from this baseline")
    if addition not in extended:
        addition = ENTRY.replace(b" />", b"/>")
    check(extended.count(addition) == 1, "unexpected insertion " + XML)
    left, right = extended.split(addition)
    check(old.startswith(left.rstrip()) and old[len(left.rstrip()):].lstrip() == right.lstrip(),
          "unrelated catalog edits " + XML)
    return extended


def extended_csv(old):
    # The R1 post-edit digest belongs to a different experiment. Pin the
    # actual factory input and derive exactly one reversible row from it.
    check(sha(old) == STOCK[CSV], "unverified factory FC CSV")
    check(old and b"pocketforge" not in old.lower() and b"\0" not in old,
          "empty, duplicate or unsupported FC catalog")
    endings = re.findall(rb"\r\n|\n|\r", old)
    sep = endings[-1] if endings else b"\r\n"
    suffix = ROW + sep if old.endswith(sep) else sep + ROW
    return old + suffix


def verify_csv(old, new):
    check(sha(old) == STOCK[CSV] and new.startswith(old), "FC catalog prefix changed")
    check(new.count(ROW) == 1 and new.splitlines() == old.splitlines() + [ROW]
          and new == extended_csv(old), "expected exactly one new FC row")


def prepare(before, core, nes):
    check(sha(core) == KNOWN[CORE] and sha(nes) == KNOWN[NES], "candidate or fixture mismatch")
    after = {CORE: core, NES: nes, XML: extended_xml(before[XML]), CSV: extended_csv(before[CSV])}
    verify_csv(before[CSV], after[CSV])
    return after


def stage(base, disk, before, after):
    run = Path(tempfile.mkdtemp(prefix="b09-plan.", dir=base))
    manifest = {"disk_at_inspection": disk, "scope": "local files only", "files": {}}
    for path, data in after.items():
        old = before.get(path)
        entry = {"before": sha(old) if old is not None else None, "after": sha(data)}
        manifest["files"][path] = entry
        for group, content in (("after", data), ("before", old)):
            if content is None:
                continue
            dst = run / group / path
            dst.parent.mkdir(parents=True, exist_ok=True)
            with dst.open("xb") as f:
                f.write(content)
            check(dst.read_bytes() == content, "private backup verification failed")
        print("REPLACE" if old is not None else "ADD", path, entry["after"])
    verify_csv((run / "before" / CSV).read_bytes(), (run / "after" / CSV).read_bytes())
    print("[PASS] FC catalog unchanged prefix / one new row")
    (run / "plan.json").write_text(json.dumps(manifest, indent=2) + "\n")
    # Exercise forward and reverse changes only on a fresh private host directory.
    with tempfile.TemporaryDirectory(dir=run) as tmp:
        for path in after:
            local = Path(tmp) / path
            local.parent.mkdir(parents=True, exist_ok=True)
            if path in before:
                local.write_bytes(before[path])
            local.write_bytes((run / "after" / path).read_bytes())
            check(local.read_bytes() == after[path], "forward simulation failed")
            if path in before:
                local.write_bytes((run / "before" / path).read_bytes())
                check(local.read_bytes() == before[path], "rollback simulation failed")
            else:
                local.unlink()
                check(not local.exists(), "addition rollback failed")
    print("PRIVATE PLAN", run)
    print("[PASS] B09 FILE PLAN + LOCAL ROLLBACK / NO CARD WRITES")


def main():
    check(sys.platform == "darwin" and os.geteuid() != 0 and len(sys.argv) == 2,
          "run as normal macOS user with one disk identifier")
    disk = sys.argv[1]
    ident = identify(disk)
    print("[PASS] external USB", ident, flush=True)
    core = (preflight.HERE / "build" / Path(CORE).name).read_bytes()
    check(sha(core) == KNOWN[CORE], "not the B09 CI candidate")
    image = LAB / "original.img"
    check(image.is_file() and not image.is_symlink() and image.stat().st_size == ORIGINAL,
          "expected factory backup")
    subprocess.run(["/usr/bin/sudo", "-v"], check=True)
    check(identify(disk) == ident, "disk changed")
    with image.open("rb") as f:
        before = inventory(local_reader(f), card_reader(disk))
    check(identify(disk) == ident, "disk changed")
    nes = fixture([LAB / "staging/pf000-hardware-v1", LAB / "staging", LAB / "reverse-engineering"],
                  LAB / "bliksem2-pre-standalone.img")
    print("[PASS] verified synthetic NES", sha(nes))
    after = prepare(before, core, nes)
    stage(LAB / "staging", disk, before, after)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
