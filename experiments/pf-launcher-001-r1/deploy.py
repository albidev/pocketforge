#!/usr/bin/env python3
"""Mac-only catalog sidecar + core experiment; dry-run unless approved."""
import argparse
import hashlib
import os
from pathlib import Path
import plistlib
import re
import subprocess
import tempfile

# Exact R0 build hash required; do not assume installed version from UI label.
BASELINE = {
    'cubegm/cores/config.xml': '70c62ef663fb807467e41a39c567234bfa762c43e3d4aa5e2841766da8de0890',
    'cubegm/cores/filelist.xml': 'e804e24fd9602fb36560b132382a27e8c6c0f7210ce5659f655abbfbb4083ef2',
    'FC/filelist.csv': 'db140e03dfe986598bdd449d07e14127139e5774533565921d9661d9616c63fb',
    'SFC/filelist.csv': 'd919926d99a0733b09ea4473df8c4a90808c7a53fc077b4653dee768990477d7',
    'FC/PocketForge.nes': '1f3040b36605020b6140ab90ee770341d8ca61ef55e977e0a113a86e07a7b6b8',
}
EXPORTS = set('retro_'+x for x in '''api_version cheat_reset cheat_set deinit get_memory_data get_memory_size get_region get_system_av_info get_system_info init load_game load_game_special reset run serialize serialize_size set_audio_sample set_audio_sample_batch set_controller_port_device set_environment set_input_poll set_input_state set_video_refresh unload_game unserialize'''.split())

def require(ok, message):
    if not ok:
        raise SystemExit('STOP: '+message)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def run(*args):
    return subprocess.check_output(args, text=True)

def info(path):
    return plistlib.loads(subprocess.check_output(['diskutil','info','-plist',str(path)]))

def audit(candidate, stock):
    llvm = Path(run('brew','--prefix','llvm').strip())/'bin/llvm-readelf'
    report = run(str(llvm),'-h','-A','-d','-V','--dyn-syms','--wide',str(candidate))
    for token in ('ELF32','little endian','DYN','MIPS','o32','Hard float (double precision)','GPR size: 32','CPR1 size: 32'):
        require(token in report, 'ELF ABI missing '+token)
    flags = re.search(r'^\s*Flags:\s+(0x[0-9a-fA-F]+)', report, re.M)
    allowed = {'0x50001007':'MIPS32','0x70001007':'MIPS32r2'}
    require(flags and flags.group(1) in allowed, 'unsupported ELF flags')
    isa=allowed[flags.group(1)]
    require(re.search(r'^ISA:\s+'+isa+r'\s*$',report,re.M),'ISA mismatch')
    if isa=='MIPS32r2':
        require(re.search(r'^ISA:\s+MIPS32r2\s*$',run(str(llvm),'-h','-A',str(stock)),re.M),'stock libc MIPS32r2 not confirmed')
    require(re.findall(r'\(NEEDED\).*?\[([^]]+)\]',report)==['libc.so.6'],'unexpected dynamic dependencies')
    imports=set(); exports=set()
    for line in report.splitlines():
        match=re.match(r'^\s*\d+:\s+[0-9a-fA-F]+\s+\d+\s+\S+\s+(GLOBAL|WEAK)\s+\S+\s+(\S+)\s+(\S+)',line)
        if not match: continue
        bind,ndx,name=match.groups()
        if ndx=='UND':
            require(re.fullmatch(r'\w+@GLIBC_\d+\.\d+(?:\.\d+)?',name) is not None,'unversioned/unexpected import '+name)
            imports.add(name)
        else: exports.add(name)
    require(exports==EXPORTS,'unexpected exported symbol set: '+str(sorted(exports^EXPORTS)))
    require(imports,'no imports parsed')
    stock_symbols=run(str(llvm),'--dyn-syms','--wide',str(stock))
    available=set()
    for line in stock_symbols.splitlines():
        m=re.match(r'^\s*\d+:\s+[0-9a-fA-F]+\s+\d+\s+\S+\s+(GLOBAL|WEAK)\s+\S+\s+(\S+)\s+(\S+)',line)
        if m and m.group(2)!='UND': available.add(m.group(3).replace('@@','@'))
    for symbol in sorted(imports):
        require(symbol in available,'stock libc missing '+symbol)
        print('[OK] stock import',symbol)
    print('[OK] ELF / versioned imports / 25 exports')

