"""Offline only: python -B -m unittest -v world.test_carmen (VS shell for /Zs)."""
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import unittest

from net.protocol import valid_world
from net.server import world_reference
from world.carmen_profiles import BEAMS, IDS, images, levels, verify
from world.lum_inventory import actors
from world.whale_profiles import rule


class Carmen(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.fix, cls.level = images(levels())
        cls.s = verify(cls.fix, cls.level)

    def test_links_are_superobjects(self):
        roster = {a.uid: a for a in actors(self.level)[0]}
        for uid, offset in [(58, 16), (49, 16), *((i, 20) for i in BEAMS)]:
            with self.subTest(uid=uid):
                # Replace a link in BOTH copies with the right actor's wrong handle.
                data = self.level.copy()
                s = self.s[uid]
                address = s.w(s.p(s.buf+offset)+4)
                self.assertNotEqual(s.w(s.buf+offset), address)
                obj = s.p(s.p(roster[uid].std+12)+4)
                mind = s.p(s.p(obj+12))
                for buf in (s.buf, s.p(s.p(mind+12)+8)):
                    struct.pack_into("<I", data, buf+offset, address)
                with self.assertRaisesRegex(ValueError, "DSG|end trigger"):
                    verify(self.fix, data)

    def test_rule_drift(self):
        for root, index in ((0xbfa27, 3), (0xbfaeb, 7), (0xbfaeb, 10), (0xbfaeb, 28),
                            (0x9f89b, 10), (0xa0e0b, 4), (0xa0ebf, 19), (0xa0f6b, 48),
                            (0x9eeeb, 5), (0x9ef4b, 9), (0xafd37, 5)):
            with self.subTest(root=hex(root), index=index):
                data = self.level.copy()
                data[root+index*8] ^= 1
                with self.assertRaises(ValueError):
                    verify(self.fix, data)

    def test_pose_relocation_is_not_in_hash(self):
        data = self.level.copy()
        data[0xa0ebf+8*14] ^= 8
        self.assertEqual(rule(data, 0xa0ebf)[1], rule(self.level, 0xa0ebf)[1])
        with self.assertRaisesRegex(ValueError, "Unexpected retail AI node"):
            verify(self.fix, data)

    def test_detail_and_reference(self):
        # Exercise only WORLD detail transport. No ledger, save, credit or receipt.
        def frame(tick, tags):
            rows = []
            for i, tag in zip(IDS, tags):
                label = {58: "interrupteur,OLD_interrupteu", 19: "baleine,CHR_Baleine_a_b"}.get(
                    i, "faisceau,SUN_Barriere_La")
                rows.append(f"{i},{label},{3 if tag==15 else 6},0,0,0,0,0,{tag}".encode())
            fields = [b"0", b"0", b"7", b"0", *rows]
            self.assertTrue(valid_world(fields))
            self.assertFalse(valid_world(fields[:-1]+[rows[-2]]))
            return f"WORLD {tick} ".encode()+b" ".join(fields)+b"\n"
        before = frame(3, [5, 5, 7, 7, 7, 7, 7])
        frame(4, [7, 12, 7, 7, 7, 7, 7])
        after = frame(4, [7, 13, 5, 7, 5, 7, 7])
        changed = world_reference(before, after).split()
        self.assertEqual(changed[0], b"WREF")
        self.assertEqual([i for i, row in zip(IDS, changed[7:]) if row != b"."], [58, 19, 20, 45])
        retired = frame(5, [7, 13, 15, 15, 15, 15, 15])
        self.assertEqual(world_reference(after, retired).split()[7:9], [b".", b"."])

    @unittest.skipUnless(shutil.which("cl"), "Open a VS developer shell for compile-time checks")
    def test_native_policy(self):
        # Evaluate the actual pure C helpers as C++ constant expressions. /Zs
        # emits neither objects nor executables. Supply the verified node words
        # in memory and stand-ins for the engine vector and reference types.
        header = Path(__file__).with_name("oso_carmen.h").read_text()
        air = Path(__file__).with_name("oso_air.h").read_text()
        ledger = Path(__file__).with_name("oso_credit_ledger.h").read_text().replace("static inline ", "static ")

        def function(source, name):
            match = re.search(r"^static \w+ "+name+r"\([^{}]+\)\n\{.*?^\}", source, re.M | re.S)
            self.assertIsNotNone(match)
            return match.group().replace("static ", "constexpr ", 1)

        raw = rule(self.level, self.s[45].rule(3, 3))[0]
        nodes = ",\n".join("{{%du,nullptr},123,%d,%d}" % (v, d, k)
                           for v, _, d, k in struct.iter_unpack("<IHBB", raw))
        code = r"""
using uint32_t=unsigned;
struct OsoEntity { int flags,interaction; };
struct MTH3D_tdstVector { float x; };
struct HIE_tdstSuperObject { MTH3D_tdstVector hGlobalMatrix; };
struct tdstEngineObject { int id; };
struct OsoAirKey {
    HIE_tdstSuperObject *hero; tdstEngineObject *object;
    unsigned long owner; unsigned long long lease; unsigned seat;
};
struct AI_tdstNodeInterpret {
    struct { unsigned lValue; tdstEngineObject *p_stEngObjValue; } uParam;
    int uwNodeToSkip,ucDepth,eType;
};
enum { GAM_C_Always=16,E_ti_DsgVarRef=11,E_ti_PersoRef=23 };
#define POS_fn_vGetTranslationVectorReadOnly(x) (x)
#define MTH3D_M_vSubVector(r,a,b) ((r)->x=(a).x-(b).x)
#define MTH3D_M_xSqrVector(v) ((v)->x*(v)->x)
"""
        code += "\n".join(re.findall(r"^enum \{ CAR_.*?;", header, re.M))
        code += "\n"+function(air, "oso_air_same")+"\n"
        for name in ("oso_lum_mask", "oso_lum_next_mask", "oso_owned_key", "oso_ownership_frame"):
            code += function(ledger, name)+"\n"
        for name in ("oso_carmen_nearest", "oso_carmen_project", "oso_carmen_sample"):
            code += function(header, name)+"\n"
        code += "constexpr AI_tdstNodeInterpret root[]={"+nodes+"};\n"
        code += r"""
constexpr bool players() {
    HIE_tdstSuperObject key{{0}}, p1{{100}}, p2{{25}}, p4{{-25}};
    tdstEngineObject body{2}, replacement{4};
    OsoAirKey a[4]={{&p1,&body,7,1,1},{&p2,&body,33,0x100000005ull,2},{},
                    {&p4,&replacement,22,9,4}};
    auto k=oso_carmen_nearest(&key,a);
    if (k.seat!=2 || !oso_air_same(k,a[1])) return false;
    a[1].lease=5;
    if (oso_air_same(k,a[1])) return false;
    a[1]=k; a[1].owner++;
    if (oso_air_same(k,a[1])) return false;
    a[1]=k; a[1].object=&replacement;
    if (oso_air_same(k,a[1])) return false;
    a[1]=k; a[1].hero=&p4;
    if (oso_air_same(k,a[1])) return false;
    a[1]=k; a[1].seat=3;
    if (oso_air_same(k,a[1])) return false;
    a[1]=k; p1.hGlobalMatrix.x=25;
    if (oso_carmen_nearest(&key,a).seat!=1) return false;
    a[0]={}; a[1]={};
    if (oso_carmen_nearest(&key,a).seat!=4) return false;
    a[3]={};
    return !oso_carmen_nearest(&key,a).seat;
}
constexpr bool contacts() {
    AI_tdstNodeInterpret copy[54]={};
    tdstEngineObject guest{4};
    oso_carmen_project(copy,root,&guest);
    for (int i=0;i<54;i++) {
        if (copy[i].uwNodeToSkip || root[i].uwNodeToSkip!=123 || copy[i].ucDepth!=root[i].ucDepth)
            return false;
        if (i==3 || i==11 || i==31 || i==37 || i==42 || i==48) {
            if (copy[i].eType!=23 || copy[i].uParam.p_stEngObjValue!=&guest) return false;
        } else if (copy[i].eType!=root[i].eType || copy[i].uParam.lValue!=root[i].uParam.lValue)
            return false;
    }
    return true;
}
constexpr bool snapshots() {
    uint32_t cells[45]={};
    cells[29]=(1u<<24)|(1u<<26);
    if (oso_owned_key(cells,954,1)) return false;
    cells[29]=1u<<25;
    if (!oso_owned_key(cells,954,1) || !oso_ownership_frame(4,9,9,1,0) ||
        oso_ownership_frame(4,9,10,1,0) || oso_ownership_frame(4,9,9,0,0) ||
        oso_ownership_frame(4,9,9,1,1)) return false;
    OsoEntity idle{6,5},on{6,7},alt{6,13},dormant{2,7},gone{3,15},bad{2,15},pool{22,5};
    OsoEntity pending{2,12};
    const OsoEntity *e[]={&on,&pending,&on,&dormant,&idle,&on,&idle};
    if (!oso_carmen_sample(e,0)) return false; // hit before #19 poll
    e[2]=&pending;
    if (oso_carmen_sample(e,1)) return false;
    e[2]=&on;
    e[1]=&alt;
    if (oso_carmen_sample(e,0) || !oso_carmen_sample(e,1)) return false;
    e[1]=&gone;
    if (!oso_carmen_sample(e,1) || oso_carmen_sample(e,0)) return false;
    e[0]=&idle; e[1]=&on; e[4]=&gone;
    if (oso_carmen_sample(e,1)) return false;
    for (int i=2;i<7;i++) e[i]=&gone; // replay without a button edge
    if (!oso_carmen_sample(e,1) || oso_carmen_sample(e,0)) return false;
    e[2]=&bad;
    if (oso_carmen_sample(e,1)) return false;
    e[2]=&gone; e[0]=&pool;
    if (oso_carmen_sample(e,1)) return false;
    e[0]=nullptr;
    return !oso_carmen_sample(e,1);
}
static_assert(players());
static_assert(contacts());
static_assert(snapshots());
"""
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"policy.cpp"
            path.write_text(code, encoding="ascii")
            subprocess.run(["cl", "/nologo", "/Zs", "/std:c++17", str(path)], cwd=work, check=True)


if __name__ == "__main__":
    unittest.main()
