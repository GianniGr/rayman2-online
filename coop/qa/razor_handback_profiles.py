"""Read-only PC selector check for #30's two Z writes. No engine launch."""
import struct

from campaign import razor_party_profiles as party
from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


def verify():
    base = levels()
    fix = read_level(base, "Fix.sna")
    word, ptr = cage_readers(fix)
    mind(fix, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    ray = (23, word(ptr(0x2e4+12)+4)+8)  # external Fix reference
    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    word, ptr = cage_readers(data)
    actors = {a[1]: a for a in party.ACTORS if a[1] in (24, 30)}
    minds = {uid: mind(data, ptr, a) for uid, a in actors.items()}
    shell = (23, word(ptr(actors[24][0]+12)+4))
    require((shell, ray) == ((23, 0x7e57bf4), (23, 0x1a22d8)), "wrong P200 targets")
    matrix = ptr(ptr(actors[30][0]+12)+36)
    require("%.6g,%.6g,%.6g" % struct.unpack_from("<3f", data, matrix+4)
            == "-61.2676,224.231,-464", "wrong #30 authored position")

    def rule(uid, behavior, index=1):
        table = ptr(ptr(minds[uid])+(4 if behavior < 0 else 0))
        entry = ptr(table)+12*(abs(behavior)-1)
        require(abs(behavior) <= word(table+4) and index <= data[entry+8], "missing behavior")
        return ptr(ptr(entry)+4*(index-1))

    # #30 I1: keep XY and read the authored waypoint Z. I3: propose
    # +4 on Z unless #24 bit 29 is set, then impose a zero vector.
    initial = rule(30, 1)
    nodes(data, initial, (2, 11), (11, 2), (3, 18), (26, 0x793df94),
          (4, 200), (0, 11), (16, 0), (2, 13), (9, 0), (2, 14), (9, 0), (2, 15), (11, 2))
    require(struct.unpack_from("<f", data, ptr(initial+3*8)+8)[0] == -464, "wrong lava base")
    nodes(data, rule(30, 2)+9*8, (4, 69), (28, 0x791bc54))
    nodes(data, rule(30, 3)+14*8, (0, 1), (2, 24), shell, (1, 75), (12, 29),
          (0, 8), (4, 191), (13, 0x40800000), (0, 9), (4, 176), (16, 0),
          (13, 0), (13, 0), (13, 0))
    nodes(data, rule(24, 13, 2)+47*8, (4, 174), (12, 29), (12, 1), (2, 11), (11, 26),
          (3, 26), (13, 0xc1a00000), (13, 0x41a00000), (4, 88), (12, 1), (4, 69), (28, 0x7913600))
    nodes(data, rule(24, 12)+41*8, (4, 84), ray, (4, 83), ray, (4, 200), ray, (9, 0))

    # #30 R1r1: D0.Z = banking.Z < 0 ? banking.Z + banking.Z : 0.
    # If (#24.position.z + 0.3) + D0.Z < self.position.z ...
    reflex = rule(30, -1)
    require(reflex == 0xffcef and word(ptr(ptr(minds[30])+4)+4) == 1, "wrong #30 R1")
    nodes(data, reflex, (2, 11), (11, 0), (2, 24), shell, (3, 165), (2, 23), (11, 0),
          (3, 36), (2, 15), (11, 0), (12, 0), (2, 0), (2, 15), (11, 0), (2, 15),
          (11, 0), (12, 0), (0, 0), (1, 6), (2, 0), (2, 0), (2, 15), (2, 12), shell,
          (9, 0), (13, 0x3e99999a), (2, 15), (11, 0), (2, 15), (9, 0), (0, 8))
    require(list(data[reflex+6:reflex+31*8:8]) ==
            [1,2,2,3,3,1,2,2,3,4,3,3,4,5,4,5,3,1,2,3,4,5,6,7,7,5,4,5,3,4,1],
            "wrong #30 R1 predicate depth")
    for i, target in ((51, shell), (64, ray)):
        at = reflex+i*8
        nodes(data, at, (4, 200), target, (16, 0), (2, 13), (2, 12), target, (9, 0),
              (2, 14), (2, 12), target, (9, 0), (2, 15), (9, 0))
        require(list(data[at+6:at+13*8:8]) == [2,3,3,4,5,6,6,4,5,6,6,4,5], "wrong P200 depth")
    nodes(data, reflex+77*8, (0, 9))
    print("PASS PC Rhop_10 #30 R1r1: P200 #24 and #1 retain own XY, take #30 Z")


if __name__ == "__main__":
    verify()
