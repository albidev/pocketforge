#!/usr/bin/env python3
"""Extract exact reviewed SDK from local Git object database, no network or checkout changes."""
import argparse, io, pathlib, subprocess, tarfile
PIN='e93c23b3604520a60b532ffd5f6c9e108b0661ee'
base=pathlib.Path(__file__).resolve().parent
p=argparse.ArgumentParser(description=__doc__);p.add_argument('repo',type=pathlib.Path);a=p.parse_args()
if (base/'upstream').exists(): raise SystemExit('STOP: upstream exists; use fresh package directory (do not overwrite)')
cmd=['git','-C',str(a.repo)]
if subprocess.check_output(cmd+['rev-parse',PIN+'^{commit}'],text=True).strip()!=PIN: raise SystemExit('wrong SDK revision')
raw=subprocess.check_output(cmd+['archive','--format=tar',PIN,'sdk/include','sdk/src','src/pocketforge'])
out=base/'upstream';out.mkdir()
with tarfile.open(fileobj=io.BytesIO(raw)) as t:
    for m in t.getmembers():
        path=pathlib.PurePosixPath(m.name)
        if path.is_absolute() or '..' in path.parts or not path.parts or path.parts[0] not in ('sdk','src') or not (m.isfile() or m.isdir()): raise SystemExit('unexpected archive entry: '+m.name)
        dest=out.joinpath(*path.parts)
        if m.isdir(): dest.mkdir(parents=True,exist_ok=True)
        else:
            dest.parent.mkdir(parents=True,exist_ok=True)
            with dest.open('xb') as f: f.write(t.extractfile(m).read())
(out/'REVISION').write_text(PIN+'\n')
print('[OK] Exact SDK extracted:',PIN)
