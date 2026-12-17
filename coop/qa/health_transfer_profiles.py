"""Read-only PC health/charge audit: python -B -m qa.health_transfer_profiles [--archives].

The local SNA checks establish scripts, not played awards. --archives checks
specific existing pre-transfer-fix observations; it never starts an engine.
"""
import argparse
import hashlib
import re
import struct
from collections import Counter

from qa.grapple_script import ROOT, require
from qa.mask_profiles import destination, levels, nodes
from qa.ski_profiles import HERO, WORLD, Script, check, node
from world.collectible_gaps import prize
from world.lum_inventory import MANIFEST, actors, images
from world.lum_inventory import Script as LevelScript


RAY, GLOBAL = HERO - 8, WORLD - 8  # unbiased references inside Fix
SELF = (0, 11)
ARRAY = ((2, 12), (23, GLOBAL), (11, 42))


def fixed(data):
    ray = Script(data, (0x2e4, 1, 0, 0, "Rayman"), 46, 523, 115)
    world = Script(data, (0x13ae4, 3, 2, 2, "global"), 2, 770, 68)
    icon = Script(data, (0x14330, 5, 4, 4, "ARG_IconeGestionnaire_I1"), 3, 165, 58)
    for std, ref in ((0x2e4, RAY), (0x13ae4, GLOBAL), (0x14330, 0x1b631c)):
        require(ray.word(ray.ptr(std + 12) + 4) == ref, "Wrong fixed actor")
    require(data[0x2e4+33:0x2e4+36] == bytes((12, 30, 110)) and
            data[0x2e4+48:0x2e4+50] == bytes((12, 30)), "Changed Rayman defaults")
    for i, layout in ((42, (144, 21, 128, 0)), (46, (753, 2, 128, 0))):
        require(struct.unpack_from("<4I", data, world.fields+16*i) == layout, "Wrong World field")
    require(struct.unpack_from("<4I", data, ray.fields+16*24) == (84, 5, 0, 4)
            and all(ray.word(ray.ptr(ray.mem+i)+84) == 0 for i in (4, 8)), "Wrong entry guard")
    nodes(data, ray.rule(1), (0, 1), (11, 24), (0, 8))
    nodes(data, ray.rule(1)+25*8, (2, 11), (11, 33), (1, 7), (3, 249),
          *ARRAY, (12, 962), (12, 963), (13, 0))
    check(data, 0x6b2b6d, (2, 0, 1), (3, 3, 43), (4, *SELF), (2, 0, 8),
          (3, 4, 2), (4, *SELF))
    nodes(data, ray.rule(15)+75*8, (4, 5), SELF, (3, 19), (3, 207), (12, 0))
    nodes(data, ray.macro(58)+6*8, (4, 92), SELF, (0, 13))
    loss = ray.macro(62, (0x6b881d, 2))
    reset = ray.macro(63, (0x6b88bd, 2))
    nodes(data, 0x6b8795, (0, 0), (3, 43), SELF, (0, 8), (2, 11), (11, 106),
          (12, 1), (0, 0), (1, 6), (11, 68), (12, 50), (0, 8))
    nodes(data, 0x6b8825, (0, 9), (4, 2), SELF, (4, 1), SELF, (3, 19), (3, 28),
          (2, 2), (3, 46), SELF, (13, 0x3f000000), (3, 43), SELF, (4, 0), SELF,
          (12, 0), (2, 11), (11, 106), (12, 0))
    nodes(data, loss, (2, 11), (11, 37), (3, 249), *ARRAY, (12, 962), (12, 963),
          (0, 0), (11, 37), (0, 8), (0, 0), (1, 4), (11, 37), (12, 2), (0, 8))
    nodes(data, loss+22*8, (0, 9), (0, 0), (3, 248), *ARRAY, (12, 963), (0, 8))
    for start, i, key, value in ((loss, 16, 963, 0), (loss, 30, 963, 0),
                                 (loss, 37, 962, 0), (loss, 43, 963, 1),
                                 (reset, 0, 962, 0), (reset, 6, 963, 0)):
        nodes(data, start+i*8, (4, 351), *ARRAY, (12, key), (12, value))
    # Raising the cap on initialization is distinct from the I3 refill.
    nodes(data, icon.rule(1)+34*8, (2, 11), (11, 18), (2, 0), (12, 30), (2, 2),
          (2, 3), (2, 12), (23, GLOBAL), (11, 46), (12, 10), (12, 10),
          (0, 0), (1, 6), (3, 46), (23, RAY), (11, 18), (0, 8),
          (4, 6), (23, RAY), (11, 18))
    nodes(data, 0x6fdbdd, (0, 0), (1, 0), (11, 11), (1, 4), (11, 41), (12, 0), (0, 8))
    nodes(data, 0x6fdc55, (2, 11), (11, 11), (12, 0), (2, 11), (11, 45), (12, 0))
    nodes(data, 0x6fdd05, (4, 69), (28, icon.target(3)))
    nodes(data, icon.rule(3), (0, 0), (1, 1), (1, 4), (11, 45), (12, 4),
          (1, 9), (3, 46), (23, RAY), (13, 0x42dc0000), (0, 8))
    nodes(data, icon.rule(3)+19*8, (2, 5), (11, 45), (12, 10), (4, 6), (23, RAY),
          (11, 45), (2, 11), (11, 45), (3, 46), (23, RAY), (4, 0), (23, RAY), (11, 45))
    nodes(data, icon.macro(4)+10*8, (2, 11), (11, 57), (3, 249), *ARRAY,
          (12, 962), (12, 963), (0, 0), (11, 57), (0, 8), (0, 0), (1, 4), (11, 57),
          (12, 2), (0, 8), (2, 11), (11, 57), (12, 3), (0, 9), (0, 0), (3, 248),
          *ARRAY, (12, 963), (0, 8), (2, 11), (11, 57), (12, 1), (0, 9),
          (2, 11), (11, 57), (12, 2))


