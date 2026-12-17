import argparse
from . import intelligence, gaming, catalog, manifest, deploy, storage, metadata, registry
from . import emulator
import json
import re
import sys
import zlib
from pathlib import Path, PurePosixPath

def verify(root):
    root = root.resolve(strict=True)
    manifest = root / "cubegm/AcXtrnal"
    if not manifest.resolve().is_relative_to(root):
        raise ValueError("Manifest escapes root")
    raw = bytes(b ^ 0x5A for b in manifest.read_bytes()).decode("ascii")
    results = []
    for line in raw.splitlines():
        match = re.fullmatch(r"(.+): 0x([0-9a-fA-F]{8})", line)
        if not match:
            raise ValueError("Invalid manifest entry")
        name, expected = match.groups()
        rel = PurePosixPath(name)
        if rel.is_absolute() or ".." in rel.parts or "\\" in name:
            raise ValueError("Unsafe manifest path")
        path = (root / name).resolve()
        if not path.is_relative_to(root):
            raise ValueError("Path escapes root")
        actual = None
        if path.is_file():
            crc = 0
            with path.open("rb") as stream:
                for chunk in iter(lambda: stream.read(65536), b""):
                    crc = zlib.crc32(chunk, crc)
            actual = f"{crc ^ 0xffffffff:08X}"
        results.append({"path": name, "expected": expected.upper(), "actual": actual,
                        "status": "OK" if actual == expected.upper() else "MISSING" if actual is None else "DIFF"})
    if not results:
        raise ValueError("Empty manifest")
    return results

class _UsageError(Exception):
    pass


def _raise_usage(message):
    raise _UsageError(message)


