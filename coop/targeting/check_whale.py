"""Verify linked hero and contact operands on the installed Whale maps."""
import json
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


KNOWN = {
    "Whale_05/Whale_05.sna": "dd907ddd68e66dcf5774cab2df33c6db36c6b3e6da889d6c351877d26bdd44bd",
    "Whale_10/Whale_10.sna": "277e9ff46ba023af30e0870c535643c1224a9ee440d617a106eb23bce85bb449",
}


def verify_dormancy(data):
    """Whale_05's serialized disable bits and direct links, not runtime reachability."""
    # The AI block starts at 0x98217. A literal PersoRef names the engine
    # object; initial DSG actor values instead name the hierarchy wrapper.
    ai = 0x98217
    require(struct.unpack_from("<I", data, ai - 20)[0] == 0x7900020 and
            struct.unpack_from("<I", data, ai - 4)[0] == len(data) - ai,
            "Unexpected Whale_05 AI block")
    for offset, address in ((0x71E9, 0x7ACD75C), (0x7CC18, 0x7E56FA4)):
        require(data.startswith(struct.pack("<I", address), offset) and
                data.find(struct.pack("<I", address), ai) == -1,
                "Unexpected direct reference to piranha 24 in Whale_05")
    # In contrast, World tests the metal patch (25) and clears NoAI
    # on the generator (27). That wake-up is not addressed to the fish.
    matches(data, 0x9EFE7, (23, 0x7E57B5C), (0, 8), (2, 24), (23, 0x7E58604),
            (4, 174), (12, 17), (12, 0))
    # Other literal bit-17 clears use variables, all null in both serialized
    # buffers. They cannot establish a runtime wake-up of actor 24.
    for node, variable, initial, current in ((0xA4ED3, 13, 0xA98DF, 0xA354B),
                                              (0xBBDEB, 5, 0xBCC23, 0xBB49F),
                                              (0xBDC3F, 0, 0xBDF13, 0xBCF53)):
        matches(data, node - 16, (2, 24), (11, variable), (4, 174), (12, 17), (12, 0))
        require(all(data.startswith(bytes(4), at) for at in (initial, current)),
                "Unexpected Whale_05 NoAI recipient")
    # The fish itself tests distance to the whale (19) through DSG 0.
    for offset in (0x3CF9, 0xA9A93, 0xAA7DF):
        require(data.startswith(struct.pack("<I", 0x7AC56A8), offset),
                "Unexpected Whale_05 whale link")


def verify(data, level):
    def word(at):
        return struct.unpack_from("<I", data, at)[0]

    if level == "Whale_05":
        base, address, model = 0xA9987, 0x7911790, 0x7289
        actors = [(0x7085, 0x71DD, 0x7895, 0xA996F, (16, 22, 23))]
        verify_dormancy(data)
    else:
        require(level == "Whale_10", "Unknown map")
        base, address, model = 0xD07FF, 0x7908F40, 0x4875
        actors = [(0x467D, 0x47D5, 0x4E81, 0xD07E7, (15, 19, 19)),
                  (0x5031, 0x5189, 0x51ED, 0xD1693, (15, 19, 20))]
    require(data.startswith(b"MIC_PiranhaGobeBulle\0", model), "Unexpected piranha model")
    # StandardGame's current and saved custom bits, independent of WORLD
    # misc flags: UnseenFrozen, NoAnimPlayer, NoMechanic and NoAI on 05.
    bits = 0x21B000 if level == "Whale_05" else 0x200000
    for obj, standard, brain, mind, identity in actors:
        require(word(standard + 36) == word(standard + 44) == bits,
                f"Unexpected {level} piranha custom bits")
        require(struct.unpack_from("<III", data, standard) == identity and
                word(obj + 4) == 0x7E4FF1F + standard and word(obj + 12) == 0x7E4FF1F + brain and
                word(brain) == address + mind - base and word(mind) == address,
                f"Unexpected {level} piranha identity or script")

    def pointer(at):
        offset = word(at) - address
        require(0 <= offset < 0xE94, "Script reference outside the piranha brain")
        return base + offset

    linked, main = (23, 0x1A22D8), (0, 12)
    sites = []
    for table, count in ((pointer(base), 5), (pointer(base + 4), 1)):
        require(word(table + 4) == count, "Unexpected behavior count")
        for i in range(count):
            entry = pointer(table) + i * 12
            for j in range(word(entry + 8)):
                node = pointer(pointer(entry) + 4 * j)
                while data[node + 6]:
                    require(node - base < 0xE94, "Unterminated piranha rule")
                    token = data[node + 7], word(node)
                    if token in (linked, main):
                        sites.append((count, i + 1, token))
                    node += 8
    require(sites == [(5, 2, linked)] + [(1, 1, main)] * 4 + [(1, 1, linked)] * 3,
            "Unexpected linked hero or MainActor sites")
    # Behavioral range gate at 35. Reflex checks state mask 8, distance
    # below 45 and angle around Z. Contact uses the 1.5-unit center test.
    matches(data, base + 0x290, (1, 6), (2, 24), linked, (3, 3), (11, 0), (13, 0x420C0000))
    matches(data, base + 0xA3C, (1, 0), (2, 24), linked, (1, 78), (37, 8),
            (1, 6), (3, 3), linked, (13, 0x42340000), (0, 8), (4, 136),
            (2, 0), (2, 0), (3, 2), linked)
    matches(data, base + 0x94C, (1, 6), (3, 10), main, (13, 0x3FC00000), (0, 8),
            (2, 24), main, (4, 233), (12, 10), (12, 0))
    matches(data, base + 0x9C4, (2, 24), main, (4, 232), (12, 10), (12, 0),
            (2, 24), main, (4, 234), (12, 10), (12, 0), (13, 0x40400000))


if __name__ == "__main__":
    config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(config["gog"]).parent / "Data/World/Levels"
    for name in KNOWN:
        verify(read_level(levels, name, KNOWN), name.split("/")[0])
    print("Whale_05 actor 24 and Whale_10 actors 20 and 21 share the verified pursuit and contact pattern.")
    print("Only Whale_05 actor 24 starts with NoAI and NoMechanic; no direct map AI link to it.")
