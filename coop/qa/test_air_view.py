"""Offline component and rejection tests. No game, replay recording or proof output."""
from dataclasses import replace
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

from net import server
from qa import air_pixels, air_view as view, whale_air as bank


class Publication(unittest.TestCase):
    def test_floor_full_zero_generation_and_order(self):
        state = {"STATE": []}
        self.assertTrue(view.published(state, 300))
        self.assertFalse(view.published(state, 299.99))
        for n in (0, 49, 50, 299):
            group = ["0"]*4 + ["2", "2", str(n), "300"] + ["0"]*8
            packet = dict(AIRDATA=group, STATE=[])
            self.assertTrue(view.published(packet, n+.99))
            self.assertFalse(view.published(packet, 300))
            self.assertFalse(view.published(dict(STATE=[], AIRDATA=group), n))
            for i in (0, 4, 5, 6, 7, 11):
                bad = group[:]
                bad[i] = "5"
                self.assertFalse(view.published(dict(AIRDATA=bad, STATE=[]), n))


class DisplayWindow(unittest.TestCase):
    """In-memory signals after T96's native ledger and bank checks."""
    def setUp(self):
        self.visit = dict(entry=429, surface=841, full=851, again=969, depletion=2218)
        self.frames, self.water, self.events = {}, {}, []
        points = 300
        for t in range(1, 2151):
            self.water[t, 1] = [0, 0, 0]
            self.water[t, 2] = [1, 1, 0] if t >= 429 else [0, 0, 0]
            key = "513" if 475 <= t < 616 else "17" if 616 <= t < 841 else "0"
            frame = dict(KEYS=["0", key], WORLD=["12", "12"], LIFE=["0", "0"])
            if t == 430 or 495 <= t < 841 or t >= 969:
                op, delta = "F106", bank.f32(-.24)
            elif t == 431 or 841 <= t <= 852:
                op, delta = "P382_SURFACE", 8
            else:
                op = None
            if op:
                result = min(300, bank.f32(points+delta))
                self.events.append(bank.Air(t, 2, 65537, 5, 0, op, points, delta, result))
                points = result
                if points < 50:
                    self.events.append(bank.Air(t, 2, 65537, 5, 0, "F102_LOW", points, 0, points))
            if points < 300:
                frame["AIRDATA"] = ["0"]*4 + ["2", "2", str(int(points)), "300"] + ["0"]*8
            frame["STATE"] = "0 0 0 1 1 2 -40".split()
            self.frames[t] = frame

    def window(self, events=None):
        return view.display_window(bank, self.frames, self.water,
                                   self.events if events is None else events, self.visit)

    def test_transient_not_counted_as_dive_or_clear_and_low_starts_below_50(self):
        air, meta = self.window()
        replay = view.Replay({}, self.frames, air, meta)
        self.assertEqual(len(air), 1539)
        for t, phase, points in ((429, "dry", None), (430, "transient", 299), (431, "dry", None),
                                 (494, "dry", None), (495, "dive", 299), (840, "dive", 216),
                                 (850, "dive", 296), (851, "clear", None), (968, "clear", None),
                                 (969, "again", 299), (2009, "again", 50), (2010, "low", 49),
                                 (2150, "low", 16)):
            self.assertEqual((replay.phase(t), air.get(t)), (phase, points), t)
        self.assertEqual(meta["last"], 2150)

    def test_missing_native_steps_even_when_floor_unchanged(self):
        for tick in (430, 431, 496, 842, 970):
            with self.subTest(tick=tick), self.assertRaises(ValueError):
                self.window([e for e in self.events if e.t != tick])
        extra = replace(self.events[0], t=890)
        with self.assertRaises(ValueError):
            self.window(sorted(self.events+[extra], key=lambda e: e.t))

    def test_low_requires_exact_onset_and_matching_post_debit_warnings(self):
        for tick in (2010, 2085, 2150):
            with self.subTest(tick=tick), self.assertRaisesRegex(ValueError, "LOW AIR"):
                self.window([e for e in self.events if e.op != "F102_LOW" or e.t != tick])
        stale = self.events[-1]
        with self.assertRaisesRegex(ValueError, "LOW AIR"):
            self.window(self.events[:-1]+[replace(stale, a=stale.a+.24, c=stale.c+.24)])

    def test_private_transient_clear_life_water_and_controls(self):
        for tick in (430, 431, 850, 851, 968, 969, 2010):
            with self.subTest(tick=tick), patch.dict(self.frames[tick]), self.assertRaises(ValueError):
                frame = self.frames[tick]
                if "AIRDATA" in frame:
                    del frame["AIRDATA"]
                else:
                    frame["AIRDATA"] = self.frames[430]["AIRDATA"]
                self.window()
        for tag, value in (("KEYS", ["1", "513"]), ("LIFE", ["2", "10"]), ("WORLD", ["12", "0"])):
            with patch.dict(self.frames[505], {tag: value}), self.assertRaises(ValueError):
                self.window()
        with patch.dict(self.water, {(2010, 2): [0, 0, 0]}), self.assertRaises(ValueError):
            self.window()
        for key in ("513", "17"):
            with self.subTest(key=key), patch.dict(self.frames), self.assertRaises(ValueError):
                for t, f in self.frames.items():
                    if f["KEYS"][1] == key:
                        self.frames[t] = dict(f, KEYS=["0", "0"])
                self.window()


