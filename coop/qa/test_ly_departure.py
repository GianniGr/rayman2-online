"""Offline only. Control runs exercise mechanics, never Ly provenance."""
import asyncio
import math
import struct
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from abilities.early_route import RIGHT, CompassGuest
from qa import ly_departure as ly
from qa.controls_live import Frame, ROOT
from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level
from qa.mask_profiles import levels


EVIDENCE = ROOT/"buildlogs/evidence"
R19 = EVIDENCE/"diagnostic-ly-3vh7r3et/play"
R21 = EVIDENCE/"diagnostic-ly-kvla31n6/play"
WALL = EVIDENCE/"diagnostic-ly-s8xp0d09/play"
LEDGE = EVIDENCE/"diagnostic-ly-o4epoiu0/play"
CAVE = EVIDENCE/"bast20-cave-66n1xaeb"
START = (183.92868, -12.95647, -48.66322)
WORLD = ["12", "12", "5", "0",
         "43,Lums,BNT_grappinable,14,0,0,152.335,-149.523,-25.5884,96",
         "21,tonneau_boum,BNT_TonneauFuse,14,0,0,186.087,-63.4737,-47.4556,128",
         *(f"{uid},sparadrap_metal,STN_sparadrap_m,11,0,0,180,4,-42" for uid in (19, 22, 23))]


def frame(t, p, mask=0, yaw=1):
    return Frame(t, ((), p), (0, mask, 0, 0), (0, yaw, 0, 0))


def paired(p=START):
    return dict(SCENE=["0"], EGATE=["0"], ACTIVE=["15"], CELLS=["0"]*34+["64"]+["0"]*10,
                EXTRA=["12"]+["0"]*10, STATE=["154", "-123.47", "-47.55", "1", *map(str, p)],
                KEYS=["0"]*12, WORLD=WORLD.copy())


def host_frames(folder, first=1):
    path, = folder.glob("*.world.log")
    with path.open() as stream:
        parts = {}
        for line in stream:
            kind, tick, *values = line.split()
            if int(tick) < first:
                continue
            parts[kind] = values
            if kind == "WORLD":
                # Only project ACTIVE on a full matching diagnostic roster.
                if parts.get("OWNERS") == ["1", "2", "3", "4"]:
                    parts["ACTIVE"] = ["15"]
                yield int(tick), parts
                parts = {}


