"""GUI-free checks of the desktop e2e oracle logic (tests/e2e/launcher_cua.py).

Guards against false passes: a wrong startup frame, a wrong sequence number, extra
trace lines, and a platform walk that never opens some platforms. Needs
build/launcher-snap (built by `make test-launcher`); skipped otherwise.
"""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests" / "e2e"))
import launcher_cua as e2e  # noqa: E402

BROWSER = ROOT / "tests" / "fixtures" / "catalog" / "browser.pfc"


@unittest.skipUnless(e2e.SNAP.exists(), "build/launcher-snap not built")
class OracleTests(unittest.TestCase):
    def test_attach_on_atari(self):
        catalog = BROWSER.with_name("golden.pfc")
        early = e2e.oracle(catalog, "GADA")
        self.assertEqual((early["screen"], early["platform"]), ("games", "1"))
        self.assertEqual(e2e.oracle(catalog, "ADGA"), early)

    def frame(self, step, prefix, action):
        row = dict(e2e.oracle(BROWSER, prefix))
        row.update(seq=str(step), action=action)
        return row

    def test_matching_frames_pass(self):
        failures = []
        e2e.check_frame("t", 0, "", self.frame(0, "", "start"), "start", BROWSER, failures)
        e2e.check_frame("t", 1, "A", self.frame(1, "A", "accept"), "accept", BROWSER, failures)
        self.assertEqual(failures, [])

    def test_wrong_startup_hash_fails(self):
        row = self.frame(0, "", "start")
        row["hash"] = "00000000"
        failures = []
        e2e.check_frame("t", 0, "", row, "start", BROWSER, failures)
        self.assertTrue(any("hash" in f for f in failures))

    def test_wrong_sequence_and_action_fail(self):
        row = self.frame(2, "A", "accept")
        failures = []
        e2e.check_frame("t", 1, "A", row, "back", BROWSER, failures)
        self.assertTrue(any("seq" in f for f in failures))
        self.assertTrue(any("action" in f for f in failures))

    def test_trailing_lines_fail(self):
        rows = [{}, {}, {}]
        self.assertEqual(e2e.check_line_count("t", rows, "AB"), [])
        self.assertEqual(len(e2e.check_line_count("t", rows + [{}], "AB")), 1)

    def test_walk_covers_every_non_empty_platform(self):
        counts = e2e.platform_counts(BROWSER)
        walk = e2e.all_platforms_walk(counts)
        rows = [e2e.oracle(BROWSER, walk[:i]) for i in range(len(walk) + 1)]
        self.assertEqual(e2e.walk_coverage("walk", counts, rows), [])
        self.assertEqual(rows[-1]["screen"], "home")

    def test_naive_walk_is_rejected(self):
        counts = e2e.platform_counts(BROWSER)
        naive = "A" + "ARRLBD" * 13
        rows = [e2e.oracle(BROWSER, naive[:i]) for i in range(len(naive) + 1)]
        self.assertTrue(e2e.walk_coverage("naive", counts, rows))


if __name__ == "__main__":
    unittest.main()
