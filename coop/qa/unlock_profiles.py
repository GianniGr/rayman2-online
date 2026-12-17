"""Read-only PC shot and Lum-door script checks: python -B -m qa.unlock_profiles.

Checks retail predicates, not played acquisition or checkpoint timing.
"""
import struct

from net.permanent_unlocks import PERMANENT_UNLOCKS
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import destination, levels, messages, mind, nodes


DIGESTS = {
    "GLob_10/GLob_10.sna": "3eb17178127a7b8c2cd3437aca6acc48b3967b5d90034feb844abbee41ab5d58",
    "nego_10/nego_10.sna": "f1bad22f4108ff20bce7d12793c4785e39c28a59ec2e00f15050a43cb944da28",
    "Mapmonde/Mapmonde.sna": "4b2296601b5674de8c4f1893ad89bb07f6a50de7dbdb2cc7e0df62a0c55d4087",
}
WORLD = ((2, 12), (23, 0x1b5ad8), (11, 42))
FIX_WORLD = ((2, 12), (23, 0x1b5ad0), (11, 42))
# In the order of the four branches in the negotiation macro.
# Exit ID, Lum threshold, key, destination request, hub label.
DOORS = (
    (40, 550, 1012, "learn_40", 0x505a),
    (33, 475, 1011, "helic_10", 0x5058),
    (21, 300, 1010, "plum_00$01$00", 0x5050),
    (10, 100, 1008, "water_10", 0x504c),
)


def fixed_script(data):
    word, ptr = cage_readers(data)
    world = mind(data, ptr, (0x13ae4, 3, 2, 2, "global"))
    storage = ptr(world + 12)
    field = ptr(ptr(ptr(storage)) + 4) + 42 * 16
    require(struct.unpack_from("<3I", data, field) == (144, 21, 0x80)
            and struct.unpack_from("<2I", data, ptr(storage + 4) + word(field)) == (5, 45),
            "Expected player-saved World IntegerArray[45]")

    # Hero behavior 7 copies the saved key into a temporary Boolean. The
    # two branches choose different actions; the scratch Boolean can reset.
    hero = mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    table = ptr(ptr(ptr(hero)))
    at = ptr(ptr(table + 6 * 12)) + 95 * 8
    nodes(data, at - 16, (2, 11), (11, 113), (3, 248), *FIX_WORLD, (12, 1143),
          (2, 11), (11, 20), (12, 1), (2, 11), (11, 19), (13, 0),
          (0, 0), (11, 113), (0, 8), (4, 72), (11, 110),
          (4, 115), (30, 0x66c0590), (0, 9), (4, 72), (11, 111))
    require(ptr(ptr(at + 16) + 4) == 0x13ae4, "Wrong hero World reference")
    # The projectile also reads 1143 directly, ahead of the grapple test.
    nodes(data, 0x70071d - 8, (0, 0), (3, 248), *FIX_WORLD, (12, 1143),
          (0, 8), (4, 94), (31, 0x1b6c44), (0, 9), (0, 0),
          (3, 248), *FIX_WORLD, (12, 1095))


def glob_script(data):
    word, ptr = cage_readers(data)
    controller = mind(data, ptr, (0x13151, 74, 31, 47, "SDZ_THX"))
    storage = ptr(controller + 12)
    fields = ptr(ptr(ptr(storage)) + 4)
    require(struct.unpack_from("<3I", data, fields + 49 * 16) == (2384, 5, 0)
            and all(word(ptr(storage + slot) + 2384) == 1143 for slot in (4, 8)),
            "Unexpected Globox scene key")
    table = ptr(ptr(ptr(controller)))
    nodes(data, ptr(ptr(table) + 12) + 6 * 8, (3, 248), *WORLD, (11, 49), (11, 115))
    nodes(data, ptr(ptr(table + 12)) + 15 * 8, (4, 351), *WORLD, (11, 49), (12, 1))

    # The closing message writes both the power and 978. Only 1143 is
    # independently consumed by the fixed hero and projectile scripts.
    rule = messages(data, ptr, (0x13361, 75, 32, 48, "SDZ_Glob_Cine"))
    at = rule + 95 * 8
    nodes(data, at - 40, (0, 0), (1, 4), (11, 0), (12, 99), (0, 8),
          (4, 351), *WORLD, (12, 1143), (12, 1), (4, 351), *WORLD, (12, 978), (12, 1))
    destination(data, ptr, at + 17 * 8, "glob_20")

    # Negative control: these grilles can explicitly clear their configured
    # keys. Their nearby ownership tests do not imply permanent progress.
    for actor, key in (((0xcdf9, 36, 25, 34, "ZOR_CageAGolmon"), 958),
                       ((0x10505, 55, 25, 34, "GRP_SUN_Grille_Cage_I5"), 957)):
        grille = mind(data, ptr, actor)
        storage = ptr(grille + 12)
        require(all(word(ptr(storage + slot)) == key for slot in (4, 8)), "Wrong grille key")
        table = ptr(ptr(ptr(grille)))
        nodes(data, ptr(ptr(table + 4 * 12)) + 8 * 8, (4, 351), *WORLD, (11, 0), (12, 0))


