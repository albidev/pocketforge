"""Mac-only check against the private decoded image. No device arguments."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b10r5"))
import offline


def local_docker():
    if os.environ.get("DOCKER_HOST") or os.environ.get("BUILDX_BUILDER"):
        raise SystemExit("STOP use local Docker Desktop without host or builder overrides")
    host = subprocess.check_output(
        ["docker", "context", "inspect", "--format", "{{.Endpoints.docker.Host}}"],
        text=True).strip()
    if not host.startswith("unix:///"):
        raise SystemExit("STOP expected a local Unix Docker endpoint")
    return ["docker", "--host", host]


def main():
    run_check(HERE, "R10")


def run_check(directory, revision):
    image = offline.local_image()
    docker = local_docker()
    # Resolve the public toolchain before exposing any private files.
    tool = subprocess.check_output(
        docker + ["build", "--quiet", str(offline.REPO / "toolchain")], text=True).strip()
    if not re.fullmatch(r"sha256:[0-9a-f]{64}", tool):
        raise SystemExit("STOP expected one pinned toolchain image ID")
    with tempfile.TemporaryDirectory(prefix=f"pf-{revision.lower()}-", dir=offline.preflight.LAB/"staging") as temp:
        offline.inspect_image(image, Path(temp))
        subprocess.run(docker + [
            "run", "--rm", "--network", "none", "--cap-drop", "ALL",
            "--security-opt", "no-new-privileges", "--read-only",
            "--tmpfs", "/tmp:rw,size=128m", "--tmpfs", "/out:rw,exec,size=64m",
            "-v", f"{offline.REPO}:/work:ro", "-v", f"{temp}:/stock:ro",
            "-w", "/work/" + str(directory.relative_to(offline.REPO)),
            tool, "sh", "check.sh", "stock"], check=True)
    print(f"[PASS] B10 {revision} STOCK OFFLINE ONLY / NO CARD OR USB ACCESS")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        sys.exit("STOP R10 stock check incomplete")
