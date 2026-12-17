"""Read-only PC audit: python -B -m targeting.jano_contact_profiles [Levels]."""
import argparse
import json
from pathlib import Path
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require
from targeting import check_jano


def verify(data):
    check_jano.verify(data)
    word, ptr = cage_readers(data)

    def nodes(start, *expected):
        for i, (depth, kind, value) in enumerate(expected):
            at = start + i * 8
            require(struct.unpack_from("<IHBB", data, at) == (value, 0, depth, kind),
                    f"Unexpected Vulca_20 node at {at:#x}")

    def table(obj, count):
        mind = ptr(ptr(obj + 12))
        brain = ptr(mind)
        ai = ptr(mind + 4)
        script = ptr(brain)
        require(ptr(ai) == brain and word(script + 4) == count, "Wrong AI model")
        return mind, ptr(script)

    # #41 I2/rule 1: the linked position and GenerateObject are consecutive.
    # The returned d10 is cast to the generated object's own AI model.
    boss = ptr(ptr(0xb9d1 + 12) + 4)
    boss_mind, attacks = table(boss, 24)
    require(ptr(boss + 4) == 0xb9d1 and word(attacks + 20) == 2 and
            ptr(ptr(attacks + 12)) == 0xcf1c3, "Wrong Jano attack")
    nodes(0xcf1c3, (1, 2, 11), (2, 11, 11), (2, 2, 12), (3, 23, 0x1a22d8),
          (3, 9, 0), (1, 2, 11), (2, 11, 10), (2, 3, 66), (3, 23, 0x7e51424),
          (3, 2, 16), (4, 9, 0), (4, 3, 53), (5, 16, 0), (6, 13, 0),
          (6, 13, 0xc1200000), (6, 13, 0x40a00000))
    obj = ptr(0xcf203)
    std = ptr(obj + 4)
    mind, behaviors = table(obj, 9)
    require(struct.unpack_from("<3I", data, std) == (12, 12, 12) and
            data.startswith(b"Alw_Feu\0", std + 80) and
            data.startswith(b"boule_feu\0", 0x16d1) and
            data.startswith(b"Alw_Feu_model\0", 0x16f9) and not word(mind + 8),
            "Unexpected fireball template")
    nodes(0xcf243, (1, 0, 0), (2, 1, 57), (3, 11, 10), (1, 0, 8),
          (2, 2, 11), (3, 2, 12), (4, 2, 25), (5, 35, word(mind)), (5, 11, 10),
          (4, 11, 5), (3, 12, 13))
    # Jano can leave I2 before contact. A pooled fireball can itself spawn
    # other instances of this very model; those children get variant 7.
    nodes(ptr(ptr(attacks + 12) + 4), (1, 4, 88), (2, 12, 1), (1, 4, 69),
          (2, 28, word(ptr(ptr(boss_mind))) + 24))
    for at in (0xc75c3, 0xc76cb, 0xc77e3, 0xc78f3):
        require(ptr(at) == obj and data[at + 7] == 23 and word(at + 72) == word(mind)
                and word(at + 88) == 5 and word(at + 96) == 7, "Unexpected child variant")

    mem = ptr(mind + 12)
    schema = ptr(ptr(mem))
    require(schema == ptr(ptr(mind) + 8) and word(schema + 8) == 66 and
            data[schema + 12] == 12 and data[ptr(mem + 8) + 64] == 0 and
            struct.unpack_from("<3I", data, ptr(schema + 4) + 5 * 16) == (64, 2, 0),
            "Expected byte d5 at offset 64")
    entry = behaviors + 7 * 12
    require(ptr(ptr(mind + 4) + 8) == behaviors and ptr(ptr(behaviors)) == 0xc6b3b
            and not word(entry + 4) and word(entry + 8) == 2 and
            ptr(ptr(entry)) == 0xc7b83 and ptr(ptr(entry) + 4) == 0xc7bdf,
            "Unexpected Alw_Feu behavior table")
    nodes(0xc6e53, (8, 0, 0), (9, 1, 4), (10, 11, 5), (10, 12, 13), (8, 0, 8),
          (9, 4, 72), (10, 24, 0x7e51828), (9, 4, 174), (10, 12, 1), (10, 12, 1),
          (9, 4, 176), (10, 16, 0), (11, 13, 0), (11, 11, 2), (11, 13, 0),
          (9, 4, 69), (10, 28, word(0xc6ed3)), (0, 8, 0))
    require(ptr(0xc6ed3) == entry, "Variant 13 must enter I8")
    nodes(0xc7bc3, (2, 4, 139), (3, 0, 11), (0, 8, 0))  # independent expiry
    nodes(0xc7bdf, (1, 0, 0), (2, 1, 6), (3, 3, 10), (4, 23, 0x1a22d8),
          (3, 13, 0x400ccccd), (1, 0, 8),
          (2, 2, 24), (3, 0, 12), (3, 4, 233), (4, 12, 100), (4, 12, 0),
          (4, 2, 19), (5, 9, 2), (5, 12, 5),
          (2, 2, 24), (3, 0, 12), (3, 4, 232), (4, 12, 100), (4, 12, 0),
          (2, 2, 24), (3, 0, 12), (3, 4, 234), (4, 12, 100), (4, 12, 0),
          (4, 13, 0x40400000), (0, 8, 0))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", type=Path, nargs="?")
    levels = parser.parse_args().levels
    if levels is None:
        config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
        levels = Path(config["gog"]).parent / "Data/World/Levels"
    verify(read_level(levels, check_jano.NAME, check_jano.KNOWN))
    print("PASS Vulca_20 #41 I2 -> Alw_Feu d5=13 -> I8/R2: center <2.2, vector/type/real @100")
