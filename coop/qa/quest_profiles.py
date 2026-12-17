"""Read-only PC World[42] census and Clark/Jano predicates: python -B -m qa.quest_profiles."""
from collections import Counter, defaultdict
import hashlib
import re
import struct

from net.permanent_unlocks import QUEST_UNLOCKS
from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import destination, levels, nodes
from world.lum_inventory import Actor, MANIFEST, Script, actors, images, sources


KEYS = {966, 1101, 1102, 1120, 1122, 1123, 1171, 1172}
WORLD = ((2, 12), (23, 0x1b5ad8), (11, 42))
FIX = ((2, 12), (23, 0x1b5ad0), (11, 42))
SET = (4, 351)
GET = (3, 248)
TRUE = (12, 1)


def sites(data, kind, operand):
    pattern = re.escape(struct.pack("<I", operand)) + rb"..[^\0]" + bytes([kind])
    return (m.start() for m in re.finditer(pattern, data, re.S))


def owners(data, roster, wanted):
    """Resolve each target instruction to all instances sharing its intelligence."""
    w, p = cage_readers(data)
    models = defaultdict(list)
    for actor in roster.values():
        if not w(actor.std+12):
            continue
        obj = p(p(actor.std+12)+4)
        if w(obj+12) and w(p(obj+12)):
            model = p(p(p(obj+12)))
            if w(model):
                models[model].append(actor)
    found = {}
    for model, group in models.items():
        intel = p(model)
        for b in range(w(intel+4)):
            entry = p(intel)+12*b
            for r in range(data[entry+8]):
                root = p(p(entry)+4*r)
                for at in wanted:
                    if at < root or (at-root) % 8 or not all(data[root+6:at+7:8]):
                        continue
                    require(at not in found, f"Ambiguous rule at {at:#x}")
                    found[at] = group
    require(found.keys() == wanted, f"Unbound writes {wanted - found.keys()}")
    return found


