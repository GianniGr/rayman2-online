"""Offline synthetic native, relay and five socket journals. No game or listener."""
import json
from pathlib import Path
import tempfile
import unittest

from qa import shell_resume as resume
from qa.test_shell_flight import write


def capture(folder, arm, response=None):
    """Reserve generation 1 or release it. P1's new socket always uses 5."""
    path = folder/arm
    path.mkdir(exist_ok=True)
    replace = arm == "replacement"
    if response is None:
        response = {"left": -.03, "right": .03}.get(arm, 0)
    write(path/"01.trace", [
        "VISIT 1 Astro_10", "EDGE 1 Astro_10 14 11 13 0 1 21",
        "EDGE 2 Astro_10 14 11 13 0 21 13", "EDGE 2 Astro_10 1 0 0 0 10 11"])
    write(path/"01.life.log", ["LIFE 60 0 0 15 15 0"])
    host, native, relay, ai, clock = [], [], [], [], []
    peers = {i: [f"ID {1 if i == 5 else i}", "INPUTT 1 0 0", "TIMED 1",
                 "ROSTER 15", f"GENERATIONS {5 if i == 5 else 1} 2 3 4",
                 "LEVEL 1 Astro_10"] for i in range(1, 6)}
    for t in range(1, 109):
        gap = 37 <= t <= 69
        fresh = t >= 70
        owner = 0 if gap else 5 if fresh and replace else 1
        active = 14 if gap else 15
        if t == 2:
            clock.append("BOOL 2 Astro_10:14:obus:MIC_Obus_Comple 32 0 1 0")
            ai.append("Astro_10 2 14 1 eProc_SetMainActor -1")
        clock.append(f"LEVEL {t} {t} Astro_10")
        p1 = 4 if arm in ("resume", "replacement") and 85 <= t <= 102 else 0
        p2 = ({"left": 4, "right": 8}.get(arm, 0) if 61 <= t <= 84 else 0)
        for axis in (0, int(bool(p2))):
            ai.extend([f"Astro_10 {t} 14 1 eFunc_AbsoluteValue -1",
                       f"Astro_10 {t} 14 1 eCond_Greater {axis}"])
        x = .3*t
        y = response*max(0, min(t-(84 if arm in ("resume", "replacement") else 60), 24))
        meta = "1 0 0 0" if t < 3 else "2 1 1 14" if t <= 36 else f"2 2 2 {active-2}"
        entity = f"1 0 14,obus,MIC_Obus_Comple,46,12,30,{x},0,100" if t < 3 else "0 0"
        common = [f"EXTRA {t} 12 0 1 100 12 30 0 2 100 12 30", f"MAXHP {t} 30 30",
                  f"SCENE {t} 0", f"EGATE {t} 0", f"KEYS {t} {p1} {p2} 0 0 1 2 3 4 0 0 0 0",
                  f"VEHICLE {t} 14 11 13 {meta} {x} {y} 100 32767 0 0 0 32767 0 0 12 30",
                  f"STATE {t} {x} {y} 100 1 0 0 100", f"WORLD {t} 12 12 {entity}"]
        samples = []
        for i in range(1, 5):
            gen = 5 if i == 1 and fresh else i
            peer = peers[gen]
            source = (t-1)//3*3
            seq = 1+source//3-(22 if gen == 5 else 0)
            key = p1 if i == 1 else p2 if i == 2 else 0
            if gap and i == 1:
                native.append(f"POLL {t} 1 0 0 0 0 RELEASE 0")
                samples += [0, 0]
                continue
            if t in (37, 70) and i != 1:
                peer += [f"GENERATIONS {0 if gap else 5} 2 3 4", f"ROSTER {active}"]
            if source and t == source+1:
                peer.append(f"INPUTT {seq} {key} {source}")
                if gen == 5 and source == 69:
                    relay += ["RECV 70 1 5 2 0 69 69 STALE", "COMMIT 70 1 5 2 0 69 0 STALE"]
                else:
                    relay += [f"RECV {t} {i} {gen} {seq} {key} {source} {source} OK",
                              f"COMMIT {t} {i} {gen} {seq} {key} {source} {gen} OK"]
            signed = gen if seq > 1 and not (gen == 5 and source == 69) else 0
            sample = seq if signed and (i == 1 or (i == 2 and t >= 37)) else 0
            samples += [gen if sample else 0, sample]
            native.append(f"POLL {t} {i} {seq} {signed} {key} 0 OK 0")
            peer += [f"LIFE {t} 0 0", f"ACTIVE {t} {active}", f"SAMPLE {t} {sample}", *common]
            if t == 36 and i == 1:
                peer.append("LEAVE" if replace else "CLOSE")
            if i == 2 and t in (30, 54, 93):
                identity = 0 if gap and replace else 5 if fresh and replace else 1
                socket = 0 if gap else 5 if fresh else 1
                peer.append(f"DRIVERS {t} {active} {identity} 2 3 4 {socket} 2 3 4")
        native.append(f"FRAME {t} {t}")
        if t == 69:
            # The subscribed baseline is still vacant. P1's first timed
            # heartbeat based on that pair is stale, never a playable ACK.
            peers[5] += ["LIFE 69 0 0", "ACTIVE 69 14", "SAMPLE 69 0", *common]
        host += [f"LIFE {t} 0 0 0 0 0", f"OWNERS {t} {owner} 2 3 4",
                 f"SAMPLES {t} "+" ".join(map(str, samples)), *common]
    for name, lines in (("01.trace.ai", ai), ("01.interaction.log", clock),
                        ("session.world.log", host), ("native.input.log", native),
                        ("relay.input.log", relay)):
        write(path/name, lines)
    for i, peer in peers.items():
        write(path/("p1-return.log" if i == 5 else f"p{i}.log"), peer)


class ShellResumeTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        plan = dict(mode="direct-resume", level="Astro_10", ticks=108, host="a"*64,
                    sna=resume.flight.SHA)
        (self.folder/"route.json").write_text(json.dumps(plan))
        for arm in ("neutral", "left", "right", "resume", "replacement"):
            capture(self.folder, arm)

    def edit(self, relative, before, after):
        path = self.folder/relative
        data = path.read_text()
        self.assertIn(before, data)
        path.write_text(data.replace(before, after))

    def reject(self, *arms):
        result = resume.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertTrue(set(arms) <= result["errors"].keys(), result["errors"])
        return result["errors"]

    def test_reserved_and_replacement_with_opposing_steering(self):
        result = resume.audit(self.folder)
        self.assertEqual(result["arms"]["left"]["held"], [61, 84])
        self.assertEqual(result["arms"]["resume"]["owners"][-1], (70, (1, 2, 3, 4)))
        self.assertEqual(result["arms"]["replacement"]["owners"][-1], (70, (5, 2, 3, 4)))
        self.assertLess(result["steering"]["left"]["cross_track"], -.5)
        self.assertGreater(result["steering"]["right"]["cross_track"], .5)

    def test_reservation_and_rotation_are_independent(self):
        self.edit("resume/p2.log", "DRIVERS 54 14 1", "DRIVERS 54 14 0")
        self.edit("replacement/session.world.log", "OWNERS 70 5", "OWNERS 70 1")
        self.edit("left/p3.log", "GENERATIONS 5 2 3 4", "GENERATIONS 1 2 3 4")
        self.edit("right/p1.log", "CLOSE", "LEAVE")
        self.reject("resume", "replacement", "left", "right")

    def test_old_generation_reused_sequence_or_uncommitted_command(self):
        self.edit("resume/native.input.log", "POLL 85 1 7 5 4", "POLL 85 1 7 1 4")
        self.edit("replacement/session.world.log", "SAMPLES 85 5 7", "SAMPLES 85 1 7")
        self.edit("left/relay.input.log", "COMMIT 61 2 2 21 4 60 2 OK\n", "")
        self.edit("right/p2.log", "INPUTT 21 8 60", "INPUTT 21 8 57")
        self.reject("resume", "replacement", "left", "right")

    def test_vacant_mailbox_and_commit_before_native_poll(self):
        self.edit("resume/native.input.log", "POLL 55 1 0 0 0 0 RELEASE", "POLL 55 1 12 1 0 0 OK")
        self.edit("left/relay.input.log", "COMMIT 61 2 2 21 4 60", "COMMIT 61 2 2 21 4 61")
        self.edit("right/p2.log", "INPUTT 21 8 60", "INPUTT 21 0 60")
        self.reject("resume", "left", "right")

    def test_pilot_never_reverts_even_on_neutral_frames(self):
        self.edit("neutral/session.world.log", "VEHICLE 98 14 11 13 2 2 2 13",
                  "VEHICLE 98 14 11 13 2 1 1 14")
        self.edit("left/session.world.log", "VEHICLE 48 14 11 13 2 2 2 12",
                  "VEHICLE 48 14 11 13 2 2 3 12")
        self.edit("right/session.world.log", "OWNERS 55 0 2", "OWNERS 55 0 9")
        self.reject("neutral", "left", "right")

    def test_real_peer_receipts_and_unbroken_tail_required(self):
        self.edit("resume/p1-return.log", "SAMPLE 85 7", "SAMPLE 85 0")
        self.edit("right/p2.log", "SAMPLE 64 22", "SAMPLE 64 0")
        self.edit("neutral/p3.log", "ACTIVE 51 14", "ACTIVE 51 15")
        self.edit("left/p4.log", "WORLD 108 12 12 0 0\n", "")
        (self.folder/"replacement/p1.log").unlink()
        self.reject("resume", "right", "neutral", "left", "replacement")

    def test_steering_requires_native_axis_and_signed_motion(self):
        self.edit("left/01.trace.ai", "eCond_Greater 1", "eCond_Greater 0")
        capture(self.folder, "right", response=0)
        capture(self.folder, "replacement", response=-.03)
        capture(self.folder, "resume", response=.03)
        errors = self.reject("left", "right", "replacement", "resume", "steering")
        self.assertIn("axis", errors["left"])
        self.assertIn("stole", errors["replacement"])

    def test_same_direction_or_no_mount(self):
        capture(self.folder, "left", response=.03)
        self.edit("replacement/01.interaction.log", "32 0 1 0", "32 1 0 0")
        self.edit("resume/01.trace", "0 21 13", "0 21 12")
        self.reject("steering", "replacement", "resume")

    def test_p2_axis_drops_mid_hold_after_return(self):
        for t in range(75, 85):
            self.edit("left/01.trace.ai", f"{t} 14 1 eCond_Greater 1", f"{t} 14 1 eCond_Greater 0")
        self.assertIn("persist", self.reject("left")["left"])

    def test_reconnect_baseline_before_the_hero_is_ready(self):
        self.edit("resume/p1-return.log", "SAMPLE 69 0", "SAMPLE 69 2")
        self.edit("replacement/relay.input.log", "2 0 69 0 STALE", "2 0 69 5 OK")
        self.reject("resume", "replacement")

    def test_no_truncated_budget_or_wrong_route(self):
        self.edit("route.json", "direct-resume", "direct")
        self.edit("left/session.world.log", "STATE 55 16.5", "STATE 55 nan")
        self.edit("neutral/native.input.log", "FRAME 108 108\n", "")
        self.reject("route", "left", "neutral")
        self.assertRaises(ValueError, resume.audit, self.folder)


if __name__ == "__main__":
    unittest.main()
