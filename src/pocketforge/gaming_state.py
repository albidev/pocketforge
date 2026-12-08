"""Favorites and successful-play history store (contract: GAMING_STATE.md)."""
import errno
import os
import re
import stat
import zlib
from dataclasses import dataclass, field, replace
from itertools import count
from pathlib import Path

from . import storage

MAX_FAVORITES = 1000
MAX_HISTORY = 100
MAX_GAME_ID = 1067
MAX_FILE_SIZE = 1179264
SCHEMA_VERSION = 1
OK, EMPTY, FALLBACK, CORRUPT, UNSUPPORTED = (
    "OK", "EMPTY", "FALLBACK", "CORRUPT", "UNSUPPORTED"
)
IO, READ_ONLY, INVALID, OVERFLOW = "IO", "READ_ONLY", "INVALID", "OVERFLOW"
_STATUSES = {OK, EMPTY, FALLBACK, CORRUPT, UNSUPPORTED, IO, READ_ONLY, INVALID, OVERFLOW}
_READ_ONLY_ERRNOS = (errno.EACCES, errno.EPERM, errno.EROFS)


_revisions = count(1)


def _next_revision():
    return next(_revisions) & 0xffffffffffffffff


class GamingStateError(Exception):
    """Store error with a C-compatible ``status`` name."""

    def __init__(self, status, message):
        if status not in _STATUSES:
            raise ValueError("unknown gaming-state status")
        super().__init__(message)
        self.status = status


def _valid_id(game_id):
    # Q07 IDs may contain CR/LF, but one store line cannot carry them (Q07 rejects NUL).
    if not isinstance(game_id, str) or any(c in game_id for c in "\r\n\0"):
        return False
    try:
        if len(game_id.encode("utf-8", "strict")) > MAX_GAME_ID:
            return False
        match = re.fullmatch(
            r"game:v1:([a-z0-9][a-z0-9._-]{0,31}):([0-9]+):(.+)", game_id
        )
        if not match or (len(match.group(2)) > 1 and match.group(2)[0] == "0"):
            return False
        return storage.game_id(
            match.group(1), int(match.group(2)), match.group(3)
        ) == game_id
    except (storage.StorageError, ValueError, UnicodeError):
        return False


def _u32(value, label):
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 0xffffffff:
        raise GamingStateError(INVALID, f"invalid {label}")
    return value


@dataclass
class HistoryEntry:
    play_count: int
    last_seq: int
    game_id: str


@dataclass
class GamingState:
    generation: int = 0
    next_seq: int = 1
    favorites: list = field(default_factory=list)
    history: list = field(default_factory=list)
    revision: int = field(default_factory=_next_revision, init=False, compare=False, repr=False)

    def __post_init__(self):
        # Leave malformed inputs for the existing INVALID checks on store operations.
        if isinstance(self.favorites, list):
            self.favorites = list(self.favorites)
        if isinstance(self.history, list):
            self.history = [
                HistoryEntry(entry.play_count, entry.last_seq, entry.game_id)
                if isinstance(entry, HistoryEntry) else entry
                for entry in self.history
            ]

    def __copy__(self):
        return replace(self)

    def is_favorite(self, game_id):
        favorites = self.favorites
        return (_valid_id(game_id) and isinstance(favorites, list)
                and len(favorites) <= MAX_FAVORITES and game_id in favorites)

    def set_favorite(self, game_id, enabled):
        if not _valid_id(game_id) or not isinstance(enabled, bool):
            raise GamingStateError(INVALID, "invalid favorite arguments")
        _validate_state(self)
        if enabled and game_id not in self.favorites:
            if len(self.favorites) >= MAX_FAVORITES:
                raise GamingStateError(INVALID, "favorite limit reached")
            self.favorites.append(game_id)
            self.favorites.sort(key=lambda value: value.encode("utf-8"))
        elif not enabled and game_id in self.favorites:
            self.favorites.remove(game_id)
        else:
            return
        self.revision = _next_revision()

    def record_play(self, game_id, outcome):
        if (not _valid_id(game_id) or outcome not in ("SUCCESS", "FAILED", "CANCELLED")
                or isinstance(self.next_seq, bool) or not isinstance(self.next_seq, int)
                or not 1 <= self.next_seq <= 0xffffffff):
            raise GamingStateError(INVALID, "invalid play arguments")
        _validate_state(self)
        if outcome != "SUCCESS":
            return
        if self.next_seq == 0xffffffff:
            raise GamingStateError(OVERFLOW, "play sequence exhausted")
        existing = next((entry for entry in self.history if entry.game_id == game_id), None)
        if existing:
            existing.play_count = min(existing.play_count + 1, 0xffffffff)
            existing.last_seq = self.next_seq
        else:
            self.history.append(HistoryEntry(1, self.next_seq, game_id))
        self.next_seq += 1
        self.history.sort(key=lambda entry: entry.last_seq, reverse=True)
        if len(self.history) > MAX_HISTORY:
            self.history.pop()
        self.revision = _next_revision()

    def count_unmatched(self, catalog_contains):
        if not callable(catalog_contains):
            raise GamingStateError(INVALID, "catalog membership callback required")
        _validate_state(self)
        # The callback may change this state: scan the validated lists as they were.
        favorites = tuple(self.favorites)
        history = tuple(entry.game_id for entry in self.history)
        return {
            "favorites": sum(not catalog_contains(item) for item in favorites),
            "history": sum(not catalog_contains(item) for item in history),
        }

    def save(self, gaming_root):
        _validate_state(self)
        current, status, selected_slot, statuses = _load_slots(gaming_root)
        for blocked in (READ_ONLY, IO):
            # An unreadable slot may hold the newest generation: never replace around it.
            if blocked in statuses:
                raise GamingStateError(blocked, "cannot safely replace existing gaming state")
        if status == EMPTY:
            generation = 1
            slot = "gaming-state.a"
        else:
            if current.generation == 0xffffffff:
                raise GamingStateError(OVERFLOW, "generation exhausted")
            generation = current.generation + 1
            slot = "gaming-state.b" if selected_slot == "gaming-state.a" else "gaming-state.a"
        data = _encode(self, generation)
        try:
            storage.atomic_write(gaming_root, slot, data)
        except storage.StorageError as error:
            status = READ_ONLY if error.status == storage.READ_ONLY else (
                INVALID if error.status == storage.INVALID else IO
            )
            raise GamingStateError(status, str(error)) from None


