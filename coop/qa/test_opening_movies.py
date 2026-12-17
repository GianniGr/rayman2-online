"""Offline synthetic journals and in-memory sockets. No launcher or real save."""
import asyncio
from io import BytesIO
import json
from pathlib import Path
import shutil
import struct
import tempfile
from types import SimpleNamespace
import unittest

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import opening_movies as movie
from qa.opening_movies import BATAM, HELIC


def write(path, lines):
    path.write_text("\n".join(lines)+"\n", encoding="ascii")


def position(site, t):
    if site == BATAM and t > 400:
        return "-15.8013783 -386.389862 324.493805"
    # A passive drop on tick 7: MOVE1 must still have the incoming position.
    return "0 0 1" if t < 7 else "0 0 0"


def native(folder, site):
    bat = site == BATAM
    c, s, level = site.controller, site.speaker, site.level
    start = [
        "EDGE 1 Batam_20 14 12 13 0 1 5", "EDGE 1 Batam_20 16 14 15 0 1 2",
        "EDGE 1 Batam_20 18 12 17 0 1 2", "EDGE 1 Batam_20 1 0 0 1 1 14",
        "EDGE 1 Batam_20 15 13 14 0 1 2", "EDGE 2 Batam_20 14 12 13 0 5 4",
        "AUTO 2 SCENE 14 1"] if bat else [
        "EDGE 1 Helic_10 111 30 45 0 1 6", "EDGE 1 Helic_10 113 32 47 0 1 3",
        "EDGE 1 Helic_10 1 0 0 1 1 14", "EDGE 1 Helic_10 115 30 49 0 1 2",
        "EDGE 2 Helic_10 112 31 46 0 1 2", "EDGE 3 Helic_10 111 30 45 0 6 4",
        "AUTO 3 SCENE 111 1"]
    events = [f"VISIT 1 {level}", *start]
    ai, changes = [], []

    def call(t, actor, rule, *ops):
        ai.extend(f"{level} {t} {actor} {rule} {name} {value}" for name, value in ops)

    def change(t, uid, up):
        model = "THX_BlaBla" if uid == s else "THX_Spielberg" if bat else "OLD_THX"
        index = 9 if uid == s else 43 if bat else 91
        changes.append(f"BOOL {t} {level}:{uid}:Gen_Cinematique:{model} {index} {1-up} {up} 0")

    if bat:
        call(1, c, 1, (movie.BIT, 1), ("eCond_IsInDemoMode", 0), ("eCond_Not", 1),
             ("eCond_Et", 1), movie.WAIT)
        call(2, c, 1, movie.WAIT, movie.SWITCH)
    else:
        call(2, c, 1, (movie.BIT, 1), movie.WAIT)
        call(3, c, 1, movie.WAIT, movie.SWITCH)
    first = 216 if bat else 210
    for page in site.captions:
        t = 90+(page-first)*12+(25 if page > first else 0)
        close = t+6
        call(t, c, 3, *movie.CAPTION)
        call(t, s, 1, *movie.MAIL, movie.YES, movie.SWITCH, movie.TEXT)
        if page in site.holds:
            answer = t+24 if page == first else t+4
            close = answer+2
            call(t+1, s, 2, movie.DIFF, *[movie.NO]*4, movie.YES, movie.TEXT)
            change(t+1, s, 1)
            call(t+3, c, 3, movie.TEXT, movie.DIFF, *movie.MATCH, movie.NO, movie.NO, movie.YES)
            change(t+3, c, 1)
            for step in range(t+2, close+1):
                if step > t+3:
                    check = [movie.VALID, (movie.BIT, int(step == close))]
                    if step == close:
                        check.append(movie.BIT_WRITE)
                    if not bat:
                        check.extend([movie.VALID, (movie.BIT, 0)])
                    call(step, c, 3, *check)
                if step <= answer:
                    call(step, s, 1, (movie.HELD, int(step == answer)))
            change(answer, s, 0)
            call(answer+1, s, 1, movie.TEXT)
            call(answer+1, s, 2, movie.DIFF, *[movie.NO]*3, movie.YES, movie.BIT_WRITE)
            change(close, c, 0)
        call(close, s, 2, movie.DIFF, *([movie.NO] if page == 215 else []), movie.YES, movie.SWITCH)
        for stamp, edge in ((t, "2 3"), (close, "3 2")):
            events.append(f"EDGE {stamp} {level} {s} {site.family} {site.model+4} 0 {edge}")
    if bat:
        call(400, c, 3, movie.TEXT, movie.DIFF, *movie.MATCH, *[movie.NO]*12, movie.YES,
             ("eCond_IsValidText", 1), *movie.SAVE, ("eProc_SetUsedExitIdentifier", -1), movie.EXIT)
        events.append("BOUNDARY 400 EXIT Boat01 0")
        write(folder/"two.interaction.log", [f"LEVEL {400+t} {t} Boat01" for t in range(1, 91)])
        write(folder/"two.life.log", ["LIFE 60 0 0 0 0 0"])
    else:
        call(400, c, 3, *movie.MATCH, ("eCond_IsPersoActive", 1), movie.WRITE,
             movie.TEXT, movie.DIFF, *movie.MATCH, *[movie.NO]*4, movie.YES,
             ("eProc_ChangeComport", -1), ("eProc_ChangeComportReflex", -1),
             movie.BIT_WRITE, movie.BIT_WRITE, movie.SWITCH)
        call(400, 1, 1, ("eProc_ChangeMyComportAndMyReflex", -1))
        call(401, 112, 1, *movie.MAIL, *[movie.NO]*12, movie.YES, ("eProc_SendMusicRequest", -1), movie.KILL)
        events.extend(["EDGE 400 Helic_10 1 0 0 0 1 10", "EDGE 400 Helic_10 111 30 45 0 4 2",
                       "EDGE 400 Helic_10 115 30 49 0 2 1", "EDGE 400 Helic_10 115 30 49 0 1 2",
                       "EDGE 400 Helic_10 1 0 0 0 10 2", "EDGE 400 Helic_10 1 0 0 1 14 4",
                       "EDGE 401 Helic_10 22 3 4 0 2 3", "AUTO 401 END_SCENE 111 1"])
    clock = [f"LEVEL {t} {t} {level}" for t in range(1, 401 if bat else 491)]
    write(folder/"one.trace", events)
    write(folder/"one.trace.ai", sorted(ai, key=lambda x: int(x.split()[1])))
    write(folder/"one.interaction.log", sorted(changes+clock, key=lambda x: int(x.split()[1])))
    write(folder/"one.life.log", ["LIFE 60 0 0 0 0 0"])
    moves = []
    for t in range(1, 401 if bat else 491):
        for i in (2, 3, 4):
            key = 2**(i-1) if 427 <= t <= 444 else 0
            moves.append(f"MOVE1 {t} {i} {i+4} {level} {key} 29439 {key} 767 1 7 {position(site, t-1)}")
    write(folder/"one.movement.log", moves)
    if bat:
        write(folder/"two.movement.log", [f"MOVE1 {t} {i} {i} Boat01 0 29439 0 767 1 7 {position(site, 401)}"
                                          for t in range(1, 91) for i in (2, 3, 4)])