class Feedback(unittest.TestCase):
    def test_idle_after_long_dialogue_only_at_release(self):
        for clip in (219, 221, 227, 229, 230):
            sample = paired()
            sample["KEYS"][9] = str(clip << 16 | 2)
            p = ly.Pilot(9938)
            self.assertEqual(p.step(10118, sample), ly.UP)
            self.assertNotIn(clip, ly.GROUND)
            sample["KEYS"][1] = "1"
            self.assertEqual(ly.Pilot(9938).step(10118, sample), 0)

    def test_release_then_interruptions(self):
        for key, value in (("ACTIVE", ["7"]), ("EGATE", ["1"]), ("SCENE", ["3"]),
                           ("CELLS", ["0"]*45), ("KEYS", ["1"]+["0"]*11)):
            pilot = ly.Pilot(9951)
            self.assertEqual(pilot.step(10131, paired()), ly.UP)
            self.assertEqual(pilot.step(10133, dict(paired(), **{key: value})), 0)
            self.assertEqual(pilot.stop, "interrupted_or_locked")
            self.assertEqual(pilot.step(10134, paired()), 0)
        p = ly.Pilot(9951)
        self.assertEqual(p.step(10130, paired()), 0)
        self.assertEqual(p.stop, "wrong_release_pose")
        for old in ("43,Lums,BNT_grappinable,14,0,0,152.254,-136.93,-40.8667,96",
                    WORLD[4].replace(",14,", ",11,"), WORLD[5]):
            self.assertIsNone(ly.lum(WORLD[:4]+[old]+WORLD[5:]))
        self.assertIsNone(ly.lum([*WORLD[:2], "6", "0", *WORLD[4:], WORLD[4]]))

    def test_turn_south_before_the_tunnel_posts(self):
        p = ly.Pilot(9965)
        p.change(10687, "tunnel")
        # Last westbound approach before the old route hit the first post.
        pose = (169.148911, -91.7820816, -46.9682465)
        self.assertEqual(p.navigate(frame(10785, pose, RIGHT), 2, None), ly.UP | RIGHT)
        # Being south of the post alone is insufficient to start crossing.
        self.assertEqual(p.navigate(frame(10810, (166.117, -93.706, -47)), 82, None), 0)
        self.assertEqual(p.stop, "unsupported_bypass")

    def test_grab_climb_jump_and_landing(self):
        pilot = ly.Pilot(1)
        pilot.change(200, "runup")
        nav = pilot.navigate
        self.assertEqual(nav(frame(201, (157.6, -115.6, -47.3)), 2, None), ly.LEFT | ly.JUMP)
        self.assertEqual(nav(frame(204, (158, -115.6, -47.3), ly.JUMP), 80, None), ly.LEFT | ly.JUMP)
        self.assertEqual(nav(frame(240, (162.4, -115.6, -43)), 82, None), ly.DOWN)
        self.assertEqual(nav(frame(254, (163, -114.8, -44)), 30, None), ly.UP)
        # If the camera reverses the wall axis, follow measured travel.
        self.assertEqual(nav(frame(338, (163, -115.4, -35.9), ly.UP), 31, None), 9)
        self.assertEqual(nav(frame(340, (163, -115.4, -35.7), 9), 31, None), 9)
        self.assertEqual(nav(frame(345, (163.21, -115.4, -35.3), 9), 31, None), 5)
        self.assertEqual(nav(frame(369, (161.92, -115.6, -33.7), 5), 36, None), ly.UP)
        self.assertEqual(nav(frame(409, (161.7, -115.9, -30.1), ly.UP), 39, None), ly.UP)
        self.assertEqual(nav(frame(410, (161.7, -115.9, -30), ly.UP), 31, None), 25)
        nav(frame(412, (161.7, -115.9, -29.8), 25), 4, None)
        nav(frame(431, (161, -116.5, -26)), 6, None)
        self.assertEqual(nav(frame(450, (158.9, -117.9, -25)), 6, None), RIGHT | ly.JUMP)
        nav(frame(492, ly.SHELF), 0, None)
        self.assertEqual(pilot.phase, "shelf")
        nav(frame(493, ly.SHELF), 215, None)
        self.assertEqual(pilot.phase, "center")
        self.assertIsNone(pilot.stop)

    def test_wall_entry_needs_release_position_and_full_clip(self):
        def approach():
            p = ly.Pilot(1)
            p.change(200, "grab")
            p.jumps["grab"] = dict(request=200, applied=202, up=219)
            return p

        point = (163.84, -114.473, -48.03)
        for bad in ((159, *point[1:]), (163.84, -116, -48.03), (163.84, -114.4, -49.5)):
            p = approach()
            self.assertEqual(p.navigate(frame(280, bad), 32, None), 0)
            self.assertEqual(p.stop, "wrong_wall")
        p = approach()
        del p.jumps["grab"]["up"]
        self.assertEqual(p.navigate(frame(280, point), 43, None), 0)
        self.assertEqual(p.stop, "wrong_wall")
        p = approach()
        for t in range(280, 327):
            mask = p.navigate(frame(t, point, ly.UP), 39, None)
        self.assertEqual((mask, p.stop, p.phase), (0, "missed_wall", "grab"))
        for clips, reason in (((32, 0, 0), "lost_wall"), ((32, 81), "lost_wall"),
                              ((32, 43), "lost_wall"), ((32,)*62, "stalled_climb")):
            p = approach()
            for t, clip in enumerate(clips, 280):
                mask = p.navigate(frame(t, point, ly.UP), clip, None)
            self.assertEqual((mask, p.stop), (0, reason))
            self.assertNotIn("shelf", p.jumps)

    def test_glide_landing_is_local_and_requires_settled_support(self):
        x, y, z = ly.SHELF
        point = (x+1, y, z)
        p = ly.Pilot(1)
        p.change(200, "shelf")
        leap = p.jumps["shelf"] = dict(request=200, applied=202, up=219)

        def step(t, clip, xyz=point, held=0):
            parts = paired(xyz)
            parts["KEYS"][1] = str(held)
            parts["KEYS"][9] = str(clip << 16 | 1)
            return p.step(t, parts)

        # A pose alone, without clearing the lip, must not start the walk.
        for t in range(270, 275):
            step(t, 123)
        self.assertEqual(p.phase, "shelf")
        leap["clear"] = 215
        for t in range(275, 280):
            step(t, 123, (x+1, y, z+.15))
        for t in range(280, 285):
            step(t, 123, (x+2.2, y, z))
        for t in range(285, 290):
            step(t, 123, (x+1, y+.03*(t-285), z))
        for t in range(290, 295):
            step(t, 123, held=RIGHT)
        self.assertEqual(p.phase, "shelf")
        for t, clip in enumerate((123, 123, 0, 123, 123), 295):
            step(t, clip)
            self.assertEqual(p.phase, "shelf")
        self.assertEqual(step(300, 123), ly.UP | RIGHT)
        self.assertEqual(p.phase, "center")
        self.assertNotIn(123, ly.GROUND)
        p.change(301, "jump")
        self.assertEqual(p.navigate(frame(302, ly.BRIDGE[-1][1:]), 123, ly.ANCHOR), 0)
        self.assertEqual(p.stop, "unsupported_jump")

    def test_fire_needs_released_jump_correct_yaw_and_arc(self):
        for delay in (1, 3, 6):
            pilot = ly.Pilot(10)
            pilot.change(200, "hook")
            sent = [0]*delay
            for i in range(52):
                p = (152.3, -136.9-.13*i, -29+min(4, i/6))
                mask = pilot.hook(frame(200+i, p, sent[i], 32769 if i < delay+25 else 1), 82, ly.ANCHOR)
                self.assertEqual(bool(mask & ly.FIRE), delay+25 <= i < delay+36)
                sent.append(mask)
            self.assertEqual(pilot.fire, 225+delay)
            for t, y, z, clip in ((252, -143, -26, 66), (270, -149, -34, 66),
                                  (282, -152, -30, 66), (295, -155, -26, 65)):
                self.assertFalse(pilot.hook(frame(t, (152, y, z)), clip, ly.ANCHOR) & ly.JUMP)
            self.assertTrue(pilot.hook(frame(300, (152, -156, -25)), 65, ly.ANCHOR) & ly.JUMP)
            self.assertEqual((pilot.phase, pilot.release), ("bank", 300))
        p = ly.Pilot(10)
        p.change(200, "hook")
        p.hook(frame(200, (152, -137, -29)), 2, None)
        self.assertEqual(p.stop, "missing_relocated_43")

    def test_bad_pose_stale_feedback_and_missed_shot(self):
        p = ly.Pilot(9951)
        self.assertEqual(p.step(10131, paired(ly.BANK)), 0)
        self.assertEqual(p.stop, "wrong_release_pose")
        for t, pos in ((10131, START), (10140, START), (10132, ly.SHELF)):
            p = ly.Pilot(9951)
            p.step(10131, paired())
            self.assertEqual(p.step(t, paired(pos)), 0)
            self.assertEqual(p.stop, "discontinuity")
        for echo, reason in ((0, "fire_not_applied"), (ly.FIRE, "no_43_swing")):
            p = ly.Pilot(10)
            p.change(200, "hook")
            p.jumps["hook"] = dict(request=200, applied=201, up=217)
            p.fire = 223
            for t in range(224, 281):
                p.hook(frame(t, (152, -140, -26), echo if t < 235 else 0), 82, ly.ANCHOR)
                if p.stop:
                    break
            self.assertEqual(p.stop, reason)
            self.assertIsNone(p.release)

    def test_shaft_no_jump_credit_from_ordinary_high_jump(self):
        p = ly.Pilot(1)
        p.change(200, "shaft")
        for t in range(200, 358):
            mask = p.navigate(frame(t, (152.55, -195.5, -26.3+4*abs(math.sin((t-200)/19)))), 2, None)
            if p.stop:
                break
            self.assertIn(mask, (0, ly.JUMP))
        self.assertEqual(p.stop, "no_33_wall_jump")
        p = ly.Pilot(1)
        p.change(300, "chimney")
        self.assertEqual(p.navigate(frame(500, (152.55, -195.5, -9.1)), 4, None), ly.UP)
        self.assertEqual(p.navigate(frame(610, (152.5, -214, -10.2)), 2, None), ly.UP)
        self.assertEqual(p.navigate(frame(620, (152.5, -216, -10.65)), 2, None), 0)
        self.assertEqual(p.phase, "ride")


