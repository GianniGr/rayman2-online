"""Read-only Mine_10 PC movie selectors. Run python -B -m campaign.mine_movie_profiles.

Checks the installed scripts and English texts, not a played launch or transfer.
Behavior and rule numbers are one-based; node and DSG indices are zero-based.
"""
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import MASKS, image, levels, mind, nodes, source_script


# StandardGame, UID, family, model, name, intelligence table, behaviors, DSG count/bytes.
ACTORS = (
    (0x47f5, 19, 14, 18, "MIC_NefVolee", 0x125353, 8, 20, 87),
    (0x9155, 38, 20, 28, "MOM_OLD_THX1", 0x1338d3, 9, 120, 4147),
    (0x9405, 39, 21, 29, "MOM_Ray_Mines10", 0x13d79b, 2, 15, 57),
    (0xb2b1, 41, 20, 28, "MOM_OLD_THX2", 0x1338d3, 9, 120, 4147),
    (0xb4b9, 42, 23, 31, "MOM_mines10F", 0x14107f, 2, 4, 13),
    (0xcd99, 44, 20, 33, "MOM_THX_BlaBla1", 0x142a6b, 3, 15, 1026),
    (0xcfa5, 45, 20, 33, "MOM_THX_BlaBla2", 0x142a6b, 3, 15, 1026),
    (0xd189, 46, 21, 29, "MOM_Ray_Mines10_2", 0x13d79b, 2, 15, 57),
    (0xe425, 49, 23, 34, "MOM_Collision", 0x1455bb, 3, 3, 12),
)


def fixed(data):
    word, ptr = cage_readers(data)
    mind(data, ptr, (0x2e4, 1, 0, 0, "Rayman"))
    # Fix input table; level script Button operands have a +8 relocation bias.
    base = word(0x6d23d1)
    require(base == 0x199024 and ptr(0x6d23d1) == 0x6afc7a, "Fix input table")
    for index, operand, key_node, scan in ((11, 0x199134, 3, 0x39),
                                          (20, 0x19920c, 1, 0x1c),
                                          (21, 0x199224, 3, 0x39)):
        entry = ptr(0x6d23d1) + 24*index
        codes = ptr(entry+4)
        require(base + 24*index + 8 == operand and word(entry) > key_node and
                word(codes+8*(key_node-1)) == 0xf006 and word(codes+8*key_node) == scan,
                f"Wrong action {index}")

    def text(table, index):
        start = ptr(table+4*index)
        return bytes(data[start:data.index(0, start)]).lower()

    pages = [i for i in range(149, 168) if b"/e5:" in text(0x74a8b8, i)]
    require(pages == [150, 151, 152, 153] and
            all(text(0x74a8b8, i).endswith(b"/e5:/e4:/e2:") for i in pages),
            "Wrong blocking captions")
    timeline = {i: text(0x7514c8, i) for i in range(220, 248)}
    require(sum(timeline[i].count(b"/e120:") for i in range(220, 227)) == 9 and
            timeline[222].count(b"/e102:") == 4 and b"/e50:" in timeline[220] and
            b"/e97:" in timeline[225] and b"/e99:" in timeline[226] and
            b"/e97:" in timeline[227] and b"/e99:" in timeline[227], "Boarding timeline")
    require(b"/e1501:" in timeline[228] and
            all(b"/e10:" in timeline[i] and timeline[i].endswith(b"/e104:")
                for i in (246, 247)), "Finish timeline")
    return word(0x2e4+12), word(ptr(0x2e4+12)+4)+8


