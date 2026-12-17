"""Offline installed selectors + isolated x86 C callbacks. No game link or launch."""
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from campaign.ski_movie_fixture import fixture
from campaign.ski_rescue_fixture import part
from qa.first_cage import cage_readers
from world.lum_inventory import actors, images, levels, Script

HERE = Path(__file__).resolve().parent
HASHES = {
    "Fix": "0a1a9a86d20cb69f978e7c897a511cdb77c2c948149669e5a34ec1c74da21147",
    "Helic_10": "a98b2cf52c1bf93cae09306b70b8bb26a05b5bec1b4bdc603a990cad6e3e689d",
    "Batam_20": "0f402ea9de942e7fc60a05875393f103688dbcf12bba75bba29e0f97e056d887",
}


def check(s, behavior, rule, index, *expected):
    at = s.rule(behavior, rule) + 8*index
    for kind, value in expected:
        word, _, depth, tag = struct.unpack_from("<IHBB", s.data, at)
        assert depth and (tag, word) == (kind, value), (hex(at), tag, word, kind, value)
        at += 8


def array(s, index, offset, kind, count):
    assert s.fields[index][:2] == (offset, 18 if kind == 9 else 23)
    assert struct.unpack_from("<II", s.data, s.buf+offset) == (kind, count)
    return struct.unpack_from("<%dI" % count, s.data, s.buf+offset+8)


def installed():
    cases = {}
    for name, data, digest in images(levels()):
        if name not in HASHES:
            continue
        assert digest == HASHES[name]
        if name == "Fix":
            ptr = cage_readers(data)[1]

            def value(idx, fix=data):
                start = ptr(0x7514c8+4*(idx-20000) if idx >= 20000 else 0x74a8b8+4*idx)
                return fix[start:fix.index(0, start)]

            def events(idx):
                return list(map(int, re.findall(rb"/e(\d+):", value(idx).lower())))

            assert value(20571) == b"Boat01"
            continue
        bat = name == "Batam_20"
        by_id = {a.uid: a for a in actors(data)[0]}
        cid, sid, oid = (14, 18, 15) if bat else (111, 115, 112)
        c, s = (Script(data, by_id[i]) for i in (cid, sid))
        a = by_id[oid]
        other = Script(data, a, c.p(c.p(a.std+12)+4))
        assert (by_id[cid].name, by_id[sid].name, a.name) == (
            "SDZ_THX", "SDZ_BlaBla", "SDZ_SpecialFX" if bat else "SDZ_RayDum")
        hero = 0x21515a0
        refs = {i: c.w(v.std+12) for i, v in by_id.items()}
        assert c.w(c.buf+(352 if bat else 92)) == refs[cid]
        assert c.w(c.buf+(356 if bat else 96)) == hero
        assert c.w(c.buf+(364 if bat else 104)) == refs[sid]
        assert c.w(c.buf+(536 if bat else 2384)) == (1108 if bat else 1125)
        assert array(c, 0, 0, 9, 20)[int(bat)] == refs[16 if bat else 113]
        assert c.fields[30 if bat else 65][:2] == (568 if bat else 2444, 9)
        assert s.rule(3) == (0x5c36b if bat else 0x10d623)
        check(s, 3, 1, 37, (1, 44), (14, 0x199224))
        check(s, 3, 2, 126, (4, 174), (12, 29), (12, 1))
        check(s, 3, 2, 135, (2, 11), (11, 9), (12, 1))
        for i in (11, 25):
            check(s, 3, 1, i, (3, 158))
        check(c, 4, 2, 0, (0, 1), (3, 248), (2, 12), (23, 0x1b5ad8), (11, 42), (12, 1188))
        check(c, 4, 3, 587 if bat else 1069, (4, 174), (12, 29), (12, 0),
              (2, 11), (11, 43 if bat else 91), (12, 0))
        if bat:
            assert array(c, 0, 0, 9, 20)[6] == refs[15] and not c.w(c.buf+360)
            assert c.w(c.buf+540) == 20571
            assert not data[c.buf+1547] and not data[c.buf+1532]
            check(c, 5, 1, 2, (2, 24), (11, 5), (1, 75), (12, 28), (1, 2), (1, 124))
            for i in (9, 71):
                check(c, 4, 2, i, (1, 45), (14, 0x19920c), (1, 48), (11, 44), (12, 500))
            check(c, 4, 2, 17, (11, 10), (3, 248), (2, 12), (23, 0x1b5ad8), (11, 42), (11, 18))
            check(c, 4, 2, 65, (0, 9), (0, 1), (11, 49))
            for b, r, i in ((4, 3, 259), (6, 2, 256)):
                check(c, b, r, i-3, (4, 343), (11, 20), (11, 21), (4, 86), (11, 19))
            check(other, 2, 2, 14, (3, 46), (0, 11))
            check(other, 2, 2, 50, (11, 3), (12, 99), (0, 8), (4, 351), (2, 12),
                  (23, 0x1b5ad8), (11, 42), (12, 1108), (12, 1))
            check(other, 2, 2, 63, (4, 86))
            at = other.p(other.rule(2, 2)+64*8)
            assert data[at:at+7] == b"boat01\0"
            plans, skip = array(c, 13, 368, 14, 30)[:18], array(c, 17, 508, 14, 5)[0]
            assert plans == tuple(range(20299, 20317)) and skip == 20317
            assert events(20316)[-4:] == [109, 1307, 1499, 104] and events(skip) == [109, 104]
            captions = tuple(range(215, 232))
        else:
            assert c.w(c.buf+100) == refs[112] and data[c.buf+4144] == 1 and not data[c.buf+4112]
            check(c, 6, 1, 1, (2, 24), (11, 2), (1, 75), (12, 28))
            check(c, 4, 2, 8, (1, 45), (14, 0x19920c))
            check(c, 4, 2, 13, (3, 248), (2, 12), (23, 0x1b5ad8), (11, 42), (11, 49), (11, 11))
            check(c, 4, 2, 100, (0, 9), (0, 1), (11, 119), (0, 8), (0, 0), (1, 0),
                  (1, 45), (14, 0x19920c), (1, 48), (11, 93), (12, 1000))
            for b, r, i in ((4, 3, 219), (8, 2, 191)):
                check(c, b, r, i, (4, 67), (23, 0x1a22d8), (28, 0x2280c4c),
                      (4, 68), (23, 0x1a22d8), (28, 0x229023c))
            check(other, 2, 1, 2, (3, 46), (0, 11))
            for i in (167, 177):
                check(other, 2, 1, i, (4, 139), (0, 11))
            check(other, 2, 1, 142, (12, 75))
            check(other, 2, 1, 148, (4, 200), (23, 0x1a22d8), (3, 18), (11, 3))
            check(other, 2, 1, 173, (12, 99))
            plans, skip = array(c, 15, 120, 14, 40)[:16], array(c, 48, 2356, 14, 5)[0]
            assert plans == tuple(range(20282, 20298)) and skip == 20298
            assert events(20297)[-3:] == [99, 140, 104] and events(skip)[2] == 75
            captions = tuple(range(205, 215))
        assert array(s, 0, 0, 14, 40)[:len(captions)] == captions
        requests, waits, partner = [], [], None
        for i, plan in enumerate(plans):
            for event in events(plan):
                if 1300 < event < 1400:
                    partner = event-1301
                if event == 120:
                    requests.append(i)
                    waits.append(0)
                if event == 102:
                    assert partner == int(bat)
                    assert not waits[-1]
                    waits[-1] = i
        assert len(requests) == len(captions)
        assert [x for x in captions if events(x) == [5, 4, 1]] == [
            x for x, wait in zip(captions, waits) if wait]
        assert sum(bool(w) for w in waits) == (11 if bat else 5)
        cases[bat] = (requests, waits)
        print("PASS retail", name, "request", requests, "wait", waits, "skip", skip, flush=True)
    assert len(cases) == 2
    return "static const unsigned plans[2][2][17]="+str([list(cases[b]) for b in (False, True)]).replace(
        "[", "{").replace("]", "}")+";\n"


