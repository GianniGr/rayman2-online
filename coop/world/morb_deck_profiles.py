"""Read-only PC Morb_10 deck fixture: python -B -m world.morb_deck_profiles."""
import ast
import json
import re
import struct
from pathlib import Path

from campaign.morb_profiles import NAME, SHA256
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


def verify(data):
    word, ptr = cage_readers(data)
    profiles = []

    def deck(uid, st, name, sector, graphics, dynamics):
        ponton = uid in (26, 27)
        family, model, bits, idle = (19, 24, 0x201213, 2) if ponton else (15, 20, 0x201203, 3)
        inner, outer = (70, 80) if uid == 21 else (40, 50)
        obj = ptr(ptr(st+12)+4)
        require(ptr(obj+4) == st and struct.unpack_from("<3I", data, st) == (family, model, uid-1)
                and data.startswith(name+b"\0", st+80) and word(st+36) == word(st+44) == bits
                and data[st+40:st+44] == bytes((1, 10, inner, outer)), f"Wrong fixed deck #{uid}")
        require(ptr(obj) == graphics and ptr(obj+8) == dynamics and not word(obj+20)
                and ptr(ptr(obj+32)) == sector, f"Wrong deck components or sector #{uid}")
        mind = ptr(ptr(obj+12))
        ai = ptr(mind+4)
        script = ptr(ptr(ai))
        table = ptr(script)
        require(not word(mind+8) and ptr(ptr(mind)) == script and word(script+4) == (3 if ponton else 7)
                and table == ptr(ai+8) == (0x14b727 if ponton else 0x147827)
                and data[table+8] == 2 and data[table+12*(idle-1)+8] == 1, f"Wrong AI #{uid}")
        mem = ptr(mind+12)
        schema = ptr(ptr(mem))
        info = ptr(schema+4)
        if ponton:
            # RumbleAfterLoad attaches a reflex to each OLD_ponton mind,
            # not to the PC model. Check the original I2r1 insertion site.
            require(not word(ptr(mind)+4) and ptr(ai) == ptr(mind)
                    and ptr(ptr(table+12)) == 0x14b8c3
                    and next((i for i in range(60) if data[0x14b8c3+i*8+7] == 8), None) == 59,
                    "Wrong PC ponton model or rumble site")
            require(word(schema+8) == data[schema+12] == 1 and word(info) == 0 and word(info+4) == 2
                    and not word(mem+4) and data[ptr(mem+8)] == 0, "Expected single zero DSG0 byte")
            meshes = ((0xf522c, 18), (0xf5c80, 9), (0xf6390, 12))
        else:
            require(word(info+14*16) == 108 and word(info+14*16+4) == 2
                    and all(data[ptr(mem+n)+108] == 0 for n in (4, 8)), "Expected DSG14 byte zero")
            meshes = ((0xf179c, 12), (0xeff8c, 14), (0xf0808, 14), (0xef908, 10))
        # Native animation determines which physical modules are live.
        entries = ptr(ptr(graphics+12)+4)
        for i, (address, count) in enumerate(meshes):
            physical = ptr(entries+20*i+4)
            zdr = ptr(ptr(physical+4)+12)
            require(zdr == address and struct.unpack_from("<H", data, zdr+44)[0] == count,
                    f"Unexpected physical ZDR #{uid}")
        profiles.append((uid-1, family, model, inner, outer, idle, bits))
        return table

    table = deck(21, 0x534d, b"OLD_tonneau_vase1", 0x42610, 0x5231, 0x53f5)
    bridge = deck(26, 0x7201, b"OLD_ponton3_1", 0x43754, 0x70e5, 0x7895)
    deck(27, 0x7b8d, b"OLD_ponton3_2", 0x43a60, 0x7a71, 0x7c01)
    deck(28, 0x8069, b"OLD_tonneau_vase_I3", 0x43a60, 0x7f4d, 0x80e1)
    deck(56, 0x11d95, b"SUN_OLD_tonneau_vase_I1", 0x43a60, 0x11c79, 0x11e11)
    header = Path(__file__).with_name("oso_sector_union.h").read_text(encoding="ascii")
    rows = re.search(r"\bdecks\[\]\s*=\s*\{([^;]+)\};", header)
    require(rows and ast.literal_eval("[" + rows[1].replace("{", "(").replace("}", ")") + "]")
            == profiles, "Runtime deck profiles differ from retail")
    for other, uid in ((0x4cdd, 20), (0x5775, 22), (0x8461, 29)):
        require(struct.unpack_from("<3I", data, other) == (15, 19, uid-1)
                and not (word(other+36) & 0x1001), "Wrong network barrel")

    def nodes(start, *spec):
        for i, expected in enumerate(spec):
            at = start+i*8
            value, _, depth, kind = struct.unpack_from("<IHBB", data, at)
            if kind in (24, 28):
                value = ptr(at)
            require((depth, kind, value) == expected, f"Unexpected deck node at {at:#x}")

    first = ptr(table)
    # DSG14==0 takes the last ChangeAction; I1r2 stores the position and enters I3.
    nodes(ptr(first), (1,0,0), (2,1,4), (3,11,14), (3,12,1), (1,0,8), (2,4,72),
          (3,24,0x4e31), (1,0,9), (2,0,0), (3,1,4), (4,11,14), (4,12,2),
          (2,0,8), (3,4,72), (4,24,0x4e81), (2,0,9), (3,4,72), (4,24,0x4ed1), (0,8,0))
    nodes(ptr(first+4), (1,2,11), (2,11,7), (2,12,0), (1,2,11), (2,11,1), (2,3,0),
          (1,2,11), (2,11,5), (2,12,0), (1,4,69), (2,28,table+24), (0,8,0))
    nodes(ptr(ptr(table+24)), (1,4,303), (2,11,0), (1,0,0), (2,1,38),
          (3,11,0), (3,23,0x1a22d8), (1,0,8))

    # Ponton I1 leaves NoMechanic clear and NeedModuleMatrices set. DSG0==0
    # selects the intact action. I2 gates the falling action on native hierarchy.
    first = ptr(bridge)
    nodes(ptr(first), (1,4,174), (2,12,16), (2,12,0), (1,4,174), (2,12,2), (2,12,1),
          (1,0,0), (2,1,4), (3,11,0), (3,12,0), (1,0,8), (2,4,72), (3,24,0x72ed), (1,0,9))
    nodes(ptr(first+4), (1,4,341), (2,12,4), (1,4,88), (2,12,1), (1,4,69),
          (2,28,bridge+12), (0,8,0))
    nodes(ptr(ptr(bridge+12)), (1,0,0), (2,2,24), (3,0,12), (3,1,104), (4,0,11), (1,0,8),
          (2,0,0), (3,1,4), (4,11,0), (4,12,0), (2,0,8), (3,4,72), (4,24,0x7351),
          (3,4,174), (4,12,18), (4,12,1), (3,4,174), (4,12,17), (4,12,1))

    # #22 starts two hops away. Its next sector can cover #21 before a landing.
    def neighbors(root):
        sector = ptr(root+4)
        node = ptr(sector+60)
        result = []
        for _ in range(word(sector+68)):
            result.append(ptr(node))
            node = ptr(node+4) if word(node+4) else 0
        return result

    target = 0x42610
    launch = ptr(ptr(ptr(ptr(0x5775+12)+4)+32))
    require(target not in neighbors(launch)
            and 0x420fc in neighbors(launch) and target in neighbors(0x420fc),
            "Unexpected sector activity lists")
    require(0x43a60 in neighbors(0x43754) and 0x43754 in neighbors(0x43a60),
            "Missing mutual bridge sector coverage")


if __name__ == "__main__":
    config = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    verify(read_level(Path(config["gog"]).parent/"Data/World/Levels", NAME, {NAME: SHA256}))
    print(NAME, SHA256, "PASS #21/28/56 I1 -> I3, #26/27 I1 -> I2, rider tests, ZDRs, sector approach")
