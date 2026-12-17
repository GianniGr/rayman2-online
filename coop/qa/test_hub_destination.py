"""In-memory native, wire and committed-save fixtures for the hub audit."""
import hashlib
import io
import json
from pathlib import Path
import stat
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from net import checkpoints as cp
from net.campaign import _digest
from net.test_progress import world_snapshot
from qa.hub_destination import audit


HUB, SELECT, RESTART = map(Path, ("hub", "select", "restart"))
LEVELS = ["Jail_10", "Jail_20", "Learn_10", "Mapmonde", "Learn_30"]
EXIT = 18
REPLAY_EXIT = 26
GUARD = b"""GUARD 18 mode=9 active=15 combat=15 dead=0 deaths=0 live=0 allow=1 lock=0 autosave=1 literal=-
ACTOR seat=0 owner=0 bound=1 main=0 caller=1 id=14 family=11:pastille model=12:YAM_Pastille hp=0/0 flags=110 matrix=1 terminal=0
ACTOR seat=1 owner=1 bound=1 main=1 caller=0 id=35 family=9:Lums model=14:YAM_Lums hp=0/0 flags=110 matrix=1 terminal=0
ACTOR seat=2 owner=2 bound=1 main=0 caller=0 id=65537 family=9:Lums model=14:YAM_Lums hp=0/0 flags=126 matrix=1 terminal=0
ACTOR seat=3 owner=3 bound=1 main=0 caller=0 id=65538 family=9:Lums model=14:YAM_Lums hp=0/0 flags=126 matrix=1 terminal=0
ACTOR seat=4 owner=4 bound=1 main=0 caller=0 id=65539 family=9:Lums model=14:YAM_Lums hp=0/0 flags=126 matrix=1 terminal=0
RETURN 18 mode=6 changing=1
"""


def campaign(folder, *, revision=None, count=2, lum=81, identity="a"*32, replay=False):
    history = LEVELS[:-1] if folder == HUB or replay else LEVELS
    revision = revision or (4 if folder == HUB else 5)
    level = "Learn_10" if replay and folder != HUB else history[-1]
    tick = REPLAY_EXIT if replay else EXIT
    entry = world_snapshot(level, 123 if folder == HUB else tick, player=True,
                           cage=True, second=True, cage_count=count, keys=(1133, *range(1396, 1401)))
    if replay:
        # Match the earned checkpoint instead of the helper's unrelated high-bit padding.
        body = bytearray(entry[:-4])
        for offset in range(cp.HEADER.size+8, len(body), cp.SCRIPT.size):
            field = cp.SCRIPT.unpack_from(body, offset)
            value = {(6, 0): 0 if folder == HUB else 2, (45, 0): 4 if folder == HUB else 0,
                     (42, 27): 384, (42, 44): 16252928}.get((field[3], field[8]))
            if value is not None:
                cp.SCRIPT.pack_into(body, offset, *field[:-1], value.to_bytes(4, "little"))
        entry = bytes(body)+cp.checksum(body).to_bytes(4, "little")
    data = dict(level=level, previous="Learn_10" if folder == HUB else "Mapmonde", revision=revision, visited=history,
                version=1, entry=[3, 1, 0], campaign_id=identity, entry_sha256=hashlib.sha256(entry).hexdigest())
    data["sha256"] = _digest(data)
    raw = json.dumps(data).encode()
    tag = hashlib.sha256(repr((identity, revision)).encode()+raw).hexdigest()[:20]
    path = folder/"campaign.json"
    ledger, key = cp.ledger_slot(path, identity, "Learn_10")
    body = cp.HEADER.pack(b"OSL2", b"Learn_10", 123, 5, 0, 5, 5)
    body += b"".join(cp.ENTRY.pack(actor, 9, 19) for actor in (22, 23, 24, 47))
    body += cp.ENTRY.pack(lum, 9, 13)+bytes([1]*5+[3, 43, 5, 0])
    body += cp.checksum(body).to_bytes(4, "little")
    return {path: raw, folder/f"campaign.json.{tag}.osc.entry": entry,
            ledger: hashlib.sha256(key+body).digest()+body}, entry


