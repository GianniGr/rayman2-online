#!/usr/bin/env python3
"""Check GAM/Specif/DCLoad.c and GAM/Specif/DCWalk.c (the Dreamcast level walk, RAYMAN2_DREAMCAST_LEVELS)
on levels of a Dreamcast data folder: the pointer slots the C walk finds in the fix and level images
must be exactly the dwords whose value lies in one of the images (fix, level, texts), no pointer
field may hold a value outside them, and after relocation every slot must point at the byte its
console address named, every other dword unchanged.

Between walk and relocation, GAM/Specif/DCConv.c rebuilds the structures whose Dreamcast layout
differs in a conversion image. Checked here with the script's own field tables (MOVES, from the
PC structures): the conversion image is exactly the moved fields of every rebuilt array (0
elsewhere), its slots are exactly the moved slots, and every slot's value is its Dreamcast value
pointed at the same field of the rebuilt copy (no slot at a dropped field, no overlapping
arrays). The script nodes rebuilt must be exactly the console's own node list in LEVEL.TMP.
The PC's single link lists get their links: each element's next brother is the next element of
its array (0 for the last), each anchor's last element is first + (count - 1) elements.

  python3 tools/dc_walk_check.py DCDATA [LEVEL ...]          Linux or WSL; needs gcc -m32

LEVEL defaults to MENU and MORB_00 (the levels whose structures the walk covers completely so
far; docs/PLAN.md "Advanced settings and Dreamcast levels"). DCDATA is the folder of the player's
own Dreamcast disc; nothing of it is written. Exit code 0 when every level passes.
"""
import argparse
import bisect
import functools
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE_DIR = os.path.join(ROOT, "Rayman2.exe")
INC = os.path.join(EXE_DIR, "include")

SRC = os.path.join(ROOT, "tools", "dc_walk_check")
GAM_C = [os.path.join(EXE_DIR, "src", "GAM", "Specif", n)
         for n in ("DCLoad.c", "DCWalk.c", "DCConv.c")]
WALK_H = os.path.join(INC, "GAM", "Specif", "DCWalk.h")
OUT = os.path.join(ROOT, "build", "dc_walk_check")

# Per rebuilt kind: Dreamcast size, PC size, moves (Dreamcast offset, PC offset, size). From the
# PC structures (AI_tdstNodeInterpret, AI_tdstComport, tdstStandardGame, tdstFamily, tdstState,
# tdstTransition, tdstProhibit, tdstObjectsTablesList, tdstObjectsTableElement) and the PLAN's
# difference table, written apart from GAM/Specif/DCConv.c. ("next", PC offset): the next
# brother; ("last", Dreamcast anchor offset, PC offset, Dreamcast element size): an anchor's
# last element; ("const", PC offset, bytes): a field the Dreamcast lacks; ("self", PC offset,
# PC target offset): a pointer to the copy's own byte.


def matrix(o, n):
    """POS_tdstCompletePosition (PC: type, translation, rotation, transform) from the Dreamcast's
    type, rotation, transform rows of four floats, translation, 1.0."""
    return ([(o, n, 4), (o + 0x58, n + 4, 12), (o + 4, n + 0x10, 36)]
            + [(o + 0x28 + 16 * r, n + 0x34 + 12 * r, 12) for r in range(3)])



# DNM_tdstDynamicsBaseBlock: 4 dwords, 5 floats, 7 vectors, previous and current matrix,
# impose rotation, frame count, collision report
DYN_BASE = ([(4 * i, 4 * i, 4) for i in range(30)] + matrix(0x78, 0x78) + matrix(0xE0, 0xD0)
            + [(0x148, 0x128, 36), (0x16C, 0x14C, 1), (0x170, 0x150, 4)])
# bytes a rebuilt kind drops that must hold nothing: kind -> (start, end, dwords allowed 1.0)
DROPPED_ZERO = {"eVisitDynamicsComplex": [(0x1FC, 0x380, (0x314, 0x37C))],
                "eVisitVisualMaterial": [(4, 8, ()), (0x50, 0x120, ())],
                "eVisitLight": [(0x20, 0x24, ())],
                "eVisitTextureInfo": [(8, 0x18, ()), (0x19, 0x1C, ())]}

