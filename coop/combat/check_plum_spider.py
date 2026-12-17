"""Verify the Plum_20 spider boss's shared targeting and contact scripts."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


NAME = "Plum_20/Plum_20.sna"
KNOWN = {NAME: "76ff369c7ac7d4c4f84f19ff8ea1474f18225f632f695a241f98320b2baf6a0d"}


def verify(data):
    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    def script(at):
        offset = word(at) - 0x790F334 + 0x147293
        require(0x147293 <= offset < 0x14902B, f"Bad spider script pointer at {at:#x}")
        return offset

    # Follow the ordinary spider and boss to the same script table.
    for obj, standard, personal, name, brain, mind in (
            (0x6B5D, 0x6CB5, 29, b"FRG_Araignee_1", 0x716D, 0x14727B),
            (0xEEA9, 0xF001, 72, b"FRG_Araignee_Boss", 0xF069, 0x156C0B)):
        require(struct.unpack_from("<III", data, standard) == (21, 26, personal) and
                data.startswith(name + b"\0", standard + 80), "Unexpected spider identity")
        require(word(obj + 4) == standard + 0x7E4FF1F and word(obj + 12) == brain + 0x7E4FF1F
                and word(brain) == mind + 0x77C80A1 and script(mind) == 0x147293,
                "Spiders no longer share a script")
    require(data.startswith(b"araignee\0", 0x6D31) and data.startswith(b"ARG_Araignee\0", 0x6D59),
            "Unexpected spider family or model")

    def main_reads(start):
        found = []
        while data[start + 6]:
            require(start < 0x14902B, "Unterminated spider rule")
            if data[start + 7] == 0 and word(start) == 12:
                found.append(start)
            start += 8
        return found

    # Check all nine behaviors, both reflexes and all three macros.
    for address, expected in ((0x147293, [2, 2, 4, 4, 0, 0, 3, 0, 0]), (0x147297, [0, 3])):
        table = script(address)
        require(word(table + 4) == len(expected), "Unexpected spider behavior count")
        for i, count in enumerate(expected):
            entry = script(table) + 12 * i
            reads = sum(len(main_reads(script(script(entry) + 4 * j))) for j in range(word(entry + 8)))
            require(reads == count, f"Unexpected MainActor reads in behavior {i+1}")
    macros = script(0x14729F)
    require(word(macros + 4) == 3, "Unexpected spider macro count")
    entries = script(macros)
    sites = [main_reads(script(script(entries + i * 8))) for i in range(3)]
    require(sites == [[], [0x148C37, 0x148C8F, 0x148CD7, 0x148D17, 0x148D57, 0x148E07], []],
            "Unexpected spider contact macro")
    main = (0, 12)
    matches(data, 0x148ABF, (39, word(macros) + 8))
    matches(data, 0x148C1F, (0, 2), (1, 24), (0, 11), main, (17, 1))
    for address in (0x148C8F, 0x148CD7):
        matches(data, address - 8, (2, 24), main, (4, 234), (12, 10), (12, 0))
    matches(data, 0x148D0F, (2, 24), main, (4, 232), (12, 10), (12, 5))
    matches(data, 0x148D4F, (2, 12), main, (9, 0))
    matches(data, 0x148DFF, (2, 24), main, (4, 233), (12, 10), (12, 0))
    matches(data, 0x1486EB, (1, 66), (0, 8))
    matches(data, 0x1487B3, (3, 45), (0, 11), (3, 19), (3, 207), (12, 0))


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    verify(read_level(Path(config["gog"]).parent / "Data/World/Levels", NAME, KNOWN))
    print("Plum_20 actors 30 and 73 share targeting, contact and damage scripts on disk.")
