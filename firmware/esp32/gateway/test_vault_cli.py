import unittest
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from vault_cli import provision, derive

class VaultTest(unittest.TestCase):
    def test_roundtrip(self):
        key=bytes(range(32))
        device=bytes(range(32))
        nonce=None
        secret=b"x"*256
        chunks=[]
        proof=None
        def exchange(cmd):
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT STATUS": return "VAULT PROTECTED"
            nonlocal nonce, proof
            if cmd.startswith("VAULT CHALLENGE2 "):
                client=bytes.fromhex(cmd.split()[2])
                nonce=derive(key,b"PF-DEVICE-IV-V2",client,device)
                proof=derive(key,b"PF-DEVICE-PROOF-V2",client,device)
                return "CHALLENGE "+device.hex()
            if cmd=="VAULT PROOF2": return "PROOF "+proof.hex()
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
        proof=None
        def exchange(cmd):
            nonlocal proof
            calls.append(cmd)
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT STATUS": return "VAULT PROTECTED"
            if cmd.startswith("VAULT CHALLENGE2 "):
                proof=derive(b"k"*32,b"PF-DEVICE-PROOF-V2",bytes.fromhex(cmd.split()[2]),b"\x01"*32)
                return "CHALLENGE "+"01"*32
            if cmd=="VAULT PROOF2": return "PROOF "+proof.hex()
            if cmd=="VAULT SAVE": raise TimeoutError()
            return "OK VAULT"
        with self.assertRaisesRegex(RuntimeError,"unknown"): provision(exchange,"hermes",b"k"*32,b"secret")
        self.assertEqual(calls.count("VAULT SAVE"),1)

    def test_bad_proof(self):
        calls=[]
        def exchange(cmd):
            calls.append(cmd)
            if cmd=="HELLO 1": return "OK 1"
            if cmd=="VAULT STATUS": return "VAULT PROTECTED"
            if cmd.startswith("VAULT CHALLENGE2 "): return "CHALLENGE "+"01"*32
            if cmd=="VAULT PROOF2": return "PROOF "+"00"*32
            self.fail("credential staging before authentication")
        with self.assertRaisesRegex(RuntimeError,"authentication"): provision(exchange,"hermes",b"k"*32,b"secret")

if __name__=="__main__": unittest.main()
