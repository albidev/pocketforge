import unittest
from stock import verify_refs


class References(unittest.TestCase):
    def test_exact_order_and_count(self):
        rows = [
            "inittab 23fe38a970d7a5f575b99893d0cb351a80bd364d7289aebb87e12be7fcaa710e SYSINIT",
            "rcS dc1615df9f2012b20b81ffad8e07e16293039ba7fd897854ca3646d6cfea0c0f START",
            "rcK 29f26aa195e47ceaf9b505961f47227675127ce9837ff1b0139a5b49ba43e266 STOP",
        ]
        verify_refs(rows)
        for bad in [rows[:2], rows[::-1], rows[:2]+["rcK MISSING"],
                    rows[:1]+["rcS "+"0"*64]+rows[2:]]:
            with self.assertRaises(SystemExit):
                verify_refs(bad)


if __name__ == "__main__":
    unittest.main()
