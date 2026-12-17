"""Offline Learn_30 retail script check and same-tick gate readback.

python -B -m world.learn30_gate
python -B -m world.learn30_gate HOST.world.log HOST.puzzle.log GUEST.puzzle.log GUEST.cells.log

Use OSO_PUZZLE_LOG on both roles and OSO_CLIENT_CELLS_LOG on the guest.
Only compares samples; a saved key is not evidence of a new hit or passage.
"""
import argparse
import json
import math
from pathlib import Path
import struct

from net.protocol import frame_key
from qa.cage_profiles import LEVELS
from qa.first_cage import cage_readers
from qa.flag_sync import samples
from qa.grapple_script import ROOT, matches, read_level, require


def verify_scripts():
    location = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    name = "Learn_30/Learn_30.sna"
    data = read_level(Path(location["gog"]).parent / "Data/World/Levels", name,
                      {name: LEVELS["Learn_30"]})
    word, pointer = cage_readers(data)

    def actor(st, identity, label, size, count):
        require(struct.unpack_from("<3I", data, st) == identity and word(st + 20) == 3 and
                data.startswith(label + b"\0", st + 80), "Wrong fixed gate actor")
        obj = pointer(pointer(st + 12) + 4)
        mind = pointer(pointer(obj + 12))
        mem = pointer(mind + 12)
        model = pointer(pointer(mem))
        require(word(model + 8) == size and data[model + 12] == count, "DSG layout changed")
        return pointer(pointer(pointer(mind))), mem, pointer(model + 4)

    gate, gmem, gf = actor(0x6cf5, (17, 24, 30), b"JCP_SUN_Grille_Cage_I1", 45, 8)
    switch, smem, sf = actor(0x76ad, (19, 25, 31), b"JCP_OLD_interrupteur_I1", 22, 7)
    require(struct.unpack_from("<3I", data, gf) == (0, 5, 0) and
            struct.unpack_from("<3I", data, gf + 16) == (4, 9, 0) and
            struct.unpack_from("<3I", data, sf + 6*16) == (20, 0, 0), "Expected Integer, Perso, Boolean")
    for offset in (4, 8):
        g, s = pointer(gmem + offset), pointer(smem + offset)
        require(word(g) == 956 and pointer(g + 4) == pointer(0x76ad + 12), "Wrong key or switch link")
        require(not word(s) and not word(s + 4) and data[s + 21] == 1 and not data[s + 20],
                "Expected untimed switch with Boolean 6 initially clear")

    def script(table, rule, index=1):
        return pointer(pointer(table + (rule - 1)*12) + (index - 1)*4)

    # Native HitByCollider, self visibility test, AIUser1 and Boolean 6.
    for hit in (script(switch, 2), script(switch, 6, 2)):
        matches(data, hit + 7*8, (1, 66), (1, 2), (1, 75), (12, 12))
        matches(data, hit + 20*8, (4, 174), (12, 28), (12, 1))
        matches(data, hit + 50*8, (2, 11), (11, 6), (12, 1))
    world = (23, 0x1b5ad8)
    init = script(gate, 1, 2)
    matches(data, init, (0, 0), (3, 248), (2, 12), world, (11, 42), (11, 0),
            (0, 8), (4, 174), (12, 28), (12, 1))
    matches(data, init + 20*8, (2, 24), (11, 1), (4, 174), (12, 28), (12, 1))
    matches(data, 0xe2a77, (0, 0), (3, 248), (2, 12), world, (11, 42), (12, 956),
            (0, 8), (2, 24), (23, word(pointer(0x76ad + 12) + 4)), (4, 174), (12, 28), (12, 1))
    poll = script(gate, 2)
    matches(data, poll, (0, 3), (2, 24), (11, 1), (1, 75), (12, 28))
    require(pointer(poll + 12*8) == gate + 36, "Missing switch-to-travel transition")
    for rule, node, value in ((4, 8, 1), (5, 5, 0)):
        matches(data, script(gate, rule) + node*8, (4, 174), (12, 28), (12, value),
                (4, 351), (2, 12), world, (11, 42), (11, 0), (12, value))
    return dict(switch=32, boolean=6, gate=31, key=956, cell=29, mask=1 << 27)


