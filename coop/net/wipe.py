"""Host-only, one-process recovery tickets. Requires the P77 + P80 readers."""
import hashlib
import re
import secrets
import struct
from typing import NamedTuple

if __package__:
    from . import checkpoints as cp, health_transfer as hp
    from .progress import Progress
else:
    import checkpoints as cp
    import health_transfer as hp
    from progress import Progress


HEADER = struct.Struct("<4s16sQ16sII4s32sBBBB4s")
ROW = struct.Struct("<I4B")
SIZE = HEADER.size + 4 * ROW.size + 4
ENTRY, FULL = b"OSP3", b"OSC8"
PROOF = "wipe-evidence.bin"
ACK = "wipe-applied.bin"


def clean(env):
    return {k: v for k, v in env.items() if not k.upper().startswith("OSO_WIPE_")}


def supported(level, env):
    return (re.fullmatch(r"[A-Za-z0-9_]{1,15}", level)
            and level.lower() not in ("bonux", "mapmonde", "menu")
            and not any(k.upper().startswith("OSO_TEST_") for k in env))


def has_proof(folder):
    # Only absence means ordinary rollback. A broken link, empty file,
    # unreadable publication or invalid OWE1 must never select that path.
    try:
        (folder / PROOF).lstat()
    except FileNotFoundError:
        return False
    return True


def require(ok, message):
    if not ok:
        raise ValueError("Wipe: " + message)


def seal(body):
    return body + struct.pack("<I", cp.checksum(body))


class Safe(NamedTuple):
    kind: bytes
    tick: int
    digest: bytes
    word: int
    health: hp.HealthBlock
    saved_level: bytes = b""  # exact OWE1 prefix from the selected generation


def selected(checks, incoming, wipe):
    """Re-open only the actual selection made by Checkpoints.prepare."""
    level = checks.level
    if checks.requested:
        row = cp.bounded(checks.restore, 512)
        state = cp.bounded(checks.state, cp.MAX_STATE)
        require(state[:4] == FULL and cp.validate(row, state, level, wipe - 1)
                and row == cp.bounded(checks.capture, 512), "invalid selected pair")
        digest = hashlib.sha256(row + state).digest()
        require(digest == checks.pending and digest not in checks.rejected
                and (checks.slot is None or digest not in checks.slot.rejected)
                and cp.retains_ledger(state, checks._ledger(level, strict=True))
                and cp.retains_progress(level, state, incoming or checks.entry),
                "pair no longer eligible")
    else:
        state = cp.bounded(checks.entry, cp.MAX_STATE)
        require(state[:4] == ENTRY and state == incoming and not checks.restore.exists()
                and cp.valid_entry(state, level), "invalid selected entry")
        digest = hashlib.sha256(state).digest()
        require(checks._ledger(level, strict=True) == optional(checks.revisit, cp.MAX_LEDGER),
                "changed revisit ledger")
    checks._require_committed_cages(state)
    tick = cp.HEADER.unpack_from(state)[2]
    require(0 < tick < wipe and cp.registered_world(state)
            and cp.gl.replay_safe(level, cp.registered_awards(state, cp.gl.WORLD_KEYS)),
            "not a prior complete, replay-safe World")
    cells = [int.from_bytes(value, "little")
             for uid, _, _, index, width, kind, flags, memory, element, value
             in cp._world_scripts(state)
             if (uid, index, width, kind, flags, memory, element) ==
                (3, 42, 4, 21, 0x5084, 1, 31)]
    require(len(cells) == 1, "ambiguous W42[30]")
    return Safe(state[:4], tick, digest, cells[0], hp.decode(state[-4-hp.SIZE:-4]), state[4:20])


def optional(path, limit):
    try:
        return cp.bounded(path, limit)
    except FileNotFoundError:
        return None