class Transport(unittest.IsolatedAsyncioTestCase):
    async def test_real_peer_batch_private_delta_and_release(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"world.txt"
            outputs = {1: bytearray(), 2: bytearray()}
            route = view.Visit()
            seats, peers = server.LiveSeats(2), {}
            stream = server.Stream(path)
            baseline = server.LiveBaseline(route)
            with view.observe(outputs):
                for seat in view.SEATS:
                    link = Mock()
                    link.is_closing.return_value = False
                    link.get_write_buffer_size.return_value = 0
                    peer = server.Peer(peers, seats, baseline, stream)
                    peer.connection_made(link)
                    peer.data_received(b"JOIN\n")
                    peer.data_received(b"CLAIM\nROSTER\nGENERATIONS\nACTIVE\nHEALTH\nSCENES\n"
                                       b"GATES\nDETAILS\nWREF\nTIMED\nAIRHUD 1\nINPUTT 1 0 0\n")
                    self.assertEqual(peer.slot, seat)
            packets = {}
            for t in (1, 2):
                air = "AIRDATA 1 0 0 0 0 2 2 49 300 0 0 0 0 0 0 0 0\n" if t == 1 else ""
                packets[t] = (f"LIFE {t} 0 0\nSCENE {t} 0\nMAXHP {t} 30 30\nOWNERS {t} 1 2 0 0\n"
                              f"{air}EGATE {t} 0\nSTATE {t} 1 2 3 1 4 5 6\n"
                              f"WORLD {t} 12 12 1 0 18,World,Levelwhale_05,78,0,0,0,0,0\n").encode()
            path.write_bytes(b"".join(packets.values()))
            for peer in peers.values():
                peer.batch = bytearray()
                peer.level_record = route.record
                peer.write(route.record)
            for row in stream.poll():
                baseline.observe(*row)
                for peer in peers.values():
                    peer.send(*row)
            replay = view.Replay(packets, {}, {1: 49}, {})
            path = Path(tmp)/"wire"
            for seat, peer in peers.items():
                peer.flush_batch()
                data = outputs[seat]
                self.assertNotIn(b"TOKEN", data)
                self.assertNotIn(b"NAME ", data)
                self.assertNotIn(b"AIRDATA", data)
                path.write_bytes(data)
                readings, refs = view.wire(path, seat, replay)
                self.assertEqual(readings, {1: None if seat == 1 else 49, 2: None})
                self.assertEqual(refs, 1)
            air = b"AIR 1 2 2 2 49 300\n"
            for old, new in ((air, b""), (air, air+air), (air, b"AIR 1 2 2 3 49 300\n"),
                             (b"AIRHUD 1 2 2\n", b""), (b"TIMED 1\n", b""),
                             (b"GENERATIONS 1 2 0 0\nTIMED 1\n", b"TIMED 1\nGENERATIONS 1 2 0 0\n"),
                             (air, b"AIR 1 2 1 2 49 300\n"), (air, b"AIR 1 1 2 2 49 300\n"),
                             (b"WREF 2 1 ", b"WREF 2 0 "), (b"ACTIVE 1 3", b"ACTIVE 1 1"),
                             (b"AIRHUD 1 2 2", b"AIRHUD 1 1 2"), (b"SCENE 1 0", b"SCENE 1 1"),
                             (b"STATE 2 ", b"AIR 2 2 2 2 49 300\nSTATE 2 "),
                             (air, packets[1].splitlines(keepends=True)[4]+air)):
                with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                    path.write_bytes(outputs[2].replace(old, new))
                    view.wire(path, 2, replay)
            for bad in (outputs[1]+air, outputs[1].replace(b"STATE 1 ", air+b"STATE 1 ")):
                with self.assertRaises(ValueError):
                    path.write_bytes(bad)
                    view.wire(path, 1, replay)


TRACE = """GliGL3: GPU OpenGL 3.3
APPLY 7 2 10 12 5 0 0 0 0
VIEW 1 2 0 1 1 0 0 0 1 2 3
CAMERA 4 7 2 3 0 3 1 2
VIEWPORT 1 1920 1080
HUD 1 0 -1 0 195 246 300 48 AIR 50 OF 300
APPLY 8 2 10 12 5 0 0 0 0
VIEW 2 2 0 1 1 0 0 0 1 2 3
CAMERA 4 8 2 3 0 3 1 2
Frame 1240 context=00010001 dimensions=1440x810
HUD 2 0 -1 0 195 246 300 48 LOW AIR 49 OF 300
APPLY 9 2 10 12 5 0 0 0 0
VIEW 3 2 0 1 1 0 0 0 1 2 3
CAMERA 4 9 2 3 0 3 1 2
Frame 1241 context=00010001 dimensions=1440x810
APPLY 10 2 10 12 5 0 0 0 0
VIEW 4 2 0 1 1 0 0 0 1 2 3
CAMERA 4 10 2 3 0 3 1 2
Frame 1242 context=00010001 dimensions=1440x810
"""


class NativePass(unittest.TestCase):
    def parse(self, text):
        frames = {t: dict(WORLD=["12", "10", "5"], STATE="0 0 0 1 1 2 3".split()) for t in range(7, 11)}
        return view.passes(map(str.split, text.splitlines()), 2, frames, {7: 50, 8: 49, 9: None, 10: None})

    def test_flip_is_previous_draw_not_current_apply_or_hud_ordinal(self):
        _, shots, viewport = self.parse(TRACE)
        self.assertEqual(viewport, (1920, 1080))
        self.assertEqual([(n, d.tick, d.points, d.frame) for n, (d, _) in shots.items()],
                         [(1240, 7, 50, 1), (1241, 8, 49, 2), (1242, 9, None, 0)])

    def test_flip_cannot_be_reassigned_to_a_later_hud(self):
        flip = next(r for r in TRACE.splitlines(keepends=True) if "1240" in r)
        misplaced = TRACE.replace(flip, "").replace("APPLY 9", flip+"APPLY 9")
        with self.assertRaisesRegex(ValueError, "flip boundary"):
            self.parse(misplaced)

    def test_wrong_lease_camera_placement_hp_ordinal_text_clip_or_context(self):
        for old, new in (("4 8 2", "5 8 2"), ("4 8 2", "4 7 2"), ("3 1 2", "3 1 1"),
                         ("8 2 10", "8 1 10"), ("2 10 12", "2 12 10"), ("1 2 3\n", "1 2 9\n"),
                         ("195 246", "195 180"), ("300 48", "2300 48"), ("HUD 2", "HUD 1"),
                         ("LOW AIR", "AIR"), ("AIR 50", "AIR 49"), ("OF 300", "OF 301"),
                         ("00010001", "00000000"), ("1241", "1240")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                self.parse(TRACE.replace(old, new))

    def test_no_missing_duplicate_or_lingering_submission(self):
        hud = next(r for r in TRACE.splitlines(keepends=True) if "LOW AIR" in r)
        stale = hud.replace("HUD 2", "HUD 3")
        for data in (TRACE.replace(hud, ""), TRACE.replace(hud, hud+stale), TRACE+stale):
            with self.assertRaises(ValueError):
                self.parse(data)

    def test_missing_pixels_or_stale_ink_fail_closed(self):
        with self.assertRaises(ValueError):
            air_pixels.bitmap(b"BM", 320, 240)
        with self.assertRaisesRegex(ValueError, "Unexpected status ink"):
            air_pixels.check_clear(bytes(54)+b"\x83\xe0\xff\xff"*(320*240), (320, 240))
        with patch.object(air_pixels, "glyphs", return_value=(32, 24, bytes([255])*(32*24))):
            with self.assertRaisesRegex(ValueError, "Backbuffer differs"):
                air_pixels.check_text(bytes(54+4*320*240), (320, 240), (320, 240),
                                      (10, 50, 32, 24), "AIR 50 OF 300", 18)


if __name__ == "__main__":
    unittest.main()
