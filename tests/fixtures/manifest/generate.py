#!/usr/bin/env python3
"""Generate synthetic Q06 app-manifest fixtures; --check verifies freshness."""
import copy
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def base():
    return {
        "format_version": 1,
        "id": "org.pocketforge.demo",
        "name": "Synthetic Demo",
        "version": "1.2.3",
        "entrypoint": "bin/demo.pfapp",
        "abi": {"id": "pocketforge.c11", "version": "1.0.0"},
        "min_runtime": "0.1.0",
        "capabilities": {"required": ["display", "input"], "optional": ["audio"]},
    }


def encode(value):
    return (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def generate_files():
    # Keep case definitions close to generated metadata while preserving opaque bytes.
    obj = base()
    malformed = []
    for name, mutate, code in [
        ("bad_id.json", lambda x: x.update(id="../org.demo"), "APP_ID_INVALID"),
        ("bad_version.json", lambda x: x.update(version="1.2"), "VERSION_INVALID"),
        ("unsafe_parent.json", lambda x: x.update(entrypoint="../bin/demo"), "PATH_UNSAFE"),
        ("unsafe_absolute.json", lambda x: x.update(entrypoint="/bin/demo"), "PATH_UNSAFE"),
        ("unsafe_backslash.json", lambda x: x.update(entrypoint="bin\\demo"), "PATH_UNSAFE"),
        ("unsafe_nul.json", lambda x: x.update(entrypoint="bin/demo\0x"), "PATH_UNSAFE"),
        ("unsafe_empty.json", lambda x: x.update(entrypoint=""), "PATH_UNSAFE"),
        ("unsafe_dot_segment.json", lambda x: x.update(entrypoint="bin/./demo"), "PATH_UNSAFE"),
        ("overlong_path.json", lambda x: x.update(entrypoint="a" * 257), "PATH_UNSAFE"),
        ("reserved_id.json", lambda x: x.update(id="con.app"), "APP_ID_INVALID"),
        ("too_many_screenshots.json", lambda x: x.update(assets={"screenshots": ["s.png"] * 17}), "LIMIT_EXCEEDED"),
        ("overlong_string.json", lambda x: x.update(name="N" * 257), "LIMIT_EXCEEDED"),
        ("unknown_required_capability.json", lambda x: x["capabilities"].update(required=["network.unrestricted"]), "CAPABILITY_UNKNOWN_REQUIRED"),
        ("unknown_optional_capability.json", lambda x: x["capabilities"].update(optional=["future.sensor"]), "CAPABILITY_UNKNOWN_OPTIONAL"),
        ("incompatible_abi.json", lambda x: x["abi"].update(id="pocketforge.future"), "ABI_INCOMPATIBLE"),
        ("future_format.json", lambda x: x.update(format_version=2), "FORMAT_VERSION_UNSUPPORTED"),
        ("wrong_type.json", lambda x: x.update(version=[1, 2, 3]), "TYPE_INVALID"),
        ("runtime_too_new.json", lambda x: x.update(min_runtime="9.0.0"), "RUNTIME_INCOMPATIBLE"),
        ("unknown_field.json", lambda x: x.update(unexpected=True), "FIELD_UNKNOWN"),
        ("unsafe_asset.json", lambda x: x.update(assets={"icon": "../icon.png"}), "PATH_UNSAFE"),
    ]:
        value = copy.deepcopy(obj); mutate(value); malformed.append((name, encode(value), code))
    malformed.extend([
        ("duplicate_keys.json", b'{"format_version":1,"format_version":1}\n', "JSON_DUPLICATE_KEY"),
        ("non_utf8.json", b'{\xff}\n', "JSON_UTF8_INVALID"),
        ("oversized.json", b"\xff" * 65537, "FILE_TOO_LARGE"),
        ("lone_surrogate.json", encode(base()).replace(b'"1.2.3"', b'"\\ud800"'), "JSON_UTF8_INVALID"),
        ("huge_integer.json", encode(base()).replace(b'"format_version": 1', b'"format_version": ' + b"9" * 5000), "LIMIT_EXCEEDED"),
    ])
    minimal = copy.deepcopy(obj); minimal["capabilities"] = {"required": [], "optional": []}
    full = copy.deepcopy(obj); full["assets"] = {"icon": "assets/icon.png", "splash": "assets/splash.png", "screenshots": ["assets/demo-1.png"]}
    cases = [{"name": name, "code": code} for name, _, code in malformed]
    result = {"valid_minimal.json": encode(minimal), "valid_full.json": encode(full),
              "cases.json": (json.dumps(cases, indent=2) + "\n").encode()}
    result.update({f"malformed/{name}": data for name, data, _ in malformed})
    return result


def main(argv):
    check = argv == ["--check"]
    if argv and not check:
        print("usage: generate.py [--check]", file=sys.stderr); return 2
    files = generate_files()
    expected = {str(Path(name)) for name in files}
    present = {str(p.relative_to(HERE)) for p in HERE.rglob("*") if p.is_file() and p.name != "generate.py"}
    stale = []
    for name, data in files.items():
        path = HERE / name
        if check:
            if not path.is_file() or path.read_bytes() != data: stale.append(name)
        else:
            path.parent.mkdir(parents=True, exist_ok=True); path.write_bytes(data)
    if check:
        stale.extend(sorted(present - expected))
        if stale:
            print("stale manifest fixtures: " + ", ".join(stale), file=sys.stderr); return 1
        print(f"manifest fixtures fresh ({len(files)} files)")
    else:
        print(f"wrote {len(files)} manifest fixture files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
