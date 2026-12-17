"""Read-only PC magic-key audit: python -B -m world.plum_key_profiles.

The two key colours are instance data. The destination is NOT a prefilled
actor reference: the native list query and colour check assign d22.
"""
import re
import struct
from pathlib import Path

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels, mind


PAIRS = (
    ((0xa825, 46, 23, 28, "YAN_SUN_magic_key_I2"),
     (0x10bc5, 73, 20, 24, "YAL_SUN_magie_simple_I2"), 0),
    ((0x10f39, 74, 23, 28, "YAL_SUN_magic_key_I2"),
     (0x8759, 35, 20, 24, "YAN_SUN_magie_simple_I1"), 2),
)


class Script:
    def __init__(self, data, actor):
        self.data = data
        self.word, self.ptr = cage_readers(data)
        self.mind = mind(data, self.ptr, actor)
        self.brain = self.ptr(self.mind)
        self.obj = self.word(self.ptr(actor[0]+12)+4)
        self.uid = actor[1]

    def table(self, offset, count, address, initial=None):
        w, p = self.word, self.ptr
        ai = p(self.mind+4+offset)
        table = p(self.brain+offset)
        require(w(table+4) == count and p(table) == address and p(ai) == self.brain+offset
                and p(ai+8) == (p(table+8) if initial is None else address+12*(initial-1)),
                f"#{self.uid}: AI table {offset}")
        return address

    def rule(self, table, index, addr, branch=1):
        c = table + (index-1)*12
        require(not self.word(c+4) and self.data[c+8] >= branch
                and self.ptr(self.ptr(c)+4*(branch-1)) == addr,
                f"#{self.uid}: rule {index}/{branch} at {addr:#x}")
        return addr

    def macro(self, count, index, addr):
        p = self.ptr
        table = p(self.brain+12)
        slot = p(table)+8*(index-1)
        require(self.word(table+4) == count and p(p(slot)) == addr,
                f"#{self.uid}: M{index}")
        return self.word(table)+8*(index-1)

    def field(self, count, size, index, offset, kind, value):
        w, p = self.word, self.ptr
        memory = p(self.mind+12)
        schema = p(p(memory))
        at = p(schema+4)+index*16
        require(schema == p(self.brain+8) and self.data[schema+12] == count
                and w(schema+8) == size and (w(at), w(at+4), w(at+8)) == (offset, kind, 0)
                and p(memory+4) != p(memory+8), f"#{self.uid}: schema d{index}")
        for buf in (p(memory+4), p(memory+8)):
            actual = self.data[buf+offset] if kind in (0, 2) else w(buf+offset)
            require(actual == value, f"#{self.uid}: d{index} at {buf:#x}")

    def check(self, root, index, *nodes):
        for i, (depth, kind, value) in enumerate(nodes, index):
            at = root+8*i
            require(struct.unpack_from("<IHBB", self.data, at) == (value, 0, depth, kind),
                    f"#{self.uid}: unexpected PC node at {at:#x}")


