"""Synthetic captures only. Run python -B -m unittest world.test_profiles."""
import json
from pathlib import Path
import tempfile
import unittest

from world.profiles import compile_capture, profile_env


class TestProfiles(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        base = Path(temp.name)
        self.world = base / "world"
        self.interaction = base / "interaction"
        self.credit = base / "credit"
        self.pickup = base / "pickup"
        self.profile = base / "test.json"
        self.world.write_bytes(
            b"WORLD 7 3 2 3 0 1,World,GlobalActorMode,1,1,1,0,0,0 "
            b"2,Lums,Alw_Lums_Model,1,1,1,0,0,0 3,Fixture,Test,1,1,1,1,0,0\n")
        self.interaction.write_bytes(
            b"LEVEL 7 17 Demo\nBOOL 17 Demo:3:Fixture:Test 2 0 1 4\n")
        self.credit.write_bytes(
            b"YELLOW Demo 17 2 1 7 6\nCONTACT Demo 17 2 1 4 1 1 0 -1\n")
        self.pickup.write_bytes(b"TAKEN_OR_DEAD Demo 17 2 Lums 4 1 0\n")

    def build(self):
        return compile_capture(self.world, self.interaction, "Demo", ["3:2"], [],
                               self.credit, self.pickup, 7)

    def test_cask_entry_requires_both_players_and_steering(self):
        from world.cask_reuse import DOOR, opening
        x,y,z = DOOR
        door = f"35,porte,OLD_porte,46,0,0,{x},{y},{z}"
        frames, controls = {}, {}
        for t in range(1,36):
            state = f"{x} {y+(20-t)*.25} {z} 1 {x} {y+(25-t)*.25} {z}"
            frames[t] = dict(STATE=state.split(), WORLD=["12","12","1","0",door],
                             OWNERS=["1","7","0","0"],KEYS=["0","2"])
            controls[t] = (7,2,255,2)
        self.assertEqual(opening(frames,controls,35),[20,25])
        with self.assertRaises(ValueError):
            opening(frames,controls,24)
        for bad in ((8,2,255,2),(7,1,255,2),(7,2,253,2),(7,2,255,1)):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                opening(frames,{**controls,25:bad},35)
        for seat in (0,4):
            frames[25]["STATE"][seat] = str(x+4)
            with self.assertRaises(ValueError):
                opening(frames,controls,35)
            frames[25]["STATE"][seat] = str(x)

    def test_cask_retake_requires_distinct_common_guest_ticks(self):
        from world.cask_reuse import guest_poses
        logs = self.world.parent
        records = {t:(6,32,(1.,2.,3.)) for t in range(1000,1025)}
        for i in (1,2):
            (logs/f"guest-{i}.commit").write_text(f"COMMIT 1005 {i+2} Cask_30 0\n")
            (logs/f"guest-{i}.carry").write_text("".join(
                f"CARRY {t} 23 2 tonneau_boum BNT_TonneauFuse 1 2 3\n" for t in range(990,1025)))
        self.assertEqual(guest_poses(logs, records, 1000),25)
        guest = logs/"guest-2.carry"
        data = guest.read_text()
        for shortened in (data.replace("1001 23 2", "1001 23 1"),
                          data.replace("1 2 3","1 2 4"),data.splitlines(True)[-1]*30):
            guest.write_text(shortened)
            with self.assertRaises(ValueError):
                guest_poses(logs, records, 1000)
        guest.write_text(data)
        (logs/"guest-2.commit").write_text("COMMIT 1005 3 Cask_30 0\n")
        with self.assertRaises(ValueError):
            guest_poses(logs, records, 1000)

    def test_barrel_inputs_wait_for_owner(self):
        from world.barrel_route import Approach, item
        from world.probe_carry import TARGETS
        level = "Cask_30"
        identity = TARGETS[level].split(":")
        row = "12 12 1 0 23,tonneau_boum,BNT_TonneauFuse,14,0,0,1,1,2,32"
        self.assertEqual(item(row.split(),identity),((1.,1.,2.),2))
        for bad in (row.replace("1 0 ", "1 1 "),row.replace("23,", "24,"),
                    row.replace("1 0 ", "2 0 "),row.replace("Fuse","Other"),
                    row.replace("14,0,0","8,0,0"),row.replace("14,0,0","15,0,0")):
            self.assertEqual(item(bad.split(),identity),(None,None))
        pilot = Approach(level)
        def commands(t,carrier):
            return pilot.commands(t,(-16.,-9.,18.),1169,(-13.,-39.,18.),carrier)
        self.assertTrue(commands(10,0)[1] & 15)
        self.assertEqual(commands(375,1)[0],32)
        self.assertFalse(commands(620,8)[1] & 32)
        self.assertEqual(commands(650,2),(0,0))
        self.assertEqual(commands(739,2),(0,0))
        self.assertEqual(commands(740,2),(0,32))
        self.assertEqual(commands(748,2),(0,0))
        self.assertEqual(commands(767,8),(0,0))

    def test_route_targets_are_separate_from_placement_probes(self):
        from world.barrel_route import Approach, ROUTE_TARGETS
        from world.probe_carry import TARGETS
        self.assertEqual(TARGETS["Cask_10"],"41:tonneau_boum:BNT_TonneauFuse")
        self.assertEqual(ROUTE_TARGETS["Cask_10"],"42:tonneau_boum:BNT_TonneauFuse")
        self.assertEqual(ROUTE_TARGETS["Bast_22"],"21:tonneau_boum:BNT_TonneauFuse")
        self.assertEqual(ROUTE_TARGETS["Cask_30"],TARGETS["Cask_30"])
        entry = Approach("Cask_10")
        self.assertEqual(entry.commands(100,(-27.,-7.,-8.),1,None,None),(0,0))
        self.assertTrue(entry.commands(101,(-27.,-7.,-8.),1,(-7.,-6.,-7.),0)[1] & 15)
        self.assertEqual(entry.commands(207,(-12.7,-7.,-8.),1,(-7.,-6.,-7.),0),(0,18))
        self.assertEqual(entry.commands(218,(-10.97,-7.,-8.),1,(-7.,-6.,-7.),0),(0,16))
        self.assertEqual(entry.commands(227,(-10.77,-7.,-8.),1,(-7.,-6.,-7.),0),(0,0))
        self.assertEqual(entry.commands(230,(-8.5,-6.,-8.),1,(-7.,-6.,-7.),0),(0,0))
        bast = Approach("Bast_22")
        self.assertEqual(bast.commands(1,(70.,-70.,-4.),1,None,None),(0,0))
        self.assertEqual(bast.commands(210,(91.,-85.,-16.),1,None,None),(0,1))
        for tick, mask in ((536,9),(594,8),(822,0),(933,5),(1049,5),(1066,4),(1123,0),
                           (1150,6),(1195,4),(1262,1),(1419,4)):
            self.assertEqual(bast.commands(tick,(150.,-114.,-28.),1,None,None),(0,mask))
        self.assertTrue(bast.commands(1498,(183.,-79.,-47.),32769,None,None)[1] & 15)
        self.assertEqual(bast.commands(1500,(185.,-70.,-47.),1,None,None),(0,0))

    def test_p2_throw_requires_contact_copy_and_acknowledged_input(self):
        from world.barrel_route import verify_route
        from world.probe_carry import TARGETS
        logs = self.world.parent
        level = "Cask_30"
        identity = TARGETS[level].split(":")
        interaction = logs/"a.interaction.log"
        interaction.write_text("".join(f"LEVEL {t+100} {t} Cask_30\n" for t in range(1,49)))
        trace = logs/"a.trace.ai"
        trace.write_text("Cask_30 1 23 0 BARREL_TOUCH 2\n" + "".join(
            f"Cask_30 {t} 23 0 BARREL_COPY 2\n" for t in range(5,35)) +
            "Cask_30 35 23 1 eProc_ImposeSpeed -1\n")
        move = logs/"a.movement.log"
        move.write_text("MOVE1 20 2 7 Cask_30 32 29439 32 767 1 0 1 1 1\n")
        world = logs/"a.world.log"
        frames = []
        for t in range(1,49):
            w, x = t+100, 1+max(0,t-35)
            status = 32 if 5<=t<35 else 128
            frames.append(f"OWNERS {w} 1 7 0 0\nLIFE {w} 0 0\nKEYS {w} 0 {32 if t==20 else 0} 0 0\n"
                          f"STATE {w} 5 5 5 1 1 1 1\nWORLD {w} 9 9 1 0 "
                          f"23,tonneau_boum,BNT_TonneauFuse,14,0,0,{x},1,2,{status}\n")
        world.write_text("".join(frames))
        self.assertEqual(verify_route(logs,level,identity)["release"],35)
        with trace.open("a") as sink:
            sink.write("Cask_30 120 23 0 BARREL_TOUCH 2\nCask_30 140 23 0 BARREL_COPY 2\n")
        self.assertEqual(verify_route(logs,level,identity)["held"],30)
        for path, old, new in ((trace,"TOUCH 2","TOUCH 1"),(trace,"COPY 2","COPY 1"),
                               (trace,"ImposeSpeed","ChangeAction"),(world,"OWNERS 122 1 7","OWNERS 122 1 8"),
                               (move,"32 29439 32","32 29439 0"),(world,"KEYS 120 0 32","KEYS 120 32 0"),
                               (world,"WORLD 135 9 9 1 0","WORLD 135 9 9 1 1"),
                               (world,"13,1,2,128","1,1,2,128")):
            original = path.read_text()
            self.assertIn(old,original)
            path.write_text(original.replace(old,new,1))
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify_route(logs,level,identity)
            path.write_text(original)
        # A deactivated barrel can be moved to storage above its last
        # impact point. Its stored transform never contributes to flight.
        with trace.open("a") as sink:
            sink.write("Cask_30 43 23 1 eProc_DesactivateObject -1\n")
        with self.assertRaises(ValueError):
            verify_route(logs,level,identity)
        for i in range(42,48):
            frames[i] = frames[i].replace("Fuse,14,0,0","Fuse,8,0,0").replace(",1,2,128",",1,17,128")
        world.write_text("".join(frames))
        proof = verify_route(logs,level,identity)
        self.assertEqual((proof["flight_ticks"],proof["flight"]),(7,7.))
        for i in range(35,42):
            frames[i] = frames[i].replace(f",0,0,{i-33},1,2,128",",0,0,1,1,2,128")
        world.write_text("".join(frames))
        with self.assertRaisesRegex(ValueError,"No barrel flight"):
            verify_route(logs,level,identity)

    def test_free_barrel_range_needs_complete_live_same_lease_frames(self):
        from world.barrel_route import ROUTE_TARGETS, observe_route
        logs = self.world.parent
        frame = ("OWNERS {t} 1 {lease} 0 0\nLIFE {t} {dead} 0\nSTATE {t} 10 0 0 1 0 0 0\n"
                 "WORLD {t} 9 9 1 {truncated} 42,tonneau_boum,BNT_TonneauFuse,14,0,0,{x},0,0,{bits}\n")
        (logs/"a.world.log").write_text("".join(
            frame.format(t=t,lease=7 if t<4 else 8,dead=2 if t==8 else 0,
                         truncated=int(t==7),x=x,bits=16 if t==9 else 0)
            for t,x in enumerate((3.,2.8,2.7,2.9,2.6,2.8,1.,.5,.1),1)))
        (logs/"a.trace.ai").write_text("Cask_10 2 42 0 BARREL_REFLEX 5\nCask_10 2 42 0 BARREL_RANGE 1\n")
        report = observe_route(logs,"Cask_10",ROUTE_TARGETS["Cask_10"].split(":"))
        self.assertEqual(report["nearest_free"][:2],(2.6,5))
        self.assertEqual(report["longest_under_three"],dict(first=4,last=6))
        self.assertEqual(set(report["native_by_seat"]),{"1"})
        self.assertEqual(report["held"],0)

    def test_long_p2_carry_requires_operand_and_copy_proof(self):
        from world.barrel_route import ROUTE_TARGETS, verify_route
        logs = self.world.parent
        identity = ROUTE_TARGETS["Bast_22"].split(":")
        # A long walk between take and throw is valid. Only the initial
        # collision and final throw input have 60-step windows.
        contact,take,press,release = 1568,1586,2085,2110
        ticks = range(contact,release+13)
        (logs/"a.interaction.log").write_text("".join(f"LEVEL {t+10} {t} Bast_22\n" for t in ticks))
        frames = []
        for t in ticks:
            w = t+10
            x = min(t,release)*.08
            mask = 32 if t==press else 4 if take+30<=t<press-12 else 0
            status = 0 if t<take else 32 if t<release else 128
            y = 1+max(0,t-release)*.25
            frames.append(f"LIFE {w} 0 0\nOWNERS {w} 1 2 3 4\nKEYS {w} 0 {mask} 0 0\n"
                          f"STATE {w} 0 0 0 1 {x} 1 1\nWORLD {w} 9 9 1 0 "
                          f"21,tonneau_boum,BNT_TonneauFuse,14,0,0,{x},{y},2,{status}\n")
        (logs/"a.world.log").write_text("".join(frames))
        movement = logs/"a.movement.log"
        movement.write_text(f"MOVE1 {press} 2 2 Bast_22 32 29439 32 767 1 0 1 1 1\n")
        trace = logs/"a.trace.ai"
        raw = f"Bast_22 {contact} 21 1 eCond_CollidePersoZDENoWithPersoZDENo 1\n"
        touch = f"Bast_22 {contact} 21 0 BARREL_TOUCH 2\n"
        calls = "".join(f"Bast_22 {t} 21 1 eProc_SetPersoAtModulePosition -1\n"
                        f"Bast_22 {t} 21 0 BARREL_COPY 2\n" for t in range(take,release))
        end = f"Bast_22 {release} 21 1 eProc_ImposeSpeed -1\n"
        trace.write_text(raw+touch+calls+end)
        proof = verify_route(logs,"Bast_22",identity)
        self.assertEqual((proof["held"],proof["press"],proof["flight"]),(524,press,3.))
        trace.write_text(raw+calls+end)
        with self.assertRaisesRegex(ValueError,"Missing native contact"):
            verify_route(logs,"Bast_22",identity)
        trace.write_text(raw+"".join(line for line in calls.splitlines(True) if "BARREL_COPY" not in line)+end)
        with self.assertRaisesRegex(ValueError,"P2 module copies"):
            verify_route(logs,"Bast_22",identity)
        trace.write_text(raw+touch+calls+end)
        movement.write_text(f"MOVE1 {release+64} 2 2 Bast_22 32 29439 32 767 1 0 1 1 1\n")
        with self.assertRaisesRegex(ValueError,"Missing acknowledged P2 throw input"):
            verify_route(logs,"Bast_22",identity)

    def test_bast_late_p2_aligns_before_first_control(self):
        import asyncio
        from unittest.mock import AsyncMock, Mock, patch
        from world import barrel_route as route
        async def exercise():
            lines = ["WORLD 45 9 9 0 0", "ACTIVE 162 3", "KEYS 162 0 0 0 0 1 1",
                     "STATE 162 1 1 1 1 2 2 2","WORLD 162 9 9 0 0"]
            peers = [Mock(slot=i,send_extended=AsyncMock(),close=AsyncMock()) for i in (1,2)]
            peers[0].receive = AsyncMock(side_effect=["WORLD 14 9 9 0 0","WORLD 15 9 9 0 0",*lines,EOFError()])
            peers[1].receive = AsyncMock(side_effect=["WORLD 18 9 9 0 0",*lines,EOFError()])
            async def session(folder,args,closed):
                self.assertEqual((args.players,args.capacity),(1,2))
                args.port = 1234
                while peers[1].receive.await_count < len(lines)+1:
                    await asyncio.sleep(0)
            async def connect(address,claim):
                self.assertTrue(claim)
                count = peers[0].receive.await_count
                self.assertIn(count,(0,2))
                return peers[0 if count==0 else 1]
            with patch.object(route.host,"session",session), patch.object(route.Client,"connect",connect):
                await asyncio.wait_for(route.drive(self.world.parent,self.world.parent,
                    "Bast_22",route.ROUTE_TARGETS["Bast_22"].split(":")),2)
            self.assertEqual([x.args[0] for x in peers[1].send_extended.await_args_list],[0,1])
        asyncio.run(exercise())

    def test_barrel_guest_launch_reserves_pilots_and_needs_all_four(self):
        import asyncio
        from unittest.mock import AsyncMock, Mock, patch
        from world import barrel_route as route
        from world.probe_carry import TARGETS
        async def exercise():
            done = asyncio.Event()
            level = "Cask_30"
            timeline = []
            lines = []
            for tick, mask in ((375,3),(376,15)):
                lines.extend([f"ACTIVE {tick} {mask}",f"KEYS {tick} 0 0 0 0 1 1",
                              f"STATE {tick} 1 1 1 1 2 2 2",f"WORLD {tick} 9 9 0 0"])
            async def session(folder,args,closed):
                self.assertEqual((args.players,args.capacity),(4,4))
                args.port = 1234
                await done.wait()
            async def join(port):
                timeline.append(port)
                self.assertTrue(all(peer.send_extended.await_count == 1 for peer in peers))
            async def receive():
                if not lines:
                    done.set()
                    raise EOFError
                return lines.pop(0)
            peers = [Mock(slot=i,send_extended=AsyncMock(),close=AsyncMock()) for i in (1,2)]
            peers[0].receive = AsyncMock(side_effect=lines[:]+[EOFError()])
            peers[1].receive = receive
            with patch.object(route.host,"session",session), \
                    patch.object(route.Client,"connect",AsyncMock(side_effect=peers)):
                await asyncio.wait_for(route.drive(self.world.parent,self.world.parent,level,
                                                   TARGETS[level].split(":"),on_connected=join),2)
            self.assertEqual(timeline,[1234])
            self.assertEqual([x.args[0] for x in peers[0].send_extended.await_args_list],[0,0,32])
            self.assertEqual([x.args[0] for x in peers[1].send_extended.await_args_list],[0,0,1])
        asyncio.run(exercise())

    def test_candidate_requires_review(self):
        result = compile_capture(self.world, self.interaction, "Demo")
        self.assertEqual(result, {"review_only": ["3:2"]})
        self.profile.write_text(json.dumps(result))
        with self.assertRaises(ValueError):
            profile_env(self.profile)

    def test_compiled_profile_loads_without_capture_files(self):
        self.profile.write_text(json.dumps(self.build()))
        self.credit.unlink()
        env = profile_env(self.profile)
        self.assertEqual(env["OSO_SWITCHES"], "Demo:3:Fixture:Test:2")
        self.assertEqual(env["OSO_YELLOW_RULES"], "Demo:1:7")
        self.assertEqual(env["OSO_DIALOGUES"], "")

    def test_mismatch_and_unobserved_binding(self):
        with self.assertRaises(ValueError):
            compile_capture(self.world, self.interaction, "Demo", ["3:1"])
        with self.assertRaises(ValueError):
            compile_capture(self.world, self.interaction, "Demo", ["3:2"], ["3:2"])
        self.pickup.write_bytes(b"TAKEN_OR_DEAD Demo 17 2 Lums 1 1 0\n")
        with self.assertRaises(ValueError):
            self.build()
        self.world.write_bytes(self.world.read_bytes().replace(b"Fixture", b"Other"))
        with self.assertRaises(ValueError):
            compile_capture(self.world, self.interaction, "Demo", ["3:2"])

    def test_invalid_profiles(self):
        data = self.build()
        data["yellow"]["samples"][0][-1] = 4
        for raw in (json.dumps(data), '{"version":1,"version":1}', " " * 65537,
                    '{"version":1,"include":"other.json"}'):
            self.profile.write_text(raw)
            with self.assertRaises(ValueError):
                profile_env(self.profile)

    def test_campaign(self):
        first = self.build()
        second = dict(first, level="Next")
        campaign = {"version": 1, "profiles": [first, second]}
        self.profile.write_text(json.dumps(campaign))
        env = profile_env(self.profile)
        self.assertEqual(env["OSO_YELLOW_RULES"], "Demo:1:7,Next:1:7")
        self.assertEqual(env["OSO_SWITCHES"], "Demo:3:Fixture:Test:2,Next:3:Fixture:Test:2")
        second["level"] = "demo"
        self.profile.write_text(json.dumps(campaign))
        with self.assertRaises(ValueError):
            profile_env(self.profile)
        for bad in (False, 255, -1, "1,2"):
            data = self.build()
            data["bindings"][0][4] = bad
            self.profile.write_text(json.dumps(data))
            with self.assertRaises(ValueError):
                profile_env(self.profile)

    def test_exact_capture_and_valid_player_required(self):
        original = self.world.read_bytes()
        self.world.write_bytes(original.replace(b" 3 0 ", b" 3 1 "))
        with self.assertRaisesRegex(ValueError, "outside matching WORLD"):
            self.build()
        self.world.write_bytes(original)
        self.interaction.write_bytes(self.interaction.read_bytes().replace(b"0 1 4", b"0 1 0"))
        with self.assertRaisesRegex(ValueError, "no player"):
            self.build()
        self.world.write_bytes(original + original)
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.build()

    def test_dialogue_requires_complete_pair_with_same_owner(self):
        def compile_dialogue():
            return compile_capture(self.world, self.interaction, "Demo", [], ["3:2"])
        with self.assertRaisesRegex(ValueError, "never completed"):
            compile_dialogue()
        original = self.interaction.read_bytes()
        self.world.write_bytes(self.world.read_bytes() * 2)
        self.world.write_bytes(self.world.read_bytes().replace(b"WORLD 7", b"WORLD 6", 1))
        for seat in (1, 4, 0):
            self.interaction.write_bytes(original.replace(b"LEVEL 7", b"LEVEL 6")
                + ("BOOL 18 Demo:3:Fixture:Test 2 1 0 %d\nLEVEL 7 18 Demo\n" % seat).encode())
            if seat == 1:
                with self.assertRaisesRegex(ValueError, "owner mismatch"):
                    compile_dialogue()
            else:
                self.assertEqual(compile_dialogue()["bindings"][0][-2:], [18, 0])

    def test_no_interpolation_in_yellow_calibration(self):
        self.world.write_bytes(self.world.read_bytes()
            + self.world.read_bytes().replace(b"WORLD 7", b"WORLD 9"))
        self.interaction.write_bytes(self.interaction.read_bytes() + b"LEVEL 9 19 Demo\n")
        for path in (self.credit, self.pickup):
            path.write_bytes(path.read_bytes().replace(b" 17 ", b" 18 "))
        with self.assertRaisesRegex(ValueError, "uncorroborated"):
            self.build()

    def test_bundle_requires_matching_native_ordinal_and_count(self):
        sample = self.credit.read_text().replace("YELLOW Demo 17 2 1 7 6",
                                               "BUNDLE Demo 17 2 1 7 2 255 4")
        self.credit.write_text(sample)
        self.assertEqual(self.build()["yellow"]["samples"], [[17, 2, 4, 7, 2, 255, 4]])
        for faulty in ("7 2", "7 2 255 3", "7 6 255 4", "6 1 255 4"):
            self.credit.write_text(sample.replace("7 2 255 4", faulty))
            with self.assertRaises(ValueError):
                self.build()

    def test_basic_lum_supports_units_only(self):
        self.world.write_bytes(self.world.read_bytes().replace(b"Alw_Lums_Model", b"CHR_lums_basic"))
        self.assertEqual(self.build()["yellow"]["samples"], [[17, 2, 4, 7, 6]])
        self.credit.write_text(self.credit.read_text().replace("YELLOW Demo 17 2 1 7 6",
                                                               "BUNDLE Demo 17 2 1 7 2 255 4"))
        with self.assertRaisesRegex(ValueError, "uncorroborated"):
            self.build()

    def test_native_probe_is_not_itself_a_credit(self):
        from world.probe_lums import review
        folder = self.world.parent
        for path, name in ((self.credit, "credit.log"), (self.pickup, "pickup.log"),
                           (self.interaction, "interaction.log"), (self.world, "world.txt")):
            (folder / name).write_bytes(path.read_bytes().replace(b"Demo", b"Cask_10"))
        with self.assertRaisesRegex(ValueError, "unmatched test placement"):
            review(folder)
        (folder / "probe.log").write_bytes(b"PROBE Cask_10 17 2 1 7\nPROBE Cask_30 12 3 1 9\n")
        results = review(folder)
        self.assertEqual(results["Cask_10"]["observed_counter"]["samples"], [[17, 2, 4, 7, 6]])
        self.assertEqual(results["Cask_30"], {"probes": 1, "yellow_samples": 0})

    def verify_probe(self, basic):
        from world.probe_lums import confirm, review
        folder = self.world.parent
        source = {key: [] for key in ("credit.log", "probe.log", "pickup.log",
                                      "world.txt", "interaction.log")}
        keys = (("Water_10", 44, 1, 50), ("Nave_10", 169, 1, 50),
                ("Bast_09", 14, 5, 50), ("Bast_10", 57, 5, 45))
        if basic:
            keys = (("Learn_40", 26, 1, 50), ("Learn_40", 27, 1, 49), ("Ly_10", 58, 1, 50),
                    ("Ly_10", 62, 1, 49), ("Mine_10", 36, 1, 48))
        model = "CHR_lums_basic" if basic else "Alw_Lums_Model"
        totals = {}
        for wire, (level, uid, award, remaining) in enumerate(keys, 1):
            totals[level] = totals.get(level, 0) + award
            lums = totals[level] if basic else 1
            tick = wire * 20 + 2
            source["interaction.log"].append(f"LEVEL {wire} {tick} {level}")
            source["probe.log"].append(f"PROBE {level} {tick-2} {uid} 3 {remaining}")
            after = remaining - award
            if award == 5:
                source["credit.log"].append(
                    f"BUNDLE {level} {tick} {uid} 3 {remaining} {after} {50-remaining} {50-after}")
            else:
                source["credit.log"].append(f"YELLOW {level} {tick} {uid} 3 {remaining} {after}")
            source["credit.log"].append(f"CONTACT {level} {tick} {uid} 1 2 1 {lums} 0 {totals[level]}")
            key = 416 if level == "Bast_09" else wire * 32 + 1
            word, bit = divmod(key - 1, 32)
            mask = ((1 << award) - 1) << bit
            source["credit.log"].append(f"VAR 0 3 4 0 {key} {key}")
            source["credit.log"].append(f"KEYBIT {key} {word} 0 {mask & 0xffffffff}")
            if mask >> 32:
                source["credit.log"].append(f"KEYBIT_NEXT {key} {word+1} 0 {mask >> 32}")
                source["credit.log"].append("OWNED Bast_10 1 59 416 2147483648")
            source["pickup.log"].append(f"TAKEN_OR_DEAD {level} {tick} {uid} Lums 2 1 3")
            source["world.txt"].append(f"CREDIT {wire} {lums} 0 {totals[level]}")
            source["world.txt"].append(
                f"WORLD {wire} 3 2 2 0 3,World,GlobalActorMode,1,1,1,0,0,0 "
                f"{uid},Lums,{model},1,1,1,0,0,0")
        for key, rows in source.items():
            (folder / key).write_text("\n".join(rows) + "\n")
        result = review(folder, totals)
        confirm(folder, result, basic)
        return folder, result

    def test_bundle_bits_cannot_clear_an_earlier_key(self):
        from world.probe_lums import verified_keys
        rows = [r.split() for r in ("BUNDLE Demo 22 17 3 35 30 5 10", "CONTACT Demo 22 17 1 2 1 1 0 5",
                                    "VAR 0 3 4 0 411 411", "KEYBIT 411 12 2147483648 4227858432")]
        self.assertEqual(verified_keys(rows), {("Demo", "22", "17"): 411})
        rows[-1][-1] = str(0x7c000000)
        with self.assertRaisesRegex(ValueError, "incorrect registered"):
            verified_keys(rows)

    def test_basic_probe_tracks_cumulative_awards(self):
        _, result = self.verify_probe(True)
        self.assertEqual(len(result["Ly_10"]["verified_awards"]), 2)
        self.assertEqual(result["Mine_10"]["observed_counter"]["total"], 48)

    def test_probe_requires_published_weight_and_exact_reaction(self):
        from world.probe_lums import confirm
        folder, result = self.verify_probe(False)
        self.assertEqual(result["Bast_10"]["verified_award"]["amount"], 5)
        path = folder / "world.txt"
        path.write_text(path.read_text().replace("CREDIT 4 1 0 5", "CREDIT 4 1 0 10"))
        with self.assertRaisesRegex(ValueError, "wire credit mismatch"):
            confirm(folder, result)

    def test_bundle_requires_the_adjacent_registered_word(self):
        from world.probe_lums import confirm
        folder, result = self.verify_probe(False)
        path = folder / "credit.log"
        path.write_text(path.read_text().replace("KEYBIT_NEXT", "MISSING"))
        with self.assertRaisesRegex(ValueError, "incomplete registered"):
            confirm(folder, result)

    def test_carry_requires_exact_placement_and_held_then_released(self):
        from world.probe_carry import observe
        folder = self.world.parent
        probe = folder / "probe.log"
        probe.write_text("PROBE Cask_10 20 41 0 0\n")
        (folder / "interaction.log").write_text("".join(
            f"LEVEL {wire} {wire + 18} Cask_10\n" for wire in range(1, 8)))
        world = folder / "world.txt"
        world.write_text("".join(
            f"WORLD {wire} 3 2 1 0 41,tonneau_boum,BNT_TonneauFuse,4,0,0,1,2,3,{status}\n"
            for wire, status in enumerate([32, 32, 128, 16, 32, 128, 128], 1))
            + "LIFE 6 2 10\n")
        data = observe(folder, "Cask_10")
        self.assertEqual((data["held"], data["first_held"], data["first_release"]),
                         (1, [5], [6]))
        self.assertTrue(data["released_while_dead"])
        world.write_text(world.read_text().replace("LIFE 6 ", "LIFE 7 "))
        self.assertFalse(observe(folder, "Cask_10")["released_while_dead"])
        probe.write_text("PROBE Cask_10 20 42 0 0\n")
        self.assertFalse(observe(folder, "Cask_10")["placed"])
        self.assertEqual(observe(folder, "Cask_10")["held"], 0)

    def test_world_released_fixed_item(self):
        from net.protocol import frame_key
        base = b"WORLD 1 4 3 1 0 7,Fixture,Test,4,0,0,1,2,3,%d\n"
        for bits in (16, 64, 128, 143):
            self.assertEqual(frame_key(base % bits), (b"WORLD", 1))
        for flags in (0, 6, 8, 14):
            wire = base.replace(b"Test,4", b"Test,%d" % flags)
            self.assertEqual(frame_key(wire % 96), (b"WORLD", 1))
            self.assertEqual(frame_key(wire % 111), (b"WORLD", 1))
        for bits in (0, 80, 96, 111, 130, 136, 144, 192, 255):
            self.assertIsNone(frame_key(base % bits))


class TestPoolCapture(unittest.TestCase):
    data = (
        b"SPAWN 1 1 3 Fixture Same\nSPAWN 1 2 4 Fixture Same\n"
        b"PLACE 1 1 2 1 2 3\nPLACE 1 2 3 2 4 6\nFRAME 1 77\n"
        b"PLACE 1 1 0 5 6 7\nFRAME 1 78\n"
        b"RETIRE 1 1\nSPAWN 1 3 3 Fixture Same\nPLACE 1 3 4 9 9 9\nFRAME 1 79\n"
        b"END 1\nSPAWN 2 4 3 Fixture Same\nPLACE 2 4 1 4 4 4\nFRAME 2 1\n")

    def capture(self, data):
        from world.pooled_carry import replay
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "host.pool.log"
            path.write_bytes(data)
            return list(replay(path, "launch1"))

    def test_siblings_late_join_release_retirement_and_stale_packets(self):
        from world.pooled_carry import Bindings
        first, release, reused, restart = self.capture(self.data)
        self.assertEqual(first.items[0].carrier, 2)
        receiver = Bindings("launch1", 1)
        self.assertTrue(receiver.receive(first))
        # Deliberately swap the two local slots. A model match never binds.
        self.assertIsNone(receiver.placement(1, (3, 5)))
        self.assertTrue(receiver.bind(first, 1, (4, 5)))
        self.assertFalse(receiver.bind(first, 2, (4, 5)))
        self.assertTrue(receiver.bind(first, 2, (3, 8)))
        self.assertTrue(receiver.receive(release))
        self.assertEqual(receiver.placement(1, (4, 5)).carrier, 0)
        self.assertFalse(receiver.receive(release))
        self.assertTrue(receiver.receive(reused))
        self.assertFalse(receiver.receive(first))
        self.assertFalse(receiver.bind(first, 1, (4, 6)))
        self.assertIsNone(receiver.placement(1, (4, 5)))
        self.assertFalse(receiver.bind(reused, 3, (4, 5)))
        self.assertTrue(receiver.bind(reused, 3, (4, 6)))
        receiver.retire_local((4, 5))
        self.assertEqual(receiver.placement(3, (4, 6)).position, (9, 9, 9))
        self.assertIsNone(receiver.placement(3, (4, 7)))
        receiver.retire_local((4, 6))
        self.assertIsNone(receiver.placement(3, (4, 6)))
        self.assertFalse(receiver.receive(restart))
        late = Bindings("launch1", 1)
        self.assertTrue(late.receive(reused))
        self.assertTrue(late.bind(reused, 2, (1, 1)))
        self.assertEqual(late.placement(2, (1, 1)).carrier, 3)
        self.assertFalse(Bindings("launch2", 1).receive(reused))

    def test_diagnostic_replay(self):
        from world.pooled_carry import audit
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "host.pool.log"
            path.write_bytes(self.data)
            self.assertEqual(audit(path), dict(frames=4, maximum=2, held=6, siblings=3,
                             retirements=1, spawns=4, reuse=1, late_joins=4, release=1))

    def test_same_rank_lum_projectile_and_text_are_different_spawns(self):
        # Allocation order from campaign-20l3utkk. Positions are synthetic.
        from world.pooled_carry import Bindings
        first, shot, text = self.capture(
            b"SPAWN 1 1 0 popolopoi_menu ARG_CurseurMenu\nRETIRE 1 1\nEND 1\n"
            b"SPAWN 2 2 1 Lums Alw_Lums_Model\nSPAWN 2 3 2 faisceau FaisceauGrappin\n"
            b"PLACE 2 2 0 1 0 0\nPLACE 2 3 0 2 0 0\nFRAME 2 61\nRETIRE 2 2\n"
            b"SPAWN 2 4 1 projectiles Alw_Projectile_\nPLACE 2 4 0 3 0 0\nFRAME 2 62\n"
            b"RETIRE 2 4\nSPAWN 2 5 1 alphabet CHG_TexteMenu\nPLACE 2 5 0 4 0 0\nFRAME 2 63\n")
        receiver = Bindings("launch1", 2)
        for generation, (frame, uid) in enumerate(((first, 2), (shot, 4), (text, 5)), 1):
            self.assertTrue(receiver.receive(frame))
            self.assertTrue(receiver.bind(frame, uid, (7, generation)))
            self.assertEqual(receiver.placement(uid, (7, generation)).serial, uid)
            self.assertIsNone(receiver.placement(uid, (7, generation - 1)))
        self.assertFalse(receiver.receive(shot))
        self.assertIsNone(receiver.placement(2, (7, 3)))
        self.assertIsNone(receiver.placement(4, (7, 3)))
        self.assertEqual(receiver.placement(5, (7, 3)).family, "alphabet")

    def test_invalid_or_incomplete_lifecycle(self):
        for old, new in ((b"RETIRE 1 1\n", b""),
                         (b"SPAWN 1 2", b"SPAWN 1 3"),
                         (b"PLACE 1 3", b"PLACE 1 1"),
                         (b"FRAME 1 78", b"FRAME 1 80"),
                         (b"PLACE 1 1 0", b"PLACE 1 1 5"),
                         (b"5 6 7", b"nan 6 7"),
                         (b"END 1", b"INCOMPLETE 1"),
                         (b"END 1\n", b""),
                         (b"FRAME 2 1\n", b"")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.capture(self.data.replace(old, new))
