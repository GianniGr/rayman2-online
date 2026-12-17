"""Verify P53 against the installed PC SNA manifest; no game or save is opened."""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import re

from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import levels, nodes
from world.lum_inventory import ALW, CAGE, Script, actors, images, inventory


def declared():
    header = Path(__file__).with_name("oso_cage_lums.h").read_text(encoding="utf-8")
    table = header.split("oso_cage_lum_profiles[]={", 1)[1].split("};", 1)[0].strip()
    for row in table.splitlines():
        match = re.fullmatch(r'\{"(\w+)"((?:,\d+){8})\},', row.strip())
        require(match, f"Malformed cage Lum profile: {row}")
        yield (match[1], *map(int, match[2][1:].split(",")))


def weights():
    """Canonical {lower-case level: {first World key: weight}} for save checks."""
    drops = defaultdict(dict)
    for level, *_, first, count in declared():
        weight = 5 if count >= 5 else 1
        for key in range(first, first + count, weight):
            local = drops[level.casefold()]
            require(key not in local, f"Repeated drop {level}:{key}")
            local[key] = weight
    return dict(drops)


def verify(base):
    # R20 checks both buffers, parent and child schemas, I3 assignments, I2
    # writes, stage membership and the complete retail SHA-256 manifest.
    result = inventory(base)
    groups = defaultdict(list)
    expected = defaultdict(dict)
    for row in result["sources"]:
        if row["source"] != CAGE:
            continue
        level, key = row["level"], row["key"]
        start = (key - 1) // 50 * 50 + 1
        require(result["maps"][level]["bounds"] == (start, start + 49),
                f"Unexpected stage for {level}:{key}")
        require(row["model"] == ALW and row["policy"] == "pool" and
                not any(k in result["shared"] for k in range(key, key + row["weight"])),
                f"Ambiguous source for {level}:{key}")
        groups[level, row["uid"]].append(row)
        expected[level.casefold()][key] = row["weight"]

    actual = []
    for level, data, _ in images(base):
        if level.casefold() not in expected:
            continue
        roster, _ = actors(data)
        w, p = cage_readers(data)
        families = set()
        for actor in roster:
            family = actor.std + 76 + 4 * w(actor.std + 76)
            if w(family + 12) == 0x6068e0 and data.startswith(b"Cage\0", p(family + 16)):
                families.add(actor.family)
        for actor in roster:
            rows = groups.get((level, actor.uid))
            if not rows:
                continue
            parent = Script(data, actor)
            buf, gen = parent.buf, parent.rule(3)
            first, count = w(buf + 16), w(buf + 12)
            child_obj = p(gen + 24 * 8)
            child, = (a for a in roster if a.std == p(child_obj + 4))
            take = Script(data, child, child_obj).rule(2)
            require(families == {actor.family} and 840 <= w(buf) <= 919 and
                    w(actor.std + 20) in (2, 3) and
                    w(child.std + 20) == 0 and child.model == rows[0]["child_model_id"],
                    f"Unexpected generator/template {level} #{actor.uid}")
            # GenerateObject is conditional on the cursor bit being clear;
            # W42 is tested *before* child assignment. I2 reads MainActor,
            # tests distance < 2, then KillPerso(Self) follows the grant.
            for index in (14, 90):
                world = w(gen + (index + 3) * 8)
                require(world in (0x1b5ad0, 0x1b5ad8), "Unexpected cursor World")
                nodes(data, gen + index * 8, (0, 1), (3, 248), (2, 12), (23, world),
                      (11, 42), (11, 8), (0, 8), (2, 11), (11, 7), (3, 66))
            nodes(data, take + 6 * 8, (13, 0x40000000), (0, 8))
            nodes(data, take + 142 * 8, (4, 139), (0, 11))
            actual.append((level, actor.uid, actor.family, actor.model, w(actor.std + 20),
                           w(buf), child.model, first, count))

    require(len(actual) == len(groups) == len({row[5] for row in actual}) == 63,
            "Missing or duplicate generating cages")
    require(sorted(actual) == sorted(declared()), "Cage Lum generator table differs from retail")
    require(weights() == expected, "Cage Lum drop starts/weights differ from retail")
    totals = Counter(w for local in expected.values() for w in local.values())
    require(totals == {1: 101, 5: 27}, "Unexpected generated contact totals")
    return expected


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path, help="Data/World/Levels (default: patched/local.json)")
    drops = verify(cli.parse_args().levels or levels())
    print(f"Verified 63 generators on {len(drops)} maps: 101 singles + 27 fives = 236 keys.")
