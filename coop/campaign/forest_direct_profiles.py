"""Read-only PC audit: python -B -m campaign.forest_direct_profiles"""
import ast
from pathlib import Path
import re
import struct

from qa import direct_teleport_profiles as direct
from qa.grapple_script import read_level, require


HERE = Path(__file__).resolve().parent
PROFILES = (
    direct.Profile("Learn_31", "JCP_STH_teleport_I1", "cask_10", 87, 26, 36, 2, 11, 70, 3,
                   0x169a1, 0xeac0f, 0xea1d3,
                   "4248b5f8d7e1a4b359007b0b5968afeaed151d0446e5d6e2a81ec3f19238905c"),
    direct.Profile("Cask_10", "ZOR_Teleport_Learn30", "learn_31", 83, 22, 31, 4, 70, 11, 2,
                   0x119f9, 0xc437b, 0xc37eb,
                   "586aa5d94c932b95a34c616809670114fcf44dbd06742a38b6686034889730b0"),
)


def specs():
    header = (HERE / "oso_forest_direct.h").read_text(encoding="ascii")

    def rows(name):
        body = re.search(r"oso_forest_" + name + r"\[\]=\{([^;]+)\};", header)
        require(body, f"Missing forest table: {name}")
        return ast.literal_eval("[" + body[1].replace("{", "(").replace("}", ")") + "]")

    require(rows("profiles") == [(p.level, p.name, p.destination, p.uid, p.family, p.model,
                                   p.radius, p.previous, p.selector, p.rule) for p in PROFILES],
            "Wrong forest allowlist")
    return dict(direct.runtime_specs(), returning=rows("return"))


def fixed(data):
    direct.fixed(data)
    word, ptr = direct.cage_readers(data)
    mind = direct.actor(data, ptr, 0x13ae4, 3, 2, 2, "global")
    model = ptr(ptr(ptr(mind + 12)))
    require((word(model + 8), data[model + 12]) == (770, 68), "Wrong World schema")
    for k, offset, kind in ((4, 24, 5), (5, 28, 5), (43, 756, 1), (44, 755, 2), (47, 752, 2)):
        require(struct.unpack_from("<3I", data, ptr(model + 4) + 16*k) == (offset, kind, 0),
                f"Wrong global DSG{k}")


def placement(data, ptr, std, uid, xyz):
    wrapper = ptr(std + 12)
    require(ptr(ptr(wrapper + 4) + 4) == std and struct.unpack_from("<I", data, std+8)[0] == uid-1
            and tuple(round(x, 2) for x in struct.unpack_from("<3f", data, ptr(wrapper+36)+4)) == xyz,
            f"Wrong placement #{uid}")
    return wrapper