class Archives(unittest.TestCase):
    @unittest.skipUnless(LEDGE.is_dir(), "r21 shelf recording unavailable")
    def test_o4epoiu0_glide_lands_before_bridge_input(self):
        p = ly.Pilot(9945)
        for t, parts in host_frames(LEDGE, 10127):
            mask = p.step(t, parts)
            if t == 11336:
                # Already at floor height, still in glide 22.
                self.assertEqual(int(parts["KEYS"][9]) >> 16, 22)
                self.assertAlmostEqual(p.previous[2], -27.9309521)
            if 11336 <= t < 11339:
                self.assertEqual((p.phase, mask), ("shelf", 0))
            if t == 11339:
                break
        self.assertEqual(p.jumps["shelf"], dict(request=11242, applied=11244, clear=11254, up=11261))
        self.assertEqual((p.reached["shelf"], p.phase, mask), (11339, "center", ly.UP | RIGHT))
        self.assertIsNone(p.stop)
        self.assertFalse(p.fire or p.attached or p.release)

    @unittest.skipUnless(WALL.is_dir(), "r21 wall recording unavailable")
    def test_s8xp0d09_reverse_at_entry_not_at_first_full_clip(self):
        p = ly.Pilot(9950)
        for t, parts in host_frames(WALL, 10131):
            mask = p.step(t, parts)
            if t == 11074:
                self.assertEqual(mask, ly.DOWN)
            if t >= 11075:
                self.assertEqual(mask, ly.UP)
                self.assertEqual(p.phase, "grab" if t < 11091 else "climb")
            if t == 11091:
                self.assertEqual(int(parts["KEYS"][9]) >> 16, 32)
                self.assertAlmostEqual(p.previous[2], -48.0296326)
        self.assertEqual(p.jumps, {"grab": dict(request=11008, applied=11010, up=11027, contact=11075)})
        self.assertEqual(p.reached["grab"], 11091)
        self.assertNotIn("climb", p.reached)
        self.assertIsNone(p.stop)

    @unittest.skipUnless(CAVE.is_dir(), "Bast_20 wall control unavailable")
    def test_wall_rise_and_mirrored_spring_control(self):
        # Bast_20 P2: 43/42/38/39, one blank, then 31. The transition
        # can outlast the remaining approach budget after a late contact.
        data = dict(host_frames(CAVE, 3540))
        p = ly.Pilot(1)
        p.change(3456, "grab")
        p.jumps["grab"] = dict(request=3456, applied=3458, up=3475)

        # Splice the measured lower rise and traverse to the final lift
        # and loft. Face north instead of south; mirror both axes in air.
        x, y, z = 163.829, -114.65, -45.77
        for tick, t in enumerate((*range(3540, 3676), *range(4282, 4404)), 3540):
            keys = data[t]["KEYS"]
            if t > 3540:
                dx, dy, dz = (float(a)-float(b) for a, b in
                              zip(data[t]["STATE"][4:7], data[t-1]["STATE"][4:7]))
                x += dx if t <= 4318 else -dx
                y += -dy if t <= 3675 or t > 4318 else dy
                z += dz
            # Use only wall directions after Ly's already released grab
            # jump, then the loft's actual jump edges during flight.
            held = int(keys[1]) & (15 if t <= 4318 else ly.JUMP)
            mask = p.navigate(frame(tick, (x, y, z), held), int(keys[9]) >> 16, None)
            self.assertIsNone(p.stop, t)
            if t < 3644:
                self.assertEqual(mask, ly.UP)
            elif t < 3675:
                self.assertEqual(mask, ly.UP | RIGHT)
            elif t < 4318:
                self.assertEqual(mask, ly.UP)
            elif t == 4318:
                self.assertEqual(mask, ly.UP | RIGHT | ly.JUMP)
            elif t == 4360:
                self.assertTrue(mask & ly.JUMP)
            if p.phase == "center":
                break
        self.assertEqual(p.reached["grab"], 3564)
        self.assertEqual(p.phase, "center")
        self.assertLess(x, 157.74)

    @unittest.skipUnless(R21.is_dir(), "r21 archive unavailable")
    def test_r21_return_and_blocked_controls(self):
        # Replaying the original observations must still stop. No inferred
        # crossing from the echoed west key, running animation or timeout.
        p = ly.Pilot(9965)
        outbound = {}
        for t, parts in host_frames(R21, 1180):
            if 1180 <= t <= 1333:
                outbound[t] = parts
            if t < 10147:
                continue
            mask = p.step(t, parts)
            if t == 10785:
                self.assertEqual(mask, ly.UP | RIGHT)
            if 10841 <= t <= 11146:
                self.assertEqual(int(parts["KEYS"][1]), RIGHT)
                self.assertEqual(p.previous, (164.09053, -92.0337906, -46.9569817))
            if p.stop:
                break
        self.assertEqual((t, p.stop, mask), (11146, "blocked_bypass", 0))
        self.assertFalse(p.jumps or p.fire)

        # Reverse only the earlier ground poses as a steering control.
        # These are not new observations from a successful departure.
        p = ly.Pilot(9965)
        p.change(10785, "bypass")
        for t, parts in enumerate(reversed(outbound.values()), 10810):
            pos = tuple(map(float, parts["STATE"][4:7]))
            mask = p.navigate(frame(t, pos), int(parts["KEYS"][9]) >> 16, None)
            if 159 <= pos[0] <= 165:
                self.assertEqual(mask, RIGHT)
            elif pos[1] < -98:
                self.assertEqual(mask, ly.UP)
        self.assertEqual(p.phase, "apron")
        self.assertIsNone(p.stop)

    @unittest.skipUnless(R19.is_dir(), "r19 archive unavailable")
    def test_r19_release(self):
        sample = dict(host_frames(R19, 9950))
        self.assertEqual(int(sample[9950]["CELLS"][34]) & 64, 0)
        self.assertEqual(int(sample[9951]["CELLS"][34]) & 64, 64)
        self.assertEqual(ly.lum(sample[10131]["WORLD"]), ly.ANCHOR)
        p = ly.Pilot(9951)
        for t in (10131, 10132, 10133):
            self.assertEqual(p.step(t, sample[t]), ly.UP)
        self.assertAlmostEqual(math.dist(p.previous, START), 0, places=5)
        self.assertFalse(p.fire or p.release)

    @unittest.skipUnless(R19.is_dir(), "r19 archive unavailable")
    def test_timed_socket_switch_and_neutral_on_interruption(self):
        samples = dict(host_frames(R19, 10132))

        async def replay():
            writes = []

            async def drain():
                pass

            clients = [CompassGuest(asyncio.StreamReader(), SimpleNamespace(write=writes.append, drain=drain), i)
                       for i in range(1, 5)]
            for c in clients:
                c.level, c.grant, c.scene = ly.SOURCE, 9951, 0
                c.last[b"WORLD"] = 10131
            driver = clients[1]
            stream = driver.reader
            stream.feed_data(b"TIMED 1\nHEADING 1\n")

            async def wait(predicate, reason, seconds):
                t = driver.last[b"WORLD"]+1
                parts = samples[t]
                if t == 10133:
                    parts["EGATE"] = ["1"]
                for kind in ("CELLS", "SCENE", "EGATE", "EXTRA", "KEYS", "ACTIVE", "STATE", "WORLD"):
                    stream.feed_data(f"{kind} {t} {' '.join(parts[kind])}\n".encode())
                await asyncio.sleep(0)
                for task in party.tasks:
                    if task.done():
                        task.result()
                self.assertTrue(predicate(), reason)

            report = {"panel_wait": {"tick": 5583}}
            party = SimpleNamespace(tasks=[asyncio.create_task(asyncio.Event().wait()) for _ in range(5)],
                                    ticks=lambda: [c.last[b"WORLD"] for c in clients],
                                    inputs=ly.IDLE, peers=[SimpleNamespace(client=c) for c in clients], wait=wait)
            try:
                await ly.drive(party, report, 120)
                self.assertEqual(party.inputs, ly.IDLE)
                self.assertEqual(report["exit_p2"]["stopped"], "interrupted_or_locked")
                self.assertIn(b"INPUTT 1 1 10132 16385\n", writes)
                self.assertEqual(writes[-1], b"INPUTT 3 0 10133 16385\n")
            finally:
                for task in party.tasks:
                    task.cancel()
                await asyncio.gather(*party.tasks, return_exceptions=True)

        asyncio.run(replay())

    @unittest.skipUnless(R19.is_dir(), "Ly archive unavailable")
    def test_failed_barrel_runs_stay_neutral(self):
        for name in ("1cgomvhk", "rtiy1fm3", "tmbp_uxi", "u3sliqkl"):
            with self.subTest(name=name):
                run = EVIDENCE/f"diagnostic-ly-{name}/play"
                if not run.exists():
                    self.skipTest("Missing "+name)
                last, parts = list(host_frames(run, 10000))[-1]
                p = ly.Pilot(0)
                self.assertEqual(p.step(last, parts), 0)
                self.assertEqual(p.stop, "interrupted_or_locked")
                self.assertFalse(p.reached)

    @unittest.skipUnless((EVIDENCE/"grapple-pair-mfsciyni").is_dir(), "Learn_40 controls unavailable")
    def test_real_swing_controls_and_locked_pass_through(self):
        for name, hit, end in (("grapple-pair-mfsciyni", 262, 334), ("grapple-pair-6orjbnso", 249, 322),
                               ("grapple-pair-gu1uzris", 248, 327), ("grapple-uzyswo4y", 250, 332)):
            keys, pos = {}, {}
            for t, parts in host_frames(EVIDENCE/name, hit):
                keys[t] = tuple(map(int, parts["KEYS"]))
                pos[t] = tuple(map(float, parts["STATE"][4:7]))
                if t == hit:
                    lum, = [a.split(",") for a in parts["WORLD"] if a.startswith("73,Lums,BNT_grappinable,")]
                    anchor = tuple(map(float, lum[6:9]))
            if name.startswith("grapple-pair"):
                ly.verify_arc(keys, pos, anchor, hit, end)
                # Rotate the recorded approach onto the southbound axis.
                # Preserve the measured height, lateral drift and cadence.
                radius = math.dist(pos[hit][:2], anchor[:2])
                c, s = [(pos[hit][i]-anchor[i])/radius for i in (0, 1)]
                pilot = ly.Pilot(1)
                pilot.change(hit-50, "hook")
                pilot.fire, pilot.fired = hit-25, hit-23
                for t in range(hit, end):
                    x, y, z = (v-u for v, u in zip(pos[t], anchor))
                    ax, ay, az = ly.ANCHOR
                    p = (ax+x*s-y*c, ay+x*c+y*s, az+z)
                    mask = pilot.navigate(frame(t, p, keys[t][1]), keys[t][9] >> 16, ly.ANCHOR)
                    if mask & ly.JUMP:
                        break
                self.assertEqual(pilot.phase, "bank")
                self.assertTrue(hit+40 < pilot.release < end and p[1] < ay and p[2] > az)
                keys = {t: (k[0], k[1] & ~ly.JUMP, *k[2:]) for t, k in keys.items()}
            with self.assertRaises(RuntimeError):
                ly.verify_arc(keys, pos, anchor, hit, end)

    @unittest.skipUnless((EVIDENCE/"five-lum-fresh-__2bdxm5").is_dir(), "Learn_10 control unavailable")
    def test_shaft_control_scaled_only_by_origin(self):
        path, = (EVIDENCE/"five-lum-fresh-__2bdxm5").glob("*.movement.log")
        pilot = ly.Pilot(1)
        pilot.change(11339, "chimney")
        with path.open() as stream:
            for line in stream:
                row = line.split()
                t = int(row[1])
                if row[2:5] != ["2", "2", "Learn_10"] or t < 11339:
                    continue
                pos = tuple(map(float, row[11:14]))
                if t == 11339:
                    origin = pos
                point = tuple(a+b-c for a, b, c in zip(ly.EXIT[-1][1:], pos, origin))
                mask = pilot.navigate(frame(t, point, int(row[7])), int(row[10]) >> 16, None)
                self.assertIsNone(pilot.stop)
                if pilot.phase == "upper":
                    break
        self.assertEqual((pilot.phase, mask), ("upper", ly.UP))
        self.assertTrue({114, 106, 4} <= pilot.shaft_clips)