def fixed(data):
    h = Script(data, (0x2e4, 1, 0, 0, "Rayman"))
    require(h.obj == 0x1a22d0, "Unexpected Plum_10 hero reference")
    for slot, offset, kind in ((9, 519, 2), (59, 260, 9), (80, 500, 2)):
        h.field(115, 523, slot, offset, kind, 0)
    it = h.table(0, 46, 0x6b2621)
    rt = h.table(4, 16, 0x6c1be1)
    accept = h.macro(65, 52, 0x6c7e59)
    cancel = h.macro(65, 51, 0x6c7d6d)
    for mode, addr, index in ((2, 0x6b2ea1, 84), (7, 0x6b628d, 19), (19, 0x6b9e5d, 3),
                              (37, 0x6bdcd9, 42), (43, 0x6c163d, 3)):
        root = h.rule(it, mode, addr)
        h.check(root, index-3, (1, 2, 11), (2, 11, 37), (2, 12, 1), (1, 39, accept))
        if mode in (2, 43):
            h.check(root, index+1, (1, 2, 11), (2, 11, 37), (2, 12, 2), (1, 39, accept))
    h.check(0x6c7e59, 2, (3, 1, 4), (4, 11, 80), (4, 11, 37))
    h.check(0x6c7e59, 19, (2, 2, 11), (3, 11, 80), (3, 12, 0))
    h.check(0x6c7e59, 28, (2, 4, 71), (3, 28, h.word(h.ptr(h.brain))+28*12),
            (3, 28, h.word(h.ptr(h.brain+4))+12*12), (0, 8, 0))
    take = h.rule(it, 29, 0x6bb999)
    h.check(take, 0, (1, 0, 0), (2, 1, 42), (3, 12, 2), (1, 0, 8),
            (2, 2, 24), (3, 11, 59), (3, 4, 174), (4, 12, 8), (4, 12, 0))
    h.check(take, 34, (2, 1, 43), (3, 12, 1), (3, 11, 38), (1, 0, 8),
            (2, 2, 24), (3, 11, 59), (3, 4, 174), (4, 12, 8), (4, 12, 1))
    h.check(take, 71, (2, 4, 200), (3, 11, 59), (3, 11, 38))
    for at, button, action, depth, state in (
            (109, 0x199114, 125, 3, 0x1a7b80), (131, 0x19912c, 173, 5, 0x1a7bb0)):
        h.check(take, at, (2, 1, 45), (3, 14, button), (1, 0, 8))
        h.check(take, action, (depth, 4, 72), (depth+1, 24, state),
                (depth, 2, 11), (depth+1, 11, 9), (depth+1, 12, 8))
    h.check(take, 75, (3, 1, 70), (4, 24, 0x1a7b80), (2, 0, 8), (3, 2, 11),
            (4, 11, 38), (4, 16, 0), (5, 13, 0), (5, 13, 0), (5, 13, 0x41900000))
    h.check(take, 86, (4, 1, 70), (5, 24, 0x1a7bb0), (3, 0, 8), (4, 2, 11),
            (5, 11, 38), (5, 2, 16), (6, 2, 18), (7, 3, 163), (7, 13, 0x41f00000),
            (6, 16, 0), (7, 13, 0), (7, 13, 0), (7, 13, 0x41400000),
            (2, 2, 24), (3, 11, 59), (3, 4, 233), (4, 12, 255), (4, 12, 0), (4, 11, 38))
    h.check(take, 229, (2, 2, 11), (3, 11, 9), (3, 12, 7))
    # R13 and I10 can invoke the native drop without a throw button.
    h.check(h.rule(it, 10, 0x6b75d1), 13, (2, 39, cancel))
    hurt = h.rule(rt, 13, 0x6c2b91)
    h.check(hurt, 22, (3, 39, cancel))
    h.check(hurt, 71, (4, 39, cancel))
    h.check(0x6c7d6d, 4, (2, 2, 24), (3, 11, 59), (3, 4, 174), (4, 12, 8),
            (4, 12, 1), (2, 2, 24), (3, 11, 59), (3, 4, 233), (4, 12, 255),
            (4, 12, 0), (4, 16, 0), (5, 13, 0), (5, 13, 0), (5, 13, 0x3f000000))
    h.check(0x6c7d6d, 23, (2, 2, 11), (3, 11, 59), (3, 0, 13), (0, 8, 0))
    return h.obj


