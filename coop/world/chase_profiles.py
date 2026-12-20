"""Verify the installed PC Bayou rules; --fixture uses x86 MSVC and base.tar."""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import tempfile

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, matches, read_level, require
from qa.mask_profiles import levels
from world.collapse_profiles import native
from world.lum_inventory import actors, Script
from world.whale_profiles import rule


MAPS = {
    10: "4a061ff7526a060821fe5d19e6e9b8fbc136e672ba2270664eb79b78e1f50bed",
    22: "3772ee8e213c9805c138285f08c618132b5e5fe948be7e00a43bd9bdea28c622",
}
HERE = Path(__file__).parent
RAY = 0x21515a0


def verify():
    base = levels()
    fix = read_level(base, "Fix.sna")
    w, p = cage_readers(fix)
    require(w(0x2e4+12) == RAY and w(p(0x2e4+12)+4) == 0x1a22d0, "Fix Ray")
    header = (HERE/"oso_chase.h").read_text()
    sites = {(int(level), int(uid)): (int(family), int(model), int(n), name)
             for level, uid, family, model, n, name in re.findall(
                 r'\{(\d+),(\d+),(\d+),(\d+),(\d+),"(\w+)"\}', header)}
    require(len(sites) == 16, "Chase allowlist")
    signatures = set()
    trees = {}
    for level, digest in MAPS.items():
        path = f"Chase_{level}/Chase_{level}.sna"
        data = read_level(base, path, {path: digest})
        w, p = cage_readers(data)
        roster, labels = actors(data)
        by_id = {a.uid: a for a in roster}
        print(path, digest)

        def link(uid):
            return w(by_id[uid].std+12)

        def load(uid):
            a = by_id[uid]
            obj = p(p(a.std+12)+4)
            s = Script(data, a, obj)
            mind = p(p(obj+12))
            mem = p(mind+12)
            require(w(p(a.std+12)) == 2 and not data[a.std+41] & 16 and
                    p(p(mem)) == p(s.model+8) and p(p(mind+4)) == s.model, f"#{uid} fixed mind")
            # The code-check array scratch is not a copy of the reset image.
            # #31 and #63 on the second map have only the +8 instance buffer.
            s.buf = p(mem+8)
            s.live = p(mem+4) if w(mem+4) else None
            return s

        def field(s, i, offset, kind, expected):
            require(s.fields[i] == (offset, kind, 0), f"d{i} layout")
            for b in (s.buf, s.live):
                if b is not None:
                    actual = data[b+offset] if kind in (0, 2) else w(b+offset)
                    require(actual == expected, f"d{i} at {b:#x}: {actual:#x} != {expected:#x}")

        def tree(s, i, r=1):
            root = s.rule(i, r)
            require(not w(s.table+12*(i-1)+4), "Scheduled rule")
            raw, signature = rule(data, root)
            signatures.add(signature)
            trees[level, uid, i, r] = raw
            return root

        for (part, uid), (family, model, count, name) in sites.items():
            if level != part:
                continue
            a = by_id[uid]
            s = load(uid)
            require((a.family, a.model, a.name, w(p(s.model)+4)) == (family, model, name, count),
                    f"#{uid} identity")
            note = ""
            if uid in (131, 98, 99, 86):
                timed = uid == 86
                require(s.size == 22 and len(s.fields) == 7, "switch schema")
                for args in [(0, 0, 5, 4), (1, 4, 5, 11000 if timed else 0), (2, 21, 0, 1),
                             (3, 8, 7, 0x41700000 if timed else 0x40400000),
                             (4, 12, 9, link(22) if uid == 98 else 0),
                             (5, 16, 9, link(31) if timed else link(63) if uid == 99 else 0),
                             (6, 20, 0, 0)]:
                    field(s, *args)
                guard = tree(s, 5)
                matches(data, guard, (0, 0), (1, 1), (1, 2), (1, 49), (11, 4),
                        (2, 24), (11, 4), (1, 75), (12, 28))
                hit = tree(s, 2)
                matches(data, hit+7*8, (1, 66), (1, 2), (1, 75), (12, 12))
                matches(data, hit+50*8, (2, 11), (11, 6), (12, 1))
                require(tree(s, 1, 2) and p(hit+44*8) == s.table+36, "I4 edge")
                note = f"I5 {guard:#x}, I2 {hit:#x}, d6 latch"
                if timed:
                    near = tree(s, 6)
                    matches(data, near, (0, 0), (1, 6), (3, 3), (0, 12), (11, 3))
                    hit = tree(s, 6, 2)
                    require(p(hit+44*8) == s.table+36, "timed I4 edge")
                    wait = tree(s, 4)
                    matches(data, wait+16, (5, 0), (2, 1), (11, 1), (12, 3000))
                    matches(data, wait+80, (5, 0), (12, 3000))
                    matches(data, wait+112, (4, 174), (12, 28), (12, 0))
                    matches(data, wait+168, (2, 24), (11, 5), (4, 174), (12, 28), (12, 0))
                    matches(data, tree(s, 4, 3)+12*8, (4, 69))
                    require(p(s.rule(4, 3)+13*8) == s.table+12, "rearm I2")
                    note = f"I6 {near:#x} <15 / {hit:#x}, I4 {wait:#x} 8000+3000 -> I2"
            elif uid in (26, 32):
                button = 98 if uid == 26 else 99
                field(s, 0, 0, 9, link(button))
                matches(data, tree(s, 1), (5, 0), (12, 200))
                matches(data, tree(s, 5), (0, 0), (2, 24), (11, 0), (1, 75), (12, 28))
                matches(data, tree(s, 4), (0, 0), (1, 2), (2, 24), (11, 0), (1, 75), (12, 28))
                for i, dest in [(1, 5), (5, 2), (2, 4), (4, 3), (3, 5)]:
                    start = tree(s, i)
                    require(p(start+len(trees[level, uid, i, 1])-16) == s.table+12*(dest-1),
                            "bridge transition")
                matches(data, s.rule(2), (0, 0), (1, 6), (11, 1), (13, 0x42080000))
                matches(data, s.rule(2)+22*8, (0, 0), (1, 6), (11, 2), (13, 0x42080000))
                note = f"d0=#{button}, I5/I4 -> I2/I3"
            elif uid == 87:
                for args in [(0, 0, 9, RAY), (1, 4, 5, 1), (2, 40, 0, 1),
                             (3, 8, 5, 1), (6, 20, 9, link(86))]:
                    field(s, *args)
                for r in (1, 2, 3):
                    root = tree(s, 3, r)
                matches(data, root, (0, 0), (1, 24), (0, 11), (11, 0), (17, 1))
                note = f"d6=#86, I3r3 {root:#x} d0=Ray"
            elif uid == 103:
                field(s, 0, 0, 9, link(131))
                field(s, 2, 8, 5, 2000)
                matches(data, tree(s, 1)+72, (0, 3), (2, 24), (11, 0), (1, 75), (12, 28))
                require(tree(s, 2) and s.rule(6) == 0x10ad57 and s.rule(3) == 0x10a92b, "P116")
                note = "d0=#131; I6/I3 P116"
            elif uid in (111, 112):
                field(s, 0, 0, 2, 1)
                tree(s, 1)
                matches(data, tree(s, 2), (0, 0), (2, 24), (0, 12), (1, 104), (0, 11))
                note = "I2 support, d0=1"
            elif level == 10:
                field(s, 2, 8, 5, 2)
                matches(data, tree(s, 3)+17*8, (2, 11), (2, 12), (23, 0x1a22d8), (11, 15), (11, 8))
                if uid == 33:
                    field(s, 0, 0, 5, 4)
                    field(s, 14, 92, 5, 20)
                    field(s, 15, 170, 0, 0)
                    kill = tree(s, 5)
                    matches(data, kill+13*8, (4, 139), (0, 11))
                    require(rule(data, kill)[1] == (16, 0x32bb5093), "I5 reset")
                note = "I3r1 MAIN support OR bit 28; Ray.d15"
            elif uid == 31:
                field(s, 4, 60, 9, RAY)
                tree(s, 2)
                note = "d4=Ray; independent I2r2 bit 28"
            print(f"  #{uid} {family}/{model} {labels[model]} {s.table:#x} {note}")
        if level == 10:
            for uid, amount in [(141, 10), (143, 7)]:
                s = load(uid)
                field(s, 6, 1032, 9, link(uid+1))
                field(s, 7, 1036, 5, amount)
                matches(data, s.rule(2), (0, 0), (1, 4), (11, 2), (11, 4))
                matches(data, s.rule(2)+18*8, (2, 11), (2, 12), (23, 0x1b5ad8), (11, 63), (12, 1))
                a = load(uid+1)
                field(a, 1, 4, 9, link(33) if uid == 143 else 0)
                if uid == 143:
                    signatures.add(rule(data, s.rule(1))[1])
                    macro = p(s.model+12)
                    require(w(macro+4) == 1, "CodeActif macro count")
                    grant = p(p(p(macro)))
                    require(p(grant+3*8) == a.model and p(s.rule(2)+8*8) == a.model, "Action cast")
                    signatures.add(rule(data, grant)[1])
                    for script, phase in ((s, 2), (a, 1)):
                        for index in (1, 2):
                            signatures.add(rule(data, script.rule(phase, index))[1])
                    field(a, 2, 8, 5, 16)
                    field(a, 3, 39, 0, 0)
                else:
                    field(a, 8, 36, 0, 1)
                    require(w(a.buf+32) == 0x7a766a8, "Ponton environment reference")
                print(f"  #{uid} -> #{uid+1} CodeActif {s.rule(2):#x} / Action {a.rule(1):#x}")
    with tarfile.open(ROOT/"base.tar") as archive:
        text = archive.extractfile("Rayman2.exe/include/GAM/Specif/RumbleSites.h").read().decode("latin1")
    patch = re.findall(r"\{ GAM_C_ucRumble(\w+), (\d+), (\d+), 0x(\w+)", text)[369:371]
    require('{ "OLD_ponton", GAM_C_ucRumbleIntel, 1, 0, 0, 60, 6, 6, 369, 2 }' in text and
            patch == [("Value", "2", "4", "00000046"), ("ReflexComport", "3", "28", "00000001")],
            "ponton rumble insertion")
    raw = trees[10, 111, 2, 1]
    loaded = raw[:48]+struct.pack("<IHBBIHBB", 70, 0, 2, 4, 0, 0, 3, 28)+raw[48:]
    trees[10, 112, 2, 1] = loaded
    signatures.add(rule(loaded, 0)[1])
    expected = {(int(n), int(h, 16)) for n, h in re.findall(r",(\d+),0x(\w{8})u\)", header)}
    require(len(expected) >= 12 and expected <= signatures, f"runtime signatures {expected-signatures}")
    print("Fix + two retail images, 16 sites, 4 code controllers and rumble verified", flush=True)
    return trees