class Retail(unittest.TestCase):
    @unittest.skipUnless((ROOT/"patched/local.json").exists(), "PC installation unavailable")
    def test_supported_waypoints_climb_and_shaft(self):
        d = read_level(levels(), "Bast_22/Bast_22.sna")
        w, ptr = cage_readers(d)

        def faces(mesh, group):
            obj = ptr(ptr(mesh+20)+4*group)
            for j in range(w(obj+4) & 65535):
                indices = struct.unpack_from("<3H", d, ptr(obj+8)+6*j)
                yield tuple(struct.unpack_from("<3f", d, ptr(mesh)+12*i) for i in indices)

        # Check actual indexed floors, not the overlaid bridge roof or water.
        floor = [tri for mesh, groups in ((0x29bf0, (4, 10)), (0x48438, (2,)), (0x461fc, (2,)),
                                          (0x4c690, (7, 22, 23, 27)), (0x388f0, (4,)),
                                          (0x3a45c, (5,)), (0x3efa0, (2,)))
                 for group in groups for tri in faces(mesh, group)]

        def surfaces(triangles, x, y):
            for a, b, c in triangles:
                u, v = b[0]-a[0], b[1]-a[1]
                r, s = c[0]-a[0], c[1]-a[1]
                det = u*s-v*r
                if not det:
                    continue
                i = ((x-a[0])*s-(y-a[1])*r)/det
                j = ((y-a[1])*u-(x-a[0])*v)/det
                if min(i, j, 1-i-j) >= -.001:
                    yield det, a[2]*(1-i-j)+b[2]*i+c[2]*j

        def supported(x, y, z):
            return any(det > 0 and abs(h-z) < .7 for det, h in surfaces(floor, x, y))

        # A supported floor also runs underneath two slanted posts. Bound
        # their full projections, excluding the overhead crosspieces.
        posts = [p for tri in faces(0x4771c, 1) if min(v[2] for v in tri) < -46 for p in tri]
        west, east = min(p[0] for p in posts), max(p[0] for p in posts)
        south = min(p[1] for p in posts)
        for start, legs in ((START, ly.RETURN), (ly.SHELF, ly.BRIDGE), (ly.BANK, ly.EXIT),
                            ((152.55, -196.6, -9.77), (("top", 152.5, -212, -9.77),
                                                       ("contact", 152.5, -216, -10.65)))):
            for _, *end in legs:
                steps = math.ceil(math.dist(start, end)*2)
                for i in range(steps+1):
                    point = tuple(a+(b-a)*i/steps for a, b in zip(start, end))
                    self.assertTrue(supported(*point), point)
                    if west-1.2 <= point[0] <= east+1.2 and point[2] < -45:
                        self.assertLess(point[1], south-1.2, point)
                start = end
        self.assertFalse(supported(152.3, -149.5, -29.6))
        self.assertEqual(w(ptr(ptr(0x5326c)+12)) >> 16, 0x40)
        self.assertTrue(all(160 < x < 167 and -116 < y < -113 for tri in faces(0x4c690, 24)
                            for x, y, z in tri))
        wall = [[(x, z, y) for x, y, z in tri] for tri in faces(0x4c690, 24)]
        for x, y, z in ((163.829, -114.568, -46.548), (163.84, -114.473, -48.03),
                        (161.8, -115.9, -30.15)):
            (_, face_y), = surfaces(wall, x, z)
            self.assertAlmostEqual(face_y-y, 1, delta=.15)
        (_, roof), = surfaces(faces(0x4c690, 5), 161.8, -115.9)
        self.assertTrue(-22.2 < roof < -21.7)
        self.assertFalse(supported(158.2, -118.5, -27.94))
        # o4epoiu0's stationary P2 and the route into the bridge opening.
        landing = (155.642883, -118.905579, -27.9309521)
        self.assertTrue(supported(*landing))
        self.assertTrue(supported(152.2, -123.77, -27.93))
        for std, uid, name in ((0x8b6d, 33, b"OLP_EntreDeux_Final"), (0xa84d, 43, b"OLP_lum_grapin_Ly"),
                               (0x8ee1, 34, b"OLP_FinDeMap")):
            self.assertEqual(w(std+8)+1, uid)
            self.assertTrue(d.startswith(name+b"\0", std+80))
        matches(d, 0xab1a7, (0, 0), (1, 10), (0, 11), (12, 1), (0, 12), (0, 8),
                (2, 11), (2, 12), (0, 12), (11, 61), (12, 1))


