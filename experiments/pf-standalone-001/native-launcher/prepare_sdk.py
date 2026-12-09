from pathlib import Path
import shutil
import re

root = Path(__file__).resolve().parent
upstream = root / "../../pf-launcher-001-r1/upstream"

expected = "e93c23b3604520a60b532ffd5f6c9e108b0661ee"

if (upstream / "REVISION").read_text().strip() != expected:
    raise SystemExit("Unexpected SDK revision")

target = root / "build/sdk"

if target.exists():
    shutil.rmtree(target)

shutil.copytree(upstream / "sdk", target)

for name, expected_count in [
    ("include/pf_app.h", 4),
    ("src/app.c", 8),
]:
    p = target / name

    text, count = re.subn(
        r"\bPF_APP_(DRAWN|EXITED|INVALID|BUSY)\b",
        r"PF_APP_FRAME_\1",
        p.read_text()
    )

    if count != expected_count:
        raise SystemExit(f"Unexpected patch count: {name}")

    p.write_text(text)
    print(f"[PASS] {name}: {count} replacements")

print("[PASS] Pinned SDK prepared")
