"""Reduced reader vectors only. No sessions, evidence directories or saves."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock

from net.server import LiveSeats, Peer
from qa import earth_board as earth
from qa.earned_drop import intersections, triangles


def frame(pos, platform, rider, seq=0):
    return dict(STATE=[*map(str, earth.LEDGE), "1", *map(str, pos)],
                WORLD=["12", "12", "1", "0", "22,plate_forme,IVP_plateforme,206,0,0,"
                       + ",".join(map(str, platform))],
                PLATFORM=["1", f"22,18794,26841,0,-26841,18794,0,R{rider}"],
                LIFE=["0", "0"], MAXHP=["30", "30"], SCENE=["0"], EGATE=["0"],
                KEYS=["0"]*12, SAMPLES=(["1", str(seq), "2", str(seq)] if seq else ["0"]*4)+["0"]*4,
                HEADING=["1"], OWNERS=["1", "2", "0", "0"])


def entry_frame(pos, lift=0, seq=0):
    f = frame(pos, earth.STATION, 0, seq)
    f["WORLD"][2] = "2"
    f["WORLD"].append("50,matos_terre,SUN_Porte_Simpl,46,0,0,-15480.3,3383.76,"
                      + str(round(earth.DOOR[2]+lift, 2)))
    return f


class Course(unittest.TestCase):
    @unittest.skipUnless((earth.ROOT/"patched/local.json").is_file(), "Installed PC levels unavailable")
    def test_installed_route(self):
        retail = earth.retail
        earth.layout()
        data = retail.read_level(retail.levels(), earth.SNA, retail.DIGESTS)
        word, ptr = retail.cage_readers(data)
        faces = [f for ipo in (0x26954, 0x2980c, 0x281b4, 0x27480, 0x26b5c, 0x27174, 0x26d64, 0x27ca0)
                 for f in triangles(data, ptr, ipo) if f[2][2] > .75]
        self.assertEqual(word(ptr(ptr(0x47c8c)+12)) >> 16, 0x40)
        for x, y, elem in [(-15474.4, 3381.02, 0x3b528), (-15476.15, 3382.94, 0x3b528),
                           (-15480.55, 3383.25, 0x5716c), (earth.FAR_SIDE, 3383.45, 0x57078),
                           (-15486.4, 3384.15, 0x57078)]:
            hits = intersections(faces, (x, y, -7285), (x, y, -7287))
            self.assertIn(elem, [identity[0] for _, identity, _ in hits])
        floors = earth.layout()
        for point, expected in ((earth.LEDGE, "deck"), (earth.LANDING, "shelf"),
                                ((-15480.25, 3383.35474, -7286.2085), "throat")):
            x, y, z = point
            self.assertEqual({name for _, name, _ in intersections(floors, (x, y, z+.15),
                                                                    (x, y, z-.15))}, {expected})
        for name, x, y, z in earth.COURSE:
            if name in ("wall", "traverse", "board"):
                continue
            with self.subTest(name=name):
                hits = list(intersections(faces, (x, y, z+1), (x, y, z-1)))
                self.assertTrue(hits)
                self.assertTrue(any(abs(point[2]-z) < .6 for _, _, point in hits))

    def test_echo_release_hover_and_stall(self):
        p = earth.Pilot(earth.RUNNER)
        f = frame(earth.COURSE[0][1:], earth.STATION, 0)
        self.assertEqual(p.step(195, f), 26)
        f["KEYS"][1] = "26"
        self.assertEqual(p.step(198, f), 26)
        self.assertEqual(p.step(215, f), 10)
        f["KEYS"][1] = "10"
        self.assertEqual(p.step(218, f), 10)
        self.assertEqual(p.step(235, f), 26)
        self.assertEqual(p.step(556, f), 0)
        self.assertEqual(p.stop[1], "blocked_shelf")

    def test_guest_moves_on_first_frame_bends_west_and_brakes(self):
        p = earth.Pilot(earth.RUNNER)
        f = entry_frame(earth.SPAWN)
        self.assertIsNone(earth.Pilot().command(1, 1, f, 3300))
        self.assertIsNone(earth.Pilot(earth.LEGACY).command(2, 1, f, 3300))
        key, src, axis = p.command(2, 1, f, 3300)
        self.assertEqual((key, src), (1, 1))
        self.assertAlmostEqual((axis-1)*360/65536, 298.3, delta=.2)
        turn = entry_frame((-15474.3, 3381.1, -7286.22), 3)
        self.assertGreater(p.command(2, 39, turn, 3300)[2], axis)
        gate = entry_frame((-15480.5, 3383.45, -7286.22), 2)
        self.assertEqual(p.command(2, 81, gate, 3300)[0], 1)
        brake = entry_frame((-15485.4, 3384.1, -7286.22))
        self.assertEqual(p.command(2, 115, brake, 3300)[0], 0)
        self.assertEqual(p.step(194, brake), 0)
        self.assertNotEqual(p.step(195, brake), 0)
        self.assertIsNone(p.stop)

    def test_closed_gate_stops_without_a_retry(self):
        p = earth.Pilot(earth.RUNNER)
        f = entry_frame((-15478.92, 3384.84, -7286.22))
        self.assertEqual(p.step(94, f), 0)
        self.assertEqual(p.stop[1], "missed_door_50")
        self.assertEqual(p.step(195, f), 0)

    def test_door_requires_height_ground_and_clearance(self):
        edges = [(2, 1, 2), (6, 2, 5), (66, 5, 6), (66, 6, 4), (94, 4, 2)]
        report = {"entry": {"door": edges}}
        p = earth.Pilot(earth.RUNNER)
        frames, steps = {}, {}
        for t in range(1, 196):
            pos = (max(-15486.4, -15472.3-.13*max(0, t-12)), 3383.8, -7286.22)
            f = frames[t] = entry_frame(pos, max(0, min((t-5)/12, (94-t)/6)))
            steps[t] = 1, pos
            p.step(t, f)
        earth.crossing(frames, steps, p, report)
        t = report["door_crossing"]["tick"]
        steps[t] = 0, steps[t][1]
        with self.assertRaisesRegex(ValueError, "grounded"):
            earth.crossing(frames, steps, p, report)
        steps[t] = 1, steps[t][1]
        frames[110] = entry_frame(earth.SPAWN)
        with self.assertRaisesRegex(ValueError, "far shelf"):
            earth.crossing(frames, steps, p, report)
        frames[66] = entry_frame(earth.SPAWN)
        with self.assertRaisesRegex(ValueError, "door lift"):
            earth.crossing(frames, steps, p, report)

    def test_wall_sign_and_unarmed_station(self):
        p = earth.Pilot()
        p.leg = 4
        wall = frame((-15523, 3390, -7285), earth.STATION, 0)
        wall["KEYS"][1] = "4"
        self.assertEqual(p.step(300, wall), 4)
        wall["STATE"][5] = "3391"
        self.assertEqual(p.step(314, wall), 8)
        p.leg = len(earth.COURSE)-1
        f = frame(earth.COURSE[-2][1:], (*earth.STATION[:2], -7300.17), 0)
        self.assertEqual(p.step(320, f), 0)
        f = frame(earth.COURSE[-2][1:], earth.STATION, 0)
        for t in range(321, 410):
            self.assertEqual(p.step(t, f), 0)
        self.assertEqual(p.step(410, f), 24)
        self.assertEqual(p.step(411, frame(earth.STATION, earth.STATION, 2)), 0)
        self.assertEqual(p.step(412, f), 0)

    def test_north_shelf_and_terminal_stop(self):
        p = earth.Pilot()
        lip = frame(earth.COURSE[0][1:], earth.STATION, 0)
        key, src, heading = p.command(2, 216, lip, 3300)
        self.assertEqual((key, src), (17, 216))
        self.assertAlmostEqual((heading-1)*360/65536, 309.25, delta=.2)
        lip["KEYS"][1] = "17"
        self.assertEqual(p.step(218, lip), 17)
        self.assertEqual(p.step(235, lip), 1)
        lip["KEYS"][1] = "1"
        self.assertEqual(p.step(237, lip), 1)
        self.assertEqual(p.step(255, lip), 17)
        land = frame(earth.LANDING, earth.STATION, 0)
        land["KEYS"][9] = str(143 << 16 | 1)
        land["WORLD"][1] = "9"
        self.assertEqual(p.step(320, land), 0)
        self.assertEqual(p.stop[1], "terminal_guest")
        self.assertEqual(p.step(330, lip), 0)

    def test_final_jump_needs_an_airborne_approach(self):
        pilot = earth.Pilot()
        pilot.stop = (370, "contact", earth.STATION)
        pilot.jumps = {name: dict(request=298, down=300, up=318) for name in
                       ("shelf", "wall", "drop", "top", "bank", "board")}
        rim = earth.COURSE[-2][1:]
        steps = {t: (int(t == 300), rim) for t in range(300, 371)}
        frames = {t: frame(rim, earth.STATION, 0) for t in steps}
        with self.assertRaisesRegex(ValueError, "final jump"):
            earth.approach(pilot, frames, steps)
        frames[335]["STATE"][6] = str(rim[2]+4)
        earth.approach(pilot, frames, steps)
        steps[367] = (1, rim)
        with self.assertRaisesRegex(ValueError, "final jump"):
            earth.approach(pilot, frames, steps)


class Ride(unittest.TestCase):
    def setUp(self):
        self.frames, self.steps, self.calls = {}, {}, {}
        x, y, z = earth.STATION
        for t in range(1, 100):
            point = (x+max(0, t-30)*.08, y, z)
            guest = (point[0], y, z+.9+max(0, 29-t)*.07)
            self.frames[t] = frame(guest, point, 2 if t >= 29 else 0)
            self.steps[t] = (25 if t >= 30 else 0), guest
            if t >= 30 and t % 2 == 0:
                self.calls[t] = [(1, earth.SPEED, -1), (2, earth.SON, 1)]
                if t % 8 == 4:
                    self.calls[t].append((3, earth.LOCK, -1))
        self.calls[30][:0] = [(1, earth.SON, 1), (1, "eProc_SendMusicRequest", -1),
                              (1, earth.FIX, -1), (1, "eProc_ChangeOneCustomBit", -1),
                              (1, "eProc_SetBrainComputeFrequency", -1),
                              (1, "eProc_ChangeMyComport", -1)]

    def check(self):
        return earth.journey(self.frames, self.steps, 30, self.calls)

    def test_neutral_translation_excludes_placement(self):
        self.assertAlmostEqual(self.check()["displacement"], .08*54)
        for t in range(30, 100):
            self.frames[t] = self.frames[29]
        with self.assertRaisesRegex(ValueError, "independent"):
            self.check()

    def test_missing_vacancy_guest_only_and_half_links(self):
        for t, tag in ((18, None), (29, "R1"), (55, "R3"), (67, "R0"), (98, None)):
            prev = self.frames[t].pop("PLATFORM")
            if tag:
                self.frames[t]["PLATFORM"] = ["1", prev[1][:-2]+tag]
            with self.subTest(t=t), self.assertRaises(ValueError):
                self.check()
            self.frames[t]["PLATFORM"] = prev
        for flags in (1, 8, 16):
            self.steps[64] = flags, self.steps[64][1]
            with self.assertRaisesRegex(ValueError, "parent"):
                self.check()

    def test_guest_motion_and_other_uid_are_not_platform_motion(self):
        for t in range(30, 100):
            f = self.frames[t]
            f["WORLD"][2] = "2"
            f["WORLD"].append("23"+f["WORLD"][4][2:])
            f["WORLD"][4] = self.frames[29]["WORLD"][4]
        with self.assertRaisesRegex(ValueError, "not riding"):
            self.check()

    def test_controller_evidence_and_neutral_control_required(self):
        for t in (30, 36):
            for index in (0, 1):
                event = self.calls[t].pop(index)
                with self.subTest(event=event), self.assertRaises(ValueError):
                    self.check()
                self.calls[t].insert(index, event)
        self.frames[65]["KEYS"][1] = "8"
        with self.assertRaisesRegex(ValueError, "Driven"):
            self.check()

    def test_native_brain_clock_and_if4(self):
        self.calls[37] = self.calls[36]
        with self.assertRaisesRegex(ValueError, "cadence"):
            self.check()
        del self.calls[37]
        self.calls[52].pop()
        with self.assertRaisesRegex(ValueError, "If4"):
            self.check()

    def test_native_placement_must_target_guest(self):
        self.steps[30] = 24, earth.LEDGE
        with self.assertRaisesRegex(ValueError, "placement not applied"):
            self.check()


class Feed(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        logs = {"relay.input.log": [], "native.input.log": [], "test.world.log": []}
        for s in (1, 2):
            logs[f"p{s}.log"] = [f"ID {s}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 3",
                                 "NAME 1 Player 1", "NAME 2 Player 2", "GENERATIONS 1 2 0 0",
                                 "HEADING 1", "LEVEL 1 Earth_20"]
            logs["relay.input.log"].extend([f"RECV 0 {s} {s} 1 0 0 0 STALE",
                                            f"COMMIT 0 {s} {s} 1 0 0 0 STALE"])
        for t in range(1, 7):
            seq = 2 if t > 3 else 0
            f = entry_frame(earth.SPAWN, seq=seq)
            f["STATE"][:3] = map(str, earth.SPAWN)
            if t > 1:
                f["KEYS"][1] = "1"
                f["SAMPLES"][2:4] = ["2", "3" if seq else "2"]
            for name in ("LIFE", "SCENE", "MAXHP", "OWNERS", "HEADING", "SAMPLES",
                         "KEYS", "EGATE", "STATE", "PLATFORM", "WORLD"):
                logs["test.world.log"].append(f"{name} {t} "+" ".join(f[name]))
            for s in (1, 2):
                log = logs[f"p{s}.log"]
                for kind in ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "ACTIVE",
                             "SAMPLE", "STATE", "PLATFORM", "WORLD"):
                    values = {"ACTIVE": ["3"], "SAMPLE": [f["SAMPLES"][2*s-1]]}.get(kind, f.get(kind))
                    log.append(f"{kind} {t} "+" ".join(values))
                if t == 3 or (t == 1 and s == 2):
                    n = 2 if t == 1 else s+1
                    log.append(f"INPUTT {n} {s-1} {t}"+(" 54311" if s == 2 else ""))
                    logs["relay.input.log"].extend([f"RECV {2*t+1} {s} {s} {n} {s-1} {t} {t} OK",
                                                    f"COMMIT {2*t+1} {s} {s} {n} {s-1} {t} {s} OK"])
                poll = int(f["SAMPLES"][2*s-1])
                if poll:
                    logs["native.input.log"].append(f"POLL {2*t} {s} {poll} {s} {s-1} 0 OK 0")
            logs["native.input.log"].append(f"FRAME {2*t} {t}")
        for name, lines in logs.items():
            (self.folder/name).write_text("\n".join(lines)+"\n")

    def check(self):
        frames = earth.timeline(self.folder/"test.world.log")
        earth.party(frames, earth.RUNNER)
        pilot = earth.sockets(self.folder, frames, 8, earth.RUNNER)
        self.assertEqual(pilot.ack_axes[2], 54311)

    def mutate(self, name, old, new):
        path = self.folder/name
        text = path.read_text()
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1))
        with self.assertRaises((ValueError, KeyError)):
            self.check()
        path.write_text(text)

    def test_pairing_on_both_sockets(self):
        self.check()
        for seat in (1, 2):
            self.mutate(f"p{seat}.log", ",R0", ",R2")
            self.mutate(f"p{seat}.log", "PLATFORM 3 ", "PLATFORM 4 ")
            self.mutate(f"p{seat}.log", "-15605.682", "-15505.682")
            self.mutate(f"p{seat}.log", f"SAMPLE 5 {seat+1}", "SAMPLE 5 1")
        self.mutate("test.world.log", ",R0", "")
        self.mutate("test.world.log", "26841,0,-26841", "0,0,-26841")
        self.mutate("test.world.log", "206,0,0", "202,0,0")

    def test_command_and_native_delivery(self):
        self.check()
        self.mutate("p2.log", "1 1 54311", "1 1 16385")
        self.mutate("relay.input.log", "RECV 7 2 2", "RECV 7 2 1")
        self.mutate("relay.input.log", "COMMIT 7 2 2 3 1 3 2 OK\n", "")
        self.mutate("native.input.log", "POLL 10 2 3 2 1 0", "POLL 10 2 3 2 1 15")
        self.mutate("native.input.log", "POLL 10 1 2 1", "POLL 10 1 2 2")
        self.mutate("native.input.log", "POLL 8 1", "POLL 4 1")
        self.mutate("test.world.log", "STATE 1", "STATE 2")

    def test_expiry_only_after_final_neutral_poll(self):
        path = self.folder/"relay.input.log"
        line = "COMMIT 348379300 1 1 0 0 6 0 EXPIRED\n"
        path.write_text(path.read_text()+line)
        self.check()
        for bad in (line.replace("6 0", "5 0"), line.replace("348379300", "330000000"),
                    line.replace("EXPIRED", "CLOSED"), line.replace("0 0 6", "0 1 6"), line+line):
            self.mutate("relay.input.log", line, bad)
        self.mutate("native.input.log", "FRAME 12 6", "FRAME 350000000 6")


class Readiness(unittest.TestCase):
    def test_subscriber_is_not_an_actor_until_first_input(self):
        # Exercise the relay protocol in memory, without a listener or host.
        peers, seats = {}, LiveSeats(2)
        for seat in (1, 2):
            peer = Peer(peers, seats)
            peer.link = Mock()
            peer.link.is_closing.return_value = False
            peer.link.get_write_buffer_size.return_value = 0
            peer.admit()
            peer.data_received(earth.SUBSCRIBE)
            if seat == 1:
                peer.data_received(b"INPUTT 1 0 0\n")
        self.assertEqual(seats.snapshot().ready, 1)
        self.assertEqual(seats.identities[:2], [1, 2])
        peer.send(b"OWNERS", 174, b"OWNERS 174 1 0 0 0\n")
        peer.link.write.assert_called_with(b"ACTIVE 174 1\n")
        peer.send(b"STATE", 174, b"STATE 174 1 2 3 1 1 2 3\n")
        peer.send(b"WORLD", 174, b"WORLD 174 12 -1 0 0\n")
        self.assertFalse(peer.current_frame(174))
        peer.data_received(b"INPUTT 1 0 0\n")
        self.assertEqual(seats.snapshot().ready, 3)
        self.assertEqual((peer.seq, peer.mask, peer.sample_tick), (1, 0, 0))
        peer.send(b"OWNERS", 175, b"OWNERS 175 1 2 0 0\n")
        peer.link.write.assert_called_with(b"ACTIVE 175 3\n")
        peer.send(b"STATE", 175, b"STATE 175 1 2 3 1 1 2 3\n")
        peer.send(b"WORLD", 175, b"WORLD 175 12 12 0 0\n")
        self.assertTrue(peer.current_frame(175))


class DeckJoin(unittest.TestCase):
    """Reduced subscribed prefix, activation and the first applied lip command."""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.trace = self.folder/"test.trace"
        self.frames = {}
        pair = ["ROSTER 3", "NAME 1 Player 1", "NAME 2 Player 2"]
        end = ["HEADING 1", "LEVEL 1 Earth_20"]
        two = "GENERATIONS 1 2 0 0"
        feeds = {1: ["ID 1", "INPUTT 1 0 0", "TIMED 1", "ROSTER 1", "NAME 1 Player 1",
                     "GENERATIONS 1 0 0 0", *end],
                 2: ["ID 2", "TIMED 1", *pair, two, *end]}
        relay = ["RECV 0 1 1 1 0 0 0 STALE", "COMMIT 0 1 1 1 0 0 0 STALE"]
        native, move, axes = [], [], []
        seq = {1: 1, 2: 0}
        for t in range(1, 201):
            if t == 26:
                feeds[1].extend([two, *pair])
            # Only P1 exists during the entry. Advance its template to the deck.
            host = tuple(a+(b-a)*min(1, (t-1)/duration)
                         for a, b, duration in zip(earth.SPAWN, earth.LEDGE, (125, 70, 12)))
            f = self.frames[t] = entry_frame(host, max(0, min((t-5)/12, (94-t)/6)))
            f["STATE"][:3] = map(str, host)
            f["KEYS"][1] = str(int(t > 195))
            if t < 176:
                f["OWNERS"] = ["1", "0", "0", "0"]
                f["MAXHP"][1] = "0"
                f["WORLD"][1] = "-1"
            if t == 169:
                f["WORLD"][2] = "3"
                f["WORLD"].append("84,GenCheckpoint,CHR_CheckP,14,0,0,-15488.6,3384.3,-7286.1")
            for s in (1, 2):
                if s == 2 and t < 26:
                    continue
                key = int(s == 2 and t > 195)
                if seq[s] > 1:
                    f["SAMPLES"][2*s-2:2*s] = [str(s), str(seq[s])]
                    native.append(f"POLL {t*2} {s} {seq[s]} {s} {key} 0 OK 0")
                elif t in (176, 177):
                    native.append(f"POLL {2*t} 2 1 0 0 {t-176} OK 0")
                for kind in earth.FEED:
                    values = {"ACTIVE": ["1" if t < 176 else "3"],
                              "SAMPLE": [f["SAMPLES"][2*s-1]]}.get(kind, f.get(kind))
                    feeds[s].append(f"{kind} {t} "+" ".join(values))
                if t%3 or s == 2 and t < 174:
                    continue
                seq[s] += 1
                src = 0 if s == 2 and t == 174 else t
                mask = int(s == 2 and t >= 195)
                axis = (" 53600" if mask else " 16385") if s == 2 and src else ""
                feeds[s].append(f"INPUTT {seq[s]} {mask} {src}{axis}")
                status = "OK" if src else "STALE"
                prefix = f"{2*t+1} {s} {s} {seq[s]} {mask} {t}"
                relay.extend([f"RECV {prefix} {src} {status}", f"COMMIT {prefix} {s if src else 0} {status}"])
            native.append(f"FRAME {2*t} {t}")
            if t >= 176:
                key = f["KEYS"][1]
                move.append(f"MOVE1 {t} 2 2 Earth_20 {key} 29439 {key} 767 1 1 -15488.89 3384.25 -7286.25")
                if key == "1":
                    axes.append(f"HEADING1 {t} 2 2 Earth_20 1 2 {f['SAMPLES'][3]} 53600 .414 -.910")
        life = ["LIFE 60 0 0 0 0 0", "LIFE 120 0 0 0 0 0",
                "MARKER_SAVE Earth_20 169 84 1 1 0 -15488.5986 3384.29712 -7286.10498 -15488.89 3384.25 -7286.25",
                "JOINPLACE 176 2 2 CURRENT -15488.89 3384.25 -7286.25", "LIFE 180 0 0 3 3 0"]
        for name, lines in {"p1": feeds[1], "p2": feeds[2], "native.input": native, "relay.input": relay,
                            "test.life": life, "test.movement": move, "test.heading": axes}.items():
            (self.folder/(name+".log")).write_text("\n".join(lines)+"\n")

    def check(self):
        earth.party(self.frames)
        pilot = earth.sockets(self.folder, self.frames, 3300)
        report = {"entry": {"end": 158, "door": [(2, 1, 2), (6, 2, 5), (66, 5, 6), (66, 6, 4), (94, 4, 2)]}}
        steps = earth.guest_steps(self.trace, self.frames, 201, pilot, report)
        earth.crossing(self.frames, steps, pilot, report)
        self.assertEqual(report["deck_join"]["first_step"], 176)
        self.assertEqual(report["native"]["moves"], 25)
        self.assertEqual(pilot.subscribed, 26)

    def test_join_without_guest_door_credit(self):
        self.check()
        obs = earth.observations(self.frames)
        self.assertIsNone(obs["gate"]["p2_plane"])
        self.assertIsNone(obs["gate"]["first_p2_travel"])
        self.assertEqual(obs["gate"]["first_p2_key"], 196)
        self.frames[60]["WORLD"][1] = "12"
        with self.assertRaisesRegex(ValueError, "vacant"):
            self.check()

    def test_reject_replacement_unpaired_or_unverified_guest(self):
        self.check()
        for name, before, after in (
                ("p1", "GENERATIONS 1 2", "GENERATIONS 1 3"),
                ("p2", "ACTIVE 64 1", "ACTIVE 64 3"),
                ("p2", "PLATFORM 26", "PLATFORM 27"),
                ("p2", "INPUTT 1 0 0", "INPUTT 1 0 174"),
                ("p2", "ACTIVE 176 3", "ACTIVE 176 1"),
                ("native.input", "POLL 352 2 1 0 0 0 OK 0\n", ""),
                ("test.movement", "MOVE1 176", "MOVE1 175"),
                ("test.movement", "1 1 -15488.89", "1 1 -15488.5"),
                ("test.heading", "53600", "16385"),
                ("test.life", "169 84 1 1", "169 84 1 3"),
                ("test.life", "CURRENT", "FLOOR"),
                ("test.life", "JOINPLACE 176", "JOINPLACE 177"),
                ("test.life", "JOINPLACE 176 2 2 CURRENT -15488.89 3384.25 -7286.25\n", ""),
                ("test.life", "LIFE 180", "DEATH_VIEW 178 2 22 0\nLIFE 180")):
            path = self.folder/(name+".log")
            text = path.read_text()
            self.assertIn(before, text)
            path.write_text(text.replace(before, after, 1))
            with self.subTest(name=name, before=before), self.assertRaises((ValueError, KeyError)):
                self.check()
            path.write_text(text)


class Native(unittest.TestCase):
    """Entry/lease clock vectors, independent of the pilot and rider vectors."""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.trace = Path(tmp.name)/"test.trace"
        self.trace.write_text(
            "VISIT 1 Earth_20\nEDGE 2 Earth_20 50 15 27 0 1 2\nEDGE 6 Earth_20 50 15 27 0 2 5\n"
            "EDGE 9 Earth_20 60 18 29 0 4 2\nENTRY 9 BEGIN 60\n"
            "EDGE 66 Earth_20 50 15 27 0 5 6\nEDGE 66 Earth_20 50 15 27 0 6 4\n"
            "EDGE 94 Earth_20 50 15 27 0 4 2\n"
            "EDGE 159 Earth_20 60 18 29 0 2 3\nENTRY 159 END 60\n"
            "EDGE 201 Earth_20 22 14 18 0 1 7\nEDGE 201 Earth_20 22 14 18 0 7 5\n"
            "EDGE 286 Earth_20 22 14 18 0 5 6\nEDGE 512 Earth_20 22 14 18 0 6 2\n")
        self.trace.with_suffix(".trace.ai").write_text("Earth_20 512 22 1 eCond_HierIsSonOfActor 1\n")
        self.frames = {}
        move, axes, life, levels = [], [], [], []
        for t in range(1, 551):
            pos = (earth.LEDGE[0]-max(0, min(t, 502)-195)*.13, *earth.LEDGE[1:])
            f = self.frames[t] = frame(pos, earth.STATION, 0, t)
            if t == 169:
                f["WORLD"][2] = "2"
                f["WORLD"].append("84,GenCheckpoint,CHR_CheckP,14,0,0,-15488.6,3384.3,-7286.1")
                life.append("MARKER_SAVE Earth_20 169 84 1 3 0 -15488.5986 3384.29712 -7286.10498 "
                            "-15488.8887 3384.25415 -7286.24951")
            key = 8 if 195 <= t <= 502 else 0
            f["KEYS"][1] = str(key)
            point = self.frames.get(t-1, f)["STATE"][4:]
            move.append(f"MOVE1 {t} 2 2 Earth_20 {key} 29439 {key} 767 1 14 "+" ".join(point))
            if key:
                axes.append(f"HEADING1 {t} 2 2 Earth_20 8 2 {t} 16385 0 1")
            levels.append(f"LEVEL {t} {t} Earth_20")
            if t % 60 == 0:
                life.append(f"LIFE {t} 0 0 3 3 0")
        for name, lines in (("movement", move), ("heading", axes), ("life", life), ("interaction", levels)):
            self.trace.with_suffix(f".{name}.log").write_text("\n".join(lines)+"\n")

    def check(self):
        report = {}
        earth.entry(self.trace, self.frames, report)
        dispatch, calls = earth.controller(self.trace, self.frames, report)
        self.assertEqual(calls[dispatch], [(1, earth.SON, 1)])
        self.assertEqual(len(earth.guest_steps(self.trace, self.frames, dispatch)), 550)

    def test_controller_steps_and_generation(self):
        self.check()
        for suffix, before, after in (
                (".trace", "ENTRY 159 END 60", "ENTRY 159 END 61"),
                (".trace", "50 15 27 0 4 2", "50 15 26 0 4 2"),
                (".trace", "22 14 18 0 6 2", "22 14 18 0 6 8"),
                (".trace.ai", "512 22", "512 23"),
                (".interaction.log", "LEVEL 260 260", "LEVEL 260 261"),
                (".movement.log", "MOVE1 421 2 2", "MOVE1 421 2 3"),
                (".heading.log", "8 2 369 16385", "8 2 369 1"),
                (".life.log", "169 84 1 3 0", "169 84 1 3 1"),
                (".life.log", "169 84 1 3 0", "169 80 1 3 0"),
                (".life.log", "-15488.8887", "-15478.8887"),
                (".life.log", "LIFE 300 0", "LIFE 300 2")):
            path = self.trace.with_suffix(suffix)
            original = path.read_text()
            self.assertIn(before, original)
            path.write_text(original.replace(before, after, 1))
            with self.subTest(suffix=suffix), self.assertRaises(ValueError):
                self.check()
            path.write_text(original)
        self.frames[411]["STATE"][4] = "0"
        with self.assertRaisesRegex(ValueError, "discontinuity"):
            self.check()


if __name__ == "__main__":
    unittest.main()