def capture(folder, base=0, replay=False, *, opposed=True, reverse=True, early=False,
            drift=False, legacy=False, first_pulse=57):
    """Include actual host offsets, one tick input delay, and different native/wire clocks."""
    boundary = (REPLAY_EXIT if replay else EXIT) if folder == SELECT else 0
    destination = "Learn_10" if replay else "Learn_30"
    rows, world, moves = [], [], []
    cells = [0]*45
    cells[26], cells[35], cells[43] = 384, 4096, 16252928
    points = [[0, 0, 0] for _ in range(4)]
    held = [0]*4
    pulses = [(0, 1, .125)]
    if not legacy:
        pulses.append((0, 2 if opposed else 1, -.125 if reverse else .125))
    pulses.extend((i, 1, .125) for i in range(1, 4))
    for t in range(base+1, base+boundary+369):
        local = t-base-boundary
        if t <= boundary:
            points[0] = [-9.0051136, -29.7953529, -7.85974789]
            cells[30] = 268435457
            if replay:
                cells[29] = 2147483648
                position = [-4.54568195, -17.8530102, -7.85974789]
                fraction = max(0, min(1, (t-14)/6))
                points[0] = [a+(b-a)*fraction for a, b in zip(points[0], position)]
        elif local == 1:
            points[0] = [0, 0, 0]
        wanted = [0]*4
        if t <= boundary:
            if t in range(1, 13, 2):
                wanted[0] = 32
            if replay and 13 <= t < 18:
                wanted[0] = 1
            if t == boundary-5:
                wanted[0] = 16
        if early and local == 3:
            wanted[0] = 4
        if drift and local in (60, 61):
            points[2][0] = .125 if local == 60 else 0
        for index, (i, mask, step) in enumerate(pulses):
            start = first_pulse+65*index
            if start-1 <= local < start+17:
                wanted[i] = mask
            if local == start:
                moves.append(dict(seat=i+1, mask=mask, ticks=[t, t+17], start=points[i][:],
                                  end=[points[i][0]+17*step, 0, 0],
                                  yaw=[1, 1], distance_xy=2.125, max_idle_xy=0, max_step=.125,
                                  moving_steps=17, moved=True))
            if start < local < start+18:
                points[i][0] += step
        rows.append(json.dumps([t, "mapmonde" if t <= boundary else destination.lower(), 0, points, held, wanted]))
        xyz = [" ".join(map(str, point)) for point in points]
        world.extend([f"LIFE {t} 0 0", f"SCENE {t} 0", f"EGATE {t} 0", f"OWNERS {t} 1 2 3 4",
                      f"KEYS {t} "+" ".join(map(str, held))+" 1 1 1 1",
                      f"STATE {t} {xyz[0]} 1 {xyz[1]}", f"EXTRA {t} 12 {xyz[2]} 12 12 {xyz[3]} 12 12"])
        if t != boundary:
            phase = ("0 0 4" if boundary and t < 2 else "2 0 0") if replay else "0 0 0"
            world.extend([f"FLAGS {t} {phase} 2 0 0 0", f"CELLS {t} "+" ".join(map(str, cells))])
        if t <= boundary:
            marker = ("13,pastille,YAM_Pastille,110,0,0,-4.54568,-17.853,-7.85975" if replay else
                      "14,pastille,YAM_Pastille,110,0,0,-9.00511,-29.7954,-7.85975")
            world.append(f"WORLD {t} 0 0 1 0 {marker}")
        else:
            world.extend([f"CREDIT {t} 5 0 5", f"WORLD {t} 12 12 0 0"])
        held = wanted
    summary = dict(arrival=base+boundary+1, destination=destination.lower(), moves=moves,
                   shared_ticks=base+len(rows), votes=[[], [], [], []])
    if not legacy:
        summary["intro_release"] = base+boundary+10
    edges = [(1, 1, 14), (4, 14, 5), (4, 5, 3), (10, 3, 1), (10, 1, 4)]
    trace = f"VISIT 1 {destination}\n" + "".join(
        f"EDGE {t} {destination} 1 0 0 1 {before} {after}\n" for t, before, after in edges)
    return {folder/"frames.jsonl": "\n".join(rows).encode(),
            folder/"session.world.log": ("\n".join(world)+"\n").encode(),
            folder/"destination.json": json.dumps(summary).encode(),
            folder/"2.trace": trace.encode(),
            folder/"2.interaction.log": "".join(f"LEVEL {base+boundary+t} {t} {destination}\n"
                                                for t in range(1, 369)).encode()}


