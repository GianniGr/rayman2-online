"""Read-only PC data verification: python -B -m campaign.ly_rescue_profiles.

One-based behaviors and rules; zero-based DSG fields and tree nodes. Checks
the installed data, not reachability, native execution or a saved award.
"""
import re
import struct
from pathlib import Path

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes
from qa.ski_profiles import Script, node


PANELS = ((0x3f55, 19, 14, 18, "OLP_Sparadrap_Machine_1"),
          (0x5e71, 22, 14, 18, "OLP_Sparadrap_machine_2"),
          (0x60d5, 23, 14, 18, "OLP_Sparadrap_Machine_3"))
THX = (0xbe29, 45, 29, 35, "SDZ_OLD_THX_Ly2")
PROXY = (0xc0ed, 46, 30, 36, "SDZ_SUN_RayDum_Ly2")
MACHINE = (0xd83d, 48, 32, 38, "SDZ_FX_Bast20")
SPEAKER = (0xdaf1, 49, 29, 39, "SDZ_Ly2_BlaBla")
CAPTIONS = (*range(180, 201), 202, 203, 204)
BLOCKING = (*range(10), *range(11, 21), 23)


def fixed(data):
    word, ptr = cage_readers(data)
    mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    world = mind(data, ptr, (0x13ae4, 3, 2, 2, "global"))
    mem = ptr(world+12)
    field = ptr(ptr(ptr(mem))+4)+42*16
    require(struct.unpack_from("<3I", data, field) == (144, 21, 128) and
            struct.unpack_from("<2I", data, ptr(mem+8)+144) == (5, 45),
            "Expected player-saved World DSG42 IntegerArray[45]")
    # External actor literals and IPT operands in this map have a +8 bias.
    require(word(ptr(0x2e4+12)+4)+8 == 0x1a22d8 and
            word(ptr(0x13ae4+12)+4)+8 == 0x1b5ad8, "Unexpected Fix objects")
    for index, value, key, scan in ((20, 0x19920c, 1, 0x1c), (21, 0x199224, 3, 0x39)):
        entry = ptr(0x6d23d1) + 24*index
        codes = ptr(entry+4)
        require(word(0x6d23d1)+24*index+8 == value and word(entry) > key and
                word(codes+8*(key-1)) == 0xf006 and word(codes+8*key) == scan,
                f"Wrong Fix input action {index}")

    def commands(table, index):
        start = ptr(table+index*4)
        return [int(v) for v in re.findall(rb"/e(\d+):", data[start:data.index(0, start)].lower())]

    # There must be a wait between each blocking request and the next
    # request, including the last wait after 204. Do not equate 24 with 21.
    events = [v for i in range(268, 280) for v in commands(0x7514c8, i) if v in (120, 102)]
    expected = [v for i in range(24) for v in ((120, 102) if i in BLOCKING else (120,))]
    require(events == expected, "Wrong /E120: requests or /E102: waits")
    for i, caption in enumerate(CAPTIONS):
        codes = commands(0x74a8b8, caption)
        require(codes[-1:] == [1] and [v for v in codes if v in (4, 5)] ==
                ([5, 4] if i in BLOCKING else []), f"Wrong English caption {caption}")
    return word(0x2e4+12)


