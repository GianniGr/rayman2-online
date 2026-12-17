"""Read-only PC Ski_60 post-I14 movie and return selectors.

python -B -m campaign.ski_recovery_profiles
Script timings are for sizing captures only. They never certify a landing.
"""
import re
import struct

from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes
from qa.ski_profiles import HERO, PROFILES, WORLD, Script, image


def timeline(fix, ptr):
    def commands(index):
        offset = 0x7514c8+4*(index-20000) if index >= 20000 else 0x74a8b8+4*index
        start = ptr(offset)
        return [(kind, int(n)) for kind, n in
                re.findall(rb"/([ep])(\d+):", fix[start:fix.index(0, start)].lower())]

    # English captions run concurrently with the six controller tracks.
    # E5 on the speaker would arm a button hold. E102 on the controller
    # would wait for acknowledgement; neither is in this playback.
    for caption in range(92, 97):
        require([v for k, v in commands(caption) if k == b"e"] == [2],
                f"Changed Ski_60 caption {caption}")
    require(commands(20132) == [(b"e", n) for n in (1301, 1499, 99, 104)],
            "Changed Ski_60 skip plan")
    pauses = []
    for track in range(20126, 20132):
        cues = commands(track)
        sync = [v for k, v in cues if k == b"e" and v in (102, 104, 120)]
        expected = ([] if track == 20126 else [120]) + ([104] if track == 20131 else [])
        require(sync == expected, f"Changed Ski_60 timeline {track}")
        pauses.append(sum(v for k, v in cues if k == b"p"))
    require(pauses == [600, 1500, 5600, 3510, 3700, 3000], "Changed Ski_60 movie timing")
    return pauses


