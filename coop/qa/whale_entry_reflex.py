"""Verify the retail Whale_05 ground-entry gate offline: python -B -m qa.whale_entry_reflex."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require
from targeting.check_whale import KNOWN


def verify(levels):
    fixed = read_level(levels, "Fix.sna")
    level = read_level(levels, "Whale_05/Whale_05.sna", KNOWN)

    def word(data, at):
        return struct.unpack_from("<I", data, at)[0]

    # World 18, intelligence 1. Its owner-specific assignments precede the
    # change to behavior 2. The literal is the same linked hero as in carry.
    require(struct.unpack_from("<III", level, 0x37B1) == (2,17,17) and
            level.startswith(b"World\0", 0x3801) and level.startswith(b"Levelwhale_05\0", 0x3825)
            and word(level, 0x3665) == 0x7E53758 and word(level, 0x3839) == 0x7906A1C,
            "Unexpected Whale_05 controller")
    delta = 0x7900020 - 0x98217
    for location, target in ((0x9EC13,0x9EC2B), (0x9EC2B,0x9ED13), (0x9ED13,0x9ED27),
                             (0x9ED27,0x9ED43), (0x9ED43,0x9ED53)):
        require(word(level, location) == target + delta, "Unexpected World behavior table")
    matches(level, 0x9EE9B, (2,11), (2,12), (23,0x1A22D8), (11,85), (12,1))
    require(level[0x9EEA1] == 1, "Conditional gate assignment")
    matches(level, 0x9F053, (4,69), (28,0x9ED33 + delta))

    # Fixed hero model -> DSG descriptor -> field table. Check default,
    # initial and current buffers, not just the type of the assignment.
    base = 0x2280020 - 0x6B1A61
    model, _, reflex, memory = struct.unpack_from("<4I", fixed, 0x6B1A65)
    schema = word(fixed, model-base+8) - base
    default, fields, size, count = struct.unpack_from("<3IB", fixed, schema)
    link, initial, current = struct.unpack_from("<3I", fixed, memory-base)
    require(link == model+8 and (count,size) == (115,523) and
            struct.unpack_from("<4I", fixed, fields-base+85*16) == (498,0,0,4)
            and all(fixed[p-base+498] == 0 for p in (default,initial,current)),
            "Unexpected hero DSG 85 layout or initial permission")
    require(word(fixed, reflex-base) == model+4, "Unexpected hero reflex model")
    table = word(fixed, word(fixed, model+4-base)-base)-base
    require(table == 0x6C1BE1 and word(fixed, table+3*12) == base+0x6C1D15 and
            word(fixed, table+2*12) == base+0x6C1CD1,
            "Unexpected hero reflex 4")
    wet = ((0,0), (1,0), (1,32), (1,65), (3,197), (12,4), (17,0x4000), (0,8))
    swim = ((4,71), (28,0x2280C1C), (28,0x22901E8))  # intelligence 6 / reflex 7
    matches(fixed, 0x6C1D45, (0,0), (11,85), (0,8), *wet)
    matches(fixed, 0x6C20D5, *swim)
    require(fixed[0x6C1D5D+6] == 2 and fixed[0x6C20D5+6] == 4,
            "Water branch escaped the permission check")
    # The falling reflex calls a different macro. Its water predicate starts
    # at depth one, without the bank permission, and can enter behavior 35.
    matches(fixed, 0x6C1CF1, (39,base+0x6C3071))
    require(word(fixed, 0x6C3071) == base+0x6C678D and
            word(fixed, 0x6C678D) == base+0x6C6795 and fixed[0x6C6795+6] == 1,
            "Unexpected airborne water macro")
    matches(fixed, 0x6C6795, *wet)
    matches(fixed, 0x6C6DA5, (39,base+0x6C3151))
    require(word(fixed, 0x6C3151) == base+0x6C8AD5, "Unexpected airborne transition")
    matches(fixed, 0x6C8C8D, (4,71), (28,base+0x6B27B9), (28,base+0x6C1C7D))
    require(word(fixed, 0x6B27B9) == base+0x6BDA89, "Unexpected behavior 35")
    matches(fixed, 0x6BDB99, *swim)
    print("Whale_05 World 18 enables linked DSG 85 (Boolean, initially 0). "
          "Ground reflex 4 requires it; falling reflex 3 has a separate water branch.")


if __name__ == "__main__":
    game = Path(json.loads((ROOT / "patched/local.json").read_bytes())["gog"])
    verify(game.parent / "Data/World/Levels")
