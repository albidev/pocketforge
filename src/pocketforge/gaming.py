"""Read-only ROM discovery; no archive extraction or emulator execution."""
from pathlib import Path
import re
import hashlib
from collections import Counter

SYSTEMS = {
    "GBA": ("gba", {".gba", ".zip", ".7z"}),
    "GB": ("gb", {".gb", ".zip", ".7z"}),
    "GBC": ("gbc", {".gbc", ".zip", ".7z"}),
    "FC": ("nes", {".nes", ".zip", ".7z"}),
    "SFC": ("snes", {".sfc", ".smc", ".zip", ".7z"}),
    "MD": ("megadrive", {".md", ".gen", ".bin", ".zip", ".7z"}),
    "MAME": ("arcade", {".zip", ".7z"}),
    "PCE": ("pce", {".pce", ".zip", ".7z"}),
    "ATARI": ("atari", {".a26", ".a52", ".a78", ".atr", ".bin", ".zip", ".7z"}),
    "SMS": ("sms", {".sms", ".zip", ".7z"}),
    "GG": ("gamegear", {".gg", ".zip", ".7z"}),
    "NGPC": ("ngpc", {".ngp", ".ngc", ".zip", ".7z"}),
    "WSC": ("wonderswan", {".ws", ".wsc", ".zip", ".7z"}),
    "PS": ("ps1", {".cue", ".chd", ".pbp", ".iso", ".m3u"}),
}

def scan(root, *, hashes=False):
    root = Path(root).resolve(strict=True)
    if not root.is_dir():
        raise ValueError("ROM root must be a directory")
    games = []
    for base in (root, root / "roms"):
        if base.is_symlink() or not base.is_dir():
            continue
        for folder in sorted(base.iterdir()):
            spec = SYSTEMS.get(folder.name.upper())
            if not spec or folder.is_symlink() or not folder.is_dir():
                continue
            system, extensions = spec
            for path in sorted(folder.iterdir()):
                if path.is_symlink() or not path.is_file() or path.suffix.lower() not in extensions:
                    continue
                if path.stem.lower() == "dummy":
                    continue
                item={"system":system,"title":path.stem,"path":path.relative_to(root).as_posix(), **metadata(path.stem)}
                if hashes:
                    with path.open("rb") as stream:
                        item["sha256"]=hashlib.file_digest(stream,"sha256").hexdigest()
                games.append(item)
    return sorted(games,key=lambda g:(g["system"],g["title"].casefold(),g["path"]))

REGIONS={"usa":"USA","europe":"Europe","japan":"Japan","world":"World","china":"China","asia":"Asia"}
LANGUAGES={"en":"English","english":"English","ja":"Japanese","japanese":"Japanese","zh":"Chinese","chinese":"Chinese","fr":"French","de":"German","es":"Spanish","it":"Italian"}

def tag_tokens(tag):
    parts = [t.strip().lower() for t in tag.split(",")]
    if len(parts)==1 and "-" in tag:
        candidate = [t.strip().lower() for t in tag.split("-")]
        if all(t in LANGUAGES for t in candidate):
            return candidate
    return parts

def metadata(title):
    tags=re.findall(r"\(([^()]*)\)",title)
    tokens=[t for tag in tags for t in tag_tokens(tag)]
    regions=sorted({REGIONS[t] for t in tokens if t in REGIONS})
    languages=sorted({LANGUAGES[t] for t in tokens if t in LANGUAGES})
    clean=re.sub(r"\s*\(([^()]*)\)",lambda m: "" if all(t in REGIONS or t in LANGUAGES for t in tag_tokens(m[1])) else m[0],title).strip()
    rank=0 if "English" in languages else 3 if languages else 1 if set(regions)&{"USA","Europe","World"} else 2
    return {"display_title":clean or title,"regions":regions,"languages":languages,"english_rank":rank}

def statistics(games):
    counts=Counter(g["sha256"] for g in games if "sha256" in g)
    return {"total":len(games),"systems":dict(sorted(Counter(g["system"] for g in games).items())),
            "language_unknown":sum(not g["languages"] for g in games),
            "english_tagged":sum("English" in g["languages"] for g in games),
            "hashed":sum("sha256" in g for g in games),
            "identical_file_groups":sum(v>1 for v in counts.values())}
