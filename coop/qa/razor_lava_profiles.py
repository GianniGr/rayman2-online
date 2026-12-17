"""Verify the additional T176 PC data selectors, read only. Run after T175 profiles."""
import struct

from campaign import razor_party_profiles as party
from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


def verify():
    base = levels()
    dsb = read_level(base.parent.parent, "Game.dsb", {
        "Game.dsb": "05de26ccac9a45884b96b5e4da3043c58eea90e6d1e11347aa7e08dcbb8898a7"})
    require(struct.unpack_from("<4I", dsb, 0x13e) == (0x20, 10000, 0x21, 0xffff),
            "wrong random table mode")
    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    fix = read_level(base, "Fix.sna")
    word, ptr = cage_readers(data)
    actors = {a[1]: a for a in party.ACTORS if a[1] in (24, 25, 30)}
    minds = {uid: mind(data, ptr, actor) for uid, actor in actors.items()}

    def rule(uid, behavior, index=1):
        table = ptr(ptr(minds[uid]))
        entry = ptr(table)+12*(behavior-1)
        require(behavior <= word(table+4) and index <= data[entry+8], "missing PC rule")
        return ptr(ptr(entry)+4*(index-1))

    # I1 automatic mount, D27 = D5 = 13. I13 and I15 both impose -2*D27.
    mem = ptr(minds[24]+12)
    desc = ptr(ptr(mem))
    require(struct.unpack_from("<II", data, ptr(desc+4)+5*16) == (20, 7)
            and all(struct.unpack_from("<f", data, ptr(mem+j)+20)[0] == 13 for j in (4, 8)),
            "wrong mounted speed")
    mount = ptr(ptr(ptr(rule(24, 1, 2)+26*8)))
    nodes(data, mount+31*8, (2, 11), (11, 27), (11, 5))
    nodes(data, mount+52*8, (4, 72), (24, 0x7e584ec), (4, 253), (12, 0))
    nodes(data, rule(24, 12)+26*8, (4, 72), (24, 0x7e5831c))
    fixed_word, fixed_ptr = cage_readers(fix)
    for ref, address, flags in ((mount+53*8, 0x21519a4, 0x21202),
                                (rule(24, 12)+27*8, 0x2151824, 0)):
        # State.h h_LinkedMechanicsIdCard, mbase.h: DNM_eBase; no Tilt
        # in either state, so F165 returns K rather than the tilt override.
        link = fix.index(struct.pack("<I", address))
        card = fixed_ptr(link)
        require(word(ptr(ref)+36) == address and fixed_word(card) == 1
                and fixed_word(card+4) == flags and not flags & 8, "wrong PC mechanic card")
        if flags:
            require(fix[card+24:card+36] == struct.pack("<3f", .2, .6, .2), "wrong local inertia")
    speed = ((4, 178), (2, 2), (12, 0xfffffffe), (11, 27))
    pivot = ((16, 0), (13, 0), (13, 0), (13, 0x3fc00000))
    nodes(data, rule(24, 13), *speed)
    nodes(data, rule(24, 13, 2)+50*8, (2, 11), (11, 26), (3, 26), (13, 0xc1a00000), (13, 0x41a00000))
    tumble = rule(24, 15)
    nodes(data, tumble, *speed, (4, 169), (11, 26), *pivot, (4, 168), (13, 0x40800000),
          *pivot, (39, 0x7916e38))
    nodes(data, ptr(ptr(ptr(tumble+16*8))), (4, 200), (23, 0x1a22d8), (9, 0))
    nodes(data, tumble+24*8, (1, 29), (1, 66))
    # Distinguish the plate's writes to #24 from I12's writes to Ray.
    shell, ray = (23, 0x7e57bf4), (23, 0x1a22d8)
    reflex = ptr(ptr(ptr(ptr(ptr(minds[30])+4))))
    nodes(data, reflex+31*8, (2, 24), shell, (4, 232), (12, 100), (12, 0),
          (2, 24), shell, (4, 233), (12, 100), (12, 0), (16, 0), (13, 0x3f000000),
          (13, 0x3f000000), (13, 0x3f800000), (2, 24), shell, (4, 234), (12, 100),
          (12, 0), (13, 0x40400000))
    nodes(data, rule(24, 12)+48*8, (2, 24), ray, (4, 232), (12, 10), (12, 5),
          (2, 24), ray, (4, 234), (12, 10), (12, 0), (13, 0x40400000))
    # #25 I3 reads the actual #24 position, not Ray or the current main.
    mem = ptr(minds[25]+12)
    require(all(word(ptr(mem+j)) == word(actors[24][0]+12) for j in (4, 8)), "wrong #25 target")
    nodes(data, rule(25, 3), (4, 200), (0, 11), (2, 12), (11, 0), (9, 0))
    nodes(data, rule(30, 4), (0, 0), (1, 6), (2, 15), (9, 0), (2, 15), (11, 2), (0, 8),
          (4, 200), (0, 11), (16, 0), (2, 13), (9, 0), (2, 14), (9, 0), (2, 15), (11, 2))
    nodes(data, rule(30, 4)+45*8, (4, 191), (13, 0xc0c00000))
    nodes(data, rule(30, 4)+29*8, (4, 69), (28, 0x791bc48))
    print("PASS PC #24 I15 offsets, speed, inertia, non-tilt cards, D26 table, #25 I3 and #30 drain")


if __name__ == "__main__":
    verify()