def save(folder, site):
    final = folder/"final"
    final.mkdir()
    path = folder/"campaign.json"
    game = Campaign(path, [site.level, "Boat01"], site.level, dedicated=True)
    log = [f"Online campaign {site.level} visit 1 save test", f"Starting {site.level}",
           f"CAMPAIGN 1 {site.level} 1"]
    if site == BATAM:
        initial = folder/"initial"
        initial.mkdir()
        for name in ("campaign.json", "campaign.json.recovery"):
            shutil.copyfile(folder/name, initial/name)
        block = b"OHP1\x0f\x0f\0\0"+struct.pack("<Q", 789)+bytes((12, 30, 110, 12))
        block += b"".join(struct.pack("<I4B", i, 12, 30, 110, 12) for i in movie.SEATS)+bytes(4)
        raw = b"OSP3"+world_snapshot("Boat01", 400, player=True)[4:-4]+block
        raw += struct.pack("<I", movie.health_handoff.checksum(raw))
        game.advance("Boat01", [0, 0, 0], prepare=Progress.prepare_transfer(raw))
        (folder/"checkpoint-state.exit").write_bytes(raw)
        (final/"checkpoint-state.entry").write_bytes(raw)
        write(folder/"exit-proof.txt", ["400 Batam_20 Boat01 0"])
        write(folder/"transition.txt", ["400 Boat01"])
        write(folder/"transition-entry.txt", ["400 0 0 0"])
        write(final/"checkpoint.log", ["ENTRY Boat01 PLAYER"])
        cells = " ".join(map(str, world_padding()))
        write(final/"entry-update.log", ["ENTRY Boat01", "FLAGS 1 0 0 0 0 0 0 0", "CELLS 1 "+cells,
                                         "APPLIED 1", "FLAGS 2 0 0 0 0 0 0 0", "CELLS 2 "+cells])
        log.extend(["Changing level Batam_20 -> Boat01", "CAMPAIGN 2 Boat01 401"])
    write(folder/"host.log", [*log, "Session complete"])