def main(argv=None):
    parser = argparse.ArgumentParser(prog="pf")
    sub = parser.add_subparsers(dest="command", required=True)
    check = sub.add_parser("verify", help="Verify an extracted H.OS manifest without writing")
    check.add_argument("root", type=Path)
    check.add_argument("--json", action="store_true")
    for name in ("inspect", "fingerprint", "compare", "doctor", "games"):
        cmd = sub.add_parser(name)
        if name != "doctor":
            cmd.add_argument("path", type=Path)
        if name == "compare":
            cmd.add_argument("right", type=Path)
        cmd.add_argument("--json", action="store_true")
        if name == "games":
            cmd.add_argument("--stats", action="store_true")
            cmd.add_argument("--hash", action="store_true")
            cmd.add_argument("--english-first", action="store_true")
    compile_cmd = sub.add_parser("catalog", help="Compile JSON to a new PFC1 file")
    compile_cmd.add_argument("path", type=Path)
    compile_cmd.add_argument("output", type=Path)
    info_cmd = sub.add_parser("catalog-info", help="Validate a PFC1 file read-only and print per-system counts")
    info_cmd.add_argument("path", type=Path)
    emulator_cmd = sub.add_parser("emulator-check", help="Validate a PFEM launch map")
    emulator_cmd.add_argument("path", type=Path)
    meta_cmd = sub.add_parser("emulator-meta-check", help="Validate a PFER sidecar against PFEM")
    meta_cmd.add_argument("map", type=Path)
    meta_cmd.add_argument("meta", type=Path)
    manifest_cmd = sub.add_parser("manifest-check", help="Validate a Q06 app manifest read-only")
    manifest_cmd.add_argument("path")
    apps_index = sub.add_parser("apps-index", help="Compile a host package directory into PFA1")
    apps_index.add_argument("root")
    apps_index.add_argument("-o", required=True, dest="output")
    apps_list = sub.add_parser("apps-list", help="Validate and list a compiled app index")
    apps_list.add_argument("index")
    apps_index.error = apps_list.error = _raise_usage
    operations = ("apps-install", "apps-remove", "apps-rollback", "apps-recover")
    for name in operations:
        operation = sub.add_parser(name, allow_abbrev=False)
        operation.error = _raise_usage
        operation.add_argument("--target", required=True, help="explicit marked host directory")
        operation.add_argument("--target-id", required=True, help="ID in the target marker")
        if name == "apps-install":
            operation.add_argument("source", metavar="PACKAGE")
            operation.add_argument("--allow-downgrade", action="store_true")
        if name in ("apps-remove", "apps-rollback"):
            operation.add_argument("app_id", metavar="APP_ID")
        if name == "apps-remove":
            operation.add_argument("--purge-data", action="store_true")
        if name in ("apps-install", "apps-remove"):
            operation.add_argument("--dry-run", action="store_true")
    metadata_cmd = sub.add_parser("metadata", help="Offline provider metadata tools")
    metadata_cmd.error = _raise_usage
    metadata_sub = metadata_cmd.add_subparsers(dest="metadata_action", required=True)
    metadata_sub.required = True
    metadata_check = metadata_sub.add_parser("check", help="Validate a metadata provider JSON file")
    metadata_check.error = _raise_usage
    metadata_check.add_argument("provider")
    metadata_build = metadata_sub.add_parser(
        "build", help="Build deterministic catalog metadata sidecar"
    )
    metadata_build.error = _raise_usage
    metadata_build.add_argument("--catalog", required=True)
    metadata_build.add_argument("--root-id", default="main")
    metadata_build.add_argument("--provider", action="append", default=[])
    metadata_build.add_argument("--output", required=True)
    compile_cmd = metadata_sub.add_parser("compile", help="Compile a catalog-bound PFM1 index")
    compile_cmd.error = _raise_usage
    compile_cmd.add_argument("--catalog", required=True)
    compile_cmd.add_argument("--sidecar", required=True)
    compile_cmd.add_argument("-o", "--output", required=True)
    deploy_cmd = sub.add_parser("deploy", help="Host-only directory deployment transaction")
    deploy_cmd.add_argument("action", choices=("plan", "apply", "recover", "rollback", "verify"),
                            help="plan is read-only; apply requires --confirm")
    # Raw strings, not type=Path: Path("") is ".", which would turn an empty or unset
    # shell variable into "the current directory" and bypass explicit target selection.
    deploy_cmd.add_argument("--target", required=True, help="explicit marked host directory")
    deploy_cmd.add_argument("--target-id", required=True, help="must match the target marker")
    deploy_cmd.add_argument("--source", help="directory containing deploy.json and payload files")
    deploy_cmd.add_argument("--confirm", action="store_true", help="authorize host-directory apply only")
    deploy_cmd.add_argument("--plan-id", help="plan_id printed by the reviewed plan; required for apply")
    # deploy promises JSON for every outcome, including argument errors.
    parser.error = deploy_cmd.error = _raise_usage
    try:
        args = parser.parse_args(argv)
    except _UsageError as exc:
        tokens = sys.argv[1:] if argv is None else list(argv)
        if tokens and tokens[0] in (*operations, "deploy", "metadata", "apps-index", "apps-list"):
            print(json.dumps({"status": "ERROR", "code": "USAGE_INVALID", "message": str(exc)}, indent=2))
        else:
            parser.print_usage(sys.stderr)
            print(f"{parser.prog}: error: {exc}", file=sys.stderr)
        return 2
    if args.command in operations:
        from . import packages
        options = vars(args).copy()
        function = getattr(packages, options.pop("command").removeprefix("apps-"))
        try:
            result = function(**options)
        except deploy.DeployError as exc:
            print(json.dumps({"status": "ERROR", "code": exc.status, "message": str(exc)}))
            return 2
        print(json.dumps(result))
        return 0
    if args.command in ("apps-index", "apps-list"):
        try:
            if args.command == "apps-index":
                result = registry.build_index(args.root, args.output)
            else:
                result = registry.list_index(args.index)
        except (OSError, ValueError, RuntimeError) as exc:
            code = exc.code if isinstance(exc, registry.RegistryError) else "IO"
            print(json.dumps({"status": "ERROR", "code": code, "message": str(exc)}))
            return 1 if code in ("INVALID", "VERSION") else 2
        print(json.dumps(result))
        return 0
    if args.command == "deploy":
        try:
            if args.action == "plan":
                if args.source is None:
                    raise deploy.DeployError("SOURCE_INVALID", "plan requires --source")
                result = deploy.plan(args.target, args.target_id, args.source)
            elif args.action == "apply":
                if not args.confirm or args.source is None:
                    raise deploy.DeployError("CONFIRM_REQUIRED", "apply requires --confirm and --source; run plan first")
                if not args.plan_id:
                    raise deploy.DeployError("PLAN_REQUIRED", "apply requires --plan-id from the reviewed plan output")
                result = deploy.apply(args.target, args.target_id, args.source, plan_id=args.plan_id)
            elif args.action == "recover":
                result = deploy.recover(args.target, args.target_id)
            elif args.action == "rollback":
                result = deploy.recover(args.target, args.target_id, rollback_committed=True)
            else:
                result = deploy.verify(args.target, args.target_id)
        except (deploy.DeployError, OSError, ValueError) as exc:
            code = exc.status if isinstance(exc, deploy.DeployError) else "IO_ERROR"
            print(json.dumps({"status": "ERROR", "code": code, "message": str(exc)}, indent=2))
            return 2
        print(json.dumps(result, indent=2))
        return 0
    if args.command == "metadata":
        if args.metadata_action == "check":
            result = metadata.validate_provider_file(args.provider)
            print(json.dumps(result, indent=2))
            return (
                0
                if result["valid"]
                else 2
                if result["errors"][0]["code"] == "IO_ERROR"
                else 1
            )
        try:
            if args.metadata_action == "compile":
                from .metadata_index import compile_index

                result = compile_index(args.catalog, args.sidecar, args.output)
            else:
                result = metadata.build_sidecar(args.catalog, args.root_id,
                                                args.provider, args.output)
            print(json.dumps(result, indent=2))
            return 0
        except metadata.MetadataError as exc:
            print(
                json.dumps(
                    {
                        "valid": False,
                        "errors": [{"code": exc.code, "message": exc.message}],
                        "warnings": [],
                    },
                    indent=2,
                )
            )
            return 2
    if args.command == "emulator-meta-check":
        from . import emulator_meta
        try:
            entries = emulator.read_map(args.map)
            rows = emulator_meta.read_meta(args.meta)
            status = emulator_meta.cross_check(entries, rows)
        except emulator.EmulatorError as exc:
            status = exc.status.name
        code = {"NO_ADAPTER": 3, "MISSING_METADATA": 12}.get(
            status, int(emulator.Status[status]) if status in emulator.Status.__members__ else 1
        )
        print(json.dumps({"status": status}))
        return code
    if args.command == "emulator-check":
        try:
            entries = emulator.read_map(args.path)
        except emulator.EmulatorError as exc:
            print(json.dumps({"status": exc.status.name}))
            return int(exc.status)
        systems = [key for key in catalog.SYSTEM_IDS if key in entries]
        print(json.dumps({"status": "OK", "systems": systems}))
        return 0
    if args.command == "manifest-check":
        result = manifest.validate_file(args.path)
        print(json.dumps(result, indent=2))
        if result["errors"] and result["errors"][0]["code"] == "FILE_READ":
            print(f"pf: FILE_READ: {result['errors'][0]['message']}", file=sys.stderr)
            return 2
        return 0 if result["valid"] else 1
    if args.command != "verify":
        try:
            if args.command == "catalog":
                result = catalog.write_catalog(json.loads(args.path.read_text(encoding="utf-8")), args.output)
            elif args.command == "catalog-info":
                result = catalog.catalog_summary(args.path)
            elif args.command == "doctor":
                result = intelligence.doctor()
            elif args.command == "games":
                result = gaming.scan(args.path, hashes=args.hash)
                if args.english_first:
                    result.sort(key=lambda g:(g["english_rank"],g["system"],g["display_title"].casefold()))
                if args.stats:
                    result = gaming.statistics(result)
            elif args.command == "compare":
                result = intelligence.compare(args.path, args.right)
            else:
                result = getattr(intelligence, args.command)(args.path)
        except (OSError, ValueError, RuntimeError) as exc:
            print(f"pf: {exc}", file=sys.stderr)
            return 2
        if args.command == "compare" and not args.json:
            for item in result:
                print(f"[{item['status']}] {item['path']}")
        else:
            print(json.dumps(result, indent=2))
        return 0
    try:
        results = verify(args.root)
    except (OSError, ValueError) as exc:
        print(f"pf: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(results, indent=2))
    else:
        for item in results:
            print(f"[{item['status']}] {item['path']}")
    return int(any(item["status"] != "OK" for item in results))

if __name__ == "__main__":
    raise SystemExit(main())
