"""Bounded ASCII frames shared by the client and the authoritative relay."""
import ipaddress
import math
import re

PORT = 28772
MAX_LINE = 8192
MAX_SEQ = 2147483647
INPUT = re.compile(rb"INPUT ([0-9]{1,10}) ([0-9]{1,2})\r?\n")
INPUTX = re.compile(rb"INPUTX ([0-9]{1,10}) ([0-9]{1,5})\r?\n")
INPUTT = re.compile(rb"INPUTT ([0-9]{1,10}) ([0-9]{1,5}) ([0-9]{1,10})(?: ([0-9]{1,5}))?\r?")
SKIP = re.compile(rb"SKIP ([1-9][0-9]{0,9}) ([1-9][0-9]{0,9})\r?")
NAME = re.compile(rb"[A-Za-z0-9_-]{1,15}")
NUMBER = re.compile(rb"[-+]?[0-9.][0-9.eE+-]{0,30}")
AXIS = re.compile(rb"-?[0-9]{1,5}")
CAST_PAIR = re.compile(rb"([1-9][0-9]{0,4}),([1-9][0-9]{0,9})")
MAX_CAST = 8


def endpoint(address):
    ip, sep, port = address.partition(":")
    if sep and not re.fullmatch(r"[0-9]{1,5}", port):
        raise ValueError("Expected IPv4[:port]")
    port = int(port) if sep else PORT
    if not 1 <= port <= 65535:
        raise ValueError("Port must be 1..65535")
    return str(ipaddress.IPv4Address(ip)), port


def coordinates(values, limit=1e7):
    if len(values) != 3:
        return False
    for token in values:
        if not NUMBER.fullmatch(token):
            return False
        value = float(token)
        if not math.isfinite(value) or abs(value) > limit:
            return False
    return True


def byte_value(token):
    return len(token) <= 3 and token.isdigit() and int(token) <= 255


# Extended WORLD detail, negotiated separately from script interactions.
# Native playback also checks the map, local actor, clip and frame storage.
TEENSIE_FIRST = {b"46": 367, b"35": 323, b"85": 404, b"56": 443, b"37": 346,
                 b"99": 412, b"161": 400, b"30": 339, b"78": 349, b"36": 383}
COUNCIL_FRAMES = (30,60,155,287,120,205,359,31,30,200,125,100,231,158,180,61,90,44,53,36)
ESCORT_FRAMES = (1,17,16,34,94,34,100,1,7,9,11,10,98,13,4)


def valid_cast_pose(uid, family, model, flags, detail):
    if (len(detail) > 8 or not detail.isdigit() or detail.startswith(b"0") or
            not byte_value(flags) or int(flags) & 23 != 6):
        return False
    if (uid, family, model) == (b"56", b"ptizetre_cine", b"SDZ_Pitizetre_C"):
        first, frames = 407, COUNCIL_FRAMES
    elif family == b"ptizetre" and model == b"ARG_Ptizetre" and uid in TEENSIE_FIRST:
        first, frames = TEENSIE_FIRST[uid], ESCORT_FRAMES
    else:
        return False
    clip, number = divmod(int(detail), 65536)
    return ((clip, number) == (1, 0) or
            (0 <= clip-first < len(frames) and 1 <= number <= frames[clip-first]))


def valid_world(fields):
    hp1, hp2, count, truncated, *entities = fields
    if not all(v == b"-1" or byte_value(v) for v in (hp1, hp2)):
        return False
    if (not count.isdigit() or len(count) > 3 or not int(count) == len(entities) <= 192
            or truncated not in (b"0", b"1")):
        return False
    seen = set()
    for entry in entities:
        uid, family, model, flags, hp, maximum, *xyz = entry.split(b",")
        if len(xyz) == 4:
            detail = xyz.pop()
            if byte_value(detail):
                value = int(detail)
                # 1..4 = held, 6 = script activation state, 8 = released fixed object.
                if (not value or value >> 4 not in (0, 1, 2, 3, 4, 6, 8) or
                        (value >> 4 == 6 and (not byte_value(flags) or int(flags) & 7 not in (0, 6))) or
                        (value & 2 and not value & 1) or (value & 8 and not value & 4)):
                    return False
            elif not valid_cast_pose(uid, family, model, flags, detail):
                return False
        if (not uid.isdigit() or len(uid) > 7 or not 1 <= int(uid) <= 1000000
                or not all(map(byte_value, (flags, hp, maximum)))
                or int(uid) in seen or not NAME.fullmatch(family) or not NAME.fullmatch(model)
                or not coordinates(xyz, 1e6)):
            return False
        seen.add(int(uid))
    return True