async def sockets(folder, site):
    """Run the recorder against paired byte streams. Independently emit a
    one-step input transport and approval delayed by the later BOOL rise."""
    peers = {i: ["TIMED 1", "ROSTER 15", "GENERATIONS 1 2 3 4", "HEADING 1",
                 f"LEVEL 1 {site.level}"] for i in movie.SEATS}
    write(folder/"leases.txt", ["1 2 3 4"])
    write(folder/"drivers.txt", ["15 1 2 3 4 1 2 3 4"])
    (folder/"votes").mkdir()
    decision = f"112 1 {site.level} 15 1 2 3 4"
    (folder/"skip.txt").write_bytes((decision+"\n").encode("ascii"))
    (folder/"ski-vote.txt").write_bytes((decision+" 1 2 3 4\n").encode("ascii"))
    world, native_input, relay = [], [], []
    status = {4: 0, 6: 1, 8: 3, 10: 7, 112: 15}
    if site == BATAM:
        status[400] = 0
    for t in range(1, 491):
        cells = world_padding()
        if site == HELIC and t >= 401:
            cells[35] |= 16
        src = (t-1)//3*3
        seq = src//3+1
        samples, keys = [], []
        for seat in movie.SEATS:
            key = 2**(seat-1) if 24 <= src < 42 or site == HELIC and 425 <= src < 443 else 0
            if t == src+1:
                source = 0 if site == BATAM and 60 <= src <= 400 else src
                stamp, reason = 100*src+2*seat, "OK" if source else "STALE"
                relay.extend([f"RECV {stamp} {seat} {seat} {seq} {key} {src} {source} {reason}",
                              f"COMMIT {stamp+1} {seat} {seat} {seq} {key} {src} {seat if source else 0} {reason}"])
            signed = t > 401 and (site == HELIC or src > 400)
            if signed or t <= site.lock and not (t == 1 and seat == 1):
                native_input.append(f"POLL {t*100-10+seat} {seat} {seq} {seat if src else 0} "
                                    f"{key} {t-src-1} OK 0")
            keys.append(str(key if signed else 0))
            samples.extend([str(seat), str(seq)] if signed else ["0", "0"])
        native_input.append(f"FRAME {t*100} {t}")
        controller = "14,Gen_Cinematique,THX_Spielberg" if site == BATAM else "111,Gen_Cinematique,OLD_THX"
        xyz = position(site, t)
        shared = [f"FLAGS {t} 0 0 0 0 0 0 0", f"CELLS {t} "+" ".join(map(str, cells)), f"MAXHP {t} 30 30",
                  f"SCENE {t} {int(site.lock <= t <= 400)}", f"EGATE {t} 0",
                  f"EXTRA {t} 12 {xyz} 12 30 {xyz} 12 30", f"KEYS {t} "+" ".join(keys)+" 1 1 1 1 1 1 1 1"]
        pair = [f"STATE {t} {xyz} 1 {xyz}", f"WORLD {t} 12 12 2 0 {controller},46,0,0,0,0,0 "
                f"{site.speaker},Gen_Cinematique,THX_BlaBla,46,0,0,0,0,0"]
        world.extend([f"LIFE {t} 0 0 0 0 0", *shared, f"OWNERS {t} 1 2 3 4",
                      f"SAMPLES {t} "+" ".join(samples), *pair])
        for i, peer in peers.items():
            if t == 401 and site == BATAM:
                peer.append("LEVEL 401 Boat01 0 0 0")
            peer.extend([f"LIFE {t} 0 0", *shared, f"ACTIVE {t} 15", f"SAMPLE {t} {samples[2*i-1]}", *pair])
            if t in status:
                peer.append(f"VOTE {t} 1 15 {status[t]}")

    class Writer(BytesIO):
        async def drain(self):
            pass

    for i, lines in peers.items():
        reader = asyncio.StreamReader()
        reader.feed_data(("\n".join(lines)+"\n").encode())
        reader.feed_eof()
        peer = SimpleNamespace(reader=reader, writer=Writer(), slot=i, seq=0)
        await movie.stream(peer, folder, 600, site, None, work=folder)
        assert peer.writer.getvalue().count(b"SKIP ") == 1
    write(folder/"session.world.log", world)
    write(folder/"relay.input.log", relay)
    write(folder/"native.input.log", native_input)
    write(folder/"accepted.log", [f"ACCEPT {t+1} {t} 1 {i} {i} {i}" for i, t in enumerate((5, 7, 9, 111), 1)])
    write(folder/"votes/skip-applied.txt", [f"113 1 {site.level} 15"])


