"""Verify native Learn_40 World activation before direct dispatch to Ball."""
from pathlib import Path
import re
import struct

from qa import direct_teleport_profiles as dt
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.ski_profiles import Script, node


HERE = Path(__file__).resolve().parent
PAD = next(p for p in dt.PROFILES if p.level == "Learn_40")
WORLD = (0x4e9d, 21, 2, 20, "World")
SWITCH = (0x88bd, 36, 16, 26, "JCP_OLD_interrupteur_I4")
SITES = (0xdc84b, 0xdca5b, 0xdcb9f, 0xdcc03, 0xdcccf, 0xe2e63)


def fixed(data):
    dt.fixed(data)
    w, p = cage_readers(data)
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    hero.field(16, 515, 0)
    hero.field(100, 490, 0)
    reflex = p(hero.model+4)
    require(w(reflex+4) == 16 and (hero.target(21), w(reflex)+12) == (0x2280cd0, 0x22901ac),
            "hero intelligence/reflex")
    for at, address, length, clip in ((0x7fd0, 0x1aa16c, 50, 163), (0x3a0, 0x1a2518, 15, 0)):
        require(w(at)+8 == address and
                struct.unpack_from("<H22xH", data, p(p(at)+4)) == (length, clip), "hero action")


def controller(data):
    w, p = cage_readers(data)
    world = Script(data, WORLD, 4, 12, 1)
    switch = Script(data, SWITCH, 6, 22, 7)
    world.field(0, 0, 11)
    require(not w(world.fields+8) and p(world.intel+8) == world.table, "World layout")
    require(all(data[world.table+12*i+8] == n and not w(world.table+12*i+4)
                for i, n in enumerate((1, 2, 1, 1))), "World rules")
    for at, uid, family, model, name in (WORLD, SWITCH,
            (0x135d1, 71, 17, 39, "JCP_SUN_PosCam_Smooth_I1"),
            (0xc9d1, 42, 21, 30, "JCP_SUN_Barriere_Elec_I5"),
            (PAD.standard, 59, 24, 35, PAD.name)):
        m = dt.actor(data, p, at, uid, family, model, name)
        if uid == 21:
            ai = p(m+4)
            require(not w(m+8) and p(world.intel+8) == p(ai+8) == p(ai+12) == world.table,
                    "World cold intelligence")
    require(all(w(PAD.standard+i) == 0x10000 for i in (36, 44)), "cold NoAI")
    for i, pair in enumerate(((0,5), (4,5), (21,0), (8,7), (12,9), (16,9), (20,0))):
        switch.field(i, *pair)
    for i in (4, 8):
        buf = p(switch.mem+i)
        require(struct.unpack_from("<IIfI", data, buf) == (7, 0, 80., 0) and
                p(p(p(buf+16)+4)+4) == 0xc9d1 and not data[buf+20], "#36 -> #42")
    # Mode seven takes the real HitByCollider branch (no artificial prerequisite
    # on the independent I2r2 exit). Only native code may raise bit 28/d6.
    hit = switch.rule(6, 2)
    require(hit == 0xe2f27, "switch hit site")
    dt.nodes(data, hit+101*8, [(0,2,0), (1,3,66), (0,2,8), (4,3,174), (12,4,6), (12,4,0),
        (4,3,174), (12,4,15), (12,4,0), (4,3,327), (12,4,1), (4,3,174), (12,4,28), (12,4,1),
        (0,3,0), (1,4,49), (11,5,5), (0,3,8), (2,4,24), (11,5,5), (4,5,174), (12,6,28), (12,6,1)])
    dt.nodes(data, hit+142*8, [(2,4,11), (11,5,6), (12,5,1), (4,4,174), (12,5,17), (12,5,1)])
    starts = (world.rule(1), world.rule(2), world.rule(2,2), world.rule(3),
              world.rule(4), switch.rule(6))
    require(starts == SITES, "controller sites")
    addresses = {w(p(std+12)+4): uid for std, uid in
                 ((SWITCH[0],36), (PAD.standard,59), (0x135d1,71))}
    addresses.update({0x1a22d8: 1, 0x1b5ad8: 3})
    reloc = {23: addresses, 24: {0x1aa16c: 163, 0x1a2518: 0}, 25: {0x7a70f50: 1},
             28: {world.target(2): 2, world.target(3): 3, world.target(4): 4,
                  0x2280cd0: 21, 0x22901ac: 102}}
    specs = re.findall(r"\{(\d+),(0x[\da-f]+)u\}", (HERE/"oso_prelude.h").read_text())
    require(len(specs) == len(starts), "runtime rule count")
    records = []
    for (count, digest), start in zip(specs, starts):
        h = 2166136261
        for i in range(int(count)):
            depth, tag, value = node(data, start+i*8)
            require(bool(depth) == (i+1 < int(count)), "unexpected end")
            if tag in reloc:
                require(value in reloc[tag], f"foreign relocation {start+i*8:#x}")
                value = reloc[tag][value]
            records.append((depth, tag, value))
            for part in records[-1]:
                h = ((h ^ part)*16777619) & 0xffffffff
        require(h == int(digest, 16), f"prelude mismatch at {start:#x}")
    script = Script(data, (PAD.standard, 59, 24, 35, PAD.name), 6, 166, 13)
    require(script.rule(2, 34) == 0xef9ef, "missing post-request rule")
    dt.nodes(data, 0xef9ef, [(2,1,11),(2,2,12),(23,3,-3),(11,3,59),(12,2,1),
                            (0,1,0),(1,2,4),(11,3,5),(12,3,0),(0,1,8),
                            (4,2,139),(0,3,11),(8,0,0)])
    return records