class HubDestination(unittest.TestCase):
    def setUp(self):
        self.prepare()

    def prepare(self, replay=False):
        files, hub = campaign(HUB, replay=replay)
        select, entry = campaign(SELECT, replay=replay)
        restart, _ = campaign(RESTART, replay=replay)
        files.update(select)
        files.update(restart)
        files.update(capture(SELECT, replay=replay))
        files.update(capture(RESTART, replay=replay))
        files.update({
            SELECT/"1.trace": (b"VISIT 1 Mapmonde\nEDGE 14 Mapmonde 34 12 13 0 2 4\n"
                               b"EDGE 15 Mapmonde 14 11 12 0 2 3\n"
                               b"EDGE 16 Mapmonde 34 12 13 0 4 5\nBOUNDARY 18 EXIT learn_30 0\n"),
            SELECT/"1.trace.ai": "".join(f"Mapmonde {t} 84 3 eCond_JustPressedBut 1\n"
                                          for t in range(2, 13, 2)).encode()+b"Mapmonde 18 14 1 eProc_ChangeMap -1\n",
            SELECT/"1.interaction.log": "".join(f"LEVEL {t} {t} Mapmonde\n" for t in range(1, 19)).encode(),
            SELECT/"checkpoint.log": b"ENTRY Mapmonde PLAYER\n",
            SELECT/"transition.txt": b"18 learn_30\n", SELECT/"transition-entry.txt": b"18 3 1 0\n",
            SELECT/"exit-proof.txt": b"18 Mapmonde Learn_30 0\n",
            SELECT/"checkpoint-state.exit": entry, SELECT/"checkpoint-state.entry": hub,
            RESTART/"checkpoint.log": b"ENTRY Learn_30 PLAYER\n", RESTART/"checkpoint-state.entry": entry})
        if replay:
            receipt = b"ENTRY Learn_10 PLAYER\nREVISIT Learn_10 COLLECTIBLES\n"
            files.update({
                SELECT/"1.trace": (b"VISIT 1 Mapmonde\nEDGE 2 Mapmonde 83 3 32 0 1 3\n"
                                   b"EDGE 2 Mapmonde 83 3 32 0 3 2\nEDGE 14 Mapmonde 34 12 13 0 2 3\n"
                                   b"EDGE 20 Mapmonde 34 12 13 0 3 2\nEDGE 22 Mapmonde 34 12 13 0 2 4\n"
                                   b"EDGE 23 Mapmonde 13 11 12 0 2 3\nEDGE 24 Mapmonde 34 12 13 0 4 5\n"
                                   b"BOUNDARY 26 EXIT learn_10 0\n"),
                SELECT/"1.trace.ai": files[SELECT/"1.trace.ai"].replace(b"18 14", b"26 13"),
                SELECT/"1.interaction.log": "".join(f"LEVEL {t} {t} Mapmonde\n" for t in range(1, 27)).encode(),
                SELECT/"transition.txt": b"26 learn_10\n", SELECT/"transition-entry.txt": b"26 3 1 0\n",
                SELECT/"exit-proof.txt": b"26 Mapmonde Learn_10 0\n",
                SELECT/"checkpoint-final.log": files[SELECT/"checkpoint.log"]+receipt,
                SELECT/"hub.guard.log": GUARD.replace(b" 18 ", b" 26 ").replace(b"id=14 ", b"id=13 "),
                RESTART/"checkpoint.log": receipt})
        for source, folder in ((HUB, SELECT), (SELECT, RESTART)):
            hashes = {p.name: hashlib.sha256(v).hexdigest() for p, v in files.items()
                      if p.parent == source and p.name.startswith("campaign.json")}
            mode = "replay" if folder == SELECT and replay else folder.name
            files[folder/"probe.json"] = json.dumps(dict(mode=mode, source=source.name,
                                                         synthetic=False, files=hashes)).encode()
        self.files = files

    def verify(self, restart=RESTART, **options):
        # Exercise Campaign(inspect=True), recovery_report and the codecs without a scratch directory.
        files = self.files

        def contents(path):
            if path not in files:
                raise FileNotFoundError(2, "No such file", str(path))
            return files[path]

        def read(path, mode="r", **kwargs):
            return io.BytesIO(contents(path)) if mode == "rb" else io.StringIO(contents(path).decode())

        def info(path):
            return SimpleNamespace(st_mode=stat.S_IFREG, st_size=len(contents(path)))

        def glob(path, pattern):
            return (p for p in files if p.parent == path and p.match(pattern))

        with patch.object(Path, "open", read), patch.object(Path, "stat", info), \
                patch.object(Path, "lstat", info), patch.object(Path, "glob", glob):
            return audit(SELECT, HUB, restart, **options)

    def test_select_and_restart_prove_distinct_visits(self):
        proof = self.verify()
        self.assertIsNone(proof["earned"])
        self.assertIsNone(proof["guard"])
        self.assertEqual((proof["destination"], proof["arrival"], proof["revision"]), ("Learn_30", 19, 5))
        self.assertEqual(proof["moves"][:2], [[75, 92], [140, 157]])
        self.assertEqual(proof["restart"]["moves"][-1], [317, 334])
        self.assertEqual((proof["intro_release"], proof["restart"]["intro_release"]), (28, 10))
        self.assertTrue(proof["p1_reversal"] and proof["restart"]["p1_reversal"])
        self.assertIsNone(self.verify(None)["restart"])

    def test_require_native_landing_and_physical_reversal_on_both_visits(self):
        for folder in (SELECT, RESTART):
            self.corrupt(folder/"2.trace", b"1 0 0 1 3 1", b"2 0 0 1 3 1")
            self.corrupt(folder/"destination.json", b'"intro_release": ', b'"intro_release": 1')
            for change, reason in ((dict(early=True), "opening"), (dict(first_pulse=56), "settling"),
                                   (dict(opposed=False), "physical reversal"),
                                   (dict(reverse=False), "physical reversal"),
                                   (dict(drift=True), "Guest motion"),
                                   (dict(legacy=True), "Missing post-intro")):
                with self.subTest(folder=folder, change=change), patch.dict(self.files, capture(folder, **change)):
                    with self.assertRaisesRegex(ValueError, reason):
                        self.verify()

    def test_pilot_waits_for_both_native_release_and_wire_clock(self):
        from campaign.hub_resume_probe import published_release
        trace = SELECT/"2.trace"
        clock = self.files[SELECT/"2.interaction.log"].decode().splitlines(keepends=True)
        with patch.object(Path, "glob", return_value=[trace]), \
                patch.object(Path, "read_bytes", return_value=self.files[trace]) as log, \
                patch.object(Path, "open") as stream:
            stream.return_value = io.StringIO("".join(clock[:9]))
            self.assertIsNone(published_release(SELECT, "learn_30", 19))
            stream.return_value = io.StringIO("".join(clock[:10]))
            self.assertEqual(published_release(SELECT, "learn_30", 19), 28)
            log.return_value = self.files[trace].rsplit(b"EDGE", 1)[0]
            self.assertIsNone(published_release(SELECT, "learn_30", 19))

    def test_archived_deposit_is_only_for_staging(self):
        self.files.update(capture(SELECT, legacy=True))
        digest = tuple(hashlib.sha256(self.files[SELECT/name]).hexdigest()
                       for name in ("campaign.json", "destination.json"))
        with patch("qa.hub_controls.earned_source", return_value={"exit_tick": 123, "scene": 90}):
            with self.assertRaisesRegex(ValueError, "Missing post-intro"):
                self.verify(None, checkpoint=Path("five"))
            with patch("qa.hub_destination.ARCHIVED_DEPOSIT", digest):
                proof = self.verify(None, checkpoint=Path("five"))
                self.assertTrue(proof["forward_progress"])
                self.assertFalse(proof["p1_reversal"])
                self.assertEqual(proof["moves"], [])
                with self.assertRaisesRegex(ValueError, "Missing post-intro"):
                    self.verify(checkpoint=Path("five"))

    def test_inventory_flag_checks_every_peer_including_restart(self):
        for folder in (SELECT, RESTART):
            probe = json.loads(self.files[folder/"probe.json"])
            probe["inventory"] = True
            self.files[folder/"probe.json"] = json.dumps(probe).encode()
            rows, fields = [], []
            for line in self.files[folder/"session.world.log"].splitlines():
                kind, tick, *values = line.split()
                if kind in (b"FLAGS", b"CELLS"):
                    fields.append(list(map(int, values)))
                if kind == b"WORLD":
                    rows.append(json.dumps([int(tick), [fields or None]*4]))
                    fields = []
            self.files[folder/"inventory.jsonl"] = "\n".join(rows).encode()
        self.verify()
        for folder in (SELECT, RESTART):
            self.corrupt(folder/"inventory.jsonl", b"16252928", b"0")

    def test_replay_is_opt_in_earned_and_never_forward_progress(self):
        with patch("qa.hub_controls.earned_source", return_value={"exit_tick": 123, "scene": 90}):
            with self.assertRaisesRegex(ValueError, "Wrong selection"):
                self.verify(replay=True, checkpoint=Path("five"))
            self.prepare(replay=True)
            with self.assertRaisesRegex(ValueError, "Wrong selection"):
                self.verify()
            with self.assertRaisesRegex(ValueError, "requires --earned-from"):
                self.verify(replay=True)
            proof = self.verify(replay=True, checkpoint=Path("five"))
        self.assertEqual((proof["mode"], proof["destination"], proof["revision"]), ("replay", "Learn_10", 5))
        self.assertEqual((proof["marker"], proof["guard"]["caller"], proof["unlock"]), (13, 13, 960))
        self.assertFalse(proof["forward_progress"])
        self.assertEqual(len(proof["restart"]["moves"]), 5)
        self.assertTrue(proof["p1_reversal"] and proof["restart"]["p1_reversal"])

    def test_replay_requires_native_ledger_grants_and_correct_door(self):
        self.prepare(replay=True)
        options = dict(replay=True, checkpoint=Path("five"))
        with patch("qa.hub_controls.earned_source", return_value={"exit_tick": 123, "scene": 90}):
            for path, old, new in (
                    (SELECT/"probe.json", b'"replay"', b'"select"'),
                    (SELECT/"1.trace.ai", b"26 13", b"26 14"),
                    (SELECT/"hub.guard.log", b"id=13 ", b"id=14 "),
                    (SELECT/"checkpoint-final.log", b"REVISIT", b"REJECT"),
                    (RESTART/"checkpoint.log", b"REVISIT Learn_10 COLLECTIBLES", b""),
                    (SELECT/"session.world.log", b"CREDIT 28 5 0 5", b"CREDIT 28 6 0 6"),
                    (RESTART/"session.world.log", b"CREDIT 4 5 0 5", b"CREDIT 4 0 0 -1"),
                    (SELECT/"1.trace", b"83 3 32 0 1 3", b"83 3 32 0 1 2"),
                    (SELECT/"session.world.log", b"FLAGS 1 0 0 4", b"FLAGS 1 2 0 0"),
                    (SELECT/"session.world.log", b"FLAGS 2 2 0 0", b"FLAGS 2 0 0 4"),
                    (SELECT/"session.world.log", b"FLAGS 28 2 0 0", b"FLAGS 28 2 0 5"),
                    (SELECT/"2.interaction.log", b"LEVEL 27", b"CAGE_GRANT Learn_10 1\nLEVEL 27")):
                self.corrupt(path, old, new, **options)
            path = SELECT/"session.world.log"
            jump = next(s for s in self.files[path].splitlines() if s.startswith(b"CELLS 22 "))
            self.corrupt(path, jump, jump.replace(b"2147483648", b"0"), **options)
            path = SELECT/"frames.jsonl"
            command = next(s for s in self.files[path].splitlines() if s.startswith(b"[13,"))
            self.corrupt(path, command, command.replace(b"[1, 0, 0, 0]", b"[0, 0, 0, 0]"), **options)
            self.files[SELECT/"collectibles.entry"] = b"stale"
            with self.assertRaisesRegex(ValueError, "Wrong staged revisit ledger"):
                self.verify(**options)

    def test_explicit_earned_chain_and_rejection(self):
        checkpoint, origin = Path("five"), Path("first")
        with self.assertRaisesRegex(ValueError, "requires --earned-from"):
            self.verify(origin=origin)
        with patch("qa.hub_controls.earned_source", return_value={"exit_tick": 123, "scene": 90}) as verify:
            proof = self.verify(checkpoint=checkpoint)
            self.assertTrue(proof["forward_progress"])
            self.assertIsNone(proof["earned"]["first_cage"])
            verify.assert_called_once_with(SELECT, HUB, checkpoint, None)
            self.assertEqual(self.verify(checkpoint=checkpoint, origin=origin)["earned"]["first_cage"], "first")
            verify.assert_called_with(SELECT, HUB, checkpoint, origin)
            verify.side_effect = ValueError("unverified contact chain")
            with self.assertRaisesRegex(ValueError, "unverified contact"):
                self.verify(checkpoint=checkpoint, origin=origin)
        self.files[SELECT/"DIAGNOSTIC-SYNTHETIC.txt"] = b"synthetic"
        with self.assertRaisesRegex(ValueError, "Synthetic evidence"):
            self.verify(checkpoint=checkpoint)

    def test_guard_must_match_native_clock_caller_owners_and_return(self):
        path = SELECT/"hub.guard.log"
        self.files[path] = GUARD
        self.assertEqual(self.verify()["guard"], {"native_tick": 18, "caller": 14, "changing": True})
        for old, new in ((b"allow=1", b"allow=0"), (b"id=14 ", b"id=13 "), (b"owner=3", b"owner=5"),
                         (b"flags=110", b"flags=111"), (b"flags=126", b"flags=0"),
                         (b"active=15", b"active=7"), (b"terminal=0", b"terminal=1"),
                         (b"GUARD 18", b"GUARD 17"), (b"RETURN 18", b"RETURN 19"),
                         (b"mode=6", b"mode=9"), (b"changing=1", b"changing=0"),
                         (b"RETURN 18 mode=6 changing=1\n", b"")):
            self.corrupt(path, old, new)

    def test_marker_profile_and_live_unlock_on_actual_jump(self):
        self.corrupt(SELECT/"1.trace", b"14 11 12 0 2 3", b"13 11 12 0 2 3")
        path = SELECT/"session.world.log"
        line = next(s for s in self.files[path].splitlines() if s.startswith(b"CELLS 14 "))
        self.corrupt(path, line, line.replace(b"268435457", b"268435456"))
        for p in (path, SELECT/"frames.jsonl"):
            self.files[p] = self.files[p].replace(b"-9.00511", b"-8.00511")
        with self.assertRaisesRegex(ValueError, "Jump"):
            self.verify()

    def test_checkpoint_restart_uses_saved_tick_and_exact_cp2_receipt(self):
        row = b"CP2 Learn_30 88 1 2 3 4 5 6 7 8 9 10 11 12"
        state = world_snapshot("Learn_30", 88, cage=True, second=True, cage_count=2,
                               keys=(1133, *range(1396, 1401)))
        body = row+b"\n"+state
        name, = [p.stem for p in self.files if p.parent == SELECT and p.name.endswith(".osc.entry")]
        self.files[SELECT/name] = hashlib.sha256(body).digest()+body
        probe = json.loads(self.files[RESTART/"probe.json"])
        probe["files"][name] = hashlib.sha256(self.files[SELECT/name]).hexdigest()
        self.files[RESTART/"probe.json"] = json.dumps(probe).encode()
        self.files[RESTART/name] = self.files[SELECT/name]
        self.files[RESTART/"checkpoint.log"] = b"RESTORE "+row+b" WIPE\n"
        self.files.update(capture(RESTART, 88))
        # A CP2 restore can finish the opening before the first published LEVEL.
        self.files[RESTART/"2.trace"] = self.files[RESTART/"2.trace"].replace(
            b"14 5", b"14 4").replace(b"5 3", b"4 3")
        self.files[RESTART/"2.interaction.log"] = "".join(
            f"LEVEL {88+t} {1531+t} Learn_30\n" for t in range(1, 369)).encode()
        self.files[RESTART/"destination.json"] = self.files[RESTART/"destination.json"].replace(
            b'"intro_release": 98', b'"intro_release": 89')
        restart = self.verify()["restart"]
        self.assertEqual((restart["first"], restart["intro_release"]), (89, 89))
        self.corrupt(RESTART/"checkpoint.log", b"30 88", b"30 87")
        self.corrupt(RESTART/"frames.jsonl", b"[89,", b"[1,")

    def corrupt(self, path, old, new, **options):
        original = self.files[path]
        self.assertIn(old, original)
        try:
            self.files[path] = original.replace(old, new, 1)
            with self.assertRaises(ValueError):
                self.verify(**options)
        finally:
            self.files[path] = original

    def test_request_or_wrong_door_cannot_prove_an_exit(self):
        for new in (b"", b"BOUNDARY 18 TEST_EXIT learn_30 0", b"BOUNDARY 18 EXIT Learn_10 0",
                    b"BOUNDARY 19 EXIT Learn_30 0", b"BOUNDARY 18 WIPE Mapmonde 0"):
            self.corrupt(SELECT/"1.trace", b"BOUNDARY 18 EXIT learn_30 0", new)
        self.corrupt(SELECT/"1.trace.ai", b"18 14", b"18 13")
        self.corrupt(SELECT/"1.trace.ai", b"84 3", b"34 3")
        self.corrupt(SELECT/"session.world.log", b"WORLD 14 0 0 1 0 14,", b"WORLD 14 0 0 1 0 13,")
        self.corrupt(SELECT/"2.trace", b"VISIT 1 Learn_30\n", b"")
        self.corrupt(SELECT/"2.interaction.log", b"LEVEL 19 1", b"LEVEL 20 1")

    def test_four_peer_continuity_and_native_inventory(self):
        self.corrupt(SELECT/"frames.jsonl", b'[19, "learn_30"', b'[20, "learn_30"')
        self.corrupt(SELECT/"frames.jsonl", b'[18, "mapmonde"', b'[18, "learn_30"')
        for old, new in ((b"OWNERS 19 1 2 3 4", b"OWNERS 19 1 2 3 5"), (b"EXTRA 19 12", b"EXTRA 19 4"),
                          (b"STATE 19 0", b"STATE 19 1"), (b"KEYS 75 1", b"KEYS 75 0"),
                         (b" 384 ", b" 128 "), (b" 4096 ", b" 0 "), (b" 16252928 ", b" 0 "),
                         (b"FLAGS 19 0 0 0 2", b"FLAGS 19 0 0 0 3")):
            self.corrupt(SELECT/"session.world.log", old, new)

    def test_commit_and_synthetic_continuity(self):
        self.corrupt(SELECT/"transition-entry.txt", b"3 1", b"3 2")
        self.corrupt(SELECT/"exit-proof.txt", b"Learn_30", b"Learn_10")
        self.corrupt(SELECT/"checkpoint-state.entry", b"Mapmonde", b"Learn_30")
        self.corrupt(SELECT/"checkpoint-state.exit", b"OSP2", b"OSP1")
        self.corrupt(SELECT/"probe.json", b"false", b"true")
        self.corrupt(SELECT/"probe.json", b"campaign.json", b"other.json")
        for change in (dict(revision=6), dict(identity="b"*32), dict(count=3), dict(lum=82)):
            altered, _ = campaign(SELECT, **change)
            with patch.dict(self.files, altered), self.subTest(change=change), self.assertRaises(ValueError):
                self.verify(None)

    def test_restart_requires_restore_and_real_movement(self):
        self.corrupt(RESTART/"checkpoint.log", b"ENTRY", b"REJECT")
        self.corrupt(RESTART/"checkpoint-state.entry", b"Learn_30", b"Learn_10")
        self.corrupt(RESTART/"probe.json", b'"source": "select"', b'"source": "hub"')
        self.corrupt(RESTART/"destination.json", b'"seat": 4', b'"seat": 1')
        self.corrupt(RESTART/"destination.json", b'"shared_ticks": 368', b'"shared_ticks": 110')
        self.corrupt(RESTART/"session.world.log", b"WORLD 317 12 12", b"WORLD 317 0 12")
        for path in (RESTART/"frames.jsonl", RESTART/"session.world.log"):
            self.files[path] = self.files[path].replace(b"2.125", b"0")
        with self.assertRaisesRegex(ValueError, "movement"):
            self.verify()
