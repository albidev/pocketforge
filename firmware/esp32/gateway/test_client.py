import unittest
from client import GatewayClient, GatewayError

class ClientTests(unittest.TestCase):
    def test_reconnect(self):
        replies = iter([b'OK 1\n', b'STATUS OFFLINE\n', b'bad\n', b'OK 1\n', b'STATUS ONLINE\n'])
        c = GatewayClient(lambda _: next(replies))
        with self.assertRaises(GatewayError):
            c.status()
        c.handshake()
        self.assertFalse(c.status())
        with self.assertRaises(GatewayError):
            c.status()
        self.assertFalse(c.ready)
        c.handshake()
        self.assertTrue(c.status())

if __name__ == '__main__':
    unittest.main()
