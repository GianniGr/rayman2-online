"""Verify the Helic_30 guardian's native pursuit operands on local PC data.

Run python -B -m targeting.check_guardian from the patch kit. The script
identifies an AI read site. Only a host trace can establish its live target.
"""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


NAME = "Helic_30/Helic_30.sna"
KNOWN = {NAME: "dc96c3467751f2ed625bd708b15263d203068bc2d11b0938a5b36f5624067c3d"}
DESTINATION = "Poloc_30/Poloc_30.sna"
KNOWN[DESTINATION] = "826da81a7cad51751ea627bce5708cf499a633712000c2167b235471fbd41558"


def cinematic_exit(data, destination):
    """Verify the cinematic actor, its local map request and the destination World."""
    # Distinguish the upper race intro from the separate lower cinematic.
    # These are level-local initial positions. Only a recording can prove
    # a playable route, an actual landing or a transfer.
    for actor, standard, pose, expected in (
            (25, 0x5E6D, 0x5D69, (-3.71, -81.29, -91.38)),
            (27, 0x65DD, 0x64D9, (-1.45, -84.13, -90.87)),
            (28, 0x7235, 0x7131, (-7.15, -43.74, -90.58)),
            (29, 0x75A9, 0x74A5, (-7.58, -42.93, -39.03)),
            (31, 0x7C61, 0x7B5D, (-27.29, -79.79, -55.1))):
        require(struct.unpack_from("<I",data,standard+8)[0] == actor-1 and
                tuple(round(v,2) for v in struct.unpack_from("<fff",data,pose+4)) == expected,
                f"Unexpected cinematic reference point for actor {actor}")
    require(struct.unpack_from("<III", data, 0x65DD) == (18, 22, 26) and
            data.startswith(b"NIK_Ray_Helic30\0", 0x662D), "Unexpected cinematic actor 27")
    # Follow the actor's standard game and brain references. Intelligence 1
    # immediately switches to 2, whose first rule handles cinematic messages.
    for offset, pointer in ((0x6489, 0x7E564FC), (0x6491, 0x7E56FC8),
                            (0x70A9, 0x791A958), (0x7B3CB, 0x791A970),
                            (0x7B3E3, 0x791AA18), (0x7B48B, 0x791AA2C),
                            (0x7B48F, 2), (0x7B49F, 0x791AA48),
                            (0x7B4BB, 0x791AA50), (0x7B4AB, 0x791AA6C), (0x7B4DF, 0x791AA74)):
        require(struct.unpack_from("<I", data, offset)[0] == pointer,
                f"Unexpected actor 27 reference at {offset:#x}")
    matches(data, 0x7B4C3, (4, 69), (28, 0x791AA38))
    matches(data, 0x7B4E7, (2, 11), (11, 0), (3, 46), (0, 11))
    matches(data, 0x7B89F, (0, 0), (1, 4), (11, 0), (12, 99), (0, 8),
            (4, 86), (20, 0x791AE70))
    require(tuple(data[0x7B89F + 8*i + 6] for i in range(7)) == (12, 13, 14, 14, 12, 13, 14)
            and data.startswith(b"poloc_30\0", 0x7B8E3), "Unexpected cinematic signal 99")
    require(struct.unpack_from("<III", destination, 0x2A9) == (2, 10, 10) and
            destination.startswith(b"World\0", 0x2F9) and destination.startswith(b"LevelPoloc_30\0", 0x31D),
            "Unexpected Poloc_30 World actor")