def verify(raw, run, epoch, level, tick, safe, presence, *, life=None, actors=None):
    """Validate OWE1 against independent supervisor inputs. Return scratch values only."""
    require(len(raw) == SIZE and seal(raw[:-4]) == raw, "evidence length/checksum")
    (tag, source, listener, name, key, boundary, kind, digest,
     active, zero, bits, n, steps) = HEADER.unpack_from(raw)
    # The native same-map link can change Plum_10 to plum_10. Match
    # the route ignoring ASCII case, but bind the ticket, including its
    # padding and original spelling, to the actual selected OSC8/OSP3.
    expected = level.encode("ascii").ljust(16, b"\0")
    saved = safe.saved_level or expected
    require(saved.lower() == expected.lower() and
            (tag, source, listener, name, key, boundary, kind, digest) ==
            (b"OWE1", run, epoch, saved,
             safe.tick, tick, safe.kind, safe.digest), "wrong launch, generation or boundary")
    block = safe.health
    require(block.epoch == epoch and 0 < active <= 15 and not zero & ~active
            and not active & ~block.continuation, "no matching personal continuity")
    require(bits == safe.word & 6 and n <= 3 and not any(steps[n:]), "charge origin/padding")
    for after in steps[:n]:
        # Completed native loss operations, not individual transient bit writes.
        require((bits, after) in ((6, 2), (2, 4), (4, 0), (6, 0), (2, 0)),
                "not a verified loss chain")
        bits = after
    rows = list(block.rows)
    require(re.fullmatch(rb"[0-9]{1,2}( [0-9]{1,10}){4}\n", presence), "bad presence")
    mask, *owners = map(int, presence.split())
    require(mask and not mask & ~active and all(x <= 0xffffffff for x in owners)
            and len(set(owners) - {0}) == sum(bool(x) for x in owners), "changed roster")
    if mask != active:
        # A dropped socket can be held after the last death frame. Require
        # that frame to independently identify every victim; the loop below
        # still checks every owner (including held seats) against the save.
        expected = tuple(owner if active & (1 << i) else 0 for i, owner in enumerate(owners))
        require(life == (tick, active) and actors == (tick, expected), "changed roster")
    for i, row in enumerate(ROW.iter_unpack(raw[HEADER.size:-4])):
        if not active & (1 << i):
            require(not any(row), "inactive death row")
            continue
        owner, h, c, l, b = row
        require(owner == owners[i] == rows[i][0] and (c, l) == rows[i][2:4]
                and (not zero & (1 << i) or h == b), "owner, cap or restart mismatch")
        rows[i] = row
    result = block._replace(rows=tuple(rows), fixed=rows[0][1:] if active & 1 else block.fixed)
    hp.encode(result)  # includes positive health, B limits and P1 alias
    return (safe.word & ~6) | bits, result


