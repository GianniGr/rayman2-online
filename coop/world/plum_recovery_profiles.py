"""Read-only PC loss/reset audit: python -B -m world.plum_recovery_profiles."""
from pathlib import Path
import re
import struct

from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels
from world.plum_key_profiles import PAIRS, Script, fixed, pair


def cancel(data):
    hero = fixed(data)
    h = Script(data, (0x2e4, 1, 0, 0, "Rayman"))
    # fixed() checks the R13/I10 calls, bit, vector and d59 clear. Also
    # verify the guard and remaining Ultra (SPO hidden flag, not custom bit).
    h.check(0x6c7d6d, 0, (1, 0, 0), (2, 1, 49), (3, 11, 59), (1, 0, 8))
    h.check(0x6c7d6d, 18, (2, 2, 24), (3, 11, 59), (3, 4, 312),
            (4, 12, 1), (4, 12, 0))
    return hero


def schema():
    source = Path(__file__).with_name("oso_plum_recovery.h").read_text(encoding="utf-8")
    rows = source.split("oso_plum_recovery_fields[29][2]={", 1)[-1].split("};", 1)[0]
    fields = re.findall(r"\{(\d+),(\d+)\}", rows)
    require(len(fields) == 29, "Expected 29 recovery fields")
    return [(int(offset), int(kind), 0, 2 if i in (4, 22) else 4)
            for i, (offset, kind) in enumerate(fields)]


def reset(b, std, fields, private):
    p, w, data = b.ptr, b.word, b.data

    def check(ok, reason):
        require(ok, f"Plum_10 #{b.uid}: {reason}")

    so = p(std+12)
    obj = p(so+4)
    # StdGame: out-of-zone policy 5, dead/taken policy 2. These are
    # object policies, distinct from object-tree init reason 4.
    check((w(std+16), w(std+20), w(std+36), w(std+44), data[std+50]) == (5, 2, 0, 0, 2),
          "reset policy / saved flags")
    check([i for i in range(14) if w(obj+4*i)] == [0, 1, 2, 3, 5, 8],
          "unexpected mini-structures")
    anim, dyn, sector = p(obj), p(obj+8), p(obj+32)
    check(w(so) == 2 and not w(so+48) and p(so+32) == anim+24 and p(so+36) == p(anim+112)
          and w(anim) == 0x7e7a844 and w(anim+20) and w(dyn) and w(dyn+4)
          and w(sector) and p(p(sector+4)) == so, "native object handles")
    mem = p(b.mind+12)
    check(p(mem) == b.brain+8, "wrong DSG model")
    info = p(p(p(mem))+4)
    check([struct.unpack_from("<4I", data, info+16*i) for i in range(29)] == fields,
          "DSG layout / save / init type")
    for buf in (p(mem+4), p(mem+8)):
        check(data[buf+8:buf+20] == bytes(12) and data[buf+52:buf+54] == b"\0\x0a"
              and not w(buf+116) and not data[buf+148] and not data[buf+153]
              and data[buf+157] == 1, "d4, list, d22, d26, d7 or d0")
    handles = [so, obj, anim, dyn, sector, p(sector+4), p(obj+20), b.mind, mem, p(mem+4), p(mem+8)]
    for offset, start in ((0, 0), (4, 2)):
        ai, model = p(b.mind+4+offset), p(b.brain+offset)
        actions = p(ai+16)
        check(p(ai+20) == p(model)+start*12 == p(ai+8) and p(model+8) == p(model)
              and data[model+12] == 3 and data[actions+4:actions+6] == b"\3\0",
              "instance init differs or action capacity changed")
        handles.extend((ai, actions, p(actions)))
    check(len(set(handles)) == len(handles) and private.isdisjoint(handles), "aliased reset storage")
    private.update(handles)

    it, rt = b.table(0, 5, 0x1a782b), b.table(4, 3, 0x1a85db, 3)
    intel, reflex = w(p(b.brain)), w(p(b.brain+4))
    check(data[rt+24:rt+36] == bytes(12), "R3 must be empty")
    start = b.rule(it, 1, 0x1a7873)
    b.check(start, 0, (1, 2, 11), (2, 11, 6), (2, 12, 1), (1, 4, 174), (2, 12, 4),
            (2, 12, 1), (1, 39, b.macro(7, 2, 0x1a8c5f)), (1, 4, 174), (2, 12, 2),
            (2, 12, 1), (1, 4, 336), (2, 12, 0), (1, 0, 0), (2, 1, 1), (3, 11, 0),
            (3, 1, 2), (4, 1, 103), (5, 11, 4), (1, 0, 8), (2, 0, 1), (3, 11, 26),
            (2, 0, 8), (3, 0, 1), (4, 1, 103), (5, 11, 4), (3, 0, 8),
            (4, 4, 200), (5, 0, 11), (5, 11, 4))
    b.check(start, 38, (4, 0, 0), (5, 1, 49), (6, 11, 22), (4, 0, 8),
            (5, 39, b.macro(7, 3, 0x1a8d0b)), (4, 0, 9))
    b.check(start, 50, (5, 4, 174), (6, 12, 8), (6, 12, 1), (5, 2, 11), (6, 11, 6),
            (6, 12, 0), (5, 4, 71), (6, 28, intel+48), (6, 28, reflex), (3, 0, 9),
            (4, 2, 11), (5, 11, 4), (5, 9, 0), (2, 4, 174), (3, 12, 8), (3, 12, 1),
            (2, 4, 72), (3, 24, 0x7e7a844), (2, 4, 71), (3, 28, intel+24),
            (3, 28, reflex), (1, 0, 9))
    b.check(start, 79, (2, 4, 71), (3, 28, intel+12), (3, 28, reflex+24), (0, 8, 0))
    b.check(b.rule(rt, 1, 0x1a860b), 4, (2, 2, 11), (3, 11, 7), (3, 12, 1))
    release = b.rule(rt, 2, 0x1a86e7)
    b.check(release, 4, (2, 0, 0), (3, 1, 66), (2, 0, 8), (3, 4, 66))
    b.check(release, 99, (2, 2, 11), (3, 11, 7), (3, 12, 0))
    b.check(release, 129, (3, 2, 11), (4, 11, 4), (4, 2, 16), (5, 2, 12),
            (6, 23, 0x1a22d0), (6, 9, 0), (5, 16, 0), (6, 13, 0), (6, 13, 0),
            (6, 13, 0x3f800000))
    b.check(release, 145, (0, 8, 0))


def verify(base=None):
    base = levels() if base is None else Path(base)
    hero = cancel(read_level(base, "Fix.sna"))
    data = image(base, "Plum_10")
    fields, private = schema(), set()
    for ball, socket, colour in PAIRS:
        pair(data, hero, ball, socket, colour)
        reset(Script(data, ball), ball[0], fields, private)
    return [ball[1] for ball, _, _ in PAIRS]


if __name__ == "__main__":
    for uid in verify():
        print(f"PASS static Plum_10 #{uid}: M51, R1/R2, init I1/R3, preserved d4/d22")
