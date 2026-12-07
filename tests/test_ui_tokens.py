"""Design tokens in sdk/include/pf_theme.h must equal the table in docs/UI_DESIGN.md,
and themed SDK sources must not spell colors outside the theme (Q05, W02).

The definition check is exact (whole #define line) and, when a C compiler is
available, also compares the compiled macro values. The source check is a lint:
it flags constants >= 0x10000 (hex or decimal) and 8/16/24-bit shift composition
after stripping comments and string literals; it cannot prove the absence of
colors computed in other ways."""
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOKEN_NAMES = {
    "Background": "PF_COLOR_BG",
    "Surface": "PF_COLOR_SURFACE",
    "Focus surface": "PF_COLOR_FOCUS",
    "Border": "PF_COLOR_BORDER",
    "Icon surface": "PF_COLOR_ICON",
    "Primary text": "PF_COLOR_TEXT",
    "Secondary text": "PF_COLOR_MUTED",
    "Gaming / brand": "PF_COLOR_GAMING",
    "Applications": "PF_COLOR_APPLICATIONS",
    "Developer": "PF_COLOR_DEVELOPER",
    "Connected": "PF_COLOR_CONNECTED",
}
# Sources that draw UI through the shared theme. graphics.c keeps the legacy
# pf_hello_scene demo palette and is not a themed screen.
THEMED_SOURCES = ["sdk/src/launcher.c", "sdk/src/text.c", "sdk/src/widgets.c"]
# Large constants that are not colors (UTF-8 decoder limits).
NOT_COLORS = {0x10000, 0x10FFFF}
# FNV-1a 32-bit offset basis and prime (launcher Details path hash).
NOT_COLORS |= {2166136261, 16777619}
DEFINE = re.compile(r"^#define (PF_COLOR_\w+)\s+(.*?)\s*(?:/\*.*\*/)?$", re.M)


def design_tokens():
    text = (ROOT / "docs" / "UI_DESIGN.md").read_text(encoding="utf-8")
    return {m.group(1).strip(): int(m.group(2), 16)
            for m in re.finditer(r"^\| ([^|]+?) \| #([0-9A-Fa-f]{6}) \|$", text, re.M)}


def theme_defines(text=None):
    """Macro name -> value; a value that is not exactly 0xRRGGBBu maps to None."""
    if text is None:
        text = (ROOT / "sdk" / "include" / "pf_theme.h").read_text(encoding="utf-8")
    out = {}
    for name, value in DEFINE.findall(text):
        exact = re.fullmatch(r"0x([0-9a-fA-F]{6})u", value)
        out[name] = int(exact.group(1), 16) if exact else None
    return out


def strip_comments_and_strings(source):
    pattern = r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''
    return re.sub(pattern, " ", source, flags=re.S)


def color_suspects(source):
    code = strip_comments_and_strings(source)
    suspects = []
    for lit in re.findall(r"\b(0[xX][0-9a-fA-F]+|[1-9][0-9]*)[uUlL]*\b", code):
        value = int(lit, 16) if lit[:2].lower() == "0x" else int(lit)
        if value >= 0x10000 and value not in NOT_COLORS:
            suspects.append(lit)
    suspects += re.findall(r"<<\s*(?:8|16|24)\b", code)
    return suspects


class ThemeTokenTests(unittest.TestCase):
    def test_every_design_token_matches_the_header(self):
        tokens, defines = design_tokens(), theme_defines()
        self.assertEqual(set(tokens), set(TOKEN_NAMES), "UI_DESIGN.md token table changed")
        for name, macro in TOKEN_NAMES.items():
            self.assertEqual(defines.get(macro), tokens[name], f"{macro} != {name}")
        self.assertEqual(set(defines), set(TOKEN_NAMES.values()), "undocumented PF_COLOR_* token")

    def test_compiled_macro_values(self):
        cc = shutil.which(os.environ.get("CC", "cc"))
        if not cc:
            self.skipTest("no C compiler")
        tokens = design_tokens()
        body = "".join(f'printf("%s=%06lx\\n","{m}",(unsigned long)({m}));' for m in TOKEN_NAMES.values())
        program = f'#include <stdio.h>\n#include "pf_theme.h"\nint main(void){{{body}return 0;}}\n'
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp, "t.c"), Path(tmp, "t")
            src.write_text(program, encoding="utf-8")
            subprocess.run([cc, "-std=c11", "-I", str(ROOT / "sdk" / "include"), str(src), "-o", str(exe)],
                           check=True)
            out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
        got = dict(line.split("=") for line in out.split())
        for name, macro in TOKEN_NAMES.items():
            self.assertEqual(int(got[macro], 16), tokens[name], macro)

    def test_definition_check_rejects_non_literal_values(self):
        header = "#define PF_COLOR_BG 0x101713u + 1u /* Background */\n#define PF_COLOR_TEXT 0xf1f5f2u\n"
        self.assertEqual(theme_defines(header), {"PF_COLOR_BG": None, "PF_COLOR_TEXT": 0xF1F5F2})

    def test_lint_catches_alternate_color_spellings(self):
        for snippet in ["0XFFFFFFu", "16777215u", "0x00ffffffu", "(r<<16)|(g<<8)|b", "0x91aa9a"]:
            self.assertTrue(color_suspects(f"pf_rect(s,0,0,1,1,{snippet});"), snippet)
        clean = '/* 0xffffff */ // 0x101713\nconst char *t="0xffffff"; int cp=0x10ffff; x=640; y<<6;'
        self.assertEqual(color_suspects(clean), [])

    def test_themed_sources_have_no_color_literals(self):
        for rel in THEMED_SOURCES:
            source = (ROOT / rel).read_text(encoding="utf-8")
            self.assertEqual(color_suspects(source), [], f"{rel} spells colors; use pf_theme.h")


if __name__ == "__main__":
    unittest.main()
