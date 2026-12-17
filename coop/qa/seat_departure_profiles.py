"""Read-only pinned PC Seat_10 chair audit: python -B -m qa.seat_departure_profiles."""
import ast
import re
import struct

from qa.direct_teleport_profiles import FIXED, PROFILES, actor, fixed, image, levels
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


def specs():
    header = (ROOT / "actors/oso_seat_departure.h").read_text(encoding="ascii")
    tables = re.findall(r"static const OsoDepartureNode oso_departure_(\w+)\[\]=\{([^;]+)\};", header)
    return {name: ast.literal_eval("[" + body.replace("{", "(").replace("}", ")") + "]")
            for name, body in tables}


def hero(data):
    fixed(data)
    word, ptr = cage_readers(data)
    mind = actor(data, ptr, 0x2e4, 1, 0, 0, "Rayman")
    intel, reflex = ptr(ptr(mind)), ptr(ptr(mind)+4)
    require((word(intel+4), word(reflex+4)) == (46, 16), "Unexpected Rayman tables")
    fields = ptr(ptr(ptr(ptr(mind+12)))+4)
    for i, offset, kind in ((8,28,5), (19,60,7), (26,88,7), (27,92,7), (28,96,7), (60,264,9)):
        require(struct.unpack_from("<3I", data, fields+16*i) == (offset,kind,0), f"Ray DSG{i}")

    def comport(table, index):
        return word(table)+12*(index-1)

    def at(behavior):
        return ptr(ptr(ptr(intel)+12*(behavior-1)))

    def pair(pos, i, r):
        require([(data[n+7], word(n)) for n in (pos,pos+8,pos+16)] ==
                [(4,71), (28,comport(intel,i)), (28,comport(reflex,r))],
                f"Expected Ray I{i}/R{r} at {pos:#x}")

    # I10 dispatches the chair's three different DSG8 writes. The initial
    # hold I11/R2 and the launch I4/R5 are not the riding I26/R12.
    for start, value, change, i, r in ((332,9,346,11,2), (349,10,363,26,12), (184,5,205,4,5)):
        pos = at(10) + 8*start
        require([(data[n+7],data[n+6],word(n)) for n in range(pos,pos+40,8)] ==
                [(0,1,0),(1,2,4),(11,3,8),(12,3,value),(0,1,8)], f"Ray I10 DSG8={value}")
        pair(at(10)+8*change, i, r)
    require(word(at(4)+39*8) == comport(intel,27) and data[at(4)+39*8+7] == 28,
            "Ray I4 -> I27")
    pair(at(27)+55*8, 3, 3)
    pair(at(41)+183*8, 2, 4)
    return comport(reflex,14), comport(intel,10)


def check(data, refs, tables):
    word, ptr = cage_readers(data)

    def script(std, uid, model, name, size, count, rules):
        mind = actor(data, ptr, std, uid, 13, model, name)
        mem = ptr(mind+12)
        layout = ptr(ptr(mem))
        require((word(layout+8), data[layout+12]) == (size, count), f"#{uid} DSG layout")
        sc = ptr(ptr(mind))
        table = ptr(sc)
        require(word(sc+4) == len(rules) and ptr(sc+8) == table and
                [data[table+12*i+8] for i in range(len(rules))] == rules, f"#{uid} intelligence")
        return mem, ptr(layout+4), table

    mem, fields, chair = script(0x3755,19,18,"VIM_YLT_SiegeRusse_I2",102,17,[2,8,1,1,1])
    sm, sf, support = script(0x4f15,20,19,"VIM_BNT_SupportDuSiege_I1",126,25,[1,4,0])
    for f, i, offset, kind in ((fields,3,101,0),(fields,8,24,9),(sf,7,125,0),(sf,23,124,0)):
        require(struct.unpack_from("<3I",data,f+16*i) == (offset,kind,0), f"DSG{i}")
    for slot in (4,8):
        buf = ptr(mem+slot)
        require(data[buf+101] == 0 and ptr(buf+24) == ptr(0x4f15+12) and
                data[ptr(sm+slot)+125] == 1, "Expected manual start and #20 support")
    require(all(word(0x4f15+offset) & (15 << 27) == 0 for offset in (36,44)), "Support already set")

    def rule(table, i, r, offset):
        pos = ptr(ptr(table+12*(i-1))+4*(r-1))
        require(pos == offset, f"Unexpected I{i}r{r} at {pos:#x}")
        return pos

    gate = rule(chair,1,2,0x101d5b)
    mount = rule(chair,4,1,0x102a47)
    stop = rule(chair,2,1,0x10217b)
    launch = rule(chair,3,1,0x1028bb)
    signal = rule(support,1,1,0x10395b)
    run = rule(support,2,1,0x103ba3)
    release = launch+46*8
    unlink = ptr(ptr(ptr(release)))
    require(unlink == 0x102c17 and gate+39*8 == 0x101e93, "Wrong release or collision site")
    bindings = [None, *(item[2] for item in FIXED), *refs, word(release)]
    spans = {
        "gate": (gate,33), "progress": (gate,88), "start": (gate,124),
        "mount": (mount,10), "go": (mount,39), "stop": (stop,0), "launch": (stop,17),
        "eject": (launch,5), "release": (launch,37), "unlink": (unlink,0),
        "signal": (signal,0), "run": (signal,63), "end": (run,106), "finish": (run,119),
    }
    require(spans.keys() == tables.keys(), "Missing or unexpected runtime spans")
    require([len(tables[k]) for k in spans] == [54,6,3,20,8,6,3,23,11,7,4,7,3,2],
            "Truncated departure profile")
    for key, (base, index) in spans.items():
        for j, (kind, depth, arg) in enumerate(tables[key]):
            n = base + (index+j)*8
            require((data[n+7], data[n+6]) == (kind,depth), f"{key}: wrong node at {n:#x}")
            if kind == 28 and arg > 0:
                ok = ptr(n) == (support if base in (signal,run) else chair) + 12*(arg-1)
            else:
                ok = word(n) == (bindings[-arg] if arg < 0 else arg)
            require(ok, f"{key}: wrong operand at {n:#x}")


def verify(base):
    check(image(base, PROFILES[0]), hero(read_level(base, "Fix.sna")), specs())


if __name__ == "__main__":
    verify(levels())
    print("Seat_10 #19 zone 1, #20 support, fixed Ray hold/ride/launch and release spans verified")
