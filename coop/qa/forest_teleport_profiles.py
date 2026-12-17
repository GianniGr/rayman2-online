"""Read-only forest vs P29 script audit: python -B -m qa.forest_teleport_profiles.

Rows are candidates, not registrations. Verify the installed SNA images against
P29's node specifications and the extra, guarded Learn_31 selector block.
"""
import struct
from dataclasses import dataclass

from campaign.staged_profiles import check, fixed, shapes
from qa.cage_profiles import LEVELS
from qa.grapple_script import ROOT, read_level, require
from qa.mask_profiles import levels, mind
from qa.ski_profiles import Script, node


@dataclass(frozen=True)
class Forest:
    row: tuple  # OsoStagedProfile order; child is a native index, not a UID.
    standard: int
    graph: int
    template: int
    request: int


FORESTS = (
    Forest(("Learn_30", "JCP_STH_teleport_I1", "learn_31", 73, 27, 38, 11, 10, 10, 11, 2),
           0xfde9, 0x107ae7, 0x801, 0xf8537),
    Forest(("Learn_31", "JCP_STH_teleport_I2", "bast_20", 56, 26, 36, 14, 6, 11, 150, 20),
           0x11bf9, 0xf14f3, 0x256d, 0xea753),
)

# Depth, type, operand. Insert after the outer DSG5 == 11 Then, before
# ChangeMap. The inner DSG3 == 70 is false for Learn_30 (previous = 10).
RETURN_ONLY = [
    (2,0,0), (3,1,4), (4,11,3), (4,12,70), (2,0,8),
    (3,2,11), (4,2,12), (5,23,"ST_WORLD"), (5,11,4), (4,12,7),
    (3,2,11), (4,2,12), (5,23,"ST_WORLD"), (5,11,5), (4,3,249),
    (5,2,12), (6,23,"ST_WORLD"), (6,11,42), (5,12,842), (5,12,848),
    (3,4,351), (4,2,12), (5,23,"ST_WORLD"), (5,11,42), (4,12,1023), (4,12,1),
]
TAIL = [
    (1,2,11), (2,2,12), (3,23,"ST_WORLD"), (3,11,59), (2,12,1),
    (1,0,0), (2,1,4), (3,11,5), (3,12,0), (1,0,8), (2,4,139), (3,0,11), (0,8,0),
]


def normalized(data, ptr, start, table=None):
    """Compare complete rules, resolving strings and child-local behaviors."""
    result = []
    for pos in range(start, start + 256*8, 8):
        depth, kind, value = node(data, pos)
        if kind == 20:
            at = ptr(pos)
            value = bytes(data[at:data.index(0, at)])
        elif kind == 28 and table is not None:
            index, remainder = divmod(ptr(pos) - table, 12)
            require(not remainder and 0 <= index < 14, f"Foreign child behavior at {pos:#x}")
            value = index + 1
        result.append((depth, kind, value))
        if not depth:
            require(result[-1] == (0, 8, 0), f"Invalid EndTree at {pos:#x}")
            return result
    raise ValueError(f"Unterminated rule at {start:#x}")


def child_rules(script, profile, refs):
    data, ptr, word = script.data, script.ptr, script.word
    at = script.rule(5) + 25*8
    obj = ptr(at)
    std = ptr(obj + 4)
    index = profile.row[6]
    require(std == profile.template and struct.unpack_from("<3I", data, std) == (0, index, index)
            and data.startswith(b"ALW_Rayseau1\0", std + 80) and data[std+41] & 16,
            f"Wrong Always template at {at:#x}")
    brain = ptr(ptr(obj + 12))
    refs.update(ST_CHILD=word(at), ST_MODEL=word(brain))
    schema = ptr(ptr(ptr(brain + 12)))
    require(word(schema + 8) == 86 and data[schema + 12] == 17, "Wrong child schema")
    for i, layout in ((0, (0,17,0)), (1, (85,0,0)), (4, (84,0,0))):
        require(struct.unpack_from("<3I", data, ptr(schema + 4) + 16*i) == layout,
                f"Wrong child DSG{i}")
    intel = ptr(ptr(brain))
    table = ptr(intel)
    require(word(intel + 4) == 14 and ptr(ptr(brain + 4) + 20) == table, "Wrong child entry")
    rules = {}
    for i in range(14):
        behavior = table + 12*i
        for j in range(data[behavior + 8]):
            tree = normalized(data, ptr, ptr(ptr(behavior) + 4*j), table)
            require(all((t, v) not in ((0, 12), (23, refs["ST_HERO"])) for _, t, v in tree),
                    "Child reads MainActor or fixed Ray")
            rules[i+1, j+1] = tree
    require(rules[3, 1][33:] == [(2,2,11), (3,11,4), (3,12,1), (2,4,69), (3,28,9), (0,8,0)],
            "Wrong child completion write/transition")
    return rules


