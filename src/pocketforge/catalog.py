"""PFC1 portable little-endian catalog."""
import struct
from pathlib import Path
from .gaming import SYSTEMS, metadata

SYSTEM_IDS = tuple(sorted(v[0] for v in SYSTEMS.values()))

def compile_catalog(games):
    if not isinstance(games,list):
        raise ValueError("Expected game list")
    records=[]; pool=bytearray(); seen=set()
    for g in games:
        if not isinstance(g,dict) or not all(isinstance(g.get(k),str) for k in ("system","title","path")):
            raise ValueError("Invalid game record")
        path=g["path"]
        if any(p in ("",".","..") for p in path.split("/")) or any(c in path for c in ("\\","\0",":")) or path in seen:
            raise ValueError("Invalid or duplicate path")
        seen.add(path)
        if g["system"] not in SYSTEM_IDS:
            raise ValueError("Unknown system")
        m=metadata(g["title"])
        records.append((g,m))
    records.sort(key=lambda r:(SYSTEM_IDS.index(r[0]["system"]),r[1]["english_rank"],r[1]["display_title"].casefold(),r[0]["path"]))
    table=bytearray()
    for g,m in records:
        offsets=[]
        for value in (m["display_title"],g["path"]):
            if "\0" in value: raise ValueError("NUL in string")
            offsets.append(len(pool))
            pool.extend(value.encode("utf-8")+b"\0")
        table.extend(struct.pack("<IIII",SYSTEM_IDS.index(g["system"]),m["english_rank"],*offsets))
    return struct.pack("<4sIII",b"PFC1",len(records),16+len(table),len(pool))+table+pool

def write_catalog(games,output):
    data=compile_catalog(games)
    with Path(output).open("xb") as f:
        f.write(data)
    return {"records":len(games),"bytes":len(data),"output":str(output)}
