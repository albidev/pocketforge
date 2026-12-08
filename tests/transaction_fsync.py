"""Inject EIO at each specified fsync in a disposable transaction, including Q07 writes."""
import errno
import os
from pathlib import Path
import re
import shutil
import stat
import tempfile
from unittest import mock

from pocketforge import deploy, storage


def atomic(parent):
    """Q07 syncs its temporary file, renames it and syncs the containing directory."""
    return [parent + "/temp", parent]


def fd_path(target, fd):
    info = os.fstat(fd)
    for path in [target, *target.rglob("*")]:
        if os.path.samestat(info, path.lstat()):
            return path
    raise AssertionError("synced descriptor is outside the fixture")


def label(relative):
    names = []
    for part in relative.parts:
        if part.startswith(storage.TEMP_PREFIX):
            part = "temp"
        elif re.fullmatch(r"\.g-[0-9a-f]{32}", part):
            part = "stage"
        elif re.fullmatch(r"g-[0-9a-f]{32}", part):
            part = "generation"
        names.append(part)
    return "/".join(names) or "."


def contents(target, omit=None):
    state = {}
    for path in [target, *target.rglob("*")]:
        if path != omit:
            info = path.lstat()
            data = path.read_bytes() if stat.S_ISREG(info.st_mode) else None
            state[path.relative_to(target)] = (info.st_ino, info.st_mode, data)
    return state


def exercise(case, target, run, expected, retry):
    """Check the unfaulted order, then fail each specific syscall and recover from disk."""
    real_sync = os.fsync
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        baseline = Path(scratch) / "baseline"
        shutil.copytree(target, baseline)
        for index in [None, *range(len(expected))]:
            with case.subTest(sync=index, path=None if index is None else expected[index]):
                shutil.rmtree(target)
                shutil.copytree(baseline, target)
                seen = []
                checkpoint = []

                def sync(fd):
                    path = fd_path(target, fd)
                    seen.append(label(path.relative_to(target)))
                    if index == len(seen) - 1:
                        # Q07 removes its own unpublished temporary file while unwinding EIO.
                        temp = path if path.name.startswith(storage.TEMP_PREFIX) else None
                        checkpoint.append(contents(target, temp))
                        raise OSError(errno.EIO, "injected fsync")
                    real_sync(fd)

                with mock.patch.object(os, "fsync", sync):
                    if index is None:
                        run()
                    else:
                        with case.assertRaises(deploy.DeployError) as caught:
                            run()
                        case.assertEqual("IO_ERROR", caught.exception.status)
                if index is None:
                    case.assertEqual(expected, seen)
                else:
                    case.assertEqual(expected[:index + 1], seen)
                    case.assertEqual([contents(target)], checkpoint)
                    retry(index)
    return len(expected)