def valid_platform(fields):
    """Two quantised axes, optionally followed by a four-seat rider mask."""
    count, *entries = fields
    if not (count.isdigit() and len(count) <= 3 and int(count) == len(entries) <= 160):
        return False
    seen = set()
    occupied = 0
    for entry in entries:
        uid, *axes = entry.split(b",")
        if len(axes) == 7:
            tag = axes.pop()
            if not re.fullmatch(rb"R(?:[0-9]|1[0-5])", tag):
                return False
            mask = int(tag[1:])
            if mask & occupied:
                return False
            occupied |= mask
        if (not uid.isdigit() or len(uid) > 7 or not 1 <= int(uid) <= 1000000
                or int(uid) in seen or len(axes) != 6
                or not all(AXIS.fullmatch(v) and abs(int(v)) <= 32767 for v in axes)):
            return False
        seen.add(int(uid))
    return True


def valid_extra(fields):
    """Two fixed records for seats 3 and 4, zero-filled when absent."""
    if len(fields) != 11 or fields[0] not in (b"0", b"4", b"8", b"12"):
        return False
    mask = int(fields[0])
    for bit, offset in ((4, 1), (8, 6)):
        xyz = fields[offset:offset + 3]
        hp, maximum = fields[offset + 3:offset + 5]
        if not coordinates(xyz) or not byte_value(hp) or not byte_value(maximum):
            return False
        if int(hp) > int(maximum):
            return False
        if not mask & bit and (any(map(float, xyz)) or int(hp) or int(maximum)):
            return False
    return True


# One-based actor, native family and model. The two Astro visits share a
# wire tuple, so the tuple cannot identify a visit, even on a baseline.
SHELL_MAPS = {
    b"rodeo_10": (19, 13, 18), b"rodeo_40": (34, 16, 22), b"rodeo_60": (15, 11, 14),
    b"whale_05": (23, 15, 21), b"ile_10": (17, 12, 16),
    b"astro_00": (14, 11, 13), b"astro_10": (14, 11, 13),
}
VEHICLE_MAPS = {
    **SHELL_MAPS, b"ski_10": (27, 14, 18), b"ski_60": (36, 20, 26),
    b"mine_10": (19, 14, 18), b"rhop_10": (24, 17, 22),
}


def valid_vehicle(fields):
    """One published vehicle or an explicit all-zero inactive record."""
    if len(fields) != 19:
        return False
    header, xyz, axes = fields[:7], fields[7:10], fields[10:16]
    animation, hp, maximum = fields[16:]
    if (not all(v.isdigit() and len(v) <= 10 and int(v) <= 0xffffffff
                for v in (*header, animation))
            or not coordinates(xyz)
            or not all(AXIS.fullmatch(v) and abs(int(v)) <= 32767 for v in axes)
            or not byte_value(hp) or not byte_value(maximum) or int(hp) > int(maximum)):
        return False
    uid, family, model, phase, pilot, owner, passengers = map(int, header)
    if phase == 0:
        return not any(map(float, fields))
    # Ski_10 and Ski_60 report only an installed driver. The stationary
    # skier and the serpent remain ordinary map entities before the swap.
    if (uid, family, model) in ((27, 14, 18), (36, 20, 26)):
        if phase != 2:
            return False
    elif (uid, family, model) == (19, 14, 18):
        # Mine's ship remains installed during its zero-HP crash animation.
        if phase != 2 or int(maximum) != 60:
            return False
    elif (uid, family, model) == (24, 17, 22):
        # Rhop_10 uses the fixed adult's HP. Only the installed, living
        # vehicle can describe normal flight; the cinematic double cannot.
        if phase != 2 or not int(hp) or int(maximum) > 110:
            return False
    elif (uid, family, model) not in SHELL_MAPS.values():
        return False
    # Match the native two-axis unpacker. A malformed basis must not
    # become a valid baseline with a different orientation on reconnect.
    x, y = tuple(map(int, axes[:3])), tuple(map(int, axes[3:]))
    norm = 32767**2
    if (any(abs(sum(v*v for v in axis)-norm) >= .002*norm for axis in (x,y)) or
            abs(sum(a*b for a,b in zip(x,y))) >= .002*norm):
        return False
    if not (pilot or owner or passengers):
        return phase in (1, 3)
    return (phase in (2, 3) and 1 <= pilot <= 4 and owner != 0
            and passengers <= 15 and not passengers & (1 << (pilot - 1)))


def valid_air(fields):
    """Four owner/socket/whole-points/limit tuples. Zero tank != absent."""
    if len(fields) != 16 or not all(v.isdigit() and len(v) <= 10 for v in fields):
        return False
    seen = set()
    for i in range(0, 16, 4):
        owner, generation, points, limit = map(int, fields[i:i+4])
        if not (owner or generation or points or limit):
            continue
        if (not 0 < owner <= generation <= 0xffffffff or limit != 300 or points >= limit
                or owner in seen or generation in seen):
            return False
        seen.update((owner, generation))
    return bool(seen)


