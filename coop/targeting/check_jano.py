"""Verify Jano's two linked-hero attack windows on the installed Vulca_20 map."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


NAME = "Vulca_20/Vulca_20.sna"
KNOWN = {NAME: "00417e0635841d7a7d3ba28ac2578929c2871fb574d9a4689374757383c2c9ad"}


def verify(data):
    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    def pointer(at):
        offset = word(at) - 0x7909F38 + 0xCE73B
        require(0xCE73B <= offset < 0xD1800, f"Unexpected Jano script pointer at {at:#x}")
        return offset

    require(struct.unpack_from("<III", data, 0xB9D1) == (15, 18, 40)
            and data.startswith(b"OLD_jano_boss_I1\0", 0xBA21)
            and data.startswith(b"OLD_jano_boss\0", 0xBA75)
            and data[0xB9D1 + 33:0xB9D1 + 36] == bytes(3), "Unexpected Jano actor or HP")
    for at, value in ((0xB87D, 0x7E5B8F0), (0xB885, 0x7E5CC8C), (0xCD6D, 0x7909F20),
                      (0xCE723, 0x7909F38), (0xCE73B, 0x790A2C8), (0xCE73F, 0x790CAF0)):
        require(word(at) == value, f"Unexpected Jano reference at {at:#x}")

    linked = 23, 0x1A22D8
    reads = []
    for table, count in ((pointer(0xCE73B), 24), (pointer(0xCE73F), 2)):
        require(word(table + 4) == count, "Unexpected behavior count")
        for i in range(count):
            entry = pointer(table) + i * 12
            for j in range(word(entry + 8)):
                node = pointer(pointer(entry) + 4 * j)
                while data[node + 6]:
                    require(node < 0xD1800, "Unterminated Jano rule")
                    token = data[node + 7], word(node)
                    if count == 2 or i + 1 in (2, 7):
                        require(token != (0, 12) and token[0] != 39, "Unexpected MainActor or macro")
                        if token == linked:
                            reads.append((i + 1, node))
                    node += 8
    require(reads == [(2, 0xCF1DB), (7, 0xCF79B)], "Unexpected attack references")

    # Behavior 7 turns toward the linked hero. The 13-degree branch
    # can enter behavior 2 after an action, or spawn a different object.
    matches(data, 0xCF783, (2, 11), (11, 7), (3, 2), linked, (0, 0), (1, 6),
            (3, 31), (11, 7), (13, 0x41500000))
    matches(data, 0xCF7FB, (4, 165), (11, 7), (5, 1), (24, 0x7E5BD34),
            (4, 88), (12, 1), (4, 69), (28, 0x790A2E8))
    matches(data, 0xCF853, (3, 66), (23, 0x7E50034))
    matches(data, 0xCFA3B, (4, 165), (11, 7))
    # Behavior 2 uses the linked position's X and Y in the spawned
    # object's direction. The native script supplies Z and scale.
    matches(data, 0xCF1C3, (2, 11), (11, 11), (2, 12), linked, (9, 0), (2, 11),
            (11, 10), (3, 66), (23, 0x7E51424))
    matches(data, 0xCF30B, (2, 24), (11, 10), (4, 161), (2, 17), (2, 16),
            (16, 0), (2, 13), (11, 11), (2, 14), (11, 11), (2, 15), (9, 0))
    matches(data, 0xCF3B3, (4, 291), (13, 0x40000000), (13, 0x40000000), (13, 0x40000000))
    # Distinct waypoint and travel checks remain native.
    matches(data, 0xCED03, linked, (3, 17), (26, 0x79361F0))
    matches(data, 0xD0D3B, (0, 0), (1, 6), (3, 7), linked, (13, 0x41F00000))
    matches(data, 0xD0F7B, (0, 0), (1, 74), linked, (26, 0x79367C0))


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    verify(read_level(Path(config["gog"]).parent / "Data/World/Levels", NAME, KNOWN))
    print("Vulca_20 actor 41 attack windows 2 and 7 verified against 24 behaviors and 2 reflexes.")