def verify(base, profile, signatures, fixed_refs):
    level, name, target, uid, family, model, child, radius, previous, selector, rule = profile.row
    path = f"{level}/{level}.sna"
    data = read_level(base, path, {path: LEVELS[level]})
    actor = (profile.standard, uid, family, model, name)
    script = Script(data, actor, 6, 166, 13)
    ptr, word = script.ptr, script.word
    intel = ptr(mind(data, ptr, actor) + 4)
    require(ptr(intel + 20) == script.table and not any(word(profile.standard + k) & 0x10000
            for k in (36, 44)) and [data[script.table + 12*i + 8] for i in range(6)] ==
            [1, 34, 1, 1, 1, 3], f"{level}: wrong entry, NoAI or table")
    layout = [(165,0), (0,17), (4,7), (164,2), (163,2), (162,2), (161,2),
              (8,22), (56,5), (60,11), (72,5), (160,2), (76,9)]
    for i, (offset, kind) in enumerate(layout):
        require(struct.unpack_from("<3I", data, script.fields + 16*i) == (offset, kind, 0),
                f"{level}: DSG{i} layout")
    for slot in (4, 8):
        buf = ptr(script.mem + slot)
        require(data[buf+161:buf+166] == bytes((0, selector, 1, previous, 1))
                and struct.unpack_from("<f", data, buf + 4)[0] == radius and word(buf + 76) == 0
                and ptr(buf) == profile.graph and word(profile.graph + 8) == 3
                and data.startswith(b"JCP_fin\0", ptr(profile.graph + 12)), f"{level}: staged fields")

    refs = dict(fixed_refs, ST_SELECTOR=selector, ST_MAP=word(profile.request + 8),
                ST_LEARN=word(script.rule(2) + 24*8))
    refs.update({f"ST_I{i}": script.target(i) for i in range(2, 7)})
    children = child_rules(script, profile, refs)
    check(data, script.rule(1), [(1,4,88), (2,12,1), (1,4,69), (2,28,"ST_I3"), (0,8,0)], refs)
    for behavior, key in ((3, "entry"), (5, "wait"), (4, "follow"), (2, "prefix")):
        check(data, script.rule(behavior), signatures[key], refs)
    selectors = [normalized(data, ptr, script.rule(2, i)) for i in range(1, 35)]
    require(selectors[0][24] == (3, 20, b"learn_10"), "Wrong prefix destination")
    matches = []
    for i, tree in enumerate(selectors[:-1], 1):
        gate = tree[12:] if i == 1 else tree
        require(gate[:3] == [(1,0,0), (2,1,4), (3,11,5)] and gate[3][:2] == (3,12)
                and gate[4] == (1,0,8), f"{level}: I2 r{i} selector")
        if gate[3][2] == selector:
            matches.append(i)
    require(matches == [rule], f"{level}: ambiguous selector {selector}")
    check(data, script.rule(2, 34), TAIL, refs)
    spec = signatures["exit"]
    if level == "Learn_30":
        spec = spec[:5] + RETURN_ONLY + spec[5:]
    start = script.rule(2, rule)
    check(data, start, spec, refs)
    require(start + (len(spec)-3)*8 == profile.request and
            selectors[rule-1][-2] == (3, 20, target.encode()), f"{level}: wrong request")
    print(f"{level} #{uid}: child={child} model={refs['ST_MODEL']:#x} I2 r{rule} "
          f"{previous}/1 -> {selector} {target} @{profile.request:#x} "
          f"literal=n[{len(spec)-2}] next=n+{len(spec)-1}")
    return children, selectors


def main():
    base = levels()
    signatures = shapes((ROOT / "campaign/oso_staged_teleport.h").read_text(encoding="utf-8"))
    refs = fixed(read_level(base, "Fix.sna"))
    a, b = [verify(base, profile, signatures, refs) for profile in FORESTS]
    require(a == b, "Forest child intelligence or I2 rule tables differ after relocation")
    print(f"Matched {len(a[0])} child rules and {len(a[1])} I2 rules; only #73 needs the long exit.")


if __name__ == "__main__":
    main()
