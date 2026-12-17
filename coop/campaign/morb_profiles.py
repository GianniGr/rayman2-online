"""Read-only retail Morb_10 check: python -B -m campaign.morb_profiles.

Validate the controller records, live/initial DSG layout, script choices and
link records. The engine's runtime link lookup and regroup are separate.
"""
import ast
import json
import math
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


NAME = "Morb_10/Morb_10.sna"
SHA256 = "537e60bb291c43585bbf5fca46aafd59766c46688563a1ff71ce2ba8726a8f03"
# StdGame, selector, one-based I2 rule, ChangeMap node, script literal
PROFILES = (
    (0x231d1, 20, 4, 0x174eb3, "morb_10$02$00"),
    (0x23475, 31, 7, 0x174fbb, "morb_10$03$01"),
    (0x2365d, 30, 6, 0x174f63, "morb_10$03$00"),
)


def verify(data):
    word, ptr = cage_readers(data)

    def nodes(start, *expected):
        for i, spec in enumerate(expected):
            at = start + i * 8
            arg, _, depth, kind = struct.unpack_from("<IHBB", data, at)
            if kind == 28:
                arg = ptr(at)
            if kind == 20:
                arg = data[ptr(at):data.index(0, ptr(at))].decode("ascii")
            require((kind, depth, arg) == spec, f"Unexpected Morb script node at {at:#x}")

    # PC MapLinkPos: packed key, position pointer and next pointer. These
    # records are evidence of possible targets, never runtime placement data.
    links = set()
    link = 0x155
    while link:
        key, matrix = word(link), ptr(link + 4)
        xyz = struct.unpack_from("<3f", data, matrix + 4)
        require(key not in links and word(matrix) in (2, 3) and all(map(math.isfinite, xyz)),
                f"Bad map link at {link:#x}")
        links.add(key)
        link = ptr(link + 8) if word(link + 8) else 0

    rows = []
    for uid, (st, selector, rule, request, literal) in enumerate(PROFILES, 128):
        name = f"DS1_Change_Map_I{uid - 127}"
        obj = ptr(ptr(st + 12) + 4)
        require(ptr(obj + 4) == st and data.startswith(name.encode() + b"\0", st + 80)
                and struct.unpack_from("<3I", data, st) == (35, 51, uid - 1)
                and not (word(st + 36) & 0x10000), f"Wrong controller #{uid}")
        mind = ptr(ptr(obj + 12))
        mem = ptr(mind + 12)
        model = ptr(ptr(mem))
        info = ptr(model + 4)
        require(word(model + 8) == 24 and data[model + 12] == 4 and
                [struct.unpack_from("<3I", data, info + 16*i) for i in range(4)] ==
                [(0, 5, 0), (4, 5, 0), (8, 11, 0), (20, 7, 0)], "Wrong DSG schema")
        for buf in (ptr(mem + 4), ptr(mem + 8)):
            require(struct.unpack_from("<ii", data, buf) == (selector, 5),
                    f"Wrong selector/radius #{uid}")
        ai = ptr(mind + 4)
        script = ptr(ptr(ai))
        table = ptr(script)
        require(script == ptr(ptr(mind)) and word(script + 4) == 2 and
                ptr(ai + 8) == table and data[table + 8] == 1 and data[table + 20] == 7,
                f"Wrong intelligence #{uid}")
        entry = ptr(ptr(table))
        rules = ptr(table + 12)
        dispatch = ptr(rules + 4*(rule - 1))
        require(entry == 0x174cf3 and dispatch + 40 == request, "Wrong controller rule")
        nodes(entry, (2,1,11), (11,2,3), (3,2,3), (0,3,12), (0,1,0), (1,2,6),
              (11,3,3), (11,3,1), (0,1,8), (4,2,69), (28,3,table + 12), (8,0,0))
        # R2 saves fixed Rayman's own HP before testing selector 10. The
        # same-map link reinitializes main; it does not load a guest hero.
        nodes(ptr(rules + 4), (4,1,1), (23,2,0x1a22d8), (3,2,43), (23,3,0x1a22d8),
              (0,1,0), (1,2,4), (11,3,0), (12,3,10))
        nodes(dispatch, (0,1,0), (1,2,4), (11,3,0), (12,3,selector), (0,1,8),
              (4,2,86), (20,3,literal), (8,0,0))
        _, submap, door = literal.split("$")
        require((int(submap) << 16 | int(door)) in links, f"Missing link for {literal}")
        rows.append((name, selector, rule, literal))
    return rows


def main():
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent / "Data/World/Levels"
    rows = verify(read_level(levels, NAME, {NAME: SHA256}))
    header = Path(__file__).with_name("oso_morb_change.h").read_text(encoding="ascii")
    table = re.search(r"oso_morb_profiles\[\]=\{([^;]+)\};", header)
    require(table and ast.literal_eval("[" + table[1].replace("{", "(").replace("}", ")") + "]")
            == rows, "Runtime Morb profiles differ from the installed script")
    for uid, (name, selector, rule, literal) in enumerate(rows, 128):
        print(f"Morb_10 #{uid} {name}: <5, DSG0={selector}, I2 rule {rule} -> {literal}")


if __name__ == "__main__":
    main()
