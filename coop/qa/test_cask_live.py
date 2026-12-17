"""Offline only. The generated success paths are parser fixtures, not game evidence."""
import asyncio
import io
import math
import os
from pathlib import Path
import tempfile
import unittest

from qa import cask_live as c


def interpolate(t, a, b, p, q):
    weight = max(0, min(1, (t-a)/(b-a)))
    return tuple(round(x+(y-x)*weight, 5) for x, y in zip(p, q))


def fixture(folder, wait=True, *, p2_only=False):
    wake, contact, take = (607, 615, 633) if p2_only else (599, 647, 667)
    hit = 775
    fire, launch = hit-int(wait), hit+int(wait)
    last = launch+40
    events = []

    def edge(t, actor, channel, old, new):
        types = {1: "0 0", 20: "14 19", 23: "15 20", 35: "20 26", 40: "24 30"}
        events.append((t, f"EDGE {t} Cask_30 {actor} {types[actor]} {channel} {old} {new}"))

    events.extend([(9, "ENTRY 9 BEGIN 40"), (209, "ENTRY 209 END 40")])
    edge(9, 40, 0, 4, 2)
    edge(210, 40, 0, 2, 3)
    edge(1, 35, 0, 1, 5)
    edge(173, 35, 0, 5, 4)
    edge(196, 20, 0, 1, 2)
    edge(211, 1, 0, 2, 29)
    edge(211, 1, 1, 4, 13)
    for t, channel, old, new in (
            (1, 1, 1, 5), (1, 0, 1, 5), (6, 0, 5, 6), (207, 1, 5, 6),
            (231, 0, 6, 4), (231, 1, 6, 2), (402, 0, 4, 2), (402, 1, 2, 1),
            (521, 1, 1, 5), (521, 0, 2, 7), (529, 0, 7, 5), (561, 0, 5, 6),
            (wake, 1, 5, 6), (take, 0, 6, 4), (take, 1, 6, 2),
            (launch, 0, 4, 3), (launch, 1, 2, 3)):
        edge(t, 23, channel, old, new)
    files = {"host.trace": ["VISIT 1 Cask_30", *(s for _, s in sorted(events, key=lambda x: x[0]))],
             "host.trace.ai": [], "host.movement.log": [], "host.heading.log": [],
             "host.interaction.log": ["CAGE_RULE Cask_30 1 42 1 2 0 0"],
             "host.world.log": [], "relay.input.log": [], "native.input.log": []}
    ai, clock = files["host.trace.ai"], files["host.interaction.log"]
    world, moves = files["host.world.log"], files["host.movement.log"]
    relay, native = files["relay.input.log"], files["native.input.log"]
    pilot = c.Pilot(p2_only=p2_only)
    for seat in (1, 2):
        files[f"p{seat}.log"] = [f"ID {seat}", "TIMED 1", "HEADING 1", "LEVEL 1 Cask_30"]
    samples = [(0, 0, 0), (0, 0, 0)]
    previous, old_clip = None, 1
    for t in range(1, last+1):
        def call(uid, *nodes, rule=1):
            for node in nodes:
                name, result = node if isinstance(node, tuple) else (node, -1)
                ai.append(f"Cask_30 {t} {uid} {rule} {name} {result}")

        if t in (211, contact):
            call(23, (c.CONTACT, 1), ("eCond_Et", 1), ("eCond_HierIsSonOfActor", 0))
        if t in (231, take):
            call(23, c.CHANGE, rule=2)
        if t == 401:
            call(23, ("eCond_HitByCollider", 1), "eFunc_GetColliderVector", c.SPEED, c.WAIT)
        if t == 520:
            call(23, c.STORE)
        if t == 521:
            call(26, "eProc_ChangeComportReflex", "eProc_ChangeComport", "eProc_ActivateObject")
        if p2_only and t in range(567, wake, 8):
            call(23, "eFunc_DistanceToPerso", ("eCond_Lesser", 0), ("eCond_Et", 0))
        if t == wake:
            call(23, "eFunc_DistanceToPerso", ("eCond_Lesser", 1), ("eCond_IsInComport", 1),
                 ("eCond_Et", 1), "eProc_ChangeOneCustomBit", "eProc_SetPersoAbsolutePosition",
                 "eProc_ChangeMyComportReflex", ("eCond_Lesser", 1), (c.CONTACT, 0))
        if t == fire:
            call(20, ("eCond_IsValidObject", 1), "eFunc_DistanceToPerso", ("eCond_Lesser", 1),
                 "eProc_ListAffectPersoTypeZDE", ("eCond_ListEmptyTest", 0), "eFunc_GivePersoInList",
                 ("eCond_IsValidObject", 1), *c.COLLIDERS)
            clock.append(f"READ {t} Cask_30:20:flamme:BNT_EnferDeDant 2 0")
        passes = 2 if wait and t in (737, 797) else 1
        if 231 <= t < 401 or take <= t <= hit:
            for _ in range(passes):
                call(23, ("eCond_IsCustomBitSet", 0), c.MODULE, "eProc_RotatePersoAroundX",
                     ("eCond_HitByCollider", int(t == hit)))
        if t == hit:
            call(23, ("eCond_Different", 1), "eFunc_GetColliderType", ("eCond_Equal", 1),
                 "eProc_SendSoundRequest", ("eCond_Equal", 0))
            if wait:
                call(23, "eProc_ChangePersoAnySighting", c.WAIT)
        if t == launch:
            if wait:
                call(23, c.WAIT)
            call(23, "eProc_ChangeComportReflex", "eProc_ChangeComport",
                 "eProc_ChangeAction", "eProc_ChangeAction", c.CHANGE)
        if t >= launch:
            for i in range(passes):
                if t > launch:
                    call(23, ("eCond_CollideWithNothing", 1), ("eCond_Not", 0),
                         ("eCond_IsCustomBitSet", 0), ("eCond_Ou", 0))
                call(23, c.DELTA, ("eCond_IsCustomBitSet", 0), c.MODULE,
                     "eProc_RotatePersoAroundX", ("eCond_Lesser", 0), rule=0)
                if not i:
                    call(23, "eProc_Cam_ChangeConstants", rule=0)
        if contact < t < take:
            clock.append(f"READ {t} Cask_30:23:tonneau_boum:BNT_TonneauFuse 2 0")

        p1 = interpolate(t, 40, 185, (-16.45, -19, 17.8), (-16.45, -37.03, 17.8))
        if not p2_only:
            p1 = interpolate(t, 565, 592, p1, (-13.6, -37.03, 17.8))
            p1 = interpolate(t, 605, 624, p1, (-15.9, -35, 17.8))
        p2 = interpolate(t, 60, 200, (-16.45, -19, 17.8), (-16.45, -34, 17.8))
        p2 = interpolate(t, 200, 230, p2, (*c.STAGE, 17.8))
        if p2_only:
            p2 = interpolate(t, 574, 611, p2, (-13.4, -38.3, 17.8))
        elif t >= 622:
            p2 = interpolate(t, 622, 643, p2, (-13.4, -38.3, 17.8))
        if t >= take+33:
            p2 = interpolate(t, take+33, hit, p2, (-19.8, -46.4, 17.8))
        if t > launch:
            p2 = (p2[0], p2[1]-.24*(t-launch), 17.8+.05*(t-launch))
        tag = 0 if t < 231 else 16 if t < 401 else 128 if t < take else 32
        if tag in (16, 32):
            x, y, z = p1 if tag == 16 else p2
            barrel = (x, y, z+1.5)
            clock.extend([f"READ {t} Cask_30:23:tonneau_boum:BNT_TonneauFuse {tag//16} 0"]*passes)
        elif 401 <= t < 521:
            barrel = (-16, -39-.3*(t-401), 20)
        else:
            barrel = c.OUTLET if t == 521 else (-13.3, -39.9, 18.42) if t > 521 else (-16, -39, 18.42)
        clock.append(f"LEVEL {t} {t} Cask_30")
        age = t-launch
        clip = (92 << 16) + age % 7+1 if age >= 0 else 1
        if wait and age >= 0:
            if age % 14 == 13:
                clip = 0
            elif age < 13:
                clip = (96 << 16) + max(1, (age+1)//2)
            else:
                clip = (92 << 16) + (age % 14+1)//2+1
        keys = [samples[0][2], samples[1][2], 0, 0, 65536, 65536, 0, 0, 1, clip, 0, 0]
        a = ",".join(map(str, (*c.BARREL, 40 if t == 520 else 46, 0, 0, *barrel)))
        f = {"LIFE": [0, 0], "SCENE": [0], "EGATE": [0], "OWNERS": [1, 2, 0, 0], "HEADING": [1],
             "SAMPLES": [int(t > 1), samples[0][0], 2*int(t > 1), samples[1][0], 0, 0, 0, 0],
             "KEYS": keys, "STATE": [*p1, 1, *p2],
             "WORLD": [12, 12, 3, 0, a+(f",{tag}" if tag else ""),
                       "35,porte,OLD_porte,46,0,0,-16.5521,-25.4067,17.788",
                       "20,flamme,BNT_EnferDeDant,46,0,0,-19.8243,-46.4018,18.9629"]}
        f = {k: list(map(str, v)) for k, v in f.items()}
        if 561 <= t < take:
            world.append(f"PLATFORM {t} 1 23,696,-32760,0,32760,696,0,R0")
        world.extend(f"{k} {t} {' '.join(v)}" for k, v in f.items())
        for seat in (1, 2):
            files[f"p{seat}.log"].extend([
                f"KEYS {t} {' '.join(f['KEYS'])}", f"ACTIVE {t} 3", f"SAMPLE {t} {samples[seat-1][0]}",
                f"STATE {t} {' '.join(f['STATE'])}", f"WORLD {t} {' '.join(f['WORLD'])}"])
        moves.append(f"MOVE1 {t} 2 2 Cask_30 {keys[1]} 255 {keys[1]} 0 1 {old_clip} " +
                     " ".join(map(str, previous or p2)))
        previous, old_clip = p2, clip
        for seat, (seq, src, mask) in enumerate(samples, 1):
            if mask & 15:
                files["host.heading.log"].append(
                    f"HEADING1 {t} {seat} {seat} Cask_30 {mask} {seat} {seq} 16385 0 1")
            if seq:
                native.append(f"POLL {t} {seat} {seq} {seat} {mask} {t-src} OK 0")
        native.append(f"FRAME {t} {t}")
        for i, mask in enumerate(pilot.commands(t, f)):
            seq, sent, key = samples[i]
            if t < last and (not seq or t-sent >= 3 or key != mask):
                samples[i] = seq+1, t, mask
                core = f"{t} {i+1} {i+1} {seq+1} {mask} {t}"
                relay.extend([f"RECV {core} {t} OK", f"COMMIT {core} {i+1} OK"])
    for name, lines in files.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")


class CaskTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)

    def test_wait_and_direct_accept_only_powered_flight(self):
        for wait in (True, False):
            with self.subTest(wait=wait):
                fixture(self.folder, wait)
                result = c.Visit(self.folder).audit()
                self.assertEqual((result["take"], result["hit"], result["launch"]),
                                 (667, 775, 775+int(wait)))
                self.assertEqual(result["loop"], 790 if wait else 775)
                self.assertEqual(result["repeated_updates"], {737: 1, 797: 0} if wait else {})
                self.assertEqual(result["flight_ticks"], 36)
                self.assertEqual(result["pilot"], "round3")
                self.assertGreater(result["p2_distance"], 8)

    def test_p2_only_requires_native_wake_then_powered_flight(self):
        for wait in (True, False):
            with self.subTest(wait=wait):
                fixture(self.folder, wait, p2_only=True)
                visit = c.Visit(self.folder)
                proof = visit.audit(p2_only=True)
                self.assertEqual(proof["pilot"], "round4")
                self.assertEqual([proof[k] for k in ("wake", "contact", "take", "launch")],
                                 [607, 615, 633, 775+int(wait)])
                gate = proof["p2_only_r5"]
                self.assertGreater(gate["p1_min_to_take"], 3)
                self.assertLess(max(gate["p2_previous"], gate["p2"]), 3)
                with self.assertRaisesRegex(ValueError, "Unproven P1 wake"):
                    visit.audit()
                visit.calls[23, 780].remove((0, c.DELTA, -1))
                with self.assertRaisesRegex(ValueError, "sequence at 780"):
                    visit.audit(p2_only=True)

    def test_p2_only_rejects_ambiguous_evidence(self):
        fixture(self.folder, p2_only=True)
        for fault, reason in (
                ("idle-p1-close", "P1 assisted"), ("p1-key", "P1 assisted"),
                ("p1-late", "P1 entered"), ("p2-before", "exclusive P2"),
                ("p2-boundary", "exclusive P2"), ("rider", "unoccupied"),
                ("failed-poll", "true native R5"), ("poll-gap", "Incomplete returned R5"),
                ("false-i6", "sequence at 607"), ("reordered", "true native R5"),
                ("early-read", "Premature"), ("wake-contact", "Premature"),
                ("missing-contact", "fresh P2 collision"), ("missing-axis", "Missing P2 axis")):
            with self.subTest(fault=fault):
                v = c.Visit(self.folder)
                if fault == "idle-p1-close":
                    # Intervene between polls, not just at the wake edge.
                    v.frames[593]["STATE"][:3] = ["-15", "-39", "17.8"]
                elif fault == "p1-key":
                    v.frames[558]["KEYS"][0] = "4"
                elif fault == "p1-late":
                    for t in range(634, 641):
                        v.frames[t]["STATE"][0] = str(-16.45+.25*(t-633))
                elif fault == "p2-before":
                    v.frames[606]["STATE"][4:] = ["-13.3", "-34", "17.8"]
                elif fault == "p2-boundary":
                    # Same XY, exactly three units vertically: XYZ is strict.
                    v.frames[607]["STATE"][4:] = ["-13.3", "-39.9", "21.42"]
                elif fault == "rider":
                    v.frames[604]["PLATFORM"][-1] = "23,696,-32760,0,32760,696,0,R2"
                elif fault == "failed-poll":
                    # Leave the subsequent R6 Lesser=1 in place.
                    v.calls[23, 607][1] = (1, "eCond_Lesser", 0)
                elif fault == "poll-gap":
                    v.calls[23, 599].clear()
                elif fault == "false-i6":
                    v.calls[23, 607][2] = (1, "eCond_IsInComport", 0)
                elif fault == "reordered":
                    v.calls[23, 607][4:6] = v.calls[23, 607][5:3:-1]
                elif fault == "early-read":
                    v.reads[23, 607] = 2
                elif fault == "wake-contact":
                    v.calls[23, 607][-1] = (1, c.CONTACT, 1)
                elif fault == "missing-contact":
                    v.calls[23, 615].clear()
                elif fault == "missing-axis":
                    path = self.folder/"host.heading.log"
                    path.write_text("".join(line for line in path.read_text().splitlines(True)
                                            if not 561 <= int(line.split()[1]) <= 607))
                with self.assertRaisesRegex(ValueError, reason):
                    v.audit(p2_only=True)

    def test_independent_corruptions(self):
        fixture(self.folder)
        read = "READ 737 Cask_30:23:tonneau_boum:BNT_TonneauFuse 2 0"
        flight = "READ 797 Cask_30:23:tonneau_boum:BNT_TonneauFuse 2 0"
        flame = "READ 774 Cask_30:20:flamme:BNT_EnferDeDant 2 0"
        for name, before, after in (
            ("host.interaction.log", read, read[:-3]+"1 0"),
            ("host.interaction.log", read, read[:-1]+"1"),
            ("host.interaction.log", read, read+"\n"+read),
            ("host.interaction.log", read+"\n", ""),
            ("host.interaction.log", flight+"\n", ""),
            ("host.interaction.log", flame, flame+"\n"+flame),
            ("host.interaction.log", "READ 738 ", "READ 700 "),
            ("host.trace.ai", "737 23 1 eCond_HitByCollider 0", "737 23 1 eCond_HitByCollider 1"),
            ("host.trace.ai", "797 23 0 "+c.MODULE, "797 23 0 eProc_None"),
            ("host.trace.ai", "797 23 1 eCond_CollideWithNothing 1", "797 23 1 eCond_CollideWithNothing 0"),
            ("host.trace", "ENTRY 9 BEGIN 40", "ENTRY 9 BEGIN 41"),
            ("host.trace", "521 Cask_30 23 15 20 1 1 5", "521 Cask_30 23 15 20 1 1 4"),
            ("host.trace", "776 Cask_30 23 15 20 0 4 3", "776 Cask_30 23 15 20 0 4 2"),
            ("host.trace", "776 Cask_30 23 15 20 1 2 3", "776 Cask_30 23 15 20 1 2 1"),
            ("host.trace.ai", "647 23 1 "+c.CONTACT+" 1", "647 23 1 "+c.CONTACT+" 0"),
            ("host.trace.ai", "599 23 1 eCond_Lesser 1", "599 23 1 eCond_Lesser 0"),
            ("host.trace.ai", "599 23 1 "+c.CONTACT+" 0", "599 23 1 "+c.CONTACT+" 1"),
            ("host.trace.ai", "647 23 1 eCond_HierIsSonOfActor 0", "647 23 1 eCond_HierIsSonOfActor 1"),
            ("host.world.log", "PLATFORM 647 1 23,696,-32760,0,32760,696,0,R0",
             "PLATFORM 647 1 23,696,-32760,0,32760,696,0,R2"),
            ("host.heading.log", "16385 0 1", "16385 1 0"),
            ("host.heading.log", "HEADING1 577 1 1", "HEADING1 577 2 1"),
            ("host.interaction.log", "CAGE_RULE Cask_30 1", "CAGE_RULE Cask_10 1"),
            ("host.interaction.log", "CAGE_RULE Cask_30 1", "CAGE_RULE Cask_30 9999"),
            ("host.trace.ai", "774 20 1 eProc_SetColliderReal", "774 21 1 eProc_SetColliderReal"),
            ("host.trace.ai", "775 23 1 eCond_Equal 1", "775 23 1 eCond_Equal 0"),
            ("host.trace.ai", "776 23 1 "+c.WAIT, "776 23 1 eProc_None"),
            ("host.trace.ai", "776 23 1 eProc_ChangeComportReflex", "776 23 1 eProc_None"),
            ("host.trace.ai", "780 23 0 "+c.DELTA, "780 23 1 "+c.DELTA),
            ("host.trace.ai", "780 23 0 "+c.MODULE, "780 23 0 "+c.SPEED),
            ("host.interaction.log", "LEVEL 773 773", "LEVEL 773 770"),
            ("host.interaction.log", "653 Cask_30:23:tonneau_boum:BNT_TonneauFuse 2",
             "653 Cask_30:23:tonneau_boum:BNT_TonneauFuse 1"),
            ("host.interaction.log", "774 Cask_30:20:flamme:BNT_EnferDeDant 2",
             "774 Cask_30:20:flamme:BNT_EnferDeDant 1"),
            ("host.interaction.log", "780 Cask_30:23:tonneau_boum:BNT_TonneauFuse 2",
             "780 Cask_30:23:tonneau_boum:BNT_TonneauFuse 1"),
            ("host.world.log", "OWNERS 681 1 2", "OWNERS 681 1 7"),
            ("host.world.log", "LIFE 702 0", "LIFE 702 2"),
            ("host.world.log", "WORLD 520 12 12 3 0", "WORLD 520 12 12 3 1"),
            ("host.world.log", "WORLD 775 12 12 3 0 23,", "WORLD 775 12 12 3 0 24,"),
            ("host.world.log", "SCENE 777 0", "SCENE 777 0\nSCENE 777 0"),
            ("host.movement.log", "MOVE1 725 2 2", "MOVE1 725 2 1"),
            ("native.input.log", "POLL 717 2", "POLL 717 3"),
            ("relay.input.log", "RECV 375 1 1", "RECV 375 1 2"),
            ("p2.log", "WORLD 790 12 12 3 0 23,", "WORLD 790 12 12 3 0 24,"),
            ("p1.log", "SAMPLE 414 ", "SAMPLE 412 "),
        ):
            with self.subTest(before=before):
                path = self.folder/name
                original = path.read_text()
                self.assertIn(before, original)
                path.write_text(original.replace(before, after, 1))
                try:
                    with self.assertRaises(ValueError):
                        c.Visit(self.folder).audit()
                finally:
                    path.write_text(original)

    def test_animation_boundaries(self):
        fixture(self.folder)
        frames = c.frames_from(self.folder/"host.world.log")
        for t, bad in ((777, 0), (783, 92 << 16 | 2), (790, 0), (793, 0),
                       (795, 96 << 16 | 1), (802, 92 << 16 | 8), (804, 92 << 16 | 2)):
            with self.subTest(t=t):
                original = frames[t]["KEYS"][9]
                frames[t]["KEYS"][9] = str(bad)
                with self.assertRaises(ValueError):
                    c.flight_clips(frames, 776, 812)
                frames[t]["KEYS"][9] = original

    @unittest.skipUnless(os.getenv("CASK_ARCHIVE"), "Set CASK_ARCHIVE to the original evidence root")
    def test_recorded_powered_flight(self):
        logs = Path(os.environ["CASK_ARCHIVE"])/"cask-powered-wgy48gaj"
        visit = c.Visit(logs)
        result = visit.audit()
        self.assertEqual(result["pilot"], "round2")
        # A genuine powered flight with P1 assistance is not a P133 pass.
        with self.assertRaisesRegex(ValueError, "P1 assisted"):
            visit.audit(p2_only=True)
        with self.assertRaisesRegex(ValueError, "diverged from pilot"):
            c.controls(logs, visit.frames, p2_only=True)
        # Phase projection only: reuse the measured south-run displacement
        # from first applied UP (622), not the assisted run's AI result.
        solo = c.Pilot(p2_only=True)
        commands = {t: solo.commands(t, f) for t, f in visit.frames.items()}
        start = next(t for t in commands if t >= result["floor"] and commands[t][1])
        self.assertEqual(commands[start], (0, 1))
        self.assertEqual(start, 570)
        barrel = visit.barrel(result["floor"])[0]
        for delay in range(1, 5):
            def projected(t):
                return math.dist(c.hero(visit.frames[622+t-start-delay], 2), barrel)
            self.assertGreater(projected(599), 3)
            self.assertLess(max(projected(606), projected(607)), 3)
        self.assertEqual(result["repeated_updates"], {827: 1, 939: 0})
        self.assertEqual([result[k] for k in ("take", "flame", "hit", "launch", "loop",
                                              "last_attached", "impact", "return_after_flight")],
                         [683, 872, 872, 873, 887, 975, 976, 981])
        self.assertEqual(result["flight_ticks"], 102)
        self.assertEqual((result["p2_distance"], result["barrel_distance"]), (33.989, 34.887))
        with self.assertRaisesRegex(ValueError, "diverged from pilot"):
            visit.audit(allow_round2=False)
        new, old = c.Pilot(), c.Pilot(replay_round2=True)
        changes = {}
        for t, f in visit.frames.items():
            before, after = old.commands(t, f), new.commands(t, f)
            if before != after:
                changes[t] = before, after
            if t >= 873:
                self.assertEqual(after, (0, 0))
        self.assertEqual(changes, {t: ((0, 2), (0, 0)) for t in range(883, 887)})
        # A late gap must fail even after the initial 36 ticks passed.
        for key, event, error in (
                ((23, 939), (0, c.DELTA, -1), "sequence at 939"),
                ((23, 976), (1, c.STORE, -1), "edge without storage"),
                ((23, 976), (1, c.COLLIDERS[0], -1), "sequence at 976"),
                ((26, 981), (1, "eProc_ActivateObject", -1), "sequence at 981")):
            with self.subTest(key=key, event=event):
                calls = visit.calls[key]
                index = calls.index(event)
                calls.pop(index)
                try:
                    with self.assertRaisesRegex(ValueError, error):
                        visit.audit()
                finally:
                    calls.insert(index, event)

    def test_motion_and_attachment(self):
        fixture(self.folder)
        for mode in ("detached", "wrong-seat", "stored", "stalled", "wrong-clip"):
            with self.subTest(mode=mode):
                visit = c.Visit(self.folder)
                for t in range(780, len(visit.frames)+1):
                    f = visit.frames[t]
                    b = f["WORLD"][4].split(",")
                    if mode == "detached":
                        b[6] = "90"
                    elif mode == "wrong-seat":
                        b[9] = "16"
                    elif mode == "stored":
                        b[3] = "40"
                    elif mode == "wrong-clip":
                        f["KEYS"][9] = "8716301"
                    else:
                        f["STATE"] = visit.frames[779]["STATE"]
                        b = visit.frames[779]["WORLD"][4].split(",")
                    f["WORLD"][4] = ",".join(b)
                with self.assertRaises(ValueError):
                    visit.audit()

    @unittest.skipUnless(os.getenv("CASK_ARCHIVE"), "Set CASK_ARCHIVE to the original evidence root")
    def test_recorded_stalled_return(self):
        logs = Path(os.environ["CASK_ARCHIVE"])/"cask-powered-l0jhj2ux"
        visit = c.Visit(logs)
        report = visit.observe()
        self.assertEqual(report["return_gate"], dict(
            floor=571, wake=None, polls=72, failed=72, p2_only_in_range=64,
            nearest=[4.448, 1.8747], no_rider=580, released=580, moving=[0, 41]))
        self.assertEqual((report["p2_ticks"], report["flame_attempts"]), (0, []))
        self.assertEqual(visit.ticks(c.CONTACT, 1), [211])
        self.assertEqual(visit.ticks(c.SPEED), [403])
        self.assertEqual(visit.ticks(c.STORE), [522])
        with self.assertRaisesRegex(ValueError, "I6 at 571 but never entered R6"):
            visit.audit()
        with self.assertRaisesRegex(ValueError, "I6 at 571 but never entered R6"):
            visit.audit(p2_only=True)
        # 64 geometry-only opportunities are not true native comparisons.
        polls = [t for t in visit.ticks("eFunc_DistanceToPerso") if t >= 571]
        inside = [t for t in polls if all(math.dist(c.hero(visit.frames[i], 2), visit.barrel(i)[0]) < 3
                                         for i in (t-1, t))]
        self.assertEqual(inside, list(range(639, 1144, 8)))
        self.assertTrue(all(visit.calls[23, t][1] == (1, "eCond_Lesser", 0) for t in inside))
        p2 = c.Pilot(p2_only=True)
        solo = {t: p2.commands(t, f) for t, f in visit.frames.items()}
        self.assertEqual(solo[375], (32, 0))
        self.assertFalse(any(a for t, (a, _) in solo.items() if t >= 403))
        self.assertIn(solo[578][1], c.DIRECTIONS)
        self.assertEqual(solo[647], (0, 0))
        # Independently bind the old controls (different pilot) to both
        # live leases; P2 really did stop, not lose its input stream.
        received, commits = c.relay_inputs(logs, visit.frames[1]["OWNERS"])
        polls = c.mailboxes(logs, len(visit.frames), complete=True)
        for t in range(571, 1151):
            f = visit.frames[t]
            self.assertEqual(f["OWNERS"], ["1", "2", "0", "0"])
            for seat in (1, 2):
                gen, seq = map(int, f["SAMPLES"][2*seat-2:2*seat])
                key = int(f["KEYS"][seat-1])
                self.assertEqual(polls[t, seat], (seq, seat, key))
                self.assertEqual(received[seat][seq][1], key)
                self.assertEqual(commits[seat, seq][1:], (gen, key))
            self.assertEqual(visit.moves[t][3], int(f["KEYS"][1]))
        pilot = c.Pilot()
        commands = {t: pilot.commands(t, f) for t, f in visit.frames.items()}
        self.assertEqual(commands[13], (0, 1))
        self.assertEqual(commands[375], (32, 0))
        self.assertEqual(commands[571], (0, 0))
        self.assertEqual(commands[574], (4, 0))
        self.assertEqual(commands[647], (4, 0))  # old P1 is still too far away

    def test_separated_range_gate_with_input_delay(self):
        # Simple motion feedback check, not a native physics simulation.
        # Use the measured plateau and vary both delay and return time.
        for delay in (1, 2, 3, 4):
            with self.subTest(delay=delay):
                pilot = c.Pilot()
                p1 = [-16.6293, -37.0309, 17.8234]
                p2 = [-13.3, -34, 17.823]
                barrel = (-13.3035, -39.9228, 18.4234)
                pending = [(0, 0)]*delay
                gated = set()
                for age in range(200):
                    xyz = barrel if age else c.OUTLET
                    token = ",".join(map(str, (*c.BARREL, 46, 0, 0, *xyz, 128)))
                    f = {"STATE": [*p1, 1, *p2], "WORLD": ["12", "12", "1", "0", token]}
                    command = pilot.commands(500+delay*13+age, f)
                    pending.append(command)
                    for point, mask in zip((p1, p2), pending.pop(0)):
                        if mask:
                            dx, dy = bool(mask & 4)-bool(mask & 8), bool(mask & 2)-bool(mask & 1)
                            point[0] += .15*dx/math.hypot(dx, dy)
                            point[1] += .15*dy/math.hypot(dx, dy)
                    if math.dist(p1, barrel) < 3:
                        gated.add(age % 8)
                        self.assertGreater(math.dist(p2, barrel), 3)
                    if command[1]:
                        self.assertGreater(math.dist(p1, barrel), 3)
                        self.assertEqual(len(gated), 8)
                    if math.dist(p2, barrel) < 2 and not any(pending[-1]):
                        break
                else:
                    self.fail("No separate P2 approach and stop")

    @unittest.skipUnless(os.getenv("CASK_ARCHIVE"), "Set CASK_ARCHIVE to the original evidence root")
    def test_recorded_controls_and_ordinary_throws(self):
        for name, take in (("barrel-p2-hcwr_xwm", 667), ("barrel-guests-2oem4_nl", 668)):
            visit = c.Visit(Path(os.environ["CASK_ARCHIVE"])/name)
            self.assertEqual(visit.observe()["take"], take)
            with self.assertRaisesRegex(ValueError, "Missing powered I3/R3"):
                visit.audit()
            pilot = c.Pilot()
            commands = {t: pilot.commands(t, f) for t, f in visit.frames.items()}
            self.assertEqual(commands[375], (32, 0))
            self.assertEqual(commands[take+31], (0, 0))
            self.assertIn(commands[take+32][1], c.DIRECTIONS)
            self.assertFalse(any(mask & 32 for _, mask in commands.values()))

    def test_socket_pilot(self):
        for p2_only in (False, True):
            with self.subTest(p2_only=p2_only):
                self.socket_pilot(p2_only)

    def socket_pilot(self, p2_only):
        fixture(self.folder, p2_only=p2_only)
        frames = c.frames_from(self.folder/"host.world.log")

        class Peer:
            seq = 0

            def __init__(self, slot):
                self.slot = slot
                self.writer = self
                self.sent = {}
                self.lines = iter(self.feed())

            def feed(self):
                yield b"TIMED 1\n"
                yield b"HEADING 1\n"
                yield b"LEVEL 1 Cask_30\n"
                for t, f in frames.items():
                    yield f"KEYS {t} {' '.join(f['KEYS'])}\n".encode()
                    yield f"ACTIVE {t} 3\n".encode()
                    yield f"SAMPLE {t} {f['SAMPLES'][2*self.slot-1]}\n".encode()
                    for kind in ("STATE", "WORLD"):
                        yield f"{kind} {t} {' '.join(f[kind])}\n".encode()

            async def _line(self):
                return next(self.lines, b"")

            async def drain(self):
                pass

            def write(self, line):
                if line.startswith(b"INPUTT "):
                    _, _, mask, source, heading = line.split()
                    if heading != b"16385":
                        raise AssertionError("Wrong timed camera")
                    self.sent[int(source)] = int(mask)
                elif not line.startswith(b"TIMED\nHEADING\n"):
                    raise AssertionError("Missing axis negotiation")

        p1, p2 = Peer(1), Peer(2)
        for peer in (p1, p2):
            out = io.BytesIO()
            asyncio.run(c.stream(peer, len(frames), out, p2_only=p2_only))
            self.assertEqual(out.getvalue().decode(), (self.folder/f"p{peer.slot}.log").read_text())
        self.assertEqual(p1.sent[375], 32)
        if p2_only:
            self.assertFalse(any(v for t, v in p1.sent.items() if t >= 382))
            self.assertEqual(p2.sent[570], 1)
            self.assertEqual(p2.sent[608], 0)
        else:
            self.assertIn(4, p1.sent.values())
            self.assertIn(10, p1.sent.values())
            self.assertFalse(any(v for t, v in p2.sent.items() if 560 <= t < 615))
        self.assertTrue(all(v in (0, *c.DIRECTIONS) for v in p2.sent.values()))
        self.assertTrue(any(v for t, v in p2.sent.items() if 700 <= t <= 770))
        self.assertFalse(any(v for t, v in p2.sent.items() if t > 775))


if __name__ == "__main__":
    unittest.main()