def ending(data):
    """Check all three damage branches and the final intelligence on the known PC map."""
    def branch(offset, depths, *tokens):
        matches(data, offset, *tokens)
        require(len(depths) == len(tokens) and
                tuple(data[offset + 8*i + 6] for i in range(len(tokens))) == depths,
                f"Unexpected guardian branch nesting at {offset:#x}")

    # AI_tdstScriptAI points to seven 12-byte AI_tdstComport records.
    # The addresses below belong to this SHA-256-checked PC memory block.
    table, count = struct.unpack_from("<II", data, 0x64BD3)
    require((table, count) == (0x7904174, 7), "Unexpected guardian behavior table")
    recovery, ending = table + 4*12, table + 6*12
    require(struct.unpack_from("<III", data, 0x64C2F) == (0x790666C, 0, 5) and
            struct.unpack_from("<II", data, 0x670E7) == (0x79067EC, 0x7906A48),
            "Missing guardian behavior 7 rules 3 and 4")
    # Behaviors 2, 3 and 4 all increment DSG 12 after subtracting 13
    # from self. Their nested comparison reads that counter, not HP.
    for start in (0x6509B, 0x659E7, 0x6626B):
        branch(start, (1, 2, 3, 1), (0, 0), (1, 75), (12, 29), (0, 8))
        branch(start + 0xC8, (2, 3, 3, 2, 3),
               (4, 5), (0, 11), (12, 13), (2, 9), (11, 12))
        branch(start + 0x230, (2, 3, 4, 4, 2),
               (0, 0), (1, 4), (11, 12), (12, 3), (0, 8))
        branch(start + 0x2E8, (3, 4, 3, 4, 4, 3, 4, 2, 3, 4, 4, 3, 4, 3, 4),
               (4, 11), (12, 1), (2, 11), (11, 10), (12, 250),
               (4, 69), (28, ending), (0, 9), (2, 11), (11, 10), (3, 60),
               (4, 72), (24, 0x7E51E2C), (4, 69), (28, recovery))
    # Rule 3 updates transparency and subtracts 10. Rule 4 tests for
    # zero, then ends with SetBooleanInArray(...,1159,1), KillPerso(Me).
    branch(0x6725F, (1, 2, 3, 1, 2, 2),
           (4, 12), (3, 21), (11, 10), (2, 6), (11, 10), (12, 10))
    branch(0x674BB, (1, 2, 1), (0, 1), (11, 10), (0, 8))
    branch(0x67CDB, (2, 3, 4, 4, 3, 3, 2, 3),
           (4, 351), (2, 12), (23, 0x1B5AD8), (11, 42), (12, 1159), (12, 1),
           (4, 139), (0, 11))
    require(struct.unpack_from("<IHBB", data, 0x67D1B) == (0, 0, 0, 8),
            "Unexpected guardian removal tail")

    # Follow the fixed World actor through its brain to intelligence 5,
    # then resolve that rule's IsValidObject operand back to actor 14.
    # It sets bit 17 on itself without changing behavior or calling a
    # transfer in this rule. The actual exit needs a fresh visit trace.
    require(struct.unpack_from("<III", data, 0x1559) == (2, 12, 12) and
            data.startswith(b"World\0", 0x15A9) and data.startswith(b"LevelHelic_30\0", 0x15CD),
            "Unexpected guardian World controller")
    for offset, pointer in ((0x1405, 0x7E51478), (0x140D, 0x7E51500), (0x15E1, 0x7902D6C),
                            (0x637DF, 0x7902D84), (0x637F7, 0x7902E44), (0x638B7, 0x7902E58),
                            (0x638BB, 9), (0x638FB, 0x79036C8), (0x63903, 1),
                            (0x6413B, 0x79036D0), (0x1919, 0x7E5198C)):
        require(struct.unpack_from("<I", data, offset)[0] == pointer,
                f"Unexpected guardian controller reference at {offset:#x}")
    branch(0x64143, (1, 2, 3, 1, 2, 3, 3, 2, 3, 3),
           (0, 1), (1, 49), (23, 0x7E51834), (0, 8),
           (2, 11), (11, 0), (12, 4), (4, 174), (12, 17), (12, 1))
    require(struct.unpack_from("<IHBB", data, 0x64193) == (0, 0, 0, 8),
            "Unexpected guardian controller tail")


