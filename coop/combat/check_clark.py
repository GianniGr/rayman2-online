"""Verify Morb_20 Clark's contact, damage and completion branches on local PC data."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


NAME = "Morb_20/Morb_20.sna"
KNOWN = {NAME: "44bf6035fe6d8be89fe68d15484c89a59a870423adfba52010f5e4b93f3bf4aa"}


def verify(data):
    require(struct.unpack_from("<III", data, 0x2641) == (13, 15, 15) and
            data.startswith(b"SUN_ThetaClark\0", 0x2691) and
            data.startswith(b"Clark\0", 0x26BD) and
            data.startswith(b"SUN_Clarky\0", 0x26E1), "Unexpected Clark identity")
    # Follow the actor's standard game and brain references to intelligence,
    # then resolve the rule lists of behaviors 1, 5 and 9.
    for offset, pointer in (
            (0x24ED, 0x7E52560), (0x24F5, 0x7E53EB4), (0x3F95, 0x7904EF0),
            (0xA2FB7, 0x7904F08), (0xA2FCF, 0x79050C8), (0xA318F, 0x79050DC),
            (0xA3193, 9), (0xA31A3, 0x790514C), (0xA3213, 0x7905154),
            (0xA31D3, 0x7905894), (0xA395B, 0x79058A0), (0xA395F, 0x79059DC),
            (0xA3203, 0x79066CC), (0xA4793, 0x79066DC), (0xA479B, 0x7906C44)):
        require(struct.unpack_from("<I", data, offset)[0] == pointer,
                f"Unexpected Clark reference at {offset:#x}")
    matches(data, 0xA32A3, (4, 0), (0, 11), (12, 30), (4, 6), (0, 11), (12, 30))
    # A successful zone-1 test precedes the knockback vector calculation
    # and three writes on MainActor. The second rule can switch to 9.
    linked, main = (23, 0x1A22D8), (0, 12)
    matches(data, 0xA3967, (0, 0), (1, 10), (0, 11), (12, 1), linked, (0, 8),
            (2, 11), (11, 7), (2, 17), (2, 24), linked, (3, 0), (3, 210), (18, 3))
    matches(data, 0xA3A0F, (2, 24), main, (4, 233), (12, 100), (12, 0), (11, 7),
            (2, 24), main, (4, 232), (12, 100), (12, 5),
            (2, 24), main, (4, 234), (12, 100), (12, 0), (13, 0x40400000))
    matches(data, 0xA3CB3, (4, 69), (28, 0x790513C))
    # Behavior 9 gates damage on HitByCollider, the 2000 ms timer and type 0.
    matches(data, 0xA47A3, (0, 0), (1, 66), (0, 8), (0, 0), (1, 48), (11, 4),
            (12, 2000), (0, 8), (0, 0), (1, 4), (3, 205), (12, 0), (0, 8))
    matches(data, 0xA4963, (0, 0), (1, 8), (3, 45), (0, 11), (2, 2), (3, 19),
            (3, 207), (12, 0), (12, 5), (13, 0), (0, 8))
    require(tuple(data[0xA4963 + i * 8 + 6] for i in range(11)) ==
            (4, 5, 6, 7, 7, 8, 9, 10, 8, 6, 4), "Unexpected damage expression")
    # The <=0 branch sets array slot 1160 and self bits 16 and 17.
    # A separate rule can switch back to 2. Neither proves a live exit.
    matches(data, 0xA4A83, (4, 351), (2, 12), (23, 0x1B5AD8), (11, 42), (12, 1160), (12, 1))
    matches(data, 0xA4B5B, (4, 174), (12, 16), (12, 1), (4, 174), (12, 17), (12, 1), (0, 9))
    matches(data, 0xA4D93, (4, 69), (28, 0x79050E8))


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    verify(read_level(Path(config["gog"]).parent / "Data/World/Levels", NAME, KNOWN))
    results = json.loads((ROOT / "qa/scale-results.json").read_text(encoding="utf-8-sig"))
    row, = [r for r in results["bosses"] if r["level"] == "Morb_20" and r["wire_id"] == 16]
    require(row["status"] == "verified" and row["family"] == "Clark" and
            row["model"] == "SUN_Clarky" and row["expected"] == [30, 45, 60, 75] and
            [max(values) for values in row["hp_max"]] == row["expected"] and
            min(row["full_hp_frames"]) > 0, "Missing full-health Clark samples")
    print("Morb_20 Clark 16 verified on disk, with recorded full HP tiers 30/45/60/75.")
    print("Contact, credited damage, native completion and exit still require a live visit.")
