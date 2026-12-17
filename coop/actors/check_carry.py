"""Verify PC carry script operands on local data with python -B -m actors.check_carry.

These are static predicates. A native trace must still establish which hero
was resolved at run time, whether contact passed and whether the copy worked.
"""
import json
from pathlib import Path
import struct

from campaign import morb_profiles
from qa.grapple_script import KNOWN, ROOT, matches, read_level, require


FILES = {
    morb_profiles.NAME: morb_profiles.SHA256,
    "Bast_22/Bast_22.sna": KNOWN["Bast_22/Bast_22.sna"],
    "Cask_30/Cask_30.sna": "a5a1956bfc85cb46810c8ac7cd4872afc5620637cfefc5e3737febb84af12eb9",
    "Cask_10/Cask_10.sna": "586aa5d94c932b95a34c616809670114fcf44dbd06742a38b6686034889730b0",
    "Water_10/Water_10.sna": "2b79556f631b7d3c46b9188eacb53ab1199fface76334f6d311de0260dd9fbcc",
    "Vulca_10/Vulca_10.sna": "fcc77e18f0084bf26b2781e57f716ac49535a1c445c8ae788ba1cb4aea315104",
}
# Level, one-based ID, instance, StandardGame, ground contact, module copy,
# barrel-only distance test. Offsets apply only to the exact files above.
ITEMS = (
    ("Bast_22", 21, b"OLP_Tonneau_Machine", 0x4EBD, 0xA69D3, 0xA6893, 0xA61CF),
    ("Cask_30", 23, b"ZOR_TonoDebut", 0x50D1, 0xEAEDF, 0xEAD9F, 0xEA6DB),
    ("Cask_30", 24, b"TonoRepaire", 0x6081, 0xEAEDF, 0xEAD9F, 0xEA6DB),
    ("Cask_30", 25, b"TonoFin", 0x665D, 0xEAEDF, 0xEAD9F, 0xEA6DB),
    ("Cask_10", 40, b"TonoFin", 0x7AD5, 0xC0547, 0xC0407, 0xBFD43),
    ("Cask_10", 41, b"TonoPoto", 0x8A7D, 0xC0547, 0xC0407, 0xBFD43),
    ("Cask_10", 42, b"TonoDebut", 0x9059, 0xC0547, 0xC0407, 0xBFD43),
    ("Morb_10", 71, b"XAP_BNT_TonneauFusee_I1", 0x154AD, 0x15D603, 0x15D4C3, 0x15CDFF),
    ("Water_10", 94, b"STH_SUN_magic_key_I2", 0x1B539, 0x123153, 0x12263F, None),
    ("Vulca_10", 24, b"OLD_SUN_magic_key_I1", 0x68B1, 0xD365B, 0xD2B47, None),
)


def item(data, level, uid, name, standard, contact, module, distance):
    require(struct.unpack_from("<I", data, standard + 8)[0] + 1 == uid and
            data.startswith(name + b"\0", standard + 80), f"Unexpected {level} actor {uid}")
    # PC nodes in AI/DefType.h. A PersoRef names an engine object, not a
    # keyword. The file operand is never used as a pointer by the patch.
    linked, me = (23, 0x1A22D8), (0, 11)
    if distance:
        family, model = {"Bast_22": (16, 20), "Cask_10": (19, 28), "Cask_30": (15, 20),
                         "Morb_10": (11, 35)}[level]
        require(struct.unpack_from("<II", data, standard) == (family, model),
                f"Unexpected barrel family or model in {level} actor {uid}")
        # DistanceToPerso(linked) < 3, then IsInComport(Me, ...).
        matches(data, distance - 8, (1, 6), (3, 3), linked, (13, 0x40400000), (1, 68), me)
    matches(data, contact, (1, 15), me, (12, 1), linked, (12, 1))
    then = contact + 5 * 8
    if distance:
        # The barrel excludes riders before assigning the carry request.
        matches(data, then, (1, 2), (2, 24), linked, (1, 104), me)
        then += 5 * 8
    # The same literal receives DSG 80 = 2 and DSG 59 = Me.
    matches(data, then, (0, 8), (2, 11), (2, 12), linked, (11, 80), (12, 2),
            (2, 11), (2, 12), linked, (11, 59), me)
    if distance:
        matches(data, then + 11 * 8, (0, 9), (2, 11), (2, 12), linked, (11, 80), (12, 0))
    matches(data, module, (4, 158), linked, (18, 14))
    print(level, uid, "linked channel 1, carry fields 80/59, module 14")


