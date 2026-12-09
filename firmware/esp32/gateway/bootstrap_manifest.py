"""Validate owner-supplied bootstrap inputs locally; does not flash or export keys."""
import argparse
import getpass
import hashlib
from pathlib import Path
from cryptography import x509

def validate(auth,aead,ca):
    if len(auth)!=32 or len(aead)!=32 or not any(auth) or not any(aead) or auth==aead:
        raise ValueError("two distinct nonzero 256-bit keys required")
    if not ca or len(ca)>8192:
        raise ValueError("invalid CA size")
    certs=x509.load_pem_x509_certificates(ca)
    if not certs:
        raise ValueError("no CA certificates")
    for cert in certs:
        if not cert.extensions.get_extension_for_class(x509.BasicConstraints).value.ca:
            raise ValueError("certificate is not a CA")
    return hashlib.sha256(ca).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ca",type=Path)
    args=parser.parse_args()
    auth=bytes.fromhex(getpass.getpass("Owner HMAC key (hex): "))
    aead=bytes.fromhex(getpass.getpass("Owner AES key (hex): "))
    ca=args.ca.read_bytes()
    if not ca.endswith(b"\0"):
        fingerprint=validate(auth,aead,ca)
        if len(ca)+1>8192:
            raise ValueError("CA exceeds firmware buffer with terminator")
    else:
        raise ValueError("provide a normal PEM file without NUL")
    print("CA SHA256:",fingerprint)
    print("Inputs validated only; no device changes performed.")

if __name__=="__main__":
    main()
