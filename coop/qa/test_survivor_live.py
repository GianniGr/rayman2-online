"""Offline evidence checks: synthetic journals and read-only archived controls."""
from dataclasses import replace
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from qa import survivor_live as s


OLD = {i: (1 << 40)+i for i in s.SEATS}
NEW = {i: 20+i for i in s.SEATS}
EPOCH = 0xfedcba9876543210
EXIT = s.BASE+4100
SHORT = s.GATE.parent/"diagnostic-survivor-w1r_f7n5"
FIXED = s.GATE.parent/"diagnostic-survivor-med3m9g8"
GUEST = s.GATE.parent/"diagnostic-survivor-3y_bowfm"


def block(seat):
    rows = tuple((i, 26 if i == 2 else 28 if i == seat else 30, 30, 110, 26 if i == 2 else 12)
                 for i in s.SEATS)
    return s.health.Health(15, 15, EPOCH, rows[0][1:], rows)


def journal(seat):
    values = block(seat)
    lines = []
    for step, tag, slot, h in ((700, "DEATH_POSITIVE", 2, 28), (1300, "PLACEMENT", 2, 28),
                               (2000, "DEATH_POSITIVE", 2, 26), (2600, "PLACEMENT", 2, 26),
                               (3860, "DEATH_POSITIVE", seat, 28)):
        lines.append(f"OHP1 {tag} Learn_30 {step} {slot} {slot} {OLD[slot]} {h} 30 110 12")
    for name, slots, leases in (("EXIT Learn_30 4099", (0, 1, 2, 3, 4), OLD),
                                ("ENTRY Learn_31 0", (0, 2, 3, 4), NEW)):
        for i in slots:
            data = values.rows[i-1][1:] if i else values.fixed
            lines.append(f"OHP1 {name} {i} {i} {leases.get(i, 0)} "+" ".join(map(str, data)))
    return "\n".join(lines)+"\n"