def pair(data, hero, ball, socket, colour):
    b, s = Script(data, ball), Script(data, socket)
    for actor, profile, reset in ((b, ball, 2), (s, socket, 3)):
        std = profile[0]
        require(actor.word(std+20) == reset and data[std+40:std+42] == b"\0\x0a"
                and actor.word(std+36) == reset-2, f"#{actor.uid}: initial flags")
    b.field(29, 158, 1, 156, 2, colour)
    b.field(29, 158, 22, 116, 9, 0)
    b.field(29, 158, 24, 132, 7, 0x41700000)
    s.field(3, 3, 0, 2, 2, colour)
    s.field(3, 3, 1, 1, 2, 1)
    it = b.table(0, 5, 0x1a782b)
    # Instances start in empty R3, although the model defaults to R1.
    rt = b.table(4, 3, 0x1a85db, 3)
    st = s.table(0, 3, 0x1a31df)
    require(not s.word(s.brain+4) and not s.word(s.mind+8), "Unexpected socket reflex")
    intel, reflex, states = (a.word(a.ptr(a.brain+off)) for a, off in ((b, 0), (b, 4), (s, 0)))
    flight = b.rule(it, 3, 0x1a7d83)
    rest = b.rule(it, 5, 0x1a8457)
    for start in (flight, rest):
        b.check(start, 0, (1, 0, 2), (2, 12, 1), (1, 0, 8), (2, 0, 1), (3, 1, 4),
                (4, 2, 12), (5, 23, hero), (5, 11, 9), (4, 12, 8), (2, 0, 8),
                (3, 39, b.macro(7, 5, 0x1a8edb)))
    b.check(flight, 11, (3, 39, b.macro(7, 4, 0x1a8de7)))
    for root, zone, velocity in ((0x1a8edb, 1, [(5, 9, 3), (5, 13, 0x3f800000)]),
                                 (0x1a8de7, 2, [(5, 2, 15), (6, 9, 2), (5, 13, 0)])):
        b.check(root, 0, (1, 0, 0), (2, 1, 48), (3, 11, 3), (3, 12, 500), (1, 0, 8),
                (2, 0, 0), (3, 1, 0), (4, 1, 6), *velocity, (4, 1, 15), (5, 0, 11),
                (5, 12, 1), (5, 23, hero), (5, 12, zone), (2, 0, 8),
                (3, 2, 11), (4, 2, 12), (5, 23, hero), (5, 11, 80), (4, 12, 3-zone),
                (3, 2, 11), (4, 2, 12), (5, 23, hero), (5, 11, 59), (4, 0, 11), (0, 8, 0))
    r1 = b.rule(rt, 1, 0x1a860b)
    b.check(r1, 0, (1, 0, 1), (2, 1, 75), (3, 12, 8), (1, 0, 8))
    b.check(r1, 21, (2, 4, 69), (3, 28, intel+36), (2, 4, 70), (3, 28, reflex+12))
    b.check(b.rule(it, 4, 0x1a8417), 0, (1, 4, 158), (2, 23, hero), (2, 18, 14),
            (1, 4, 163), (2, 13, 0xc2b40000), (0, 8, 0))
    r2 = b.rule(rt, 2, 0x1a86e7)
    b.check(r2, 0, (1, 0, 0), (2, 1, 75), (3, 12, 8), (1, 0, 8))
    b.check(r2, 18, (3, 2, 24), (4, 23, hero), (4, 3, 163), (3, 12, 2),
            (2, 5, 0), (3, 12, 1), (2, 2, 11), (3, 11, 13), (3, 3, 206), (4, 12, 0))
    b.check(r2, 30, (4, 2, 12), (5, 23, hero), (5, 11, 9), (4, 12, 28))
    for i, depth in ((116, 6), (121, 8), (125, 6), (133, 6)):
        b.check(r2, i, (depth, 23, hero))
    b.check(r2, 68, (7, 2, 24), (8, 11, 17), (8, 1, 75), (9, 12, 6))
    b.check(r2, 78, (8, 1, 6), (9, 11, 25), (9, 11, 24))
    b.check(r2, 97, (2, 4, 182), (3, 11, 13))
    b.check(r2, 107, (2, 4, 69), (3, 28, intel+24), (2, 4, 70), (3, 28, reflex))
    # Shared matching/repulsion code, reached from flight and ground impact.
    hit = b.rule(it, 3, 0x1a819b, 3)
    b.check(b.rule(it, 3, 0x1a7e8f, 2), 84, (3, 39, b.macro(7, 6, 0x1a8fc7)))
    b.check(hit, 36, (5, 39, b.macro(7, 3, 0x1a8d0b)))
    model = s.word(s.mind)
    for root, off, d, repel in ((hit, 3, 2, 54), (0x1a8fc7, 0, 1, 74)):
        b.check(root, off, (d, 4, 18), (d+1, 11, 16), (d+1, 12, 2),
                (d, 4, 33), (d+1, 11, 16), (d+1, 35, model))
        b.check(root, off+16, (d+2, 2, 24), (d+3, 11, 17), (d+3, 1, 75), (d+4, 12, 31))
        b.check(root, off+22, (d+3, 1, 4), (d+4, 11, 1), (d+4, 2, 12), (d+5, 2, 25),
                (d+6, 35, model), (d+6, 11, 17), (d+5, 11, 0), (d+2, 0, 8),
                (d+3, 2, 11), (d+4, 11, 22), (d+4, 11, 17))
        b.check(root, repel, (d+3, 4, 182), (d+4, 11, 13))
    for root, off, d in ((0x1a8d0b, 7, 1), (0x1a8fc7, 40, 4)):
        b.check(root, off, (d, 4, 200), (d+1, 0, 11), (d+1, 11, 4),
                (d, 2, 24), (d+1, 11, 22), (d+1, 4, 174), (d+2, 12, 28), (d+2, 12, 1))
        for i, bit in enumerate((13, 16, 17)):
            b.check(root, off+8+3*i, (d, 4, 174), (d+1, 12, bit), (d+1, 12, 1))
    s.check(s.rule(st, 1, 0x1a320f), 19, (3, 4, 174), (4, 12, 31), (4, 12, 1),
            (3, 4, 69), (4, 28, states+12))
    s.check(s.rule(st, 2, 0x1a32e3), 0, (1, 0, 0), (2, 1, 75), (3, 12, 28), (1, 0, 8),
            (2, 4, 72), (3, 24, 0x7e78774), (2, 4, 69), (3, 28, states+24), (1, 0, 9),
            (2, 0, 0), (3, 1, 1), (4, 1, 4), (5, 2, 12), (6, 23, hero), (6, 11, 9),
            (5, 12, 7), (4, 1, 4), (5, 2, 12), (6, 23, hero), (6, 11, 9), (5, 12, 8),
            (2, 0, 8), (3, 4, 174), (4, 12, 6), (4, 12, 1), (2, 0, 9), (3, 4, 174),
            (4, 12, 6), (4, 12, 0), (0, 8, 0))
    s.check(s.rule(st, 3, 0x1a33df), 0, (1, 2, 11), (2, 11, 0), (2, 12, 255),
            (1, 4, 174), (2, 12, 6), (2, 12, 0))
    return b.obj


