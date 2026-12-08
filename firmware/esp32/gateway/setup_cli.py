"""Local USB setup. Requires pyserial. Never logs credentials or pairing URLs."""
import argparse
import getpass
import ipaddress
import serial

def exchange(port, command):
    raw = command.encode("ascii")
    if len(raw)>128 or any(c<32 or c>126 for c in raw):
        raise ValueError("invalid command frame")
    port.write(raw+b"\n")
    response=port.read_until(b"\n", 263)
    if not response.endswith(b"\n"):
        raise RuntimeError("incomplete response; reconnect before retrying")
    return response[:-1].decode("ascii")

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("device")
    args=parser.parse_args()
    ssid=input("Wi-Fi SSID: ")
    password=getpass.getpass("Wi-Fi password: ")
    ip=ipaddress.IPv4Address(input("Authorized Tailnet IPv4: "))
    if ip not in ipaddress.IPv4Network("100.64.0.0/10"):
        raise ValueError("not a Tailnet IPv4 address")
    service_port=int(input("Service port: "))
    if not 1<=service_port<=65535 or not 1<=len(ssid)<=32 or not 8<=len(password)<=63:
        raise ValueError("invalid configuration")
    if any(not 32<=ord(c)<=126 for c in ssid+password):
        raise ValueError("only printable ASCII supported")
    with serial.Serial(args.device,115200,timeout=5,write_timeout=5,exclusive=True) as port:
        port.reset_input_buffer()
        if exchange(port,"HELLO 1")!="OK 1":
            raise RuntimeError("handshake failed")
        if exchange(port,"CFG MODE")!="CFG DEVELOPMENT":
            raise RuntimeError("legacy provisioning disabled; use protected vault_cli")
        for cmd in ("CFG SSID "+ssid,"CFG PASS "+password,"CFG IP "+str(ip),"CFG PORT "+str(service_port)):
            if exchange(port,cmd)!="OK CONFIG":
                exchange(port,"CFG CANCEL")
                raise RuntimeError("configuration rejected")
        if exchange(port,"CFG SAVE")!="OK REBOOT_REQUIRED":
            raise RuntimeError("save failed")
    print("Configuration saved. Power cycle the ESP32.")

if __name__=="__main__":
    main()