def machine(data):
    """Follow a thrown barrel through the normal impact and reuse scripts."""
    def word(offset):
        return struct.unpack_from("<I", data, offset)[0]

    # Generator 20's current and initial DSG 0 name the same wrapper as
    # barrel 21. It reactivates that actor only while inactive and valid.
    require(data.startswith(b"OLP_Generateur_Tonneau_Machine\0", 0x4329 + 80)
            and word(0x4329 + 8) == 19 and word(0xA4C6B) == word(0xA4873)
            == word(0x4EBD + 12) == 0x7AC1408 and word(0x71AF4) == 0x7E54C84,
            "Unexpected machine generator or barrel reference")
    matches(data, 0xA49AF, (4, 341), (12, 10), (4, 69), (28, 0x7909228))
    matches(data, 0xA49E3, (0, 0), (1, 0), (1, 2), (1, 76), (11, 0),
            (1, 49), (11, 0), (0, 8), (4, 200), (11, 0), (11, 1))
    matches(data, 0xA49E3 + 23 * 8, (4, 68), (11, 0), (28, 0x790A400),
            (4, 67), (11, 0), (28, 0x79097A4), (4, 84), (11, 0))
    # Held barrel reflex 2 uses the linked hero's sight and collider vector.
    matches(data, 0xA5C0F + 10 * 8, (4, 433), (2, 24), (23, 0x1A22D8), (3, 163),
            (2, 11), (11, 5), (3, 52), (3, 206), (12, 0))
    matches(data, 0xA5EDF, (4, 176), (11, 5), (2, 11), (11, 6), (3, 60))
    # Flight behavior 2 explodes on collision or after two seconds. If the
    # generated effect is ours, DSG 1 selects its active collider branch.
    matches(data, 0xA4F1B, (0, 0), (1, 1), (1, 2), (1, 29), (1, 48),
            (11, 6), (12, 2000), (0, 8), (39, 0x790AD6C))
    matches(data, 0xA6AC7 + 16 * 8, (2, 11), (11, 7), (3, 66), (23, 0x7E50034),
            (9, 0), (0, 0), (1, 57), (11, 7), (0, 8), (2, 11), (2, 12),
            (2, 25), (35, 0x790003C), (11, 7), (11, 1), (12, 1))
    matches(data, 0xA6CAF, (4, 85), (0, 11))  # DesactivateObject(Me)
    matches(data, 0x9B873 + 12 * 8, (0, 0), (11, 1), (0, 8),
            (2, 11), (11, 3), (3, 60))
    matches(data, 0x9BB53, (0, 1), (1, 48), (11, 3), (12, 500), (0, 8))
    matches(data, 0x9BB53 + 53 * 8, (4, 22), (11, 7), (12, 1), (17, 1))
    # qa.grapple_script verifies the type 5 report and panel transition.
    # The panel then removes itself through KillPerso, independent of HP.
    matches(data, 0xA44CF + 40 * 8, (4, 139), (0, 11))
    print("Bast_22 generator 20 reuses barrel 21, throw generates effect 11, panels remove themselves")


def hero(data):
    # Intelligence 37 (moving) tests only request 1, then clears DSG 80.
    # Intelligence 2 (stationary) also tests the barrel request, type 2.
    check = (39, 0x22916A8)
    matches(data, 0x6BDE11, (2, 11), (11, 37), (12, 1), check, (2, 11), (11, 80), (12, 0))
    matches(data, 0x6B3129, (2, 11), (11, 37), (12, 1), check,
            (2, 11), (11, 37), (12, 2), check, (2, 11), (11, 80), (12, 0))
    matches(data, 0x6C7E59, (0, 0), (1, 1), (1, 4), (11, 80), (11, 37),
            (1, 6), (11, 80), (13, 0), (0, 8))
    matches(data, 0x6C7F39, (4, 71), (28, 0x2280D30), (28, 0x2290230))
    # Intelligence 29 operates on the hero's own DSG 59. It clears item
    # bit 8 on pickup and restores the bit before a throw.
    for offset, value in ((0x6BB9B9, 0), (0x6BBAC9, 1)):
        matches(data, offset, (2, 24), (11, 59), (4, 174), (12, 8), (12, value))
    matches(data, 0x6BBCB1, (2, 24), (11, 59), (4, 233), (12, 255), (12, 0))
    matches(data, 0x6BBDB1, (1, 45), (14, 0x19912C))
    require(struct.unpack_from("<I4xI", data, 0x6B0AF2 + 16) == (0xF006, 0x39),
            "The primary key for the carry throw action changed")
    print("Hero 37 clears barrel requests, 2 accepts them, carry behavior 29, reflex 13, Space")


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent / "Data/World/Levels"
    hero(read_level(levels, "Fix.sna"))
    for path in FILES:
        data = read_level(levels, path, FILES)
        for spec in ITEMS:
            if spec[0] == path.split("/")[0]:
                item(data, *spec)
        if path == "Bast_22/Bast_22.sna":
            machine(data)
    print("PASS static carry predicates")
