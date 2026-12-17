"""Verify the ten PC outbound portals in memory. python -B -m campaign.teensie_portal_profiles"""
import argparse
import csv
from pathlib import Path
import re
import struct
import subprocess

from campaign.staged_profiles import fixed
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind
from qa.ski_profiles import Script, node


# StandardGame, linked NPC UID, final ChangeMap instruction, installed file SHA256
PROFILES = {
    "Learn_60": (0xca65, 46, 0x9801f, "9fba68294e6e6fd14d111f774b28d7a5708bb0a9ea49ac20b8f4f9e26d652b47"),
    "Ski_60": (0x6399, 35, 0xb6d27, "09428e6ac19d28bded987b6f823501d62cbc2372e8cad36ca1e32f727d099a7f"),
    "Chase_22": (0xf271, 85, 0x116b3f, "3772ee8e213c9805c138285f08c618132b5e5fe948be7e00a43bd9bdea28c622"),
    "GLob_20": (0xe2b1, 56, 0xe6827, "ac22319e55fd5ed48f78fb94a28782be11c3dc8996703937aed1d1b50f1ce4f7"),
    "Whale_10": (0xae5d, 37, 0xdce7f, "277e9ff46ba023af30e0870c535643c1224a9ee440d617a106eb23bce85bb449"),
    "Cask_30": (0x143dd, 99, 0x1036b7, "a5a1956bfc85cb46810c8ac7cd4872afc5620637cfefc5e3737febb84af12eb9"),
    "Nave_20": (0x29cad, 161, 0x10f60f, "e0236a5064fcda5f2f6628027c5c30da28d8cc885955f24100beed9dc2222d30"),
    "Seat_11": (0xae35, 30, 0xac2af, "cc5ae52f6e7a2aab5f819491b901e3f8873cd49a6e7928f2240c2057a79f073f"),
    "Earth_30": (0xa051, 78, 0x9af57, "152275e06efc8ad89f98db710fe9578950465542de8b2f8a30a209662236e55d"),
    "Morb_20": (0x9511, 36, 0xb5aa3, "44bf6035fe6d8be89fe68d15484c89a59a870423adfba52010f5e4b93f3bf4aa"),
}
SITES = ((7, 1), (2, 1), (2, 2), (3, 1), (3, 2), (6, 1), (6, 2))
MAIN = ([3], [5, 16], [27, 39, 44, 65], [5, 8], [24, 31, 36, 73], [], [1, 9])
RAY = ([], [], [22, 50, 54, 58], [], [], [], [14, 16])
CAM = ([], [], [], [16, 21, 27, 32, 38, 44, 54], [], [2, 7, 13, 18, 24, 30, 40], [])