# The console's script numbers -> the PC's rows (docs/PLAN.md, Dreamcast loading, c2b): per
# node type (condition 1, function 3, procedure 4) the rows the console's table inserts into
# the PC's, each with its PC row ("dummy": the row the PC tables get in Dreamcast mode,
# 149, 314, 514); a number between them is lowered by the rows inserted below it.
SCRIPT_DUMMY = {1: 149, 3: 314, 4: 514}
SCRIPT_ROWS = {1: dict([(n, "dummy") for n in range(125, 134)] + [(136, 126), (138, 127)]),
               3: dict([(n, "dummy") for n in (19, 96, 97, 98, 99, 290, 291)] + [(101, 95)]),
               4: {n: "dummy" for n in (356, 357, 369) + tuple(range(372, 380)) + (454, 455, 527, 528, 529)}}


def script_id(node_type, number):
    rows = SCRIPT_ROWS.get(node_type)
    if rows is None:
        return number
    if number in rows:
        return SCRIPT_DUMMY[node_type] if rows[number] == "dummy" else rows[number]
    return number - sum(1 for n in rows if n < number)


MOVES = {
    "eVisitNodes": (12, 8, [(0, 0, 4), (8, 4, 2), (10, 6, 1), (11, 7, 1), ("script", 0, 0, 0xB)]),
    "eVisitBehaviourArray": (16, 12, [(0, 0, 4), (4, 4, 4), (12, 8, 1)]),
    "eVisitBehaviour": (16, 12, [(0, 0, 4), (4, 4, 4), (12, 8, 1)]),
    "eVisitStdGame": (0x30, 0x34, [(0, 0, 12), (12, 12, 4), (0x10, 0x14, 1), (0x11, 0x10, 1),
                                   (0x14, 0x18, 0x1C)]),
    "eVisitFamily": (0x30, 0x38, [(0, 0, 4), (4, 4, 4), (8, 8, 4), (0xC, 0xC, 4),
                                  (0x10, 0x10, 4), ("last", 0x10, 0x14, 0x20), (0x14, 0x18, 4),
                                  (0x18, 0x1C, 4),
                                  (0x1C, 0x20, 4), ("last", 0x1C, 0x24, 0xC), (0x20, 0x28, 4),
                                  (0x24, 0x2C, 4), (0x28, 0x30, 4), (0x2C, 0x34, 1), (0x2D, 0x35, 1)]),
    "eVisitStateArray": (0x20, 0x2C, [("next", 0), (0, 4, 4),
                                      (4, 8, 4), ("last", 4, 0xC, 0xC), (8, 0x10, 4),
                                      (0xC, 0x14, 4), ("last", 0xC, 0x18, 4), (0x10, 0x1C, 4),
                                      (0x14, 0x20, 4), (0x18, 0x24, 4), (0x1C, 0x28, 4)]),
    "eVisitTransitionArray": (0xC, 0x10, [("next", 0), (0, 4, 4), (4, 8, 4), (8, 0xC, 1)]),
    "eVisitProhibitArray": (4, 8, [("next", 0), (0, 4, 4)]),
    "eVisitObjectListArray": (0xC, 0x10, [("next", 0), (0, 4, 4), (4, 8, 4), (8, 0xC, 2), (0xA, 0xE, 2)]),
    "eVisitObjectList": (0xC, 0x10, [("next", 0), (0, 4, 4), (4, 8, 4), (8, 0xC, 2), (0xA, 0xE, 2)]),
    "eVisitObjectTable": (0x10, 0x14, [(0, 0, 4), (4, 4, 4), (8, 8, 4), (0xC, 0xC, 2)]),
    "eVisitMatrix": (0x68, 0x58, matrix(0, 0)),
    # tdstEvent: table entry (resolved in the owner family's object tables), number, frame,
    # channel
    "eVisitAnimEvents": (6, 12, [("entry", 0, 0), (0, 4, 2), (2, 6, 2), (4, 8, 2)]),
    # the simple sprite element (visual material, size, parallel box, center, draw mode) as the
    # PC's complex form: GEO_tdstElementSprite (list, count, parallel box, fast draw),
    # GEO_tdstIndexedSprite at 0xC (sprite, size, axis, UV position and size, center),
    # GEO_tdstSprite at 0x38 (count, draw modes, thresholds, sizes, displacements, game
    # materials), the five arrays at 0x50..0x68, GMT_tdstGameMaterial at 0x6C
    "eVisitSprites": (0x14, 0x7C, [("self", 0, 0xC), ("const", 4, bytes([1, 0])), (0xC, 6, 2),
                                   ("self", 0xC, 0x38), ("const", 0x10, struct.pack("<ff", 1.0, 1.0)),
                                   (0xE, 0x34, 2),
                                   ("const", 0x38, bytes([1, 0])), ("self", 0x3C, 0x50), ("self", 0x40, 0x54),
                                   ("self", 0x44, 0x58), ("self", 0x48, 0x60), ("self", 0x4C, 0x68),
                                   (0x10, 0x50, 2), (4, 0x58, 4), (8, 0x5C, 4), ("self", 0x68, 0x6C),
                                   (0, 0x6C, 4), ("const", 0x74, struct.pack("<ii", -1, -1))]),
    # GLI_tdstLight: on/off; type, far, near, little and big alpha, little and big tangent;
    # matrix; color; valid, object lighted, painting, alpha; four box corners, box center;
    # radius, intensities min and max; background color
    "eVisitLight": (0xF8, 0x100, [(0, 0, 4)] + [(4 + 4 * i, 8 + 4 * i, 4) for i in range(7)]
                    + matrix(0x24, 0x24) + [(0x8C + 4 * i, 0x94 + 4 * i, 4) for i in range(4)]
                    + [(0x9C + i, 0xA4 + i, 1) for i in range(4)]
                    + [(0xA0 + 4 * i, 0xA8 + 4 * i, 4) for i in range(22)]),
    # GEO_tdstVisualSet: last distance, one level of detail, threshold table and level of
    # detail array (one each) after it, RLI table and count
    "eVisitVisualSet": (0x10, 0x20, [(0, 0, 4), ("const", 4, bytes([1, 0])), ("self", 8, 0x18),
                                     ("self", 0xC, 0x1C), (8, 0x10, 4), (0xC, 0x14, 4), (4, 0x1C, 4)]),
    # GLI_tdstMaterial: type; ambient, diffuse, specular, color, exponent, texture; add and
    # constant add (u, v), increment, refresh, animated texture nodes (first, current, count),
    # display time, lock
    "eVisitVisualMaterial": (0x14C, 0x78, [(0, 0, 4)] + [(8 + 4 * i, 4 + 4 * i, 4) for i in range(18)]
                             + [(0x120 + 4 * i, 0x4C + 4 * i, 4) for i in range(10)] + [(0x148, 0x74, 1)]),
    # DNM_tdstDynamics: base block (two matrices), advanced block; the complex block stays 0
    "eVisitDynamics": (0x174, 0x154, DYN_BASE),
    "eVisitDynamicsAdvanced": (0x1FC, 0x1DC, DYN_BASE + [(0x174 + 4 * i, 0x154 + 4 * i, 4) for i in range(33)]
                               + [(0x1F8, 0x1D8, 1)]),
    "eVisitDynamicsComplex": (0x380, 0x338, DYN_BASE + [(0x174 + 4 * i, 0x154 + 4 * i, 4) for i in range(33)]
                              + [(0x1F8, 0x1D8, 1)]),
    # tdst3dData: 6 pointers, the matrix, then the PC's 0x70..0x102 at +0x10, light frequency 1
    # and counter -1 (fn_h_3dDataRealAlloc), deformation vector and shadow height
    "eVisit3dData": (0x124, 0x118, [(0, 0, 0x18)] + matrix(0x18, 0x18)
                     + [(0x80, 0x70, 4), (0x84, 0x74, 2), (0x86, 0x76, 1), (0x87, 0x77, 1),
                        (0x88, 0x78, 4), (0x8C, 0x7C, 4), (0x90, 0x80, 2), (0x92, 0x82, 2),
                        (0x94, 0x84, 4), (0x98, 0x88, 4), (0x9C, 0x8C, 2), (0x9E, 0x8E, 1),
                        (0x9F, 0x8F, 1), (0xA0, 0x90, 4), (0xA4, 0x94, 4), (0xA8, 0x98, 4),
                        (0xAC, 0x9C, 0x1C),     # tdstFrame3d
                        (0xC8, 0xB8, 4), (0xCC, 0xBC, 4), (0xD0, 0xC0, 4), (0xD4, 0xC4, 4),
                        (0xD8, 0xC8, 2), (0xDA, 0xCA, 1), (0xDB, 0xCB, 1), (0xDC, 0xCC, 4),
                        (0xE0, 0xD0, 4), (0xE4, 0xD4, 4), (0xE8, 0xD8, 4), (0xEC, 0xDC, 2),
                        (0xEE, 0xDE, 2), (0xF0, 0xE0, 1), (0xF1, 0xE1, 1), (0xF2, 0xE2, 2),
                        (0xF4, 0xE4, 4), (0xF8, 0xE8, 4), (0xFC, 0xEC, 4), (0x100, 0xF0, 12),
                        (0x10C, 0xFC, 1), (0x10D, 0xFD, 1), (0x10E, 0xFE, 1), (0x10F, 0xFF, 1),
                        (0x110, 0x100, 2), (0x112, 0x102, 1),
                        ("const", 0x103, bytes([1])), ("const", 0x104, bytes([0xFF])),
                        (0x114, 0x108, 12), (0x120, 0x114, 4)]),
    # the collide set's static lists (single link on the PC: anchor first, last, count;
    # element next first). tdstZdxList: collide objects, count again (16 bits);
    # tdstGeometricZdxList: next, object
    "eVisitZdxList": (0xC, 0x10, [(0, 0, 4), ("last", 0, 4, 4), (4, 8, 4), (8, 0xC, 2)]),
    "eVisitZdxArray": (4, 8, [("next", 0), (0, 4, 4)]),
    # tdstCsaList: zone set encapsulations; tdstZoneSetEncapsulation: next, zone list, index
    "eVisitActivation": (8, 0xC, [(0, 0, 4), ("last", 0, 4, 8), (4, 8, 4)]),
    "eVisitActivationArray": (8, 0xC, [("next", 0), (0, 4, 4), (4, 8, 2)]),
    # tdstZoneSetList: zone indices; tdstZdxIndexList: next, index
    "eVisitZoneList": (8, 0xC, [(0, 0, 4), ("last", 0, 4, 2), (4, 8, 4)]),
    "eVisitZoneIndexArray": (2, 8, [("next", 0), (0, 4, 2)]),
    # tdstEngineObject: 3D data .. micro, (no particle source), sound, (no animation effect,
    # no magnet)
    "eVisitPerso": (0x2C, 0x38, [(4 * i, 4 * i, 4) for i in range(10)] + [(0x28, 0x2C, 4)]),
    # SECT_tdstSector: characters (dynamic), static lights, dynamic lights (dynamic), sectors in
    # graphic, collision, activity, sound interaction, sound events (static: first, count ->
    # first, last, count); bounding box .. sky material, fog intensity
    "eVisitSector": (0x70, 0x88, [(0, 0, 0xC), (0xC, 0xC, 4), ("last", 0xC, 0x10, 4), (0x10, 0x14, 4),
                                  (0x14, 0x18, 0xC)]
                     + [m for i, size in enumerate((8, 4, 4, 8, 8))
                        for m in ((0x20 + 8 * i, 0x24 + 0xC * i, 4), ("last", 0x20 + 8 * i, 0x28 + 0xC * i, size),
                                  (0x24 + 8 * i, 0x2C + 0xC * i, 4))]
                     + [(0x48, 0x60, 0x24), (0x6C, 0x84, 1)]),
    # its list elements: fields, then the next brother
    "eVisitStaticLights": (4, 8, [(0, 0, 4), ("next", 4)]),
    # GLI_tdstTexture (0xC8 bytes): availability, caps (0x14), cycling mode (0x45)
    "eVisitTextureInfo": (0x1C, 0xC8, [(0, 0, 4), (4, 0x14, 4), (0x18, 0x45, 1)]),
    "eVisitGraphicInteraction": (8, 0xC, [(0, 0, 8), ("next", 8)]),
    "eVisitCollisionInteraction": (4, 8, [(0, 0, 4), ("next", 4)]),
    "eVisitActivityInteraction": (4, 8, [(0, 0, 4), ("next", 4)]),
    "eVisitSoundInteraction": (8, 0xC, [(0, 0, 8), ("next", 8)]),
    "eVisitSoundEvent": (8, 0xC, [(0, 0, 8), ("next", 8)]),
}
COPIES = {k: [m for m in v[2] if not isinstance(m[0], str)] for k, v in MOVES.items()}


