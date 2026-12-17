"""Offline controls and replay tests. No host, game assets or builds required."""
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

from net.test_progress import world_padding, world_snapshot
from qa import temple_ice as ice, temple_route as route, test_temple_route as slide


LAST = 1830
ANCHORS = [(25, 388, -467), (24, 408, -457), (26, 428, -447), (27, 448, -437), (28, 468, -427)]
TAKEOFF = 903
OFFSET = slide.OFFSET


def interpolate(a, b, fraction):
    return tuple(x+(y-x)*fraction for x, y in zip(a, b))


def text(p):
    return " ".join(f"{v:.5f}" for v in p)


def hero(t):
    # Independent reference arcs with a forward, rising side. Camera clips
    # lag the jump edge by one tick. The scripted B9 snap is intentional.
    if t >= 1630:
        return route.WP7, 0
    stops = [(867, route.WP7), (TAKEOFF, (369.5, -277, -475))]
    clip = 0
    for j, (_, x, z) in enumerate(ANCHORS):
        a = TAKEOFF+120*j
        stops.extend([(a+12, (x-12, -277, z-5)), (a+60, (x-8, -277, z-4)),
                      (a+84, (x-1, -277, z-12)), (a+120, (x+5, -277, z-1))])
        if a+60 <= t <= a+121:
            clip = 66 if t < a+96 else 65
    stops.extend([(1515, (475, -277, -425)), (1629, (490, -277, -429))])
    for (a, p), (b, q) in zip(stops, stops[1:]):
        if a <= t <= b:
            return interpolate(p, q, (t-a)/(b-a)), clip
    raise AssertionError(t)