def census(level, data, roster, labels, counts, clears, writers):
    w, _ = cage_readers(data)

    def node(at):
        return data[at+7], w(at)

    dynamic = set()
    # Scan all SetBooleanInArray nodes, including macros, reflexes and templates.
    # Requiring the actual World operand prevents a different array slipping in.
    for at in sites(data, *SET):
        ref = FIX if level in ("Fix", "Menu", "Plum_10") else WORLD
        nodes(data, at, SET, *ref)
        kind, arg = node(at+32)
        value = node(at+56 if kind == 2 else at+40)
        require(value in ((12, 0), TRUE), f"Non-literal value at {at:#x}")
        counts["set" if value == TRUE else "clear"] += 1
        if kind == 12:
            if value != TRUE:
                clears.add(arg)
            if arg in KEYS:
                writers.add((level, at, arg))
        elif kind == 11 and arg == 3:
            counts["lum"] += 1
            require(value == TRUE, "Lum clear")
        elif level == "Fix":
            require(value == TRUE, "Fix indirect clear")
            if kind == 2:
                base, count = w(at+40), w(at-8)
                nodes(data, at-40, (2, 11), (11, 83), (12, 0), (4, 76), (12, count),
                      SET, *FIX, (2, 0), (12, base), (11, 83), TRUE, (2, 9), (11, 83))
                require(KEYS.isdisjoint(range(base, base+count)), "Preset overlaps quest")
            else:
                require((at, arg) in ((0x6defd5, 79), (0x6df105, 79), (0x6df551, 83)),
                        "Unexpected Fix loop")
        elif kind == 2 and level == "Mapmonde":
            last = {0xe635b: (12, 0), 0xe74eb: (11, 2)}[at]
            nodes(data, at+32, (2, 0), (12, 960), last, TRUE)
        elif kind == 2:
            nodes(data, at+32, (2, 0), (11, 3), (11, w(at+48)), TRUE)
            require(w(at+48) in (5, 7), "Unknown Lum loop")
            counts["bundle"] += 1
        else:
            require(kind == 11 and arg in (0, 2, 15, 18, 19, 49), "Unknown DSG writer")
            dynamic.add(at)

    # Mapmonde #16 is keyed to 99/99. Check authored exit operands rather
    # than assuming every change to Mapmonde awards the side marker.
    pairs = set()
    for at in sites(data, 4, 343):
        counts["pair"] += 1
        left, right = node(at+8), node(at+16)
        if left[0] == right[0] == 12:
            require((left[1], right[1]) != (99, 99), "Literal side arrival")
        elif level == "Raycap":
            if at == 0x14ceb:
                nodes(data, at-24, (4, 344), (11, 26), (11, 27))  # forwards input
            else:
                nodes(data, at-48, (2, 11), (11, 26), (12, 225), (2, 11), (11, 27), (12, 0))
        elif left[0] == right[0] == 11:
            pairs.add(at)
        elif left == (2, 12):
            nodes(data, at+8, (2, 12), (23, 0x1b5ad0), (11, 67), (12, 99))
        else:
            require((level, left, right) in (("Fix", (11, 61), (12, 99)),
                                            ("Mapmonde", (11, 0), (12, 99)),
                                            ("Mapmonde", (12, 0), (11, 2))), "Unknown exit pair")

    if dynamic or pairs:
        for at, group in owners(data, roster, dynamic | pairs).items():
            index = w(at+32)
            for actor in group:
                s = Script(data, actor)  # checks current and initial buffers agree
                if at in pairs:
                    pair = tuple(data[s.buf+s.fields[w(at+i)][0]] for i in (8, 16))
                    require(pair != (99, 99), f"New Vulca arrival from {actor.name}")
                    continue
                offset, kind, _ = s.fields[index]
                require(kind == 5, "Expected integer key")
                key = w(s.buf+offset)
                if not w(at+40):
                    clears.add(key)
                if key in KEYS:
                    writers.add((level, at, key))
    for row in sources(level, data, roster.values(), labels, Counter()):
        require(KEYS.isdisjoint(range(row["key"], row["key"]+row["weight"])),
                "Fixed or generated Lum overlaps quest")

    # Whole-word assignments can bypass SetBooleanInArray. Account for all
    # qualified World accesses, not just literal keys. The global's own d42
    # references are checked separately in fixed().
    for at in sites(data, 11, 42):
        if (node(at-16), node(at-8), node(at)) not in (WORLD, FIX):
            continue
        op = node(at-24)
        counts[op] += 1
        if op == (2, 26):
            if level == "Menu":
                require(node(at+8) in ((11, 72), (12, 31), (12, 32), (12, 33)), "Menu reset")
            else:
                uid, cell = {"Ly_10": (56, 32), "Ly_20": (75, 33)}[level]
                timer = Script(data, roster[uid])
                require(node(at+8) == (11, 11) and w(timer.buf+timer.fields[11][0]) == cell,
                        "Race time word changed")
        else:
            require(op in (GET, SET, (3, 249)), "Unhandled World access")


def fixed(data):
    world = Script(data, Actor(0x13ae4, 3, 2, 2, "global"))
    require(world.fields[42] == (144, 21, 128)
            and struct.unpack_from("<II", data, world.buf+144) == (5, 45), "World layout")
    nodes(data, 0x6d2371, (2, 11), (2, 26), (11, 42), (12, 32), (12, 12),
          (2, 11), (2, 26), (11, 42), (12, 33), (12, 12))
    for at, var, start, count, offset in ((0x6defd5, 79, 1, 799, 18),
                                         (0x6df105, 79, 1201, 191, 15),
                                         (0x6df551, 83, 1175, 10, 5)):
        nodes(data, at-offset*8, (2, 11), (11, var), (12, start))
        nodes(data, at-(2 if var == 83 else 12)*8, (4, 76), (12, count))
        require(KEYS.isdisjoint(range(start, start+count)), "Fix loop overlaps quest")
    # Fixed menu preset, not a local story receipt. The icon is hidden by
    # 1102; that does not consume or clear 1120.
    nodes(data, 0x6f209d-11*8, (0, 0), (1, 9), (11, 82), (13, 0x40e00000), (0, 8),
          SET, *FIX, (12, 976), TRUE, SET, *FIX, (12, 1123), TRUE, SET, *FIX, (12, 1120), TRUE)
    nodes(data, 0x6d5df1, GET, *FIX, (12, 1120), (0, 8), (0, 1), GET, *FIX, (12, 1102))
    return data


