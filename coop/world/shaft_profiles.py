"""Read-only installed PC wall-jump checks. Run python -B -m world.shaft_profiles."""
from pathlib import Path
import re
import struct

from campaign.check_guide import KNOWN as LEARN
from qa.grapple_script import KNOWN, read_level, require
from qa.ski_profiles import JUMP, Script, check, levels, mind, node


SITES = (
    ("Learn_10", (0x7fa5, 45, 19, 26, "JCP_FRD_EntreDeux_I1"), 0xf14bb, 0xf1667),
    ("Bast_22", (0x8b6d, 33, 22, 26, "OLP_EntreDeux_Final"), 0xab1a7, 0xab353),
)


def signatures(header):
    shapes = {}
    for key, length in (("gate", 13), ("enter", 38), ("exit", 15)):
        text = header.split("OsoShaftNode oso_shaft_" + key + "[]={", 1)[1].split("};", 1)[0]
        shape = [tuple(map(int, row)) for row in re.findall(r"\{(\d+),(\d+),(\d+)\}", text)]
        require(len(shape) == length == text.count("{") and shape[-1] == (0, 8, 0), key)
        shapes[key] = shape
    return shapes


def controller(data, site, shapes):
    level, actor, enter, leave = site
    s = Script(data, actor, 2, 1, 1)
    w, p = s.word, s.ptr
    ai = p(mind(data, p, actor) + 4)
    require(p(ai) == s.model and not w(ai+4) and not w(s.model+4) and
            all(p(i) == s.table for i in (s.intel+8, ai+8, ai+12, ai+20)), level + " initial I1")
    s.field(0, 0, 0)
    require(data[p(p(p(s.mem)))] == data[p(s.mem+8)] == 1, level + " DSG0")
    require(s.rule(1, 2) == enter and s.rule(2, 2) == leave, level + " entry/release")
    for i, second in enumerate(("enter", "exit"), 1):
        entry = s.table+12*(i-1)
        require(not w(entry+4) and data[entry+8] == 2, level + " rule count")
        for j, key in enumerate(("gate", second), 1):
            start = s.rule(i, j)
            for k, (depth, tag, arg) in enumerate(shapes[key]):
                pos = start+8*k
                if tag == 28:
                    require(arg == 3-i and p(pos) == s.table+12*(arg-1), level + " peer behavior")
                    arg = s.target(arg)
                require(node(data, pos) == (depth, tag, arg), f"{level} I{i}r{j} at {pos:#x}")

    std = actor[0]
    wrapper = p(std+12)
    require(w(wrapper) == 2 and w(wrapper+28) == 0x7a701d0 and
            data[std+40] == 0 and not data[std+41] & 16 and
            b"GenEntreDeux\0" in data[std+110:std+155], level + " fixed controller")
    zdd = p(p(p(wrapper+4)+20))
    shape = p(p(zdd)+4)
    boxes = p(p(shape+20))
    require(w(zdd+8) == 1 and w(shape+44) == 0x10002 and w(p(shape+16)) & 65535 == 8 and
            w(boxes+4) & 65535 == 1 and w(p(boxes)) == 0x10000, level + " ZDD1 indexed box")
    lo = struct.unpack_from("<3f", data, p(shape))
    hi = struct.unpack_from("<3f", data, p(shape)+12)
    size = tuple(round(b-a, 3) for a, b in zip(lo, hi))
    expected = (1.8, 1.8, 16.5) if level == "Bast_22" else (2.5, 6., 29.)
    require(size == expected, level + " ZDD dimensions")
    print(level, actor[1], "I1/I2, 79 nodes, ZDD1", size)
    if level == "Bast_22":
        matrix = struct.unpack_from("<12f", data, p(wrapper+36)+4)
        require(matrix[3:] == (-1., 0., 0., 0., -1., 0., 0., 0., 1.), "Bast basis")
        x, y, z = matrix[:3]
        bounds = (x-hi[0], x-lo[0], y-hi[1], y-lo[1], z+lo[2], z+hi[2])
        require(tuple(round(v, 3) for v in bounds) ==
                (151.713, 153.513, -196.642, -194.842, -26.29, -9.79), "Bast box placement")
        walls(data, s, y)


def walls(data, s, center_y):
    """Check indexed, inward-facing wall triangles on each side, across both bands."""
    w, p = s.word, s.ptr
    mesh = 0x388f0
    for group, floor, ceiling in ((5, (-26.416, -26.416), (-22.663, -24.157)),
                                  (6, (-22.663, -24.157), (-9.767, -9.767))):
        obj = p(p(mesh+20)+4*group)
        require(w(obj+4) & 65535 == 12, "wall face count")
        for side, (start, x) in enumerate(((4, 153.503), (10, 151.650))):
            points = set()
            for i in (start, start+1):
                indices = struct.unpack_from("<3H", data, p(obj+8)+6*i)
                tri = [struct.unpack_from("<3f", data, p(mesh)+12*j) for j in indices]
                a, b, c = tri
                nx = (b[1]-a[1])*(c[2]-a[2]) - (c[1]-a[1])*(b[2]-a[2])
                require(nx*(2*side-1) > 0, "wall winding")
                points.update(tri)
            require(len(points) == 4 and all(round(v[0], 3) == x for v in points) and
                    {round(v[2], 3) for v in points} == {floor[side], ceiling[side]} and
                    len({(v[1] < center_y, round(v[2], 3)) for v in points}) == 4,
                    "missing shaft wall")
    print("Bast_22 mesh 0x388f0 groups 5/6: facing walls x=151.650 / 153.503")


def fixed(data):
    h = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    for spec in ((61, 504, 0), (62, 268, 11), (64, 292, 11)):
        h.field(*spec)
    reflex = h.ptr(h.model+4)
    r10 = h.ptr(h.ptr(h.ptr(reflex)+9*12))
    check(data, h.macro(48), (1, 0, 0), (2, 11, 61), (1, 0, 8))
    check(data, h.macro(48)+14*8, (2, 4, 71), (3, 28, h.target(12)),
          (3, 28, h.word(reflex)+9*12), (0, 8, 0))
    check(data, r10+3*8, (1, 0, 1), (2, 11, 61), (1, 0, 8))
    check(data, r10+59*8, (1, 2, 11), (2, 11, 63), (2, 2, 17), (3, 11, 65), (3, 11, 64),
          (1, 2, 11), (2, 11, 66), (2, 3, 149), (3, 11, 63), (3, 11, 62))
    # All three between-wall states use the same fresh jump action.
    calls = [(h.rule(i)+8*k, 1) for i, k in ((12, 25), (13, 17), (14, 17))]
    jump = h.macro(25, (h.macro(46, *calls), 1))
    check(data, jump, (1, 0, 0), (2, 1, 45), (3, 14, JUMP-8), (1, 0, 8))
    require(h.ptr(jump+16) == 0x6afd6a, "Fix jump action")
    print("Fix DSG61/62/64, M48 -> I12/R10, I12-14 -> M46 -> M25 JustPressed")


def verify(base, header=None):
    if header is None:
        header = Path(__file__).with_name("oso_pickups.h").read_text()
    shapes = signatures(header)
    for site in SITES:
        path = f"{site[0]}/{site[0]}.sna"
        controller(read_level(base, path, {**KNOWN, **LEARN}), site, shapes)
    fixed(read_level(base, "Fix.sna"))


if __name__ == "__main__":
    verify(levels())
