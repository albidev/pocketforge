import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import unittest


class MetadataMakeTests(unittest.TestCase):
    def test_default_host_cc_stays_out_of_unrelated_recipes(self):
        repo = Path(__file__).resolve().parents[1]
        env = os.environ.copy()
        for key in ("HOST_CC", "MAKEFLAGS", "MAKEOVERRIDES"):
            env.pop(key, None)
        run = subprocess.run(
            ["make", "-s", "-f", "Makefile", "-f", "-", "probe-host-cc"], cwd=repo, env=env,
            input='probe-host-cc:\n\t@echo "$${HOST_CC-unset}"\n', capture_output=True,
            text=True, check=True,
        )
        self.assertEqual(run.stdout.strip(), "unset")

    def test_quoted_host_cc_without_cc_on_path(self):
        repo = Path(__file__).resolve().parents[1]
        compiler = shutil.which("clang") or shutil.which("gcc") or shutil.which("cc")
        self.assertIsNotNone(compiler)
        make = shutil.which("make")
        self.assertIsNotNone(make)
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name in ("Makefile", "src", "sdk", "tests"):
                (root / name).symlink_to(repo / name)
            bin_dir = root / "bin"
            bin_dir.mkdir()
            for tool in ("mkdir", "as", "ld"):
                path = shutil.which(tool)
                if path:
                    (bin_dir / tool).symlink_to(path)
            env = dict(os.environ, PATH=str(bin_dir), CC="cc", MAKEFLAGS="")
            host_cc = f'{shlex.quote(compiler)} -DNAME="one two"'
            host_cc += " " + shlex.quote("-Ibuilder's includes")
            run = subprocess.run(
                [make, f"HOST_CC={host_cc}", f"PYTHON={shlex.quote(sys.executable)}",
                 "test-metadata"],
                cwd=root, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
            )
            self.assertEqual(run.returncode, 0, run.stdout)
