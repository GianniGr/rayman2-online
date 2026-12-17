"""Offline paired-grapple evidence checks. No game or saved campaign needed."""
import asyncio
import contextlib
import io
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

if __package__:
    from .grapple_pair import read_shots, verify_contacts, schedule
    from .controls_live import Frame
    from .grapple_resupply import PanelTracker, Pilot, Resupply, g
    from .grapple_unlock import audit, observe
else:
    from grapple_pair import read_shots, verify_contacts, schedule
    from controls_live import Frame
    from grapple_resupply import PanelTracker, Pilot, Resupply, g
    from grapple_unlock import audit, observe


class ResupplyTests(unittest.TestCase):
    def test_release_input_when_solid_replacement_blocks_the_dispenser(self):
        # rescue-_v7xez3j spent over 1300 ticks pushing against the barrel.
        pilot=Pilot()
        self.assertEqual(pilot.command(2692,(181.58,-12.86,-48.64)),8)
        self.assertEqual(pilot.command(3000,(185.22,-56.55,-48.47)),8)
        blocked=(186.28,-61.83,-48.12)
        self.assertEqual(pilot.command(3060,blocked),0)
        self.assertEqual(pilot.phase,"pickup")
        self.assertEqual(pilot.command(3171,blocked),0)
        self.assertEqual(pilot.command(3172,blocked),4)
        self.assertEqual(pilot.phase,"carry")

    def test_selects_live_front_panel_after_eastern_panel_was_hit_first(self):
        tracker=PanelTracker()
        def actor(uid,flags):
            return f"{uid},sparadrap_metal,STN_sparadrap_m,{flags},0,0,1,2,3"
        # Respect the exact ordering of the q84ck7r8 run. P2's first
        # throw struck panel 19, so the third must face panel 23.
        slots=[actor(19,11),actor(22,11),actor(23,14)]
        tracker.update(4580,["12","12","3","0",*slots])
        self.assertEqual(tracker.recent(4581),(23,))
        self.assertIsNone(tracker.recent(4591))
        for malformed in (["3","1",*slots],["2","0",*slots[:2]],
                          ["3","0",slots[0],slots[0],slots[2]],
                          ["3","0",slots[0].replace("metal","invalid"),*slots[1:]]):
            tracker.update(4591,["12","12",*malformed])
            self.assertIsNone(tracker.recent(4591))
        tracker.update(4591,["12","12","3","0",*slots])
        pilot=Pilot(19)
        pilot.command(4090,(181.,-11.,-48.))
        pilot.command(4479,(186.,-62.,-48.))
        self.assertEqual(pilot.command(4591,(186.,-62.,-48.),tracker.recent(4591)),4)
        self.assertEqual(pilot.target,23)
        for t,x,y,mask in ((5259,182.,-17.45,4),(5307,180.8,-14.15,5),
                           (5321,181.6,-13.1,4),(5327,181.75,-12.7,4),
                           (5328,181.8,-12.6,0),(5373,182.,-12.1,32)):
            self.assertEqual(pilot.command(t,(x,y,-48.7)),mask)

    def test_return_turns_before_east_edge(self):
        pilot=Pilot()
        self.assertEqual(pilot.command(2674,(181.81,-13.36,-48.59)),8)
        # In rescue-6__9qf2t the timed route switched back to 8 here,
        # carried P2 over the eastern edge, then registered death at 2926.
        self.assertEqual(pilot.command(2700,(183.36,-14.52,-48.49)),10)
        self.assertEqual(pilot.command(2756,(183.90,-22.69,-48.65)),10)
        self.assertEqual(pilot.command(2830,(181.,-31.,-48.7)),8)

    def test_side_panel_input_after_a_second_approach(self):
        pilot=Pilot()
        for tick,x,y,mask in (
                (0,181,-13,8),(336,186,-62,0),(447,186,-62,0),(448,186,-62,4),
                (782,180,-36,5),(854,183.5,-32,4),(1090,181,-17.4,5),
                (1118,182.8,-15.5,4),(1170,180.8,-11.7,0),(1214,180.8,-11.5,0),
                (1215,180.8,-11.5,32),(1222,180.8,-11.5,32),(1223,180.8,-11.5,0)):
            self.assertEqual(pilot.command(tick,(x,y,-48.7)),mask,tick)
        self.assertIn("throw input",pilot.reason)

    def test_third_approach_turns_towards_the_eastern_panel(self):
        pilot=Pilot(19)
        # Starting pose after P2 hit panel 22 in rescue-uyfah2n4.
        for tick,x,y,mask in (
                (0,180.94,-10.96,8),(340,186,-62,0),(452,186,-62,4),
                (1090,181,-17.4,4),(1099,180.7,-16.8,5),
                (1140,182.5,-14,5),(1170,183.8,-12.1,0),
                (1215,183.8,-12.1,32),(1223,183.8,-12.1,0)):
            self.assertEqual(pilot.command(tick,(x,y,-48.7)),mask,tick)
        self.assertIn("third throw input",pilot.reason)

    def test_lost_footing_or_running_at_full_speed_aborts_the_shot(self):
        for point,reason in (((181,-35,-50.5),"walkway"),((181,-35,-48.5),"running speed")):
            pilot=Pilot()
            pilot.command(0,(181,-13,-48.5))
            pilot.command(334,(186,-62,-48.5))
            pilot.command(446,(186,-62,-48.5))
            self.assertEqual(pilot.command(610,point),0)
            self.assertIn(reason,pilot.reason)
            self.assertEqual(pilot.command(1200,(181,-11.5,-48.5)),0)

    def test_feedback_records_only_p2_edges_and_rejects_divergent_peers(self):
        def replay(diverge):
            peers=[SimpleNamespace(frames={},client=SimpleNamespace(send_extended=AsyncMock()))
                   for _ in range(4)]
            session=Resupply(None,peers)
            session.tick=0
            session.ticks=lambda: (session.tick,)*4
            def sample(t,x,z):
                session.tick=t
                frame=Frame(t,((x,-14,z),)*4,(0,0,0,0),(0,)*4)
                for peer in peers:
                    peer.frames[t]=frame
                return frame
            sample(0,181,-48)
            async def advance(predicate,*args):
                t=session.tick+1
                sample(t,181 if t==1 else 184,-48 if t<3 else -50.5)
                self.assertTrue(predicate())
            async def rest(commands,count,seconds):
                self.assertEqual(commands,(0,)*4)
                frames=[sample(4+i,184,-50.5) for i in range(count)]
                if diverge:
                    del peers[2].frames[52]
                return frames
            session.wait,session.hold=advance,rest
            report={"trials":[]}
            with patch.object(g.Grapple,"play",new_callable=AsyncMock),contextlib.redirect_stdout(io.StringIO()):
                asyncio.run(session.play("",report))
            self.assertEqual([peer.client.send_extended.await_count for peer in peers],[0,3,0,0])
            self.assertEqual(report["extra_route"],[(1,0),(1,8),(1,10)])
            self.assertEqual(report["trials"][-1],dict(start=3,end=3,masks=[10,0,0]))
        replay(False)
        with self.assertRaisesRegex(RuntimeError,"Peer mismatch at 52"):
            replay(True)


