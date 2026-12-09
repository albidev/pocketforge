import io
import unittest
from simulator import serve

class SimulatorTests(unittest.TestCase):
    def test_frames(self):
        src = io.BytesIO(b'HELLO 1\nSTATUS\nHELLO 2\nRUN\n' + b'A'*129 + b'\n\x00\nSTATUS\npartial')
        dst = io.BytesIO()
        serve(src, dst)
        self.assertEqual(dst.getvalue(), b'OK 1\nSTATUS OFFLINE\nERR VERSION\nERR COMMAND\nERR FRAME\nERR FRAME\nSTATUS OFFLINE\n')

if __name__ == '__main__':
    unittest.main()