def review(level, data, roster, fix):
    w, p = cage_readers(data)
    _, text = cage_readers(fix)

    def script(uid):
        return Script(data, roster[uid])

    def plans(uid):
        s = script(uid)
        result = {}
        for index in (15, 48):
            at = s.buf+s.fields[index][0]
            require(w(at) == 14, "Expected text array")
            for i in range(w(at+4)):
                key = w(at+8+4*i)
                if key:
                    start = text(0x7514c8+4*(key-20000))
                    result[key] = fix[start:fix.index(0, start)].lower()
        return result

    if level in ("Chase_10", "Earth_10", "Nego_10"):
        uid = {"Chase_10": 129, "Earth_10": 48, "Nego_10": 12}[level]
        macro = p(script(uid).model+12)
        root = p(p(p(macro)+16))
        nodes(data, root+36*8, SET, *WORLD, (12, 966), TRUE)
        require(not list(sites(data, 39, w(macro)+16)), "New call to Lum counter M2")
    elif level == "Menu":
        nodes(data, 0x93dd3, (2, 11), (11, 72), (12, 0), (4, 76), (12, 45),
              (2, 11), (2, 26), *FIX, (11, 72), (12, 0), (2, 9), (11, 72), (4, 77))
    elif level == "Mapmonde":
        marker = script(16)
        require(struct.unpack_from("<3I", data, marker.buf) == (99, 99, 6), "Vulca marker")
        require([uid for uid, a in roster.items() if a.model == 12 and
                 960+w(script(uid).buf+8) in KEYS] == [16], "Other overlapping marker")
        hub = (23, w(p(roster[12].std+12)+4))
        nodes(data, marker.rule(1)+13*8, (0, 1), GET, *WORLD, (2, 0), (12, 960), (11, 2),
              (0, 8), (0, 0), (1, 0), (1, 4), (11, 0), (2, 12), hub, (11, 0),
              (1, 4), (11, 1), (2, 12), hub, (11, 1), (0, 8),
              SET, *WORLD, (2, 0), (12, 960), (11, 2), TRUE)
    elif level in ("Ski_10", "Rodeo_40", "Vulca_20"):
        movies = {"Rodeo_40": {103: 1101, 104: 1102}, "Ski_10": {77: 1123},
                  "Vulca_20": {65: 1120}}
        for uid, key in movies[level].items():
            s = script(uid)
            require(s.fields[49] == (2384, 5, 0) and w(s.buf+2384) == key, "THX key")
            nodes(data, s.rule(1, 4)+48, GET, *WORLD, (11, 49), (11, 115))
            nodes(data, s.rule(2)+120, SET, *WORLD, (11, 49), TRUE)
        if level == "Rodeo_40":
            dummy = script(107)
            nodes(data, dummy.rule(2)+227*8, (0, 0), (1, 4), (11, 0), (12, 75), (0, 8),
                  (0, 0), (1, 49), (11, 2), (0, 8), SET, *WORLD, (12, 1171), TRUE)
            nodes(data, 0x16d287-18*8, (0, 0), (1, 4), (11, 0), (12, 99), (0, 8))
            nodes(data, 0x16d287-24, (4, 343), (12, 60), TRUE, SET, *WORLD, (12, 1101), TRUE)
            destination(data, p, 0x16d287+56, "mapmonde")
            for uid, radius, key in ((55, 5, 1171), (62, 7, 1172)):
                wall = script(uid)
                require(struct.unpack_from("<fII", data, wall.buf) ==
                        (radius, w(roster[53].std+12), key), "Clark wall binding")
                nodes(data, wall.rule(1)+12*8, GET, *WORLD, (11, 2))
                nodes(data, wall.rule(2), (0, 0), (1, 6), (3, 3), (11, 1), (11, 0), (0, 8),
                      SET, *WORLD, (11, 2), TRUE)
            nodes(data, script(109).rule(2), (0, 0), GET, *WORLD, (12, 1123), (0, 8),
                  (0, 0), GET, *WORLD, (12, 1172), (0, 8))
            fx = script(109)
            nodes(data, fx.rule(2)+71*8, GET, *WORLD, (12, 1171))
            for rule, index, field, target in ((1, 143, 3, 104), (5, 4, 0, 103)):
                require(w(fx.buf+fx.fields[field][0]) == w(roster[target].std+12), "Clark branch")
                nodes(data, fx.rule(2, rule)+index*8, (2, 24), (11, field),
                      (4, 174), (12, 17), (12, 0))
            return

        # Both maps instantiate the Jano receiver. Only Ski's #74 normal
        # and skip plans dispatch 98 to its first linked actor.
        ski = level == "Ski_10"
        for uid in ((71, 79) if ski else (63, 67)):
            at = script(uid).rule(2)+643*8
            nodes(data, at-40, (0, 0), (1, 4), (11, 0), (12, 98), (0, 8),
                  SET, *WORLD, (12, 966), TRUE, SET, *WORLD, (12, 1122), TRUE)
            destination(data, p, at+23*8, "vulca_10")
        if ski:
            require(w(script(74).buf+8) == w(roster[71].std+12)
                    and {i for i, t in plans(74).items() if b"/e1498:" in t} == {20170, 20171},
                    "Ski Jano message")
            selector = script(72)
            nodes(data, selector.rule(1), (2, 11), (11, 6), GET, *WORLD, (12, 1101))
            for offset, branch, enabled, target in ((8, 1, 1, 74), (36, 0, 2, 68)):
                require(w(selector.buf+selector.fields[enabled][0]) == w(roster[target].std+12),
                        "Ski movie branch")
                nodes(data, selector.rule(2)+offset*8, (1, 4), (11, 6), (12, branch))
                nodes(data, selector.rule(2)+(offset+12)*8, (2, 24), (11, enabled),
                      (4, 174), (12, 17), (12, 0))
            nodes(data, script(76).rule(1), (2, 11), (11, 0), GET, *WORLD, (12, 1120),
                  (2, 11), (11, 1), GET, *WORLD, (12, 1123))
            nodes(data, script(76).rule(2), (0, 0), (1, 0), (1, 4), (11, 0), TRUE,
                  (1, 4), (11, 1), (12, 0), (0, 8))
        else:
            require(all(b"/e1498:" not in t and b"/e98:" not in t
                        for uid in (61, 65, 70) for t in plans(uid).values()), "Vulca sends 98")
            movie = plans(65)
            require(b"/e102: /e113:" in movie[20203] and b"the end" in movie[20205]
                    and {i for i, t in movie.items() if b"/e97:" in t} == {20207, 20209}
                    and w(script(65).buf+100) == w(roster[62].std+12), "Jano choice or skip")
            at = script(62).rule(2)+148*8
            nodes(data, at-11*8, (0, 0), (1, 4), (11, 0), (12, 97), (0, 8))
            nodes(data, at, SET, *WORLD, (12, 1120), TRUE)
            destination(data, p, at+22*8, "ski_10")
            nodes(data, script(41).rule(23)+16, (4, 343), (12, 135), TRUE)
            destination(data, p, script(41).rule(23)+48, "mapmonde")


