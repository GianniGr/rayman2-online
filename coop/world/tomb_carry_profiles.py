"""PC Morb_10 exit-room barrel and double door. python -B -m world.tomb_carry_profiles"""
import struct

from qa.grapple_script import matches, read_level, require
from qa.mask_profiles import levels
from world.cask_profiles import FILES, RAY, Script, fixed, verify
from world.lum_inventory import actors
from world.whale_profiles import rule


NAME = "Morb_10/Morb_10.sna"
SITES = (
    (0x18605, 83, 11, 35, "XAP_BNT_TonneauFusee_I3", "tonneau_boum", "BNT_TonneauFusee"),
    (0x18e4d, 85, 26, 34, "XAP_SUN_Tono_Generator_I3", "Cage", "SUN_Tono_Generator"),
    (0x17e55, 81, 27, 39, "XAP_CEB_porte_bois_I1", "porte_bois", "CEB_porte_bois"),
    (0x1822d, 82, 28, 40, "XAP_STN_sparadrap_metal_I1", "sparadrap_metal", "STN_sparadrap_metal"),
)


def exit_room(data):
    roster, labels = actors(data)
    sites = {}
    for st, uid, family, model, name, group, label in SITES:
        s = sites[uid] = Script(data, (st, uid, family, model, name))
        p, w = s.ptr, s.word
        obj = p(p(st+12)+4)
        first = next(a.std for a in roster if a.family == family)
        end = first + 76 + 4*w(first+76)
        require(w(end+12) == 0x6068e0 and data.startswith(group.encode()+b"\0", p(end+16))
                and labels[model] == label and p(p(obj+32)) == 0x4eb18
                and (w(st+16), w(st+20), data[st+40], data[st+41]) ==
                (5, 3 if uid >= 83 else 2, int(uid == 83), 10), f"#{uid} fixed site")

    b, g = sites[83], sites[85]
    shore = Script(data, (0x154ad, 71, 11, 35, "XAP_BNT_TonneauFusee_I1"))
    require(b.brain == shore.brain == 0x15b8c7, "shared #71/#83 PC model")
    it = b.table(0, 9, 0x15ba0b, 1)
    rt = b.table(4, 6, 0x15c67f, 1)
    # Unlike #71 this instance has no initial DSG copy. Check its private
    # current buffer and the exit selector, not #71's stored d4=7.
    mem = p(b.mind+12)
    schema = p(p(mem))
    require(not w(mem+4) and p(mem+8) == 0x165e03 and schema == p(b.brain+8)
            and w(schema+8) == 41 and data[schema+12] == 9
            and data[p(mem+8):p(mem+8)+41] == struct.pack("<10IB", 10000, 0, 3, *([0]*8)),
            "#83 current DSG")
    for field, offset, kind in ((0, 40, 2), (1, 0, 5), (4, 12, 5), (6, 28, 5)):
        require(struct.unpack_from("<3I", data, p(schema+4)+16*field) == (offset, kind, 0),
                f"#83 d{field}")
    g.field(2, 16, 0, 0, 9, w(0x18605+12))
    reset = g.rule(g.table(0, 2, 0x15b4cb, 1), 2, 0x15b613)
    matches(data, reset, (0, 0), (1, 0), (1, 2), (1, 76), (11, 0), (1, 49), (11, 0),
            (0, 8), (4, 200), (11, 0), (11, 1))
    matches(data, reset+23*8, (4, 68), (11, 0), (28, w(p(b.brain+4))+48),
            (4, 67), (11, 0), (28, w(p(b.brain))+72), (4, 84), (11, 0))
    matches(data, b.rule(it, 7, 0x15c323)+3*8, (4, 174), (12, 8), (12, 1))
    matches(data, b.rule(it, 7, 0x15c3bf, 2)+15*8, (4, 69), (28, w(p(b.brain))+48))
    matches(data, b.rule(it, 5, 0x15c267)+11*8, (4, 69), (28, w(p(b.brain))+60))

    # The shared cask audit verifies the literal R5, M5, M3, R2 and Fix
    # hero operands. Check both R1 entry points and the orphan window here.
    catch = b.rule(rt, 1, 0x15c6d3)
    matches(data, catch, (39, b.macro(7, 6, 0x15d5d3)), (39, b.macro(7, 5, 0x15d507)),
            (0, 2), (12, 1), (0, 8), (0, 1), (1, 75), (12, 8), (0, 8))
    matches(data, catch+18*8, (4, 71), (28, w(p(b.brain))+36), (28, w(p(b.brain+4))+12))
    matches(data, 0x15d5d3+6*8, (1, 15), (0, 11), (12, 1), RAY, (12, 1),
            (1, 2), (2, 24), RAY, (1, 104), (0, 11), (0, 8),
            (2, 11), (2, 12), RAY, (11, 80), (12, 2), (2, 11), (2, 12), RAY, (11, 59), (0, 11))
    matches(data, b.rule(rt, 2, 0x15c83f)+14*8, (2, 11), (11, 5), (3, 52), (3, 206), (12, 0))
    end = b.macro(7, 7, 0x15d6f7)
    matches(data, b.rule(it, 2, 0x15bb4b), (0, 0), (1, 1), (1, 2), (1, 29),
            (1, 48), (11, 6), (12, 2000), (0, 8), (39, end))
    matches(data, 0x15d6f7+16*8, (2, 11), (11, 7), (3, 66), (23, 0x7e50084),
            (9, 0), (0, 0), (1, 57), (11, 7), (0, 8), (2, 11), (2, 12), (2, 25),
            (35, 0x790003c), (11, 7), (11, 1), (12, 1))
    blast = p(0x15d6f7+19*8)
    blast_brain = p(p(p(blast+12)))
    blast_table = p(p(blast_brain))
    require(p(blast+4) == 0x2bd and w(0x2bd+8) == 10 and data.startswith(b"alw_explosion\0", 0x2bd+80)
            and p(p(blast_table)) == 0x13c41f and p(p(blast_table+36)) == 0x13c6ff,
            "explosion #11 I1/I4")
    matches(data, 0x13c41f+12*8, (0, 0), (11, 1), (0, 8), (2, 11), (11, 3), (3, 60))
    matches(data, 0x13c41f+22*8, (4, 69), (28, w(p(blast_brain))+36))
    matches(data, 0x13c6ff+105*8, (2, 24), (11, 5), (4, 232), (12, 100), (12, 5),
            (2, 24), (11, 5), (4, 233), (12, 100), (12, 0), (11, 6),
            (2, 24), (11, 5), (4, 234), (12, 100), (12, 0), (13, 0x40a00000))
    metal, wood = sites[82], sites[81]
    mt = metal.table(0, 3, 0x165953, 1)
    matches(data, metal.rule(mt, 2, 0x1659cf)+5*8, (1, 9), (3, 207), (12, 0), (13, 0x40a00000),
            (1, 4), (3, 205), (12, 5), (0, 8), (4, 175), (12, 0x8004020), (12, 0x8000000))
    matches(data, metal.rule(mt, 3, 0x165acf)+40*8, (4, 139), (0, 11))
    wood.field(1, 4, 0, 0, 9, w(0x1822d+12))
    wt = wood.table(0, 3, 0x1655cf, 1)
    matches(data, wood.rule(wt, 2, 0x16566b), (0, 3), (2, 24), (11, 0), (1, 75), (12, 28),
            (0, 8), (4, 69), (28, w(p(wood.brain))+24))
    schedule = p(p(wt+28))
    matches(data, schedule+16, (5, 0), (12, 1000))
    matches(data, schedule+13*8, (4, 139), (0, 11))
    for root, sig in ((catch, 0xd90715a6), (reset, 0x0093199c), (0x15c83f, 0xfb680b16),
                      (0x15d6f7, 0x6942c5e7), (0x13c6ff, 0x045b3da4)):
        require(rule(data, root)[1][1] == sig, f"unexpected tree at {root:#x}")


def main():
    root = levels()
    data = read_level(root, NAME, FILES)
    verify("Morb_10", data, fixed(read_level(root, "Fix.sna")))
    exit_room(data)
    faults = (0x18605+16, 0x18605+20, 0x165e03+12, 0x1662ff, 0x15b613+28*8,
              0x15c6d3+7*8, 0x15c6d3+19*8, 0x15d5d3+24*8, 0x15c83f+17*8,
              0x15c323+5*8, 0x15c267+12*8, 0x15bb4b+8*8, 0x15d6f7+19*8,
              0x13c41f+23*8, 0x13c6ff+109*8, 0x1659cf+11*8,
              0x165acf+40*8, 0x1655b3, 0x16566b+4*8, 0x1656bf+13*8)
    for at in faults:
        data[at] ^= 1
        try:
            exit_room(data)
        except ValueError:
            pass
        else:
            raise AssertionError(f"accepted corruption {at:#x}")
        finally:
            data[at] ^= 1
    print(f"PASS Morb_10 PC: #85 -> #83, #71/#83 catch, #11 -> #82 -> #81, {len(faults)} corruptions")


if __name__ == "__main__":
    main()