def verify(data):
    # PC StandardGame family, model and zero-based personal index.
    require(struct.unpack_from("<III", data, 0x1A6D) == (11, 13, 13) and
            data.startswith(b"STN_fayagwod\0", 0x1A6D + 80), "Unexpected guardian")
    main = (0, 12)
    position = (9, 0)
    difference = ((2, 17), (2, 12), main, position, position)
    # Behaviors 2 through 5 turn toward MainActor.Position - Position.
    for offset in (0x6506B, 0x6597F, 0x66203, 0x66CAF):
        matches(data, offset, (4, 433), *difference)
    # Behavior 2 can start the approach at distance XY < 8, or after the
    # waypoint direction has passed behind the guardian.
    matches(data, 0x6558B, (0, 0), (1, 1), (1, 6), (3, 7), main, (13, 0x41000000),
            (1, 6), (3, 149), (11, 7), (3, 163), (13, 0), (0, 8))
    matches(data, 0x655FB, (4, 341), (12, 1), (4, 69), (28, 0x79041B0))
    # Behavior 6 uses a direct Dot field read for steering but a separate
    # DistanceToPerso function for the three-unit contact threshold.
    matches(data, 0x66F5F, (4, 182), (2, 18), *difference, (12, 4),
            (0, 0), (1, 6), (3, 3), main, (13, 0x40400000), (0, 8))
    # Behaviors 5 and 6 issue the same two direct Ultra procedures with
    # distinct vector payloads. Neither branch writes a real damage value.
    pair = ((2, 24), main, (4, 232), (12, 255), (12, 52),
            (2, 24), main, (4, 233), (12, 255), (12, 0))
    matches(data, 0x66D13, (1, 6), (3, 3), main, (13, 0x41000000), (0, 8),
            *pair, (2, 16), (2, 18), (11, 7), (12, 20), (16, 0),
            (13, 0), (13, 0), (13, 0x40000000))
    matches(data, 0x66FCF, *pair, (16, 0),
            (13, 0), (13, 0), (13, 0))
    ending(data)


def hero_contact(data):
    # HitByCollider accepts types >= 50 even while DSG 78 is set. The
    # hero switches to behavior 15 and reflex 14 to process the report.
    matches(data, 0x6C51AD, (0, 2), (1, 66), (0, 8), (0, 1), (1, 0),
            (11, 78), (1, 6), (3, 205), (12, 50), (0, 8), (2, 11),
            (11, 78), (12, 1), (4, 71), (28, 0x2280C88), (28, 0x229023C))
    # The self-authored vector write follows the native read. Health
    # subtraction uses real[0] separately from the contact type.
    matches(data, 0x6B84AD, (2, 11), (11, 68), (3, 205), (2, 11),
            (11, 69), (3, 206), (12, 0), (4, 233), (12, 255), (12, 0),
            (16, 0), (13, 0), (13, 0), (13, 0))
    matches(data, 0x6B8685, (4, 5), (0, 11), (3, 19), (3, 207), (12, 0))
    matches(data, 0x6B8795, (0, 0), (3, 43), (0, 11), (0, 8),
            (2, 11), (11, 106), (12, 1))
    # Type 52 selects this action. Behavior 22 preserves positive HP
    # while the action runs, then calls the placement/death macro.
    action = (24, 0x1A9538)
    matches(data, 0x6B985D, (0, 0), (1, 4), (11, 68), (12, 52),
            (0, 8), (4, 72), action, (39, 0x22915E0))
    matches(data, 0x6B99E5, (4, 71), (28, 0x2280CDC), (28, 0x22901A0))
    matches(data, 0x6BA35D, (0, 1), (11, 106), (0, 8), (4, 0), (0, 11), (12, 0),
            (0, 0), (1, 77), (0, 8), (0, 1), (1, 70), action, (0, 8),
            (4, 72), action, (39, 0x22915E0), (0, 9), (39, 0x2291548))
    # If GetHitPoints(Me), branch on the placement object's validity to
    # call either PlayerIsDeadWithPlacement or PlayerIsDead.
    placement = ((2, 12), (23, 0x1B5AD0), (11, 29))
    matches(data, 0x6C4829, (0, 0), (3, 43), (0, 11), (0, 8), (0, 0), (1, 49),
            *placement, (0, 8), (4, 92), *placement, (0, 13), (0, 9), (4, 79))


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent / "Data/World/Levels"
    guardian = read_level(levels, NAME, KNOWN)
    verify(guardian)
    cinematic_exit(guardian, read_level(levels, DESTINATION, KNOWN))
    hero_contact(read_level(levels, "Fix.sna"))
    print("PASS Helic_30 guardian 14, pursuit, collider operands, type 52 death, third-hit removal and actor 27 Poloc_30 request")