def verify(base):
    counts, clears, writers = Counter(), set(), set()
    manifest = hashlib.sha256()
    for level, data, digest in images(base):
        manifest.update(f"{level}:{digest}\n".encode())
        if level == "Fix":
            fix = fixed(data)
            roster, labels = {}, {}
        else:
            actors_here, labels = actors(data)
            roster = {a.uid: a for a in actors_here}
            review(level, data, roster, fix)
        census(level, data, roster, labels, counts, clears, writers)
    require(manifest.hexdigest() == MANIFEST, "Incomplete or unknown PC image set")
    require(counts == {"set": 546, "clear": 53, "lum": 93, "bundle": 93, "pair": 127,
                       SET: 599, GET: 604, (3, 249): 159, (2, 26): 18}, str(counts))
    require(clears == {955, 956, 957, 958, 959, 962, 963, 994, 1023, 1133, 1174,
                       *range(1175, 1186)} and not KEYS & clears, f"World clears: {clears}")
    excluded = {("Fix", 0x6f209d, 1123), ("Fix", 0x6f20cd, 1120),
                ("Chase_10", 0x11317f, 966), ("Earth_10", 0x1003b3, 966),
                ("Nego_10", 0x2707f, 966), ("Vulca_20", 0xe92a7, 966),
                ("Vulca_20", 0xe92d7, 1122)}
    require(excluded <= writers, "Missing shared or preset branch")
    reviewed = defaultdict(set)
    for level, _, key in writers - excluded:
        reviewed[level.casefold()].add(key)
    require(reviewed == QUEST_UNLOCKS and set.union(*reviewed.values()) == KEYS, str(reviewed))
    print("Verified 71 PC images, 599 bit writes, 53 clear sites, 18 qualified word accesses")
    for level in sorted(reviewed):
        print(level, sorted(reviewed[level]))


if __name__ == "__main__":
    verify(levels())