def main():
    plans = installed()
    types = fixture().replace("a[51]", "a[116]").replace("void *p_stEngObjValue,", "char *szString; void *p_stEngObjValue,")
    types = types.replace("} g_stEngineStructure=", "    const char *szNextLevelName;\n} g_stEngineStructure=")
    types = types.replace("return !strcmp(x,y);", "return !_stricmp(x,y);")
    types += part("oso_mine_movie.h", "static HIE_tdstSuperObject *oso_mine_movie_find(", "static AI_tdstMind *oso_mine_movie_mind(")
    types += part("oso_clark_movie.h", "typedef struct {", "typedef struct {\n    const char *level;")
    types += part("oso_clark_movie.h", "static HIE_tdstSuperObject *oso_clark_find(", "static int oso_clark_bit(")
    types += part("oso_clark_movie.h", "static HIE_tdstSuperObject *oso_clark_ray(", "static int oso_clark_visit(")
    types += part("oso_clark_movie.h", "static AI_tdstNodeInterpret *oso_clark_nodes(", "static float oso_clark_nearest_wp(")
    types += part("../actors/oso_ski_ride.h", "static int oso_ski_fixed(", "static int oso_ski_bound(")
    votes = part("oso_campaign.h", "static unsigned long oso_last_campaign_tick;", "static void oso_campaign_wipe(")
    votes += part("oso_campaign.h", "static int oso_same_audience(", "/* Submap suffixes")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        (work/"opening_types.h").write_text(types+plans, encoding="utf-8")
        (work/"opening_votes.h").write_text(votes, encoding="utf-8")
        subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/WX", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                        "/I.", "/I"+str(Path(fixture.__code__.co_filename).resolve().parents[1]),
                        str(HERE/"test_opening_prompts.c")], cwd=work, check=True)
        subprocess.run([str(work/"test_opening_prompts.exe")], cwd=work, check=True)


if __name__ == "__main__":
    main()
