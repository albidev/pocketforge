import unittest
import hmac
import hashlib
from clock_cli import sync

class ClockTest(unittest.TestCase):
    def test_domain_and_epoch(self):
        nonce=bytes(range(32))
        key=b"k"*32
        calls=[]
        def exchange(cmd):
            calls.append(cmd)
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT CHALLENGE": return "CHALLENGE "+nonce.hex()
            expected=hmac.new(key,b"PF-CLOCK-SYNC-V1"+nonce+b"1800000000",hashlib.sha256).hexdigest()
            self.assertEqual(cmd,"VAULT TIME 1800000000 "+expected)
            return "OK CLOCK"
        sync(exchange,key,lambda:1800000000)
        self.assertEqual(len(calls),3)
    def test_bad_challenge(self):
        calls=[]
        def exchange(cmd):
            calls.append(cmd)
            return "OK 1" if cmd=="HELLO 1" else "CHALLENGE invalid"
        with self.assertRaises(RuntimeError): sync(exchange,b"k"*32)
        self.assertEqual(len(calls),2)
    def test_no_retry(self):
        calls=[]
        def exchange(cmd):
            calls.append(cmd)
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT CHALLENGE": return "CHALLENGE "+"ab"*32
            return "ERR CLOCK"
        with self.assertRaises(RuntimeError): sync(exchange,b"k"*32,lambda:1800000000)
        self.assertEqual(len(calls),3)