def _validate_state(state):
    if not isinstance(state, GamingState):
        raise GamingStateError(INVALID, "state must be GamingState")
    _u32(state.generation, "generation")
    _u32(state.next_seq, "next_seq")
    if not isinstance(state.favorites, list) or not isinstance(state.history, list):
        raise GamingStateError(INVALID, "favorites and history must be lists")
    if not state.next_seq or len(state.favorites) > MAX_FAVORITES:
        raise GamingStateError(INVALID, "invalid favorite state")
    if any(not _valid_id(item) for item in state.favorites):
        raise GamingStateError(INVALID, "invalid favorite game ID")
    if len(set(state.favorites)) != len(state.favorites):
        raise GamingStateError(INVALID, "duplicate favorites")
    if state.favorites != sorted(state.favorites, key=lambda value: value.encode("utf-8")):
        raise GamingStateError(INVALID, "favorites are not bytewise sorted")
    if len(state.history) > MAX_HISTORY:
        raise GamingStateError(INVALID, "history limit exceeded")
    if any(not isinstance(entry, HistoryEntry) for entry in state.history):
        raise GamingStateError(INVALID, "history entries must be HistoryEntry")
    ids = set()
    sequences = set()
    previous = 0xffffffff
    for entry in state.history:
        _u32(entry.play_count, "play_count")
        _u32(entry.last_seq, "last_seq")
        if (not _valid_id(entry.game_id) or not 1 <= entry.play_count or
                not 1 <= entry.last_seq < state.next_seq or entry.last_seq >= previous or
                entry.game_id in ids or entry.last_seq in sequences):
            raise GamingStateError(INVALID, "invalid history entry")
        ids.add(entry.game_id)
        sequences.add(entry.last_seq)
        previous = entry.last_seq


def _encode(state, generation=None):
    _validate_state(state)
    generation = state.generation if generation is None else generation
    lines = [f"PFGS {SCHEMA_VERSION}\n", f"generation {generation}\n",
             f"next_seq {state.next_seq}\n"]
    lines.extend(f"F {game_id}\n" for game_id in state.favorites)
    lines.extend(f"H {entry.play_count} {entry.last_seq} {entry.game_id}\n"
                 for entry in state.history)
    body = "".join(lines).encode("utf-8")
    encoded = body + f"crc32 {zlib.crc32(body):08x}\n".encode("ascii")
    if len(encoded) > MAX_FILE_SIZE:
        raise GamingStateError(INVALID, "encoded store exceeds size limit")
    return encoded


_NUMBER = r"(0|[1-9][0-9]{0,9})"


def _header_status(data):
    """Classify the schema from the first line before any v1 rule (mirrors C).

    Any canonical decimal above 1, at any width, is a future schema: never replaced.
    """
    end = data.find(b"\n")
    if end < 0 and len(data) > MAX_FILE_SIZE:
        # A read capped at the bound may end inside a long header: judge the digits seen.
        end = len(data)
    if end < 0 or not re.fullmatch(rb"PFGS [1-9][0-9]*", data[:end]):
        raise GamingStateError(CORRUPT, "invalid header")
    if data[:end] != b"PFGS 1":
        raise GamingStateError(UNSUPPORTED, "future schema version")


