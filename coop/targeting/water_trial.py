"""Read-only validation of the PC Water_10 hazard and camera script sites.

Run python -B -m targeting.water_trial with local game data installed.
The normal kit installer requires no local game data.
"""
import argparse
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from actors.check_carry import FILES
from qa.grapple_script import matches, read_level, require


def verify_rumble(data, header):
    """Reconstruct only the command sites affected by the optional PC loader."""
    text = header.read_text(encoding="latin1")
    patches = re.findall(r"\{ GAM_C_ucRumble(\w+), (\d+), (\d+), 0x(\w+)", text)

    def loaded(base, name, index):
        prefix = f'{{ "YLT_RaymanModel", GAM_C_ucRumble{name}, {index}, 0, 1, '
        rows = re.findall(re.escape(prefix) + r"(\d+), (\d+), (\d+), (\d+), (\d+) \}", text)
        require(rows, f"Missing rumble sites for {name} {index}")
        count = int(rows[0][0])
        tree = list(struct.iter_unpack("<I2xBB", data[base:base + 8 * count]))
        require(tree[-1][2] == 8, f"Unexpected retail length for {name} {index}")
        # Work backwards so each range still refers to the original PC nodes.
        for row in reversed(rows):
            size, start, end, first, length = map(int, row)
            require(size == count and start <= end < count, "Invalid rumble range")
            added = []
            for kind, depth, node, arg in patches[first:first + length]:
                value = int(arg, 16)
                if kind == "Call":
                    value = 514
                elif kind == "Copy":
                    value = tree[value][0]
                added.append((value, int(depth), int(node)))
            tree[start:end] = added
        return tree

    damage = loaded(0x6B842D, "Intel", 14)
    terminal = loaded(0x6BA2E5, "Intel", 21)
    death = loaded(0x6C4829, "Macro", 7)
    require(damage[126] == (0x2291700, 2, 39) and damage[146] == (0x2291708, 2, 39),
            "Rumble moved a power update")
    require(terminal[30:34] == [(514, 3, 4), (45, 4, 12), (2, 4, 12), (1, 4, 12)] and
            terminal[36] == (0x2291548, 3, 39) and terminal[127] == (0x22916F0, 1, 39)
            and terminal[128][2] == 8, "Unexpected AI22 rumble layout")
    require(death[:4] == [(514, 1, 4), (30, 2, 12), (0, 2, 12), (1, 2, 12)] and
            death[20:22] == [(79, 3, 4), (9, 1, 0)], "Unexpected death macro rumble layout")


def verify(levels, rumble=None):
    name = "Water_10/Water_10.sna"
    data = read_level(levels, name, FILES)
    matches(data, 0x1101B3, (2, 11), (11, 1), (2, 1), (2, 15), (9, 0), (13, 0x3F000000))
    matches(data, 0x110237, (2, 11), (11, 0), (2, 12), (23, 0x1A22D8),
            (9, 0), (0, 0), (1, 6), (2, 15), (11, 0), (11, 1))
    matches(data, 0x11053B, (23, 0x1A22D8), (4, 232), (12, 10), (12, 50),
            (2, 24), (23, 0x1A22D8), (4, 234), (12, 10), (12, 0), (13, 0x40000000))
    data = read_level(levels, "Fix.sna")
    camera = (23, 0x1B4E4C)
    matches(data, 0x6BA2E5, (2, 11), (2, 12), camera, (11, 10), (12, 3),
            (2, 11), (2, 12), camera, (11, 0), (12, 1))
    matches(data, 0x6BA2E5 + 103 * 8, (39, 0x22916F0))
    matches(data, 0x6C86DD, (2, 24), camera, (4, 491), (12, 39))
    # Hero AI15 subtracts the real damage before either shared power macro.
    world = (23, 0x1B5AD0)
    matches(data, 0x6B8685, (4, 5), (0, 11), (3, 19), (3, 207), (12, 0))
    matches(data, 0x6B842D + 126 * 8, (39, 0x2291700))
    matches(data, 0x6B842D + 146 * 8, (39, 0x2291708))
    matches(data, 0x6C88BD, (2, 11), (11, 37), (3, 249), (2, 12), world,
            (11, 42), (12, 962), (12, 963))
    matches(data, 0x6C8A61, (4, 351), (2, 12), world, (11, 42), (12, 962), (12, 0),
            (4, 351), (2, 12), world, (11, 42), (12, 963), (12, 0))
    # AI22's terminal macro contains PlayerIsDead immediately before Else.
    # The zero-HP Else clears World[29] and enters AI44 ahead of BreakAI.
    matches(data, 0x6BA2E5 + 32 * 8, (39, 0x2291548))
    matches(data, 0x6C4829, (0, 0), (3, 43), (0, 11))
    matches(data, 0x6C4829 + 16 * 8, (4, 79), (0, 9), (2, 11), (2, 12), world,
            (11, 29), (0, 13))
    matches(data, 0x6C4989, (4, 71), (28, 0x2280DE4), (28, 0x22901A0), (4, 81))
    if rumble:
        verify_rumble(data, rumble)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkout", type=Path, nargs="?", default=ROOT / "patched")
    cli.add_argument("--check", action="store_true", help="Compatibility flag for the original trial")
    args = cli.parse_args()
    config = json.loads((args.checkout / "local.json").read_text(encoding="utf-8-sig"))
    verify(Path(config["gog"]).parent / "Data/World/Levels",
           args.checkout / "Rayman2.exe/include/GAM/Specif/RumbleSites.h")
    print("PASS school threshold, type 50, power and death macros, original and rumble camera sites")