def verify(base):
    hashes, copies = {}, Counter()
    for level, data, digest in images(base):
        hashes[level] = digest
        # Literal PersoRef only. No inference about unexecuted branches,
        # Self, macro reachability or the identity of MainActor.
        for match in re.finditer(rb"\x01\0\0\0..[\x01-\xff]\x04.......\x17", data, re.S):
            pos = match.start()
            depth, _, _ = node(data, pos)
            ref = node(data, pos+8)[2]
            require(ref in (RAY, HERO), f"Unknown init target {level}:{pos:#x}")
            check(data, pos, (depth, 4, 1), (depth+1, 23, ref), (depth+1, 3, 43),
                  (depth+2, 23, ref))
            copies[level] += 1
        if level == "Fix":
            fixed(data)
        elif level == "Learn_10":
            roster, labels = actors(data)
            cage, = (a for a in roster if a.uid == 78)
            require(labels[cage.model] == "ARG_CageLums", "Wrong cage")
            take = LevelScript(data, cage).rule(7)
            nodes(data, take+6*8, (2, 9), (2, 12), (23, WORLD), (11, 46))
            nodes(data, take+24*8, (0, 0), (1, 4), (3, 35), (2, 12), (23, WORLD),
                  (11, 46), (12, 0), (12, 10), (13, 0), (0, 8),
                  (2, 11), (2, 12), (23, 0x1b6324), (11, 11), (12, 1))
        elif level == "Learn_30":
            gate = Script(data, (0xfde9, 73, 27, 38, "JCP_STH_teleport_I1"), 6, 166, 13)
            require(gate.rule(1) == 0xf82a3, "Wrong teleport")
            nodes(data, 0xf8373, (4, 1), (23, HERO), (3, 43), (23, HERO))
            destination(data, gate.ptr, 0xf853f, "learn_31")
        elif level == "Mapmonde":
            gate = Script(data, (0x1009, 14, 11, 12, "YAM_Pastille_Learn30"), 3, 62, 17)
            gate.field(8, 32, 14)
            nodes(data, gate.rule(3)+20*8, (4, 343), (12, 0), (11, 2),
                  (4, 1), (23, HERO), (3, 43), (23, HERO))
            nodes(data, gate.rule(3)+52*8, (4, 86), (11, 8))
            destination(data, gate.ptr, 0xe701b, "menu")
        elif level == "Raycap":
            gate = Script(data, (0x7cd, 12, 10, 11, "NIK_Gen_Raycap"), 4, 1068, 44)
            nodes(data, gate.rule(4, 8)+8*8, (4, 344), (11, 26), (11, 27),
                  (4, 343), (11, 26), (11, 27), (4, 1), (23, HERO), (3, 43), (23, HERO))
            destination(data, gate.ptr, 0x14dc3, "bonux")
            destination(data, gate.ptr, 0x14ddb, "mapmonde")
        elif level == "Bonux":
            race = Script(data, (0x7d1, 12, 2, 11, "World"), 14, 97, 18)
            require(struct.unpack_from("<4I", data, race.fields+16*17) == (92, 0, 0, 2),
                    "Wrong replay latch")
            nodes(data, race.rule(1)+16, (0, 1), (11, 17), (0, 8), (4, 344), (11, 8), (11, 9))
            nodes(data, race.rule(4)+56*8, (0, 0), (11, 17), (0, 8), (2, 11),
                  (11, 1), (3, 60), (4, 69), (28, race.target(5)))
            nodes(data, 0x5ce9b, (2, 11), (11, 17), (12, 1))
            nodes(data, race.rule(10)+32, (4, 343), (11, 8), (11, 9))
            destination(data, race.ptr, race.rule(10)+12*8, "mapmonde")
            roster, labels = actors(data)
            actor, = (a for a in roster if a.uid == 12)
            require(labels[actor.model] == "Levelbonux", "Wrong controller")
            prize(level, data, actor, labels[actor.model])
    manifest = hashlib.sha256("".join(f"{k}:{v}\n" for k, v in hashes.items()).encode()).hexdigest()
    require(manifest == MANIFEST, "Unknown SNA set")
    require(sum(copies.values()) == 106 and set(hashes)-copies.keys() ==
            {"Staff_10", "Helic_30", "Bast_09", "Jail_10", "Jail_20", "Rhop_10"},
            "Changed literal baseline copies")
    print(f"{len(hashes)} images: {sum(copies.values())} literal Rayman HP copies in {len(copies)} images")


