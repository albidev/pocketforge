"""Provision a credential over local USB using a pre-established AES key."""
import argparse
import getpass
import re
import secrets
import hmac

def derive(key, domain, client, device):
    return hmac.digest(hmac.digest(key, domain, 'sha256'), client+device, 'sha256')

def provision(exchange, reference, key, secret):
    from cryptography.hazmat.primitives.ciphers.aead import AESGCM
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,15}", reference):
        raise ValueError("invalid credential reference")
    if len(key)!=32 or not any(key) or not 1<=len(secret)<=256:
        raise ValueError("invalid key or credential length")
    if exchange("HELLO 1")!="OK 1" or exchange("VAULT STATUS")!="VAULT PROTECTED":
        raise RuntimeError("protected vault unavailable")
    client=secrets.token_bytes(32)
    response=exchange("VAULT CHALLENGE2 "+client.hex())
    if not re.fullmatch(r"CHALLENGE [0-9a-f]{64}",response):
        raise RuntimeError("challenge rejected")
    device=bytes.fromhex(response[10:])
    proof=exchange("VAULT PROOF2")
    if not re.fullmatch(r"PROOF [0-9a-f]{64}",proof) or not hmac.compare_digest(bytes.fromhex(proof[6:]),derive(key,b"PF-DEVICE-PROOF-V2",client,device)):
        raise RuntimeError("device authentication failed")
    nonce=derive(key,b"PF-DEVICE-IV-V2",client,device)
    aad=b"PF-VAULT-PUT-V1\0"+nonce+reference.encode("ascii").ljust(16,b"\0")
    envelope=AESGCM(key).encrypt(nonce[:12],secret,aad)
    def stage(command):
        if exchange(command)!="OK VAULT":
            raise RuntimeError("staging rejected; cancel or reconnect")
    stage(f"VAULT BEGIN {reference} {len(envelope)}")
    for offset in range(0,len(envelope),32):
        stage(f"VAULT DATA {offset} {envelope[offset:offset+32].hex()}")
    try:
        result=exchange("VAULT SAVE")
    except Exception:
        raise RuntimeError("save outcome unknown; do not retry automatically") from None
    if result!="OK VAULT":
        raise RuntimeError("save not confirmed; do not retry automatically")

def main():
    import serial
    from setup_cli import exchange
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("device")
    parser.add_argument("reference")
    args=parser.parse_args()
    key=bytes.fromhex(getpass.getpass("Provisioned AES key (hex): "))
    if args.reference=="wifi_config":
        ssid=input("Wi-Fi SSID: ").encode("ascii")
        password=getpass.getpass("Wi-Fi password: ").encode("ascii")
        if not 1<=len(ssid)<=32 or not 8<=len(password)<=63 or any(not 32<=c<=126 for c in ssid+password):
            raise ValueError("invalid Wi-Fi configuration")
        secret=ssid+b"\x00"+password
    else:
        secret=getpass.getpass("Credential: ").encode("utf-8")
    with serial.Serial(args.device,115200,timeout=5,write_timeout=5,exclusive=True) as port:
        port.reset_input_buffer()
        provision(lambda cmd:exchange(port,cmd),args.reference,key,secret)
    print("Configuration saved; reboot required." if args.reference=="wifi_config" else "Credential saved.")

if __name__=="__main__":
    main()
