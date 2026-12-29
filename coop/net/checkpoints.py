"""Validate the native checkpoint pair between Windows engine processes.

Every file belongs to this host's private OSO_DIR. Never import game memory,
paths or checkpoint data from clients or from a previous campaign session.
"""
import math
import hashlib
import json
import os
from pathlib import Path as _Path
import re
import struct
import stat
import tempfile
import time

if __package__:
    from . import fixed_lums as fl
    from . import generated_lums as gl
    from . import health_transfer
    from .permanent_unlocks import with_permanent_unlocks
else:
    import fixed_lums as fl
    import generated_lums as gl
    import health_transfer
    from permanent_unlocks import with_permanent_unlocks

HEADER = struct.Struct("<4s32sIIIiI")
ENTRY = struct.Struct("<III")
MAX_OBJECTS = 512
SCALAR = struct.Struct("<HBB8s")
MAX_SCALARS = 8192
ENEMY = struct.Struct("<IIIHH")
BINDING = struct.Struct("<IIIHHII")
SCRIPT = struct.Struct("<IIIHHIHBB4s")
MAX_BINDINGS = 2048
MAX_STATE = (HEADER.size + MAX_OBJECTS * (ENTRY.size + ENEMY.size + 1) + 24 + health_transfer.SIZE
             + MAX_SCALARS * SCALAR.size + MAX_BINDINGS * (BINDING.size + SCRIPT.size))
MAX_LEDGER = HEADER.size + MAX_OBJECTS * (ENTRY.size + 1) + 8
COORD = re.compile(rb"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[Ee][+-]?[0-9]+)?")


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def patiently(act):
    """A scanner, a backup or a folder in the cloud can hold a file for about a second."""
    until, pause = time.monotonic() + 2, .01
    while True:
        try:
            return act()
        except PermissionError:
            if time.monotonic() >= until:
                raise
            time.sleep(pause)
            pause = min(2 * pause, .1)


class Path(type(_Path())):
    """Opens and removes patiently. Not for the relay's own loop."""
    def open(self, *args, **kwargs):
        return patiently(lambda: super(Path, self).open(*args, **kwargs))

    def unlink(self, missing_ok=False):
        return patiently(lambda: super(Path, self).unlink(missing_ok=missing_ok))


def bounded(path, limit):
    info = path.lstat()
    if not stat.S_ISREG(info.st_mode) or info.st_size > limit:
        raise ValueError("Invalid checkpoint file")
    with patiently(lambda: path.open("rb")) as stream:
        raw = stream.read(limit + 1)
    if len(raw) != info.st_size:
        raise ValueError("Checkpoint changed during read")
    return raw


def glob_bundle(root, level):
    """Read one sealed generation. Only absence allows legacy staging."""
    try:
        raw = bounded(root / "checkpoint-state.pair", 512 + MAX_STATE + 4)
    except FileNotFoundError:
        return None
    row, sep, payload = raw.partition(b"\n")
    row += sep
    state = payload[:-4]
    if (not sep or len(row) > 512 or not 4 <= len(state) <= MAX_STATE
            or (level.casefold() != "glob_10" and state[:4] != b"OSC8")
            or checksum(state[-4:] + row) != int.from_bytes(payload[-4:], "little")
            or not validate(row, state, level, 0xffffffff)):
        raise ValueError("Invalid Globox scratch generation" if level.casefold() == "glob_10"
                         else "Invalid campaign scratch generation")
    return row, state


def scratch_pair(root, level, state_limit=MAX_STATE):
    bundle = glob_bundle(root, level)
    if bundle:
        if len(bundle[1]) > state_limit:
            raise ValueError("Invalid checkpoint file")
        return bundle
    return bounded(root / "checkpoint.txt", 512), bounded(root / "checkpoint-state.bin", state_limit)


