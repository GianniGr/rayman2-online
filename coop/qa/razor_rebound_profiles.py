"""Verify retail PC script paths, not a particular player's participation.

python -B -m qa.razor_rebound_profiles [path/to/Data/World/Levels]
"""
import argparse
import json
from pathlib import Path
import struct

from combat import check_rhop
from qa.grapple_script import ROOT, matches, read_level, require


def pointers(data, pairs):
    for offset, expected in pairs:
        require(struct.unpack_from("<I", data, offset)[0] == expected,
                f"Unexpected retail reference at {offset:#x}")


def projectile(data):
    # Fix.sna: the model's second intelligence, mask 1, list element 0.
    require(data.startswith(b"Alw_Projectile_Rayman\0", 0x1496C) and
            struct.unpack_from("<III", data, 0x1491C) == (5, 5, 5), "Wrong projectile")
    pointers(data, ((0x147C8, 0x1B6A60), (0x147D0, 0x1B6C34), (0x14AF0, 0x22CE40C),
                    (0x6FFE4D, 0x22CE424), (0x6FFE65, 0x22CEA1C), (0x70045D, 0x22CEA30),
                    (0x70047D, 0x22CF450), (0x700E91, 0x22CF458)))
    matches(data, 0x701209, (4, 22), (11, 19), (12, 1), (17, 1))
    matches(data, 0x701299, (2, 11), (11, 18), (3, 50), (11, 19), (12, 0),
            (2, 24), (11, 18), (4, 232), (12, 10), (12, 0),
            (2, 24), (11, 18), (4, 233), (12, 10), (12, 0), (3, 151), (11, 13),
            (2, 24), (11, 18), (4, 234), (12, 10), (12, 0), (11, 5),
            (39, 0x22D18B0), (4, 139), (0, 11))


def bomb(data):
    require(data.startswith(b"Alw_Bombe_rhop\0", 0x3439) and
            struct.unpack_from("<III", data, 0x33E9) == (13, 15, 15), "Wrong bomb")
    pointers(data, ((0x3295, 0x7E53308), (0x329D, 0x7E536C0), (0x37A1, 0x7905878),
                    (0xE9353, 0x7905890), (0xE936B, 0x7905B90), (0xE966B, 0x7905BA4),
                    (0xE9697, 0x7906180), (0xE9C5B, 0x7906188),
                    (0xED797, 0x790FD18), (0xF37FB, 0x79104F0)))
    # Shell 19, rule 3: generate the Always, set bomb mode and linked shell.
    matches(data, 0xF4063, (2, 11), (11, 8), (3, 66), (23, 0x7E531B0))
    matches(data, 0xF40B3, (0, 0), (1, 49), (11, 8), (0, 8),
            (2, 11), (2, 12), (2, 25), (35, 0x7905890), (11, 8), (11, 8), (12, 1),
            (2, 11), (2, 12), (2, 25), (35, 0x7905890), (11, 8), (11, 9), (0, 11))
    # Initialization also polls the collider, but clears the return flag.
    matches(data, 0xE9963, (1, 4), (11, 8), (12, 1), (0, 8), (0, 0), (1, 66),
            (0, 8), (2, 11), (11, 21), (12, 0))
    matches(data, 0xE9A4B, (2, 11), (11, 21), (12, 0), (4, 88), (12, 1),
            (4, 69), (28, 0x7905BBC))
    # Intelligence 3: if returning, write to DSG 9. Else HitByCollider
    # latches DSG 21 and reads vector[0] from that same native mailbox.
    matches(data, 0xE9C63, (0, 0), (11, 21), (0, 8), (0, 1), (1, 75), (12, 31))
    for at, kind in ((0xE9DCB, 2), (0xE9E4B, 1), (0xE9EDB, 2), (0xE9F5B, 1), (0xE9F8B, 2)):
        matches(data, at-16, (2, 24), (11, 9), (4, 232), (12, 100), (12, kind))
    matches(data, 0xEA183, (4, 139), (0, 11))
    matches(data, 0xEA293, (0, 9))
    # Incoming arm only: check distance to linked Ray before polling for
    # a counter. These three MainActor writes and the later steering read
    # must address the same hero. The return arm uses the shell link.
    ray = (23, 0x1A22D8)
    matches(data, 0xEA29B, (2, 11), (11, 13), (2, 17), (2, 16), (2, 12), ray,
            (9, 0), (16, 0), (13, 0), (13, 0), (13, 0xBF000000), (9, 0))
    matches(data, 0xEA333, (1, 6), (3, 184), (11, 13), (13, 0x40000000), (0, 8),
            (2, 24), (0, 12), (4, 233), (12, 100), (12, 0), (9, 2),
            (2, 24), (0, 12), (4, 232), (12, 100), (12, 0),
            (2, 24), (0, 12), (4, 234), (12, 100), (12, 0), (13, 0x40400000))
    matches(data, 0xEA943, (2, 11), (11, 17), (3, 2), ray, (4, 165), (3, 32), (11, 17),
            (13, 0xC0000000), (13, 0x40000000))
    matches(data, 0xEA5C3, (0, 0), (1, 66), (0, 8), (4, 115), (30, 0x77C8EE0),
            (2, 11), (11, 21), (12, 1), (4, 72), (24, 0x7E533F8),
            (2, 11), (11, 22), (2, 18), (3, 151), (3, 206), (12, 0), (12, 60),
            (2, 23), (11, 22), (12, 0), (4, 182), (11, 22))
    nodes = range(0xE9C63, 0xEA9BB, 8)
    for kind, value, sites in ((23, ray[1], [0xEA2C3, 0xEA95B]),
                               (0, 12, [0xEA363, 0xEA393, 0xEA3BB]),
                               (1, 66, [0xEA5CB]), (3, 206, [0xEA633]),
                               (11, 21, [0xE9C6B, 0xEA5F3])):
        require([i for i in nodes if data[i+7] == kind and
                 struct.unpack_from("<I", data, i)[0] == value] == sites,
                "Ambiguous bomb return branch")


def shell(data):
    # Equal(type,1) enters the evasion arm. Check the depth of Else
    # and SubHitPoints, not just the occurrence of both in one behavior.
    for hit, sub in ((0xED8A3, 0xEDBDB), (0xEE747, 0xEEA7F), (0xF15DF, 0xF1917),
                     (0xF318B, 0xF34C3), (0xF380B, 0xF3B43)):
        matches(data, hit, (1, 66), (0, 8), (2, 11), (11, 21), (3, 205),
                (0, 0), (1, 4), (11, 21), (12, 1), (0, 8))
        other = hit + 0x1B8
        matches(data, other, (0, 9))
        matches(data, sub, (4, 5), (0, 11), (12, 2), (2, 9), (11, 34))
        require(data[hit+40+6] == data[hit+72+6] == data[other+6] == 2 and
                data[sub+6] == 3 and all(data[i+6] > 2 for i in range(other+8, sub, 8)),
                f"Subtraction outside non-type-1 branch at {sub:#x}")


def verify(levels):
    projectile(read_level(levels, "Fix.sna"))
    data = read_level(levels, check_rhop.NAME, check_rhop.KNOWN)
    check_rhop.verify(data)
    bomb(data)
    shell(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", type=Path, nargs="?")
    levels = parser.parse_args().levels
    if levels is None:
        config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
        levels = Path(config["gog"]).parent / "Data/World/Levels"
    verify(levels)
    print("PASS retail scripts: projectile -> returning bomb -> type 2 shell damage.")
    print("Runtime callbacks are required to identify a shooter.")
