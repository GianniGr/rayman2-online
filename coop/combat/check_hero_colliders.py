"""Audit explicit cross-actor collider writes in the installed PC hero scripts."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, read_level, require


def verify(data):
    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    def script(at):
        offset = word(at) - 0x2280020 + 0x6B1A61
        require(0x6B1A61 <= offset < 0x7051D1, f"Unexpected hero script pointer at {at:#x}")
        return offset

    require(data.startswith(b"YLT_RaymanModel\0", 0x37C) and word(0x190) == 0x1A2428
            and word(0x198) == 0x1B1F24 and script(0xFDE0) == 0x6B1A65,
            "Unexpected PC hero identity or brain")
    tables = script(0x6B1A65)
    writes, redirected = [], []

    def scan(rule, section, ordinal):
        # A procedure on another actor has an Ultra operator above it.
        # Inspect macro calls too, since an enclosing call can change context.
        parents = {}
        while data[rule + 6]:
            require(rule < 0x7051D1, "Unterminated hero script")
            depth, kind = data[rule + 6:rule + 8]
            node = kind, word(rule)
            if node == (4, 234):
                writes.append((section, ordinal))
            if node == (4, 234) or kind == 39:
                if any(parents.get(d) == (2, 24) for d in range(1, depth)):
                    redirected.append(rule)
            parents[depth] = node
            rule += 8

    for section, offset, count in (("behavior", 0, 46), ("reflex", 4, 16), ("macro", 12, 65)):
        table = script(tables + offset)
        require(word(table + 4) == count, f"Unexpected {section} count")
        entries = script(table)
        for i in range(count):
            if section == "macro":
                scan(script(script(entries + i * 8)), section, i + 1)
            else:
                entry = entries + i * 12
                for j in range(word(entry + 8)):
                    scan(script(script(entry) + j * 4), section, i + 1)
    require(writes == [("macro", i) for i in (9, 10, 11, 11, 12, 13, 14, 14, 14, 14, 16, 32, 65, 65)],
            "Unexpected SetColliderReal sites")
    require(not redirected, f"Review cross-actor operations at {redirected}")


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    verify(read_level(Path(config["gog"]).parent / "Data/World/Levels", "Fix.sna"))
    print("46 behaviors, 16 reflexes, 65 macros. No explicit cross-actor target on the"
          " 14 hero SetColliderReal sites or any macro call in the on-disk script.")