@functools.lru_cache(maxsize=None)
def visit_kinds():
    """GAM_tdeDCVisit: name -> value, from the header (read once)."""
    text = open(WALK_H).read()
    body = re.search(r"typedef enum GAM_tdeDCVisit_\s*\{(.*?)\}", text, re.S).group(1)
    body = re.sub(r"/\*.*?\*/", " ", body, flags=re.S)
    names = [n.split("=")[0].strip() for n in body.replace("\n", " ").split(",") if n.strip()]
    return {n: i for i, n in enumerate(names)}


def run(cmd):
    p = subprocess.run(cmd, cwd=OUT, capture_output=True, text=True, errors="replace")
    if p.returncode:
        print(" ".join(cmd))
        print((p.stdout + p.stderr).strip()[-3000:])
        sys.exit("build failed")


def build_check():
    exe = os.path.join(OUT, "dc_walk_check")
    # the C runtime's file calls (MMG/SNA_file.c), as the Linux build
    run(["gcc", "-m32", "-O2", "-Wall", "-I" + INC, "-DRAYMAN2_DREAMCAST_LEVELS", "-DLINUX",
         "-D__cdecl=__attribute__((cdecl))", "-o", exe,
         os.path.join(SRC, "check.c"), os.path.join(SRC, "engine.c"),
         os.path.join(EXE_DIR, "src", "LDR", "Specif", "U_script.c"),
         os.path.join(EXE_DIR, "src", "LDR", "Specif", "U_files.c"),
         os.path.join(EXE_DIR, "src", "MMG", "SNA_file.c")] + GAM_C)
    return exe