class Supervisor:
    """One per route visit. The random run ID indexes this in-memory launch only."""
    def __init__(self, checks, route, env):
        self.checks = checks
        self.root = checks.capture.parent
        self.proof = self.root / PROOF
        self.ack = self.root / ACK
        self.marker = self.root / "wipe.txt"
        self.epoch = int(env["OSO_HEALTH_EPOCH"])
        self.level = route.level
        p = route.progress
        revision = p.revision + (p.level != self.level)
        self.visit = (p.campaign_id, revision, self.level, route.entry, route.first)
        self.entry_args = None if route.entry is None else " ".join(map(str, route.entry))
        self.incoming = optional(checks.entry, cp.MAX_STATE)
        if p.level != self.level:
            require(self.incoming and hashlib.sha256(self.incoming).hexdigest() ==
                    getattr(route.prepare_entry, "entry_sha256", None), "unbound transfer")
        require(0 < self.epoch < 2**64 and checks.level == self.level
                and supported(self.level, env),
                "unsupported visit")
        self.run = self.pending = None
        self.started = False

    def _launch(self, env, base, evidence=None):
        require(not self.marker.exists() and env.get("OSO_EXPECT_MAP") == self.level
                and env.get("OSO_ENTRY") == self.entry_args
                and env.get("OSO_HEALTH_EPOCH") == str(self.epoch)
                and all(env.get(key) == "1" for key in
                        ("OSO_CAMPAIGN", "OSO_RESTART", "OSO_HEALTH_TRANSFER"))
                and supported(self.level, env),
                "unexpected host launch")
        self.proof.unlink(missing_ok=True)
        self.ack.unlink(missing_ok=True)
        child = clean(env)
        self.run = secrets.token_bytes(16)
        self.base = base
        child["OSO_WIPE_RUN"] = self.run.hex()
        if evidence is not None:
            # Issue only to this child; never mutate the reusable listener env.
            self.pending = seal(b"OWD1" + self.run + evidence[20:-4])
            child["OSO_TICK_BASE"] = str(base)
            child["OSO_WIPE_DELTA"] = self.pending.hex()
            child.pop("OSO_TEST_CHECKPOINT", None)
        return child

    def finish(self):
        checks = self.checks
        candidate, self.candidate = self.candidate, None
        matched = candidate and checks.requested and checks.pending == candidate[1]
        accepted = checks.finish()
        # PREVIOUS also returns True, but rejects the primary digest.
        if matched and accepted and candidate[1] not in checks.rejected:
            self.cold = candidate
        return accepted

    def start(self, env, *, cold=None):
        base = int(env.get("OSO_TICK_BASE", "0"))
        require(not self.started and 0 <= base < 0xffffffff and base+1 == self.visit[-1],
                "duplicate launch or wrong initial boundary")
        self.started = True
        self.cold = self.candidate = None
        if (cold and self.checks.campaign and self.checks.requested
                and self.checks.slot is not None and self.checks.pending
                and cold == (base, self.checks.pending)):
            self.candidate = cold
        return self._launch(env, base)

    def rollback(self, env):
        """A clean, unarmed wipe rotates the nonce but keeps the original visit."""
        base = int(env["OSO_TICK_BASE"])
        require(self.run and self.pending is None and self.base < base < 0xffffffff
                and not has_proof(self.root), "unexpected unarmed restart")
        return self._launch(env, base)

    def confirmed(self):
        """Call before finish/persistence. Missing ack while running means wait."""
        if self.pending is None:
            return True
        reply = optional(self.ack, SIZE)
        if reply is None:
            return False
        require(reply == self.pending, "wrong application acknowledgement")
        require(self.checks.requested == (self.pending[52:56] == FULL), "wrong recovery path")
        if self.checks.requested:
            require(cp.bounded(self.checks.result, 32) == b"OK\n", "pair not committed")
        self.ack.unlink()
        self.pending = None
        return True

    def restart(self, env, route, slot=None):
        """After clean process exit, drain and final persistence; before unlinking wipe.txt."""
        run, self.run = self.run, None  # burn even on failure
        require(run and self.confirmed() and not self.checks.requested, "unconfirmed launch")
        try:
            marker = cp.bounded(self.marker, 12)
            require(re.fullmatch(rb"[1-9][0-9]{0,9}\r?\n", marker), "bad wipe marker")
            tick = int(marker)
            p, checks = route.progress, self.checks
            require(route.confirmed and self.base < tick <= 0xffffffff
                    and tick == route.last_state == route.last_world and tick >= route.first
                    and (p.campaign_id, p.revision, p.level, p.entry, route.first) == self.visit
                    and route.level == checks.level == self.level and route.entry == p.entry,
                    "unconfirmed visit or final frame")
            # A confirmed wipe wins even if its additional evidence is torn.
            for path in (self.marker, checks.outgoing, checks.departure,
                         self.root / "transition.txt", self.root / "transition-entry.txt",
                         self.root / "campaign-complete.txt"):
                path.unlink(missing_ok=True)
            evidence = cp.bounded(self.proof, SIZE)
        finally:
            self.proof.unlink(missing_ok=True)
        if checks.campaign:
            require(slot and p.snapshot == cp.bounded(checks.campaign, 65536)
                    and checks.identity == p.campaign_id, "stale campaign")
            expected = Progress._snapshot(checks.campaign, p.revision, p.snapshot)
            require((slot.path, slot.entry_sha256, slot.revisit) ==
                    (expected.path, expected.entry_sha256, expected.revisit)
                    and slot.entry_data(self.level) == self.incoming, "wrong visit slot")
            # Surface generation conflicts before prepare's scratch-error fallback.
            slot.choice(self.level, tick, checks.rejected)
        else:
            require(slot is None, "foreign durable slot")
        require(optional(checks.entry, cp.MAX_STATE) == self.incoming, "changed visit entry")
        checks.prepare(tick, fallback=slot)
        safe = selected(checks, self.incoming, tick)
        boundary = route.first - 1
        require(safe.tick == boundary if safe.kind == ENTRY else
                safe.tick >= route.first or (safe.kind == FULL and safe.tick == boundary
                                             and self.cold == (safe.tick, safe.digest)),
                "generation outside this visit")
        verify(evidence, run, self.epoch, self.level, tick, safe,
               cp.bounded(self.root / "presence.txt", 64),
               life=route.last_life, actors=route.last_owners)
        # No previous candidate can inherit this authority, even after a native rejection.
        checks.previous.unlink(missing_ok=True)
        checks.previous_state.unlink(missing_ok=True)
        checks.escort_previous = None
        return self._launch(env, tick, evidence)
