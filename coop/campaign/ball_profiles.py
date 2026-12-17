"""Verify local retail Ball and Fix read-only, including all eight MIC destinations."""
import ast
from pathlib import Path
import re
import struct
import sys

if __name__ == "__main__":
    sys.path.insert(0, str(next(p for p in Path(__file__).resolve().parents
                                if (p / "qa/direct_teleport_profiles.py").is_file())))
from qa.direct_teleport_profiles import actor, cage_readers, fixed, levels, nodes, read_level, require


NAME = "Ball/Ball.sna"
DIGEST = "5a4e3e66241c4c129af2f7091e91a0fdb754bed9db8599a225d233fe6f60326c"
BRANCHES = (
    (0x297a3, 30, 965, "ski_60"), (0x2985b, 145, 1005, "mapmonde"),
    (0x298df, 12, 1000, "learn_40"), (0x29963, 125, 999, "mine_10"),
    (0x299e3, 225, 1001, "ile_10"), (0x29a63, 235, 1003, "boat02"),
    (0x29ae3, 240, 1004, "astro_10"), (0x29b67, 185, 1013, "astro_00"),
)


def specs():
    text = Path(__file__).with_name("oso_ball_exit.h").read_text(encoding="ascii")

    def values(name):
        body = re.search(r"oso_ball_" + name + r"(?:\[\])?=\{([^;]+)\};", text)
        require(body, f"Missing Ball profile: {name}")
        return ast.literal_eval("[" + body[1].replace("{", "(").replace("}", ")") + "]")

    require(values("profile") == ["Ball", "MIC_FinDeMap", "ile_10", 16, 10, 15, 6, 12, 225, 5]
            and values("selectors") == [row[1] for row in BRANCHES], "Wrong Ball profile")
    tables = [values(k) for k in ("init", "range", "save", "select")]
    require(list(map(len, tables)) == [23, 37, 7, 14], "Truncated Ball match")
    return tables


def check(data, wrapper):
    init, approach, save, select = specs()
    word, ptr = cage_readers(data)
    mind = actor(data, ptr, 0x1e0d, 16, 10, 15, "MIC_FinDeMap")
    require(mind == 0x2959f and not word(mind+8) and
            all(not word(0x1e0d+i) & 0x10000 for i in (36, 44)), "Wrong controller or NoAI")
    mem = ptr(mind+12)
    model = ptr(ptr(mem))
    fields = ptr(model+4)
    layout = [(0, 9), (4, 7), (14, 2), (13, 2), (12, 2), (8, 7)]
    require(word(model+8) == 15 and data[model+12] == 6 and
            all(struct.unpack_from("<3I", data, fields+16*i) == (at, kind, 0)
                for i, (at, kind) in enumerate(layout)), "Wrong Ball DSG")
    require([ptr(mem+off) for off in (4, 8)] == [0x29e83, 0x2966b] and
            all(struct.unpack_from("<IffBBB", data, ptr(mem+off)) ==
                (wrapper, 6, 0, 1, 12, 225) for off in (4, 8)), "Wrong d0, radius or exit")
    script = ptr(ptr(mind))
    table = ptr(script)
    require(table == 0x29693 and word(script+4) == 3 and ptr(script+8) == table and
            [data[table+12*i+8] for i in range(3)] == [1, 8, 1] and
            not any(word(table+12*i+4) for i in range(3)), "Wrong MIC table")
    require(ptr(ptr(table)) == 0x296c3 and ptr(ptr(table+24)) == 0x29bf3, "Wrong I1/I3")
    nodes(data, 0x296c3, init, table)
    nodes(data, 0x29bf3, approach, table)
    nodes(data, 0x297a3, save, table)
    for i, (at, selector, key, destination) in enumerate(BRANCHES):
        require(ptr(ptr(table+12)+4*i) == at, f"Wrong I2 r{i+1} offset")
        start = at if i else at+56
        expected = [(0,1,0),(1,2,4),(11,3,2),(12,3,selector),(0,1,8),
                    (4,2,351),(2,3,12),(23,4,-3),(11,4,42),(12,3,key),(12,3,1),
                    (4,2,86),(20,3,-5),(8,0,0)]
        profile = type("Branch", (), dict(destination=destination, selector=selector))
        nodes(data, start, expected, table, profile)
        if i == 4:
            require(start+88 == 0x29a3b, "Wrong Ile_10 request")
            nodes(data, start, select, table, profile)


def verify(base):
    fix = read_level(base, "Fix.sna")
    fixed(fix)
    word, _ = cage_readers(fix)
    # DSG Perso is a wrapper, unlike the +8-biased engine-object PersoRef.
    wrapper = word(0x2e4+12)
    require(wrapper == 0x21515a0, "Wrong fixed Ray wrapper")
    check(read_level(base, NAME, {NAME: DIGEST}), wrapper)


if __name__ == "__main__":
    verify(levels())
    print("Verified Ball #16 I1 -> I3 d0 < 6 -> I2 HP, 12/1, r5 225 -> 1001 -> ile_10")