def arrival(data, level):
    """Verify native level World I1 r1 (placement) and r2 (Lum counters)."""
    word, ptr = direct.cage_readers(data)
    cask = level == "Cask_10"
    if cask:
        identity = (0x237d, 17, 2, 16, "World")
        entry, stats, once_slot, previous, first = 0xb31af, 0xb339b, 5, 11, 401
        hero = placement(data, ptr, 0x12e81, 88, (284.71, -16.03, 25.49))
        camera = placement(data, ptr, 0x13355, 89, (270.12, -16.02, 12.21))
    else:
        identity = (0x55d1, 20, 2, 19, "World")
        entry, stats, once_slot, previous, first = 0xcd883, 0xcda2f, 8, 70, 1
        hero = placement(data, ptr, 0x12959, 60, (-153.16, 525.63, 17.90))
        camera = placement(data, ptr, 0x125f5, 59, (-149.10, 526.48, 18.11))
    mind = direct.actor(data, ptr, *identity)
    script = ptr(ptr(mind))
    table = ptr(script)
    require(ptr(script+8) == ptr(ptr(mind+4)+20) == table and data[table+8] == (3 if cask else 2)
            and ptr(ptr(table)) == entry and ptr(ptr(table)+4) == stats, "Wrong World I1 rules")
    mem = ptr(mind+12)
    fields = ptr(ptr(ptr(mem))+4)
    for k, kind in ((once_slot, 0), (once_slot+1, 5), (once_slot+2, 5)):
        require(word(fields+16*k+4) == kind and
                all(data[ptr(mem+slot)+word(fields+16*k)] == 0 for slot in (4, 8)),
                "Wrong entry variables")
    # Only previous is tested. Exit 1 is saved by the direct adapter.
    branch = [(0,1,1),(11,2,once_slot),(0,1,8),(4,2,344),(11,3,once_slot+1),
              (11,3,once_slot+2),(0,2,0),(1,3,4),(11,4,once_slot+1),(12,4,previous),(0,2,8)]
    if cask:
        cut = placement(data, ptr, 0x73cd, 38, (-15.45, -5.31, -6.2))
        branch += [(2,3,24),(23,4,word(cut+4)),(4,4,174),(12,5,17),(12,5,1)]
        hero_ref, camera_ref = (23,5,word(hero+4)), (23,5,word(camera+4))
    else:
        for i, wrapper in ((1, hero), (2, camera)):
            require(word(fields+16*i+4) == 9 and all(
                ptr(ptr(mem+slot)+word(fields+16*i)) == wrapper for slot in (4, 8)),
                f"Wrong Learn_31 marker DSG{i}")
        hero_ref, camera_ref = (11,5,1), (11,5,2)
    branch += [(4,3,200),(0,4,12),(2,4,24),hero_ref,(3,5,0),
               (2,3,24),(0,4,12),(4,4,433),(2,5,24),(hero_ref[0],6,hero_ref[2]),(3,6,163),
               (2,3,24),(23,4,-1),(4,4,159),(2,3,24),(23,4,-2),(4,4,499),
               (2,3,24),(23,4,-2),(4,4,496),(12,5,1),(12,5,1),(2,5,12),
               (camera_ref[0],6,camera_ref[2]),(9,6,0),
               (2,3,24),(23,4,-2),(4,4,495),(12,5,1),(12,5,1),(2,5,16),
               (2,6,12),(23,7,-1),(9,7,0),(16,6,0),(13,7,0),(13,7,0),(13,7,0x40000000)]
    if cask:
        branch += [(0,2,9),(4,3,139),(23,4,word(camera+4))]
    direct.nodes(data, entry, branch + [(2,2,11),(11,3,once_slot),(12,3,1),(8,0,0)])
    direct.nodes(data, stats + (0 if cask else 41*8), [
        (2,1,11),(2,2,12),(23,3,-3),(11,3,44),(12,2,50),
        (2,1,11),(2,2,12),(23,3,-3),(11,3,43),(2,2,1),(12,3,50),(3,3,249),
        (2,4,12),(23,5,-3),(11,5,42),(12,4,first),(2,4,1),(2,5,0),
        (12,6,first),(12,6,50),(12,5,1)])
    direct.nodes(data, stats + (26*8 if cask else 0),
                 [(2,1,11),(2,2,12),(23,3,-3),(11,3,47),(12,2,1)])
    if cask:
        # Cask's subsequent I1 r2 overwrites the engine pair AFTER r1 reads it.
        direct.nodes(data, stats + 23*8, [(4,1,343),(12,2,70),(12,2,66)])


def check(data, p, signatures):
    outbound = p.level == "Learn_31"
    extra = signatures["bast" if outbound else "returning"]
    direct.check(data, p, dict(signatures, select=signatures["select"] + extra))
    _, ptr = direct.cage_readers(data)
    mind = direct.actor(data, ptr, p.standard, p.uid, p.family, p.model, p.name)
    require(ptr(ptr(mind+4)+20) == ptr(ptr(ptr(mind))), "Wrong initial teleport behavior")
    placement(data, ptr, p.standard, p.uid,
              (-196.06, 527.20, 9.60) if outbound else (300.71, -16.67, 0.15))
    arrival(data, p.level)


def verify(base):
    signatures = specs()
    fixed(read_level(base, "Fix.sna"))
    for p in PROFILES:
        check(direct.image(base, p), p, signatures)


if __name__ == "__main__":
    verify(direct.levels())
    for p in PROFILES:
        print(f"{p.level} #{p.uid} <{p.radius} {p.previous}/1 -> {p.selector} "
              f"I2 r{p.rule}@{p.request:#x} {p.destination} and World entry verified")