def write_verified(path,data,expected):
    tmp=path.with_name(path.name+'.pf-tmp')
    with tmp.open('xb') as f:
        f.write(data);f.flush();os.fsync(f.fileno())
    require(sha(tmp)==expected,'temporary file verification failed')
    os.replace(tmp,path)
    require(sha(path)==expected,'readback mismatch')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    group=parser.add_mutually_exclusive_group()
    group.add_argument('--apply',action='store_true');group.add_argument('--rollback',action='store_true')
    args=parser.parse_args()
    base=Path(__file__).resolve().parent
    lab=Path.home()/'Projects/r36s-lab'
    sd=Path('/Volumes/PFGAMING'); src=base/'build/libemu_pocketforge.so'; dst=sd/'cubegm/cores/libemu_pocketforge.so'
    side=sd/'cubegm/cores/pocketforge.pfc'; catalog=base/'build/games.pfc'
    stock=Path('/Volumes/NO NAME/cubegm/lib/libc.so.6')
    previous=base.parent/'pf-launcher-001'/'build'
    def recorded(path,stamp):
        require(path.is_file() and stamp.is_file(),'missing artifact or hash: '+str(path))
        expected=stamp.read_text().strip()
        require(re.fullmatch(r'[0-9a-f]{64}',expected) and sha(path)==expected,'artifact hash mismatch: '+str(path))
        return expected
    old=recorded(previous/'libemu_pocketforge.so',previous/'candidate.sha256')
    new=recorded(src,base/'build/candidate.sha256')
    cat=recorded(catalog,base/'build/games.pfc.sha256')
    require(old!=new,'candidate equals R0')
    def target():
        v=info(sd);require(v.get('MountPoint')==str(sd) and v.get('Internal') is False and v.get('VolumeName')=='PFGAMING','wrong volume')
        parent=v.get('ParentWholeDisk') or v.get('PartOfWhole');require(parent,'missing parent')
        w=info('/dev/'+parent);require(w.get('WholeDisk') is True and w.get('Internal') is False and w.get('TotalSize')==31266439168,'wrong physical disk')
        for path,expected in BASELINE.items():require(sha(sd/path)==expected,'baseline mismatch: '+path)
        require(sha(dst)==(new if args.rollback else old),'installed core hash mismatch')
        if args.rollback:require(side.is_file() and sha(side)==cat,'catalog mismatch')
        else:require(not side.exists(),'catalog sidecar already exists')
        for path in (side,dst):require(not path.with_name(path.name+'.pf-tmp').exists(),'temporary file exists: '+str(path))
        return parent
    parent=target();print('[OK] target',parent);print('[OK] R0:',old);print('[OK] R1:',new);print('[OK] catalog:',cat)
    if not args.rollback:audit(src,stock)
    if not (args.apply or args.rollback):print('[OK] DRY RUN ONLY - no writes');return
    require(input('Type APPLY for controlled '+('rollback' if args.rollback else 'R1 trial')+': ')=='APPLY','cancelled')
    require(target()==parent and sha(src)==new and sha(catalog)==cat and sha(previous/'libemu_pocketforge.so')==old,'target/artifact changed')
    backup=Path(tempfile.mkdtemp(prefix='pf-launcher-001-r1-rollback.',dir=lab/'staging'))
    (backup/dst.name).write_bytes(dst.read_bytes());require(sha(backup/dst.name)==(new if args.rollback else old),'backup mismatch')
    if args.rollback:
        (backup/side.name).write_bytes(side.read_bytes());require(sha(backup/side.name)==cat,'catalog backup mismatch')
    print('[OK] Backup:',backup,flush=True)
    try:
        if args.rollback:
            write_verified(dst,(previous/'libemu_pocketforge.so').read_bytes(),old);side.unlink()
        else:
            write_verified(side,catalog.read_bytes(),cat)
            write_verified(dst,src.read_bytes(),new)
        subprocess.run(['sync'],check=True)
        require(sha(dst)==(old if args.rollback else new),'core final readback mismatch')
        require(not side.exists() if args.rollback else sha(side)==cat,'catalog final readback mismatch')
        for path,expected in BASELINE.items():require(sha(sd/path)==expected,'unexpected changed baseline: '+path)
    except (Exception,SystemExit):
        print('STOP: deployment incomplete; do not boot. Backup:',backup,flush=True)
        raise
    print('[OK] R0 RESTORED' if args.rollback else '[OK] R1 DEPLOYED; stock catalog/ROM unchanged')
    print('[OK] Eject /dev/'+parent)

if __name__=='__main__':main()
