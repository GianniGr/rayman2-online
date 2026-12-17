"""Read-only PC Ski_60 Lum audit: python -B -m world.ski_lum_profiles

Append --evidence buildlogs/evidence/ski-ride-8ig5owdx to verify the archived
pre-fix accounting discrepancy. Behavior IDs are one-based; DSGs are zero-based.
"""
import argparse
import json
from pathlib import Path
import struct
from typing import NamedTuple

from qa.ski_profiles import PROFILES, WORLD, Script, check, image, levels, mind, node, read_level, require


SKI = next(p for p in PROFILES if p.level == "Ski_60")


class Lum(NamedTuple):
    std: int
    uid: int
    name: str
    key: int
    amount: int
    radius: int
    out: int
    taken: int

    def masks(self):
        words = {}
        for key in range(self.key, self.key + self.amount):
            index, bit = divmod(key - 1, 32)
            words[index] = words.get(index, 0) | (1 << bit)
        return words


LUMS = (
    Lum(0x55f9, 26, "DOT_lums_02", 57, 1, 4, 0, 0),
    Lum(0x5811, 27, "DOT_lums_04", 59, 1, 4, 0, 0),
    Lum(0x59fd, 28, "DOT_lums_05", 60, 1, 4, 0, 0),
    Lum(0x5be9, 29, "DOT_lums_06", 56, 1, 4, 0, 0),
    Lum(0x5dd5, 30, "DOT_lums_08", 61, 5, 4, 0, 0),
    Lum(0x5fc1, 31, "DOT_lums_12", 51, 5, 2, 0, 0),
    Lum(0x61ad, 32, "DOT_lums_13", 58, 1, 4, 0, 0),
    Lum(0x11985, 53, "STH_BigLumsJaune_Bombes", 71, 5, 4, 5, 3),
    Lum(0x12549, 56, "MIC_BigLums_Fin", 96, 5, 3, 5, 3),
)


def fixed(data):
    world = Script(data, (0x13ae4, 3, 2, 2, "global"), 2, 770, 68)
    # External actor operands in Ski_60 carry the same +8 bias as Rayman.
    require(world.word(world.ptr(0x13ae4 + 12) + 4) + 8 == WORLD
            and data.startswith(b"World\0", 0x13b58)
            and data.startswith(b"GlobalActorModel\0", 0x13b7c)
            and world.word(0x1b620) == 9 and data.startswith(b"Lums\0", 0x1b69c),
            "Wrong World actor or Lum family")
    for i, layout in ((42, (144, 21, 128)), (43, (756, 1, 0)), (45, (754, 2, 128))):
        require(struct.unpack_from("<3I", data, world.fields + 16*i) == layout,
                f"World[{i}] offset/type/save mismatch")
    for slot in (4, 8):
        buf = world.ptr(world.mem + slot)
        require(struct.unpack_from("<2I", data, buf + 144) == (5, 45)
                and data[buf + 754] == 255, "Wrong ownership array or initial ordinal")


def instances(data):
    # All occurrences of the family/model pair in this pinned image must
    # resolve as real StandardGames, including the inactive ones.
    require(data.count(struct.pack("<2I", 9, 22)) == len(LUMS)
            and data.startswith(b"CHR_lums_basic\0", 0x5671), "Unexpected Ski_60 Lum roster")
    require(struct.unpack_from("<4I", data, 0x1aa5) == (9, 13, 13, 0)
            and data[0x1aa5 + 41] & 0x10 and data.startswith(b"Alw_Lums_Model\0", 0x1b1d),
            "Expected separate Always template")
    for lum in LUMS:
        actor = (lum.std, lum.uid, 9, 22, lum.name)
        s = Script(data, actor, 2, 22, 7)
        p, w = s.ptr, s.word
        m = mind(data, p, actor)
        ai = p(m + 4)
        require(struct.unpack_from("<2I", data, lum.std + 16) == (lum.out, lum.taken)
                and data[lum.std + 41] == 0x0a and data[lum.std + 50] == 2,
                f"#{lum.uid}: reset or misc flags")
        require(s.model == 0xb3e37 and p(ai) == s.model and p(s.mem) == s.model + 8
                and not w(m + 8) and not w(s.model + 4) and not w(s.model + 12)
                and p(ai + 8) == p(s.intel + 8) == s.table == 0xb3f33,
                f"#{lum.uid}: wrong model, schema or initial behavior")
        require(p(s.mem + 4) != p(s.mem + 8), f"#{lum.uid}: aliased buffers")
        for slot in (4, 8):
            # Physical order: d0, d1, d2, d3, d6, d5, d4.
            values = struct.unpack_from("<ifIiiBB", data, p(s.mem + slot))
            require(values == (1, lum.radius, 0x7ac5ad0, lum.key, 0, 0, int(lum.amount == 5)),
                    f"#{lum.uid}: wrong initial or current DSG values")
        if lum.uid == 53:
            subject = s
    for i, (offset, kind) in enumerate(((0, 5), (4, 7), (8, 9), (12, 5), (21, 0), (20, 2), (16, 5))):
        require(struct.unpack_from("<4I", data, subject.fields + 16*i) == (offset, kind, 0, 4),
                f"Lum d{i}: wrong offset/type/save/init")
    return subject


