"""Host-owned checkpoint slot. The caller supplies both paths and the canonical level.

Use a durable slot outside OSO_DIR. Call resume() after clearing scratch files,
before the first native server launch. Call save() when checkpoint.txt changes.
One session owns each slot. This does not read or write single-player saves.
"""
from functools import partial
import hashlib
import json
from pathlib import Path
import re

if __package__:
    from . import health_transfer
    from .fixed_lums import PROFILES as FIXED_LUMS
    from .checkpoints import (HEADER, MAX_STATE, validate, valid_entry, retains_generation, escort_awards,
                              retains_progress, local_awards, weighted_items,
                              read_ledger, retains_ledger, registered_awards, registered_world,
                              bounded as _read, replace_bytes as _replace, scratch_pair)
else:
    import health_transfer
    from fixed_lums import PROFILES as FIXED_LUMS
    from checkpoints import (HEADER, MAX_STATE, validate, valid_entry, retains_generation, escort_awards,
                             retains_progress, local_awards, weighted_items,
                             read_ledger, retains_ledger, registered_awards, registered_world,
                             bounded as _read, replace_bytes as _replace, scratch_pair)

_MAX = 32 + 512 + MAX_STATE
_CHARGE_KEYS = frozenset((962, 963))
_CHARGE_TAG = b"CHG1"
_CARRY_TAG = b"WLD1"


def _validate(row, state, level):
    if not validate(row, state, level, 0xffffffff):
        raise ValueError("Invalid checkpoint record")
    return int(row.split()[2])


def _load(path, level):
    try:
        return _decode(_read(path, _MAX), level)
    except (FileNotFoundError, ValueError):
        return None


def _decode(raw, level):
    digest, body = raw[:32], raw[32:]
    if digest != hashlib.sha256(body).digest():
        return None
    row, _, state = body.partition(b"\n")
    row += b"\n"
    return _validate(row, state, level), row, state, raw


def _verified_lums(level, state):
    # validate() checks fixed actor, weight and every key only for a
    # profiled map with a complete registered World.
    return bool(FIXED_LUMS.get(level.casefold()) and weighted_items(state) and registered_world(state))


def _charge_changed(state, tick, prior, committed_entry, cold_epoch):
    # Compare complete host generations, never a missing cell against zero.
    # OSC8 and OSP3 validation requires the full registered World.
    if state[:4] != b"OSC8":
        return False
    if prior:
        source = prior[2]
        if source[:4] != b"OSC8" or prior[0] >= tick:
            return False
    else:
        source = committed_entry
        if not source or source[:4] != b"OSP3":
            return False
        # Both blocks passed validation. A transfer tick from a previous
        # listener is not a lower bound for its cold successor's first CP2.
        if cold_epoch is not None:
            start = -4 - health_transfer.SIZE
            if (health_transfer.decode(source[start:-4]).epoch == cold_epoch
                    or health_transfer.decode(state[start:-4]).epoch != cold_epoch):
                return False
        elif HEADER.unpack_from(source)[2] >= tick:
            return False
    return registered_awards(state, _CHARGE_KEYS) != registered_awards(source, _CHARGE_KEYS)


