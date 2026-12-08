"""Replay Q26 compiler condition mutants against make test-metadata in temporary trees.

Run from the repository root with a Python >= 3.11 interpreter. An optional positional
argument selects a source line or a single line-label pair.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile


@dataclass(frozen=True)
class Mutant:
    file: str
    line: int
    label: str
    original: str
    replacement: str
    witness: str


def inventory():
    cases = []

    def atom(line, label, original, replacement, witness, file="metadata_index.py"):
        cases.append(Mutant(file, line, label, original, replacement, "test_" + witness))

    # A constant replaces one operand, including one half of a chained comparison.
    atom(25, "object", "isinstance(value, dict)", "False", "extra_declared_scalar_provenance")
    atom(25, "keys", "value.keys() == fields", "True", "extra_declared_scalar_provenance")
    atom(34, "integer", "type(index) is int", "True", "provider_reference_bounds")
    atom(34, "lower", "0 <= index < providers", "index < providers", "scalar_reference_bounds")
    atom(34, "upper", "0 <= index < providers", "0 <= index", "scalar_reference_bounds")
    atom(38, "set", "field in SET_FIELDS", "False", "conflict_evidence_conditions")
    atom(39, "lower", "0 < len(items) <= metadata.MAX_LIST_ITEMS",
         "len(items) <= metadata.MAX_LIST_ITEMS", "empty_rejected_region_set")
    atom(39, "upper", "0 < len(items) <= metadata.MAX_LIST_ITEMS",
         "0 < len(items)", "evidence_count_limit")
    atom(47, "first", "confidence is None", "False", "confidence_agreement_conditions")
    atom(47, "matches", "confidence == kind", "True", "confidence_agreement_conditions")
    atom(50, "declared", 'kind == "declared"', "False", "extra_declared_scalar_provenance")
    atom(54, "filename", 'kind == "filename"', "True", "filename_confidence_conditions")
    atom(54, "set", "field in SET_FIELDS", "True", "filename_checksum_source")
    atom(54, "outside-conflict", "not conflict", "True", "conflict_evidence_conditions")
    atom(57, "outside-conflict", "not conflict", "True", "conflict_evidence_conditions")
    atom(57, "unknown-kind", 'kind == "unknown"', "True", "unknown_evidence_conditions")
    atom(57, "unknown-value", 'value == "unknown"', "True", "unknown_evidence_conditions")
    atom(58, "unknown-source", 'source == {"source": "none"}', "True",
         "unknown_evidence_conditions")
    atom(58, "singleton", "len(items) == 1", "True", "unknown_evidence_conditions")
    atom(60, "set", "field in SET_FIELDS", "False", "conflict_evidence_conditions")
    atom(61, "vocabulary", "value in SET_FIELDS[field]", "True", "conflict_evidence_conditions")
    atom(61, "unique", "value not in values", "True", "declared_set_rejections")
    for key, other in (("sha1", "crc32"), ("crc32", "sha1")):
        atom(62, key, 'field in ("sha1", "crc32")', f'field == "{other}"', "checksum_hex_syntax")
    atom(63, "width", 'field == "sha1"', "False", "conflict_evidence_conditions")
    atom(74, "string", "isinstance(gid, str)", "True", "game_identity_fields")
    atom(74, "fresh", "gid not in by_id", "True", "duplicate_game_id")
    atom(80, "missing", "not row", "True", "catalog_row_conditions")
    atom(80, "system", 'row["system"] != game["system"]', "False", "catalog_row_conditions")
    atom(80, "title", 'row["title"] != game["title"]', "False", "catalog_row_conditions")
    atom(86, "inferred", 'row["metadata"][field][0]["confidence"] != "declared"', "False",
         "filename_evidence_matches_catalog")
    atom(90, "named", "name is not None", "False", "invalid_parent_declarations")
    atom(91, "arcade", 'game["system"] == "arcade"', "True", "invalid_parent_declarations")
    atom(91, "stem", "name == stem", "True", "invalid_parent_declarations")
    atom(93, "named", "name is not None", "False", "parent_name_conditions")
    atom(93, "parentless", 'values["parent_short_name"] is None', "True", "parent_name_conditions")
    atom(107, "string", "isinstance(gid, str)", "False", "conflict_reference_conditions")
    atom(107, "member", "gid in by_id", "False", "conflict_reference_conditions")
    atom(108, "string", "isinstance(field, str)", "False", "conflict_reference_conditions")
    atom(108, "member", "field in CONFLICT_FIELDS", "False", "conflict_reference_conditions")
    atom(127, "dangling", 'item.get("code") == "PARENT_DANGLING"', "False",
         "empty_catalog_root_grammar")
    atom(145, "unbound", '"catalog_sha256" not in side', "True", "empty_catalog_root_grammar")
    atom(150, "string", "isinstance(stored, str)", "False", "bound_envelope_types")
    atom(150, "syntax", 're.fullmatch("[a-f0-9]{64}", stored)', "True", "sidecar_catalog_digest")
    atom(155, "string", "isinstance(root, str)", "False", "bound_envelope_types")
    atom(155, "syntax", "metadata._ROOT_ID.fullmatch(root)", "True", "empty_catalog_root_grammar")
    atom(164, "provider", 'exc.code.startswith("PROVIDER_")', "False", "strict_sidecar_json")
    for key, other, test in (
        ("KEY_DUPLICATE", "PROVENANCE_MISSING", "json_envelope"),
        ("PROVENANCE_MISSING", "KEY_DUPLICATE", "output_case_alias_and_missing_provenance"),
    ):
        atom(164, key.lower(), 'exc.code in {"KEY_DUPLICATE", "PROVENANCE_MISSING"}',
             f'exc.code == "{other}"', test)
    # Repeat compound helper mutations at their callers. Every other call uses the original helper.
    for line in (43, 51, 72, 82, 104, 132, 147):
        for part, expression in (("object", "False"), ("fields", "isinstance(v, dict)")):
            new = f'(lambda v, f: require({expression}, "invalid sidecar object fields"))('
            atom(line, part, "keys(", new, "schema_object_conditions")
    for line in (52, 134):
        for part, expr in (("integer", "0 <= i < p"), ("lower", "type(i) is int and i < p"),
                           ("upper", "type(i) is int and 0 <= i")):
            new = f'(lambda i, p: require({expr}, "invalid provider reference"))('
            test = "provider_reference_bounds"
            if line == 52 and part != "integer":
                test = "scalar_reference_bounds"
            atom(line, part, "reference(", new, test)
    # Remove each accepted field individually.
    for field in ("sha1", "crc32", "regions", "languages", "parent_short_name"):
        atom(108, field, "field in CONFLICT_FIELDS", f'field in (CONFLICT_FIELDS - {{"{field}"}})',
             "conflict_evidence_conditions")
    for line in (38, 54, 60):
        for field in ("regions", "languages"):
            test = ("filename_confidence_conditions" if line == 54
                    else "conflict_evidence_conditions")
            expression = f'field in SET_FIELDS and field != "{field}"'
            atom(line, field, "field in SET_FIELDS", expression, test)
    # At the two input claim sites, bypassing conflict mode admits filename evidence.
    atom(109, "kept-context", "conflict=True", "conflict=False", "conflict_validation_order")
    atom(110, "rejected-context", "conflict=True", "conflict=False", "conflict_evidence_conditions")
    # Keep unknown/scalar mapping and the checksum width decision visible on valid controls.
    atom(59, "set", "field in SET_FIELDS", "True", "unknown_evidence_conditions")
    atom(66, "set", "field in SET_FIELDS", "True", "extra_declared_scalar_provenance")
    # _text is used for claims, warnings and registry strings.
    atom(110, "type", "not isinstance(value, str)", "True", "text_guard_conditions", "metadata.py")
    atom(110, "empty", "not value", "False", "text_guard_conditions", "metadata.py")
    atom(110, "nul", '"\\0" in value', "False", "text_guard_conditions", "metadata.py")
    return cases


def apply_mutant(package, mutant):
    path = package / mutant.file
    lines = path.read_text().splitlines(keepends=True)
    index = mutant.line - 1
    if lines[index].count(mutant.original) != 1:
        raise ValueError(f"{path.name}:{mutant.line} no longer matches {mutant.original!r}")
    lines[index] = lines[index].replace(mutant.original, mutant.replacement)
    source = "".join(lines)
    if mutant.file == "metadata_index.py":
        path.write_text(source)
        return
    # Compile and build share _text. Mutate the compiler dependency only so the public
    # builder can still construct valid inputs. Preserve the exception type caught by the CLI.
    source += "\nfrom .metadata import MetadataError\n"
    path.with_name("mutant_metadata.py").write_text(source)
    compiler = package / "metadata_index.py"
    source = compiler.read_text().replace("catalog, metadata, storage",
                                          "catalog, mutant_metadata as metadata, storage")
    compiler.write_text(source)


def killing_assertion(output, witness):
    for failure in re.split(r"^=+\n", output, flags=re.MULTILINE):
        if not failure.startswith(f"FAIL: {witness} "):
            continue
        assertion = re.search(
            r"^AssertionError: (0 != 2|2 != 0|'[A-Z_]+' != '[A-Z_]+')(?: : .*|$)",
            failure, re.MULTILINE)
        # Exclude message, byte, output-existence and unrelated failures.
        status_or_code = re.search(
            r'self.assertEqual\((status, [02]|self.compile\(\)\[0\], 0|'
            r'result\["errors"\]\[0\]\["code"\], code)', failure)
        if assertion and status_or_code:
            return assertion[1]
    return None


def replay(mutant):
    with tempfile.TemporaryDirectory() as tmp:
        tree = Path(tmp)
        for directory in ("src", "tests", "sdk"):
            shutil.copytree(directory, tree / directory,
                            ignore=shutil.ignore_patterns("__pycache__"))
        shutil.copy("Makefile", tree)
        apply_mutant(tree / "src/pocketforge", mutant)
        result = subprocess.run(["make", "test-metadata", "PYTHON=" + shlex.quote(sys.executable)],
                                cwd=tree, text=True, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT)
    key = f"{mutant.file}:{mutant.line}-{mutant.label}"
    assertion = killing_assertion(result.stdout, mutant.witness)
    if result.returncode == 2 and assertion:
        print(key, "KILLED", mutant.witness, assertion, flush=True)
        return True
    print(key, "NO STATUS/CODE KILL", mutant.witness, flush=True)
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("select", nargs="*")
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    cases = [m for m in inventory() if not args.select or str(m.line) in args.select
             or f"{m.line}-{m.label}" in args.select]
    if not cases:
        parser.error("no matching condition")
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        killed = sum(pool.map(replay, cases))
    print(f"{killed}/{len(cases)} condition mutants killed")
    return int(killed != len(cases))


if __name__ == "__main__":
    sys.exit(main())
