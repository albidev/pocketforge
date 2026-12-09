"""Set gateway time using the owner's pre-established HMAC key."""
import argparse
import getpass
import hashlib
import hmac
import re
import time

def sync(exchange,key,clock=time.time):
    if len(key)!=32 or not any(key):
        raise ValueError("invalid HMAC key")
    if exchange("HELLO 1")!="OK 1":
        raise RuntimeError("handshake failed")
    response=exchange("VAULT CHALLENGE")
    if not re.fullmatch(r"CHALLENGE [0-9a-f]{64}",response):
        raise RuntimeError("challenge rejected")
    epoch=str(int(clock()))
    if not re.fullmatch(r"[0-9]{10}",epoch):
        raise ValueError("invalid clock")
    tag=hmac.new(key,b"PF-CLOCK-SYNC-V1"+bytes.fromhex(response[10:])+epoch.encode("ascii"),hashlib.sha256).hexdigest()
    if exchange(f"VAULT TIME {epoch} {tag}")!="OK CLOCK":
        raise RuntimeError("clock synchronization not confirmed")

def main():
    import serial
    from setup_cli import exchange
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("device")
    args=parser.parse_args()
    key=bytes.fromhex(getpass.getpass("Provisioned HMAC key (hex): "))
    with serial.Serial(args.device,115200,timeout=5,write_timeout=5,exclusive=True) as port:
        port.reset_input_buffer()
        sync(lambda cmd:exchange(port,cmd),key)
    print("Clock synchronized.")

if __name__=="__main__":
    main()