class Progress:
    """A two-generation local slot for one level and one campaign."""
    @classmethod
    def for_campaign(cls, path, revision):
        # A map revisit, or a fresh campaign using a previously used filename,
        # must never replay a checkpoint from an earlier visit. The campaign
        # JSON is replaced only on a committed transition.
        path = Path(path)
        raw = _read(path, 1 << 20)
        return cls._snapshot(path, revision, raw)

    @classmethod
    def _snapshot(cls, path, revision, raw):
        meta = json.loads(raw)
        campaign_id = meta.get("campaign_id")
        if campaign_id is None:
            # Preserve the exact slot lookup for legacy saves until the next
            # committed transition writes their first durable campaign ID.
            stat = path.stat()
            identity = (stat.st_ino, stat.st_mtime_ns, revision)
        elif isinstance(campaign_id, str) and re.fullmatch("[a-f0-9]{32}", campaign_id):
            identity = (campaign_id, revision)
        else:
            raise ValueError("Invalid campaign identity")
        tag = hashlib.sha256(repr(identity).encode("ascii") + raw)
        slot = cls(path.with_name(path.name + "." + tag.hexdigest()[:20] + ".osc"))
        slot.entry_sha256 = meta.get("entry_sha256")
        if campaign_id and meta.get("level"):
            slot.revisit = read_ledger(path, campaign_id, meta["level"])
        return slot

    @classmethod
    def prepare_transfer(cls, transfer, *, checkpoints=None):
        """Pass the exact native exit identity to the campaign's atomic commit."""
        prepare = partial(cls.prepare_entry, transfer, checkpoints=checkpoints)
        if transfer is not None:
            prepare.entry_sha256 = hashlib.sha256(transfer).hexdigest()
        return prepare

    @classmethod
    def prepare_entry(cls, transfer, path, state, raw, *, checkpoints=None):
        """Publish the new visit's transfer before its JSON becomes visible."""
        slot = cls._snapshot(path, state.revision, raw)
        if slot.entry_sha256 and (transfer is None or
                                  hashlib.sha256(transfer).hexdigest() != slot.entry_sha256):
            raise ValueError("Unexpected campaign transfer identity")
        if transfer is None:
            # A failed JSON replace may have left this future revision's
            # entry behind. A retry without a transfer cannot inherit it.
            slot.entry.unlink(missing_ok=True)
            slot.entry_reserve.unlink(missing_ok=True)
        elif valid_entry(transfer, state.level):
            slot._store_entry(transfer)
        else:
            raise ValueError("Invalid campaign transfer")
        if checkpoints is not None:
            checkpoints.prepare_departure(state.previous, raw)

    def __init__(self, path):
        self.path = Path(path)
        self.backup = self.path.with_name(self.path.name + ".bak")
        self.cold_epoch = None
        self.entry_sha256 = None
        self.revisit = None
        self.entry = self.path.with_name(self.path.name + ".entry")
        self.entry_reserve = self.path.with_name(self.path.name + ".entry.reserve")
        self.earned = self.path.with_name(self.path.name + ".earned")
        # Native rejection is specific to the current process layout. Keep
        # files intact, but never rotate a known bad primary over a good backup.
        self.rejected = set()

    @staticmethod
    def _seal(path, payload):
        # The filename contains the campaign snapshot and visit identity.
        # Neither the OSP nor the OSC codec alone distinguishes two visits.
        digest = hashlib.sha256(path.name.encode("utf-8") + b"\0" + payload).digest()
        return digest + payload

    def _reserve(self, path, limit):
        try:
            sealed = _read(path, limit + 32)
        except (FileNotFoundError, ValueError):
            return None
        return sealed[32:] if self._seal(path, sealed[32:]) == sealed else None

    def _store_entry(self, entry):
        _replace(self.entry_reserve, self._seal(self.entry_reserve, entry))
        _replace(self.entry, entry)

    def entry_data(self, level, *, repair=False):
        # A committed visit has exactly one incoming transfer. A second copy
        # can survive a missing primary together with a lost position pair.
        spare = self._reserve(self.entry_reserve, MAX_STATE)
        try:
            entry = _read(self.entry, MAX_STATE)
        except (FileNotFoundError, ValueError):
            entry = None
        def matches(data):
            return data and valid_entry(data, level) and (self.entry_sha256 is None or
                    hashlib.sha256(data).hexdigest() == self.entry_sha256)

        if matches(spare):
            if repair and entry != spare:
                _replace(self.entry, spare)
            return spare
        if matches(entry):
            if repair:
                _replace(self.entry_reserve, self._seal(self.entry_reserve, entry))
            return entry
        if self.entry_sha256 is not None:
            # No defaults or prior branch when both committed copies are lost.
            raise ValueError(f"Missing or mismatched committed World transfer for {level}")
        return None

    def stage_entry(self, scratch, level):
        entry = self.entry_data(level)
        if entry:
            _replace(Path(scratch) / "checkpoint-state.entry", entry)

    def _earned_record(self, level):
        raw = self._reserve(self.earned, _MAX + len(_CHARGE_TAG))
        if raw:
            try:
                record = _decode(raw, level) if len(raw) <= _MAX else None
                # Only save() marks a verified transition. A generic OSC8
                # without awards must not become eligible just for having W42.
                if not record and raw.startswith(_CARRY_TAG):
                    carry = _decode(raw[len(_CARRY_TAG):], level)
                    if (carry and carry[2][:4] == b"OSC8" and escort_awards(level, carry[2])
                            and not local_awards(level, carry[2]) and not weighted_items(carry[2])):
                        return carry
                    return None
                if not record and raw.startswith(_CHARGE_TAG):
                    changed = _decode(raw[len(_CHARGE_TAG):], level)
                    return changed if changed and changed[2][:4] == b"OSC8" else None
            except ValueError:
                return None
            if record and (local_awards(level, record[2]) or _verified_lums(level, record[2])):
                return record
        return None

    def choice(self, level, boundary, rejected=(), *, pending_entry=None):
        """Rank only complete, consistent generations inside this host timeline."""
        entry = pending_entry or self.entry_data(level) or self.entry
        candidates = []
        required = set()
        for label, record in (("primary", _load(self.path, level)),
                              ("backup", _load(self.backup, level)),
                              ("earned", self._earned_record(level))):
            if (record and record[0] <= boundary
                    and retains_progress(level, record[2], entry)
                    and retains_ledger(record[2], self.revisit)):
                # Placement rejection disqualifies this position, not its awards.
                required.update(escort_awards(level, record[2]))
                if record[3][:32] not in rejected and record[3][:32] not in self.rejected:
                    candidates.append((label, record))
        if required:
            candidates = [(label, record) for label, record in candidates
                          if required <= escort_awards(level, record[2])]
            if not candidates:
                raise ValueError("Conflicting Globox progress: no checkpoint retains all awards")
        if not candidates:
            return ("entry" if isinstance(entry, bytes) else "map start"), None
        # A stale but well-formed primary must not displace a newer backup.
        # Equally, a later record cannot erase reviewed awards from another
        # intact generation. Never synthesize a union of their actual states.
        complete = []
        states = [r[2] for _, r in candidates]
        awards = set().union(*(weighted_items(state) for state in states))
        for label, record in candidates:
            if (retains_progress(level, record[2], entry, *states)
                    and awards <= weighted_items(record[2])):
                complete.append((label, record))
        if not complete:
            raise ValueError(f"Conflicting earned progress in {level} checkpoint generations")
        chosen = max(complete, key=lambda item:item[1][0])
        if any(other[0] == chosen[1][0] and other[3] != chosen[1][3] for _, other in complete):
            raise ValueError(f"Conflicting {level} checkpoints at tick {chosen[1][0]}")
        return chosen

    def candidate(self, level, boundary, rejected=()):
        return self.choice(level, boundary, rejected)[1]

    def _retry_charge_reserve(self, level, prior, incoming):
        # A sharing violation can leave the primary visible but its CHG1
        # reserve unpublished. Verify the transition before rotating away
        # the previous pair, even if a newer checkpoint is now in scratch.
        tick, row, state, raw = prior
        if state[:4] != b"OSC8" or local_awards(level, state) or _verified_lums(level, state):
            return
        rescue = self._earned_record(level)
        if rescue and (rescue[0] >= tick or not retains_generation(
                rescue, row, state, incoming or self.entry, level)):
            return
        older = self.candidate(level, tick-1)
        if (_charge_changed(state, tick, older, incoming if self.entry_sha256 else None, self.cold_epoch)
                and retains_generation(older, row, state, incoming or self.entry, level)):
            _replace(self.earned, self._seal(self.earned, _CHARGE_TAG + raw))

    def save(self, scratch, level):
        """Return the committed tick or None if the native publication is incomplete."""
        scratch = Path(scratch)
        # Rank against the proposed entry without publishing it on refusal.
        defer = level.casefold() == "glob_10"
        incoming = self.entry_data(level, repair=not defer)
        pending = None
        if incoming is None:
            try:
                data = _read(scratch / "checkpoint-state.entry", MAX_STATE)
            except (FileNotFoundError, ValueError):
                data = None
            if data and valid_entry(data, level):
                incoming = data
                if defer:
                    pending = data
                else:
                    self._store_entry(data)

        def publish_entry():
            if pending:
                self._store_entry(pending)
            elif defer and incoming:
                self.entry_data(level, repair=True)

        try:
            row, state = scratch_pair(scratch, level, _MAX - 32)
            tick = _validate(row, state, level)
        except (FileNotFoundError, ValueError):
            # Entry-only publication also works before the first checkpoint.
            publish_entry()
            return None
        body = row + state
        raw = hashlib.sha256(body).digest() + body
        if raw[:32] in self.rejected or not retains_ledger(state, self.revisit):
            return None
        prior = (self.choice(level, 0xffffffff, pending_entry=pending)[1]
                 if pending else self.candidate(level, 0xffffffff))
        if not retains_generation(prior, row, state, incoming or self.entry, level):
            return None
        changed = _charge_changed(state, tick, prior, incoming if self.entry_sha256 else None, self.cold_epoch)
        publish_entry()
        protected = escort_awards(level, state)
        if prior and not changed and not (protected and state[:4] == b"OSC8"):
            self._retry_charge_reserve(level, prior, incoming)
        # Publish one sealed, complete covering record before advancing
        # the primary. A failed reserve write leaves the old pair intact.
        # WLD1 distinguishes carry-only records from local awards and CHG1.
        if protected and state[:4] == b"OSC8":
            reserve = self._earned_record(level)
            if (not reserve or reserve[3][:32] in self.rejected
                    or not retains_ledger(reserve[2], self.revisit)
                    or not protected <= escort_awards(level, reserve[2])
                    or (tick > reserve[0] and registered_awards(state, _CHARGE_KEYS)
                        != registered_awards(reserve[2], _CHARGE_KEYS))):
                payload = raw if local_awards(level, state) or _verified_lums(level, state) else _CARRY_TAG + raw
                _replace(self.earned, self._seal(self.earned, payload))
        if not prior or prior[3] != raw:
            if prior:
                _replace(self.backup, prior[3])
            _replace(self.path, raw)
        else:
            # The sealed reserve may already be the newest generation
            # after an interrupted backup or primary replacement.
            current = _load(self.path, level)
            if not current or (protected and current[3] != raw):
                _replace(self.path, raw)
        if protected and state[:4] == b"OSC8":
            # This path already sealed the covering record before rotating.
            # Do not publish a second, charge-only reserve after the primary.
            return tick
        # A fixed yellow Lum can precede the first rescue or occur on a
        # map without cages. Seal the exact pair, including health and charges.
        earned = local_awards(level, state)
        if earned or _verified_lums(level, state):
            rescue = self._earned_record(level)
            # A later checkpoint may collect a drop or spend the last charge
            # without changing any rescue bits. Preserve the actual new pair,
            # never merge reversible charge bits into another generation.
            if (not rescue or rescue[3][:32] in self.rejected
                    or not retains_ledger(rescue[2], self.revisit)
                    or earned > local_awards(level, rescue[2])
                    or weighted_items(state) > weighted_items(rescue[2])
                    or (tick > rescue[0] and registered_awards(state, _CHARGE_KEYS)
                        != registered_awards(rescue[2], _CHARGE_KEYS))):
                _replace(self.earned, self._seal(self.earned, raw))
        elif changed:
            # A native rejection is process-local. Do not overwrite an earned
            # fallback from a different branch just to protect a charge change.
            rescue = self._earned_record(level)
            if not rescue or retains_generation(rescue, row, state, incoming or self.entry, level):
                _replace(self.earned, self._seal(self.earned, _CHARGE_TAG + raw))
        return tick

    def resume(self, scratch, level, *, boundary=0xffffffff, rejected=()):
        """Stage a validated pair in fresh scratch. Publish restore.txt last."""
        scratch = Path(scratch)
        # A structurally valid checkpoint may still fail actor resolution
        # at runtime. Keep the original player-only level entry as a last resort.
        self.stage_entry(scratch, level)
        record = self.candidate(level, boundary, rejected)
        if record is None:
            return None
        tick, row, state, _ = record
        _replace(scratch / "checkpoint-state.bin", state)
        _replace(scratch / "checkpoint.txt", row)
        _replace(scratch / "restore.txt", row)
        return tick
