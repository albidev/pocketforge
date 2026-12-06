import unittest
from audit import audit, REQUIRED

class AuditTests(unittest.TestCase):
    def test_exports(self):
        candidate = "\n".join("00000100 T " + s for s in REQUIRED)
        stock = candidate + "\n00000200 T retro_SetFrameSkip\n00000300 T check_encrypty"
        result = audit(candidate, stock)
        self.assertEqual(result["missing_standard"], [])
        self.assertEqual(result["candidate_extra"], [])
        self.assertEqual(result["stock_only_retro"], ["retro_SetFrameSkip"])
        self.assertEqual(result["vendor_compatibility"], "unverified")
        self.assertEqual(audit("", stock)["missing_standard"], sorted(REQUIRED))
        self.assertEqual(audit(candidate + "\n00000100 T unexpected")["candidate_extra"], ["unexpected"])
