"""Host-only campaign journal. One writer and one private directory per campaign."""
import base64
from copy import deepcopy
from hashlib import sha256
import json
import os
from pathlib import Path
import re
from tempfile import NamedTemporaryFile


_LIMIT = 16 * 1024 * 1024
_FIELDS = {"yellow", "masks", "powers", "story", "quests"}


def _require(ok):
    if not ok:
        raise ValueError("Invalid campaign data or stale host event")


def _positive(n):
    return type(n) is int and 0 < n <= (1 << 64) - 1


def _name(value):
    return type(value) is str and 0 < len(value) <= 128 and value.isprintable()


def _facts(data):
    _require(type(data) is dict and data.keys() == _FIELDS)
    _require(type(data["yellow"]) is int and 0 <= data["yellow"] <= 1000)
    for field in ("masks", "powers"):
        ids = data[field]
        _require(type(ids) is list and len(ids) <= 1024 and all(map(_name, ids)))
        _require(len(set(ids)) == len(ids))
    for field in ("story", "quests"):
        flags = data[field]
        _require(type(flags) is dict and len(flags) <= 8192)
        for key, value in flags.items():
            _require(_name(key) and (type(value) is bool or
                     (type(value) is int and -(1 << 31) <= value < (1 << 32))))
    return dict(yellow=data["yellow"], masks=sorted(data["masks"]),
                powers=sorted(data["powers"]), story=data["story"].copy(),
                quests=data["quests"].copy())


def _encode(record):
    data = record.copy()
    for key in ("entry", "native", "world"):
        data[key] = base64.b64encode(data[key]).decode("ascii")
    body = json.dumps(data, sort_keys=True, separators=(",", ":")).encode("ascii")
    _require(len(body) + 32 <= _LIMIT)
    return sha256(body).digest() + body


def _decode(raw):
    digest, body = raw[:32], raw[32:]
    _require(digest == sha256(body).digest())
    data = json.loads(body.decode("ascii"))
    _require(type(data) is dict and data.keys() == {
        "version", "serial", "level", "entry", "native", "world", "facts", "finished"
    })
    for key in ("entry", "native", "world"):
        _require(type(data[key]) is str)
        data[key] = base64.b64decode(data[key], validate=True)
    return data