def in_range(images):
    """Per image, the addresses of the dwords whose value is in one of the images."""
    def inside(v):
        return any(base <= v < base + len(data) for base, data in images)
    out = []
    for base, data in images:
        out.append({base + o for o in range(0, len(data) - 3, 4)
                    if inside(struct.unpack_from("<I", data, o)[0])})
    return out


def check_conv(images, data, slots, ranges, after, conv, owners):
    """The conversion: image bytes, its slots, every slot's value. Returns (ok, text)."""
    kinds = visit_kinds()
    names = {v: n for n, v in kinds.items()}
    by_value = {kinds[n]: m for n, m in MOVES.items()}
    copies = {kinds[n]: m for n, m in COPIES.items()}
    base = images[3][0]
    starts = [r[1] for r in ranges]
    bad = []

    def raw(addr, size):
        for i in range(3):
            b0, d0 = images[i][0], data[i]
            if b0 <= addr and addr + size <= b0 + len(d0):
                return d0[addr - b0:addr - b0 + size]
        return None

    def redirect(v):
        k = bisect.bisect_right(starts, v) - 1
        if k < 0:
            return v
        kind, old, count, new = ranges[k]
        osize, nsize, moves = by_value[kind]
        index, offset = divmod(v - old, osize)
        if index >= count:
            return v
        if offset == 0:
            # a pointer to the structure: the copy's start, whatever its first field becomes
            return new + index * nsize
        for mo, mn, ms in copies[kind]:
            if mo <= offset < mo + ms:
                return new + index * nsize + mn + offset - mo
        bad.append("value %08x at a dropped field" % v)
        return v

    zero_kinds = {kinds[n]: z for n, z in DROPPED_ZERO.items()}
    for kind, old, count, new in ranges:
        if kind not in zero_kinds:
            continue
        osize = by_value[kind][0]
        for (start, end, ones), e in ((z, e) for z in zero_kinds[kind] for e in range(count)):
            for o in range(start, end, 4):
                n = min(4, end - o)
                v = raw(old + e * osize + o, n)
                if v is not None and v != (struct.pack("<I", 0x3F800000) if o in ones else bytes(n)):
                    bad.append("%s %08x: dropped dword +%x not empty" % (names[kind], old + e * osize, o))
    entries = {}
    want = bytearray(images[3][1])

    want_slots = {}
    for kind, old, count, new in ranges:
        osize, nsize, moves = by_value[kind]
        for e in range(count):
            for m in moves:
                if m[0] == "next":
                    if e + 1 < count:
                        at = new + e * nsize + m[1]
                        want[at - base:at - base + 4] = struct.pack("<I", old + (e + 1) * osize)
                        want_slots[at] = old + (e + 1) * osize
                    continue
                if m[0] == "script":
                    # ("script", Dreamcast number offset, PC offset, Dreamcast type offset)
                    src = raw(old + e * osize + m[1], 4)
                    typ = raw(old + e * osize + m[3], 1)
                    if src is not None and typ is not None:
                        at = new - base + e * nsize + m[2]
                        want[at:at + 4] = struct.pack("<I", script_id(typ[0], struct.unpack("<I", src)[0]))
                    continue
                if m[0] == "entry":
                    # every object table of the family (default and listed) that has the
                    # element: its target must be one and the same
                    fam = owners.get((kind, old), 0)
                    number = struct.unpack("<H", raw(old + e * osize + m[1], 2))[0]
                    lists = []
                    if fam:
                        d = struct.unpack("<I", raw(fam + 0x18, 4))[0]
                        first, n = struct.unpack("<II", raw(fam + 0x1C, 8))
                        lists = ([d] if d else []) + ([first + 0xC * i for i in range(n)] if first else [])
                    # where they differ: the default table's (the console's choice for an
                    # actor in its default table), else the first table's that has one
                    targets = set()
                    ordered = []
                    for lst in lists:
                        table, cnt = struct.unpack("<I", raw(lst, 4))[0], struct.unpack("<H", raw(lst + 8, 2))[0]
                        t = struct.unpack("<I", raw(table + 16 * number + 4, 4))[0] if number < cnt else 0
                        ordered.append((lst == d, t))
                        if t:
                            targets.add(t)
                    entries[len(targets)] = entries.get(len(targets), 0) + 1
                    if targets:
                        t = [t for _, t in ordered if t][0]
                        if len(targets) > 1 and ordered and ordered[0][0] and ordered[0][1]:
                            t = ordered[0][1]
                        at = new + e * nsize + m[2]
                        want[at - base:at - base + 4] = struct.pack("<I", t)
                        want_slots[at] = t
                    continue
                if m[0] == "self":
                    at = new + e * nsize + m[1]
                    want[at - base:at - base + 4] = struct.pack("<I", new + e * nsize + m[2])
                    want_slots[at] = new + e * nsize + m[2]
                    continue
                if m[0] == "const":
                    at = new + e * nsize + m[1]
                    want[at - base:at - base + len(m[2])] = m[2]
                    continue
                if m[0] == "last":
                    anchor = old + e * osize + m[1]
                    src = raw(anchor, 8)
                    first, number = struct.unpack("<II", src) if src else (0, 0)
                    if first and number and any(anchor in slots[i] for i in range(3)):
                        at = new + e * nsize + m[2]
                        want[at - base:at - base + 4] = struct.pack("<I", first + (number - 1) * m[3])
                        want_slots[at] = first + (number - 1) * m[3]
                    continue
                mo, mn, ms = m
                src = raw(old + e * osize + mo, ms)
                if src is None:
                    continue
                at = new - base + e * nsize + mn
                want[at:at + ms] = src
                for k in range(0, ms - 3, 4):
                    a = old + e * osize + mo + k
                    if any(a in slots[i] for i in range(3)):
                        want_slots[new + e * nsize + mn + k] = struct.unpack_from("<I", src, k)[0]
    if bytes(want) != conv:
        # pointer fields hold redirected values: compare the other bytes only
        diff = [o for o in range(len(want)) if want[o] != conv[o]
                and (base + (o & ~3)) not in want_slots]
        if diff or len(want) != len(conv):
            bad.append("conversion image: %d bytes differ (first at +%x)" % (len(diff), diff[0] if diff else 0))
    expect = {}
    for i in range(3):
        b0, d0 = images[i][0], data[i]
        for a in slots[i]:
            expect[(i, a)] = redirect(struct.unpack_from("<I", d0, a - b0)[0])
    for a, v in want_slots.items():
        expect[(3, a)] = redirect(v)
    got = {(i, a): v for i, a, v in after}
    if set(got) != set(expect):
        bad.append("slots after the conversion: %d missing, %d extra"
                   % (len(set(expect) - set(got)), len(set(got) - set(expect))))
    # the links, apart from the redirection rule: a next brother is the next copy's start, an
    # anchor's last element the start of a copy of the anchor's kind of element
    starts_new = {}
    for kind, old, count, new in ranges:
        for e in range(count):
            starts_new[new + e * by_value[kind][1]] = kind
    links_bad = 0
    for kind, old, count, new in ranges:
        osize, nsize, moves = by_value[kind]
        for m in moves:
            if m[0] == "next":
                for e in range(count - 1):
                    if got.get((3, new + e * nsize + m[1])) != new + (e + 1) * nsize:
                        links_bad += 1
            elif m[0] == "last":
                for e in range(count):
                    v = got.get((3, new + e * nsize + m[2]))
                    if v is not None and v not in starts_new:
                        links_bad += 1
    if links_bad:
        bad.append("%d list links not at a copy's start" % links_bad)

    wrong = [k for k in expect if k in got and got[k] != expect[k]]
    if wrong:
        bad.append("%d slot values wrong (first %d %08x: %08x, want %08x)"
                   % (len(wrong), wrong[0][0], wrong[0][1], got[wrong[0]], expect[wrong[0]]))
    per = {}
    for kind, old, count, new in ranges:
        per[kind] = per.get(kind, 0) + count
    text = "converted " + ", ".join("%s %d" % (names[k][len("eVisit"):], c) for k, c in sorted(per.items()))
    if entries:
        text += "; event entries resolved %d, none %d, ambiguous %d (left 0)" % (
            entries.get(1, 0), entries.get(0, 0), sum(v for k, v in entries.items() if k > 1))
    return not bad, text + ("" if not bad else "; " + "; ".join(bad))