def _parse(data):
    if not isinstance(data, bytes) or len(data) < 2:
        raise GamingStateError(CORRUPT, "invalid file length")
    _header_status(data)
    if len(data) > MAX_FILE_SIZE:
        raise GamingStateError(CORRUPT, "invalid file length")
    if not data.endswith(b"\n") or b"\r" in data or b"\0" in data:
        raise GamingStateError(CORRUPT, "invalid line endings")
    try:
        lines = [line.decode("utf-8", "strict") for line in data[:-1].split(b"\n")]
    except UnicodeDecodeError:
        raise GamingStateError(CORRUPT, "store is not valid UTF-8") from None
    if lines[0] != f"PFGS {SCHEMA_VERSION}":
        raise GamingStateError(CORRUPT, "unsupported schema")
    if len(lines) < 4:
        raise GamingStateError(CORRUPT, "truncated store")
    generation_match = re.fullmatch(r"generation " + _NUMBER, lines[1])
    next_match = re.fullmatch(r"next_seq " + _NUMBER, lines[2])
    if not generation_match or not next_match:
        raise GamingStateError(CORRUPT, "invalid counters")
    generation, next_seq = int(generation_match.group(1)), int(next_match.group(1))
    if not 1 <= generation <= 0xffffffff or not 1 <= next_seq <= 0xffffffff:
        raise GamingStateError(CORRUPT, "counter out of range")
    trailer = re.fullmatch(r"crc32 ([0-9a-f]{8})", lines[-1])
    if not trailer:
        raise GamingStateError(CORRUPT, "invalid checksum line")
    body = "".join(line + "\n" for line in lines[:-1]).encode("utf-8")
    if zlib.crc32(body) != int(trailer.group(1), 16):
        raise GamingStateError(CORRUPT, "checksum mismatch")
    state = GamingState(generation, next_seq)
    histories = False
    for line in lines[3:-1]:
        if line.startswith("F "):
            if histories or not _valid_id(line[2:]):
                raise GamingStateError(CORRUPT, "invalid favorite line")
            state.favorites.append(line[2:])
        elif line.startswith("H "):
            histories = True
            match = re.fullmatch(r"H " + _NUMBER + " " + _NUMBER + r" (.+)", line)
            if not match:
                raise GamingStateError(CORRUPT, "invalid history line")
            count, seq, game_id = int(match.group(1)), int(match.group(2)), match.group(3)
            state.history.append(HistoryEntry(count, seq, game_id))
        else:
            raise GamingStateError(CORRUPT, "unknown line tag")
    try:
        _validate_state(state)
    except GamingStateError:
        raise GamingStateError(CORRUPT, "invalid store contents") from None
    return state


def _load_slots(root):
    if not isinstance(root, (str, os.PathLike)) or not os.fspath(root):
        raise GamingStateError(INVALID, "gaming root must be a non-empty path")
    try:
        # STORAGE.md section 5: a missing or non-directory root is unavailable storage.
        if not stat.S_ISDIR(os.stat(root).st_mode):
            raise GamingStateError(IO, "gaming root is not a directory")
    except OSError as error:
        status = READ_ONLY if error.errno in _READ_ONLY_ERRNOS else IO
        raise GamingStateError(status, "gaming root unavailable") from None
    names = ("gaming-state.a", "gaming-state.b")
    values = []
    exists = []
    statuses = []
    for name in names:
        path = Path(root) / name
        try:
            os.lstat(path)
            exists.append(True)
            if not os.path.isfile(path) or os.path.islink(path):
                raise GamingStateError(CORRUPT, "slot is not a regular file")
            with open(path, "rb") as handle:
                # Bounded read: one byte past the limit is enough to reject size.
                values.append(_parse(handle.read(MAX_FILE_SIZE + 1)))
            statuses.append(OK)
        except FileNotFoundError:
            exists.append(False)
            values.append(None)
            statuses.append(EMPTY)
        except GamingStateError as error:
            values.append(None)
            statuses.append(error.status)
        except OSError as error:
            values.append(None)
            statuses.append(READ_ONLY if error.errno in _READ_ONLY_ERRNOS else IO)
    if UNSUPPORTED in statuses:
        raise GamingStateError(UNSUPPORTED, "future schema present")
    valid = [(item.generation, index, item)
             for index, (item, status) in enumerate(zip(values, statuses))
             if status == OK]
    if valid:
        unused_generation, selected_index, selected = max(valid, key=lambda row: row[0])
        # The unusable slot (corrupt, unreadable) may hold a newer generation.
        status = FALLBACK if any(item not in (OK, EMPTY) for item in statuses) else OK
        return selected, status, names[selected_index], statuses
    if READ_ONLY in statuses:
        raise GamingStateError(READ_ONLY, "gaming state unavailable")
    if IO in statuses:
        raise GamingStateError(IO, "gaming state unavailable")
    if not any(exists):
        return GamingState(), EMPTY, None, statuses
    raise GamingStateError(CORRUPT, "no valid gaming-state slot")


def load(gaming_root):
    state, status, unused_slot, unused_statuses = _load_slots(gaming_root)
    return state, status