def _replace(path, raw):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with tmp:
            tmp.write(raw)
            tmp.flush()
            os.fsync(tmp.fileno())
        os.replace(tmp.name, path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


class Story:
    """Only call on the host simulation thread, after resolving deaths.

    validate(level, entry, native, world, facts, finished) must return True
    for a complete, mutually consistent bundle. It must not mutate the engine.
    The host supplies installed routes, confirmed script outcomes and payloads.
    No client input, per-seat health, transient actor handles or session leases
    belong in the permanent progress fields.
    """
    def __init__(self, root, maps, exits, finales, session, revision, *, validate):
        _require(_positive(session) and _positive(revision) and callable(validate))
        self._session, self._revision, self._tick = session, revision, 0
        self._maps = frozenset(maps)
        self._exits = frozenset(exits)
        self._finales = frozenset(finales)
        _require(self._maps and self._finales <= self._maps)
        for name in self._maps:
            _require(_name(name) and re.fullmatch(r"[A-Za-z0-9_-]{1,15}", name)
                     and name.casefold() != "menu")
        for source, dest, entry in self._exits:
            _require(source in self._maps and dest in self._maps
                     and type(entry) is bytes and len(entry) == 3)
        self._slots = [Path(root) / ("coop3-story-%d.osc" % i) for i in range(2)]
        self._validate = validate
        self._saved = self._live = None
        self.recovered = False

    def _check(self, data):
        _require(type(data["version"]) is int and data["version"] == 1)
        _require(_positive(data["serial"]) and type(data["finished"]) is bool)
        level, entry = data["level"], data["entry"]
        _require(_name(level) and level in self._maps)
        _require(not data["finished"] or level in self._finales)
        _require(type(entry) is bytes and len(entry) == 3)
        for key in ("native", "world"):
            _require(type(data[key]) is bytes and 0 < len(data[key]) <= _LIMIT)
        data["facts"] = _facts(data["facts"])
        _require(self._validate(level, entry, data["native"], data["world"],
                                deepcopy(data["facts"]), data["finished"]) is True)

    def _load(self):
        valid = []
        damaged = False
        for index, path in enumerate(self._slots):
            try:
                with path.open("rb") as f:
                    raw = f.read(_LIMIT + 1)
            except FileNotFoundError:
                continue
            try:
                _require(len(raw) <= _LIMIT)
                data = _decode(raw)
                self._check(data)
                _require(data["serial"] % 2 == index)
                valid.append(data)
            except (ValueError, RecursionError):
                damaged = True
        if damaged and not valid:
            raise ValueError("No valid co-op save. Preserve both slots for recovery.")
        self.recovered = damaged
        return max(valid, key=lambda x: x["serial"], default=None)

    def _activate(self, data, tick, revision):
        self._saved = data
        self._live = deepcopy(data["facts"])
        self._tick, self._revision = tick, revision
        return deepcopy(data)

    def _commit(self, data, tick, revision):
        self._check(data)
        if self._saved is not None and revision == self._revision:
            prior = dict(data, serial=self._saved["serial"])
            if _encode(prior) == _encode(self._saved):
                return deepcopy(self._saved)
        _replace(self._slots[data["serial"] % 2], _encode(data))
        return self._activate(data, tick, revision)

    def start(self, level, entry, tick, *, native, world, facts):
        """Create a durable first checkpoint. Never reset an existing campaign."""
        _require(self._saved is None and _positive(tick))
        if self._load() is not None:
            raise FileExistsError("Resume the campaign or choose a fresh directory")
        data = dict(version=1, serial=1, level=level, entry=entry, native=native,
                    world=world, facts=facts, finished=False)
        return self._commit(data, tick, self._revision)

    def resume(self, tick):
        """Bind the recovered state to the new host session and revision."""
        _require(self._saved is None and _positive(tick))
        data = self._load()
        return None if data is None else self._activate(data, tick, self._revision)

    def _current(self, session, revision, tick):
        _require(self._saved is not None and not self._saved["finished"])
        _require(_positive(session) and _positive(revision) and _positive(tick))
        _require((session, revision) == (self._session, self._revision))
        _require(tick >= self._tick)

    def observe(self, session, revision, tick, *, yellow, masks, powers, story, quests):
        """Sample once per tick. Persistent unlocks can regress only on rollback."""
        self._current(session, revision, tick)
        _require(tick > self._tick)
        data = _facts(dict(yellow=yellow, masks=masks, powers=powers,
                           story=story, quests=quests))
        _require(data["yellow"] >= self._live["yellow"])
        for key in ("masks", "powers"):
            _require(set(self._live[key]).issubset(data[key]))
        self._live, self._tick = data, tick

    def _capture(self, session, revision, tick, native, world):
        self._current(session, revision, tick)
        _require(tick == self._tick)
        return dict(self._saved, facts=self._live, native=native, world=world,
                    serial=self._saved["serial"] + 1)

    def checkpoint(self, session, revision, tick, *, native, world):
        data = self._capture(session, revision, tick, native, world)
        return self._commit(data, tick, revision)

    def exit(self, session, revision, tick, destination, entry, new_revision, *,
             native, world):
        """Only after Flow accepts the exit and the target bundle is staged."""
        data = self._capture(session, revision, tick, native, world)
        _require(_positive(new_revision) and new_revision > revision)
        _require(_name(destination) and type(entry) is bytes and
                 (data["level"], destination, entry) in self._exits)
        data.update(level=destination, entry=entry)
        return self._commit(data, tick, new_revision)

    def finish(self, session, revision, tick, *, native, world):
        """Require a confirmed terminal script event on an approved finale map."""
        data = self._capture(session, revision, tick, native, world)
        data["finished"] = True
        return self._commit(data, tick, revision)

    def wipe(self, session, revision, tick, new_revision):
        """Return the last committed bundle and discard uncommitted observations."""
        self._current(session, revision, tick)
        _require(_positive(new_revision) and new_revision > revision)
        return self._activate(self._saved, tick, new_revision)

    def snapshot(self):
        """Full shared progress for clients. Keep the two binary payloads private."""
        _require(self._saved is not None)
        return dict(session=self._session, revision=self._revision, tick=self._tick,
                    level=self._saved["level"], finished=self._saved["finished"],
                    **deepcopy(self._live))