def fixture(powered=True):
    """Append a full synthetic fight to the existing four-socket slide fixture."""
    data = slide.fixture()
    plan = json.loads(data["route.json"])
    plan.update(ticks=LAST, diagnostic="temple-ice")
    data["route.json"] = json.dumps(plan)
    for name in ("session-test.world.log", "p1.log", "p2.log", "p3.log", "p4.log"):
        lines = data[name].replace("38,ice,", "38,stalac_glace,").splitlines()
        for i, line in enumerate(lines):
            if line.startswith("CELLS "):
                row = line.split()
                row[2:] = list(map(str, world_padding()))
                row[36] = str(int(row[36]) | 64*powered)
                lines[i] = " ".join(row)
        data[name] = "\n".join(lines)+"\n"
    data["a.trace"] = data["a.trace"].replace("EDGE 615 ", "EDGE 610 Water_20 38 10 22 0 2 6\nEDGE 615 ")
    tail = {name: [] for name in (*data, "a.pool.log", "a.impact.log", "shot.log")}

    def edge(t, fields):
        tail["a.trace"].append(f"EDGE {t+OFFSET} Water_20 {fields}")

    def ai(t, actor, *nodes):
        for node in nodes:
            tail["a.trace.ai"].append(f"Water_20 {t+OFFSET} {actor} 1 {node}")

    edge(870, "23 13 16 0 3 4")
    edge(900, "23 13 16 0 4 3")
    # Reuse a single physical pool slot, with independent SHOT and PLACE IDs.
    for j, (uid, x, z) in enumerate(ANCHORS+[(38, 516, -411)]):
        a = TAKEOFF+120*j
        launch = a+27
        hit = a+60 if uid != 38 else 1610
        end = a+121 if uid != 38 else hit-1
        tail["shot.log"].extend([
            f"SHOT Water_20 {launch+OFFSET} ALLOC 1 {10+j} 0 1 101 1 projectiles Alw_Projectile_",
            f"SHOT Water_20 {end+OFFSET} RELEASE 1 {10+j} 0 1 101 1 _ _"])
        pool = tail["a.pool.log"]
        pool.append(f"SPAWN 2 {30+j} 1 projectiles Alw_Projectile_")
        for t in range(launch, end if uid == 38 else hit):
            p = interpolate(hero(launch)[0], (x, -277, z), (t-launch)/(hit-launch))
            pool.extend([f"PLACE 2 {30+j} 0 {text(p)}", f"FRAME 2 {t}"])
        pool.append(f"RETIRE 2 {30+j}")
        edge(launch, "65538 5 5 0 1 2")
        if uid == 38:
            break
        edge(hit, "65538 5 5 0 2 4")
        edge(hit, "1 0 0 0 3 8")
        edge(hit, "1 0 0 1 3 8")
        edge(hit, "65538 5 5 0 4 3")
        edge(hit+4, f"{uid} 9 17 1 1 2")
        edge(end+1, "1 0 0 0 8 25")
        edge(end+1, "1 0 0 1 8 16")
        tail["a.impact.log"].extend([f"IMPACT Water_20 {hit+OFFSET} {uid} 9 17 GWRITE 10 1 1",
                                     f"IMPACT Water_20 {hit+4+OFFSET} {uid} 9 17 GREAD 10 1 1"])
    ai(1610, 38, "eCond_HitByCollider 1")
    edge(1610, "38 10 22 0 6 1")
    ai(1614, 38, "eFunc_DistanceXYToPerso -1", "eCond_Lesser 1", "eProc_ChangeOneCustomBit -1")
    edge(1614, "38 10 22 0 1 5")
    tail["a.trace"].append("TEMPLE 1624 CONTACT 1158 15")
    edge(1616, "38 10 22 0 5 3")
    ai(1618, 23, "eCond_IsCustomBitSet 1")
    edge(1618, "23 13 16 0 3 9")
    ai(1630, 23, "eProc_FixePositionPerso -1")
    edge(1630, "23 13 16 0 9 2")
    edge(1755, "23 13 16 0 2 5")
    ai(1800, 23, "eProc_ChangeComport -1", "eProc_ChangeComportReflex -1",
       "eProc_SetBooleanInArray -1", "eProc_KillPerso -1")
    edge(1800, "1 0 0 0 21 2")
    edge(1800, "1 0 0 1 2 4")
    tail["a.trace"].extend(["TEMPLE 1810 KEY 1158 15", "TEMPLE 1810 DEACTIVATED 1158 15",
                            "TEMPLE 1816 END 1158 15"])
    pilot = ice.Pilot(1)
    pilot.arrived = 600
    key = 0
    for t in range(slide.LAST+1, LAST+1):
        pos, clip = hero(t)
        seq = (t-1)//3+1
        tail["a.interaction.log"].append(f"LEVEL {t} {t+OFFSET} Water_20")
        cells = world_padding()
        cells[34] |= 64*powered
        if t >= 1800:
            cells[36] |= 32
        shared = [f"CELLS {t} "+" ".join(map(str, cells)), f"MAXHP {t} 30 30", f"SCENE {t} 0",
                  f"EGATE {t} 0", f"EXTRA {t} 12 {slide.ANCHOR} 12 30 {slide.ANCHOR} 12 30",
                  f"KEYS {t} {key} 0 0 0 1 2 3 4 {clip<<16} 0 0 0"]
        boss_x = min(514, 470+(t-867)/14)
        actors = [f"23,garde_tfeu,STN_ouodeugwod,{6 if t < 1800 else 3},3,3,{boss_x:.3f},-277,-428",
                  f"38,stalac_glace,STN_Aglagla,{6 if t < 1680 else 0},3,3,516,-277,{-411 if t < 1611 else -415}"]
        actors.extend(f"{uid},Lums,BNT_grappinable,14,0,0,{x},-277,{z}" for uid, x, z in ANCHORS)
        pair = [f"STATE {t} {text(pos)} 1 {slide.ANCHOR}", f"WORLD {t} 12 12 7 0 "+" ".join(actors)]
        frame = {l.split()[0]: l.split()[2:] for l in shared+pair}
        frame["LIFE"] = ["0"]*5
        samples = []
        for s in route.SEATS:
            k = key if s == 1 else 0
            samples.extend([20+s, seq])
            tail["native.input.log"].append(f"POLL {t} {s} {seq} {20+s} {k} 0 OK 0")
            ground = int(s > 1 or t <= TAKEOFF or t >= 1630)
            tail["a.life.log"].append(f"WATER1 {t} {s} 0 0 0 {ground} {ground} 1 1")
            if s > 1:
                tail["a.movement.log"].append(
                    f"MOVE1 {t} {s} {100+s} Water_20 0 29439 0 767 1 0 {slide.ANCHOR}")
            elif k:
                tail["a.heading.log"].append(f"HEADING1 {t} 1 101 Water_20 {k} 21 {seq} 16385 0 1")
            log = tail[f"p{s}.log"]
            log.extend([f"LIFE {t} 0 0", *shared, f"ACTIVE {t} 15", f"SAMPLE {t} {seq}", *pair])
            if t % 3 == 0 and t < LAST:
                if s == 1:
                    key = pilot.command(t, frame)
                k = key if s == 1 else 0
                log.append(f"INPUTT {seq+1} {k} {t} 16385")
                tail["relay.input.log"].extend([f"RECV {t} {s} {20+s} {seq+1} {k} {t} {t} OK",
                                                f"COMMIT {t} {s} {20+s} {seq+1} {k} {t} {20+s} OK"])
        tail["session-test.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *shared, f"OWNERS {t} {slide.OWNERS}",
                                               f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
        tail["native.input.log"].append(f"FRAME {t} {t}")
    return {name: data.get(name, "")+"\n".join(lines)+("\n" if lines else "") for name, lines in tail.items()}


class IceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = fixture()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        for name, data in self.files.items():
            (self.folder/name).write_text(data, encoding="ascii")
        (self.folder/"checkpoint-state.bin").write_bytes(world_snapshot(route.MAP, slide.SAVE, keys=(1095,)))

    def reject(self, name, old, new, message):
        path = self.folder/name
        self.assertIn(old, self.files[name])
        path.write_text(self.files[name].replace(old, new, 1))
        try:
            with self.assertRaisesRegex(ValueError, message):
                ice.audit(self.folder)
        finally:
            path.write_text(self.files[name])

    def test_slide_to_local_release(self):
        result = ice.audit(self.folder)
        self.assertTrue(result["slide"] and result["peer_agreement"] and result["grapple_bit"])
        self.assertEqual(result["checkpoint"]["checkpoint"], slide.SAVE)
        self.assertEqual([x["anchor"] for x in result["swings"]], [25, 24, 26, 27, 28])
        self.assertEqual(result["drop"], {"armed": 600, "tick": 1610, "nearby_serial": 15})
        self.assertEqual(result["contact"], 1614)
        self.assertEqual(result["defeat"]["key_and_kill"], 1800)
        self.assertEqual(result["world_keys"][1158], [(1, False), (1800, True)])
        self.assertTrue(result["defeat"]["observer"])
        self.assertFalse(route.inspect(self.folder)["passed"])

    def test_ownership_swing_and_trajectory(self):
        self.reject("shot.log", "ALLOC 1 10 0 1 101", "ALLOC 1 10 0 1 21", "Foreign")
        self.reject("a.impact.log", "GREAD 10 1 1", "GREAD 10 1 0", "acknowledgement")
        self.reject("a.trace", "65538 5 5 0 4 3", "65538 5 5 0 4 2", "attachment")
        self.reject("a.trace", "1 0 0 0 8 25", "1 0 0 0 8 4", "controlled release")
        self.reject("a.pool.log", "FRAME 2 1550", "FRAME 2 1551", "flight near ice")
        self.reject("a.life.log", "WATER1 930 1 0 0 0 0 0", "WATER1 930 1 0 0 0 1 1", "airborne")

    def test_missing_collider_is_a_probe_only(self):
        (self.folder/"a.impact.log").unlink()
        result = ice.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertIn("No verified grapple", result["errors"][0])
        self.assertEqual(result["takeoff"]["launch"], 930)
        self.assertLess(result["shots"][0]["nearest"][25][0], 1)
        self.assertNotIn("defeat", result)

    def test_locked_world_vetoes_even_an_apparent_swing_chain(self):
        for name, data in fixture(powered=False).items():
            (self.folder/name).write_text(data)
        (self.folder/"checkpoint-state.bin").write_bytes(world_snapshot(route.MAP, slide.SAVE))
        result = ice.inspect(self.folder)
        self.assertTrue(result["peer_agreement"] and result["slide"])
        self.assertFalse(result["passed"] or result["grapple_bit"])
        self.assertIn("World 1095 clear", result["errors"][0])
        self.assertLess(result["first_lum_approaches"][0]["distance"], 1)
        self.assertNotIn("defeat", result)

    def test_without_optional_observer_still_needs_the_native_write(self):
        path = self.folder/"a.trace"
        path.write_text("".join(line for line in self.files[path.name].splitlines(True)
                                if not line.startswith("TEMPLE ")))
        self.assertFalse(ice.audit(self.folder)["defeat"]["observer"])
        self.reject("a.trace.ai", "1810 23 1 eProc_SetBooleanInArray", "1810 23 1 eProc_SetActionReturn",
                    "World write")

    def test_drop_miss_and_release_failures(self):
        self.reject("a.trace", "38 10 22 0 1 5", "38 10 22 0 1 4", "miss")
        self.reject("a.trace.ai", "38 1 eCond_HitByCollider 1", "38 1 eCond_HitByCollider 0", "collider")
        self.reject("a.trace.ai", "38 1 eCond_Lesser 1", "38 1 eCond_Lesser 0", "contact")
        self.reject("a.trace", "23 13 16 0 9 2", "23 13 16 0 9 4", "guardian")
        self.reject("a.trace.ai", "1810 23 1 eProc_KillPerso", "1810 23 1 eProc_ChangeAction", "B5")
        self.reject("a.trace", "TEMPLE 1816 END 1158 15\n", "", "observer")
        self.reject("a.life.log", "WATER1 1808 4 0 0 0 1 1 1", "WATER1 1808 4 0 0 0 1 1 0", "stable")

    def test_positive_hp_culling_is_not_a_kill(self):
        for name in ("session-test.world.log", "p1.log", "p2.log", "p3.log", "p4.log"):
            (self.folder/name).write_text(self.files[name].replace("STN_ouodeugwod,3,3,3", "STN_ouodeugwod,2,3,3"))
        with self.assertRaisesRegex(ValueError, "guardian state"):
            ice.audit(self.folder)

    def test_locked_world_still_probes_without_walking_off_the_lip(self):
        pilot = ice.Pilot(1)
        pilot.arrived = 600
        frame = dict(STATE=[*route.WP7, 1, *route.MARKER], EXTRA=[12, *route.MARKER, 12, 30, *route.MARKER, 12, 30],
                     MAXHP=[30, 30], LIFE=["0"]*5, CELLS=["0"]*45, SCENE=["0"], EGATE=["0"], KEYS=[0]*12,
                     WORLD=["12", "12", "3", "0", "23,garde_tfeu,STN_ouodeugwod,6,3,3,487,-277,-438",
                            "25,Lums,BNT_grappinable,14,0,0,388,-277,-467",
                            "38,stalac_glace,STN_Aglagla,6,3,3,516,-277,-411"])
        self.assertEqual(pilot.command(900, frame), 0)
        frame["WORLD"][4] = frame["WORLD"][4].replace("487", "470")
        self.assertEqual(pilot.command(903, frame), 4)
        frame["STATE"][0] = 370
        self.assertEqual(pilot.command(915, frame), 20)
        frame["STATE"][0] = 373
        self.assertEqual(pilot.command(936, frame), 32)
        self.assertEqual(pilot.command(951, frame), 0)
        self.assertEqual(pilot.command(999, frame), 0)
        self.assertEqual(pilot.command(1002, frame), 8)
        self.assertEqual(frame["CELLS"], ["0"]*45)

    def test_powered_run_reuses_r15_jump_and_carries_speed_into_the_hook(self):
        pilot = ice.Pilot(1)
        pilot.arrived = 2463
        frame = dict(STATE=[*route.WP7, 1, *route.MARKER], EXTRA=[12, *route.MARKER, 12, 30, *route.MARKER, 12, 30],
                     MAXHP=[30, 30], LIFE=["0"]*5, CELLS=ice.grapple_live.CONTROL_WORDS,
                     SCENE=["0"], EGATE=["0"], KEYS=[0]*12,
                     WORLD=["12", "12", "4", "0", "23,garde_tfeu,STN_ouodeugwod,6,3,3,470,-277,-438",
                            "25,Lums,BNT_grappinable,46,0,0,388.368,-276.649,-467.296",
                            "24,Lums,BNT_grappinable,14,0,0,408.884,-273.185,-457.365",
                            "38,stalac_glace,STN_Aglagla,6,3,3,516,-277,-411"])
        self.assertEqual(pilot.command(2814, frame), 4)
        frame["STATE"][:3] = 369.747, -276.456, -475.057
        self.assertEqual(pilot.command(2832, frame), 4 | ice.JUMP)
        frame["STATE"][:3] = 372.27, -276.46, -471.56
        self.assertEqual(pilot.command(2853, frame), 4 | ice.FIRE)
        frame["STATE"][0] = 373.04
        self.assertEqual(pilot.command(2859, frame), 4 | ice.FIRE)
        frame["KEYS"][8] = 66 << 16
        frame["STATE"][:3] = 376, -276.46, -472
        self.assertEqual(pilot.command(2889, frame), 4)
        self.assertEqual(pilot.phase, "swing")

    def test_last_lum_waits_for_alignment_and_attempts_b9_recapture(self):
        pilot = ice.Pilot(1)
        pilot.arrived, pilot.target, pilot.phase, pilot.low = 600, 4, "swing", -440
        frame = dict(STATE=[473, -277, -427, 1, *route.MARKER],
                     EXTRA=[12, *route.MARKER, 12, 30, *route.MARKER, 12, 30],
                     MAXHP=[30, 30], LIFE=["0"]*5, CELLS=["0"]*45, SCENE=["0"], EGATE=["0"],
                     KEYS=[0]*8+[65 << 16, 0, 0, 0],
                     WORLD=["12", "12", "3", "0", "23,garde_tfeu,STN_ouodeugwod,6,3,3,498,-277,-438",
                            "28,Lums,BNT_grappinable,14,0,0,467,-277,-427",
                            "38,stalac_glace,STN_Aglagla,6,3,3,516,-277,-411"])
        self.assertEqual(pilot.command(1500, frame), 4)
        frame["WORLD"][4] = frame["WORLD"][4].replace("498", "515")
        self.assertEqual(pilot.command(1503, frame), 20)
        frame["KEYS"][8] = 0
        self.assertEqual(pilot.command(1524, frame), 36)
        self.assertEqual(pilot.command(1545, frame), 24)
        self.assertEqual(pilot.command(1581, frame), 40)
        frame["KEYS"][8] = 66 << 16
        self.assertEqual(pilot.command(1614, frame), 0)
        frame["STATE"][:3] = route.WP7
        self.assertEqual(pilot.command(1632, frame), 0)
        self.assertEqual(pilot.phase, "stop")

    def test_isolated_recording_without_launch(self):
        async def fake(work, folder, ticks, pilot_type):
            self.assertIs(pilot_type, ice.Pilot)
            self.assertEqual(ticks, 4800)
            self.assertEqual(Path(os.environ["OSO_SHOT_LOG"]), folder/"shot.log")
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertFalse({"OSO_ENTRY", "OSO_TEST_LEVEL_NEXT", "OSO_TEST_CHECKPOINT"} & os.environ.keys())
            self.assertFalse(list(work.iterdir()))

        with patch.object(route, "ROOT", self.folder), patch.object(route, "session", fake), \
                patch.object(route, "layout", return_value={}), patch.object(ice.temple_profiles, "verify"), \
                patch.object(route, "host_hash", return_value="b"*64), \
                patch.dict(os.environ, OSO_ENTRY="x", OSO_TEST_LEVEL_NEXT="1", OSO_TEST_CHECKPOINT="10"):
            folder = ice.record()
        plan = json.loads((folder/"route.json").read_text())
        self.assertEqual((plan["diagnostic"], plan["players"], plan["mode"]), ("temple-ice", 4, "direct"))

    def test_isolated_control_stages_only_the_ability_before_claim(self):
        workspaces = []
        peers = []
        done = None

        async def host(work, args, closed):
            nonlocal done
            done = ice.asyncio.Event()
            self.assertFalse(args.campaign or args.story)
            self.assertEqual((args.level, args.players, args.capacity), ("Water_20", 4, 4))
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertFalse({"OSO_ENTRY", "OSO_TEST_LEVEL_NEXT", "OSO_TEST_CHECKPOINT",
                              "OSO_TEST_LATE_ENTRY", "R2_REGRESS_CHEAT"} & os.environ.keys())
            self.assertFalse(list(work.iterdir()))
            workspaces.append(work)
            args.on_ready(1111)
            await ice.asyncio.wait_for(done.wait(), 2)

        async def connect(address, *, claim):
            self.assertTrue(claim)
            self.assertEqual(address, "127.0.0.1:1111")
            work, = workspaces
            self.assertEqual([p.name for p in work.iterdir()], ["checkpoint-state.entry"])
            entry = (work/"checkpoint-state.entry").read_bytes()
            self.assertTrue(ice.cp.valid_entry(entry, "Water_20", 1))
            self.assertEqual(ice.cp.registered_awards(entry), {1095})
            fields = route.world_fields(entry)
            self.assertEqual(len(fields), 52)
            self.assertEqual([i for i in range(45) if int.from_bytes(fields[f"42[{i}]"][-1], "little")
                              != ice.grapple_live.NATIVE_WORDS[i]], [34])
            self.assertEqual(int.from_bytes(fields["42[34]"][-1], "little"), 64)
            peer = SimpleNamespace(slot=len(peers)+1, token=True, close=AsyncMock())
            peers.append(peer)
            return peer

        async def stream(peer, folder, ticks, pilot):
            self.assertIs(pilot, ice.Pilot)
            self.assertEqual(ticks, 4800)
            if peer.slot == 4:
                done.set()

        with patch.object(route, "ROOT", self.folder), patch.object(route.host, "session", host), \
                patch.object(route.Client, "connect", connect), patch.object(route, "stream", stream), \
                patch.object(route, "layout", return_value={}), patch.object(ice.temple_profiles, "verify"), \
                patch.object(route, "host_hash", return_value="b"*64), \
                patch.dict(os.environ, OSO_ENTRY="x", OSO_TEST_LEVEL_NEXT="1", OSO_TEST_CHECKPOINT="10",
                           OSO_TEST_LATE_ENTRY="1", R2_REGRESS_CHEAT="yes"):
            folder = ice.record(synthetic_grapple=True)
            self.assertEqual(os.environ["OSO_ENTRY"], "x")
        self.assertFalse(workspaces[0].exists())
        self.assertEqual(len(peers), 4)
        self.assertTrue((folder/ice.MARK).exists())
        self.assertFalse((folder/"campaign.json").exists())
        plan = json.loads((folder/"route.json").read_text())
        self.assertEqual((plan["mode"], plan["synthetic_grapple_bit"]), ("synthetic", 1095))
        self.assertFalse(ice.inspect(folder)["passed"])

    def make_control(self):
        # Generate the control fixture independently of any recorded campaign.
        plan = json.loads(self.files["route.json"])
        plan.update(mode="synthetic", diagnostic=ice.CONTROL, synthetic_grapple_bit=1095)
        (self.folder/"route.json").write_text(json.dumps(plan))
        (self.folder/ice.MARK).write_text(ice.SCOPE+"\n")
        entry = ice.control_entry()
        (self.folder/"checkpoint-state.entry").write_bytes(entry)
        cp = ice.cp
        body = cp.HEADER.pack(b"OSC5", b"Water_20", slide.SAVE, 0, 0, -1, 0) + bytes(8) + entry[cp.HEADER.size:-4]
        (self.folder/"checkpoint-state.bin").write_bytes(body+cp.checksum(body).to_bytes(4, "little"))
        (self.folder/"checkpoint.log").write_text("ENTRY Water_20 PLAYER\n"+self.files["checkpoint.log"])
        native = [0]*32+[12, 12]+[0]*11
        powered = [0]*32+[12, 12, 64]+[0]*10

        def world(t, words):
            return f"FLAGS {t} 0 0 255 0 0 0 0\nCELLS {t} "+" ".join(map(str, words))

        (self.folder/"entry-update.log").write_text(
            "ENTRY Water_20\n"+world(1, native)+"\nAPPLIED 1\n"+world(2, powered)+"\n")
        for name in ("session-test.world.log", "p1.log", "p2.log", "p3.log", "p4.log"):
            lines = self.files[name].splitlines()
            for i, line in enumerate(lines):
                if line.startswith("CELLS "):
                    tick = int(line.split()[1])
                    words = powered.copy()
                    if tick >= 1800:
                        words[36] = 32
                    lines[i] = world(tick, words)
            (self.folder/name).write_text("\n".join(lines)+"\n")

    def test_control_never_promotes_or_substitutes_for_physical_proof(self):
        self.assertFalse(ice.inspect(self.folder, synthetic_grapple=True)["diagnostic_passed"])
        self.make_control()
        report = ice.inspect(self.folder, synthetic_grapple=True)
        self.assertTrue(report["diagnostic_passed"], report["errors"])
        self.assertFalse(report["passed"])
        self.assertIn("synthetic", report["scope"])
        self.assertEqual(len(report["swings"]), 5)
        with self.assertRaisesRegex(ValueError, "Synthetic"):
            ice.audit(self.folder)
        (self.folder/"a.impact.log").unlink()
        report = ice.inspect(self.folder, synthetic_grapple=True)
        self.assertFalse(report["diagnostic_passed"])
        self.assertIn("No verified grapple", report["errors"][0])

    def test_control_requires_exact_readback_and_rejects_relabeling(self):
        self.make_control()
        path = self.folder/"entry-update.log"
        original = path.read_text()
        for bad in (original.replace("APPLIED 1", "APPLIED 0"), original.replace("12 12 64", "12 12 65"),
                    original.replace("FLAGS 1 0", "FLAGS 1 1")):
            path.write_text(bad)
            report = ice.inspect(self.folder, synthetic_grapple=True)
            self.assertFalse(report["diagnostic_passed"])
            self.assertIn("only World 1095", report["errors"][0])
        path.write_text(original)
        (self.folder/"checkpoint-state.entry").write_bytes(world_snapshot(route.MAP, 1, player=True, keys=(1095,)))
        self.assertFalse(ice.inspect(self.folder, synthetic_grapple=True)["diagnostic_passed"])
        (self.folder/"route.json").write_text(self.files["route.json"])
        (self.folder/ice.MARK).unlink()
        self.assertFalse(ice.inspect(self.folder)["passed"])
        path.unlink()
        self.assertFalse(ice.inspect(self.folder)["passed"])
        (self.folder/"checkpoint-state.entry").unlink()
        (self.folder/"checkpoint.log").write_text(self.files["checkpoint.log"])
        with self.assertRaisesRegex(ValueError, "Synthetic grapple opening"):
            ice.audit(self.folder)


if __name__ == "__main__":
    unittest.main()
