"""Create a private recovery bundle on the host; never activate a core."""
import argparse
import json
import shutil
from pathlib import Path
from stage import plan, digest
from registry import preview, synthetic_nes, CORE, CONTENT

def prepare(root, core, output):
    root = Path(root).resolve(strict=True)
    core = Path(core).resolve(strict=True)
    output = Path(output).resolve()
    if output.is_relative_to(root) or root.is_relative_to(output):
        raise ValueError("Bundle must be outside SD tree")
    manifest = plan(root, core)
    for rel in (CONTENT, 'cubegm/cores/' + CORE):
        if (root / rel).exists():
            raise ValueError('Existing target: ' + rel)
    config, filelist = preview((root / 'cubegm/cores/config.xml').read_bytes(), (root / 'cubegm/cores/filelist.xml').read_bytes())
    output.mkdir(parents=False, exist_ok=False)
    try:
        for rel, expected in manifest["original_sha256"].items():
            dst = output / "original" / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / rel, dst)
            if digest(dst) != expected:
                raise ValueError("Source changed during backup: " + rel)
        candidate = output / "candidate.so"
        shutil.copyfile(core, candidate)
        if digest(candidate) != manifest["candidate_sha256"]:
            raise ValueError("Candidate changed during copy")
        generated = output / "preview"
        generated.mkdir()
        for name, data in (("config.xml", config), ("filelist.xml", filelist), ("PocketForge.nes", synthetic_nes())):
            (generated / name).write_bytes(data)
        manifest["preview_sha256"] = {p.name: digest(p) for p in generated.iterdir()}
        (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    except BaseException:
        shutil.rmtree(output)
        raise
    return manifest

def verify(output):
    output = Path(output).resolve(strict=True)
    manifest = json.loads((output / "manifest.json").read_text())
    expected_paths = {"cubegm/cores/config.xml", "cubegm/cores/filelist.xml",
                      "cubegm/cores/libemu_nes.so", "cubegm/AcXtrnal"}
    if set(manifest["original_sha256"]) != expected_paths:
        raise ValueError("Unexpected manifest paths")
    for rel, expected in manifest["original_sha256"].items():
        p = (output / "original" / rel).resolve(strict=True)
        if not p.is_relative_to(output) or digest(p) != expected:
            raise ValueError("Invalid backup: " + rel)
    p = (output / "candidate.so").resolve(strict=True)
    if not p.is_relative_to(output) or digest(p) != manifest["candidate_sha256"]:
        raise ValueError("Invalid candidate")
    if set(manifest['preview_sha256']) != {'config.xml', 'filelist.xml', 'PocketForge.nes'}:
        raise ValueError('Unexpected preview paths')
    for name, expected in manifest['preview_sha256'].items():
        p = (output / 'preview' / name).resolve(strict=True)
        if not p.is_relative_to(output) or digest(p) != expected:
            raise ValueError('Invalid preview: ' + name)
    return manifest

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("prepare")
    for name in ("root", "core", "output"):
        p.add_argument(name)
    sub.add_parser("verify").add_argument("output")
    a = parser.parse_args()
    try:
        result = prepare(a.root, a.core, a.output) if a.command == "prepare" else verify(a.output)
        print(json.dumps(result, indent=2))
    except (OSError, ValueError, KeyError) as e:
        parser.exit(1, str(e) + "\n")

if __name__ == "__main__":
    main()