def scripts(data, ray, header):
    word, ptr = cage_readers(data)
    wrappers = {1: ray}
    for actor in (*PANELS, THX, PROXY, MACHINE, SPEAKER):
        mind(data, ptr, actor)
        wrappers[actor[1]] = word(actor[0]+12)
        require(f'"{actor[-1]}"' in header, f"Missing runtime identity #{actor[1]}")

    def script(actor, table, rules, size, fields):
        s = Script(data, actor, len(rules), size, fields)
        ai = ptr(mind(data, ptr, actor)+4)
        require(s.table == table == ptr(s.intel+8) == ptr(ai+8) == ptr(ai+12) and
                tuple(data[table+12*i+8] for i in range(len(rules))) == rules,
                f"Wrong cold AI #{actor[1]}")
        return s

    def check(s, index, offset, kind, expected):
        s.field(index, offset, kind)
        for slot in (4, 8):
            at = ptr(s.mem+slot)+offset
            if kind == 23:
                value = struct.unpack_from("<42I", data, at)
                require(value == (14, 40, *expected, *([0]*(40-len(expected)))),
                        f"Unexpected text array {at:#x}")
            else:
                require((data[at] if kind in (0, 2) else word(at)) == expected,
                        f"Unexpected DSG{index} at {at:#x}")

    def edge(s, behavior, rule, index, target):
        nodes(data, s.rule(behavior, rule)+index*8, (4, 69), (28, s.target(target)))

    def occurrences(s, kind, value):
        result = []
        for i in range(word(s.intel+4)):
            for j in range(data[s.table+i*12+8]):
                root = s.rule(i+1, j+1)
                for k in range(2048):
                    depth, tag, arg = node(data, root+k*8)
                    if not depth:
                        break
                    if (tag, arg) == (kind, value):
                        result.append((i+1, j+1, k))
                else:
                    raise ValueError("Unterminated rule")
        return result

    machine = script(MACHINE, 0xc291b, (1, 5, 4, 2), 64, 19)
    thx = script(THX, 0xb74d3, (4, 6, 1, 6, 2, 1, 0, 5, 1), 4147, 120)
    speaker = script(SPEAKER, 0xc43bb, (1, 1, 2), 1026, 15)
    proxy = script(PROXY, 0xc1383, (1, 1, 2), 56, 14)
    check(proxy, 5, 20, 9, wrappers[45])
    check(machine, 0, 0, 5, 0)
    check(machine, 12, 32, 9, wrappers[45])
    require(not word(MACHINE[0]+16) and not word(MACHINE[0]+20) and
            data[MACHINE[0]+33:MACHINE[0]+36] == bytes(3) and word(MACHINE[0]+36) == 0x201001 and
            data[MACHINE[0]+41:MACHINE[0]+44] == bytes((74, 20, 30)) and
            not word(mind(data, ptr, MACHINE)+8), "Unexpected #48 visibility/AI")
    edge(machine, 1, 1, 0, 2)
    require(node(data, machine.rule(1)+16) == (0, 8, 0), "Unexpected initializer")
    nodes(data, machine.rule(2), (2, 11), (11, 0), (12, 0))
    for i, actor in enumerate(PANELS):
        panel = script(actor, 0xa4353, (0, 1, 2), 5, 2)
        require(struct.unpack_from("<2I", data, actor[0]+16) == (5, 3), "Wrong panel reset")
        nodes(data, panel.rule(2), (0, 3), (1, 66), (0, 8), (0, 0), (1, 0), (1, 9),
              (3, 207), (12, 0), (13, 0x40a00000), (1, 4), (3, 205), (12, 5), (0, 8))
        edge(panel, 2, 1, 27, 3)
        poll = machine.rule(2, i+1)+(0 if i else 24)
        nodes(data, poll, (0, 1), (1, 49), (23, word(ptr(actor[0]+12)+4)),
              (0, 8), (2, 9), (11, 0))
        require(node(data, poll+48) == (0, 8, 0), "Unexpected panel poll tail")
    threshold = machine.rule(2, 4)
    nodes(data, threshold, (0, 0), (1, 4), (11, 0), (12, 3), (0, 8))
    nodes(data, threshold+31*8, (4, 174), (12, 28), (12, 1))
    edge(machine, 2, 4, 34, 3)
    # The other native bit-28 source must not qualify as the three-hit path.
    nodes(data, machine.rule(2, 5)+27*8, (35, 0x7908c48), (1, 4), (11, 0), (12, 2),
          (1, 6), (2, 24), (23, 0x1a22d8), (3, 3), (11, 17), (13, 0x41f00000))
    edge(machine, 2, 5, 69, 4)
    nodes(data, machine.rule(4)+9*8, (4, 174), (12, 28), (12, 1))
    edge(machine, 4, 1, 12, 3)

    for index, uid in enumerate((48, 1, 46, 49), 2):
        check(thx, index, 84+index*4, 9, wrappers[uid])
    check(thx, 14, 4141, 2, 12)
    check(thx, 15, 120, 23, range(20268, 20280))
    check(thx, 49, 2384, 5, 1095)
    edge(thx, 1, 4, 23, 6)
    nodes(data, thx.rule(6), (0, 0), (2, 24), (11, 2), (1, 75), (12, 28), (0, 8))
    nodes(data, thx.rule(6)+44*8, (0, 0), (1, 49), (11, 5), (0, 8), (0, 1),
          (1, 76), (11, 5), (0, 8), (4, 84), (11, 5), (0, 0), (1, 49), (11, 4),
          (0, 8), (2, 11), (11, 92), (12, 0), (4, 84), (11, 4))
    for index, bit in ((104, 14), (109, 17)):
        nodes(data, thx.rule(6)+index*8, (2, 24), (11, 3), (4, 174), (12, bit), (12, 1))
    nodes(data, thx.rule(6)+121*8, (0, 0), (1, 7), (11, 14), (13, 0), (0, 8))
    edge(thx, 6, 1, 157, 4)
    for index in (8, 106):
        nodes(data, thx.rule(4, 2)+index*8, (1, 45), (14, 0x19920c))
    movie = thx.rule(4, 3)
    nodes(data, movie+86*8, (0, 0), (1, 4), (11, 96), (12, 102), (0, 8),
          (2, 11), (11, 91), (12, 1))
    for index, source in ((1062, 5), (1080, 65)):
        nodes(data, movie+index*8, (2, 24), (11, source), (1, 75), (12, 29), (0, 8),
              (2, 24), (11, source), (4, 174), (12, 29), (12, 0), (2, 11), (11, 91), (12, 0))
    edge(thx, 4, 3, 938, 2)
    require(occurrences(thx, 4, 351) == [(2, 1, 15)], "Wrong World writer")
    nodes(data, thx.rule(2)+15*8, (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (11, 49), (12, 1))

    check(speaker, 0, 0, 23, CAPTIONS)
    check(speaker, 8, 1025, 2, 0)
    check(speaker, 9, 1024, 0, 0)
    edge(speaker, 1, 1, 24, 2)
    nodes(data, speaker.rule(2)+54*8, (0, 0), (1, 4), (11, 6), (12, 120), (0, 8))
    edge(speaker, 2, 1, 62, 3)
    require(occurrences(speaker, 1, 44) == [(3, 1, 37)], "Wrong held-action reader")
    nodes(data, speaker.rule(3), (0, 1), (11, 9), (0, 8))
    nodes(data, speaker.rule(3)+35*8, (0, 9), (0, 0), (1, 44), (14, 0x199224),
          (0, 8), (2, 11), (11, 9), (12, 0))
    events = speaker.rule(3, 2)
    nodes(data, events+5*8, (0, 0), (1, 4), (11, 6), (12, 1), (0, 8), (2, 9), (11, 8))
    edge(speaker, 3, 2, 12, 2)
    nodes(data, events+121*8, (0, 0), (1, 4), (11, 6), (12, 4), (0, 8), (4, 174),
          (12, 29), (12, 1), (0, 9), (0, 0), (1, 4), (11, 6), (12, 5), (0, 8),
          (2, 11), (11, 9), (12, 1))


def verify(base=None):
    base = levels() if base is None else Path(base)
    ray = fixed(read_level(base, "Fix.sna"))
    scripts(read_level(base, "Bast_22/Bast_22.sna"), ray,
            Path(__file__).with_name("oso_ly_rescue.h").read_text(encoding="ascii"))


if __name__ == "__main__":
    verify()
    print("PASS Bast_22 PC #48 I2r4 vs I4; #45 I6 -> I4 -> I2; #49 21/24 waits; native World 1095")
