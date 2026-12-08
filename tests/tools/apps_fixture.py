"""Drive the desktop option parser and bounded loader with a disposable CLI-built index."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    binary = sys.argv[1]
    fixture = Path("tests/fixtures/manifest/valid_minimal.json")
    with tempfile.TemporaryDirectory(dir="build") as directory:
        root = Path(directory)
        packages = root / "packages"
        packages.mkdir()
        manifest = json.loads(fixture.read_text())
        for i in range(128):
            manifest["id"] = f"sample.a{i:03}"
            package = packages / manifest["id"]
            package.mkdir()
            (package / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
        index = root / "index"
        subprocess.run(
            [sys.executable, "-m", "pocketforge.cli", "apps-index", packages, "-o", index],
            check=True,
        )
        maximum = 8 + 128 * 840
        data = index.read_bytes()
        assert len(data) == maximum
        (root / "overflow").write_bytes(data + b"x")
        (root / "future").write_bytes(b"PFA\xff" + b"x" * (maximum - 3))
        (root / "garbage").write_bytes(b"x" * (maximum + 1))
        (root / "empty").write_bytes(b"PFA\1" + bytes(4))
        (root / "growing").write_bytes((root / "empty").read_bytes())
        (root / "alias").symlink_to(".", target_is_directory=True)
        (root / "linked").symlink_to("index")
        os.mkfifo(root / "fifo")
        subprocess.run([binary, "--apps", directory], check=True, timeout=30)


if __name__ == "__main__":
    main()