def negotiation(data):
    word, ptr = cage_readers(data)
    ray = (0xa8d, 13, 11, 12, "NIK_Ray_Nego_2")
    rule = messages(data, ptr, ray)
    macro = ptr(ptr(ptr(mind(data, ptr, ray)) + 12))
    # Require actual calls. A similar macro is present without a matching
    # call in the shared Lum-counter models of Chase_10 and Earth_10.
    for index, signal in ((72, 4), (153, 99)):
        at = rule + 8 * index
        nodes(data, at - 40, (0, 0), (1, 4), (11, 0), (12, signal), (0, 8), (39, word(at)))
        require(ptr(at) == macro, "Wrong negotiation macro")
    start = ptr(ptr(macro))
    nodes(data, start, (2, 11), (11, 6), (3, 249), *WORLD, (12, 1), (12, 800),
          (2, 5), (11, 6), (3, 249), *WORLD, (12, 1201), (12, 1400),
          (4, 344), (11, 4), (11, 5))

    route = messages(data, ptr, (0x36ed, 22, 15, 17, "NIK_Ptizetre_nego_cine"))
    for i, (exit_id, minimum, key, target, _) in enumerate(DOORS):
        bound = struct.unpack("<I", struct.pack("<f", minimum))[0]
        nodes(data, start + (19 + 23 * i) * 8,
              (0, 0), (1, 4), (11, 5), (12, exit_id), (0, 8),
              (0, 0), (1, 9), (11, 6), (13, bound), (0, 8),
              (4, 351), *WORLD, (12, key), (12, 1), (0, 9))
        at = route + (180 + 26 * i) * 8
        nodes(data, at - 12 * 8, (0, 0), (1, 4), (2, 12), (23, 0x7e50598),
              (11, 27), (12, exit_id), (0, 8))
        nodes(data, at - 16, (2, 11), (11, 4), (3, 248), *WORLD, (12, key),
              (0, 0), (11, 4), (0, 8))
        destination(data, ptr, at + 9 * 8, target)
        nodes(data, at + 10 * 8, (0, 9))
        destination(data, ptr, at + 12 * 8, "mapmonde")


def hub(data):
    word, ptr = cage_readers(data)
    for i, (_, _, key, target, label) in enumerate(reversed(DOORS)):
        at = 0xe65bf + i * 0x9c
        marker = at + 8 * 8
        actor = (23, word(marker))
        nodes(data, at - 8, (0, 0), (3, 248), *WORLD, (12, key), (0, 8),
              (2, 11), (2, 12), actor, (11, 8), (27, label), (0, 9),
              (2, 11), (2, 12), actor, (11, 8), (27, 0x505d))
        name = "YAM_Pastille_" + target.split("$")[0].replace("_", "").capitalize()
        require(data.startswith(name.encode() + b"\0", ptr(ptr(marker) + 4) + 80),
                f"Wrong hub destination for {key}")


def verify(base):
    fixed_script(read_level(base, "Fix.sna"))
    glob_script(read_level(base, "GLob_10/GLob_10.sna", DIGESTS))
    negotiation(read_level(base, "nego_10/nego_10.sna", DIGESTS))
    hub(read_level(base, "Mapmonde/Mapmonde.sna", DIGESTS))
    require(PERMANENT_UNLOCKS == {"glob_10": {1143}, "nego_10": {d[2] for d in DOORS}},
            "Unlock profile differs from the verified retail scripts")


if __name__ == "__main__":
    verify(levels())
    print("Verified GLob_10 shot key 1143 and four nego_10 Lum doors:")
    for _, minimum, key, target, _ in reversed(DOORS):
        print(f"{key}: {minimum} Lums -> {target}")
