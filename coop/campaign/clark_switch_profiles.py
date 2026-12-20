"""Verify the Clark encounter against PC data in memory. Offsets are decoded file offsets."""
from hashlib import sha256
import struct
from combat import check_clark
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes
from qa.ski_profiles import Script, node


def release(data, clark):
    """Resolve the actual I6 -> I8 animation and User0, not just the C43 consumer."""
    def gpt(name, digest):
        blob = (levels()/name).read_bytes()
        require(sha256(blob).hexdigest() == digest, "Unknown PC data: "+name)
        return blob

    fix = gpt("Fix.gpt", "87d4713d4615ddfb4793bf567741166a16e55d619d434f3860ec8f8498536975")
    level = gpt("Morb_20/Morb_20.gpt", "61a554cb07f17b4e13767dacbac8db60175242f4202e664ce10c53f094647266")
    # WideLoad.c: 12 reset-relative stacks, including trailing morph data.
    stacks = list(struct.iter_unpack("<4I", level[0xf6c:0x102c]))
    starts = [0x102c]
    for (_, end, limit, reset), size in zip(stacks, (56,12,8,4,6,10,16,2,4,36,12,8)):
        require(reset <= end <= limit, "Unexpected GPT stack range")
        starts.append(starts[-1] + (((end-reset)*size+3) & ~3))
    require(starts[-1]+16 == len(level) and stacks[10][3] == struct.unpack_from("<I", fix, 0xd6c)[0],
            "Different animation stack layout")
    event_base, = struct.unpack_from("<I", fix, 0xda8)
    w, p = clark.word, clark.ptr
    state = p(clark.rule(6)+8*43)
    display = p(p(p(0x2641+12)+4))
    table = p(display+16)
    require(w(display+12) == w(display+16) and w(table+12) == 80 and w(display+0x94) == 32,
            "Different Clark object table or channel capacity")
    found = []
    for clip, frames, count in ((312,34,3), (313,38,5)):
        anim = p(state+4)
        require(data[state+40:state+42] == b"\0\x1e" and
                struct.unpack_from("<HB", data, anim) == (frames,30) and
                struct.unpack_from("<HB", data, anim+24) == (clip,count), "Different grab action")
        general = starts[0]+56*(clip-stacks[0][3])
        channels, length = struct.unpack_from("<HH", level, general+12)
        first_channel, = struct.unpack_from("<H", level, general+48)
        require(length == frames and stacks[6][3] <= first_channel <= stacks[6][1]-channels,
                "Different grab channel range")
        ids = [struct.unpack_from("<H", level, starts[6]+16*(j-stacks[6][3])+2)[0]
               for j in range(first_channel, first_channel+channels)]
        first, rem = divmod(w(anim+4)-event_base, 12)
        require(not rem and stacks[10][3] <= first <= stacks[10][1]-count, "Unbound grab animation")
        for i in range(count):
            slot = starts[10]+12*(first+i-stacks[10][3])
            ref, index, frame, channel = struct.unpack_from("<IHHH", level, slot)
            entry = p(table+4)+20*index
            require(index < 80 and w(entry+4) == ref and w(entry+12)&65535 == 5,
                    "Unbound Clark event")
            event = p(entry+4)
            if data[event+4] == 3 and w(event)&255 == 6:  # GENERIC / User0
                require(frame < frames and channel in ids and channel < 32 and
                        data[event+6:event+8] == b"\0\0", "Unreachable or delayed User0")
                found.append((clip, frame, channel, index))
        if clip == 312:
            state = p(state+32)  # h_NextState, not the state-list link
    require(found == [(313,28,23,44)], "Missing or ambiguous throw event")
    clark.field(6, 28, 11)
    print("16: I6 action 312 -> 313 frame 28 channel 23 table 44 -> User0 -> I8 C43 d6.")