def scripts(data, ray):
    word, ptr = cage_readers(data)
    wrappers = {1: ray[0]}
    tables, storage = {}, {}
    for std, uid, family, model, name, table, count, fields, size in ACTORS:
        m = mind(data, ptr, (std, uid, family, model, name))
        script = ptr(ptr(m))
        mem = ptr(m+12)
        desc = ptr(ptr(mem))
        require(ptr(script) == table == ptr(script+8) == ptr(ptr(m+4)+8) and
                word(script+4) == count and data[desc+12] == fields and word(desc+8) == size,
                f"Wrong model #{uid}")
        wrappers[uid] = word(std+12)
        tables[uid] = table
        storage[uid] = mem, ptr(desc+4)

    def values(uid, index, offset, kind):
        mem, desc = storage[uid]
        require(struct.unpack_from("<II", data, desc+index*16) == (offset, kind),
                f"Wrong DSG #{uid}.{index}")
        return [ptr(mem+slot)+offset for slot in (4, 8)]

    def check(uid, index, offset, kind, expected):
        for at in values(uid, index, offset, kind):
            actual = data[at] if kind in (0, 2) else word(at)
            require(actual == expected, f"Wrong value #{uid}.{index}")

    def text_array(uid, index, offset, size, first, count):
        for at in values(uid, index, offset, 23):
            require(struct.unpack_from(f"<{count+2}I", data, at) ==
                    (14, size, *range(first, first+count)), f"Wrong text #{uid}.{index}")

    for uid, gate, proxy, speaker, key, start, length in (
            (38, 49, 39, 44, 1116, 20220, 7), (41, 42, 46, 45, 1117, 20228, 19)):
        for index, target in enumerate((gate, 1, proxy, speaker), 2):
            check(uid, index, 84+index*4, 9, wrappers[target])
        check(uid, 44, 2344, 9, wrappers[19])
        check(uid, 49, 2384, 5, key)
        check(uid, 12, 4143, 0, 1)
        check(uid, 14, 4141, 2, length)
        check(uid, 115, 4113, 0, 0)
        text_array(uid, 15, 120, 40, start, length)
        text_array(uid, 48, 2356, 5, start+length, 1)
        check(proxy, 1, 4, 9, wrappers[19])
        text_array(speaker, 0, 0, 40, 149 if uid == 38 else 158, 9 if uid == 38 else 10)
        check(speaker, 8, 1025, 2, 0)
        check(speaker, 9, 1024, 0, 0)
    check(41, 1, 88, 8, 0)
    require(len({word(at) for at in values(38, 1, 88, 8)}) == 1, "Boarding WP binding")
    check(42, 0, 0, 9, wrappers[19])
    check(19, 11, 85, 2, 0)
    for i, target in enumerate((38, 39, 19)):
        check(49, i, 4*i, 9, wrappers[target])
    for uid, slot, radius, xyz in ((38, 1, 15, (-122.89, 43.33, 34.84)),
                                   (42, 2, 32, (-153.80, 67.98, 40.96))):
        for wp in values(uid, slot, 88 if uid == 38 else 8, 8):
            require(tuple(round(f, 2) for f in struct.unpack_from("<fff", data, ptr(wp))) == xyz,
                    "Wrong movie waypoint")
            if uid == 38:
                require(struct.unpack_from("<4I", data, ptr(wp)) ==
                        (0xc2f5c668, 0x422d54cf, 0x420b589e, 0x41200000), "Boarding WP bits")
        for at in values(uid, 6 if uid == 38 else 1, 108 if uid == 38 else 4, 7):
            require(struct.unpack_from("<f", data, at)[0] == radius, "Wrong waypoint radius")

    def rule(uid, behavior, index=1):
        row = tables[uid]+12*(behavior-1)
        require(index <= data[row+8], f"Missing rule #{uid} I{behavior}r{index}")
        return ptr(ptr(row)+4*(index-1))

    def edge(uid, behavior, index, node, target):
        at = rule(uid, behavior, index)+node*8
        nodes(data, at, (4, 69), (28, word(at+8)))
        require(ptr(at+8) == tables[uid]+12*(target-1), f"Wrong #{uid} edge")

    for spec in ((38, 1, 4, 18, 3), (38, 3, 1, 283, 4), (41, 1, 4, 23, 6),
                 (41, 6, 1, 157, 4), (38, 4, 2, 98, 8), (38, 4, 2, 263, 8),
                 (38, 4, 3, 938, 2), (38, 8, 2, 913, 2), (44, 1, 1, 24, 2),
                 (44, 2, 1, 62, 3), (44, 3, 2, 66, 2), (42, 1, 1, 0, 2)):
        edge(*spec)
    edge(49, 1, 1, 0, 2)
    gate = rule(49, 2)
    board = rule(38, 3)
    require(gate == 0x145613 and data[tables[49]+20] == 2 and
            board == 0x134653 and data[tables[38]+32] == 1, "Boarding rules")
    # #49 polls fixed Ray before checking whether #38 is already I4/I8.
    # No argument to C27: its interpreter cursor is n20.
    nodes(data, gate+4*8, (0, 1), (2, 24), (11, 2), (1, 75), (12, 17))
    nodes(data, gate+14*8, (0, 0), (1, 1), (1, 1), (2, 24), (23, ray[1]), (1, 27),
          (1, 68), (11, 0), (28, word(gate+22*8)), (1, 68), (11, 0), (28, word(gate+25*8)),
          (0, 8), (2, 24), (11, 0), (4, 174), (12, 17), (12, 0),
          (0, 9), (2, 24), (11, 0), (4, 174), (12, 17), (12, 1))
    require(ptr(gate+22*8) == tables[38]+3*12 and ptr(gate+25*8) == tables[38]+7*12 and
            data[gate+17*8+6:gate+20*8+6:8] == bytes((5, 6, 6)), "Ground gate branches")
    nodes(data, board, (0, 3), (1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6))
    nodes(data, board+9*8, (2, 24), (23, ray[1]), (1, 78), (37, 1))
    nodes(data, board+46*8, (0, 0), (1, 0), (1, 2), (11, 12), (2, 24), (11, 3), (1, 27))
    nodes(data, board+143*8, (0, 0), (11, 12), (0, 8))
    for root, node in ((board, 207), (rule(41, 6), 104)):
        for bit, offset in ((14, node), (17, node+5)):
            nodes(data, root+8*offset, (2, 24), (11, 3), (4, 174), (12, bit), (12, 1))
    for node in (8, 106):
        nodes(data, rule(38, 4, 2)+8*node, (1, 45), (14, 0x19920c))
    nodes(data, rule(38, 2, 3)+32, (4, 84), (11, 44))
    nodes(data, rule(49, 3)+7*8, (4, 139), (11, 0), (4, 139), (0, 11))
    nodes(data, rule(44, 2)+54*8, (0, 0), (1, 4), (11, 6), (12, 120), (0, 8))
    nodes(data, rule(44, 3), (0, 1), (11, 9), (0, 8))
    nodes(data, rule(44, 3)+35*8, (0, 9), (0, 0), (1, 44), (14, 0x199224),
          (0, 8), (2, 11), (11, 9), (12, 0))
    nodes(data, rule(44, 3, 2)+130*8, (0, 0), (1, 4), (11, 6), (12, 5),
          (0, 8), (2, 11), (11, 9), (12, 1))
    nodes(data, rule(42, 2), (0, 0), (1, 6), (2, 24), (11, 0), (3, 17), (11, 2),
          (11, 1), (0, 8), (0, 0), (1, 4), (2, 12), (23, word(ptr(0x47f5+12)+4)),
          (11, 11), (12, 4), (0, 8), (4, 174), (12, 28), (12, 1), (4, 139), (0, 11))
    nodes(data, rule(41, 6), (0, 0), (2, 24), (11, 2), (1, 75), (12, 28),
          (0, 8), (0, 0), (2, 24), (23, ray[1]), (1, 78), (37, 1))
    source_script(data, MASKS[-1])  # Both proxy instances contain signal 10 -> 1117 -> poloc_40.


def verify(base=None):
    base = levels() if base is None else base
    scripts(image(base, "Mine_10"), fixed(read_level(base, "Fix.sna")))


if __name__ == "__main__":
    verify()
    print("PASS Mine_10 PC: #38 boarding, #44 pages 150-153, #42 trigger, #41 finish, #46 script")
