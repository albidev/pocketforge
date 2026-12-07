import unittest
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from vault_cli import provision

class VaultTest(unittest.TestCase):
    def test_roundtrip(self):
        key=bytes(range(32))
        nonce=bytes(range(32))
        secret=b"x"*256
        chunks=[]
        def exchange(cmd):
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT STATUS": return "VAULT PROTECTED"
            if cmd=="VAULT CHALLENGE": return "CHALLENGE "+nonce.hex()
            if cmd.startswith("VAULT DATA "):
                _,_,offset,data=cmd.split()
                self.assertEqual(int(offset),sum(map(len,chunks)))
                chunks.append(bytes.fromhex(data))
            return "OK VAULT"
        provision(exchange,"hermes",key,secret)
        aad=b"PF-VAULT-PUT-V1\0"+nonce+b"hermes".ljust(16,b"\0")
        self.assertEqual(AESGCM(key).decrypt(nonce[:12],b"".join(chunks),aad),secret)
    def test_disabled(self):
        calls=[]
        def exchange(cmd):
            calls.append(cmd)
            return "OK 1" if cmd=="HELLO 1" else "VAULT UNAVAILABLE"
        with self.assertRaises(RuntimeError): provision(exchange,"hermes",b"k"*32,b"secret")
        self.assertEqual(calls,["HELLO 1","VAULT STATUS"])
    def test_unknown_save(self):
        calls=[]
        def exchange(cmd):
            calls.append(cmd)
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT STATUS": return "VAULT PROTECTED"
            if cmd=="VAULT CHALLENGE": return "CHALLENGE "+"01"*32
            if cmd=="VAULT SAVE": raise TimeoutError()
            return "OK VAULT"
        with self.assertRaisesRegex(RuntimeError,"unknown"): provision(exchange,"hermes",b"k"*32,b"secret")
        self.assertEqual(calls.count("VAULT SAVE"),1)

if __name__=="__main__": unittest.main()