def rules(s):
    data = s.data
    init, enter, take = s.rule(1), s.rule(1, 2), s.rule(2)
    require((init, enter, take) == (0xb3f5b, 0xb40e7, 0xb412b)
            and (data[s.table + 8], data[s.table + 20]) == (2, 1), "Wrong Lum rules")
    # I1 tests only the base key, even for bundles. KillPerso(Me) if owned.
    check(data, init + 23*8, (2, 0, 0), (3, 1, 4), (4, 11, 0), (4, 12, 1), (2, 0, 8),
          (3, 0, 0), (4, 3, 248), (5, 2, 12), (6, 23, WORLD), (6, 11, 42), (5, 11, 3),
          (3, 0, 8), (4, 4, 139), (5, 0, 11), (3, 0, 0), (4, 11, 4), (3, 0, 8),
          (4, 4, 72), (5, 24, 0x1bdc2c), (3, 0, 9), (4, 4, 72), (5, 24, 0x1bd99c))
    check(data, enter, (1, 4, 341), (2, 12, 2), (1, 4, 88), (2, 12, 1),
          (1, 4, 69), (2, 28, s.target(2)), (0, 8, 0))
    # MainActor.DistanceToPersoCenter(Me) < d1, then d0 == 1.
    check(data, take, (1, 0, 0), (2, 1, 6), (3, 2, 24), (4, 0, 12), (4, 3, 10),
          (5, 0, 11), (3, 11, 1), (1, 0, 8), (2, 0, 0), (3, 1, 4),
          (4, 11, 0), (4, 12, 1), (2, 0, 8))
    # Bundle: d5 = 0; Loop(5) SetBooleanInArray(W42,d3+d5,1); d5++;
    # EndLoop; W45 += 5; W43 -= 5. The else branch sets one key.
    check(data, take + 29*8, (3, 0, 0), (4, 11, 4), (3, 0, 8),
          (4, 2, 11), (5, 11, 5), (5, 12, 0), (4, 4, 76), (5, 12, 5),
          (4, 4, 351), (5, 2, 12), (6, 23, WORLD), (6, 11, 42), (5, 2, 0),
          (6, 11, 3), (6, 11, 5), (5, 12, 1), (4, 2, 9), (5, 11, 5), (4, 4, 77),
          (4, 2, 5), (5, 2, 12), (6, 23, WORLD), (6, 11, 45), (5, 12, 5),
          (4, 2, 6), (5, 2, 12), (6, 23, WORLD), (6, 11, 43), (5, 12, 5),
          (3, 0, 9), (4, 4, 351), (5, 2, 12), (6, 23, WORLD), (6, 11, 42),
          (5, 11, 3), (5, 12, 1), (4, 0, 0), (5, 1, 4), (6, 11, 3), (6, 12, 1014))
    check(data, take + 97*8, (4, 0, 9), (5, 2, 9), (6, 2, 12), (7, 23, WORLD),
          (7, 11, 45), (5, 2, 10), (6, 2, 12), (7, 23, WORLD), (7, 11, 43))
    # On a miss, yellow Lums can play an idle sound and advance d6.
    check(data, take + 210*8, (2, 0, 1), (3, 1, 4), (4, 11, 0), (4, 12, 4),
          (2, 0, 8), (3, 4, 139), (4, 0, 11), (1, 0, 9))
    check(data, take + 226*8, (2, 0, 9), (3, 0, 0), (4, 1, 4), (5, 11, 0),
          (5, 12, 1), (3, 0, 8), (4, 0, 0), (5, 1, 48), (6, 11, 6), (6, 12, 7000),
          (4, 0, 8), (5, 4, 115), (6, 30, 0x78177c0), (5, 2, 11), (6, 11, 6),
          (6, 2, 0), (7, 3, 60), (7, 3, 20), (8, 12, 3000), (8, 12, 5000), (0, 8, 0))
    for field, sites in ((5, [33, 43, 46]), (6, [234, 240])):
        require([i for i in range(246) if node(data, take + i*8)[1:] == (11, field)] == sites,
                f"Unexpected I2 references to d{field}")


