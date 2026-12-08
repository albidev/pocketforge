"""Feed synthetic GNU readelf records through the same filter as the cross gate."""
from pathlib import Path
import os
import re
import subprocess
import unittest


CHECKER = Path(__file__).resolve().parents[1] / "toolchain" / "pf000-abi.awk"
CAPTURE = Path(__file__).parent / "fixtures" / "pf000" / "mipsel.readelf"
NAMES = """
api_version set_environment set_video_refresh set_audio_sample set_audio_sample_batch
set_input_poll set_input_state init deinit get_system_info get_system_av_info
set_controller_port_device reset run serialize_size serialize unserialize cheat_reset cheat_set
load_game load_game_special unload_game get_region get_memory_data get_memory_size
""".split()


def report():
    symbols = [f"{i}: 00001234 24 FUNC GLOBAL DEFAULT 7 retro_{name}"
               for i, name in enumerate(NAMES, start=1)]
    return "\n".join([
        "Class: ELF32", "Data: 2's complement, little endian", "Type: DYN (Shared object file)",
        "Machine: MIPS R3000", "Flags: 0x50001007, noreorder, pic, cpic, o32, mips32",
        "Dynamic section at offset 0x100 contains 5 entries:",
        "0x00000001 (NEEDED) Shared library: [libc.so.6]",
        "0x00000001 (NEEDED) Shared library: [libm.so.6]",
        "0x6ffffffe (VERNEED) 0x1234",
        "0x6fffffff (VERNEEDNUM) 2",
        "0x00000000 (NULL) 0x0",
        "Symbol table '.dynsym' contains 28 entries:",
        "0: 00000000 0 NOTYPE LOCAL DEFAULT UND", *symbols,
        "26: 00000000 0 FUNC GLOBAL DEFAULT UND malloc@GLIBC_2.0 (2)",
        "27: 00000000 0 FUNC GLOBAL DEFAULT UND sin@GLIBC_2.2 (3)",
        "Version needs section '.gnu.version_r' contains 2 entries:",
        "000000: Version: 1 File: libc.so.6 Cnt: 1",
        "0x0010: Name: GLIBC_2.0 Flags: none Version: 2",
        "0x0020: Version: 1 File: libm.so.6 Cnt: 1",
        "0x0030: Name: GLIBC_2.2 Flags: none Version: 3",
        "Hex dump of section '.MIPS.abiflags':",
        "  0x00000138 00002001 01010001 00000000 00000000 .. .............",
        "  0x00000148 01000000 00000000                   ........",
    ]) + "\n"


def version_report(tag):
    # Both synthetic LLVM captures share the ABI and all but the last raw string dump row.
    template = CAPTURE.with_name(f"version-{tag}.readelf.in").read_text()
    prefix = CAPTURE.with_name("version-dump-prefix.txt").read_text()
    return template.format(dump_prefix=prefix)