class Openings(unittest.TestCase):
    def fixture(self, site):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        folder = self.folder = Path(tmp.name)
        self.site = site
        native(folder, site)
        save(folder, site)
        asyncio.run(sockets(folder, site))
        if site == BATAM:
            write(folder/"two.trace", ["VISIT 1 Boat01", "EDGE 1 Boat01 1 0 0 1 1 14",
                                       "EDGE 7 Boat01 1 0 0 0 1 46", "EDGE 7 Boat01 1 0 0 0 46 3",
                                       "EDGE 7 Boat01 1 0 0 1 14 3"])
        write(folder/movie.DIAGNOSTIC, [movie.SCOPE])
        return self.inspect()

    def inspect(self):
        plan = movie.manifest(self.site, 600, "b"*64)
        plan.update(files=movie.inventory(self.folder))
        (self.folder/"handoff.json").write_text(json.dumps(plan))
        return movie.inspect(self.folder)

    def reject(self, name, original, changed, reason):
        with self.subTest(name=name, old=original):
            path = self.folder/name
            raw = path.read_bytes()
            text = path.read_text()
            self.assertIn(original, text)
            try:
                path.write_bytes(text.replace(original, changed, 1).encode("ascii"))
                result = self.inspect()  # re-hash: a semantic failure is required
                self.assertFalse(result["passed"])
                self.assertRegex(result["error"], reason)
            finally:
                path.write_bytes(raw)

    def test_helic_retirement_after_return(self):
        result = self.fixture(HELIC)
        self.assertTrue(result["passed"], result)
        self.assertEqual((result["returned"], result["retired"], result["released"]), (400, 401, 401))
        self.assertEqual([r["page"] for r in result["replies"]], [210, 211, 212, 213, 214])
        self.reject("one.trace", "EDGE 401 Helic_10 22 3 4 0 2 3\nAUTO 401 END_SCENE",
                    "AUTO 400 END_SCENE", "retirement")
        self.reject("one.trace", "1 0 0 1 14 4", "1 0 0 1 14 2", "hero")
        self.reject("one.trace.ai", "112 1 eProc_SendMusicRequest", "112 1 eProc_FixePositionPerso", "99")
        self.reject("one.trace.ai", "116 111 3 eCond_IsCustomBitSet 1",
                    "116 111 3 eCond_IsCustomBitSet 0", "receipts")
        self.reject("one.trace.ai", "105 115 1 eCond_PressedBut 0", "105 115 1 eCond_Different 0", "poll")
        self.reject("one.trace.ai", "100 111 3 eCond_IsCustomBitSet 0",
                    "100 111 3 eCond_IsCustomBitSet 1", "wait")
        self.reject("one.trace", "115 30 49 0 3 2", "115 30 49 0 3 1", "captions")
        self.reject("one.trace", "111 30 45 0 4 2", "111 30 45 0 4 8", "hero")

    def test_batam_durable_entry_and_pages(self):
        result = self.fixture(BATAM)
        self.assertTrue(result["passed"], result)
        self.assertEqual([r["page"] for r in result["replies"]], [216, 217, 218, 219, 220, 221, 222,
                                                                  224, 225, 226, 227])
        self.assertEqual(result["health_epoch"], 789)
        self.assertEqual(result["votes"]["sources"], [5, 7, 9, 111])
        self.reject("one.trace", "400 EXIT", "400 TEST_EXIT", "boundary")
        self.reject("one.trace", "5 4\nAUTO", "5 6\nAUTO", "AUTO")
        self.reject("one.trace.ai", "IsInDemoMode 0", "IsInDemoMode 1", "C124")
        for tick in (1, 2):
            self.reject("one.trace.ai", f"{tick} 14 1 eMetaAction_FrozenWait",
                        f"{tick} 14 1 eMetaAction_Wait", "FrozenWait")
        self.reject("one.trace.ai", "eCond_IsValidText 1", "eCond_IsValidText 0", "E109")
        self.reject("one.trace.ai", "eProc_ChangeMap ", "eProc_ChangeMapNoAutosave ", "autosaving")
        self.reject("one.trace.ai", "115 18 2 eProc_ChangeOneCustomBit",
                    "115 18 2 eProc_ChangeMyComport", "receipts")
        self.reject("one.interaction.log", "43 1 0 0", "42 1 0 0", "wait")
        self.reject("one.trace.ai", "93 14 3 eCond_Equal 1", "93 14 3 eCond_Equal 0", "E102")
        self.reject("one.trace.ai", "78 18 1 eFunc_GetHitPointsMax", "78 18 1 eFunc_GetHitPoints", "215")
        self.reject("exit-proof.txt", "Boat01", "Boat02", "exit-proof")
        self.reject("two.trace", "46 3", "46 2", "startup")
        self.reject("two.movement.log", "MOVE1 43 2 2", "MOVE1 43 2 3", "Replaced")
        self.reject("p4.log", "LEVEL 401 Boat01", "LEVEL 401 Boat02", "socket visit")
        self.reject("final/entry-update.log", "APPLIED 1", "APPLIED 0", "pre-actor")

    def test_votes_ownership_and_no_leak(self):
        result = self.fixture(HELIC)
        self.assertTrue(result["passed"], result)
        self.reject("accepted.log", "111 1 4 4 4", "111 1 4 5 4", "vote")
        self.reject("p4.log", "SKIP 111 1", "SKIP 111 2", "vote")
        self.reject("p3.log", "VOTE 10 1 15 7", "VOTE 10 1 7 7", "vote")
        self.reject("p2.log", "DRIVERS 100 15 1 2 3 4 1 2 3 4", "DRIVERS 100 15 1 2 3 4 1 2 3 5", "connection")
        self.reject("votes/skip-applied.txt", "113 1", "110 1", "approval")
        self.reject("votes/audience.log", "1 2 3 4\n", "1 2 3 5\n", "generation-bound")
        self.reject("votes/decision.log", "112 1", "111 1", "generation-bound")
        self.reject("native.input.log", "FRAME 3200 32", "POLL 3193 3 11 3 4 1 OK 0\nFRAME 3200 32",
                    "movie poll")
        self.reject("session.world.log", "SAMPLES 36 0 0", "SAMPLES 36 1 12", "exposed")
        self.reject("session.world.log", "OWNERS 190 1 2 3 4", "OWNERS 190 1 2 3 5", "party")
        self.reject("one.movement.log", "MOVE1 150 3 7", "MOVE1 150 3 8", "Replaced")
        self.reject("one.movement.log", "MOVE1 32 2 6 Helic_10 0", "MOVE1 32 2 6 Helic_10 1", "movie step")
        self.reject("one.movement.log", "MOVE1 7 2 6 Helic_10 0 29439 0 767 1 7 0 0 1",
                    "MOVE1 7 2 6 Helic_10 0 29439 0 767 1 7 0 0 0", "movie step")
        self.reject("one.trace.ai", "114 115 1 eCond_PressedBut 1", "114 115 1 eCond_JustPressedBut 1",
                    "Unapproved button")
        self.reject("relay.input.log", "RECV 2402 1 1 9 1 24 24", "RECV 2402 1 1 9 2 24 24", "commit")
        (self.folder/"DIAGNOSTIC-SYNTHETIC.txt").touch()
        self.assertRegex(self.inspect()["error"], "interrupted")

    def test_unanimity_without_a_delayed_hold_is_not_a_pass(self):
        # A consistent fourth acceptance, even with a correct marker and
        # socket transcripts, cannot backdate the three-vote observation.
        states = [("VOTE", t, 1, 15, mask) for t, mask in zip((4, 6, 8, 10, 112), (0, 1, 3, 7, 15))]
        for last in (11, 92, 110):
            logs, accepted = {}, []
            for i, t in enumerate((5, 7, 9, last), 1):
                logs[i] = states[:i]+[("SKIP", t, 1)]+states[i:]
                accepted.append(["ACCEPT", t+1, t, 1, i, i, i])
            report = dict(released=401, replies=[dict(held=91, waiting=93, answer=114)])
            with self.subTest(last=last), self.assertRaisesRegex(ValueError, "delayed fourth"):
                movie.ballots(HELIC, logs, accepted, [["113", "1", "Helic_10", "15"]], report)

    def test_stalled_openings_report_the_first_unanswered_caption(self):
        for site, caption in ((BATAM, 216), (HELIC, 210)):
            with self.subTest(site=site.level), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                native(root, site)
                events = [row for row in movie.rows(root/"one.trace") if int(row[1]) <= 90]
                report = {}
                with self.assertRaisesRegex(ValueError, "handback|departure"):
                    movie.timeline(events, site, 6000, report)
                self.assertEqual(report["pending_caption"], dict(page=caption, opened=90))

    def test_delayed_reader_requires_both_and_complete_rows(self):
        stream = BytesIO(b"BOOL 11 Batam_20:18:Gen_Cinematique:THX_BlaBla 9 0 1 0\n"
                         b"BOOL 50 Batam_20:14:Gen_Cinematique:THX_Spielberg 43 0 1 0\n"
                         b"BOOL 70 Batam_20:14:Gen_Cinematique:THX_Spielberg 43 1 0")
        active = {}
        self.assertFalse(movie.read_wait(stream, BATAM, 45, active))
        self.assertEqual(active, {18: 11})
        self.assertFalse(movie.read_wait(stream, BATAM, 67, active))
        self.assertTrue(movie.read_wait(stream, BATAM, 70, active))
        self.assertTrue(stream.readline().startswith(b"BOOL 70"))

    def test_helic_proxy_retires_on_previous_pass_only_with_terminal_dispatch(self):
        report = dict(finish=400, returned=400, released=400, requests=[],
                      captions={214: (280, 320)}, speaker=[(400, 2, 1), (400, 1, 2)])
        prior = [*movie.MATCH, ("eCond_IsPersoActive", 1), movie.WRITE,
                 ("eCond_Different", 0), ("eKeyWord_FinBoucle", -1), ("eCond_Ou", 1), *movie.CAPTION]
        calls = {(399, 111, 3): prior,
                 (399, 112, 1): movie.MAIL+[movie.NO]*12+[movie.YES, ("eProc_SendMusicRequest", -1), movie.KILL],
                 (400, 111, 3): [movie.TEXT, movie.DIFF, *movie.MATCH, *[movie.NO]*4, movie.YES,
                                 ("eProc_ChangeComport", -1), ("eProc_ChangeComportReflex", -1),
                                 movie.BIT_WRITE, movie.BIT_WRITE, movie.SWITCH],
                 (400, 1, 1): [("eProc_ChangeMyComportAndMyReflex", -1)]}
        movie.completion(HELIC, calls, report)
        self.assertEqual(report["retired"], 399)
        for i in (3, 4, 6, len(prior)-1):
            with self.subTest(i=i), self.assertRaisesRegex(ValueError, "E99"):
                movie.completion(HELIC, {**calls, (399, 111, 3): prior[:i]+prior[i+1:]}, report)
        with self.assertRaisesRegex(ValueError, "cleanup"):
            movie.completion(HELIC, calls, dict(report, speaker=[]))

    def test_special_fx_needs_its_own_mailbox_and_write(self):
        report = dict(finish=400, requests=[(400, 15, 2)])
        ops = [*movie.MAIL, movie.NO, movie.NO, movie.YES, ("eProc_SetBooleanInArray", -1),
               *movie.SAVE, movie.EXIT]
        movie.completion(BATAM, {(400, 15, 2): ops}, report)
        for i in (0, 2, 4, 6, 8):
            with self.subTest(i=i), self.assertRaisesRegex(ValueError, "99"):
                movie.completion(BATAM, {(400, 15, 2): ops[:i]+ops[i+1:]}, report)


if __name__ == "__main__":
    unittest.main()
