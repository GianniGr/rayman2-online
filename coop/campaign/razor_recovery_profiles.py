"""Read-only installed PC Rhop_10 P62 + recovery selectors.

Run python -B -m campaign.razor_recovery_profiles. No engine launch.
"""
import struct

from campaign import razor_party_profiles as party
from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


def verify(base=None):
    base = levels() if base is None else base
    fix = read_level(base, "Fix.sna")
    ray = party.fixed(fix)
    word, ptr = cage_readers(fix)
    m = mind(fix, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    desc = ptr(ptr(ptr(m+12)))
    require(word(ptr(ptr(m))+4) == 46 and word(ptr(ptr(m)+4)+4) == 16 and
            fix[desc+12] == 115 and word(desc+8) == 523, "Wrong fixed Ray control schema")
    ray_table = ptr(ptr(ptr(m)))
    nodes(fix, ptr(ptr(ray_table+43*12))+40*8, (4, 69), (28, 0x2280df0))
    ray_call = ptr(ptr(ray_table+44*12))+27*8
    nodes(fix, ray_call, (39, 0x22916e0))
    nodes(fix, ptr(ptr(ptr(ray_call)))+6*8, (4, 92), (0, 11), (0, 13))

    # External PersoRefs in Rhop have the same +8 bias as the Ray operand.
    # Null in both Fix buffers is a default only; runtime checks live D29.
    world = (0x13ae4, 3, 2, 2, "global")
    m = mind(fix, ptr, world)
    mem = ptr(m+12)
    desc = ptr(ptr(mem))
    require(word(ptr(ptr(m))+4) == 2 and fix[desc+12] == 68 and word(desc+8) == 770 and
            struct.unpack_from("<II", fix, ptr(desc+4)+29*16) == (80, 9) and
            all(word(ptr(mem+i)+80) == 0 for i in (4, 8)) and
            word(ptr(world[0]+12)+4)+8 == 0x1b5ad8, "Unexpected World.d29 placement")

    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    check_rhop.verify(data)
    party.scripts(data, ray)
    word, ptr = cage_readers(data)
    actors = {actor[1]: actor for actor in party.ACTORS}
    minds = {uid: mind(data, ptr, actor) for uid, actor in actors.items()}
    hero = (23, ray[1])

    def rule(uid, behavior, index=1):
        table = ptr(ptr(minds[uid]) + (4 if behavior < 0 else 0))
        row = ptr(table) + 12*(abs(behavior)-1)
        require(abs(behavior) <= word(table+4) and index <= data[row+8],
                f"Wrong #{uid} behavior {behavior}r{index}")
        return ptr(ptr(row)+4*(index-1))

    # #18.R1 has a different restart branch; the normal R2 activation
    # and the timed R3 copy were checked by P62.
    mem = ptr(minds[18]+12)
    desc = ptr(ptr(mem))
    require(data[desc+12] == 2 and word(desc+8) == 5 and
            struct.unpack_from("<II", data, ptr(desc+4)) == (4, 0) and
            word(ptr(ptr(minds[18])+4)+4) == 3, "Wrong reactivator R/d0")
    restart = rule(18, -1)
    nodes(data, restart+21*8, (0, 1), (11, 0), (0, 8))
    nodes(data, restart+41*8, (2, 11), (11, 1), (3, 60), (4, 70), (28, 0x7907eb4),
          (0, 9), (4, 85), (23, word(ptr(actors[24][0]+12)+4)))

    # Both Enter branches reach I8. Its own unlock and I2 dispatch are
    # distinct from I4r3; I2r4 still activates the linked real vehicle.
    for i in (98, 263):
        nodes(data, rule(51, 4, 2)+i*8, (4, 69), (28, 0x7929bac))
    skip = rule(51, 8, 2)
    nodes(data, skip+189*8, (4, 84), (11, 3), (4, 67), hero, (28, 0x2280c4c),
          (4, 68), hero, (28, 0x229023c))
    for i, bit in ((197, 14), (202, 17)):
        nodes(data, skip+i*8, (2, 24), (11, 3), (4, 174), (12, bit), (12, 0))
    nodes(data, skip+913*8, (4, 69), (28, 0x7929b64))

    # #24 flight collision and the non-crash jump branch. The latter is
    # a possible script path, not evidence that Rhop ever takes it.
    nodes(data, rule(24, 13, 2)+30*8, (4, 71), (28, 0x7913594), (28, 0x7916c04))
    nodes(data, rule(24, 13, 2)+57*8, (4, 69), (28, 0x7913600))
    for b, r, index in ((13, 2, 43), (13, 3, 25), (13, 3, 49), (15, 1, 32), (6, 1, 89)):
        call = rule(24, b, r)+8*index
        nodes(data, call, (39, 0x7916e20))
        nodes(data, ptr(ptr(ptr(call)))+2*8, (4, 71), (28, 0x79135dc), (28, 0x7916c1c))
    call = rule(24, 6, 2)+4*8
    nodes(data, call, (39, 0x7916e50), (0, 9), (39, 0x7916e50))
    jump = ptr(ptr(ptr(call)))
    nodes(data, jump+136*8, (4, 67), hero, (28, 0x2280c4c), (4, 83), hero)
    nodes(data, jump+151*8, (4, 174), (12, 28), (12, 0), (2, 11), (11, 32), (12, 0))
    nodes(data, jump+167*8, (4, 69), (28, 0x7913588), (0, 9), (4, 88), (12, 1),
          (4, 69), (28, 0x79135a0))

    # The crash queue and type-5 hit are checked by P62. No d32 clear
    # before I20. Only its positive-Ray-HP arm calls actual placement.
    crash = rule(24, 12)
    nodes(data, crash+77*8, (4, 69), (28, 0x791363c))
    require(all((data[crash+i*8+7], word(crash+i*8)) != (11, 32)
                for i in range(40, 77)), "Changed mounted crash branch")
    placement = ((2, 12), (23, 0x1b5ad8), (11, 29))
    require(data[rule(24, 20)+9*8+6:rule(24, 20)+15*8:8] == bytes([3, 4, 4]*2),
            "Changed #24 placement operand depth")
    nodes(data, rule(24, 20), (5, 0), (12, 500), (0, 0), (1, 7), (3, 43), hero,
          (13, 0), (0, 8), (4, 92), *placement, *placement, (0, 9),
          (4, 312), (12, 1), (12, 1), (4, 174), (12, 17), (12, 1),
          (4, 69), (28, 0x7913630))
    nodes(data, rule(20, 12)+19*8, (4, 84), (23, word(ptr(actors[55][0]+12)+4)))
    print("PASS Rhop_10 recovery selectors: skip, restart, dismount, crash, outro (static only)")


if __name__ == "__main__":
    verify()
