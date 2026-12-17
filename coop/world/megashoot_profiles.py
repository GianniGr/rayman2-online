"""Read-only PC MegaShoot audit: python -B -m world.megashoot_profiles [--levels PATH]."""
import argparse
import hashlib
from pathlib import Path
import struct

from net.checkpoints import PERMANENT_KEYS
from net.generated_lums import WORLD_KEYS
from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import levels
from qa.mine_loss_profiles import fixed_loss
from qa.ski_profiles import WORLD, node
from world.lum_inventory import MANIFEST, Script, actors, images


HEADER = Path(__file__).with_name("oso_megashoot.h")
# R21: ID, radius, first SetBooleanInArray instruction (decoded SNA).
SITES = {
    "Astro_00": (30, 2.0, 0x72ebb),
    "Earth_10": (45, 2.0, 0xfe43f),
    "Learn_40": (70, 2.0, 0xfae83),
    "Morb_10": (163, 2.0, 0x17be87),
    "Nave_15": (121, 5.0, 0xda33f),
    "Plum_00": (113, 2.3, 0x1a6ad3),
    "Plum_20": (75, 2.0, 0x15750f),
    "Seat_11": (47, 2.0, 0xadeb3),
}


def check(data, start, *expected):
    for i, token in enumerate(expected):
        pos = start + i*8
        require(node(data, pos) == token, f"Unexpected power script node at {pos:#x}")


def setter(depth, world, key, value):
    return ((depth, 4, 351), (depth+1, 2, 12), (depth+2, 23, world),
            (depth+2, 11, 42), (depth+1, 12, key), (depth+1, 12, value))


def loss(data, start, world, counter):
    # Count both charges. Two -> clear 963; one -> clear 963 or move 962 to 963.
    check(data, start-16*8, (1, 2, 11), (2, 11, counter), (2, 3, 249), (3, 2, 12),
          (4, 23, world), (4, 11, 42), (3, 12, 962), (3, 12, 963),
          (1, 0, 0), (2, 11, counter), (1, 0, 8), (2, 0, 0), (3, 1, 4),
          (4, 11, counter), (4, 12, 2), (2, 0, 8), *setter(3, world, 963, 0),
          (2, 0, 9), (3, 0, 0), (4, 3, 248), (5, 2, 12), (6, 23, world),
          (6, 11, 42), (5, 12, 963), (3, 0, 8), *setter(4, world, 963, 0),
          (3, 0, 9), *setter(4, world, 962, 0), *setter(4, world, 963, 1))


def pickup(level, data, actor):
    require(level in SITES, f"Unexpected MegaShoot map: {level}")
    uid, radius, at = SITES[level]
    w, p = cage_readers(data)
    a = actor.std
    family = a + 76 + 4*w(a+76)
    require(actor.uid == uid and w(family+12) == 0x6068e0 and
            p(family+16) == family+28 and data[family+28:family+38] == b"megashoot\0" and
            (w(a+16), w(a+20), data[a+40], data[a+41]) == (5, 3, 0, 10),
            f"Wrong fixed actor: {level} {actor}")
    obj = p(p(a+12)+4)
    script = Script(data, actor, obj)
    mind = p(p(obj+12))
    mem = p(mind+12)
    schema = p(script.model+8)
    fields = p(schema+4)
    require(p(p(mem)) == schema and script.size == 20 and
            script.fields == [(i*4, 7 if i else 9, 0) for i in range(5)] and
            all(w(fields+i*16+12) == 4 for i in range(5)), f"Wrong {level} DSG schema")
    current = p(mem+8)
    require(data[current+4:current+8] == struct.pack("<f", radius) and
            (not w(mem+4) or data[p(mem+4):p(mem+4)+20] == data[current:current+20]),
            f"Wrong {level} radius or initialization")
    intel = p(script.model)
    require(w(intel+4) == 2 and p(p(mind+4)+8) == p(intel+8) == script.table and
            data[script.table+8] == data[script.table+20] == 1, f"Wrong {level} rules")
    check(data, script.rule(1)+3*8, (1, 4, 69), (2, 28, w(intel)+12), (0, 8, 0))
    take = script.rule(2)
    require(take+73*8 == at, f"Wrong {level} award site")
    check(data, take+51*8, (1, 0, 3), (2, 1, 6), (3, 3, 3), (4, 0, 12),
          (3, 11, 1), (1, 0, 8))
    check(data, at, *setter(2, WORLD, 962, 1), *setter(2, WORLD, 963, 1))
    check(data, take+97*8, (2, 4, 139), (3, 0, 11), (0, 8, 0))
    return f'    {{"{level}",{uid},{actor.family},{actor.model},{radius}f}},'


def verify(base=None):
    manifest = hashlib.sha256()
    rows = {}
    for level, data, digest in images(levels() if base is None else Path(base)):
        manifest.update(f"{level}:{digest}\n".encode())
        if level == "Fix":
            fixed_loss(data)  # Prove the biased reference resolves to global #3, DSG42.
            loss(data, 0x6c893d, WORLD-8, 37)
            continue
        if level == "Mine_10":
            loss(data, 0x126087, WORLD, 4)
        roster, labels = actors(data)
        for actor in roster:
            if labels[actor.model] == "ARG_MegaShoot":
                require(level not in rows, f"Duplicate MegaShoot on {level}")
                rows[level] = pickup(level, data, actor)
    require(manifest.hexdigest() == MANIFEST and rows.keys() == SITES.keys(),
            "Unrecognized PC SNA set or incomplete MegaShoot roster")
    table = "\n".join(["static const OsoMegaProfile oso_mega_profiles[]={", *rows.values(), "};"])
    require(HEADER.read_text(encoding="utf-8").count(table) == 1, "C power profiles differ from retail")
    require({962, 963}.isdisjoint(PERMANENT_KEYS | WORLD_KEYS), "Charges must remain reversible")
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path)
    checked = verify(cli.parse_args().levels)
    print(f"PASS {len(checked)} fixed MegaShoot pickups, native pair, Fix/Mine loss, reversible keys")
