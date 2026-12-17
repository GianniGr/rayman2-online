"""Verify the fixed PC jump-pad allowlist, read only: python -B -m world.mushroom_profiles.

The shared contact/position prefix is insufficient. In particular Chase_22,
Earth_10, Nave_15, Seat_11 and Whale_00 also have a MainActor/Wait variant
which cannot use the immediate, seven-PersoRef guest path.
"""
import json
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


LEVELS = {
    "Learn_30": ("3c338a0d642a61cc280c940c9865452fcff426f626cab931c77dee8b300d6fdb",
                 0xe2d8b, ("JCP_PHL_Actor_Model2_I1",)),
    "Rodeo_40": ("08ec4bff5d30bde5b7ee9e4aec5d224c563cfaf1b87c188398a5039d45b1f626",
                 0x151c27, ("OLP_Champignon_rebondissant", "OLP_Champignon_rebond_2")),
}


def native_profiles(level, data):
    word, pointer = cage_readers(data)
    _, launch, names = LEVELS[level]
    buffers = set()
    for name in names:
        tag = name.encode("ascii") + b"\0"
        require(data.count(tag) == 1, f"{level}: missing or duplicate {name}")
        standard = data.index(tag) - 80
        family, model, personal = struct.unpack_from("<3I", data, standard)
        actor = f"{level}:{personal+1}"
        obj = pointer(pointer(standard + 12) + 4)
        require(pointer(obj + 4) == standard and pointer(standard + 68) == standard + 80
                and data[standard+40] == 1 and not data[standard+41] & 0x11,
                f"{actor}: not the fixed standard platform")

        mind = pointer(pointer(obj + 12))
        brain = pointer(mind)
        script = pointer(brain)
        table = pointer(script)
        require(not word(brain + 4) and not word(mind + 8) and word(script + 4) == 2
                and pointer(script + 8) == pointer(pointer(mind + 4) + 8) == table
                and all(not word(c + 4) and data[c+8] == 1 for c in (table, table+12))
                and pointer(pointer(table)) == launch, f"{actor}: unexpected intelligence or schedule")

        # A non-null ActionRef alone does not establish a self animation.
        # Resolve the middle of the pad family's three linked states.
        graphics = pointer(obj)
        group = pointer(graphics + 20)
        first = pointer(graphics)
        action = pointer(first)
        require(word(group + 12) == family and word(group + 24) == 3
                and pointer(group + 16) == first and pointer(group + 20) == pointer(action),
                f"{actor}: unexpected pad state list")
        verify_nodes(data, launch, word(first))

        # Pad DSG 0 is an unsaved float, private to each instance even
        # when both actors share the same intelligence and action table.
        mem = pointer(mind + 12)
        schema = pointer(pointer(mem))
        initial, current = pointer(mem + 4), pointer(mem + 8)
        require(schema == pointer(brain + 8) and word(schema + 8) == 4 and data[schema+12] == 1
                and struct.unpack_from("<4I", data, pointer(schema + 4)) == (0, 7, 0, 4)
                and word(initial) == word(current) and current not in buffers,
                f"{actor}: unexpected or shared strength storage")
        buffers.add(current)
        strength, = struct.unpack_from("<f", data, current)
        yield level, personal + 1, family, model, strength


def verify_nodes(data, root, self_action):
    # PC nodes: depth, kind, operand. Hero, intelligence 10 and reflex 14
    # are Fix.sna references shared with the verified Learn_30 rule.
    hero = 0x1a22d8
    expected = [
        (1, 0, 0), (2, 2, 24), (3, 23, hero), (3, 1, 104), (4, 0, 11), (1, 0, 8),
        (2, 4, 200), (3, 23, hero), (3, 2, 16), (4, 9, 0), (4, 16, 0),
        (5, 13, 0), (5, 13, 0), (5, 13, 0x40000000),
        (2, 2, 11), (3, 2, 12), (4, 23, hero), (4, 11, 15), (3, 13, 0),
        (2, 2, 11), (3, 2, 12), (4, 23, hero), (4, 11, 11), (3, 16, 0),
        (4, 13, 0), (4, 13, 0), (4, 11, 0),
        (2, 2, 11), (3, 2, 12), (4, 23, hero), (4, 11, 8), (3, 12, 7),
        (2, 4, 67), (3, 23, hero), (3, 28, 0x2280c4c),
        (2, 4, 68), (3, 23, hero), (3, 28, 0x229023c),
        (2, 4, 73), (3, 24, self_action), (0, 8, 0),
    ]
    for i, (depth, kind, value) in enumerate(expected):
        require(struct.unpack_from("<IHBB", data, root + 8*i) == (value, 0, depth, kind),
                f"Unexpected mushroom node {i} at {root+8*i:#x}")


def verify():
    location = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    base = Path(location["gog"]).parent / "Data/World/Levels"
    actual = []
    for level, (digest, _, _) in LEVELS.items():
        name = f"{level}/{level}.sna"
        actual.extend(native_profiles(level, read_level(base, name, {name: digest})))
    header = Path(__file__).with_name("oso_mushroom.h").read_text()
    table = header.split("oso_mushroom_profiles[]={", 1)[1].split("};", 1)[0].strip()
    declared = []
    for line in table.splitlines():
        match = re.fullmatch(r'\{"(\w+)",(\d+),(\d+),(\d+),(\d+)\},', line.strip())
        require(match, f"Unexpected mushroom profile {line}")
        level, *numbers = match.groups()
        declared.append((level, *map(int, numbers)))
    require(sorted(actual) == sorted(declared), "Mushroom profiles differ from installed scripts")
    return actual


if __name__ == "__main__":
    for level, actor, family, model, strength in verify():
        print(f"{level}:{actor} family={family} model={model} strength={strength:g} 41 nodes verified")
