"""Check the headless runner with POSIX's default SIGPIPE disposition."""

import os
import signal
import subprocess
import sys


def main(executable: str) -> None:
    read_fd, write_fd = os.pipe()
    os.close(read_fd)
    with os.fdopen(write_fd, "wb") as output:
        result = subprocess.run([executable, "B"], stdout=output, stderr=subprocess.PIPE)
    if result.returncode != -signal.SIGPIPE or result.stderr:
        raise SystemExit(
            "closed_pipe: expected SIGPIPE and empty stderr "
            f"(rc={result.returncode}, stderr={result.stderr!r})"
        )
    print("sample closed pipe: SIGPIPE, empty stderr")


if __name__ == "__main__":
    main(sys.argv[1])