class Receipts(unittest.TestCase):
    def test_p2_only_and_earned_release(self):
        # Deliberately small isolated fixture, independent of the pilot.
        trace = Path("host.trace")
        calls = [(390, 34, 1, "PORTAL_RANGE_SEAT", 2), (282, 43, 2, "eCond_HitByCollider", 1)]
        for t in range(393, 396):
            calls.extend([(t, 34, 1, "eCond_Alw_IsMine", 1),
                          (t, 34, 1, "eProc_SetPersoAbsolutePosition", -1)])
        edges = [(265, 65539, 5, 5, 0, 1, 2),
                 (280, 65539, 5, 5, 0, 2, 4), (280, 65539, 5, 5, 0, 4, 3),
                 (282, 43, 9, 33, 1, 1, 2), (343, 43, 9, 33, 1, 2, 1),
                 (394, 65540, 0, 15, 0, 3, 9)]
        logs = {"shot.log": [f"SHOT Bast_22 {t} {event} 2 9 0 2 2 1 {label}".split()
                             for t, event, label in ((265, "ALLOC", "projectiles Alw_Projectile_"),
                                                     (340, "RELEASE", "_ _"))],
                "host.impact.log": [f"IMPACT Bast_22 {t} 43 9 33 {event} 10 2 1".split()
                                    for t, event in ((280, "GWRITE"), (282, "GREAD"))],
                "host.movement.log": [], "*.world.log": []}
        keys = {}
        for t in range(11, 391):
            mask = 17 if 235 <= t < 250 or 340 <= t < 352 else 33 if 260 <= t < 270 else 1
            clip = 66 if 280 <= t < 310 else 65 if 310 <= t < 340 else 99
            keys[t] = (0, mask, 0, 0, 0, 1, 0, 0, 0, clip << 16)
            y = -143-.2*(t-280)-1.33*max(t-350, 0)
            z = -30+min(5, max(0, t-235)*.2) if t < 280 else -33+abs(310-t)*.25
            logs["*.world.log"].append(f"STATE {t} 154 -123 -47 1 152 {y} {z}".split())
            if t in (389, 390):
                logs["*.world.log"].append(f"EXTRA {t} 12 91 -85 -16 12 30 91 -85 -16 12 30".split())
            if t in (265, 280, 282):
                logs["*.world.log"].append(["WORLD", str(t), *WORLD])
            if 235 <= t <= 341:
                logs["host.movement.log"].append(
                    f"MOVE1 {t} 2 2 Bast_22 {mask} 29439 {mask} 767 {int(t==235)}".split())

        def verify():
            return ly.verify_departure(trace, edges, calls, keys, 10, 390, 392, 395)

        with patch.object(ly, "records", side_effect=lambda run, name: logs[name]):
            self.assertEqual(verify()["release"], 340)
            for r, index in ((logs["host.impact.log"][0], 8), (logs["shot.log"][1], 8),
                             (logs["host.movement.log"][0], 3)):
                saved, r[index] = r[index], "1"
                with self.assertRaises(RuntimeError):
                    verify()
                r[index] = saved
            calls[0] = (390, 34, 1, "PORTAL_RANGE_SEAT", 1)
            with self.assertRaises(RuntimeError):
                verify()
