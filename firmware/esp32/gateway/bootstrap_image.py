"""Offline factory image preparation only. Never flashes a device."""
import argparse
import csv
import getpass
import os
from pathlib import Path
import subprocess
import tempfile
from bootstrap_manifest import validate

def prepare(generator, keys, ca, auth, aead, output):
    validate(auth,aead,ca)
    if len(ca)+1>8192 or b"\0" in ca:
        raise ValueError("invalid PEM length or embedded NUL")
    if not keys.is_file() or keys.stat().st_size!=4096:
        raise ValueError("expected existing device-specific 4096-byte NVS key partition image")
    if output.exists():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory(prefix="pf-bootstrap-") as directory:
        root=Path(directory)
        manifest=root/"input.csv"
        image=root/"encrypted.bin"
        with manifest.open("w",newline="") as stream:
            writer=csv.writer(stream)
            writer.writerow(["key","type","encoding","value"])
            writer.writerow(["pf_bootstrap","namespace","",""])
            for name,value in (("auth_v1",auth),("aead_v1",aead),("service_ca_v1",ca+b"\0")):
                writer.writerow([name,"data","hex2bin",value.hex()])
        subprocess.run([os.sys.executable,str(generator.resolve()),"encrypt",str(manifest),str(image),"0x5000","--inputkey",str(keys.resolve())],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        data=image.read_bytes()
        if len(data)!=0x5000:
            raise ValueError("unexpected NVS image size")
        fd=os.open(output,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
        with os.fdopen(fd,"wb") as stream:
            stream.write(data)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator",type=Path,required=True)
    parser.add_argument("--device-nvs-keys",type=Path,required=True)
    parser.add_argument("--ca",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--fresh-device-only",action="store_true",required=True)
    args=parser.parse_args()
    auth=bytes.fromhex(getpass.getpass("Owner HMAC key (hex): "))
    aead=bytes.fromhex(getpass.getpass("Owner AES key (hex): "))
    prepare(args.generator,args.device_nvs_keys,args.ca.read_bytes(),auth,aead,args.output)
    print("Encrypted factory NVS image prepared. No device changes performed.")

if __name__=="__main__":
    main()
