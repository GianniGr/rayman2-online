"""Read-only check of the supervisor's fixed yellow Lum receipts.

python -B -m world.fixed_receipt_profiles [--levels PATH]
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path

from net import fixed_lums, generated_lums
from qa.grapple_script import require
from qa.mask_profiles import levels
from world import basic_lum_profiles as basic, fixed_alw_profiles as alw
from world.lum_inventory import ALW, BASIC, inventory


def verify(base=None):
    # One manifest-pinned pass for both native tables and the supervisor.
    result = inventory(levels() if base is None else Path(base))
    expected = {name.casefold(): {} for name in result["maps"]}
    basics, fixed = defaultdict(list), []
    counts = Counter()
    keys = Counter()
    for row in result["sources"]:
        source, level = row["source"], row["level"]
        if source == BASIC:
            basics[level].append(row)
        elif source == ALW:
            fixed.append(row)
        else:
            continue  # Generated children use the tagged suffix.
        actor = row["uid"], row["family"], row["model_id"]
        key, weight = row["key"], row["weight"]
        local = expected[level.casefold()]
        require(actor not in local, f"Duplicate fixed actor {level} {actor}")
        local[actor] = key, weight
        counts[source, weight] += 1
        keys.update(range(key, key + weight))

    require(counts == {(BASIC, 1): 554, (BASIC, 5): 20, (ALW, 1): 54, (ALW, 5): 13},
            f"Unexpected fixed roster: {counts}")
    require(len(keys) == 763 and keys.keys() <= generated_lums.GATE_KEYS and
            {k: n for k, n in keys.items() if n > 1} == {k: 2 for k in range(411, 421)},
            "Unexpected fixed key coverage or Bast_09/Bast_10 overlap")
    fixed.sort(key=lambda r: (r["level"].casefold(), r["uid"]))
    for module, rows in ((basic, basics), (alw, fixed)):
        text = module.HEADER.read_text(encoding="utf-8")
        require(text.count(module.BEGIN) == text.count(module.END) == 1 and
                module.table(rows) in text, f"{module.HEADER.name} differs from installed inventory")

    require(fixed_lums.PROFILES.keys() == expected.keys(), "Supervisor retail map coverage differs")
    for level, local in expected.items():
        require(fixed_lums.PROFILES[level] == local, f"Supervisor fixed receipts differ: {level}")
    return expected


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path, help="Data/World/Levels (default: patched/local.json)")
    checked = verify(cli.parse_args().levels)
    print(f"PASS {sum(map(bool, checked.values()))}/{len(checked)} maps with fixed Lums: "
          "574 basic + 67 fixed Alw, 763 distinct World keys")