def verify(base, row, rules, refs):
    level, name, uid, family, model, previous, delay, inner, outer = row
    std, npc, request, digest = PROFILES[level]
    path = f"{level}/{level}.sna"
    data = read_level(base, path, {path: digest})
    actor = std, int(uid), int(family), int(model), name
    s = Script(data, actor, 7, 58, 12)
    w, p = s.word, s.ptr
    m = mind(data, p, actor)
    require(not w(m+8) and p(p(m+4)+20) == s.table and
            all(data[s.table+12*i+8] == n and not w(s.table+12*i+4)
                for i, n in enumerate((1, 2, 2, 1, 1, 2, 1))), f"{level}: wrong script")
    # Resolve the actual Ptizetre.d1 superobject, not a second same-model NPC.
    links = []
    for match in re.finditer(re.escape(struct.pack("<I", npc-1)), data):
        offset = match.start()-8
        if b"Ptizetre" not in data[offset+80:offset+144].split(b"\0")[0]:
            continue
        brain = p(p(p(p(offset+12)+4)+12))
        mem = p(brain+12)
        field = p(p(p(mem))+4)+16
        require(w(p(p(brain))+4) == 13 and w(field+4) == 9, f"{level}: NPC layout")
        links.append([w(p(mem+j)+w(field)) for j in (4, 8)])
    require(links == [[w(std+12)]*2], f"{level}: wrong NPC #{npc}.d1: {links}")
    offsets = (57, 0, 4, 8, 12, 16, 20, 32, 36, 40, 44, 56)
    kinds = (0, 7, 7, 5, 5, 5, 11, 9, 5, 7, 11, 0)
    for i, (offset, kind) in enumerate(zip(offsets, kinds)):
        require(struct.unpack_from("<3I", data, s.fields+16*i) == (offset, kind, 0),
                f"{level}: d{i} layout")
    for buf in (p(s.mem+4), p(s.mem+8)):
        require(struct.unpack_from("<ffiii3fIif3fBB", data, buf) ==
                (float(inner), float(outer), int(delay), int(previous), 1, 0, -10, 6, 0, 0, 1, 0, 0, 0, 0, 0),
                f"{level}: portal parameters")
    init = s.rule(1)
    require([node(data, init+8*i) for i in (11, 12, 13, 102, 103)] ==
            [(1, 2, 5), (2, 11, 2), (2, 11, 1), (2, 4, 69), (3, 28, s.target(7))],
            f"{level}: d2 += d1 or I7 changed")
    require(s.rule(6, 2)+81*8 == request and node(data, request) == (10, 4, 86), f"{level}: exit")
    fixture = []
    for site, (phase, rule, count, signature) in enumerate(rules):
        start = s.rule(phase, rule)
        tree = [node(data, start+8*i) for i in range(count)]
        require(tree[-1] == (0, 8, 0) and all(t[0] and t[1] not in (5, 39) for t in tree[:-1]),
                f"{level}: unexpected continuation")
        for pair, indices in (((0, 12), MAIN[site]), ((23, refs["ST_HERO"]), RAY[site]),
                              ((23, refs["ST_CAMERA"]), CAM[site])):
            require([i for i, n in enumerate(tree) if n[1:] == pair] == indices,
                    f"{level}: I{phase}r{rule} {pair} operands")
        h = 2166136261
        for i, (depth, kind, arg) in enumerate(tree):
            if kind == 23:
                require(i in CAM[site]+RAY[site], f"{level}: unexpected actor")
            elif kind == 24:
                require((site, i, arg) == (2, 56, 0x1a8b00) and w(init+73*8) == arg, "wrong action")
            elif kind == 28:
                target = {(0, 13): s.target(2), (1, 29): s.target(7), (2, 51): refs["ST_H11"],
                          (2, 71): s.target(3), (4, 81): s.target(6)}
                require(target.get((site, i)) == arg, f"{level}: wrong transition")
            elif kind == 20:
                require(site == 6 and data.startswith(b"raycap\0" if i == 82 else b"mapmonde\0",
                                                      p(start+i*8)), f"{level}: literal")
            if kind in (20, 23, 24, 28, 30, 32):
                arg = 0
            h = ((h ^ (depth*256+kind))*16777619) & 0xffffffff
            h = ((h ^ arg)*16777619) & 0xffffffff
            fixture.append(f"{depth} {kind} {arg}\n")
        require(h == signature, f"{level}: I{phase}r{rule} signature {h:#x}")
    print(f"{level} #{npc}->#{uid}: <{float(inner)+float(outer):g} / center <{inner}, "
          f"delay {delay}, {previous}/1 -> raycap @{request:#x}")
    return "".join(fixture)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test", type=Path, help="Pipe both normalized programs to the combined C fixture")
    args = parser.parse_args()
    header = Path(__file__).with_name("oso_teensie_portal.h").read_text(encoding="utf-8")
    rows = [next(csv.reader([line])) for line in re.findall(r'^    \{(".*)\},$', header, re.M)]
    rules = [tuple(int(v, 0) for v in m) for m in
             re.findall(r"^    \{(\d+),(\d+),(\d+),(0x[0-9a-f]+)\},$", header, re.M)]
    require([row[0] for row in rows] == list(PROFILES) and tuple(r[:2] for r in rules) == SITES,
            "unexpected profile or rule table")
    base = levels()
    refs = fixed(read_level(base, "Fix.sna"))
    fixture = [verify(base, row, rules, refs) for row in rows]
    require(len(set(fixture)) == 1, "different outbound programs")
    if args.test:
        from campaign import teensie_escort_profiles as escort
        streams = escort.verify(base)
        require(list(streams) == list(PROFILES) and len(set(streams.values())) == 1 and
                all(escort.IMAGES[level][0] == item[-1] and escort.IMAGES[level][3] == item[0]
                    for level, item in PROFILES.items()), "mismatched escort and portal images or d1")
        subprocess.run([str(args.test.resolve())], input=fixture[0]+next(iter(streams.values())),
                       text=True, check=True)


if __name__ == "__main__":
    main()