def test(trees):
    # Share P116's mock world and extracted native interpreter, not a second
    # implementation of the rider/identity or Wait policy.
    def function(path, name):
        source = (HERE/path).read_text()
        block, = re.findall(r"^static [\w *]+\b"+name+r"\([^;{]*\)\s*\{.*?^\}", source, re.M | re.S)
        return block

    fixture = (HERE/"test_collapse.c").read_text()
    preamble = fixture.split("static Node *fn_p_stEvalOperator(SO *a,")[0]
    preamble = preamble[:preamble.index("static const struct { int mode")] + preamble[
        preamble.index("static AI_tdstComport actions["):]
    preamble = preamble.replace("unsigned ucNbRules;", "unsigned ucNbRules; void *p_stSchedule;")
    preamble = preamble.replace("SO *g_hMainActor;", "SO *g_hMainActor,*g_hNextMainActor; int xDemoMode;")
    preamble = preamble.replace("assert(a==&pad && arg->eType==12);", """assert(a==&pad);
    if (arg->eType==2) {
        assert(arg->uParam.lValue==1 && arg[1].eType==11 && arg[2].eType==12);
        ++waitStarts;
        deadline=pad.d[arg[1].uParam.lValue]-arg[2].uParam.lValue;
        return arg+3;
    }""")
    preamble += function("test_collapse.c", "setup")
    preamble += "\n"+function("oso_mushroom.h", "oso_mushroom_live")
    preamble += "\n"+function("oso_pickups.h", "oso_barrel_rule")
    preamble += "\n"+function("oso_whale.h", "oso_whale_tree")
    preamble += "\n"+function("oso_whale.h", "oso_whale_root")
    source = "\n".join(native())
    anchor = "    if (oso_collapse_running) {"
    require(source.count(anchor) == 1, "P116 dispatcher")
    source = source.replace(anchor, """    extern void *oso_chase_running;
    extern Node *oso_chase_node(SO *,Node *,Value *);
    if (p_SuperObjPerso==oso_chase_running && oso_chase_running) {
        Node *next=oso_chase_node(p_SuperObjPerso,p_stTree,p_stValue);
        if (next) return next;
    }
""" + anchor)
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        (root/"chase_mock.inc").write_text(preamble)
        (root/"collapse_native.inc").write_text(source)
        with (root/"chase_retail.inc").open("w") as out:
            for key, raw in trees.items():
                print("{"+",".join(map(str, key))+",{", file=out)
                for arg, _, d, kind in struct.iter_unpack("<IHBB", raw):
                    print(f"{{{{{arg}u}},0,{d},{kind}}},", file=out)
                print("}},", file=out)
        subprocess.run(["cl", "/nologo", "/TC", "/W3", "/we4013", "/std:c11",
                        "/I"+work, "/I"+str(HERE), str(HERE/"test_chase.c")], check=True, cwd=work)
        subprocess.run([str(root/"test_chase.exe")], cwd=work, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", action="store_true")
    args = parser.parse_args()
    trees = verify()
    if args.fixture:
        test(trees)
