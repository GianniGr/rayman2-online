"""Read-only PC audit: python -B -m campaign.teensie_escort_profiles.

--test EXE pipes the checked, relocation-normalized nodes to a local C fixture.
See campaign.teensie_install for the paired installer.
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess

from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes
from qa.ski_profiles import Script, node


HEADER = Path(__file__).with_name("oso_teensie_escort.h")
IMAGES = {
    # Cold StandardGame offsets (trigger, NPC, d1), cage key, I1r1.
    "Learn_60": ("9fba68294e6e6fd14d111f774b28d7a5708bb0a9ea49ac20b8f4f9e26d652b47",
                 0xb325, 0xba65, 0xca65, 848, 0x94f37),
    "Ski_60": ("09428e6ac19d28bded987b6f823501d62cbc2372e8cad36ca1e32f727d099a7f",
               0x69fd, 0x756d, 0x6399, 853, 0xb8f9b),
    "Chase_22": ("3772ee8e213c9805c138285f08c618132b5e5fe948be7e00a43bd9bdea28c622",
                 0xeb25, 0x13659, 0xf271, 860, 0x11cfef),
    "GLob_20": ("ac22319e55fd5ed48f78fb94a28782be11c3dc8996703937aed1d1b50f1ce4f7",
                0x130e5, 0x13345, 0xe2b1, 873, 0xf55db),
    "Whale_10": ("277e9ff46ba023af30e0870c535643c1224a9ee440d617a106eb23bce85bb449",
                 0x3aa9, 0x9e59, 0xae5d, 878, 0xd9d97),
    "Cask_30": ("a5a1956bfc85cb46810c8ac7cd4872afc5620637cfefc5e3737febb84af12eb9",
                0x184c5, 0x18725, 0x143dd, 891, 0x10900f),
    "Nave_20": ("e0236a5064fcda5f2f6628027c5c30da28d8cc885955f24100beed9dc2222d30",
                0x18e8d, 0x2b459, 0x29cad, 897, 0x110e5b),
    "Seat_11": ("cc5ae52f6e7a2aab5f819491b901e3f8873cd49a6e7928f2240c2057a79f073f",
                0x7289, 0x78e5, 0xae35, 0, 0xa356b),
    "Earth_30": ("152275e06efc8ad89f98db710fe9578950465542de8b2f8a30a209662236e55d",
                 0x121ed, 0x1244d, 0xa051, 906, 0xa8207),
    "Morb_20": ("44bf6035fe6d8be89fe68d15484c89a59a870423adfba52010f5e4b93f3bf4aa",
                0xd2f9, 0xc2f5, 0x9511, 916, 0xb70df),
}
COUNTS = (4, 1, 4, 3, 2, 1, 1, 2, 1, 1, 1, 2, 1)
LAYOUT = ((0, 9), (4, 9), (8, 17), (12, 7), (16, 7), (20, 8),
          (44, 2), (24, 16), (28, 11), (40, 7))
RAY, CAMERA = 0x1a22d8, 0x1b4e54


def fixed(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    w, ptr = cage_readers(data)
    for i, o, t in ((9, 519, 2), (16, 515, 0), (57, 505, 0), (99, 491, 0)):
        hero.field(i, o, t)
    mind(data, ptr, (0x12e60, 2, 1, 1, "StdCamer"))
    for off, ref in ((0x2e4, RAY), (0x12e60, CAMERA)):
        require(w(ptr(off+12)+4)+8 == ref, "Fix actor relocation")
    for ref, at, frames, clip in ((0x1aa0cc, 0x7f30, 115, 164), (0x1a2518, 0x3a0, 15, 0)):
        anim = ptr(ptr(at)+4)
        require(w(at)+8 == ref and struct.unpack_from("<H22xH", data, anim) == (frames, clip),
                "Fix dance/idle state")


def decoded(data, level):
    _, source, actor, door, key, first = IMAGES[level]
    w, ptr = cage_readers(data)

    def identity(at):
        fam, model, personal = struct.unpack_from("<III", data, at)
        name = data[at+80:data.index(0, at+80)].decode("ascii")
        who = (at, personal+1, fam, model, name)
        mind(data, ptr, who)
        return who

    trigger, npc, portal = map(identity, (source, actor, door))
    tm = mind(data, ptr, trigger)
    if key:
        for slot in (4, 8):
            require(w(ptr(ptr(tm+12)+slot)) == key, "trigger key")
    else:
        require(trigger[1:4] == (28, 22, 25), "Seat panel")
        panel = ptr(ptr(ptr(ptr(tm)))+12)
        require(ptr(panel) == 0xa2d37, "Seat trigger rule")
        nodes(data, ptr(panel), (0, 3), (1, 66))
    s = Script(data, npc, 13, 45, 10)
    m = mind(data, ptr, npc)
    ai = ptr(m+4)
    require(not w(m+8) and not w(s.model+12) and s.rule(1) == first and
            ptr(s.intel+8) == ptr(ai+8) == ptr(ai+12) == s.table, "cold script")
    for i, pair in enumerate(LAYOUT):
        s.field(i, *pair)
        require(w(s.fields+i*16+8) == 0, "unexpected saved field")
    u, init = ptr(s.mem+8), ptr(s.mem+4)
    require(data[u:u+45] == data[init:init+45] and data[u+24:u+45] == bytes(21) and
            w(u) == w(source+12) and w(u+4) == w(door+12), "cold links")
    graph, seed = ptr(u+8), w(u+20)
    points = []
    link = graph
    for _ in range(w(graph+8)):
        link = ptr(link)
        require(ptr(link+8) == graph and w(link+12) not in points, "graph chain")
        point = ptr(link+12)
        require(struct.unpack_from("<f", data, point+12)[0] > 0, "waypoint radius")
        points.append(w(link+12))
    require(not w(link) and link == ptr(graph+4), "graph tail")
    seed_id = points.index(seed)+1 if seed else 0
    config = (*struct.unpack_from("<ff", data, u+12), len(points), seed_id,
              w(actor+36), *data[actor+41:actor+44])
    cast = ",".join('{%d,%d,%d,"%s"}' % a[1:] for a in (trigger, npc, portal))
    row = '{"%s",%s,%s}' % (level, cast, ",".join("%.12g" % n for n in config))
    # Cross-check the functional sites independently from the whole-rule fingerprints.
    nodes(data, s.rule(1)+11*8, (0, 0), (1, 49), (11, 1), (0, 8), (4, 85), (11, 1))
    nodes(data, s.rule(1, 3), (0, 0), (1, 1), (1, 2), (1, 49), (11, 0),
          (2, 24), (11, 0), (1, 75), (12, 28), (0, 8), (0, 0), (1, 49), (11, 1),
          (0, 8), (4, 84), (11, 1), (4, 139), (0, 11))
    nodes(data, s.rule(2), (0, 0), (2, 24), (11, 0), (1, 75), (12, 28), (0, 8),
          (0, 0), (1, 0), (1, 50), (11, 5), (1, 2), (1, 74), (0, 11), (11, 5))
    nodes(data, s.rule(3)+9*8, (1, 6), (3, 3), (0, 12), (11, 4))
    for i, j, cond, op in ((4, 3, 7, 0), (5, 2, 6, 1)):
        nodes(data, s.rule(i, j)+8, (1, cond), (3, 3), (0, 12), (2, op), (11, 3), (12, 1))
    nodes(data, s.rule(9)+9*8, (1, 75), (12, 12), (0, 8), (0, 0), (1, 0),
          (2, 24), (23, RAY), (1, 27), (1, 2), (1, 4), (2, 12), (23, RAY),
          (11, 9), (12, 4), (0, 8), (0, 1), (2, 24), (23, RAY), (1, 75), (12, 17))
    nodes(data, s.rule(13)+5*8, (0, 0), (1, 77), (0, 8))
    for i, bit, flag, fields, end, target in (
            (9, 30, 1, (35, 44, 49), 59, 13), (13, 19, 0, (14, 24, 29), 34, 12)):
        nodes(data, s.rule(i)+bit*8, (2, 24), (23, RAY), (4, 174), (12, 17), (12, flag))
        for pos, index, value in zip(fields, (16, 99, 57), (1-flag, 1-flag, flag)):
            nodes(data, s.rule(i)+pos*8, (2, 11), (2, 12), (23, RAY), (11, index), (12, value))
        nodes(data, s.rule(i)+end*8, (4, 69), (28, s.target(target)))
    nodes(data, s.rule(12)+17*8, (4, 84), (11, 1))
    sites, rules, hashes = [], [], []
    for i, count in enumerate(COUNTS, 1):
        entry = s.table+12*(i-1)
        require(data[entry+8] == count and not w(entry+4), "rule/schedule count")
        for j in range(1, count+1):
            root = s.rule(i, j)
            h, tree = 2166136261, []
            for k in range(80):
                at = root+8*k
                depth, kind, v = node(data, at)
                if kind == 23:
                    v = {RAY: 1, CAMERA: 2}[v]
                elif kind == 28:
                    v = [s.target(n) for n in range(1, 14)].index(v)+1
                elif kind == 24:
                    if (i, k) in ((9, 43), (13, 13)):
                        require(v == (0x1aa0cc if i == 9 else 0x1a2518), "hero action")
                        v = 2 if i == 9 else 3
                    else:
                        ptr(at)
                        v = 1
                elif kind in (30, 31, 32):
                    require(v != 0, "missing effect")
                    v = 1
                if (kind, v) in ((0, 12), (23, 1), (4, 84), (4, 85)):
                    sites.append((i, j, k))
                tree.append((depth, kind, v))
                for x in (depth, kind, v):
                    h = ((h ^ x) * 16777619) & 0xffffffff
                if not depth:
                    break
            require(tree[-1] == (0, 8, 0), "tree end")
            rules.append(tree)
            hashes.append((len(tree), h))
    require(sites == [(1, 1, 15), (1, 3, 14), (2, 1, 40), (3, 1, 11), (3, 1, 40),
                      (4, 3, 3), (5, 1, 4), (5, 2, 3), (7, 1, 21)] +
            [(9, 1, k) for k in (15, 20, 26, 31, 37, 41, 46, 51)] +
            [(12, 1, 17)] + [(13, 1, k) for k in (11, 16, 20, 26, 31)], "operand coverage")
    return row, hashes, rules


def verify(base=None, test=None):
    base = levels() if base is None else Path(base)
    fixed(read_level(base, "Fix.sna"))
    header = re.sub(r"\s+", "", HEADER.read_text(encoding="ascii"))
    expected = [(int(n), int(h, 16)) for n, h in re.findall(r"\{(\d+),0x(\w+)u\}", header)]
    streams = {}
    for level, (digest, *_) in IMAGES.items():
        name = f"{level}/{level}.sna"
        row, hashes, rules = decoded(read_level(base, name, {name: digest}), level)
        require(row in header and hashes == expected, level+" runtime mismatch")
        print(f"PASS {level} {len(rules)} rules, {sum(map(len, rules))} nodes")
        streams[level] = "".join(f"{z} {t} {x}\n" for rule in rules for z, t, x in rule)
        if test:
            subprocess.run([str(Path(test).resolve()), level], input=streams[level].encode("ascii"), check=True)
    return streams


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test")
    verify(test=parser.parse_args().test)
