import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import preflight


class Offline(unittest.TestCase):
    def test_only_local_readonly_image_and_detach_on_error(self):
        with tempfile.TemporaryDirectory() as tmp:
            lab = Path(tmp)
            (lab / "decoded.img").touch()
            (lab / "build").mkdir()
            (lab / "build/libemu_pocketforge.so").touch()
            (lab / "build/SHA256SUMS").write_text(preflight.digest(lab / "build/libemu_pocketforge.so"))
            with patch.object(preflight, "LAB", lab), patch.object(preflight, "HERE", lab / "x/y/z"), \
                 patch.object(preflight.sys, "platform", "darwin"), patch.object(preflight.sys, "argv", ["preflight"]), \
                 patch.object(preflight.runpy, "run_path", return_value={"audit": Mock()}), \
                 patch.object(preflight.subprocess, "run") as run:
                preflight.HERE.mkdir(parents=True)
                (lab / "build").rename(preflight.HERE / "build")
                with self.assertRaisesRegex(SystemExit, "invalid or missing"):
                    preflight.main()
                self.assertEqual(run.call_count, 2)
                attach, detach = [c[0][0] for c in run.call_args_list]
                self.assertEqual(attach[:3], ["hdiutil", "attach", "-readonly"])
                self.assertEqual(attach[-1], str(lab / "decoded.img"))
                self.assertEqual(detach, ["hdiutil", "detach", attach[5]])
                run.reset_mock()
                (lab / "decoded.img").unlink()
                (lab / "decoded.img").symlink_to(preflight.HERE / "build/SHA256SUMS")
                with self.assertRaisesRegex(SystemExit, "regular local"):
                    preflight.main()
                run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