def verify(base=None):
    base = levels() if base is None else Path(base)
    hero = fixed(read_level(base, "Fix.sna"))
    data = image(base, "Plum_10")
    first, second = [pair(data, hero, *row) for row in PAIRS]
    entry = Script(data, (0x460d, 19, 16, 18, "YAL_Plum10_3eSM_I1"))
    table = entry.table(0, 1, 0x19aa63)
    entry.check(entry.rule(table, 1, 0x19ab0f, 2), 6, (1, 0, 0), (2, 1, 49),
                (3, 23, first), (1, 0, 8), (2, 4, 84), (3, 23, first))
    entry.check(entry.rule(table, 1, 0x19ab7b, 3), 0, (1, 4, 84), (2, 23, second))
    actual = [(b[1], s[1], c) for b, s, c in PAIRS]
    source = Path(__file__).with_name("oso_key_maps.h").read_text(encoding="utf-8")
    table = source.split("oso_plum_key_profiles[]={", 1)[-1].split("};", 1)[0].strip()
    declared = []
    for row in table.splitlines():
        if not row.strip().startswith('{"Plum_10",'):
            continue
        match = re.fullmatch(r'\{"Plum_10",(\d+),(\d+),(\d+),1,23,28,20,24,2,3,3,346,341,0\},', row.strip())
        require(match, f"Unexpected Plum key declaration: {row}")
        declared.append(tuple(map(int, match.groups())))
    require(declared == actual, "Key adapter differs from retail pairs")
    return actual


if __name__ == "__main__":
    for key, socket, colour in verify():
        print(f"PASS Plum_10 PC #{key} -> #{socket} colour={colour}: take, carry, drop, throw, activation")
