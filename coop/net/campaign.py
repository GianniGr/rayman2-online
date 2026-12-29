"""Single-host campaign checkpoint. This tracks level transitions, not gameplay saves.

Only the host chooses a save path and the installed level directory. No level
identifier is ever used to open a file. One active host owns each checkpoint.
"""
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import stat
import tempfile
from typing import NamedTuple, Optional, Tuple

if __package__:
    from .checkpoints import Path, patiently, replace_bytes
else:
    from checkpoints import Path, patiently, replace_bytes


_LEVEL = re.compile(r"[A-Za-z0-9_]{1,15}")
_RESERVED = re.compile(r"MENU|CON|PRN|AUX|NUL|(?:COM|LPT)[1-9]", re.ASCII | re.I)
_MAX_BYTES = 65536
_MAX_REV = 2147483647


@contextmanager
def campaign_writer(path):
    """Keep two hosts on this machine from advancing the same party save.

    Lock a stable companion because the JSON is replaced atomically. The OS
    releases the lock on exit, even if the host crashes. Never remove the
    companion on unlock, since a second writer may already have it open.
    """
    if path is None:
        yield
        return
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.with_name(path.name + ".host.lock").open("a+b") as owner:
        owner.seek(0)
        try:
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(owner.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(owner, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as exc:
            raise RuntimeError(f"Cannot lock {path.name}. Check whether another host is using this campaign.") from exc
        yield


def _identifier(name):
    return isinstance(name, str) and _LEVEL.fullmatch(name) and not _RESERVED.fullmatch(name)


def _redirected(info):
    return stat.S_ISLNK(info.st_mode) or bool(
        getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def installed_levels(directory):
    """Enumerate direct, non-redirected subdirectories of Data/World/Levels."""
    result = []
    for child in Path(directory).iterdir():
        if _identifier(child.name):
            info = child.lstat()
            if stat.S_ISDIR(info.st_mode) and not _redirected(info):
                result.append(child.name)
    return tuple(sorted(result, key=str.casefold))


class _Progress(NamedTuple):
    level: str
    previous: Optional[str]
    revision: int
    visited: Tuple[str, ...]
    entry: Optional[Tuple[int, ...]] = None


def validated_entry(values):
    if values is None:
        return None
    if (not isinstance(values, (tuple, list)) or len(values) not in (3, 5)
            or not all(type(v) is int and 0 <= v <= maximum
                       for v, maximum in zip(values, (255, 255, 255, 65535, 65535)))):
        raise ValueError("Expected three entry bytes and an optional unsigned submap and entry pair")
    return tuple(values)


def _digest(data):
    payload = json.dumps(data, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(payload.encode("ascii")).hexdigest()


def _unique_keys(items):
    result = dict(items)
    if len(result) != len(items):
        raise ValueError("Repeated campaign field")
    return result


def _optional(path, limit):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    if _redirected(info) or not stat.S_ISREG(info.st_mode) or info.st_size > limit:
        raise ValueError(f"Expected a bounded regular save file at {path.name}")
    with path.open("rb") as stream:
        raw = stream.read(limit + 1)
    if len(raw) != info.st_size:
        raise ValueError("Campaign changed during inspection")
    return raw


class Campaign:
    def __init__(self, path, levels, start="Morb_00", *, dedicated=False, inspect=False):
        self._campaign_id = secrets.token_hex(16)
        self._path = None if path is None else Path(path)
        self._dedicated = bool(self._path and (dedicated or inspect))
        self.snapshot = None
        self.source = "campaign"
        raw = _optional(self._path, _MAX_BYTES) if self._path else None
        if self._dedicated:
            self._mirror = Path(str(self._path)+".recovery")
            self._intent = Path(str(self._mirror)+".pending")
            raw = self._select(raw)
        if inspect:
            if raw is None:
                raise ValueError("No existing campaign to inspect")
            if levels is None:
                profile = json.loads(raw, object_pairs_hook=_unique_keys)
                if not isinstance(profile, dict) or not isinstance(profile.get("visited"), list):
                    raise ValueError("Invalid campaign history")
                levels = profile["visited"]
        self._levels = {}
        if isinstance(levels, (str, bytes)):
            raise ValueError("Expected an iterable of installed level names")
        for name in levels:
            if not _identifier(name):
                raise ValueError("Invalid installed level name")
            if self._levels.setdefault(name.casefold(), name) != name:
                raise ValueError("Ambiguous installed level casing")
        if raw is not None:
            self._state = self._load(raw)
            self.snapshot = raw
            return
        level = self.resolve(start)
        self._commit(_Progress(level, None, 1, (level,)))

    def _fingerprint(self, raw):
        return hashlib.sha256(self._path.name.encode("utf-8") + b"\0" + raw).digest()

    def _select(self, raw):
        # The intent precedes the JSON swap. It cannot authorize recovery.
        # If both the primary and proof of which swap succeeded are lost,
        # never silently roll back to the last readable generation.
        mirror = _optional(self._mirror, _MAX_BYTES + 32)
        intent = _optional(self._intent, 32)
        if mirror is not None and (len(mirror)<32 or mirror[:32]!=self._fingerprint(mirror[32:])):
            raise ValueError("Invalid campaign recovery copy. Keep the original save directory intact.")
        if raw is not None:
            if mirror and raw != mirror[32:] and intent != self._fingerprint(raw):
                raise ValueError("Campaign differs from the committed recovery copy. Check the save directory.")
            return raw
        if mirror and (intent is None or intent == mirror[:32]):
            self.source = "committed mirror"
            return mirror[32:]
        suffix = re.compile(re.escape(self._path.name)+r"\.(?:[0-9a-f]{20}\.osc(?:\..*)?|"
                            r"[0-9a-f]{24}\.osl(?:\.pending)?|ending|complete\.json)", re.I)
        if intent is not None or (self._path.parent.exists() and
                any(suffix.fullmatch(p.name) for p in self._path.parent.iterdir())):
            raise ValueError("Campaign JSON is missing with existing save data. Restore a complete backup.")
        return None

    def confirm_recovery(self):
        """Under the host writer lock, after checking transfer, checkpoint and ledger."""
        if not self._dedicated or not self.snapshot:
            return
        raw = self.snapshot
        # Legacy profiles use their original filesystem identity. They gain
        # an immutable ID and mirror only on their next real transition.
        if "campaign_id" not in json.loads(raw):
            return
        if self.source == "committed mirror":
            if _optional(self._path, _MAX_BYTES) is not None:
                raise ValueError("Campaign appeared during recovery")
            replace_bytes(self._path, raw)
            self.source = "campaign"
        fingerprint = self._fingerprint(raw)
        if _optional(self._mirror, _MAX_BYTES + 32) != fingerprint + raw:
            replace_bytes(self._mirror, fingerprint + raw)
        self._intent.unlink(missing_ok=True)

    @property
    def campaign_id(self):
        return self._campaign_id

    @property
    def level(self):
        return self._state.level

    @property
    def previous(self):
        return self._state.previous

    @property
    def revision(self):
        return self._state.revision

    @property
    def visited(self):
        return self._state.visited

    @property
    def entry(self):
        """Incoming previous ID, exit ID and global map counter, when available."""
        return self._state.entry

    def resolve(self, name):
        if not _identifier(name) or name.casefold() not in self._levels:
            raise ValueError("Expected an installed campaign level")
        return self._levels[name.casefold()]

    def advance(self, level, entry=None, *, prepare=None):
        target = self.resolve(level)
        entry = validated_entry(entry)
        if target == self.level:
            return False
        if self.revision >= _MAX_REV:
            raise ValueError("Campaign revision exhausted")
        visited = self.visited if target in self.visited else self.visited + (target,)
        self._commit(_Progress(target, self.level, self.revision + 1, visited, entry), prepare)
        return True

    def _load(self, raw):
        if len(raw) > _MAX_BYTES:
            raise ValueError("Campaign file is too large")
        try:
            data = json.loads(raw.decode("ascii"), object_pairs_hook=_unique_keys)
            if not isinstance(data, dict) or set(data) - {"entry", "campaign_id", "entry_sha256"} != {
                    "version", "level", "previous", "revision", "visited", "sha256"}:
                raise ValueError("Unexpected campaign fields")
            checksum = data.pop("sha256")
            if checksum != _digest(data):
                raise ValueError("Campaign checksum mismatch")
            if "campaign_id" in data:
                token = data["campaign_id"]
                if not isinstance(token, str) or not re.fullmatch(r"[a-f0-9]{32}", token):
                    raise ValueError("Invalid campaign identity")
                self._campaign_id = token
            if type(data["version"]) is not int or data["version"] != 1:
                raise ValueError("Unsupported campaign version")
            revision = data["revision"]
            if type(revision) is not int or not 1 <= revision <= _MAX_REV:
                raise ValueError("Invalid campaign revision")
            if "entry_sha256" in data and (
                    revision < 2 or "campaign_id" not in data or
                    not isinstance(data["entry_sha256"], str) or
                    not re.fullmatch("[a-f0-9]{64}", data["entry_sha256"])):
                raise ValueError("Invalid campaign transfer identity")
            level = self.resolve(data["level"])
            previous = None if data["previous"] is None else self.resolve(data["previous"])
            if not isinstance(data["visited"], list):
                raise ValueError("Invalid visit history")
            visited = tuple(map(self.resolve, data["visited"]))
            if (len(visited) > revision or len(set(visited)) != len(visited)
                    or level not in visited or previous == level
                    or (revision == 1) != (previous is None)
                    or (previous is not None and previous not in visited)
                    or (len(visited) == revision and visited[-1] != level)):
                raise ValueError("Inconsistent visit history")
            return _Progress(level, previous, revision, visited, validated_entry(data.get("entry")))
        except (ValueError, RecursionError, OverflowError) as exc:
            raise ValueError(f"Cannot load campaign {self._path}: {exc}") from exc

    def _commit(self, state, prepare=None):
        if self._path is not None:
            data = dict(state._asdict(), version=1, campaign_id=self.campaign_id)
            # A visit can have the same route, tick and revision after a failed
            # replace, yet an entirely different final World update. Bind the
            # durable visit to the actual transfer before deriving its slot.
            entry_sha256 = getattr(prepare, "entry_sha256", None)
            if entry_sha256 is not None:
                if not isinstance(entry_sha256, str) or not re.fullmatch("[a-f0-9]{64}", entry_sha256):
                    raise ValueError("Invalid campaign transfer identity")
                data["entry_sha256"] = entry_sha256
            data["sha256"] = _digest(data)
            raw = (json.dumps(data, indent=2) + "\n").encode("ascii")
            if len(raw) > _MAX_BYTES:
                raise ValueError("Campaign file is too large")
            self._path.parent.mkdir(parents=True, exist_ok=True)
            # Same-directory replacement keeps an old checkpoint intact if writing fails.
            temp = tempfile.NamedTemporaryFile(dir=str(self._path.parent), prefix=".campaign-",
                                               suffix=".tmp", delete=False)
            try:
                with temp:
                    temp.write(raw)
                    temp.flush()
                    os.fsync(temp.fileno())
                if prepare is not None:
                    prepare(self._path, state, raw)
                if self._dedicated and self.snapshot:
                    replace_bytes(self._intent, self._fingerprint(raw))
                patiently(lambda: os.replace(temp.name, self._path))
                self.snapshot = raw
            finally:
                Path(temp.name).unlink(missing_ok=True)
        self._state = state
        self.confirm_recovery()
