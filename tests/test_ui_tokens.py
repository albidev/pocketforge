"""Design tokens in sdk/include/pf_theme.h must equal the table in docs/UI_DESIGN.md,
and SDK UI sources must not hard-code colors outside the theme (Q05, W02)."""
import re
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
# Six-hex-digit constants that are not colors (Unicode limit in the UTF-8 decoder).
NOT_COLORS = {"0x10ffff"}


def design_tokens():
    text = (ROOT / "docs" / "UI_DESIGN.md").read_text(encoding="utf-8")
    return {m.group(1).strip(): int(m.group(2), 16)
            for m in re.finditer(r"^\| ([^|]+?) \| #([0-9A-Fa-f]{6}) \|$", text, re.M)}


def theme_defines():
    text = (ROOT / "sdk" / "include" / "pf_theme.h").read_text(encoding="utf-8")
    return {m.group(1): int(m.group(2), 16)
            for m in re.finditer(r"^#define (PF_COLOR_\w+)\s+0x([0-9a-fA-F]{6})u", text, re.M)}


class ThemeTokenTests(unittest.TestCase):
    def test_every_design_token_matches_the_header(self):
        tokens, defines = design_tokens(), theme_defines()
        self.assertEqual(set(tokens), set(TOKEN_NAMES), "UI_DESIGN.md token table changed")
        for name, macro in TOKEN_NAMES.items():
            self.assertEqual(defines.get(macro), tokens[name], f"{macro} != {name}")
        self.assertEqual(set(defines), set(TOKEN_NAMES.values()), "undocumented PF_COLOR_* token")

    def test_themed_sources_have_no_color_literals(self):
        for rel in THEMED_SOURCES:
            source = (ROOT / rel).read_text(encoding="utf-8")
            literals = [lit for lit in re.findall(r"0x[0-9a-fA-F]{6}(?![0-9a-fA-F])", source)
                        if lit.lower() not in NOT_COLORS]
            self.assertEqual(literals, [], f"{rel} hard-codes colors; use pf_theme.h")


if __name__ == "__main__":
    unittest.main()
