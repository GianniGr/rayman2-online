"""Verify fixed yellow Alw_Lums_Model profiles in the installed PC SNAs.

python -B -m world.fixed_alw_profiles [--levels PATH] [--emit]
--emit prints the replacement C table to stdout. Both modes are read-only.
"""
import argparse
from collections import Counter
from pathlib import Path

from qa.grapple_script import require
from qa.mask_profiles import levels
from world.collectible_gaps import fixed
from world.lum_inventory import ALW, LAYOUTS, Actor, Script, images, inventory


HEADER = Path(__file__).with_name("oso_fixed_alw.h")
BEGIN = "/* BEGIN retail fixed Alw */"
END = "/* END retail fixed Alw */"


def profiles(base):
    # The pinned inventory checks both buffers, full DSG layout, subtype,
    # native grant and stage bounds. A generated child also has model ALW.
    result = inventory(base)
    rows = sorted((r for r in result["sources"] if r["source"] == ALW),
                  key=lambda r: (r["level"].casefold(), r["uid"]))
    by_id = {(r["level"], r["uid"]): r for r in rows}
    require(len(by_id) == len(rows) == 67 and len({r["level"] for r in rows}) == 9 and
            Counter((r["reset"], r["weight"]) for r in rows) ==
            {(3, 1): 54, (3, 5): 10, (0, 5): 3}, "Unexpected fixed Alw roster")
    require({(r["level"], r["uid"], r["model_id"], r["key"]) for r in rows if not r["reset"]} ==
            {("Helic_10", 109, 10, 646), ("Helic_20", 46, 12, 631), ("Helic_20", 47, 12, 636)},
            "Unexpected reset-0 exception")
    require([(r["uid"], r["model_id"], r["key"], r["weight"]) for r in rows
             if r["level"] == "Learn_10"] == [(81, 13, 1399, 1)], "Learn_10 gate changed")
    keys = Counter(k for r in rows for k in range(r["key"], r["key"] + r["weight"]))
    require(len(keys) == 109 and {k: n for k, n in keys.items() if n > 1} ==
            {k: 2 for k in range(411, 421)} and set(result["shared"]) == set(range(411, 421)),
            "Unexpected fixed Alw overlap")

    # Reuse R21's checks of zone reset, all 11 init modes, I1 ownership,
    # I3 approach and I2 contact/retirement on the same hashed images.
    pending = {r["level"] for r in rows}
    for level, data, digest in images(base):
        if level not in pending:
            continue
        require(digest == result["sha256"][level], f"{level} changed during audit")
        for r in rows:
            if r["level"] != level:
                continue
            a = Actor(int(r["std"], 16), r["uid"], r["family"], r["model_id"], r["name"])
            require(a.family == 9 and 0 < a.uid <= 255 and 0 < a.model <= 255,
                    f"Unexpected fixed Alw identity: {a}")
            fixed(Script(data, a), a, r)
        pending.remove(level)
    require(not pending, "Missing fixed Alw map")
    return rows


def table(rows):
    size, fields = LAYOUTS[ALW]
    lines = [BEGIN, f"enum {{ OSO_FIXED_ALW_SIZE={size}, OSO_FIXED_ALW_FIELDS={len(fields)} }};",
             "static const unsigned char oso_fixed_alw_layout[][2]={",
             "    " + "".join(f"{{{offset},{kind}}}," for offset, kind in fields),
             "};", "static const OsoFixedAlw oso_fixed_alw_sources[]={"]
    lines.extend(f'    {{"{r["level"]}",{r["uid"]},{r["model_id"]},{r["reset"]},'
                 f'{r["weight"]},{r["key"]}}},' for r in rows)
    return "\n".join([*lines, "};", END])


def verify(base=None):
    rows = profiles(levels() if base is None else Path(base))
    header = HEADER.read_text(encoding="utf-8")
    require(header.count(BEGIN) == header.count(END) == 1 and table(rows) in header,
            "C profiles differ from installed SNAs; compare --emit to world/oso_fixed_alw.h")
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path, help="Data/World/Levels (default: patched/local.json)")
    cli.add_argument("--emit", action="store_true", help="print the verified retail table")
    args = cli.parse_args()
    if args.emit:
        print(table(profiles(args.levels or levels())))
    else:
        checked = verify(args.levels)
        print(f"PASS {len(checked)} fixed Alw on 9 maps: 54 singles + 13 fives, "
              "109 distinct keys, 3 reset-0 Helic bundles")
