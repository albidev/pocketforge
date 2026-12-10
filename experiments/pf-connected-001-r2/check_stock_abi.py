"""Conservative GLIBC import ceiling for the MIPS candidate.

This is not a substitute for checking each import against the stock libc.
"""
import re
import sys
from pathlib import Path

REQUIRED = {"__fxstat64@GLIBC_2.2", "__lxstat64@GLIBC_2.2"}


def violations(report):
    imports = set()
    errors = []
    for line in report.splitlines():
        fields = line.split()
        if "UND" not in fields:
            continue
        idx = fields.index("UND")
        if idx + 1 >= len(fields):
            continue  # ELF null symbol
        symbol = fields[idx + 1]
        if "@GLIBC_" not in symbol:
            continue  # full stock audit also checks other imports
        match = re.fullmatch(r"[^@]+@GLIBC_(\d+)\.(\d+)(?:\.(\d+))?", symbol)
        if not match:
            errors.append("Unexpected GLIBC import: " + symbol)
            continue
        imports.add(symbol)
        version = tuple(int(part or 0) for part in match.groups())
        if version > (2, 19, 0):
            errors.append("Unsupported stock GLIBC import: " + symbol)
    for symbol in sorted(REQUIRED - imports):
        errors.append("Missing required compatibility import: " + symbol)
    return errors


def self_test():
    base = "\n".join("1: 00000000 0 FUNC GLOBAL DEFAULT UND " + name + " (2)"
                     for name in sorted(REQUIRED))
    assert not violations(base)
    assert not violations(base + "\n2: 00000000 0 FUNC GLOBAL DEFAULT UND read@GLIBC_2.19 (3)")
    assert violations(base + "\n2: 00000000 0 FUNC GLOBAL DEFAULT UND fstat64@GLIBC_2.33 (3)")
    assert violations(base + "\n2: 00000000 0 FUNC GLOBAL DEFAULT UND read@GLIBC_PRIVATE (3)")
    assert violations(base + "\n2: 00000000 0 FUNC GLOBAL DEFAULT UND read@GLIBC_2.19.1 (3)")
    assert not violations(base + "\n2: 00000000 0 FUNC GLOBAL DEFAULT 12 export@GLIBC_2.33")
    assert violations(base.splitlines()[0])
    assert violations("")
    print("PASS stock ABI gate synthetic cases")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_stock_abi.py REPORT | --self-test")
    if sys.argv[1] == "--self-test":
        self_test()
    else:
        errors = violations(Path(sys.argv[1]).read_text())
        if errors:
            raise SystemExit("\n".join(errors))
        print("PASS GLIBC import ceiling and required stat compatibility imports")