def archives(root):
    from net import checkpoints as cp
    from net.progress import _decode
    from qa.bonus_finish import native, receipts
    from qa.hub_destination import host_frames

    def world_entry(folder, target, tick):
        raw, = (b for b in (p.read_bytes() for p in folder.glob("*.osc.entry"))
                if cp.valid_entry(b, target, tick))
        require(raw[:4] == b"OSP2" and cp.registered_world(raw) and
                raw[cp.HEADER.size:cp.HEADER.size+4] == bytes(4), "Expected archived World-only entry")
        return raw

    for name, first, tick, target, before in (
            ("new-game-2p-7py22cbg", 1, 7288, "Learn_10", (27, 12)),
            ("new-game-3p-8tqq1cev", 1, 7303, "Learn_10", (27, 12, 12)),
            ("new-game-yf3vg1kx", 1, 7296, "Learn_10", (27, 12, 12, 12)),
            ("hub-resume-81l34pdk", 1, 1749, "Learn_30", (0,)*4),
            ("learn30-exit-7mghm2_1", 5085, 7653, "Learn_31", (30,)*4)):
        folder = root/name
        world_entry(folder, target, tick)
        count = len(before)
        owners = list(range(1, count+1)) + [0]*(4-count)
        log, = folder.glob("*.world.log")
        observed = {}
        with log.open("rb") as stream:
            for t, frame in enumerate(host_frames(stream, first, tick+1), first):
                if t not in (first, tick, tick+1):
                    continue
                extra = frame.get(b"EXTRA", [])
                if count > 2:
                    require(int(extra[0]) == (1 << count)-4, "Wrong extra seats")
                hp = frame[b"WORLD"][:2] + extra[4::5][:count-2]
                caps = frame[b"MAXHP"] + extra[5::5][:count-2]
                cap = b"0" if target == "Learn_30" and t <= tick else b"30"
                require(list(map(int, frame[b"OWNERS"])) == owners and frame[b"LIFE"][0] == b"0"
                        and caps == [cap]*count, "Changed owners, life or cap")
                observed[t] = tuple(map(int, hp))
        require(observed[tick] == before and observed[tick+1] == (12,)*count, "Unexpected boundary")
        print(f"{name} {tick} -> {target}: {before} -> {observed[tick+1]}, OSP2 scalars=0")
        if target == "Learn_31":
            path = folder/"campaign.json.bc4238ef9697da83e72f.osc"
            key, _, state, _ = _decode(path.read_bytes(), "Learn_30")
            pos = cp.HEADER.size + cp.ENTRY.size*cp.HEADER.unpack_from(state)[-1]
            applied = (folder/"checkpoint-state.log").read_text().splitlines()
            require(int.from_bytes(state[pos:pos+4], "little") == 4 and
                    "APPLIED Learn_30 5084 OSC5 4 0 0 52 e8e4a7bb" in applied and
                    state[-4:] == bytes.fromhex("bba7e4e8"), "Missing matching restore")
            pos += 4
            require(key == 5084 and state[:4] == b"OSC5" and observed[first] == (30,)*4 and
                    list(cp.SCALAR.iter_unpack(state[pos:pos+3*cp.SCALAR.size])) ==
                    [(0x1084, 1, 0, bytes([v])+bytes(7)) for v in (110, 30, 12)],
                    "Unexpected Learn_30 checkpoint")
            print("Learn_30 OSC5 5084: registered bytes 110/30/12, first published HP", observed[first])

    folder = root/"diagnostic-bonux-finish-w39r_k1y"
    race = folder/"race"
    sample = receipts(race)
    report = native(sample, min(race.glob("*.trace")), 0)
    raw = world_entry(folder, "Mapmonde", report["exit_tick"])
    survey = (race/"survey.log").read_text().splitlines()
    expected = []
    for phase, hp in (("ENTRY", 12), ("DEPARTURE", 28)):
        expected.append(f"SURVEY Bonux {phase}")
        expected.extend(f"HEALTH {i} 1 {3-i} {hp} 30 110" for i in (1, 2, 3))
    expected.append("SURVEY Mapmonde ENTRY")
    require([s for s in survey if s.startswith(("SURVEY ", "HEALTH "))] == expected,
            "Wrong registered adult health")
    require(report["grant"] == ("add",) and sample.rebuilt_hp == (28,)*3 and
            (folder/"reload/checkpoint-state.entry").read_bytes() == raw and
            cp.registered_awards(raw, {962, 963}) == set(), "Wrong archived Bonux transfer")
    print("Bonux diagnostic: adult 12 -> 28, rebuilt guest HP 28, Mapmonde OSP2 scalars=0, no charge")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--archives", action="store_true")
    args = cli.parse_args()
    verify(levels())
    if args.archives:
        archives(ROOT/"buildlogs/evidence")