class ElfGate(unittest.TestCase):
    def check_report(self, data, ok, reason, options=("-v", "require_dynstr=0")):
        result = subprocess.run(["awk", *options, "-f", str(CHECKER)], input=data,
                                env={**os.environ, "LC_ALL": "C"}, encoding="utf-8",
                                errors="surrogateescape", capture_output=True, check=False)
        self.assertEqual(result.returncode, 0 if ok else 1, result.stdout + result.stderr)
        self.assertIn(reason, result.stdout + result.stderr)
        return result.stdout.splitlines()

    def test_captured_tables(self):
        data = CAPTURE.read_text()
        self.check_report(data, True, "exports=25 DT_NEEDED=none")
        for pattern, reason in [
            (r"^.*\(NULL\).*$", "dynamic"),
            (r"^.*\(STRTAB\).*$", "dynamic"),
            (r"^ +0:.*$", "symbol"),
            (r"^ +1:.*$", "symbol"),
        ]:
            with self.subTest(pattern=pattern):
                truncated, removed = re.subn(pattern + r"\n", "", data, flags=re.MULTILINE)
                self.assertEqual(removed, 1)
                self.check_report(truncated, False, reason)
        for old, new, reason in [
            ("(NULL)", "(DEBUG)", "dynamic"),
            ("    0: 00000000", "    1: 00000000", "symbol"),
            ("14 entries:", "13 entries:", "dynamic"),
            ("26 entries:", "27 entries:", "symbol"),
        ]:
            with self.subTest(new=new):
                self.check_report(data.replace(old, new), False, reason)

    def test_llvm_version_sections(self):
        options = ("-v", "require_dynstr=1")
        data = version_report("2.2")
        needs_only = re.sub(r"^Version symbols section.*?(?=^Version needs section)",
                            "", data, flags=re.MULTILINE | re.DOTALL)
        for sample in (data, needs_only):
            with self.subTest(section="symbols" if sample == data else "needs"):
                self.check_report(sample, True, "version needs=GLIBC_2.2 ", options)
        self.check_report(version_report("2.19"), False, "version need GLIBC_2.19", options)

    def test_version_records(self):
        data = report()
        first = "000000: Version: 1 File: libc.so.6 Cnt: 1"
        second = "0x0020: Version: 1 File: libm.so.6 Cnt: 1"
        first_name = "0x0010: Name: GLIBC_2.0 Flags: none Version: 2\n"
        for malformed in (
            data.replace("(VERNEEDNUM) 2", "(VERNEEDNUM) 3"),
            data.replace("contains 2 entries:", "contains 1 entry:"),
            data.replace(first + "\n", "").replace(first_name, ""),
            data.replace(second, ""),
            data.replace(first, first[:-1] + "2").replace(second, second[:-1] + "0"),
            data.replace("(VERNEEDNUM)", "(DEBUG)"),
            data.replace("(VERNEED)", "(DEBUG)"),
        ):
            with self.subTest(malformed=malformed):
                self.check_report(malformed, False, "version needs")

    def test_partial_rows(self):
        for old, new, reason in [
            ("UND malloc@GLIBC_2.0 (2)", "UND", "symbol"),
            ("UND sin@GLIBC_2.2 (3)", "UND", "symbol"),
            ("Flags: none Version: 2", "Flags: Version: 2", "version needs"),
            ("Flags: none Version: 3", "Flags: Version: 3", "version needs"),
        ]:
            with self.subTest(old=old):
                self.check_report(report().replace(old, new), False, reason)

    def test_complete_versions(self):
        for tag, symbol, index in (("2.0", "malloc", 2), ("2.2", "sin", 3)):
            for suffix in (" ", "  ", "\t", " suffix"):
                for location in ("import", "version need"):
                    with self.subTest(tag=tag, suffix=suffix, location=location):
                        name = "GLIBC_" + tag
                        entry = f"{symbol}@{name}" if location == "import" else name
                        marker = entry + f" ({index})" if location == "import" else "Name: " + name
                        data = report().replace(marker, marker.replace(name, name + suffix))
                        self.check_report(data, False, location + " " + entry + suffix)

    def test_llvm_trailing_space(self):
        data = version_report("2.2")
        data = data.replace("531 (bytes)", "532 (bytes)")
        data = data.replace(f'{"2e3200":35} .2.', f'{"2e322000":35} .2 .')
        data = data.replace("GLIBC_2.2", "GLIBC_2.2 ")
        options = ("-v", "require_dynstr=1")
        lines = self.check_report(data, False, "version need GLIBC_2.2 ", options)
        self.assertIn("PF-000 ABI rejected: import pf_probe_version@GLIBC_2.2 ", lines)

    def test_allowed(self):
        self.check_report(report(), True, "exports=25")
        self.check_report(report(), True, "sin@GLIBC_2.2")

    def test_complete_needed_name(self):
        data = CAPTURE.with_name("review-with-dep.readelf").read_text()
        self.check_report(data, False, "DT_NEEDED extra libm.so.6")

    def test_multiline_needed(self):
        data = CAPTURE.with_name("review-multiline.readelf").read_text()
        lines = self.check_report(data, False, "extra]")
        self.assertEqual(lines, ["PF-000 ABI rejected: dynamic line 24: extra]"])

    def test_multiline_export(self):
        data = CAPTURE.with_name("review-export-multiline.readelf").read_text()
        lines = self.check_report(data, False, "suffix")
        self.assertEqual(lines, ["PF-000 ABI rejected: symbols line 57: suffix"])

    def test_table_line_boundaries(self):
        data = CAPTURE.with_name("review-clean.readelf").read_text()
        self.check_report(data, True, "exports=25 DT_NEEDED=none")
        for marker in ("(SYMTAB)            0x168", "(SYMENT)            16 (bytes)",
                       "retro_api_version", "retro_set_environment", "retro_get_memory_size"):
            for separator in ("\n", "\n\n"):
                with self.subTest(marker=marker, separator=separator):
                    self.assertEqual(data.count(marker), 1)
                    broken = data.replace(marker, marker + separator + "extra]")
                    self.check_report(broken, False, "extra]")

    def test_locale_refusal(self):
        for tag in ("2.2", "2.19"):
            with self.subTest(tag=tag):
                result = subprocess.run(
                    ["awk", "-v", "require_dynstr=1", "-f", str(CHECKER)],
                    input=version_report(tag), env={**os.environ, "LC_ALL": "en_US.UTF-8"},
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertEqual(result.stdout.splitlines(), ["PF-000 ABI rejected: set LC_ALL=C"])

    def test_name_characters(self):
        for name in ("libc.so.6", "libm.so.6", "retro_api_version", "retro_set_environment"):
            for char in ("]", "\t", "\x1b", "\x7f", "\u0080", "\udc80"):
                with self.subTest(name=name, char=char):
                    broken = report().replace(name, name + char, 1)
                    self.check_report(broken, False, name)

    def test_missing_dump(self):
        data = CAPTURE.read_text()
        for options in ((), ("-v", "require_dynstr=1")):
            with self.subTest(options=options):
                self.check_report(data, False, "incomplete .dynstr", options)

    def test_raw_dynamic_names(self):
        base = CAPTURE.with_name("review-clean.readelf").read_text()
        options = ("-v", "require_dynstr=1")
        self.check_report(base, False, ".dynstr", options)
        # The final word is partial. Only the hex column contains the original bytes.
        header = "Hex dump of section '.dynstr':\n"
        row = "0x00000448 0061{}62 6300                       .a.bc.\n"
        base = base.replace("494 (bytes)", "6 (bytes)") + header
        for byte in ("00", "20", "5c", "5e", "7e"):
            with self.subTest(byte=byte):
                self.check_report(base + row.format(byte), True, "exports=25", options)
        for byte in ("09", "0a", "1f", "5d", "7f", "80", "ff"):
            with self.subTest(byte=byte):
                self.check_report(base + row.format(byte), False, ".dynstr", options)
        self.check_report(base, False, ".dynstr", options)
        for size in (5, 7):
            with self.subTest(size=size):
                mismatch = base.replace(" 6 (bytes)\n", f" {size} (bytes)\n")
                self.check_report(mismatch + row.format("20"), False, ".dynstr", options)

    def test_complete_export_name(self):
        data = CAPTURE.with_name("review-renamed.readelf").read_text()
        self.check_report(data, False, "export retro_run suffix")
        for name in (" retro_run", "retro_run "):
            with self.subTest(name=name):
                self.check_report(data.replace("retro_run suffix", name), False, "export " + name)

    def test_abi_extension_words(self):
        data = CAPTURE.with_name("review-dsp.readelf").read_text()
        dsp_words = "00002001 01010001 00000000 01000000"
        self.assertEqual(data.count(dsp_words), 1)
        base = data.replace(dsp_words, "00002001 01010001 00000000 00000000")
        self.check_report(base, True, "exports=25")
        with self.subTest(word="ASE"):
            self.check_report(data, False, ".MIPS.abiflags")
        with self.subTest(word="ISA extension"):
            isa = data.replace(dsp_words, "00002001 01010001 01000000 00000000")
            self.check_report(isa, False, ".MIPS.abiflags")

    def test_flags2(self):
        data = CAPTURE.with_name("review-flags2.readelf").read_text()
        flags = "0x00000148 01000000 01000000"
        self.assertEqual(data.count(flags), 1)
        clean = data.replace(flags, "0x00000148 01000000 00000000")
        self.check_report(clean, True, "exports=25")
        self.check_report(data, False, ".MIPS.abiflags")

    def test_version_ceiling(self):
        for version in ("2.0", "2.1", "2.2", "2.2.0", "2.1.15", "1.20"):
            with self.subTest(version=version):
                tag = "GLIBC_" + version
                self.check_report(report().replace("GLIBC_2.0", tag), True, "malloc@" + tag)
        for tag in ("GLIBC_2.2.1", "GLIBC_2.20", "GLIBC_3.0", "GLIBC_2.x", "GLIBC_2.",
                    "GLIBC_PRIVATE", "GLIBC_2.2beta", "GLIBC_2..0", "GLIBC_1.x", "GLIBC_2.0@junk"):
            for prefix in ("malloc@", "Name: "):
                with self.subTest(tag=tag, prefix=prefix):
                    data = report().replace(prefix + "GLIBC_2.0", prefix + tag)
                    self.check_report(data, False, tag)

    def test_export_type(self):
        data = report().replace("FUNC GLOBAL", "OBJECT GLOBAL", 1)
        self.check_report(data, False, "export retro_api_version")

    def test_export_binding(self):
        data = report().replace("FUNC GLOBAL", "FUNC WEAK", 1)
        self.check_report(data, False, "export retro_api_version")

    def test_export_count(self):
        data = report()
        required = "1: 00001234 24 FUNC GLOBAL DEFAULT 7 retro_api_version"
        for symbol in ("extra", "retro_extension"):
            row = f"28: 00001234 24 OBJECT WEAK DEFAULT 7 {symbol}"
            for pair in ((row, required), (required, row)):
                with self.subTest(pair=pair):
                    self.check_report(data.replace(required, "\n".join(pair)), False, symbol)
        self.check_report(data.replace(required, ""), False, "missing export retro_api_version")

    def test_reject(self):
        cases = [
            ("ELF32", "ELF64", "ELF32"), ("little endian", "big endian", "little endian"),
            ("DYN (Shared object file)", "REL (Relocatable file)", "ET_DYN"),
            ("MIPS R3000", "ARM", "EM_MIPS"),
            ("0x50001007", "0x70001007", "e_flags"),
            ("0x50001007", "0x50002007", "e_flags"),
            ("0x50001007", "0x50001005", "e_flags"),
            ("00002001", "00002002", ".MIPS.abiflags"),
            ("01010001", "01020001", ".MIPS.abiflags"),
            ("01010001", "01010003", ".MIPS.abiflags"),
            ("01000000 00000000", "", ".MIPS.abiflags"),
            ("retro_api_version", "other", "other"),
            ("retro_set_environment", "another", "another"),
            ("retro_cheat_set", "retro_cheat_reset", "retro_cheat_set"),
            ("FUNC GLOBAL DEFAULT 7", "OBJECT WEAK DEFAULT 7", "retro_api_version"),
            ("[libc.so.6]", "[libx.so.6]", "libx.so.6"),
            ("[libm.so.6]", "[liby.so.6]", "liby.so.6"),
            ("GLIBC_2.0", "GLIBC_2.34", "malloc@GLIBC_2.34"),
            ("GLIBC_2.2", "GLIBC_2.20", "sin@GLIBC_2.20"),
            ("Name: GLIBC_2.2", "Name: GLIBC_PRIVATE", "GLIBC_PRIVATE"),
            ("Name:", "Unknown:", "version needs"),
            ("Dynamic section at offset", "Removed section at offset", "dynamic section"),
        ]
        for original, replacement, reason in cases:
            with self.subTest(replacement=replacement):
                self.check_report(report().replace(original, replacement), False, reason)