def readbacks(path):
    seen = {}
    for line in path.read_text().splitlines():
        row = line.split()
        if row[:1] != ["LEARN_GATE"]:
            continue
        require(len(row) == 18 and row[1] == "Learn_30" and row[5] == "31" and
                row[12] == "32" and row[16] == "956", "Wrong gate profile")
        tick = int(row[2])
        if row[3] in ("1", "2", "3", "4"):
            # A repeated WGL draw may flip GAM_C_UselessCulling locally.
            # Compare every gameplay flag and the exact matrix on repeats;
            # the host flags still have to match the original WORLD bytes.
            for i in (6, 13):
                flags = int(row[i])
                require(0 <= flags <= 255, "Invalid gate flags")
                row[i] = str(flags & ~0x20)
        require(tick not in seen or seen[tick] == row, "Conflicting gate tick")
        seen[tick] = row
    return seen


def compare(world, host_log, guest_log, guest_cells):
    host = readbacks(host_log)
    guest = readbacks(guest_log)
    cells = samples(world, host=True, channel=b"CELLS")
    applied = samples(guest_cells, channel=b"CELLS")
    frames = {}
    with world.open("rb") as source:
        for line in source:
            if line.startswith(b"WORLD "):
                key = frame_key(line)
                require(key and key[1] not in frames, "Invalid WORLD record")
                frames[key[1]] = line.split()
    peers = set()
    count = opened = latched = 0
    for tick, g in guest.items():
        h, frame = host.get(tick), frames.get(tick)
        require(h and h[3:5] == ["0", "0"] and frame and frame[5] == b"0", "Missing host pair")
        seat, epoch = map(int, g[3:5])
        peers.add((seat, epoch))
        require(1 <= seat <= 4 and epoch > 0 and len(peers) == 1, "Guest visit changed")
        require(tick in cells and cells[tick] == applied.get(tick), "Guest CELLS mismatch")
        bit = int(bool(cells[tick][29] & (1 << 27)))
        value = int(h[14])
        require(value in (0, 1), "Invalid Boolean")
        for row in (h, g):
            require(int(row[6]) & 23 in (2, 6) and int(row[13]) & 23 in (2, 6) and
                    int(row[8]) == bit == int(row[17]) and int(row[14]) == value and
                    int(row[15]) == (bit or value), "Gate or switch signal mismatch")
        entries = [item.split(b",") for item in frame[6:]]
        gate, = [e for e in entries if e[0] == b"31"]
        button, = [e for e in entries if e[0] == b"32"]
        require(len(gate) == 9 and gate[1:3] == [b"Cage", b"SUN_Grille_Cage"] and
                len(button) == 10 and button[1:3] == [b"interrupteur", b"OLD_interrupteu"] and
                int(gate[3]) == int(h[6]) and int(button[3]) == int(h[13]) and
                int(button[9]) == 1 + 2*value, "Wrong WORLD pair")
        if int(g[6]) & int(h[6]) & 4:
            xyz = tuple(map(float, gate[6:9]))
            for row in (h, g):
                require(math.dist(tuple(map(float, row[9:12])), xyz) < .001, "Gate pose mismatch")
            count += 1
            opened += bit
            latched += bit and not value
    require(count, "No common active gate readback")
    return dict(seat=seat, epoch=epoch, active=count, key_set=opened, key_only=latched)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="*", type=Path)
    args = parser.parse_args()
    if len(args.logs) not in (0, 4):
        parser.error("Expected no arguments or four logs")
    print(compare(*args.logs) if args.logs else verify_scripts())
