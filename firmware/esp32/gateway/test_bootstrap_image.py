import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from bootstrap_image import prepare

class BootstrapIntegration(unittest.TestCase):
    def test_factory_image(self):
        generator=Path(os.environ["IDF_PATH"])/"components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py"
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)
            subprocess.run([sys.executable,str(generator),"generate-key","--keyfile","keys.bin","--outdir",str(root)],check=True)
            keys=root/"keys"/"keys.bin"
            if not keys.exists():
                keys=root/"keys.bin"
            ca=root/"ca.pem"
            subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=BootstrapTest","-addext","basicConstraints=critical,CA:TRUE","-keyout",str(root/"ca.key"),"-out",str(ca)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
            output=root/"nvs.bin"
            auth=bytes(range(32))
            aead=bytes(range(32,64))
            prepare(generator,keys,ca.read_bytes(),auth,aead,output)
            self.assertEqual(output.stat().st_size,0x5000)
            self.assertEqual(output.stat().st_mode & 0o777,0o600)
            self.assertNotIn(auth,output.read_bytes())
            self.assertNotIn(aead,output.read_bytes())
            with self.assertRaises(FileExistsError):
                prepare(generator,keys,ca.read_bytes(),auth,aead,output)
            with self.assertRaises(ValueError):
                prepare(generator,keys,ca.read_bytes(),auth,auth,root/"bad.bin")
            self.assertFalse((root/"bad.bin").exists())

if __name__=="__main__":
    unittest.main()
