#!/usr/bin/env python3
"""Compile an actual local SD inventory using the pinned upstream scanner/compiler."""
import argparse, hashlib, sys
from pathlib import Path
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE/'upstream/src'))
from pocketforge.gaming import scan
from pocketforge.catalog import compile_catalog,read_catalog
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--fixture',action='store_true');p.add_argument('--sd',type=Path)
a=p.parse_args()
if a.fixture == bool(a.sd): p.error('choose --fixture or --sd')
if a.fixture:
    games=[{'system':'arcade','title':'Example Alpha','path':'MAME/alpha.zip'}, {'system':'arcade','title':'Example Beta','path':'MAME/beta.zip'}, {'system':'nes','title':'Example NES','path':'FC/sample.nes'}]
    name='fixture.pfc'
else:
    if a.sd.resolve()!=Path('/Volumes/PFGAMING'): raise SystemExit('STOP: expected experimental PFGAMING')
    games=[g for g in scan(a.sd) if g['path'].casefold()!='fc/pocketforge.nes' and not Path(g['path']).name.startswith('.')]
    name='games.pfc'
    if not games: raise SystemExit('STOP: no supported ROM files found')
if len(games)>16384: raise SystemExit('STOP: match capacity exceeded')
data=compile_catalog(games); rows=read_catalog(data)
assert len(rows)==len(games)
out=BASE/'build'/name;out.parent.mkdir(exist_ok=True)
if out.exists() and out.read_bytes()!=data: raise SystemExit('STOP: existing catalog differs; preserve it and use fresh build')
if not out.exists():
    with out.open('xb') as f:f.write(data)
(out.parent/(name+'.sha256')).write_text(hashlib.sha256(data).hexdigest()+'\n')
from collections import Counter
print('[OK]',name,len(rows),'records',len(data),'bytes')
print(dict(sorted(Counter(g['system'] for g in rows).items())))