def replace_bytes(path, data):
    """Durably publish one host sidecar from a temporary sibling."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        tmp = Path(out.name)
        try:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        except BaseException:
            out.close()
            tmp.unlink(missing_ok=True)
            raise
    try:
        patiently(lambda: os.replace(tmp, path))
    finally:
        try:
            os.unlink(tmp)
        except (FileNotFoundError, PermissionError):
            pass  # Moved into place, or still held: a stray copy is harmless.


def valid_scripts(raw, fields, *, player=False, level=None):
    count = int.from_bytes(raw[:4], "little")
    if not 1 <= count <= MAX_BINDINGS or len(raw) != 4 + count * SCRIPT.size:
        return False
    widths = {0: 1, 1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4}
    cells = set()
    identities = {}
    for uid, family, model, index, width, kind, flags, memory, element, value in SCRIPT.iter_unpack(raw[4:]):
        # A fixed actor cannot change family or model between its scalar
        # registrations and its array cells in the same checkpoint.
        if identities.setdefault(uid, (family, model)) != (family, model):
            return False
        # Exactly one host-only Boolean is proven outside the SAI registry.
        # Zero is reserved for this local tag, never a player transfer.
        if not flags:
            if (player or level != "Morb_20" or (uid, index) in fields or
                    (uid, family, model, index, width, kind, memory, element, value) !=
                    (28, 20, 22, 6, 1, 0, 0, 0, b"\1\0\0\0")):
                return False
            fields.add((uid, index))
            continue
        if kind == 21:
            if ((uid, index, width, flags, memory) != (3, 42, 4, 0x5084, 1)
                    or (uid, index) in fields or not 1 <= element <= 45 or element in cells
                    or max(family, model) > 0x7fffffff or (player and (family or model))):
                return False
            cells.add(element)
            continue
        if (not 1 <= uid <= 65536 or max(family, model) > 0x7fffffff or index >= 255
                or (uid, index) in fields or widths.get(kind) != width or any(value[width:])
                or flags & 0xfc00 != 0x5000 or flags & 0x3c0 not in (0x80, 0x200, 0x280)
                or memory > 1 or element):
            return False
        if player and ((uid, family, model) != (3, 0, 0) or flags & 0x3c0 != 0x80):
            return False
        if ((uid, kind, flags, memory) == (3, 0, 0x5084, 1)
                and index in (20, 49, 50) and value[0] > 1):
            return False  # These exact World booleans are shared in FLAGS.
        fields.add((uid, index))
    return not cells or (len(cells) == 45 and (3, 42) not in fields)


def valid_extension(magic, extension, *, level=None):
    """Validate packed SAI save scalars before staging native state."""
    if magic == b"OSC1":
        return not extension
    if magic == b"OSC6":
        if len(extension) < 4 or extension[-4:-2] != bytes((3, 43)) or extension[-1] >= extension[-2]:
            return False
        magic, extension = b"OSC5", extension[:-4]
    if magic in (b"OSC3", b"OSC4", b"OSC5"):
        n = int.from_bytes(extension[:4], "little")
        end = 4 + n * SCALAR.size
        if len(extension) < end + 4 or (n and not valid_extension(b"OSC2", extension[:end])):
            return False
        count = int.from_bytes(extension[end:end+4], "little")
        after = end + 4 + count * ENEMY.size
        if count > MAX_OBJECTS or len(extension) < after:
            return False
        if magic == b"OSC3" and (not count or len(extension) != after):
            return False
        seen = set()
        for uid, family, model, hp, maximum in ENEMY.iter_unpack(extension[end+4:after]):
            if magic in (b"OSC4", b"OSC5") and not hp and maximum & 256:
                maximum -= 256
            if (not 1 <= uid <= 65536 or uid in seen or max(family, model) > 0x7fffffff
                    or not hp < maximum <= 255):
                return False
            seen.add(uid)
        if magic == b"OSC3":
            return True
        bindings = int.from_bytes(extension[after:after+4], "little")
        end = after + 4 + bindings * BINDING.size
        if (bindings > MAX_BINDINGS or len(extension) < end
                or (magic == b"OSC4" and (not (bindings or count) or len(extension) != end))):
            return False
        fields, ordinals = set(), set()
        for uid, family, model, index, width, kind, slot in BINDING.iter_unpack(extension[after+4:end]):
            if (not 1 <= uid <= 65536 or max(family, model) > 0x7fffffff
                    or index >= 255 or slot >= n or kind > 0x7fffffff
                    or (uid, index) in fields or slot in ordinals):
                return False
            flags = SCALAR.unpack_from(extension, 4 + slot * SCALAR.size)[0]
            if (not flags & 0x280 or flags & 0x140
                    or {0x1000: 1, 0x2000: 2, 0x3000: 4}.get(flags & 0xfc00) != width):
                return False
            fields.add((uid, index))
            ordinals.add(slot)
        return magic == b"OSC4" or valid_scripts(extension[end:], fields, level=level)
    if magic != b"OSC2" or len(extension) < 4:
        return False
    count = int.from_bytes(extension[:4], "little")
    if not 1 <= count <= MAX_SCALARS or len(extension) != 4 + count * SCALAR.size:
        return False
    widths = {0x8000: 1, 0x1000: 1, 0x2000: 2, 0x3000: 4, 0x4000: 8}
    for flags, memory, bit, raw in SCALAR.iter_unpack(extension[4:]):
        kind = flags & 0xfc00
        if (kind not in widths or not flags & 0x3c0 or memory > 1
                or any(raw[widths[kind]:])):
            return False
        if kind == 0x8000:
            if bit > 7 or raw[0] not in (0, 1 << bit):
                return False
        elif bit:
            return False
    return True


def valid_entry(raw, level, tick=None, *, health_epoch=None):
    if len(raw) < HEADER.size + 8:
        return False
    magic, name, key, a, b, c, n = HEADER.unpack_from(raw)
    scalars = int.from_bytes(raw[HEADER.size:HEADER.size+4], "little")
    end = HEADER.size + 4 + scalars * SCALAR.size
    if (magic not in (b"OSP1", b"OSP2", b"OSP3") or name.lower() != level.encode("ascii").lower().ljust(32,b"\0")
            or not key or (tick is not None and tick != key) or any((a,b,c,n))
            or checksum(raw[:-4]) != int.from_bytes(raw[-4:], "little")
            or (magic == b"OSP1" and (not scalars or end != len(raw)-4))
            or (magic == b"OSP2" and not valid_scripts(raw[end:-4], set(), player=True))
            or (scalars and not valid_extension(b"OSC2", raw[HEADER.size:end]))):
        return False
    if magic == b"OSP3":
        pos = len(raw) - 4 - health_transfer.SIZE
        if (scalars or pos != end + 4 + 52 * SCRIPT.size
                or not valid_scripts(raw[end:pos], set(), player=True)
                or not registered_world(raw)):
            return False
        try:
            block = health_transfer.decode(raw[pos:-4])
        except ValueError:
            return False
        if health_epoch is not None and block.epoch != health_epoch:
            return False
    if magic in (b"OSP2", b"OSP3") and gl.FIVES.get(level.casefold()) and not gl.replay_safe(
            level, registered_awards(raw, gl.WORLD_KEYS)):
        return False
    return all(not memory and flags & 0xc0 and not flags & 0x300
               for flags, memory, _, _ in SCALAR.iter_unpack(raw[HEADER.size+4:end]))


# Keys are one-based in the native World script. Protect a newly observed
# key only on its reviewed source map. Any key already on entry must survive.
# qa.cage_profiles checks both this table and the native host table
# against the same retail identities and script predicates.
CAGE_PROFILES = {
    "bast_20": {(28, 17, 26): 845, (84, 17, 26): 846},
    "cask_10": {(33, 17, 23): 888, (55, 17, 23): 887},
    "cask_30": {(42, 16, 31): 889, (44, 16, 31): 890, (98, 16, 31): 891},
    "chase_10": {(38, 22, 30): 854, (55, 22, 30): 855, (58, 22, 30): 856, (63, 22, 30): 857, (88, 22, 30): 858},
    "chase_22": {(53, 14, 28): 859, (55, 14, 28): 860},
    "earth_10": {(28, 17, 21): 901, (52, 17, 21): 900},
    "earth_20": {(61, 19, 30): 902, (62, 19, 30): 903},
    "earth_30": {(55, 22, 29): 905, (56, 22, 29): 904, (77, 22, 29): 906},
    "glob_20": {(37, 26, 33): 874, (55, 26, 33): 873},
    "glob_30": {(17, 12, 16): 871, (40, 12, 16): 872},
    "helic_10": {(46, 20, 28): 907, (54, 20, 28): 908},
    "helic_20": {(41, 20, 23): 909, (42, 20, 23): 910},
    "ile_10": {(45, 24, 30): 919},
    "learn_10": {(64, 27, 36): 841, (78, 27, 36): 840},
    "learn_30": {(24, 17, 22): 843, (52, 17, 22): 842},
    "learn_31": {(53, 25, 34): 844},
    "learn_40": {(57, 15, 34): 917, (58, 15, 34): 918},
    "learn_60": {(19, 14, 18): 847, (43, 14, 18): 848},
    "morb_00": {(53, 25, 32): 911},
    "morb_10": {(78, 26, 38): 913, (84, 26, 38): 914, (106, 26, 38): 912, (161, 26, 38): 915},
    "morb_20": {(37, 25, 27): 916},
    "nave_10": {(138, 24, 30): 892, (139, 24, 30): 893, (140, 24, 30): 894},
    "nave_15": {(48, 19, 25): 895, (100, 19, 25): 896},
    "nave_20": {(96, 22, 30): 897},
    "plum_00": {(43, 24, 31): 883, (54, 24, 31): 885, (78, 24, 31): 884},
    "plum_10": {(51, 25, 30): 886},
    "plum_20": {(36, 24, 29): 881, (38, 24, 29): 880, (56, 24, 29): 879, (60, 24, 29): 882},
    "rodeo_10": {(17, 11, 16): 865, (31, 11, 16): 864, (44, 11, 16): 863},
    "rodeo_40": {(22, 15, 20): 867, (32, 15, 20): 868, (66, 15, 20): 866},
    "rodeo_60": {(37, 15, 20): 870, (39, 15, 20): 869},
    "seat_11": {(34, 19, 30): 898, (43, 19, 30): 899},
    "ski_10": {(34, 18, 22): 849, (35, 18, 22): 850, (36, 18, 22): 851, (54, 18, 22): 852},
    "ski_60": {(34, 18, 24): 853},
    "water_10": {(37, 23, 32): 861, (74, 23, 32): 862},
    "whale_00": {(39, 19, 28): 875},
    "whale_05": {(42, 25, 34): 876},
    "whale_10": {(19, 14, 18): 878, (64, 14, 18): 877},
}
LOCAL_AWARDS = {level: frozenset(profile.values()) for level, profile in CAGE_PROFILES.items()}
LOCAL_AWARDS["bast_22"] = frozenset({1095})
# Registered Morb_00 ownership only. Keep rescue 911 independent of the
# full-heal Lum; neither a retired actor nor a gate count proves this bit.
LOCAL_AWARDS["morb_00"] |= {1014}
# qa.mask_profiles verifies each Poloc controller's DSG 49 and matching
# World[42] write. A visit alone is not evidence that the mask was earned.
LOCAL_AWARDS.update({
    "poloc_10": frozenset({1112}),
    "poloc_20": frozenset({1113}),
    "poloc_30": frozenset({1114}),
    "poloc_40": frozenset({1115}),
})
LOCAL_AWARDS = with_permanent_unlocks(LOCAL_AWARDS)
PERMANENT_KEYS = frozenset().union(*LOCAL_AWARDS.values())


WORLD_SCALARS = frozenset({(6, 5), (20, 0), (45, 2), (46, 2), (49, 0), (50, 0), (67, 5)})


def _world_scripts(state):
    """Return script records from a structurally validated checkpoint or entry."""
    if not state:
        return ()
    magic, _, _, _, _, _, count = HEADER.unpack_from(state)
    player = magic in (b"OSP2", b"OSP3")
    if not player and magic not in (b"OSC5", b"OSC6", b"OSC7", b"OSC8"):
        return ()
    pos = HEADER.size + count * ENTRY.size
    for layout in ((SCALAR,) if player else (SCALAR, ENEMY, BINDING)):
        pos += 4 + int.from_bytes(state[pos:pos+4], "little") * layout.size
    n = int.from_bytes(state[pos:pos+4], "little")
    return tuple(SCRIPT.iter_unpack(state[pos+4:pos+4+n*SCRIPT.size]))


def registered_awards(state, keys=PERMANENT_KEYS):
    """Known permanent bits of a validated complete World tuple, or None."""
    scripts = _world_scripts(state)
    if len(scripts) < 52:
        return None
    expected = set(WORLD_SCALARS)
    cells = {}
    for uid, _, _, index, _, kind, flags, memory, element, value in scripts:
        if (uid, flags, memory) != (3, 0x5084, 1):
            continue
        if index == 42 and kind == 21 and element:
            cells[element-1] = int.from_bytes(value, "little")
        else:
            expected.discard((index, kind))
    if expected or cells.keys() != set(range(45)):
        return None
    return _award_bits(cells, keys)


def _award_bits(cells, keys):
    return frozenset(key for key in keys
                     if cells[(key-1)//32] & (1 << ((key-1)%32)))


def registered_progress(state):
    """Backward-compatible grapple predicate for the movement checks."""
    keys = registered_awards(state)
    return None if keys is None else 1095 in keys


def registered_world(state):
    return registered_awards(state) is not None


def local_awards(level, state):
    return LOCAL_AWARDS.get(level.casefold(), frozenset()).intersection(registered_awards(state) or ())


def entry_awards(path, level, keys=PERMANENT_KEYS):
    try:
        entry = path if isinstance(path, bytes) else bounded(path, MAX_STATE)
    except (FileNotFoundError, ValueError):
        return None
    return registered_awards(entry, keys) if valid_entry(entry, level) else None


def world_entry(path, level):
    keys = entry_awards(path, level)
    return None if keys is None else 1095 in keys


def _visit_keys(level):
    return LOCAL_AWARDS.get(level.casefold(), frozenset()) | gl.GATE_KEYS


def retains_progress(level, newer, entry, *snapshots):
    """Preserve each verified unlock independently. Other fields may change."""
    keys = PERMANENT_KEYS | gl.GATE_KEYS
    current = registered_awards(newer, keys)
    incoming = entry_awards(entry, level, keys)
    observed = [registered_awards(state, keys) for state in snapshots]
    if current is None:
        return incoming is None and all(item is None for item in observed)
    if incoming and not incoming <= current:
        return False
    local = _visit_keys(level)
    # Apply the same coverage rule at capture, wipe and departure. An OSC8
    # bit from another level is a carry constraint, never a new local award.
    for source, owned in zip(snapshots, observed):
        scope = keys if level.casefold() == "glob_10" and source and source[:4] == b"OSC8" else local
        if owned and not (scope & owned) <= current:
            return False
    return True


def cage_receipts(level, raw):
    """Fixed cages may retire after the grant. Never infer the reverse."""
    profile = CAGE_PROFILES.get(level.casefold())
    if not raw or not profile:
        return frozenset()
    # Match the native legacy reader. These older full snapshots have
    # no World cells and carry actor retirement only, never a new award.
    count = HEADER.unpack_from(raw)[-1]
    end = HEADER.size + count * ENTRY.size
    ids = {actor[0] for actor in profile}
    items = {item for item in ENTRY.iter_unpack(raw[HEADER.size:end]) if item[0] in ids}
    if not items <= profile.keys() or any(item in items for item, _ in weighted_items(raw)):
        return None
    if items and level.casefold() != "learn_10" and raw[:3] == b"OSC":
        if raw[:4] in (b"OSC1", b"OSC2", b"OSC3", b"OSC4"):
            return frozenset()
        scripts = _world_scripts(raw)
        if len(scripts) == len(WORLD_SCALARS) and WORLD_SCALARS == {
                (index, kind) for uid, _, _, index, _, kind, flags, memory, element, _ in scripts
                if (uid, flags, memory, element) == (3, 0x5084, 1, 0)}:
            return frozenset()
    return frozenset(profile[item] for item in items)


def require_cage_flags(level, ledger, state, *, departure=False):
    if not ledger:
        return
    required = cage_receipts(level, ledger)
    if required is None:
        raise ValueError(f"{level} invalid cage receipt")
    if required and not required <= (registered_awards(state) or frozenset()):
        raise ValueError(f"{level} cage receipt lacks World ownership {sorted(required)}")
    if ledger[:4] == b"OSL2":
        weighted = weighted_items(ledger)
        owned = registered_awards(state, gl.WORLD_KEYS)
        gl.require_transfer(level, ledger, weighted, owned, departure=departure)
        fl.require_owned(level, weighted, owned, counter=ledger[-6:-4], historical=not departure)


def retains_generation(prior, row, state, entry, level):
    """Use the same monotonicity and coverage rules on disk and at a wipe."""
    if prior:
        tick = int(row.split()[2])
        if tick <= prior[0]:
            return (tick, row, state) == prior[:3]
        if (level.casefold() == "glob_10" and prior[2][:4] == b"OSC8"
                and state[:4] != b"OSC8" and escort_awards(level, prior[2])):
            return False
        if not weighted_items(prior[2]) <= weighted_items(state):
            return False
    return retains_progress(level, state, entry, prior[2] if prior else None)


def valid_awards(raw, count, lums, yellow):
    """Only per-actor observations can justify unprofiled one- or five-unit awards."""
    if not 0 < count <= MAX_OBJECTS or len(raw) != count + 4 or yellow <= 0:
        return False
    weights = raw[:count]
    return (raw[-4:-2] == bytes((3, 43)) and raw[-2] == raw[-1] + yellow <= 127
            and all(w in (0, 1, 5) for w in weights)
            and count - weights.count(0) <= lums and sum(weights) == yellow)


def _matches_health_scalars(extension, block):
    """Check distinct candidate registrations. Only native code knows addresses."""
    count = int.from_bytes(extension[:4], "little")
    needed = list(block.fixed[:3])  # H,C,L; restart HP has no SAI scalar.
    for flags, memory, bit, value in SCALAR.iter_unpack(extension[4:4 + count * SCALAR.size]):
        if (flags, memory, bit) == (0x1084, 1, 0) and value[0] in needed:
            needed.remove(value[0])
    return not needed



_MARKER_MASKS = {
    b"bast_10": 7,
    b"bast_20": 7,
    b"bast_22": 1,
    b"cask_10": 3,
    b"cask_30": 3,
    b"chase_10": 31,
    b"chase_22": 7,
    b"earth_10": 15,
    b"earth_20": 7,
    b"earth_30": 7,
    b"glob_10": 3,
    b"glob_20": 1,
    b"helic_10": 31,
    b"helic_20": 1,
    b"ile_10": 1,
    b"learn_30": 3,
    b"learn_31": 3,
    b"learn_40": 15,
    b"learn_60": 1,
    b"mine_10": 1,
    b"morb_00": 127,
    b"morb_10": 511,
    b"morb_20": 1,
    b"nave_10": 7,
    b"nave_15": 7,
    b"nave_20": 7,
    b"plum_00": 63,
    b"plum_10": 15,
    b"plum_20": 127,
    b"rodeo_10": 1,
    b"seat_10": 1,
    b"seat_11": 1,
    b"ski_10": 1,
    b"vulca_10": 511,
    b"vulca_20": 31,
    b"water_10": 1,
    b"water_20": 1,
    b"whale_00": 3,
    b"whale_05": 1,
    b"whale_10": 1,
}


def _glob_contact(magic, name):
    """Return only a canonical nonlegacy GLob_10 contact witness."""
    if (magic != b"OSC8" or len(name) != 32 or name[:16].lower() != b"glob_10".ljust(16, b"\0")
            or name[16:20] != b"GC01"):
        return None
    uid, active, seat, reserved = name[20:24]
    if (uid not in (56, 76) or reserved or active > 15 or seat > 3 or not active & (1 << seat)
            or (seat == 1 and active & 3 == 3)):
        return None
    return uid, active, seat


def _glob_contact_valid(contact, fields, state, extension, health, awards):
    # This is the saved roster. A later listener can have different owners,
    # occupied seats and leases. Held guest rows can exceed the old roster.
    uid, active, seat = contact
    if (not health or health.continuation != health.presence or active & ~health.presence
            or (active ^ health.presence) & 1 or bool(active & 12) != (fields[0] == b"CP2")):
        return False

    def single(x):
        return struct.unpack("<f", struct.pack("<f", float(x)))[0]

    def distance(a, b):
        # Native loads binary32 points, then promotes the coordinate
        # differences to double before squaring.
        return sum(single(x-y)**2 for x, y in zip(a, b))

    anchor = tuple(map(single, (16730.6211, -3356.79907, -18582.457) if uid == 56 else
                        (16807.25, -3390.75195, -18568.5234)))
    poses = [tuple(map(single, fields[i:i+3])) for i in range(3, len(fields), 3)]
    prior, at = poses[seat ^ 1], poses[seat]
    if (any(p != prior for i, p in enumerate(poses) if i != seat)
            or not 2.25 < distance(prior, anchor) <= 12.25
            or distance(at, anchor) > 2.25 or distance(prior, at) > 4):
        return False

    # Check the writer's protected state before selecting this generation.
    # Native restore additionally binds both marker actors and the handback.
    _, _, _, lums, cages, yellow, count = HEADER.unpack_from(state)
    if (count > 15 or cages or lums != count or (count and yellow != count)
            or awards[:-4] != bytes([1])*count):
        return False
    end = 4 + int.from_bytes(extension[:4], "little") * SCALAR.size
    if int.from_bytes(extension[end:end+4], "little") != 1:
        return False
    enemy = ENEMY.unpack_from(extension, end+4)
    if enemy[:4] != (31, 21, 30, 0) or not enemy[4] & 256:
        return False
    scripts = _world_scripts(state)
    if len(scripts) != 52 or any(r[:3] != (3, 2, 2) for r in scripts):
        return False
    owned = registered_awards(state, (*range(251, 301), 958, 1143))
    if owned is None or 958 not in owned or 1143 in owned:
        return False
    ids = (51, 52, 53, 54, 39, 40, 41, 42, 43, 44, 58, 59, 60, 61, 62)
    expected = {(actor, 9, 37) for key, actor in enumerate(ids, 271) if key in owned}
    items = ENTRY.iter_unpack(state[HEADER.size:HEADER.size + count * ENTRY.size])
    return (len(expected) == count and expected == set(items)
            and (not count or awards[-1] == 50 - len(owned - {958})))


def _checkpoint_name(magic, name):
    # Normalize only a canonical tagged name, never the bytes being hashed.
    if magic == b"OSC8" and len(name) == 32 and name[30:] == bytes(2):
        if _glob_contact(magic, name):
            name = name[:16] + bytes(8) + name[24:]
        level = name[:24].rstrip(b"\0").lower()
        allowed = _MARKER_MASKS.get(level, 0)
        tag = b"LM01" if level == b"learn_30" else b"LM02"
        if name[24:28] == tag and 0 < int.from_bytes(name[28:30], "little") <= allowed:
            return name[:24] + bytes(8)
    return name


def validate(record, state, level, boundary):
    if not record.endswith(b"\n") or record.count(b"\n") != 1:
        return False
    fields = (record[:-2] if record.endswith(b"\r\n") else record[:-1]).split(b" ")
    if (len(record) >= 512 or len(fields) != {b"CP1": 9, b"CP2": 15}.get(fields[0])
            or not re.fullmatch(rb"[A-Za-z0-9_]{1,15}", fields[1])):
        return False
    if fields[1].lower() != level.encode("ascii").lower() or not re.fullmatch(rb"[0-9]{1,10}", fields[2]):
        return False
    tick = int(fields[2])
    if not 1 <= tick <= min(boundary, 0xffffffff):
        return False
    for value in fields[3:]:
        if len(value) > 32 or not COORD.fullmatch(value):
            return False
        x = float(value)
        if not math.isfinite(x) or abs(x) > 1e6:
            return False
    if len(state) < HEADER.size + 4:
        return False
    magic_on_disk = state[:4]
    magic, name, stamp, lums, cages, yellow, count = HEADER.unpack_from(state)
    end = HEADER.size + count * ENTRY.size
    extension = state[end:-4]
    # Strip only from the structural view. FNV and the slot fingerprint
    # cover the original pair, including the listener's complete OHP1.
    health = None
    if magic == b"OSC8":
        try:
            health = health_transfer.decode(extension[-health_transfer.SIZE:])
        except ValueError:
            return False
        extension = extension[:-health_transfer.SIZE]
    weighted = magic in (b"OSC7", b"OSC8")
    if weighted:
        awards = extension[-count-4:]
        if health is not None and yellow in (-1, 0):
            # OSC8 always carries a weight per item and the W43 slot.
            if len(awards) != count + 4 or any(awards):
                return False
        elif not valid_awards(awards, count, lums, yellow):
            return False
        magic, extension = b"OSC5", extension[:-count-4]
    if (_checkpoint_name(magic_on_disk, name) != fields[1].ljust(32,b"\0")
            or stamp != tick or count > MAX_OBJECTS or lums + cages > count
            or not -1 <= yellow <= 1000 or len(state) < end + 4
            or not valid_extension(magic, extension, level=level)
            or checksum(state[:-4]) != int.from_bytes(state[-4:], "little")):
        return False
    if magic == b"OSC6" and (not lums or yellow <= 0 or yellow + state[-5] > state[-6]):
        return False
    # A generated receipt is a tagged suffix, never a fixed actor ID.
    entries = ENTRY.iter_unpack(state[HEADER.size:end])
    owned = (registered_awards(state, gl.WORLD_KEYS)
             if weighted or gl.FIVES.get(level.casefold()) else None)
    if health is not None and (owned is None or not _matches_health_scalars(extension, health)):
        return False
    contact = _glob_contact(magic_on_disk, name)
    if contact and not _glob_contact_valid(contact, fields, state, extension, health, awards):
        return False
    if not gl.replay_safe(level, owned) or not gl.valid_items(level, state, entries, owned):
        return False
    if owned is not None and weighted:
        try:
            fl.require_owned(level, weighted_items(state), owned, counter=awards[-2:])
        except ValueError:
            return False
    required = cage_receipts(level, state)
    return required is not None and (not required or required <= local_awards(level, state))


def ledger_items(raw, level, tick=None):
    """Validate a map departure, which has no positions, script or enemy data."""
    if len(raw) < HEADER.size + 4:
        return None
    magic, name, key, lums, cages, yellow, count = HEADER.unpack_from(raw)
    end = HEADER.size + count * ENTRY.size
    if (magic not in (b"OSL1", b"OSL2") or not key or (tick is not None and tick != key)
            or name.lower() != level.encode("ascii").lower().ljust(32, b"\0")
            or not 1 <= count <= MAX_OBJECTS or count != lums + cages
            or not -1 <= yellow <= 255
            or len(raw) != end + (count + 8 if magic == b"OSL2" else 4)
            or checksum(raw[:-4]) != int.from_bytes(raw[-4:], "little")):
        return None
    entries = tuple(ENTRY.iter_unpack(raw[HEADER.size:end]))
    if not gl.valid_items(level, raw, entries):
        return None
    items = set(entries)
    ids = {uid for uid, _, _ in entries}
    required = cage_receipts(level, raw)
    if required is None or len(required) > cages:
        return None
    if magic == b"OSL2":
        return items if valid_awards(raw[end:-4], count, lums, yellow) else None
    # Only these two observed actor IDs award five yellow Lums while
    # consuming a single fixed actor. All other IDs retain the unit bound.
    bundle = {"bast_09": 14, "bast_10": 57}.get(level.casefold()) in ids
    if bundle and (not lums or 0 <= yellow < 5):
        return None
    return items if yellow <= lums + (4 if bundle else 0) else None


def weighted_items(raw):
    """Only call with validated data. Ignore temporary unweighted map objects."""
    if not raw or raw[:4] not in (b"OSL2", b"OSC7", b"OSC8"):
        return set()
    count = HEADER.unpack_from(raw)[-1]
    end = HEADER.size + count * ENTRY.size
    weights = gl.award_payload(raw, count)[:-4]
    return {(entry, weight) for entry, weight in
            zip(ENTRY.iter_unpack(raw[HEADER.size:end]), weights) if weight}


def escort_awards(level, state):
    """Only validated World awards and weighted receipts. Never infer escort position."""
    if level.casefold() != "glob_10":
        return frozenset()
    # Legacy snapshots can contain unrelated door flags from other maps.
    # Preserve their visit-local rule; entry awards are checked separately.
    scope = (PERMANENT_KEYS | gl.GATE_KEYS) if state[:4] == b"OSC8" else _visit_keys(level)
    keys = registered_awards(state, scope) or ()
    return frozenset(keys) | weighted_items(state)


def ledger_awards(raw):
    return {(item[0], weight) for item, weight in weighted_items(raw)}


def retains_ledger(state, prior):
    """A full restore bypasses entry replay, so it must carry the whole prior ledger."""
    if not prior:
        return True
    if not state:
        return False
    old, new = HEADER.unpack_from(prior), HEADER.unpack_from(state)
    def items(raw, header):
        return set(ENTRY.iter_unpack(raw[HEADER.size:HEADER.size + header[-1] * ENTRY.size]))
    return (_checkpoint_name(*old[:2]).lower() == _checkpoint_name(*new[:2]).lower()
            and all(new[i] >= old[i] for i in (3, 4, 5))
            and items(prior, old) <= items(state, new)
            and weighted_items(prior) <= weighted_items(state))


def ledger_slot(campaign, identity, level):
    key = (identity + "/" + level.casefold()).encode("ascii")
    suffix = hashlib.sha256(key).hexdigest()[:24] + ".osl"
    return campaign.with_name(campaign.name + "." + suffix), key


def read_ledger(campaign, identity, level, *, strict=True):
    path, key = ledger_slot(campaign, identity, level)
    try:
        data = bounded(path, MAX_LEDGER + 32)
    except FileNotFoundError:
        return None
    except ValueError:
        if strict:
            raise
        return None
    raw = data[32:]
    if hashlib.sha256(key + raw).digest() == data[:32] and ledger_items(raw, level):
        return raw
    if strict:
        raise ValueError(f"Invalid collectible ledger for {level}")
    return None


class Checkpoints:
    def __init__(self, folder, level, *, campaign_path=None, campaign_id=None, inspect_snapshot=None):
        root = Path(folder)
        self.campaign = Path(campaign_path) if campaign_path else None
        if self.campaign and not re.fullmatch(r"[a-f0-9]{32}", campaign_id or ""):
            raise ValueError("Missing or invalid campaign identity")
        self.identity = campaign_id
        self.departure = root / "collectibles.exit"
        self.revisit = root / "collectibles.entry"
        self.ledgers = {}
        self.staged = None
        self.capture = root / "checkpoint.txt"
        self.state = root / "checkpoint-state.bin"
        self.restore = root / "restore.txt"
        self.result = root / "restore-result.txt"
        self.previous = root / "restore-previous.txt"
        self.previous_state = root / "checkpoint-state.previous"
        self.outgoing = root / "checkpoint-state.exit"
        self.entry = root / "checkpoint-state.entry"
        self.pending_ledger = None
        self.inspecting = inspect_snapshot is not None
        if self.inspecting:
            self.level = level
            self._recover_departure(inspect_snapshot)
            return
        if self.campaign:
            self._recover_departure()
        self.change_map(level)

    def _ledger_slot(self, level):
        return ledger_slot(self.campaign, self.identity, level)

    def _ledger(self, level, *, strict=False):
        if self.campaign is None:
            return self.ledgers.get(level.casefold())
        return read_ledger(self.campaign, self.identity, level, strict=strict or self.inspecting)

    def _require_committed_cages(self, state):
        """Earlier maps can still own rescues when an entry copy is missing."""
        for level in CAGE_PROFILES.keys() | gl.PROFILES.keys() | fl.PROFILES.keys():
            require_cage_flags(level, self._ledger(level, strict=True), state)

    def inspect_ledgers(self, visited, state):
        """Check committed ledgers, including a pending promotion, without replay."""
        if not self.inspecting:
            raise ValueError("Expected read-only campaign inspection")
        count = 0
        for level in visited:
            raw = self.staged[1] if self.staged and self.staged[0] == level else self._ledger(level)
            if raw:
                require_cage_flags(level, raw, state)
                count += 1
        return count

    def _pending_slot(self, snapshot):
        key = hashlib.sha256(self.identity.encode("ascii") + snapshot).digest()
        name = self.campaign.name + "." + key.hex()[:24] + ".osl.pending"
        return self.campaign.with_name(name), key

    def prepare_departure(self, previous, snapshot):
        """Before replacing the JSON, durably stage only this destination's ledger."""
        if self.campaign is None:
            return
        path, key = self._pending_slot(snapshot)
        if self.staged is None:
            # A retry may have the same route as an interrupted JSON write
            # but no longer contain the same pickups.
            path.unlink(missing_ok=True)
            self.pending_ledger = None
            return
        level, raw = self.staged
        if previous != level:
            raise ValueError("Collectible departure does not match the source visit")
        self._check_departure(level, raw)
        replace_bytes(path, hashlib.sha256(key + raw).digest() + raw)
        self.pending_ledger = path

    def _recover_departure(self, snapshot=None):
        """Replay a confirmed departure if the host stopped before ledger promotion."""
        if snapshot is None:
            snapshot = bounded(self.campaign, 65536)
        path, key = self._pending_slot(snapshot)
        try:
            data = bounded(path, MAX_LEDGER + 32)
        except FileNotFoundError:
            return
        profile = json.loads(snapshot)
        level = profile.get("previous")
        raw = data[32:]
        if (profile.get("campaign_id") != self.identity or not level
                or hashlib.sha256(key + raw).digest() != data[:32]
                or not ledger_items(raw, level)):
            raise ValueError("Invalid pending collectible departure")
        self.staged = (level, raw)
        self.pending_ledger = path
        if self.inspecting:
            self._check_departure(level, raw)
        else:
            self.commit_departure()

    def _check_departure(self, level, raw):
        if not retains_ledger(raw, self._ledger(level, strict=True)):
            raise ValueError("Departure would lose committed collectibles")

    def commit_departure(self):
        """Only after the relay confirms the destination's first frame pair."""
        if self.staged is None:
            return
        level, raw = self.staged
        if self.pending_ledger is not None:
            active, _ = self._pending_slot(bounded(self.campaign, 65536))
            if active != self.pending_ledger:
                raise ValueError("Uncommitted collectible departure")
        self._check_departure(level, raw)
        if self.campaign is None:
            self.ledgers[level.casefold()] = raw
        else:
            path, key = self._ledger_slot(level)
            replace_bytes(path, hashlib.sha256(key + raw).digest() + raw)
            if self.pending_ledger is not None:
                self.pending_ledger.unlink(missing_ok=True)
                self.pending_ledger = None
        self.staged = None

    def prepare_health_entry(self, env, committed):
        """Bind the engine to the original entry, even after the clock advances on a wipe."""
        env.pop("OSO_HEALTH_ENTRY", None)
        env.pop("OSO_ESCORT_REQUIRED", None)
        if self.requested and self.escort_required:
            row = bounded(self.restore, 512)
            state = bounded(self.state, MAX_STATE)
            if hashlib.sha256(row + state).digest() != self.pending:
                raise ValueError("Globox checkpoint changed before launch")
            if self.escort_previous:
                previous = bounded(self.previous, 512) + bounded(self.previous_state, MAX_STATE)
                if hashlib.sha256(previous).digest() != self.escort_previous:
                    raise ValueError("Globox backup changed before launch")
            elif self.previous.exists() or self.previous_state.exists():
                raise ValueError("Unexpected Globox backup")
            env["OSO_ESCORT_REQUIRED"] = "1"
        if not committed or committed[:4] != b"OSP3":
            return
        if not valid_entry(committed, self.level) or bounded(self.entry, MAX_STATE) != committed:
            raise ValueError("Mismatched health entry before launch")
        # A full checkpoint owns the placement and HP. Never pre-apply an older visit entry.
        if self.requested:
            return
        tick = HEADER.unpack_from(committed)[2]
        env["OSO_HEALTH_ENTRY"] = f"{tick}:{committed[-4:][::-1].hex()}"

    def change_map(self, level, transition=None, *, fallback=None, require_world=False,
                   health_epoch=None, last_yellow=None, published_cells=None):
        outgoing = None
        staged = None
        if transition is not None:
            try:
                raw = bounded(self.outgoing, MAX_STATE)
            except FileNotFoundError:
                pass
            except ValueError:
                if self.campaign:
                    raise
            else:
                if valid_entry(raw, level, transition, health_epoch=health_epoch):
                    outgoing = raw
                elif self.campaign or raw[:4] == b"OSP3":
                    raise ValueError("Invalid World transfer at departure")
            if health_epoch is not None and (not outgoing or outgoing[:4] != b"OSP3"):
                raise ValueError("Missing requested OSP3 health transfer at departure")
            if require_world and not registered_world(outgoing):
                raise ValueError("Missing complete World transfer after registered host frames")
            # A guest can see a grant before any checkpoint or retirement.
            # Compare only reviewed ownership, allowing new exit-script writes.
            if published_cells is not None:
                required = _award_bits(published_cells, _visit_keys(self.level))
                missing = required - (registered_awards(outgoing, required) or frozenset())
                if missing:
                    raise ValueError(f"Departure would lose published World awards {sorted(missing)}")
            # A quick exit can precede the first checkpoint. Keep the
            # complete incoming transfer intact if the next one is torn.
            prior = fallback.candidate(self.level, transition, self.rejected) if fallback else None
            bundle = glob_bundle(self.capture.parent, self.level)
            try:
                row, state = bundle or (bounded(self.capture, 512), bounded(self.state, MAX_STATE))
            except (FileNotFoundError, ValueError):
                state = None
            else:
                if (not validate(row, state, self.level, transition)
                        or hashlib.sha256(row + state).digest() in self.rejected):
                    state = None
            incoming = fallback.entry_data(self.level) if fallback else None
            if not retains_progress(self.level, outgoing, incoming or self.entry,
                                    state, prior[2] if prior else None):
                raise ValueError("Missing complete World transfer or earned power from the current visit")
            try:
                ledger = bounded(self.departure, MAX_LEDGER)
                if ledger_items(ledger, self.level, transition):
                    staged = (self.level, ledger)
                elif self.campaign:
                    raise ValueError("Invalid collectible ledger at departure")
            except FileNotFoundError:
                pass
            except ValueError:
                if self.campaign:
                    raise
            awards = weighted_items(staged[1] if staged else None)
            # A pickup after the checkpoint can already be visible to guests.
            # Only the final paired host tick supplies a floor: scripts may
            # grant more before departure, and a wipe can roll back older ticks.
            if (last_yellow and last_yellow[0] == transition
                    and sum(weight for _, weight in awards) < last_yellow[1]):
                raise ValueError("Departure would lose published yellow awards")
            if self.campaign:
                if not staged and self._ledger(self.level):
                    raise ValueError("Departure would lose committed collectibles")
                required = weighted_items(state) | weighted_items(prior[2] if prior else None)
                if not required <= awards:
                    raise ValueError("Departure would lose checkpoint yellow awards")
            # Validate the outgoing transfer before discarding scratch data.
            if staged:
                require_cage_flags(self.level, staged[1], outgoing, departure=True)
            if self.campaign or self.ledgers:
                self._require_committed_cages(outgoing)
        self.rejected = set()
        self.staged = staged
        self.revisit.unlink(missing_ok=True)
        self.departure.unlink(missing_ok=True)
        ledger = self._ledger(level)
        if ledger:
            self.revisit.parent.mkdir(parents=True, exist_ok=True)
            self.revisit.write_bytes(ledger)
        self.entry.unlink(missing_ok=True)
        if outgoing:
            replace_bytes(self.entry, outgoing)
        self.outgoing.unlink(missing_ok=True)
        self._clear(level)
        return outgoing

    def _clear(self, level):
        self.level = level
        self.escort_required = False
        self.escort_previous = None
        self.requested = False
        self.pending = self.slot = None
        for path in (self.capture.with_name("checkpoint-state.pair"),
                     self.capture.with_name("checkpoint-state.pending"),
                     self.capture, self.state, self.restore, self.result,
                     self.previous, self.previous_state):
            path.unlink(missing_ok=True)

    def _stage(self, record, state, slot):
        # Pin the fingerprint before launch. The next capture may race the
        # supervisor polling the acknowledgement for the previous one.
        self.pending = hashlib.sha256(record + state).digest()
        self.slot = slot
        required = escort_awards(self.level, state)
        self.escort_required = bool(required)
        self.escort_previous = None
        self.previous.unlink(missing_ok=True)
        self.previous_state.unlink(missing_ok=True)
        if slot is not None:
            try:
                older = slot.candidate(self.level, int(record.split()[2]) - 1, self.rejected)
            except ValueError:
                if not required:
                    raise
                # Conflicting older awards cannot authorize a backup. The
                # selected primary has already passed the full coverage test.
                older = None
            if older and required and not required <= escort_awards(self.level, older[2]):
                older = None
            if (older and 1014 in local_awards(self.level, state)
                    and 1014 not in local_awards(self.level, older[2])):
                older = None
            if older and not retains_ledger(older[2], self._ledger(self.level)):
                older = None
            if older and self.campaign:
                try:
                    self._require_committed_cages(older[2])
                except ValueError:
                    older = None
            if older:
                self.previous_state.write_bytes(older[2])
                self.previous.write_bytes(older[1])
                if required:
                    self.escort_previous = older[3][:32]
        self.requested = True

    def request_resume(self, slot, boundary=0xffffffff):
        """Called before launch, in empty scratch or following a rejected pair."""
        tick = slot.resume(self.capture.parent, self.level, boundary=boundary,
                           rejected=self.rejected)
        if self.campaign:
            state = bounded(self.state, MAX_STATE) if tick is not None else slot.entry_data(self.level)
            self._require_committed_cages(state)
        if tick is not None:
            state = bounded(self.state, MAX_STATE)
            if not retains_ledger(state, self._ledger(self.level)):
                self._clear(self.level)
                return None
            self._stage(bounded(self.restore, 512), state, slot)
        return tick

    def prepare(self, wipe_tick, *, fallback=None):
        """Called only after engine exit. Preserve successful pairs across wipes."""
        # A simultaneous exit loses to the wipe. Keep the current map's
        # entry state but discard any unpublished transfer and pickup delta.
        self.outgoing.unlink(missing_ok=True)
        self.departure.unlink(missing_ok=True)
        self.restore.unlink(missing_ok=True)
        self.result.unlink(missing_ok=True)
        if fallback:
            fallback.stage_entry(self.capture.parent, self.level)
        bundle = glob_bundle(self.capture.parent, self.level)
        try:
            record, state = bundle or (bounded(self.capture, 512), bounded(self.state, MAX_STATE))
            valid = (validate(record, state, self.level, wipe_tick)
                     and hashlib.sha256(record + state).digest() not in self.rejected)
            if valid:
                prior = fallback.candidate(self.level, wipe_tick, self.rejected) if fallback else None
                if self.campaign:
                    self._require_committed_cages(state)
                valid = (retains_generation(prior, record, state, self.entry, self.level)
                         and retains_ledger(state, self._ledger(self.level)))
        except (OSError, ValueError):
            valid = False
        if not valid:
            self._clear(self.level)
            if fallback is not None:
                self.request_resume(fallback, wipe_tick)
            return self.requested
        if bundle:
            # Stopped engine. Keep the bundle authoritative through both writes
            # and retries; restore.txt is published only after both succeed.
            replace_bytes(self.state, state)
            replace_bytes(self.capture, record)
        self._stage(record, state, fallback)
        with self.restore.open("xb") as file:
            file.write(record)
        return True

    def finish(self):
        """A missing or rejected native acknowledgement invalidates this pair."""
        if not self.requested:
            return None
        self.requested = False
        try:
            reply = bounded(self.result, 32).strip()
        except (OSError, ValueError):
            reply = b""
        # A native rejection signals a mismatched in-memory actor layout.
        # Skip that exact pair on subsequent wipes of this visit only.
        if reply in (b"FAIL", b"PREVIOUS") and self.pending:
            self.rejected.add(self.pending)
            if self.slot is not None:
                self.slot.rejected.add(self.pending)
        previous = reply == b"PREVIOUS" and self.previous.is_file() and self.previous_state.is_file()
        if previous and self.escort_required:
            previous = bool(self.escort_previous)
        ok = reply == b"OK" or previous
        required = self.escort_required
        self.escort_required = False
        self.escort_previous = None
        for path in (self.restore, self.result, self.previous, self.previous_state):
            path.unlink(missing_ok=True)
        if not ok:
            bundle = glob_bundle(self.capture.parent, self.level)
            try:
                body = b"".join(bundle) if bundle else bounded(self.capture, 512) + bounded(self.state, MAX_STATE)
            except (OSError, ValueError):
                body = b""
            if not body or hashlib.sha256(body).digest() == self.pending:
                self._clear(self.level)
        self.pending = self.slot = None
        outcome = "restored previous" if previous else "restored" if ok else "unconfirmed"
        print("Checkpoint", self.level, outcome, flush=True)
        if required and not ok:
            raise ValueError("Globox restore unconfirmed; original checkpoint retained")
        return ok