def scripts(fix, data):
    ray = Script(fix, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    movie = Script(data, (0xce21, 46, 27, 34, "MOM_thx_Ski_Fin"), 9, 4147, 120)
    proxy = Script(data, (0xd0d1, 47, 28, 35, "MOM_ray_ski60"), 2, 36, 5)
    speaker = Script(data, (0xdea1, 48, 27, 36, "MOM_THX_BlaBla"), 3, 1026, 15)
    word, ptr = movie.word, movie.ptr
    for field in ((1, 88, 8), (3, 96, 9), (4, 100, 9), (5, 104, 9), (6, 108, 7),
                  (12, 4143, 0), (14, 4141, 2), (15, 120, 23), (47, 4139, 2),
                  (48, 2356, 23), (49, 2384, 5), (115, 4113, 0)):
        movie.field(*field)
    speaker.field(0, 0, 23)
    for slot in (4, 8):
        buf = ptr(movie.mem+slot)
        require(ptr(buf+88) == 0xd7d47 and word(buf+108) == 0x41200000 and
                struct.unpack_from("<3I", data, buf+96) ==
                (ray.word(0x2e4+12), word(0xd0d1+12), word(0xdea1+12)) and
                data[buf+4143] == 1 and data[buf+4139] == data[buf+4113] == 0 and
                word(buf+2384) == 1105, "Wrong Ski_60 movie cast or return mode")
        require(data[buf+4141] == 6 and struct.unpack_from("<8I", data, buf+120) ==
                (14, 40, *range(20126, 20132)) and
                struct.unpack_from("<3I", data, buf+2356) == (14, 5, 20132) and
                struct.unpack_from("<8I", data, ptr(speaker.mem+slot)) ==
                (14, 40, *range(92, 97), 0), "Wrong Ski_60 movie or caption sequence")

    # I3 uses the waypoint; it does not enter via the generic I6 movie gate.
    nodes(data, movie.rule(1, 4)+18*8, (4, 69), (28, movie.target(3)))
    gate = movie.rule(3)
    nodes(data, gate+8, (1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6))
    nodes(data, gate+165*8, (4, 84), (11, 4), (4, 200), (11, 4), (3, 18), (11, 1))
    nodes(data, gate+283*8, (4, 69), (28, movie.target(4)))
    # The proxy can move the fixed hero while hero AI is disabled.
    nodes(data, proxy.rule(1)+7*8, (4, 69), (28, proxy.target(2)))
    nodes(data, proxy.rule(2)+96*8, (4, 200), (0, 12), (3, 0))
    play = movie.rule(4, 3)
    nodes(data, play+393*8, (4, 6), (11, 5), (11, 96))
    nodes(data, speaker.rule(2)+55*8, (1, 4), (11, 6), (12, 120), (0, 8),
          (2, 11), (11, 6), (12, 0), (4, 69), (28, speaker.target(3)))
    nodes(data, speaker.rule(3, 2)+16*8, (1, 4), (11, 6), (12, 2), (0, 8),
          (2, 9), (11, 8))
    nodes(data, speaker.rule(3, 2)+66*8, (4, 69), (28, speaker.target(2)))

    # E104 normal completion, distinct from the separate I8 skip script.
    nodes(data, play+158*8, (1, 4), (11, 96), (12, 104), (0, 8))
    nodes(data, play+197*8, (1, 4), (11, 47), (12, 0), (0, 8),
          (2, 11), (2, 12), (23, HERO), (11, 8), (12, 0))
    reflex = ray.word(ray.ptr(ray.model+4))
    nodes(data, play+217*8, (4, 84), (11, 3), (4, 67), (23, HERO), (28, ray.target(10)),
          (4, 68), (23, HERO), (28, reflex+13*12))
    for bit, lock, unlock in ((14, 207, 225), (17, 212, 230)):
        nodes(data, gate+lock*8, (2, 24), (11, 3), (4, 174), (12, bit), (12, 1))
        nodes(data, play+unlock*8, (2, 24), (11, 3), (4, 174), (12, bit), (12, 0))
    nodes(data, play+938*8, (4, 69), (28, movie.target(2)))
    # JustPressedBut #20 (Enter), not the held caption button. Both
    # branches enter I8, whose own E104 must run before ending the lock.
    entry = ray.ptr(0x6d23d1)+20*24
    keys = ray.ptr(entry+4)
    require(ray.word(0x6d23d1)+20*24+8 == 0x19920c and ray.word(entry) >= 2 and
            ray.word(keys) == 0xf006 and ray.word(keys+8) == 0x1c, "Changed Ski_60 Enter")
    poll = movie.rule(4, 2)
    for button, edge in ((8, 98), (106, 263)):
        nodes(data, poll+button*8, (1, 45), (14, 0x19920c))
        nodes(data, poll+edge*8, (4, 69), (28, movie.target(8)))
    nodes(data, poll+108*8, (1, 48), (11, 93), (12, 1000))
    skip = movie.rule(8, 2)
    nodes(data, skip+16*8, (2, 26), (11, 48), (11, 83), (11, 95))
    nodes(data, skip+130*8, (1, 4), (11, 96), (12, 104), (0, 8))
    nodes(data, skip+169*8, (1, 4), (11, 47), (12, 0), (0, 8),
          (2, 11), (2, 12), (23, HERO), (11, 8), (12, 0))
    nodes(data, skip+189*8, (4, 84), (11, 3), (4, 67), (23, HERO), (28, ray.target(10)),
          (4, 68), (23, HERO), (28, reflex+13*12))
    for bit, unlock in ((14, 197), (17, 202)):
        nodes(data, skip+unlock*8, (2, 24), (11, 3), (4, 174), (12, bit), (12, 0))
    nodes(data, skip+913*8, (4, 69), (28, movie.target(2)))
    nodes(data, movie.rule(2)+15*8, (4, 351), (2, 12), (23, WORLD), (11, 42), (11, 49), (12, 1))

    # Fix I10 d8=0 has a path back to I2/R4. It does not prove support.
    nodes(fix, ray.rule(10)+74*8, (0, 0), (1, 4), (11, 8), (12, 0), (0, 8))
    idle = ray.macro(18, (ray.rule(10)+92*8, 2))
    nodes(fix, idle+47*8, (4, 71), (28, ray.target(2)), (28, reflex+3*12))
    return timeline(fix, ray.ptr)


def verify(base=None):
    base = levels() if base is None else base
    return scripts(read_level(base, "Fix.sna"), image(base, PROFILES[1]))


if __name__ == "__main__":
    print("Ski_60 #46 I3->4, #48 timed pages 92..96, E104 -> Ray I10/R14 -> I2/R4 path;",
          sum(verify()), "ms scripted pauses (static only)")
