"""Run one host binary with disposable PFEM, catalog and read-only ROM fixtures."""
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile

from pocketforge.catalog import compile_catalog
from pocketforge.emulator import EmulatorError, read_map


def generate(root, child, saver=None):
    emu = root / "emu"
    roms = root / "roms"
    emu.mkdir()
    roms.mkdir()
    (root / "store").mkdir()
    shutil.copy2(child, emu / "fake")
    (emu / "core.bin").write_bytes(b"synthetic core")
    games = []
    for title, path in [("First", """- '";$ test.zip"""), ("Second", "second.zip")]:
        games.append(dict(system="arcade", title=title, path=path))
        (roms / path).write_bytes(b"synthetic ROM\n")
        (roms / path).chmod(0o444)
    for system, path in [("atari", "third.a26"), ("gba", "fourth.gba")]:
        games.append(dict(system=system, title=system, path=path))
        (roms / path).write_bytes(b"synthetic ROM\n")
        (roms / path).chmod(0o444)
    games.append(dict(system="snes", title="龍の峠", path="SFC/龍の峠 (China) (Zh).sfc"))
    (root / "games.pfc").write_bytes(compile_catalog(games))
    (root / "replaced.pfc").write_bytes(compile_catalog(games[1:]))
    (root / "valid.pfem").write_text("PFEM 1\narcade\tfake\t\trecord\t{rom}\n")
    (root / "valid.pfer").write_text(
        "PFER 1" + chr(10) + "arcade" + chr(9) + "arcade" + chr(9) + "host" + chr(9)
        + "configured" + chr(9) + "0" + chr(9) + "display,input,audio" + chr(9) + "128"
        + chr(9) + "*" + chr(10)
    )
    (root / "invalid.pfer").write_text("PFER 1\nbroken\n")
    (root / "stock.pfer").write_text(
        "PFER 1" + chr(10) + "arcade" + chr(9) + "arcade-stock" + chr(9) + "host" + chr(9)
        + "stock" + chr(9) + "0" + chr(9) + "display" + chr(9) + "0" + chr(9) + "*" + chr(10)
    )
    (root / "missing.pfer").write_text("PFER 1" + chr(10))
    if saver:
        # Q30 desktop slice: a synthetic emulator that writes into PF_SAVE_DIR.
        shutil.copy2(saver, emu / "saver")
        (root / "saves").mkdir()
        (root / "saving.pfem").write_text("PFEM 1\narcade\tsaver\t\tsave\t{rom}\n")
    # Q31: rows whose executable or core is absent; Details Play explains the block.
    (root / "absent-exe.pfem").write_text("PFEM 1\narcade\tabsent\t\trecord\t{rom}\n")
    (root / "absent-core.pfem").write_text("PFEM 1\narcade\tfake\tabsent.core\t{core}\t{rom}\n")
    (root / "failing.pfem").write_text("PFEM 1\narcade\tfake\t\t1\t{rom}\n")
    (root / "waiting.pfem").write_text("PFEM 1\narcade\tfake\t\tsleep\t{rom}\n")
    (root / "invalid.pfem").write_text("PFEM 1\nnes\tfake\t\t{rom}\nbroken\n")
    # Two rows leave room to exercise the exact file limit with legal literal arguments.
    prefix = b"PFEM 1\nnes\tfake\t\t{rom}" + (b"\t" + b"x" * 250) * 12
    prefix += b"\narcade\tfake\t\t{rom}" + (b"\t" + b"x" * 250) * 4 + b"\t"
    full = prefix + b"x" * (4095 - len(prefix)) + b"\n"
    assert len(full) == 4096
    (root / "full.pfem").write_bytes(full)
    (root / "over.pfem").write_bytes(full + b"x")
    versions = {
        "future": b"PFEM 2\n" + b"x" * 4096,
        "malformed": b"PFEM 01\n" + b"x" * 4096,
        "nonheader": b"x" * 5000,
        "long": b"\xef\xbb\xbfPFEM " + b"9" * 4100 + b"\r\n",
        "unterminated": b"PFEM " + b"9" * 4100,
        "split-cr": b"PFEM " + b"9" * 4091 + b"\r\n",
        "bad-cr": b"PFEM " + b"9" * 4091 + b"\r9\n",
    }
    for name, data in versions.items():
        (root / f"{name}.pfem").write_bytes(data)

    os.mkfifo(root / "fifo.pfem")
    (root / "directory.pfem").mkdir()
    expected = {
        "valid": "OK", "waiting": "OK", "full": "OK", "over": "LIMIT",
        "invalid": "CORRUPT", "missing": "IO", "future": "UNSUPPORTED",
        "malformed": "CORRUPT", "long": "UNSUPPORTED", "unterminated": "CORRUPT",
        "split-cr": "UNSUPPORTED", "bad-cr": "CORRUPT", "nonheader": "CORRUPT",
        "fifo": "IO", "directory": "IO",
    }
    with (root / "map-statuses").open("w") as vectors:
        for stem, status in expected.items():
            name = f"{stem}.pfem"
            if stem == "fifo":
                signal.alarm(3)
            try:
                read_map(root / name)
                observed = "OK"
            except EmulatorError as exc:
                observed = exc.status.name
            finally:
                signal.alarm(0)
            assert observed == status, (name, observed, status)
            vectors.write(f"{name} {observed}\n")


def main():
    binary, child = map(Path, sys.argv[1:3])
    saver = Path(sys.argv[3]) if len(sys.argv) > 3 else None
    with tempfile.TemporaryDirectory(dir="build") as tmp:
        root = Path(tmp).resolve()
        generate(root, child, saver)
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", PF_DESKTOP_TRACE=str(root / "trace"))
        result = subprocess.run([binary.resolve(), root], env=env, check=True, text=True,
                                capture_output=True)
        if "desktop-play-trace" in binary.name:
            assert "Emulator metadata CORRUPT (invalid.pfer)" + chr(10) in result.stderr
            assert "Emulator metadata MISSING_METADATA (missing.pfer)" + chr(10) in result.stderr
        print(result.stdout, end="")


if __name__ == "__main__":
    main()