class Journals(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)

    def check(self, text, seat=3, health=None):
        (self.folder/"survey.log").write_text(text)
        return s.samples(self.folder, health or block(seat), EXIT, seat, OLD, NEW)

    def test_dead_template_and_dead_guest_have_their_own_pre_zero_row(self):
        for seat in (1, 3):
            events = self.check(journal(seat), seat)
            self.assertEqual(events[-1], (EXIT-240, (28, 30, 110, 12)))
            self.assertEqual(events[1][1], (26, 30, 110, 12))
            self.assertEqual(block(seat).rows[1], (2, 26, 30, 110, 26))

    def test_reject_unmatched_rebound_late_or_borrowed_health(self):
        text = journal(3)
        for old, new in (("DEATH_POSITIVE", "DEATH_ZERO"), ("1300 2", "1299 2"),
                         ("3860 3 3", "3860 3 2"), (str(OLD[3]), "3"),
                         ("4099 0", "4100 0"), ("4099 3 3", "4099 3 4"),
                         ("ENTRY Learn_31 0 2", "HELD Learn_31 0 2"),
                         ("ENTRY Learn_31 0 3", "UNMATCHED Learn_31 0 3"),
                         ("ENTRY Learn_31 0 4", "ENTRY Learn_31 1 4"),
                         ("2 2 22 26", "2 2 22 28"), ("3 3 23 28", "3 3 23 26"),
                         ("23 28 30 110 12", "23 28 30 110 28")):
            self.assertIn(old, text)
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.check(text.replace(old, new, 1))
        with self.assertRaises(ValueError):
            self.check(text+"OHP1 BIND Learn_31 2 3 3 23 28 30 110 12\n")
        with self.assertRaises(ValueError):
            self.check(text, health=replace(block(3), continuation=11))

    def test_reject_even_internally_consistent_equal_or_default_health(self):
        b = block(3)
        for h in (12, 26, 30):
            rows = (*b.rows[:2], (3, h, 30, 110, 12), b.rows[3])
            with self.subTest(h=h), self.assertRaises(ValueError):
                text = "\n".join(line.replace(" 28 30", f" {h} 30") if " 3 3 " in line else line
                                 for line in journal(3).splitlines())+"\n"
                self.check(text, health=replace(b, rows=rows))

    def test_dead_fixed_live_readback_is_zero_only_before_transfer(self):
        inventory = list(range(52))

        def survey(level, phase, h):
            cells = "".join(f"CELL {i} {v}\n" for i, v in enumerate(inventory[7:]))
            live = "".join(f"HEALTH {i+1} 1 {2-i} {h} 30 110\n" for i in range(3))
            return f"SURVEY {level} {phase}\n"+cells+live

        log = journal(1).splitlines(keepends=True)
        text = (survey(s.SOURCE, "RESTORED", 12)+"".join(log[:5])+survey(s.SOURCE, "DEPARTURE", 0)
                +"".join(log[5:])+survey(s.TARGET, "ENTRY", 28))

        def verify(data):
            self.check(data, 1)
            s.readback(self.folder, 1, block(1), inventory)

        verify(text)
        for old, new in (("2 0 30 110", "2 28 30 110"), ("2 28 30 110\nHEALTH", "2 0 30 110\nHEALTH"),
                         ("CELL 30 37", "CELL 30 36"), ("Learn_31 ENTRY", "Learn_31 RESTORED")):
            self.assertIn(old, text)
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(text.replace(old, new))

    def test_native_poll_must_agree_with_relay_and_cp2_clock(self):
        path = self.folder/"native.input.log"
        lines = "POLL 300 2 7 2 1 0 OK 0\nFRAME 350 5085\n"

        def verify(text):
            path.write_text(text)
            with patch.object(s, "END", s.BASE+1):
                return s.polls(self.folder, {2: s.deque([(280, s.BASE, (7, 2, 1))])})

        self.assertEqual(verify(lines), {(5085, 2): (7, 2, 1)})
        for old, new in (("5085", "1"), ("350", "299"), ("300", "270"), ("7 2 1", "7 2 4")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(lines.replace(old, new))

    def test_owned_age_starts_at_first_poll_and_survives_an_open_failure(self):
        data = ("FRAME 250 5085\nPOLL 300 1 7 1 0 0 OK 0\nFRAME 350 5086\n"
                "POLL 400 1 0 0 0 1 OPEN 13\nFRAME 450 5087\n"
                "POLL 500 1 7 1 0 2 OK 13\nFRAME 550 5088\n"
                "POLL 600 1 8 1 0 0 OK 0\nFRAME 650 5089\n")

        def verify(text, ns=280):
            (self.folder/"native.input.log").write_text(text)
            with patch.object(s, "END", 5089):
                return s.polls(self.folder, {1: s.deque([(ns, 5085, (7, 1, 0)), (560, 5088, (8, 1, 0))])})

        self.assertEqual(verify(data)[5088, 1], (7, 1, 0))
        for old, new in (("2 OK 13", "0 OK 13"), ("2 OK 13", "1 OK 13"), ("8 1 0 0", "8 1 0 3")):
            with self.subTest(old=old, new=new), self.assertRaisesRegex(ValueError, "native age"):
                verify(data.replace(old, new))
        with self.assertRaisesRegex(ValueError, "commit clock"):
            verify(data, ns=249)

    def test_only_the_placement_poll_can_expire_early_until_replaced(self):
        data = ("POLL 300 2 7 2 0 0 OK 0\nFRAME 350 5085\n"
                "POLL 400 2 7 2 0 15 EXPIRED 0\nFRAME 450 5086\n"
                "POLL 500 2 7 2 0 15 EXPIRED 0\nFRAME 550 5087\n"
                "POLL 600 2 8 2 0 0 OK 0\nFRAME 650 5088\n")

        def verify(text, placed=(5085,), ns=570):
            (self.folder/"native.input.log").write_text(text)
            with patch.object(s, "END", 5088):
                return s.polls(self.folder, {2: s.deque([(280, 5084, (7, 2, 0)),
                                                         (ns, 5085, (8, 2, 0))])}, placed)

        self.assertEqual(verify(data)[5087, 2], "EXPIRED")
        for old, new in (("400 2 7", "400 2 8"), ("400 2 7 2", "400 2 7 1"),
                         ("0 15 EXPIRED", "1 15 EXPIRED"), ("15 EXPIRED", "2 OK"),
                         ("15 EXPIRED", "14 EXPIRED"), ("EXPIRED 0", "EXPIRED 5")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(data.replace(old, new, 1))
        with self.assertRaises(ValueError):
            verify(data, ())
        with self.assertRaises(ValueError):
            verify(data, ns=480)

    def test_one_listener_two_processes_no_cold_or_wipe_substitute(self):
        traces = [Path("a.trace"), Path("b.trace")]
        events = [["a.trace", "Learn_30", str(EPOCH), "5084", "0 1 2", None, "a"*32],
                  ["b.trace", "Learn_31", str(EPOCH), str(EXIT), "10 1 2", f"{EXIT}:04030201", "b"*32]]
        (self.folder/"maps.txt").write_text(f"5085 Learn_30\n{EXIT+1} Learn_31\n")

        def verify(data):
            (self.folder/"launches.jsonl").write_text("\n".join(map(json.dumps, data)))
            s.launches(self.folder, traces, EXIT, b"\1\2\3\4", EPOCH)

        verify(events)
        for index, value in ((1, "Learn_30"), (2, str(EPOCH+1)), (3, "0"), (4, "0 1 2"),
                             (5, None), (6, "a"*32)):
            other = events[1].copy()
            other[index] = value
            with self.subTest(index=index), self.assertRaises(ValueError):
                verify([events[0], other])
        with self.assertRaises(ValueError):
            verify([events[0], *events])

    def test_socket_requires_timed_sample_and_live_other_seats_timer(self):
        first = s.BASE+1
        prefix = ("ID 2\nINPUTT 1 0 0\nTIMED 1\nROSTER 15\n"
                  "NAME 1 Player 1\nNAME 2 Player 2\nNAME 3 Player 3\nNAME 4 Player 4\nGENERATIONS 1 2 3 4\n"
                  "HEADING 1\nLEVEL 5085 Learn_30 0 1 2\n")
        frames = {}
        for t in range(first, first+3):
            entering, moving = t == first+2, t == first+1
            if entering:
                prefix += f"LEVEL {t} Learn_31 10 1 2\n"
            frame = wire((30, 26, 28 if entering else 0, 30), 0 if entering else 4, 6)
            frame["SAMPLES"] = ("0 0 2 2 0 0 0 0" if moving else "0 0 0 0 0 0 0 0").split()
            frame["KEYS"][1] = str(int(moving))
            frame.update(SCENE=["0"], EGATE=["0"], CREDIT=["0", "0", "-1"])
            frames[t] = frame
            peer = dict(frame, ACTIVE=["15"], SAMPLE=["2" if moving else "0"],
                        LIFE=["0", "0"] if entering else ["4", "6"])
            for kind in ("LIFE", "CREDIT", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS", "ACTIVE",
                         "SAMPLE", "STATE", "WORLD"):
                prefix += f"{kind} {t} "+" ".join(peer[kind])+"\n"
            if t == first:
                prefix += "INPUTT 2 1 5085 16385\n"
        received = {2: {1: (0, 0, 0), 2: (first, 1, first)}}
        commits = {(2, 2): (first, 2, 1)}
        polls = {(first, 2): (1, 0, 0), (first+1, 2): (2, 2, 1), (first+2, 2): (1, 0, 0)}

        def verify(text):
            (self.folder/"p2.log").write_text(text)
            with patch.object(s, "END", first+2):
                s.socket(self.folder, 2, frames, first+1, {first: (0, 1, 0, 0)}, polls, (received, commits))

        verify(prefix)
        for old, new in (("4 6\n", "4 0\n"), ("10 1 2", "10 1 3"), ("16385", "16386"),
                         ("SAMPLE 5086 2", "SAMPLE 5086 0"), ("WORLD 5087 30 26", "WORLD 5087 30 12"),
                          ("MAXHP 5087 30 30", "MAXHP 5087 30 40"), ("GENERATIONS 1 2", "GENERATIONS 1 5"),
                          ("NAME 2 Player 2\n", "")):
            self.assertIn(old, prefix)
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(prefix.replace(old, new))
        # Matching host and client omissions cannot hide an eligible read.
        with patch.dict(frames[first+1], SAMPLES=["0"]*8, KEYS=["0"]*12), self.assertRaisesRegex(
                ValueError, "sample reply"):
            verify(prefix.replace("KEYS 5086 0 1", "KEYS 5086 0 0").replace("SAMPLE 5086 2", "SAMPLE 5086 0"))
        with patch.dict(polls, {(first+2, 2): (2, 2, 1)}), self.assertRaisesRegex(ValueError, "Unbound"):
            verify(prefix)
        with patch.dict(polls, clear=True), self.assertRaisesRegex(ValueError, "Missing P2 native poll"):
            verify(prefix)
        received[2][2] = (first, 0, first)
        commits[2, 2] = (first, 2, 0)
        polls[first+1, 2] = (2, 2, 0)
        neutral = prefix.replace("KEYS 5086 0 1", "KEYS 5086 0 0").replace("1 5085 16385", "0 5085")
        with patch.dict(frames[first+1], SAMPLES=["0"]*8, KEYS=["0"]*12), patch.object(s, "END", first+2):
            (self.folder/"p2.log").write_text(neutral.replace("SAMPLE 5086 2", "SAMPLE 5086 0"))
            with self.assertRaisesRegex(ValueError, "sample reply"):
                s.socket(self.folder, 2, frames, first+1, {first: s.IDLE}, polls, (received, commits))

    def test_delayed_turn_needs_both_clocks_live_owner_and_exact_reply(self):
        first = s.BASE+1

        def verify(delay=43, since_write=9, *, arrival=False, lease=2, dead=False, mute=False):
            src = first+int(arrival)
            read = src+delay
            tick = first if arrival else read
            stop = max(read, tick+1)
            at = read-since_write
            lines = ["ID 2", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15",
                     *(f"NAME {i} Player {i}" for i in s.SEATS), "GENERATIONS 1 2 3 4", "HEADING 1"]
            frames, native = {}, {}
            for t in range(first, stop+1):
                if t in (first, tick+1):
                    lines.append(f"LEVEL {t} "+("Learn_30 0 1 2" if t == first else "Learn_31 10 1 2"))
                ack = t == read and not (dead or mute)
                native[t, 2] = (2, 2, 9) if t == read else (1, 0, 0)
                f = frames[t] = wire((30, 26, 30, 30), 2 if t == read and dead else 0)
                f["KEYS"][1] = "9" if ack else "0"
                if ack:
                    f["SAMPLES"][2:4] = ["2", "2"]
                peer = dict(f, LIFE=f["LIFE"][:2], ACTIVE=["15"], SAMPLE=[f["SAMPLES"][3]])
                lines.extend(f"{k} {t} "+" ".join(peer[k]) for k in s.CHANNELS if k in peer)
                if t == src:
                    lines.append(f"INPUTT 2 9 {src} 16385")
            (self.folder/"p2.log").write_text("\n".join(lines)+"\n")
            received = {2: {1: (0, 0, 0), 2: (src, 9, at)}}
            commits = {(2, 2): (at, lease, 9)}
            with patch.object(s, "END", stop):
                s.socket(self.folder, 2, frames, tick, {src: (None, 9, None, None)}, native, (received, commits))

        verify()
        verify(45, 15)
        verify(15, 1, arrival=True)
        for bad in (dict(delay=46), dict(since_write=16), dict(since_write=0), dict(lease=1),
                    dict(dead=True), dict(mute=True), dict(delay=16, arrival=True)):
            with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "Unbound|sample reply"):
                verify(**bad)

    def test_neutral_final_clone_dispatch_is_not_an_extra_playing_step(self):
        trace = self.folder/"source.trace"
        trace.with_suffix(".heading.log").write_text("")
        base = 100
        frames = {t: wire((30, 26, 0, 30), 4, 4) for t in (101, 102, 103)}
        lines = [f"MOVE1 {t} {seat} {seat} Learn_30 0 29439 0 767 0 0 0 0 0\n"
                 for t in (1, 2, 3) for seat in (2, 3, 4) if (t, seat) != (2, 3)]

        def verify(data):
            trace.with_suffix(".movement.log").write_text(data)
            return s.axes(trace, s.SOURCE, base, 103, frames, 101)

        text = "".join(lines)
        verify(text)
        row = lines[-2]
        for repl in ("", row*2, row.replace("3 3 3", "2 3 3"), row.replace("30 0 29439", "30 1 29439"),
                     row.replace("3 3 3", "3 3 8"), row.replace("767 0", "767 0 1")):
            with self.subTest(row=repl), self.assertRaises(ValueError):
                verify(text.replace(row, repl))
        with patch.dict(frames[103], EXTRA=wire((30, 26, 28, 30))["EXTRA"]), self.assertRaises(ValueError):
            verify(text)


def wire(h, mask=0, timer=0):
    life = [mask, 0, 0, 0, 0]
    if mask:
        life[mask.bit_length()] = timer
    return dict(LIFE=list(map(str, life)), KEYS=["0"]*12, SAMPLES=["0"]*8,
                WORLD=[str(h[0]), str(h[1]), "0", "0"], MAXHP=["30", "30"],
                STATE="0 0 0 1 0 0 0".split(), EXTRA=f"12 0 0 0 {h[2]} 30 0 0 0 {h[3]} 30".split())


class Playback(unittest.TestCase):
    def test_paced_neutral_seats_do_not_mirror_the_drivers_turns(self):
        pilot = s.Pilot(1)
        previous = s.IDLE
        due = {i: [] for i in s.SEATS}
        for t in range(6000, 6012):
            current = (0, 9 if t == 6007 else 8 if t < 6009 else 0, 0, 0)
            with patch.object(pilot, "step", return_value=current):
                _, legacy = pilot.send(t, s.SOURCE, {}, previous)
                previous, sources = pilot.send(t, s.SOURCE, {}, previous, paced=True)
            if t in (6007, 6008, 6009):
                self.assertEqual(legacy, (t,)*4)
            for i, src in enumerate(sources, 1):
                if src is not None:
                    due[i].append(src)
        self.assertEqual(due, {1: [6001, 6007], 2: [6000, 6003, 6006, 6007, 6008, 6009],
                               3: [6002, 6008], 4: [6004, 6010]})

    @unittest.skipUnless(FIXED.is_dir(), "Needs the r20 fixed casualty capture")
    def test_fixed_casualty_after_delayed_controls(self):
        result = s.audit(FIXED)
        self.assertEqual(result["placements"], [6521, 7843])
        self.assertEqual([(r["seat"], r["hit"], r["death"], r["pre_zero"][0]) for r in result["falls"]],
                         [(2, 5816, 5921, 28), (2, 7138, 7243, 26), (1, 11157, 11262, 28)])
        self.assertEqual((result["portal"]["seat"], result["portal"]["trigger"], result["exit"]),
                         (2, 11387, 11538))
        self.assertEqual(result["arrival_hp"], (28, 26, 30, 30))
        self.assertEqual(result["arrival_ticks"], 1946)
        self.assertFalse(result["campaign_credit"])

    @unittest.skipUnless(GUEST.is_dir(), "Needs the r20 guest casualty capture")
    def test_original_guest_still_replays(self):
        result = s.audit(GUEST)
        self.assertEqual((result["casualty"], result["portal"]["seat"], result["exit"]), (3, 2, 11592))
        self.assertEqual(result["arrival_hp"], (30, 26, 28, 30))
        self.assertEqual(result["arrival_ticks"], 1892)
        self.assertFalse(result["campaign_credit"])

    def test_arrival_budget_measures_published_frames_including_release(self):
        s.arrival_window(11625, s.END)
        s.arrival_window(s.END-400, s.END)
        for tick, stop in ((11625, 11684), (11625, 11745), (s.END-399, s.END),
                           (11625, s.END-1), (11625, s.END+1)):
            with self.subTest(tick=tick, stop=stop), self.assertRaises(ValueError):
                s.arrival_window(tick, stop)

    def test_four_owned_arrival_pulses_and_releases(self):
        frames, first = {}, s.END-399
        pilot = s.Pilot(3)
        applied = {i: set() for i in s.SEATS}
        x = [0.]*4
        for t in range(first, s.END+1):
            f = frames[t] = wire((30, 26, 28, 30))
            f.update(SCENE=["0"], EGATE=["0"])
            for i in range(4):
                if 152+60*i <= t-first < 176+60*i:
                    applied[i+1].add(t)
                    f["KEYS"][i] = "1"
                    x[i] += .04
                f["SAMPLES"][2*i:2*i+2] = [str(i+1), str(t)]
            f["STATE"][0], f["STATE"][4] = map(str, x[:2])
            f["EXTRA"][1], f["EXTRA"][6] = map(str, x[2:])
            cmd = pilot.step(t, s.TARGET, f)
            self.assertEqual(cmd, tuple(int(t+2 in range(first+152+60*i, first+176+60*i)) for i in range(4)))
        self.assertTrue(all(d > .9 for d in s.pulses(frames, first, applied)))
        for offset, key, index, value in ((156, "KEYS", 0, "0"), (160, "KEYS", 2, "1"),
                                         (197, "SAMPLES", 0, "0"), (243, "SAMPLES", 3, "0"),
                                         (277, "EXTRA", 1, "10"), (375, "KEYS", 3, "1")):
            row = frames[first+offset][key]
            old, row[index] = row[index], value
            with self.subTest(at=offset), self.assertRaises(ValueError):
                s.pulses(frames, first, applied)
            row[index] = old
        for seat in s.SEATS:
            with patch.dict(applied, {seat: set()}), self.assertRaises(ValueError):
                s.pulses(frames, first, applied)

    def test_first_frame_and_late_drift(self):
        for seat in (3, 1):
            b = block(seat)
            hp = [r[1] for r in b.rows]
            before = hp.copy()
            before[seat-1] = 0
            frames = {t: wire(before, 1 << (seat-1), 6) if t <= EXIT else wire(hp)
                      for t in range(EXIT-1, s.END+1)}
            self.assertEqual(s.continuity(frames, EXIT, seat, b), tuple(hp))
            for t, f in ((EXIT, wire(hp)), (EXIT, wire([0]*4, 15)), (EXIT+1, wire(before)),
                         (EXIT+2, wire(hp, 2)), (s.END, wire([30]*4)), (s.END, wire([12]*4))):
                with patch.dict(frames, {t: f}), self.subTest(t=t), self.assertRaises(ValueError):
                    s.continuity(frames, EXIT, seat, b)

    def test_swamp_rearm_needs_two_real_mask_releases_and_lower_step(self):
        p = s.Pilot(3)
        f = wire((30, 30, 30, 30))
        f.update(SCENE=["0"], EGATE=["0"])
        f["STATE"] = "-99 269 2 1 -99 269 2".split()
        for t in (700, 2000):
            f["LIFE"][0] = "2"
            self.assertEqual(p.step(s.BASE+t, s.SOURCE, f), s.IDLE)
            f["LIFE"][0] = "0"
            self.assertEqual(p.step(s.BASE+t+600, s.SOURCE, f), s.IDLE)
        self.assertEqual(len(p.swamps), 2)
        self.assertEqual(p.returns, [s.BASE+1300, s.BASE+2600])
        with patch.object(p.climb, "step", return_value=(0, 18, 0, 0)):
            p.climb.reached["lower_step"] = EXIT-890
            command = p.step(EXIT-890, s.SOURCE, f)
            self.assertEqual(command[1], 18)
            self.assertTrue(command[2])
            f["LIFE"][0] = "4"
            self.assertEqual(p.step(EXIT-200, s.SOURCE, f), (0, 18, 0, 0))
        self.assertEqual(p.step(EXIT+1, s.TARGET, f), s.IDLE)

    def test_staggered_native_life_and_final_frozen_clock(self):
        p = SimpleNamespace(returns=[s.BASE+1300, s.BASE+2600], climb=SimpleNamespace(started=s.BASE+2700),
                            swamps=[s.Swamp(i, s.BASE+n) for i, n in ((2, 75), (2, 1375), (3, 3235))])
        events = [(s.BASE+t, (h, 30, 110, 12)) for t, h in ((700, 28), (2000, 26), (3860, 28))]
        frames, life = {}, []
        for t in range(1, 4101):
            h2 = 30 if t < 595 else 28 if t < 1895 else 26
            h3 = 30 if t < 3755 else 28
            if 700 <= t < 1300 or 2000 <= t < 2600:
                mask, h2, timer = 2, 0, ((1300 if t < 1300 else 2600)-t+59)//60
            elif t >= 3860:
                mask, h3, timer = 4, 0, (4460-min(t, 4099)+59)//60
            else:
                mask = timer = 0
            frames[s.BASE+t] = wire((30, h2, h3, 30), mask, timer)
            # Native action 1 is the ongoing wait (also on 60-tick samples).
            action = int(bool(mask))
            if t in (700, 2000, 3860):
                life.append(["DEATH", str(t-1), str(mask)])
            if t in (1300, 2600):
                life.append(f"RECOVER {t} 2 22 106 106".split())
                action = 2
            if t % 60 == 0 or t in (700, 1300, 2000, 2600, 3860):
                life.append(f"LIFE {t} {mask} {timer} 1 1 {action}".split())

        applied = {2: set(), 3: set()}
        for attempt, (dead, _) in zip(p.swamps, events):
            seat = attempt.course.index+1
            start, mouth, hit = attempt.start, dead-180, dead-105
            attempt.course.reached["mouth"] = mouth
            applied[seat].update(range(start+1, hit))
            for t in range(start, dead+1):
                if t <= mouth:
                    a, b = s.route.gate.CHECKPOINT, s.route.TUNNEL[-1][1:]
                    u = (t-start)/(mouth-start)
                else:
                    a, b = s.route.TUNNEL[-1][1:], (-132.47, 265.10, -14.30)
                    u = min(1, (t-mouth)/(hit-mouth))
                xyz = [str(x+(y-x)*u) for x, y in zip(a, b)]
                if seat == 2:
                    frames[t]["STATE"][4:] = xyz
                else:
                    frames[t]["EXTRA"][1:4] = xyz
                if t > hit:
                    for index in ([0, 5] if t == dead else [0, 5, 127]):
                        life.append(f"DEATH_VIEW {t-s.BASE} {seat} 22 {index}".split())

        def verify(trigger=EXIT-140):
            return s.casualties(frames, EXIT, p, events, life, applied, trigger)

        self.assertEqual(verify()[-1]["death"], EXIT-240)
        with self.assertRaises(ValueError):
            verify(EXIT-240)
        for at, field, i, bad in ((EXIT, "LIFE", 3, "6"), (EXIT-1, "LIFE", 0, "15"),
                                  (EXIT-30, "SAMPLES", 4, "3"), (EXIT-40, "KEYS", 2, "1"),
                                  (s.BASE+1300, "WORLD", 1, "30"), (s.BASE+2100, "LIFE", 0, "0")):
            values = frames[at][field]
            old, values[i] = values[i], bad
            with self.subTest(at=at), self.assertRaises(ValueError):
                verify()
            values[i] = old
        view = life.pop()
        with self.assertRaises(ValueError):
            verify()
        life.extend([view, ["DEATH", "4098", "4"]])
        with self.assertRaises(ValueError):
            verify()

    @unittest.skipUnless(SHORT.is_dir(), "Needs the short r20 guest capture")
    def test_short_guest_source_replay_never_qualifies_as_arrival(self):
        with self.assertRaisesRegex(ValueError, "Short arrival: 59 published ticks"):
            s.audit(SHORT)
        tick, raw, b, inventory, spawn = s.campaign(SHORT)
        self.assertEqual((tick, b.rows[1][1], b.rows[2][1]), (11625, 26, 28))
        frames = s.timeline(SHORT, tick)
        self.assertEqual(frames[tick]["LIFE"], "4 0 0 4 0".split())
        stop = max(frames)
        traces, visit, boundary, clock = s.route.visits(SHORT, s.BASE+1, stop)
        self.assertEqual(boundary, tick)
        s.launches(SHORT, traces, tick, raw, b.epoch)
        pilot, commands = s.replay(frames, tick, 3, inventory, spawn)
        self.assertEqual(pilot.returns, [6518, 7840])
        writes = {i: s.deque() for i in s.SEATS}
        relay = s.relay_inputs(SHORT, s.OWNERS, writes=writes)
        # Inspect the old input journal to its actual EOF only. The audit
        # above must still enforce the complete new clock and all pulses.
        with patch.object(s, "END", stop):
            native = s.polls(SHORT, writes, pilot.returns)
            self.assertEqual([native[t, 2] for t in (6519, 6520)], ["EXPIRED"]*2)
            for i in s.SEATS:
                s.socket(SHORT, i, frames, tick, commands, native, relay)
            self.assertEqual(s.continuity(frames, tick, 3, b), (30, 26, 28, 30))
            with self.assertRaisesRegex(ValueError, "Short arrival"):
                s.pulses(frames, tick+1, {})
        src, dst = traces
        old, applied = s.axes(src, s.SOURCE, s.BASE, tick, frames, pilot.climb.contact)
        new = {int(r[2]): int(r[3]) for r in s.rows(dst.with_suffix(".movement.log"))}
        deaths = s.samples(SHORT, b, tick, 3, old, new)
        s.readback(SHORT, 3, b, inventory)
        portal = s.course(src, visit, clock, frames, pilot, applied)
        self.assertEqual(portal["trigger"], 11480)
        life = list(s.rows(src.with_suffix(".life.log")))
        falls = s.casualties(frames, tick, pilot, deaths, life, applied, portal["trigger"])
        self.assertEqual([v["death"] for v in falls], [5918, 7240, 11240])
        s.fixed_script(src, None)
        edges = [r for r in visit["rows"] if r[2][1:5] == (73, 27, 38, 0)]
        for row in (edges[0], edges[-2]):
            other = dict(visit, rows=[r for r in visit["rows"] if r != row])
            with self.assertRaisesRegex(ValueError, "portal path"):
                s.portal_visit(src, other, frames, pilot)

    @unittest.skipUnless(s.GATE.is_dir(), "Needs the archived gate, climb and swamp")
    def test_recorded_controls_do_not_certify_survivors(self):
        result = s.archives()
        self.assertEqual(result["projected_dead_ticks"], 264)
        self.assertFalse(any(e["dead"] == 0 for e in result["candidates_to_audit"]))
        if SHORT.is_dir():
            self.assertTrue(any(e["tick"] == 11625 and e["arrival_ticks"] == 59 for e in result["osp3"]))
            self.assertFalse(any(e["tick"] == 11625 for e in result["candidates_to_audit"]))
        win = s.GATE.parent/"learn30-exit-7mghm2_1"
        dst = sorted(win.glob("*.trace"))[1]
        frames = {}
        for kind, tick, *fields in s.rows(next(win.glob("*.world.log"))):
            if 7654 <= int(tick) and kind in ("STATE", "EXTRA"):
                frames.setdefault(int(tick), {})[kind] = fields
        s.landing(dst, frames, 7654)
        with self.assertRaisesRegex(ValueError, "landing"):
            s.landing(sorted(SHORT.glob("*.trace"))[1] if SHORT.is_dir() else sorted(win.glob("*.trace"))[0],
                      frames, 7654)
        with self.assertRaises(ValueError):
            s.health.decode((win/"checkpoint-state.exit").read_bytes(), s.TARGET, 7653)
        with self.assertRaises(ValueError):
            s.pinned(win)
        if result["mine_wipe"]:
            self.assertEqual(result["mine_wipe"], 1787)
            wipe = s.GATE.parent/"diagnostic-wipe-38feafar"
            frames = {1786: {}, 1787: {}}
            for kind, tick, *fields in s.rows(next(wipe.glob("*.world.log"))):
                if int(tick) in frames:
                    frames[int(tick)][kind] = fields
            with self.assertRaisesRegex(ValueError, "Wrong casualties"):
                s.continuity(frames, 1787, 3, block(3))


if __name__ == "__main__":
    unittest.main()
