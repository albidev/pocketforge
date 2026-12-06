"""Synthetic transaction rehearsal only. No user-supplied target or SD writer."""
import hashlib
import json
import os
import tempfile
from pathlib import Path
from package import verify
from stage import digest

CONFIG = "cubegm/cores/config.xml"
FILES = "cubegm/cores/filelist.xml"
CORE = "cubegm/cores/libemu_pocketforge.so"
ROM = "FC/PocketForge.nes"

def atomic(path, data):
    fd, name = tempfile.mkstemp(dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(name, path)
    finally:
        if os.path.exists(name):
            os.unlink(name)

def sha(data):
    return hashlib.sha256(data).hexdigest()

class Lab:
    """Owns a fresh temporary tree; never accepts a target path."""
    def __init__(self, bundle):
        self.bundle = Path(bundle).resolve(strict=True)
        self.manifest = verify(self.bundle)
        self.temp = tempfile.TemporaryDirectory(prefix="pf000-lab-")
        self.root = Path(self.temp.name)
        self.original = {}
        for rel in self.manifest["original_sha256"]:
            self.original[rel] = (self.bundle / "original" / rel).read_bytes()
            p = self.root / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(self.original[rel])
        (self.root / "FC").mkdir()
        self.new = {
            CORE: (self.bundle / "candidate.so").read_bytes(),
            ROM: (self.bundle / "preview/PocketForge.nes").read_bytes(),
            CONFIG: (self.bundle / "preview/config.xml").read_bytes(),
            FILES: (self.bundle / "preview/filelist.xml").read_bytes(),
        }
        self.journal = self.root / "journal.json"
        self.record("baseline", [])

    def record(self, state, completed):
        atomic(self.journal, json.dumps({"state": state, "completed": completed}).encode())

    def activate(self, interrupt_after=None):
        for rel, data in self.original.items():
            if digest(self.root / rel) != sha(data):
                raise ValueError("Baseline changed: " + rel)
        for rel in (CORE, ROM):
            if (self.root / rel).exists():
                raise ValueError("Collision: " + rel)
        completed = []
        self.record("applying", completed)
        for rel, data in self.new.items():
            atomic(self.root / rel, data)
            if digest(self.root / rel) != sha(data):
                raise ValueError("Write verification failed")
            completed.append(rel)
            self.record("applying", completed)
            if interrupt_after == len(completed):
                raise InterruptedError("Injected interruption")
        self.record("active", completed)

    def rollback(self):
        # Preflight all paths before touching any; refuse unrelated edits.
        for rel, data in self.original.items():
            actual = digest(self.root / rel)
            allowed = {sha(data)}
            if rel in self.new:
                allowed.add(sha(self.new[rel]))
            if actual not in allowed:
                raise ValueError("Unexpected original change: " + rel)
        for rel in (CORE, ROM):
            p = self.root / rel
            if p.exists() and digest(p) != sha(self.new[rel]):
                raise ValueError("Unexpected new file change: " + rel)
        self.record("rolling-back", [])
        for rel in (FILES, CONFIG):
            atomic(self.root / rel, self.original[rel])
        for rel in (ROM, CORE):
            (self.root / rel).unlink(missing_ok=True)
        for rel, data in self.original.items():
            if digest(self.root / rel) != sha(data):
                raise ValueError("Rollback verification failed")
        self.record("baseline", [])

    def close(self):
        self.temp.cleanup()