def valid_movie(tick, fields):
    """Optional CAST is a full snapshot. Jano retains its own choice grammar."""
    if len(fields) < 3 or not all(v.isdigit() and len(v) <= 10 for v in fields[:3]):
        return False
    token, movie, start = map(int, fields[:3])
    if not (1 <= token <= tick and 1 <= movie <= 65536 and 1 <= start <= tick):
        return False
    if len(fields) == 3:
        return True  # Preserve the legacy frame grammar; the relay checks visit and start.
    if token > start:
        return False
    if movie == 65:
        return (len(fields) == 5 and fields[1] == b"65"
                and fields[3] in (b"0", b"1", b"2", b"3", b"4") and fields[4] in (b"12", b"14"))
    count = len(fields) - 5
    if not (1 <= count <= MAX_CAST and fields[3] == b"CAST" and fields[4] == str(count).encode()):
        return False
    seen = set()
    for pair in fields[5:]:
        match = CAST_PAIR.fullmatch(pair)
        if not match:
            return False
        actor, pose = map(int, match.groups())
        # oso_pack_anim allows clip zero. The low word is a one-based frame.
        if actor > 65536 or actor in seen or pose > 0xffffffff or not (pose & 0xffff):
            return False
        seen.add(actor)
    return True


def frame_key(raw):
    """Return (kind, tick) only for one complete, finite snapshot."""
    if len(raw) > MAX_LINE or not raw.endswith(b"\n"):
        return None
    try:
        kind, seq, *fields = (raw[:-2] if raw.endswith(b"\r\n") else raw[:-1]).split(b" ")
        if not (seq.isdigit() and len(seq) <= 10 and 1 <= int(seq) <= 4294967295):
            return None
        if kind == b"STATE":
            valid = (len(fields) == 7 and fields[3] in (b"0", b"1")
                     and coordinates(fields[:3]) and coordinates(fields[4:]))
        elif kind == b"WORLD":
            valid = valid_world(fields)
        elif kind == b"PLATFORM":
            valid = valid_platform(fields)
        elif kind == b"AIRDATA":
            valid = valid_air(fields)
        elif kind == b"OWNERS":
            valid = (len(fields) == 4 and
                     all(v.isdigit() and len(v) <= 10 and int(v) <= 0xffffffff
                         for v in fields))
        elif kind == b"ACTIVE":
            valid = len(fields) == 1 and byte_value(fields[0]) and int(fields[0]) <= 15
        elif kind == b"HEADING":
            valid = fields == [b"1"]
        elif kind == b"SAMPLES":
            valid = (len(fields) == 8 and
                     all(v.isdigit() and len(v) <= 10 and
                         int(v) <= (0x7fffffff if i % 2 else 0xffffffff)
                         for i, v in enumerate(fields)) and
                     all(bool(int(g)) == bool(int(s)) for g, s in zip(fields[::2], fields[1::2])))
        elif kind == b"KEYS":
            valid = (len(fields) in (4, 8, 12) and
                     all(v.isdigit() and len(v) <= (5 if i < 8 else 10) and
                         int(v) <= (32767 if i < 4 else 65536 if i < 8 else 0xffffffff)
                         for i, v in enumerate(fields)))
        elif kind == b"EXTRA":
            valid = valid_extra(fields)
        elif kind == b"VEHICLE":
            valid = valid_vehicle(fields)
        elif kind == b"MOVIE":
            valid = valid_movie(int(seq), fields)
        elif kind == b"EGATE":
            valid = len(fields) == 1 and fields[0] in (b"0", b"1")
        elif kind == b"SCENE":
            valid = (len(fields) == 1 and fields[0].isdigit()
                     and len(fields[0]) <= 10 and int(fields[0]) <= 0xffffffff)
        elif kind == b"MAXHP":
            valid = len(fields)==2 and all(map(byte_value,fields))
        elif kind == b"CELLS":
            valid = len(fields) == 45 and all(
                v.isdigit() and len(v) <= 10 and int(v) <= 0xffffffff for v in fields)
        elif kind == b"FLAGS":
            # Fixed-order player fields on World/GlobalActorMode. Signed
            # native integers are transported as their unsigned bit pattern.
            limits = (0xffffffff, 1, 255, 255, 1, 1, 0xffffffff)
            valid = len(fields) == len(limits) and all(
                v.isdigit() and len(v) <= 10 and int(v) <= ceiling
                for v, ceiling in zip(fields, limits))
        elif kind == b"CREDIT":
            valid = (len(fields) == 3 and
                     all(v.isdigit() and len(v) <= 5 for v in fields[:2])
                     and sum(map(int, fields[:2])) <= 65536
                     and (fields[2] == b"-1" or (fields[2].isdigit() and len(fields[2]) <= 4
                                               and int(fields[2]) <= 1000)))
        elif kind == b"LIFE":
            valid = (len(fields) in (2, 5) and re.fullmatch(rb"[0-9]|1[0-5]", fields[0])
                     and all(re.fullmatch(rb"[0-9]|10", t) for t in fields[1:]))
        else:
            return None
        if valid:
            return kind, int(seq)
    except ValueError:
        pass
    return None