class GrapplePairTests(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder = Path(private.name)
        # P2-first timeline. The second shot contacts an occupied Lum.
        self.log = self.folder / "shot.log"
        self.log.write_text(
            "SHOT Learn_40 229 ALLOC 1 2 0 2 2 1 projectiles Alw_Projectile_\n"
            "SHOT Learn_40 244 ALLOC 2 3 0 1 1 1 projectiles Alw_Projectile_\n"
            "SHOT Learn_40 322 RELEASE 1 2 0 2 2 1 _ _\n"
            "SHOT Learn_40 336 RELEASE 2 3 0 1 1 1 _ _\n")
        self.shots = read_shots(self.folder)
        self.shots[2]["attached"] = 249
        self.shots[1]["attached"] = 266
        self.tests = {248: 0, 254: 1, 344: 0}
        self.edges = [(254,73,1,1,2), (338,73,1,2,1)]
        self.impacts = ["249 GWRITE 10 2 1", "254 GREAD 10 2 1",
                        "266 GWRITE 10 1 1", "344 GREAD 10 1 0"]

    def verify(self):
        data = []
        for event in self.impacts:
            tick, detail = event.split(" ", 1)
            data.append(f"IMPACT Learn_40 {tick} 73 9 31 {detail}\n")
        (self.folder / "impact.log").write_text("".join(data))
        with contextlib.redirect_stdout(io.StringIO()) as out:
            verify_contacts(self.folder, self.shots, self.tests, self.edges, 338)
        return out.getvalue()

    def test_second_report_consumed_after_release_is_rejected(self):
        self.assertIn("(344, 1, 0)", self.verify())

    def test_rotated_impacts_must_match_the_visit(self):
        self.verify()
        (self.folder/"a.trace").touch()
        impact=self.folder/"a.impact.log"
        (self.folder/"impact.log").rename(impact)
        self.impacts.clear()  # A stale empty legacy file must not shadow it.
        self.assertIn("(344, 1, 0)", self.verify())
        impact.rename(self.folder/"b.impact.log")
        with self.assertRaisesRegex(RuntimeError, "Ambiguous grapple impact"):
            self.verify()

    def test_stale_reentry_even_if_the_next_poll_is_delayed(self):
        for tick in (344, 356):
            with self.subTest(tick=tick):
                self.tests[tick] = 1
                self.edges.append((tick,73,1,1,2))
                with self.assertRaisesRegex(RuntimeError, "occupied again"):
                    self.verify()
                self.edges.pop()

    def test_stale_hit_without_reflex_edge(self):
        self.tests[344] = 1
        with self.assertRaisesRegex(RuntimeError, "reported a hit"):
            self.verify()

    def test_simultaneous_writes_share_one_live_read(self):
        self.shots[1]["attached"] = 249
        self.impacts = ["249 GWRITE 10 2 1", "249 GWRITE 10 1 1", "254 GREAD 10 1 1"]
        self.assertIn("(254, 1, 1)", self.verify())
        self.impacts[-1] = "254 GREAD 10 2 1"
        with self.assertRaisesRegex(RuntimeError, "Unmatched"):
            self.verify()

    def test_wrong_owner_priority_or_accepted_expired_report(self):
        for last in ("344 GREAD 10 2 0", "344 GREAD 8 1 0", "344 GREAD 10 1 1"):
            with self.subTest(last=last), self.assertRaises(RuntimeError):
                self.impacts[-1] = last
                self.verify()

    def test_missing_pending_read_requires_no_native_poll(self):
        self.impacts.pop()
        with self.assertRaisesRegex(RuntimeError, "Missing read"):
            self.verify()
        del self.tests[344]
        self.assertIn("unverified", self.verify())

    def test_new_shot_in_reused_slot_invalidates_this_trial(self):
        baseline = self.log.read_text()
        for flag in (1, 0):
            with self.subTest(flag=flag):
                self.log.write_text(baseline +
                    f"SHOT Learn_40 339 ALLOC 1 4 0 2 2 {flag} projectiles Alw_Projectile_\n")
                with self.assertRaisesRegex(RuntimeError, "one direct projectile"):
                    read_shots(self.folder)

    def test_only_the_delayed_p2_steers_up_during_fire(self):
        for case in ("p1-first", "p2-first", "together"):
            route = [(a,b) for duration,a,b in schedule(case) for _ in range(duration)]
            for i in (0,1):
                aim = 1 if i==1 and case=="p1-first" else 9
                first = next(t for t,keys in enumerate(route) if keys[i]&32)
                self.assertEqual([keys[i] for keys in route[first-12:first]], [aim]*12)
                self.assertEqual([keys[i] for keys in route if keys[i]&32], [aim|32]*11)


class RescueTraceTests(unittest.TestCase):
    """Synthetic evidence for the verifier only, never a gameplay claim."""
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder = Path(private.name)
        (self.folder/"route.json").write_text('{"level":"Bast_22","watch":"48","seat":2}')
        self.trace = self.folder/"test.trace"
        self.trace.write_text("VISIT 1 Bast_22\nEDGE 1 Bast_22 45 29 35 0 1 6\n"
                              "EDGE 2 Bast_22 19 14 18 0 2 3\nEDGE 2 Bast_22 22 14 18 0 2 3\n"
                              "EDGE 2 Bast_22 23 14 18 0 2 3\n"
                              "EDGE 3 Bast_22 48 32 38 0 2 3\nEDGE 5 Bast_22 45 29 35 0 6 2\n")
        (self.folder/"test.interaction.log").write_text("".join(
            f"LEVEL {t} {t} Bast_22\n" for t in range(1,40)))
        self.ai = self.folder/"test.trace.ai"
        self.ai.write_text("".join(
            f"Bast_22 {tick} 48 {rule} eCond_IsValidObject {valid}\n"
            for tick,valid in ((2,1),(3,0)) for rule in (1,2,3)) +
            "Bast_22 3 48 4 eCond_Equal 1\nBast_22 3 48 4 eProc_ChangeOneCustomBit -1\n")

    def check_award(self, first=6, last=39):
        with (self.folder/"test.world.log").open("w") as out:
            for t in range(1,40):
                cells = [0]*45
                cells[34] = 64 if first<=t<=last else 0
                out.write(f"STATE {t} 0 0 0 1 0 0 0\nKEYS {t} 0 9 0 0\nWORLD {t} 12 12 0 0\n"
                          f"CELLS {t} " + " ".join(map(str,cells)) + "\n")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            audit(self.folder)
        return out.getvalue()

    def test_machine_scene_and_sustained_bit_in_order(self):
        self.assertIn("World bit 1095 6", self.check_award())

    def test_combined_watch_requires_all_three_native_actors(self):
        baseline=self.ai.read_text()
        (self.folder/"route.json").write_text('{"level":"Bast_22","watch":"21,45,48","seat":2}')
        barrel="Bast_22 1 21 1 eProc_ImposeSpeed -1\n"
        scene="Bast_22 6 45 1 eProc_SetBooleanInArray -1\n"
        for missing in (baseline,barrel,scene):
            self.ai.write_text((baseline+barrel+scene).replace(missing,""))
            with self.assertRaisesRegex(RuntimeError,"controller 48"):
                self.check_award()
        self.ai.write_text(baseline+barrel+scene)
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(audit(self.folder),(3,5,6))

    def test_partial_route_reports_each_seat_in_the_same_host_frame(self):
        path=self.folder/"test.world.log"
        path.write_text(
            "KEYS 4 1 4 2 8 1 16385 32769 49153 0 65536 131072 196608\n"
            "STATE 4 1 0 0 1 2 0 0\nEXTRA 4 12 3 0 0 12 30 4 0 0 12 30\n"
            "WORLD 4 12 12 2 0 21,tonneau_boum,BNT_TonneauFuse,14,0,0,0,0,0 "
            "22,tonneau_boum,BNT_TonneauFuse,14,0,0,4,0,0\n"
            "WORLD 5 12 12 1 0 21,tonneau_boum,BNT_TonneauFuse,14,0,0,4,0,0\n")
        for seat,(mask,yaw) in enumerate(((1,270),(4,0),(2,90),(8,180)),1):
            (self.folder/"route.json").write_text(
                '{"level":"Bast_22","handoff":4,"seat":%d}' % seat)
            with contextlib.redirect_stdout(io.StringIO()) as out:
                observe(self.folder)
            self.assertIn(f"4 {mask} {yaw}.0 {seat-1} {seat}.0 0.0 0.0",out.getvalue())
            self.assertIn(f"Closest recorded barrel 21 {seat}.0 at 4",out.getvalue())
            self.assertNotIn("PASS",out.getvalue())

    def test_barrel_watch_counts_actual_positive_calls_only(self):
        (self.folder/"route.json").write_text(
            '{"level":"Bast_22","handoff":4,"seat":2,"watch":"21"}')
        (self.folder/"test.world.log").write_text(
            "KEYS 4 0 1 0 0 0 16385 0 0 0 65536 0 0\nSTATE 4 0 0 0 1 1 2 3\n")
        self.ai.write_text(
            "Bast_22 4 21 1 eCond_CollidePersoZDENoWithPersoZDENo 0\n"
            "Bast_22 4 22 1 eCond_CollidePersoZDENoWithPersoZDENo 1\n"
            "Bast_22 5 21 1 eCond_CollidePersoZDENoWithPersoZDENo 1\n"
            "Bast_22 6 21 1 eProc_SetPersoAtModulePosition -1\n")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            observe(self.folder)
        self.assertIn("tests 2 positive 1 first positive tick 5",out.getvalue())
        self.assertIn("module copies 1 first tick 6",out.getvalue())
        with self.assertRaisesRegex(RuntimeError, "controller 48"):
            audit(self.folder)

    def test_preloaded_early_transient_and_missing_awards(self):
        for first,last in ((1,39),(3,39),(6,38),(40,40)):
            with self.subTest(first=first,last=last), self.assertRaises(RuntimeError):
                self.check_award(first,last)

    def test_controller_cannot_bypass_one_machine(self):
        self.ai.write_text(self.ai.read_text().replace("3 48 2 eCond_IsValidObject 0",
                                                     "3 48 2 eCond_IsValidObject 1"))
        with self.assertRaisesRegex(RuntimeError, "machine 22"):
            self.check_award()

    def test_wipe_cannot_splice_separate_visits(self):
        self.trace.write_text(self.trace.read_text()+"VISIT 2 Bast_22\n")
        with self.assertRaisesRegex(RuntimeError, "uninterrupted"):
            self.check_award()

    def test_missing_panel_hit_even_if_controller_saw_it_disappear(self):
        self.trace.write_text(self.trace.read_text().replace("23 14 18", "23 14 19"))
        with self.assertRaisesRegex(RuntimeError, "panel hit for machine 23"):
            self.check_award()


if __name__ == "__main__":
    unittest.main()
