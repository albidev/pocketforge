"""Feed synthetic GNU readelf records through the same filter as the cross gate."""
from pathlib import Path
import subprocess
import unittest


CHECKER = Path(__file__).resolve().parents[1] / "toolchain" / "pf000-abi.awk"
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
        "Symbol table '.dynsym' contains 28 entries:", *symbols,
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


class ElfGate(unittest.TestCase):
    def check_report(self, data, ok, reason):
        result = subprocess.run(["awk", "-f", str(CHECKER)], input=data,
                                capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0 if ok else 1, result.stdout + result.stderr)
        self.assertIn(reason, result.stdout + result.stderr)

    def test_allowed(self):
        self.check_report(report(), True, "exports=25")
        self.check_report(report(), True, "sin@GLIBC_2.2")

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
