"""Read-only PC Whale_05 rescue audit: python -B -m world.carmen_profiles."""
import argparse
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level, require
from qa.mask_profiles import levels
from world.lum_inventory import actors, Script
from world.whale_profiles import IMAGES, rule


BEAMS = (20, 22, 45, 46, 47)
IDS = (58, 19, *BEAMS)


def images(base):
    name = "Whale_05/Whale_05.sna"
    return read_level(base, "Fix.sna"), read_level(base, name, {name: IMAGES["Whale_05"][0]})


def verify(fix, data):
    header = Path(__file__).with_name("oso_carmen.h").read_text(encoding="utf-8")
    sites = [(int(i), int(f), int(m), int(r), name) for i, f, m, r, name in
             re.findall(r'\{(\d+),(\d+),(\d+),(\d+),"([^"]+)"\}', header)]
    require(tuple(s[0] for s in sites) == IDS, "Missing Carmen site")
    signatures = {(int(n), int(h, 16)) for n, h in re.findall(r",(\d+),0x(\w{8})u\)", header)}
    roster, labels = actors(data)
    a = {x.uid: x for x in roster}
    s = {i: Script(data, a[i]) for i in (*IDS, 49)}
    b, whale, finish = s[58], s[19], s[49]
    w, p = b.w, b.p
    fw, fp = cage_readers(fix)
    require(fix.startswith(b"faisceau\0", 0x15210) and fix.startswith(b"Rayman\0", 0x334) and
            fix.startswith(b"global\0", 0x13b34) and fix.startswith(b"World\0", 0x13b58),
            "Fix identities")
    # The serialized SO is a different address from its engine object.
    # Whale_05 literals use the installed +8 Fix-object layout.
    ray_so = fw(0x2f0)
    world = fw(fp(0x13af0)+4)+8
    require(ray_so == 0x21515a0 and fw(fp(0x2f0)+4)+8 == 0x1a22d8 and world == 0x1b5ad8,
            "Fix hero/World links")
    so = {i: p(x.std+12) for i, x in a.items() if i in s or i in (18, 48, 53, 56)}
    obj = {i: w(so[i]+4) for i in so}
    for i, family, model, reset, name in sites:
        x, ai = a[i], s[i]
        require((x.family, x.model, x.name, w(x.std+16), w(x.std+20), data[x.std+41]) ==
                (family, model, name, 5, reset, 10), f"Fixed identity #{i}")
        require(labels[x.model] == {58: "OLD_interrupteur", 19: "CHR_Baleine_a_bulles"}.get(
                i, "SUN_Barriere_Laser"), f"Wrong model #{i}")
        mind = p(p(p(so[i]+4)+12))
        require(p(p(mind+4)+8) == ai.table and
                w(p(ai.model)+4) == {58: 6, 19: 4}.get(i, 3), f"Entry #{i}")
        require(w(x.std+36) == (0x20 if i == 58 else 0x200000 if i == 19 else
                0x200002 if i in (20, 22) else 2), f"Initial flags #{i}")

    def at(ai, phase, r, expected):
        entry = ai.table+12*(phase-1)
        root = ai.rule(phase, r)
        require(root == expected and not w(entry+4), f"Rule {phase}/{r} at {root:#x}")
        return root

    require(b.size == 22 and b.fields == [(o, t, 0) for o, t in
            ((0, 5), (4, 5), (21, 0), (8, 7), (12, 9), (16, 9), (20, 0))] and
            struct.unpack_from("<iifIIBB", data, b.buf) == (0, 0, 30., 0, w(a[19].std+12), 0, 1)
            and p(b.buf+16) == so[19], "#58 DSG")
    init = at(b, 1, 1, 0xbec4b)
    restore = at(b, 1, 2, 0xbed57)
    matches(data, init+26*8, (4, 341), (12, 12), (0, 0), (1, 66), (0, 8), (4, 66))
    matches(data, restore+15*8, (0, 0), (11, 6), (0, 8))
    matches(data, at(b, 1, 3, 0xbeed3), (0, 0), (1, 4), (11, 0), (12, 1))
    require(p(at(b, 1, 4, 0xbef8f)+3*8) == b.table+48, "Not I5")
    arm = at(b, 5, 1, 0xbf8df)
    matches(data, arm, (0, 0), (1, 1), (1, 2), (1, 49), (11, 4))
    matches(data, arm+10*8, (4, 341), (12, 4), (0, 0), (1, 66), (0, 8), (4, 66),
            (0, 0), (1, 7), (11, 3), (13, 0x40a00000))
    require(p(arm+24*8) == b.table+60, "Not I6")
    wake, hit = at(b, 6, 1, 0xbfa27), at(b, 6, 2, 0xbfaeb)
    matches(data, wake, (0, 0), (1, 6), (3, 3), (0, 12), (11, 3), (0, 8),
            (4, 174), (12, 6), (12, 1), (4, 174), (12, 15), (12, 1), (4, 323), (12, 1),
            (0, 9), (4, 174), (12, 6), (12, 0), (4, 174), (12, 15), (12, 0), (4, 327), (12, 1))
    matches(data, hit, (0, 0), (1, 6), (11, 0), (13, 0x40c00000), (0, 8),
            (0, 0), (1, 0), (1, 66), (1, 2), (1, 75), (12, 12), (0, 8))
    for root, index in ((restore, 26), (hit, 20)):
        matches(data, root+index*8, (4, 174), (12, 28), (12, 1), (0, 0), (1, 49),
                (11, 5), (0, 8), (2, 24), (11, 5), (4, 174), (12, 28), (12, 1))
    matches(data, hit+48*8, (4, 72), (24, w(restore+39*8)), (2, 11), (11, 6), (12, 1))
    matches(data, hit+97*8, (4, 174), (12, 17), (12, 1))
    require(p(hit+49*8) == 0xf0c9, "Switch pose")

    release = at(whale, 2, 1, 0x9f89b)
    require(p(at(whale, 1, 1, 0x9f84f)+6*8) == whale.table+12, "Whale initialization")
    matches(data, release, (0, 0), (1, 75), (12, 28), (0, 8), (4, 341), (12, 1),
            (4, 351), (2, 12), (23, world), (11, 42), (12, 954), (12, 1),
            (2, 11), (11, 18), (3, 60), (2, 11), (11, 19), (3, 60), (4, 70))
    cruise = at(whale, 3, 1, 0x9fa6b)
    require(p(release+19*8) == p(p(whale.model+4))+12 and
            (p(release+51*8), p(release+54*8)) == (whale.table+24, whale.table+36) and
            p(release+21*8) == p(cruise+47*8) == 0x3e3d and p(cruise+152*8) == 0x3e8d,
            "Whale handoff/poses")

    for i in BEAMS:
        laser = s[i]
        require(laser.size == 41 and laser.fields == [(o, t, 0) for o, t in
                ((0, 9), (4, 5), (40, 0), (8, 5), (12, 5), (16, 5), (20, 9), (24, 5), (28, 11))] and
                struct.unpack_from("<Iii", data, laser.buf) == (ray_so, 1, 1) and
                not data[laser.buf+40] and p(laser.buf+20) == so[58], f"Beam #{i} DSG")
        select = at(laser, 1, 3, 0xa0a7b)
        matches(data, select, (0, 0), (1, 4), (11, 3), (12, 0))
        require(p(select+12*8) == laser.table+24, "I3 not timer I2")
        close = at(laser, 3, 1, 0xa0e0b)
        clear = at(laser, 3, 2, 0xa0ebf)
        contact = at(laser, 3, 3, 0xa0f6b)
        signal = ((2, 24), (11, 6), (1, 75), (12, 28), (1, 4), (11, 2))
        matches(data, close, (0, 0), (1, 0), (1, 2), *signal, (12, 0))
        matches(data, clear, (0, 0), (1, 0), *signal, (12, 1))
        for root, index, state, flag in ((close, 15, 0x1b7514, 1), (clear, 14, 0x1b7424, 0)):
            matches(data, root+(index-1)*8, (4, 72), (24, state), (4, 115),
                    (30, w(root+(index+2)*8)), (2, 11), (11, 2), (12, flag))
        matches(data, contact, (0, 0), (1, 24), (0, 11), (11, 0), (17, 1), (0, 8))
        require([j for j in range(53) if data[contact+8*j+7] == 11 and not w(contact+8*j)] ==
                [3, 11, 31, 37, 42, 48], "Beam recipient operands")
        matches(data, contact+25*8, (0, 0), (1, 4), (11, 1), (12, 1), (0, 8),
                (2, 24), (11, 0), (4, 232), (12, 10), (12, 2), (0, 9),
                (2, 24), (11, 0), (4, 232), (12, 10), (12, 52),
                (2, 24), (11, 0), (4, 233), (12, 10), (12, 0), (11, 8),
                (2, 24), (11, 0), (4, 234), (12, 10), (12, 0), (13, 0x40400000))

    # Already owned: World drives #19 directly, bypassing #58 entirely.
    require((a[18].family, a[18].model, a[18].name, labels[17]) == (2, 17, "World", "Levelwhale_05")
            and p(so[18]+4)+12 == 0x3665, "World #18 identity")
    for pointer, target in zip((0x3665, 0x3839, 0x9ec13, 0x9ec2b, 0x9ed13, 0x9ed27, 0x9ed43),
                               (0x3839, 0x9ec13, 0x9ec2b, 0x9ed13, 0x9ed27, 0x9ed43, 0x9ed53)):
        require(p(pointer) == target, "World #18 entry")
    matches(data, 0x9eeeb, (0, 0), (3, 248), (2, 12), (23, world), (11, 42), (12, 954),
            (0, 8), (2, 24), (23, obj[19]), (4, 174), (12, 28), (12, 1))
    for j, i in enumerate((46, 45, 47, 20, 22)):
        matches(data, 0x9ef4b+j*16, (4, 139), (23, obj[i]))
    matches(data, 0x9ef9b, (4, 85), (23, obj[48]), (4, 85), (23, obj[53]), (4, 139), (23, obj[56]))
    require((a[49].family, a[49].model, a[49].name) == (22, 33, "XAP_MIC_ZigouillateurBaleine") and
            finish.fields[:6] == [(40, 2, 0), (0, 9, 0), (4, 5, 0), (8, 7, 0), (12, 5, 0), (16, 9, 0)] and
            p(finish.buf) == p(finish.buf+16) == so[19] and not data[finish.buf+40] and
            w(finish.buf+8) == 0x40a00000 and not w(finish.buf+12) and
            p(at(finish, 1, 1, 0xafbbb)+22*8) == finish.table+24, "Whale end trigger")
    end = at(finish, 3, 1, 0xafec7)
    matches(data, end, (0, 0), (1, 6), (3, 3), (11, 1), (11, 3), (0, 8), (5, 0), (11, 4))
    require(p(end+9*8) == finish.table+12, "Whale retirement handoff")
    matches(data, at(finish, 2, 1, 0xafd37), (0, 0), (1, 49), (11, 5), (0, 8), (4, 139), (11, 5))
    matches(data, at(finish, 2, 7, 0xafe9f), (4, 139), (0, 11))
    roots = (restore, arm, wake, hit, release, cruise, close, clear, contact)
    require({rule(data, root)[1] for root in roots} == signatures, "Runtime signature mismatch")
    return s


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--levels", type=Path)
    verify(*images(parser.parse_args().levels or levels()))
    print("PC Whale_05: #58 I5 -> I6r1 F3 <30; I6r2 C66 + !C75(12) -> d5 #19 I2 P351(954).")
    print("Verified #20/22/45/46/47 d6 and I3, World #18 repeat kills and #49 end retirement.")