def verify(base=None):
    base = levels() if base is None else Path(base)
    fixed(read_level(base, "Fix.sna"))
    rules(instances(image(base, SKI)))
    return LUMS


def historical(folder):
    """Reproduce the old missing credit; this is not a pass criterion for a new build."""
    from qa.shell_flight import host_frames, rows

    route = json.loads((folder / "route.json").read_text())
    require((route["mode"], route["test"], route["level"], route["sna"], route["ticks"])
            == ("direct", "recovery", SKI.level, SKI.digest, 2050), "Wrong historical capture")
    arm = folder / "neutral"
    trace, = arm.glob("*.trace")
    require([r for r in rows(trace) if r[0] == "EDGE" and r[3] == "53"]
            == ["EDGE 593 Ski_60 53 9 22 0 1 2".split()], "Missing #53 I1 to I2")
    require(list(rows(trace.with_suffix(".pickup.log"))) ==
            ["TAKEN_OR_DEAD Ski_60 795 53 Lums 1 1 3".split()], "Wrong pickup receipt")
    require(trace.with_suffix(".credit.log").read_text().splitlines() == [
        "CONTACT Ski_60 795 53 1 1 1 1 0 -1", "TYPES 0 5 0 0 0 0",
        "VAR 0 0 4 0 1 1", "VAR 0 3 4 0 71 71", "VAR 0 4 1 0 1 1",
        "VAR 0 5 1 0 0 5", "VAR 0 6 4 0 17371 17371", "TYPES 3 5 5 0 1 2",
        "VAR 3 43 1 0 50 45", "VAR 3 45 1 128 255 4"], "Wrong pre-fix credit trace")
    frames = host_frames(arm)
    require(len(frames) == route["ticks"], "Incomplete historical timeline")
    empty = [0]*32 + [12, 12] + [0]*11
    earned = empty.copy()
    for index, mask in next(l for l in LUMS if l.uid == 53).masks().items():
        earned[index] |= mask
    for t, f in frames.items():
        taken = t >= 795
        require(list(map(int, f["CELLS"])) == (earned if taken else empty)
                and f["FLAGS"] == ["0", "0", "4" if taken else "255", "0", "0", "0", "0"]
                and f["CREDIT"] == ["1" if taken else "0", "0", "-1"],
                f"Wrong pre-fix accounting at {t}")
        if t >= 593:
            actor, = (a.split(",") for a in f["WORLD"][4:] if a.startswith("53,"))
            require(actor[1:3] == ["Lums", "CHR_lums_basic"]
                    and int(actor[3]) & 0x15 == (1 if taken else 4), f"Wrong #53 state at {t}")
    for seat in range(1, 5):
        stream = rows(arm / f"p{seat}.log")
        require(next(stream) == ["ID", str(seat)], "Wrong socket ID")
        worlds = (r for r in stream if r[0] == "WORLD")
        for t, f in frames.items():
            require(next(worlds, None) == ["WORLD", str(t), *f["WORLD"]],
                    f"P{seat} WORLD mismatch at {t}")
        require(next(worlds, None) is None, f"Extra P{seat} WORLD")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence", type=Path)
    args = parser.parse_args()
    for lum in verify():
        bits = " ".join(f"W42[{i}]={mask:#x}" for i, mask in lum.masks().items())
        print(f"PASS Ski_60 #{lum.uid} {lum.name}: key={lum.key} amount={lum.amount} "
              f"radius={lum.radius} reset={lum.out}/{lum.taken} {bits}")
    if args.evidence:
        historical(args.evidence)
        print("Reproduced pre-fix tick 795: #53 granted five, CREDIT reported 1 0 -1")
