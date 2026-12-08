"""Generate the small two-package PFA1 oracle independently of the compiler."""
import struct
import sys
from pathlib import Path


def golden():
    data = b"PFA\x01\x02\0\0\0"
    for state, app_id, name, caps in ((0, "a.one", "Démo🎮", 257), (1, "b.two", "B", 2)):
        data += bytes((state, state)) + struct.pack("<H", caps)
        fields = (app_id, app_id, name, "1.2.3-beta.1+test", "bin/é")
        for value, width in zip(fields, (256, 129, 129, 65, 257), strict=True):
            data += value.encode().ljust(width, b"\0")
    return data


if __name__ == "__main__":
    path = Path(__file__).with_name("golden.pfa")
    if sys.argv[1:] == ["--check"]:
        if path.read_bytes() != golden():
            sys.exit("stale PFA1 golden")
        print(f"PFA1 golden fresh ({len(golden())} bytes)")
    else:
        path.write_bytes(golden())
