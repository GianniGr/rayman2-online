"""Verify the fixed CHR_lums_basic C profiles against the installed PC SNAs.

python -B -m world.basic_lum_profiles [--levels PATH] [--emit]
--emit prints the replacement table to stdout; neither mode writes files.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path

from qa.grapple_script import require
from qa.mask_profiles import levels
from world.lum_inventory import Actor, BASIC, IDLE_OK, Script, images, inventory


HEADER = Path(__file__).with_name("oso_basic_lums.h")
BEGIN = "/* BEGIN retail basic Lums */"
END = "/* END retail basic Lums */"


def profiles(base):
    # inventory pins Fix + all maps, verifies fixed object links, both buffers,
    # schema, subtype and grant script, and excludes the special 1014 branch.
    result = inventory(base)
    rows = defaultdict(list)
    keys = set()
    for r in result["sources"]:
        if r["source"] != BASIC:
            continue
        rows[r["level"]].append(r)
        keys.update(range(r["key"], r["key"] + r["weight"]))
    require(len(keys) == 654 and 1014 not in keys and
            result["excluded"].get("Morb_00 #106 special 1014") == 1, "Unexpected basic keys")
    require({(r["uid"], r["key"]) for r in rows["Learn_10"]} == IDLE_OK,
            "Learn_10 wake profiles changed")

    # The inventory JSON doesn't expose the other reset flag or field init
    # mode. Read those from the same hashed images, not from label heuristics.
    resets = Counter()
    checked = set()
    for level, data, digest in images(base):
        if level not in rows:
            continue
        require(digest == result["sha256"][level], f"{level} changed during audit")
        for r in rows[level]:
            a = Actor(int(r["std"], 16), r["uid"], r["family"], r["model_id"], r["name"])
            s = Script(data, a)
            zone, reset = s.w(a.std + 16), r["reset"]
            require(a.family == 9 and 0 < a.uid <= 255 and 0 < a.model <= 255 and
                    (zone, reset) in ((0, 0), (5, 2), (5, 3)), f"Unexpected actor: {r}")
            resets[zone, reset] += 1
            fields = s.p(s.p(s.model + 8) + 4)
            require(all(s.w(fields + i*16 + 12) == 4 for i in range(7)), f"Field init: {r}")
            take = s.rule(2)
            refs = [(i, s.w(take + i*8)) for i in range(246)
                    if data[take + i*8 + 7] == 11 and s.w(take + i*8) in (5, 6)]
            require(refs == [(33, 5), (43, 5), (46, 5), (234, 6), (240, 6)],
                    f"Unexpected grant/timer references: {r}")
        checked.add(level)
    require(checked == rows.keys() and resets == {(0, 0): 8, (5, 2): 2, (5, 3): 564},
            "Incomplete reset coverage")
    require(Counter(r["weight"] for group in rows.values() for r in group) == {1: 554, 5: 20},
            "Unexpected fixed basic supply")
    return rows


def table(rows):
    maps, actors = [], []
    start = 0
    # Preserve the staged Ski_60 evidence tag (2) for the existing fixture.
    for level in sorted(rows, key=lambda name: (name != "Ski_60", name.casefold())):
        group = sorted(rows[level], key=lambda r: r["uid"])
        model, = {r["model_id"] for r in group}
        require(len(group) == len({r["uid"] for r in group}), f"Duplicate ID: {level}")
        maps.append(f'    {{"{level}",{start},{model},{len(group)}}},')
        start += len(group)
        entries = []
        for r in group:
            key = -r["key"] if r["weight"] == 5 else r["key"]
            entries.append(f'{{{r["uid"]},{r["reset"]},{key}}},')
        actors.append(f"    /* {level} */")
        actors.extend("    " + "".join(entries[i:i+7]) for i in range(0, len(entries), 7))
    return "\n".join([BEGIN, "static const OsoBasicMap oso_basic_maps[]={", *maps, "};",
                      "static const OsoBasicActor oso_basic_actors[]={", *actors, "};", END])


def verify(base=None):
    rows = profiles(levels() if base is None else Path(base))
    header = HEADER.read_text(encoding="utf-8")
    require(header.count(BEGIN) == header.count(END) == 1 and table(rows) in header,
            "C profiles differ from retail; compare --emit to world/oso_basic_lums.h")
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--levels", type=Path, help="Data/World/Levels (default: patched/local.json)")
    parser.add_argument("--emit", action="store_true", help="print the verified retail table")
    args = parser.parse_args()
    if args.emit:
        print(table(profiles(args.levels or levels())))
    else:
        checked = verify(args.levels)
        print(f"PASS {len(checked)} maps: 554 singles + 20 fives = 654 distinct basic keys")
