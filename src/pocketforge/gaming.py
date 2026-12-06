"""Read-only ROM discovery; no archive extraction or emulator execution."""
from pathlib import Path

SYSTEMS = {
    "GBA": ("gba", {".gba", ".zip", ".7z"}),
    "GB": ("gb", {".gb", ".zip", ".7z"}),
    "GBC": ("gbc", {".gbc", ".zip", ".7z"}),
    "FC": ("nes", {".nes", ".zip", ".7z"}),
    "SFC": ("snes", {".sfc", ".smc", ".zip", ".7z"}),
    "MD": ("megadrive", {".md", ".gen", ".bin", ".zip", ".7z"}),
    "MAME": ("arcade", {".zip", ".7z"}),
    "PS": ("ps1", {".cue", ".chd", ".pbp", ".iso", ".m3u"}),
}

def scan(root):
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
                games.append({"system":system,"title":path.stem,"path":path.relative_to(root).as_posix()})
    return sorted(games,key=lambda g:(g["system"],g["title"].casefold(),g["path"]))