def verify(data):
    check_clark.verify(data)

    def script(addr, uid, family, model, name, n, size, fields):
        return Script(data, (addr, uid, family, model, name), n, size, fields)

    world = script(0x1db9, 14, 2, 13, "Morb_20_World", 9, 32, 8)
    clark = script(0x2641, 16, 13, 15, "SUN_ThetaClark", 9, 81, 13)
    movie = script(0x5471, 17, 14, 16, "SUN_Cine_Ray_Clark", 27, 122, 28)
    laser = script(0x5881, 18, 15, 17, "XAP_BoiteLaserdelamortquitueleclarkquandilseprendlespiedsdedans", 3, 97, 15)
    entrance = script(0x5ea9, 19, 16, 18, "XAP_OLD_porte", 6, 25, 7)
    gate = script(0xec3d, 42, 28, 31, "XAP_Check_Inter_I1", 3, 21, 6)
    w, p = gate.word, gate.ptr
    bases = {16: 0x2641, 17: 0x5471, 18: 0x5881, 42: 0xec3d,
             25: 0x76a9, 26: 0x827d, 27: 0x87d9, 28: 0x8d35}
    obj = {uid: (23, w(p(addr+12)+4)) for uid, addr in bases.items()}
    for uid, addr in bases.items():
        require(w(addr+16) == (0 if uid == 42 else 5), f"#{uid} out-of-zone")
        require(w(addr+20) == (0 if uid in (42, 28) else 3 if uid >= 25 else 2), f"#{uid} reset")
        require(data[addr+33:addr+35] == (b"\3\3" if uid in (42, 18) else b"\0\0"), f"#{uid} pool")
    require(w(bases[42]+36) == 0x201001, "controller wake flags")
    for uid, family, model in ((25, b"interrupteur", b"OLD_interrupteur"),
                               (42, b"Gen_Xap", b"XAP_Check_Inter"),
                               (18, b"boite_laser", b"MIC_BoiteDisco")):
        names = data[bases[uid]+80:bases[uid]+240]
        require(family+b"\0" in names and model+b"\0" in names, f"#{uid} WORLD labels")

    def field(s, index, offset, kind, expected):
        s.field(index, offset, kind)
        require(w(s.fields+index*16+8) == 0, "registered local")
        for slot in (4, 8):
            at = p(s.mem+slot)+offset
            require((data[at] if kind == 0 else w(at)) == expected, f"{s.table:#x} d{index} mismatch")

    def link(s, index, uid):
        field(s, index, index*4, 9, w(bases[uid]+12))

    def at(s, i, r, k, *tokens):
        nodes(data, s.rule(i, r)+8*k, *tokens)

    def bit(n, value):
        return (4, 174), (12, n), (12, value)

    def change(s, behavior):
        return (4, 69), (28, s.target(behavior))

    def test(d):
        return (2, 24), (11, d), (1, 75), (12, 28)

    link(entrance, 2, 28)
    at(entrance, 1, 1, 21, *test(2))
    at(entrance, 3, 1, 7, *test(2))
    for uid in range(25, 29):
        s = script(bases[uid], uid, 20, 22, f"DS1_OLD_interrupteur_I{uid-23}", 6, 22, 7)
        require(s.table == 0xb260f and not w(s.model+4), "switch script/reflex mismatch")
        for i, (off, kind, value) in enumerate(((0, 5, 0), (4, 5, 20000 if uid != 28 else 0),
                                              (21, 0, int(uid != 28)), (8, 7, 0x40400000),
                                              (12, 9, 0), (16, 9, 0), (20, 0, 0))):
            field(s, i, off, kind, value)
    at(s, 1, 1, 12, *bit(13, 0), *bit(15, 0), *bit(16, 1), *bit(28, 0))
    at(s, 1, 2, 0, *bit(28, 0), (0, 0), (11, 1), (0, 8), (2, 11), (11, 2), (12, 0),
       (4, 73), (24, 0x7e5788c))
    at(s, 1, 4, 2, *change(s, 5))
    at(s, 5, 1, 16, (0, 0), (1, 7), (11, 3), (13, 0x40a00000), (0, 8), (4, 88), (12, 1),
       *change(s, 6), (0, 9), *bit(6, 1), *bit(15, 1), (4, 323), (12, 1), (4, 88), (12, 1), *change(s, 2))
    at(s, 2, 1, 0, (0, 0), (1, 6), (11, 0), (13, 0x40c00000), (0, 8),
       (0, 0), (1, 0), (1, 66), (1, 2), (1, 75), (12, 12), (0, 8),
       *bit(6, 0), *bit(15, 0), (4, 327), (12, 1), *bit(28, 1))
    at(s, 2, 1, 32, (0, 0), (11, 1), (0, 8), (4, 115), (30, 122277752),
       (4, 72), (24, 0x7e579f0), (4, 341), (12, 12), (4, 88), (12, 1), *change(s, 4),
       (0, 9), (4, 115), (30, 124398424), (4, 72), (24, 132479424), (2, 11), (11, 6), (12, 1))
    require(s.rule(4) == 0xb3157, "timer root")
    at(s, 4, 1, 2, (5, 0), (2, 1), (11, 1), (12, 3000), (4, 115), (30, 124407280),
       (4, 115), (30, 124425128), (5, 0), (12, 3000), (4, 115), (30, 124425160), *bit(28, 0))
    at(s, 4, 2, 2, (4, 72), (24, 0x7e5788c), (0, 0), (1, 66), (0, 8), (4, 66))
    at(s, 4, 3, 0, (4, 341), (12, 4), *bit(6, 1), *bit(15, 1), (4, 323), (12, 1),
       (4, 88), (12, 1), *change(s, 2))
    print("25/26/27: I2 hit and !bit12 -> bit28, I4 waits d1-3000 then 3000 -> clear/rearm. 28 d1=0.")

    for i, uid in enumerate((26, 27, 25)):
        link(gate, i, uid)
    field(gate, 3, 20, 0, 1)
    at(gate, 1, 1, 0, *bit(28, 0), *bit(13, 0), *bit(14, 1), *bit(16, 1), (4, 88), (12, 1), *change(gate, 2))
    require(gate.rule(2) == 0xbd3c7, "AND root")
    at(gate, 2, 1, 0, (0, 0), (1, 0), (1, 0), *test(0), *test(1), *test(2), (0, 8),
       *bit(28, 1), (0, 0), (1, 4), (11, 3), (12, 1), (0, 8))
    require([node(data, gate.rule(2)+8*j)[0] for j in (1, 2, 3, 7, 11)] == [2, 3, 4, 4, 3], "AND depth")
    at(gate, 2, 1, 38, (2, 11), (11, 3), (12, 0), *change(gate, 3), (0, 9), *bit(28, 0))
    at(gate, 3, 1, 0, (5, 0), (12, 3000), (4, 423), (11, 5), *change(gate, 2))
    link(laser, 2, 42)
    link(laser, 3, 16)
    field(laser, 4, 96, 0, 0)
    at(laser, 1, 4, 0, (2, 11), (11, 11), (3, 66), (23, 0x1b7184))
    off = ((0, 0), (1, 49), (11, 2), (0, 8), (0, 1), *test(2), (0, 8),
           (4, 85), (11, 11), (0, 0), (1, 49), (11, 14), (0, 8), (4, 85), (11, 14),
           (4, 341), (12, 60), (4, 88), (12, 1), *change(laser, 3))
    at(laser, 1, 4, 29, *off, (4, 88), (12, 1), *change(laser, 2))
    at(laser, 2, 1, 0, *off)
    at(laser, 3, 1, 0, (0, 0), *test(2), (0, 8), (4, 84), (11, 11),
       (0, 0), (1, 49), (11, 14), (0, 8), (4, 84), (11, 14),
       (4, 341), (12, 1), (4, 88), (12, 1), *change(laser, 2))
    hero_hit = ((2, 24), (0, 12), (4, 232), (12, 10), (12, 2),
                (2, 24), (0, 12), (4, 234), (12, 10), (12, 0), (13, 0x40400000))
    at(laser, 2, 5, 42, *hero_hit)
    require(laser.rule(2, 6) == 0xafdcb, "trip root")
    at(laser, 2, 6, 0, (0, 0), (1, 0), (1, 49), (11, 3), (1, 6), (3, 31),
       (2, 24), (11, 3), (3, 4), (0, 11), (13, 0x3fa66666), (0, 8),
       (2, 24), (11, 3), (4, 232), (12, 10), (12, 2))
    require(not node(data, laser.rule(2, 6)+17*8)[0], "extra trip side effects")
    at(laser, 2, 7, 0, (0, 2), (1, 6), (3, 3), (0, 12), (13, 0x40000000), (0, 8),
       *hero_hit, (2, 24), (0, 12), (4, 233), (12, 10), (12, 0))
    for i in range(1, 4):
        for r in range(1, data[laser.table+12*(i-1)+8]+1):
            start = laser.rule(i, r)
            tokens = []
            while (t := node(data, start+8*len(tokens)))[0]:
                tokens.append(t[1:])
            require(((0, 12) in tokens) == (i == 2 and r in (5, 7)), "MainActor scope")
    print("42: AND(26,27,25), first I3 wait 3000. 18 I3/I2, r6 abs(Clark.DistanceXToPerso(Me))<1.3 -> type 2.")

    for i, r, k in ((2, 5, 7), (7, 1, 13)):
        at(clark, i, r, k-3, (2, 17), (2, 12), (23, 0x1a22d8), (9, 0), (9, 0))
    ray = (23, 0x1a22d8)
    grab = ((1, 10), (0, 11), (12, 2), ray)
    at(clark, 2, 3, 6, *grab, (0, 8))
    at(clark, 2, 3, 18, (2, 24), ray, (4, 318), (12, 0), (4, 88), (12, 1), *change(clark, 6))
    at(clark, 6, 1, 10, *grab, (1, 4), (2, 12), ray, (11, 78), (12, 0), (0, 8))
    at(clark, 6, 1, 48, *change(clark, 8), (0, 9))
    at(clark, 6, 1, 61, *change(clark, 2))
    at(clark, 8, 1, 73, (2, 11), (2, 12), ray, (11, 26))
    for i, r, k in ((2, 1, 1), (7, 2, 0)):
        at(clark, i, r, k, (0, 0), (1, 66), (0, 8), (0, 0), (1, 4), (3, 205), (12, 2), (0, 8),
           *bit(30, 1), (5, 1), (24, 132460324), (4, 72), (24, 132459340))
        at(clark, i, r, k+26, *change(clark, 4))
    at(clark, 4, 1, 11, (4, 72), (24, 132459500))
    at(clark, 4, 2, 0, (0, 0), (1, 27), (0, 8), (4, 72), (24, 132459660))
    at(clark, 4, 2, 32, *change(clark, 5))
    at(clark, 5, 2, 66, *change(clark, 9))
    at(clark, 9, 1, 50, *bit(31, 1), (2, 11), (11, 4), (3, 60))
    at(clark, 9, 1, 73, (4, 73), (24, 132458060), *bit(28, 1), *bit(6, 0), *bit(15, 0), (5, 0), (12, 1000))
    at(clark, 9, 1, 92, (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (12, 1160), (12, 1))
    at(clark, 9, 3, 9, (4, 72), (24, 132458240))
    at(clark, 9, 3, 17, *change(clark, 2))
    print("16: I2/7 type 2 -> I4/5/9. I9 timer+type 0, int(real[0])*5 subtraction; terminal bit28 precedes 1160.")

    field(movie, 3, 8, 9, w(bases[16]+12))
    require(data[0x5471+40] == 0 and data.startswith(b"Gen_Cinema\0", 0x5471+128),
            "Controller is no longer a non-platform Gen_Cinema")
    for phase in (2,24):
        desc = movie.table + 12*(phase-1)
        require(not w(desc+4) and data[desc+8] == 1, "Changed controller schedule or rule count")
    field(movie, 11, 40, 9, 0x21515a0)
    field(movie, 0, 121, 0, 1)
    field(movie, 9, 32, 17, 0x7925454)
    field(movie, 10, 36, 8, 0x792540c)
    field(movie, 12, 44, 9, 0x7ad03bc)
    require(struct.unpack_from("<4I", data, 0x9b7d) == (22,24,30,0x7ad03bc) and
            data.startswith(b"SUN_RayDummy_Clark\0", 0x9b7d+80), "Different movie proxy #31")
    at(movie, 1, 1, 3, (4,85), (11,12))
    graph = p(p(movie.mem+4)+32)
    first = p(graph)
    second = p(first)
    last = p(second)
    require(w(graph+8) == 3 and w(graph+4) == w(second) and not w(last) and
            w(first+12) == 0x792540c and w(second+12) == 0x7925424 and w(last+12) == 0x79253f4 and
            w(p(first+24)+8) == w(p(second+24)+8) == 1 and not w(p(last+24)+8) and
            p(p(p(first+24))+12) == second and p(p(p(second+24))+12) == last, "Different ordered path")
    at(clark, 1, 1, 26, *bit(17, 1))
    at(movie, 1, 1, 40, *change(movie, 2))
    at(movie, 2, 1, 0, (0, 0), (1, 0), (1, 10), (0, 11), (12, 1), (0, 12),
       (2, 24), (0, 12), (1, 27), (0, 8), (0, 1), (11, 0), (0, 8))
    require([node(data, movie.rule(2)+8*j)[0] for j in range(10)] ==
            [1, 2, 3, 4, 4, 4, 3, 4, 4, 1], "Different #17 contact nesting")
    start = ((4, 67), (11, 3), (28, clark.target(2)))
    enable = ((2, 24), (11, 3), *bit(17, 0))
    at(movie, 2, 1, 17, *start, *enable)
    at(movie, 2, 1, 35, *change(movie, 24), (0, 9))
    at(movie, 2, 1, 38, (2, 11), (11, 18), (3, 122), (11, 9), (11, 10),
       (0, 0), (1, 5), (11, 18), (12, 0), (0, 8))
    at(movie, 2, 1, 48, (4, 84), (11, 12), (4, 200), (11, 12), (2, 24), (11, 11),
       (3, 0), (2, 24), (11, 12), (4, 159), (2, 24), (11, 12), (4, 433),
       (2, 24), (11, 11), (3, 163), (0, 0), (1, 4), (11, 11), ray, (0, 8))
    at(movie, 2, 1, 81, (2, 11), (2, 12), ray, (11, 16), (12, 0),
       (4, 85), (11, 11), (5, 0), (12, 50))
    at(movie, 2, 1, 108, *change(movie, 20))
    at(movie, 20, 2, 0, (0, 0), (1, 4), (11, 17), (12, 0xffffffff), (0, 8),
       (0, 0), (1, 74), (11, 12), (11, 16), (0, 8))
    at(movie, 18, 1, 91, (0, 0), (1, 48), (11, 24), (12, 1000), (0, 8),
       (4, 85), (11, 4), (2, 24), (11, 3), (4, 72), (24, 0x7e52700))
    at(movie, 18, 1, 102, *enable, *start)
    at(movie, 24, 1, 6, (0, 0), (2, 24), ray, (1, 78), (37, 1), (0, 8),
       (0, 0), (1, 4), (2, 12), ray, (11, 16), (12, 1), (0, 8),
       (2, 11), (2, 12), ray, (11, 16), (12, 0), (0, 9), (0, 0),
       (1, 6), (3, 43), ray, (13, 0x3f800000), (0, 8), (4, 85), (0, 11), (0, 9))
    require([node(data, movie.rule(24)+8*j)[0] for j in (6, 11, 24, 31, 33, 201)] ==
            [2, 2, 3, 5, 2, 3], "Different #17 release nesting")

    def edges(s, count):
        found = set()
        for i in range(1, count+1):
            for r in range(1, data[s.table+12*(i-1)+8]+1):
                a = s.rule(i, r)
                while (t := node(data, a))[0]:
                    if t[1:] == (4, 69):
                        target, = [j for j in range(1, count+1)
                                   if node(data, a+8)[1:] == (28, s.target(j))]
                        found.add((i, target))
                    a += 8
        return found

    route = [1, 2, 20, *range(4, 13), 17, 13, 14, 15, 16, 19, 18, 24, 21, 22, 26, 23, 25, 27]
    transitions = edges(movie, 27)
    require(set(zip(route, route[1:])) <= transitions and (2, 24) in transitions and
            not any(j == 3 for _, j in transitions), "Different movie route")
    require(not w(clark.model+4) and edges(clark, 9) == {
        (2, 4), (2, 6), (2, 7), (3, 2), (4, 5), (5, 9), (6, 2), (6, 8),
        (7, 2), (7, 4), (8, 2), (9, 2)}, "Different Clark loop")
    at(clark, 6, 1, 24, (4, 200), (0, 12), (3, 0), (2, 24), ray, (4, 312),
       (12, 1), (12, 1), (2, 24), ray, *bit(14, 1), (2, 24), ray, *bit(17, 1))
    at(clark, 6, 1, 42, (4, 72), (24, 0x7e5296c))
    at(clark, 6, 1, 50, (0, 9), (5, 1), (24, 0x7e52d5c), (4, 72), (24, 0x7e52700),
       (4, 256), (12, 1), (4, 264), (13, 0x3f800000), (4, 88), (12, 1), *change(clark, 2))
    release(data, clark)
    at(clark, 8, 1, 24, (0, 0), (1, 43), (12, 0), (11, 6), (0, 8))
    at(clark, 8, 1, 36, (4, 200), (0, 12), (11, 6), (2, 24), ray, *bit(14, 0),
       (2, 24), ray, *bit(17, 0), (2, 24), ray, (4, 312), (12, 1), (12, 0),
       (2, 24), ray, (4, 318), (12, 1))
    for k in range(3):
        at(clark, 8, 1, 73+6*k, (2, 11), (2, 12), ray, (11, 26+k), (2, 13+k), (11, 8))
    at(clark, 8, 1, 91, (2, 24), (0, 12), (4, 232), (12, 100), (12, 5),
       (2, 24), (0, 12), (4, 233), (12, 100), (12, 0), (11, 8),
       (2, 24), (0, 12), (4, 234), (12, 100), (12, 0), (13, 0x40400000))
    at(clark, 8, 1, 139, *change(clark, 2))
    require([node(data, clark.rule(8)+8*j)[0] for j in (24,28,36,39,58,73,91,139)] ==
            [1,1,2,2,2,2,2,2], "Changed release nesting")
    at(clark, 9, 3, 0, (0, 0), (1, 77), (0, 8), *bit(6, 0), *bit(15, 0))
    print("17: I2 ZDD1 AND ground; d0=1 -> I20 ... I18 enables 16 I2. I24 C78 -> HP/deactivate or I21.")
    cage = (23, 0x7e5d0c0)
    for k, n, value in ((5, 6, 0), (10, 14, 1), (15, 17, 1)):
        at(movie, 1, 1, k, (2, 24), cage, *bit(n, value))
    at(movie, 3, 2, 48, (0, 0), *test(3), (0, 8))
    at(movie, 3, 2, 140, *change(movie, 21))
    at(movie, 24, 1, 0, (0, 2), *test(3), (0, 8))
    at(movie, 24, 1, 120, (2, 24), obj[42], *bit(28, 0), (2, 24), obj[18], *bit(28, 0))
    for j in range(3):
        at(movie, 24, 1, 130+8*j, (2, 24), obj[25+j], (4, 115), (30, 124407280),
           (2, 24), obj[25+j], (4, 115), (30, 124425160))
        at(movie, 24, 1, 154+5*j, (2, 24), obj[25+j], *bit(17, 1))
    at(movie, 24, 1, 201, *change(movie, 21))
    at(movie, 21, 1, 67, (0, 0), (1, 48), (11, 24), (12, 2000), (0, 8), (4, 139), obj[18])
    reflex = p(p(p(p(movie.model+4))))
    require(reflex == 0xae30b, "movie reflex")
    nodes(data, reflex+264*8, (4, 139), obj[18], (2, 24), (23, 0x7e5d0c0), *bit(14, 0))
    at(movie, 23, 1, 67, (2, 24), cage, *bit(14, 0))
    for j, n in enumerate((6, 16, 17, 20, 13, 7)):
        at(movie, 27, 1, 59+5*j, (2, 24), cage, *bit(n, int(j == 0)))
    at(movie, 27, 1, 130, (4, 139), (0, 11))
    at(world, 1, 1, 33, (0, 0), (3, 248), (2, 12), (23, 0x1b5ad8), (11, 42),
       (12, 1160), (0, 8), (4, 139), obj[16], (4, 139), obj[17])
    at(world, 1, 1, 48, (4, 139), obj[42], (4, 139), obj[18], (4, 139), (23, 132509508), *change(world, 9))
    print("17: I3/I24 watch 16. I21 or R1 kill 18. 14: owned startup separately kills 16/17/42/18.")


if __name__ == "__main__":
    verify(read_level(levels(), check_clark.NAME, check_clark.KNOWN))