def check_level(exe, d, level, language):
    conv_path = os.path.join(OUT, level + ".conv")
    p = subprocess.run([exe, d, level, language, conv_path], capture_output=True, text=True)
    images, slots, walk, reloc, conv = {}, [set(), set(), set(), set()], None, None, None
    ranges, after = [], []
    for line in p.stdout.splitlines():
        f = line.split()
        if f[0] == "I":
            images[int(f[1])] = (int(f[2], 16), int(f[3]))
        elif f[0] == "S":
            slots[int(f[1])].add(int(f[2], 16))
        elif f[0] == "W":
            walk = tuple(int(x) for x in f[1:])
        elif f[0] == "K":
            conv = tuple(int(x) for x in f[1:])
        elif f[0] == "C":
            ranges.append((int(f[1]), int(f[2], 16), int(f[3]), int(f[4], 16)))
        elif f[0] == "T":
            after.append((int(f[1]), int(f[2], 16), int(f[3], 16)))
        elif f[0] == "R":
            reloc = tuple(int(x) for x in f[1:])
        elif f[0] == "V":
            pass
        else:
            print("%s: %s" % (level, line))
    if walk is None or reloc is None or conv is None or len(images) != 4:
        print("%s: C exit %d, incomplete output" % (level, p.returncode))
        return False
    paths = (os.path.join(d, "FIX.DAT"), os.path.join(d, level, level + ".DAT"),
             os.path.join(d, "TEXTS", language + ".LNG"))
    data = [bytearray(open(x, "rb").read()) for x in paths]
    # the level's animation events after the fix's, as the console's level loader puts them
    # (level header 10, 11: array, count; fix header 35, 36)
    fix_base, lev_base = images[0][0], images[1][0]
    lev_events, lev_count = struct.unpack_from("<II", data[1], 40)
    fix_events, fix_count = struct.unpack_from("<II", data[0], 4 * 35)
    if lev_count:
        src = lev_events - lev_base
        dst = fix_events + 6 * fix_count - fix_base
        data[0][dst:dst + 6 * lev_count] = data[1][src:src + 6 * lev_count]
    # the sound references the console resolves at load (FIX.TMP: the pairs, their count at fix
    # header 40; LEVEL.TMP: pairs at header +8, count at +12) are NULL without the Dreamcast sound
    fix_tmp = open(os.path.join(d, "FIX.TMP"), "rb").read()
    lev_tmp = open(os.path.join(d, level, level + ".TMP"), "rb").read()
    pairs = [struct.unpack_from("<I", fix_tmp, 8 * i)[0]
             for i in range(struct.unpack_from("<I", data[0], 4 * 40)[0])]
    first, count = struct.unpack_from("<II", lev_tmp, 8)
    pairs += [struct.unpack_from("<I", lev_tmp, first + 8 * i)[0] for i in range(count)]
    for slot in pairs:
        i = 0 if fix_base <= slot < fix_base + len(data[0]) else 1
        data[i][slot - images[i][0]:slot - images[i][0] + 4] = bytes(4)
    data = [bytes(x) for x in data]
    want = in_range([(images[i][0], data[i]) for i in range(3)])
    ok = walk[1] == 0 and walk[2] == 0 and reloc[1] == 0 and p.returncode == 0
    owners = {(int(f[1]), int(f[2], 16)): int(f[4], 16) for f in (x.split() for x in p.stdout.splitlines())
              if f[0] == "V" and len(f) > 4}
    ok_conv, conv_text = check_conv(images, data, slots, ranges, after, open(conv_path, "rb").read(), owners)
    conv_text += ("; %d redirected (%d at the structure after an array), %d at a dropped field, "
                  "%d overlaps" % (conv[3], conv[5], conv[4], conv[6]))
    ok_conv = ok_conv and conv[4] == 0 and conv[6] == 0
    # the console's own list of script nodes (LEVEL.TMP: 0x10, count, ..., then the node
    # addresses, whose function field it fills at load) against the nodes the walk found
    tmp = open(os.path.join(d, level, level + ".TMP"), "rb").read()
    count = struct.unpack_from("<I", tmp, 4)[0]
    listed = set(struct.unpack_from("<%dI" % count, tmp, 16))
    node_kind = visit_kinds()["eVisitNodes"]
    walked = {old + 12 * i for kind, old, n, new in ranges if kind == node_kind for i in range(n)}
    conv_text += "; nodes vs %s.TMP: %d / %d" % (level, len(walked & listed), len(listed))
    if walked != listed:
        conv_text += " (%d not walked, %d not listed)" % (len(listed - walked), len(walked - listed))
        ok_conv = False
    # every behaviour the walk met (through models, nodes, design variables) is rebuilt, in
    # its array or alone
    rebuilt = (visit_kinds()["eVisitBehaviourArray"], visit_kinds()["eVisitBehaviour"])
    elements = {old + 16 * i for kind, old, n, new in ranges if kind in rebuilt for i in range(n)}
    met = {int(f[2], 16) for f in (x.split() for x in p.stdout.splitlines())
           if f[0] == "V" and int(f[1]) == visit_kinds()["eVisitBehaviour"]}
    conv_text += "; behaviours rebuilt %d / %d" % (len(met & elements), len(met))
    ok_conv = ok_conv and met <= elements
    # likewise every state and object table the walk met, and every matrix (free, or the one
    # inline in a 3D data at +0x18)
    for single, arrays, size in (("eVisitState", ("eVisitStateArray",), 0x20),
                                 ("eVisitMatrix", ("eVisitMatrix",), 0x68),
                                 ("eVisitLight", ("eVisitLight",), 0xF8),
                                 ("eVisitTextureInfo", ("eVisitTextureInfo",), 0x1C),
                                 ("eVisitObjectList", ("eVisitObjectListArray", "eVisitObjectList"), 0xC)):
        rebuilt = {visit_kinds()[n] for n in arrays}
        elements = {old + size * i for kind, old, n, new in ranges if kind in rebuilt for i in range(n)}
        if single == "eVisitMatrix":
            elements |= {old + 0x18 for kind, old, n, new in ranges if kind == visit_kinds()["eVisit3dData"]}
        met = {int(f[2], 16) for f in (x.split() for x in p.stdout.splitlines())
               if f[0] == "V" and int(f[1]) == visit_kinds()[single]}
        conv_text += "; %s rebuilt %d / %d" % (single[len("eVisit"):], len(met & elements), len(met))
        ok_conv = ok_conv and met <= elements
    # every animation's events (the array at +4, count at +0x1A) are rebuilt, whichever
    # structure the walk met the animation through
    ev_kind = visit_kinds()["eVisitAnimEvents"]
    rebuilt_ev = {old for kind, old, n, new in ranges if kind == ev_kind}

    def rd32(addr):
        for i in range(3):
            b0, d0 = images[i][0], data[i]
            if b0 <= addr and addr + 4 <= b0 + len(d0):
                return struct.unpack_from("<I", d0, addr - b0)[0]
        return 0
    anims = [int(f[2], 16) for f in (x.split() for x in p.stdout.splitlines())
             if f[0] == "V" and int(f[1]) == visit_kinds()["eVisitAnim3d"]]
    with_events = [a for a in anims if rd32(a + 4) and (rd32(a + 0x18) >> 16) & 0xFF]
    missed = [a for a in with_events if rd32(a + 4) not in rebuilt_ev]
    conv_text += "; animation events rebuilt %d / %d" % (len(with_events) - len(missed), len(with_events))
    ok_conv = ok_conv and not missed
    ok = ok and ok_conv
    parts = []
    for i, name in ((0, "fix"), (1, "level"), (2, "texts")):
        missing, extra = want[i] - slots[i], slots[i] - want[i]
        ok = ok and not missing and not extra
        parts.append("%s %d / %d%s" % (name, len(slots[i] & want[i]), len(want[i]),
                                       " (%d not reached, %d outside)" % (len(missing), len(extra))
                                       if missing or extra else ""))
    print("%s: %s; %d anomalies, %d unaligned; %s; relocated %d, %d wrong: %s"
          % (level, ", ".join(parts), walk[1], walk[2], conv_text, reloc[0], reloc[1],
             "ok" if ok else "FAILED"))
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("dcdata")
    ap.add_argument("levels", nargs="*", default=["MENU", "MORB_00"])
    ap.add_argument("--language", default="ENGLISH")
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    exe = build_check()
    results = [check_level(exe, a.dcdata, lv, a.language) for lv in a.levels]
    sys.exit(0 if all(results) else 1)


if __name__ == "__main__":
    main()
