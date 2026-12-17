"""Offline evidence fixtures only. Run python -B -m unittest qa.test_mask_handoff."""
import asyncio
from contextlib import ExitStack, contextmanager, redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import mask_handoff as probe


EXIT, GRANT = 16, 7
COUNT = EXIT+60
VOTED_EXIT = 54
ANSWERS = list(range(14, 39, 4))


def cells(t, key=None):
    words = world_padding()
    if key:
        words[34] |= 1 << (key-1089)
    return f"CELLS {t} "+" ".join(map(str, words))


def snapshots(run, scene, key, restart, end, dialogue_vote, exit_reset=False):
    host, wire = [], []
    count = probe.RESTART if restart else end+60
    for t in range(1, count+1):
        source = not restart and t <= end
        if t == 1 or not restart and t == end+1:
            wire.append(f"LEVEL {t} "+(scene if source else "Raycap 0 1 2"))
        token = int(source and 3 <= t and (t < end or exit_reset))
        progress = [] if source and t == end else [
            f"FLAGS {t} 0 0 0 0 0 0 0", cells(t, None if source and t < GRANT else key)]
        common = [f"MAXHP {t} 30 30", f"SCENE {t} {token}", f"EGATE {t} 0",
                  f"EXTRA {t} 12 1 2 3 12 30 1 2 3 12 30", f"KEYS {t} 0 0 0 0"]
        pair = [f"STATE {t} 1 2 3 1 1 2 3", f"WORLD {t} 12 12 0 0"]
        host.extend([f"LIFE {t} 0 0 0 0 0", *common, *progress, f"OWNERS {t} 1 2 3 4", *pair])
        wire.extend([f"LIFE {t} 0 0", *progress, *common, f"ACTIVE {t} 15", *pair])
        if source and dialogue_vote and 6 <= t <= 10:
            wire.append(f"VOTE {t} 1 15 {(1 << (t-6))-1}")
        if source and exit_reset and t == end:
            wire.append(f"VOTE {t} 1 15 0")
    (run/"session.world.log").write_text("\n".join(host)+"\n", encoding="ascii")
    names = [f"NAME {n} Player {n}" for n in range(1, 5)]
    for seat in range(1, 5):
        lines = [f"ID {seat}", "ROSTER 15", *names, "GENERATIONS 1 2 3 4", *wire]
        (run/f"peer-{seat}.log").write_bytes(("\n".join(lines)+"\n").encode())


def seal(folder, scene, dialogue_vote=False):
    meta = dict(version=1, mode="diagnostic-start", scene=scene, frames=VOTED_EXIT+60 if dialogue_vote else COUNT,
                host_sha256="b"*64, rules_sha256=probe.digest(probe.RULES), files=probe.inventory(folder))
    if dialogue_vote:
        meta["dialogue_vote"] = True
    (folder/"handoff.json").write_text(json.dumps(meta))


def fixture(folder, mask, *, saved_key=None, wire_key=None, dialogue_vote=False, exit_reset=False):
    scene = mask.scene
    end = VOTED_EXIT if dialogue_vote else EXIT
    play, restart = folder/"play", folder/"restart"
    play.mkdir()
    (folder/probe.DIAGNOSTIC).write_text("direct start")
    game = Campaign(play/"campaign.json", [scene, "Raycap"], scene, dedicated=True)
    (play/"before").mkdir()
    for path in play.glob("campaign.json*"):
        shutil.copyfile(path, play/"before"/path.name)
    key = saved_key or mask.key
    raw = world_snapshot("Raycap", end, player=True, keys=(key,))
    game.advance("Raycap", (0, 1, 2), prepare=Progress.prepare_transfer(raw))
    restart.mkdir()
    for path in play.glob("campaign.json*"):
        shutil.copyfile(path, restart/path.name)
    (play/"checkpoint-state.exit").write_bytes(raw)
    (play/"transition.txt").write_text(f"{end} raycap\n")
    (play/"transition-entry.txt").write_text(f"{end} 0 1 2\n")
    (play/"exit-proof.txt").write_text(f"{end} {scene} raycap 0\n")
    thx, partner = (" ".join(map(str, a[1:4])) for a in (mask.controller, mask.partner))
    uid = mask.partner[1]
    startup = dialogue = polls = ""
    if dialogue_vote:
        evidence = play/"dialogue"
        evidence.mkdir()
        (evidence/"accepted.log").write_text("".join(
            f"ACCEPT {6+i} {6+i} 1 {i} {i} {i}\n" for i in range(1, 5)))
        (evidence/"skip-applied.txt").write_text("13 1 Poloc_40 15\n")
        startup = f"EDGE 1 {scene} 14 10 13 0 1 2\n"
        for t in range(5, 50, 4):
            dialogue += f"EDGE {t} {scene} 14 10 13 0 2 3\nEDGE {t+3} {scene} 14 10 13 0 3 2\n"
        polls = "".join(f"{scene} {t} 14 1 eCond_PressedBut 1\n" for t in ANSWERS)
    release = "" if exit_reset else (
        f"EDGE {end} {scene} {thx} 0 4 2\nAUTO {end} END_SCENE {mask.controller[1]} 1\n")
    source = f"""VISIT 1 {scene}
EDGE 1 {scene} {thx} 0 1 6
EDGE 1 {scene} 1 0 0 1 1 14
{startup}EDGE 3 {scene} {thx} 0 6 4
AUTO 3 SCENE {mask.controller[1]} 1
EDGE 3 {scene} {partner} 0 1 2
{dialogue}{release}BOUNDARY {end} EXIT raycap 0
"""
    (play/"a.trace").write_bytes(source.replace("\n", "\r\n").encode())
    (play/"a.trace.ai").write_text(f"""{scene} 4 {mask.controller[1]} 2 eCond_JustPressedBut 0
{scene} {GRANT} {uid} 1 eProc_SetBooleanInArray -1
{polls}{scene} {end} {uid} 1 eProc_ChangeMap -1
""")
    (play/"a.interaction.log").write_text("".join(f"LEVEL {t} {t} {scene}\n" for t in range(1, end+1)))
    for run, base, stop in ((play, end, end+60), (restart, 0, probe.RESTART)):
        (run/"checkpoint-state.entry").write_bytes(raw)
        (run/"checkpoint.log").write_text("ENTRY Raycap PLAYER\n")
        (run/"entry-update.log").write_text(f"""ENTRY Raycap
FLAGS 1 0 0 0 0 0 0 0
{cells(1)}
APPLIED 1
FLAGS 2 0 0 0 0 0 0 0
{cells(2, key)}
""")
        prefix = f"CAMPAIGN 1 {scene} 1\nChanging level {scene} -> Raycap\n" if base else ""
        (run/"host.log").write_text(prefix+f"CAMPAIGN 2 Raycap {base+1}\nSession complete\n")
        (run/"b.trace").write_text("""VISIT 1 Raycap
EDGE 1 Raycap 12 10 11 0 1 2
EDGE 2 Raycap 12 10 11 0 2 3
EDGE 52 Raycap 12 10 11 0 3 4
""")
        (run/"b.interaction.log").write_text("".join(
            f"LEVEL {t} {t-base} Raycap\n" for t in range(base+1, stop+1)))
        snapshots(run, scene, wire_key or mask.key, not base, end, dialogue_vote, exit_reset)
    seal(folder, scene, dialogue_vote)


class MaskHandoff(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.mask = probe.SCENES["Poloc_10"]
        self.dialogue_vote = False

    @contextmanager
    def change(self, name, old, new, *, reseal=True):
        path = self.root/name
        data = path.read_bytes()
        self.assertIn(old, data)
        try:
            path.write_bytes(data.replace(old, new, 1))
            if reseal:
                seal(self.root, self.mask.scene, self.dialogue_vote)
            yield
        finally:
            path.write_bytes(data)

    def test_independent_scenes_and_cold_visits(self):
        for scene, mask in probe.SCENES.items():
            with self.subTest(scene=scene):
                folder = self.root/scene
                folder.mkdir()
                fixture(folder, mask)
                result = probe.audit(folder)
                self.assertEqual((result["key"], result["grant"], result["exit"], result["restart_ticks"]),
                                 (mask.key, GRANT, EXIT, 120))
                self.assertFalse(result["guardian_credit"])

    def fourth_vote(self, *, exit_reset=False):
        self.mask = probe.SCENES["Poloc_40"]
        self.dialogue_vote = True
        fixture(self.root, self.mask, dialogue_vote=True, exit_reset=exit_reset)

    def test_four_votes_seven_prompts_and_cold_restart(self):
        self.fourth_vote()
        result = probe.audit(self.root)
        self.assertEqual(result["input"], "dialogue-vote")
        self.assertEqual(result["vote_ticks"], [7, 8, 9, 10])
        self.assertEqual((result["approval"], result["dialogue_ticks"]), (13, ANSWERS))
        self.assertEqual((result["key"], result["exit"], result["restart_ticks"]), (1115, VOTED_EXIT, 120))
        self.assertFalse(result["guardian_credit"])

        async def replay(seat):
            wire = (self.root/f"play/peer-{seat}.log").read_bytes()
            reader = asyncio.StreamReader()
            reader.feed_data(wire)
            reader.feed_eof()
            writer = Mock(drain=AsyncMock())
            output = self.root/f"copy-{seat}.log"
            await probe.voting_peer(reader, writer, await reader.readline(), output, seat)
            writer.write.assert_called_once_with(f"SKIP {6+seat} 1\n".encode())
            self.assertEqual(output.read_bytes(), wire)

        for seat in range(1, 5):
            asyncio.run(replay(seat))

    def test_exit_ballot_reset_is_not_a_vote(self):
        self.fourth_vote(exit_reset=True)
        result = probe.audit(self.root)
        self.assertEqual(result["vote_ticks"], [7, 8, 9, 10])
        self.assertEqual(result["arrival"], VOTED_EXIT+1)
        reset = b"VOTE 54 1 15 0\n"
        with self.change("play/peer-4.log", reset, b""):
            with self.assertRaisesRegex(ValueError, "exit vote reset"):
                probe.audit(self.root)
        for old, new in [
                (reset, b"VOTE 54 2 15 0\n"),
                (reset, b"VOTE 54 1 7 0\n"),
                (reset, b"VOTE 54 1 15 1\n"),
                (reset, reset*2),
                (b"LIFE 54 ", b"VOTE 53 1 15 0\nLIFE 54 "),
                (b"VOTE 10 1 15 15\n", b"")]:
            with self.subTest(old=old, new=new), ExitStack() as stack:
                for seat in range(1, 5):
                    stack.enter_context(self.change(f"play/peer-{seat}.log", old, new, reseal=False))
                seal(self.root, self.mask.scene, True)
                with self.assertRaises(ValueError):
                    probe.audit(self.root)

    def test_vote_requires_current_owners_all_peers_and_one_native_approval(self):
        self.fourth_vote()
        for name, old, new in [
                ("play/peer-2.log", b"VOTE 7 1 15 1", b"VOTE 7 2 15 1"),
                ("play/peer-3.log", b"VOTE 10 1 15 15", b"VOTE 10 1 15 7"),
                ("play/dialogue/accepted.log", b"10 10 1 4 4 4", b"10 10 1 3 3 3"),
                ("play/dialogue/accepted.log", b"9 9 1 3 3 3", b"9 9 1 3 5 3"),
                ("play/dialogue/accepted.log", b"9 9 1 3 3 3", b"9 9 1 3 3 4"),
                ("play/dialogue/accepted.log", b"8 8 1 2", b"8 7 1 2"),
                ("play/dialogue/accepted.log", b"8 8 1 2", b"8 8 2 2"),
                ("play/dialogue/accepted.log", b"ACCEPT 10 10 1 4 4 4", b""),
                ("play/dialogue/skip-applied.txt", b"13 1", b"12 1"),
                ("play/dialogue/skip-applied.txt", b"13 1", b"13 2"),
                ("play/dialogue/skip-applied.txt", b"40 15", b"40 7"),
                ("play/dialogue/skip-applied.txt", b"40 15", b"40 15\n13 1 Poloc_40 15")]:
            with self.subTest(name=name, new=new), self.change(name, old, new):
                with self.assertRaises(ValueError):
                    probe.audit(self.root)
        seal(self.root, self.mask.scene)  # cannot downgrade the recording to neutral
        with self.assertRaisesRegex(ValueError, "dialogue"):
            probe.audit(self.root)

    def test_vote_cannot_substitute_for_speaker_departure_or_save(self):
        self.fourth_vote()
        for name, old, new in [
                ("play/a.trace.ai", b"JustPressedBut 0", b"JustPressedBut 1"),
                ("play/a.trace.ai", b"14 1 eCond_PressedBut 1", b"14 1 eCond_PressedBut 0"),
                ("play/a.trace.ai", b"14 1 eCond_PressedBut", b"12 1 eCond_PressedBut"),
                ("play/a.trace.ai", b"14 1 eCond_PressedBut", b"14 2 eCond_PressedBut"),
                ("play/a.trace.ai", b"14 1 eCond_PressedBut", b"14 1 eCond_JustPressedBut"),
                ("play/a.trace.ai", b"18 14 1", b"15 14 1"),
                ("play/a.trace", b"EDGE 13 Poloc_40 14 10 13", b"EDGE 13 Poloc_40 14 10 12"),
                ("play/a.trace", b"EDGE 54 Poloc_40 12", b"EDGE 53 Poloc_40 12 10 11 0 4 8\nEDGE 54 Poloc_40 12"),
                ("play/a.trace.ai", b"7 13 1", b"7 12 1"),
                ("play/a.trace.ai", b"54 13 1", b"54 12 1"),
                ("play/a.trace", b" EXIT ", b" TEST_EXIT "),
                ("play/checkpoint-state.exit", b"OSP2", b"OSP1"),
                ("restart/checkpoint-state.entry", b"OSP2", b"OSP1"),
                ("restart/peer-4.log", cells(120, 1115).encode(), cells(120).encode())]:
            with self.subTest(name=name, new=new), self.change(name, old, new):
                with self.assertRaises(ValueError):
                    probe.audit(self.root)
        (self.root/"restart/skip-applied.txt").write_text("13 1 Poloc_40 15\n")
        seal(self.root, self.mask.scene, True)
        with self.assertRaisesRegex(ValueError, "skip-applied"):
            probe.audit(self.root)

    def test_dialogue_vote_only_for_explicit_fourth_recording(self):
        with patch.object(probe, "record", return_value={}) as record, \
                patch.object(probe.os, "name", "nt"), redirect_stdout(StringIO()):
            self.assertEqual(probe.main(["--record", "--scene", "Poloc_40", "--dialogue-vote"]), 0)
            record.assert_called_once_with(probe.SCENES["Poloc_40"], 9000, True)
        with patch.object(probe, "record", side_effect=AssertionError), redirect_stderr(StringIO()):
            for args in (["--audit", str(self.root)], ["--record", "--scene", "all"],
                         ["--record", "--scene", "Poloc_30"]):
                with self.assertRaises(SystemExit):
                    probe.main([*args, "--dialogue-vote"])

    def test_scene_alone_or_saved_bit_cannot_replace_the_native_grant(self):
        fixture(self.root, self.mask)
        for name, old, new in [
                ("play/a.trace", b"15 12 14", b"14 11 13"),
                ("play/a.trace", b"AUTO 3 SCENE 12", b"AUTO 3 SCENE 13"),
                ("play/a.trace.ai", b"7 15 1", b"6 15 1"),
                ("play/a.trace.ai", b"7 15 1", b"7 14 1"),
                ("play/a.trace.ai", b"16 15 1", b"16 12 1"),
                ("play/a.trace.ai", b"JustPressedBut 0", b"JustPressedBut 1"),
                ("play/a.trace.ai", b"JustPressedBut 0", b"JustPressedBut -1"),
                ("play/a.trace", b" EXIT ", b" TEST_EXIT "),
                ("play/exit-proof.txt", b"raycap 0", b"raycap 1"),
                ("play/transition-entry.txt", b"0 1 2", b"0 2 2"),
                ("play/checkpoint-state.exit", b"OSP2", b"OSP1"),
                ("play/a.interaction.log", b"LEVEL 7 7", b"LEVEL 7 6")]:
            with self.subTest(name=name, old=old), self.change(name, old, new):
                with self.assertRaises(ValueError):
                    probe.audit(self.root)

    def test_no_preowned_lost_or_substitute_mask_even_with_agreeing_peers(self):
        for index, (saved_key, wire_key) in enumerate(((1113, 1112), (1112, 1113), (1112, 1117))):
            folder = self.root/str(index)
            folder.mkdir()
            fixture(folder, self.mask, saved_key=saved_key, wire_key=wire_key)
            with self.assertRaisesRegex(ValueError, "mask"):
                probe.audit(folder)
        fixture(self.root, self.mask)
        for phase, tick in (("play", 1), ("play", 9), ("play", EXIT+1), ("restart", 1), ("restart", 100)):
            with self.subTest(phase=phase, tick=tick), ExitStack() as stack:
                old, new = cells(tick, 1112).encode(), cells(tick).encode()
                if phase == "play" and tick == 1:
                    old, new = new, old
                for name in ("session.world.log", *(f"peer-{n}.log" for n in range(1, 5))):
                    stack.enter_context(self.change(f"{phase}/{name}", old, new, reseal=False))
                seal(self.root, self.mask.scene)
                with self.assertRaisesRegex(ValueError, "mask"):
                    probe.audit(self.root)

    def test_four_raw_streams_and_native_application_required_both_times(self):
        fixture(self.root, self.mask)
        for name, old, new in [
                ("play/peer-4.log", cells(7, 1112).encode(), cells(7).encode()),
                ("play/peer-1.log", b"ACTIVE 17 15", b"ACTIVE 17 7"),
                ("play/peer-2.log", b"LEVEL 17 Raycap", b"LEVEL 17 Poloc_10"),
                ("restart/peer-3.log", b"GENERATIONS 1 2 3 4", b"GENERATIONS 1 2 5 4"),
                ("restart/peer-4.log", b"WORLD 120", b"WORLD 121"),
                ("restart/session.world.log", b"OWNERS 21 1 2 3 4", b"OWNERS 21 1 2 3 5"),
                ("play/entry-update.log", b"APPLIED 1", b"APPLIED 0"),
                ("restart/entry-update.log", b"FLAGS 2 0", b"FLAGS 2 1"),
                ("restart/entry-update.log", cells(1).encode(), cells(1, 1112).encode()),
                ("restart/checkpoint-state.entry", b"OSP2", b"OSP1"),
                ("restart/checkpoint.log", b"ENTRY ", b"REJECT "),
                ("restart/host.log", b"Raycap 1", b"Raycap 17")]:
            with self.subTest(name=name), self.change(name, old, new):
                with self.assertRaises(ValueError):
                    probe.audit(self.root)
        (self.root/"play/skip-applied.txt").touch()
        seal(self.root, self.mask.scene)
        with self.assertRaisesRegex(ValueError, "skip-applied"):
            probe.audit(self.root)

    def short_capture(self):
        fixture(self.root, self.mask)
        play = self.root/"play"
        (play/"b.trace").unlink()
        for path, stop in (("a.trace", b"EDGE 16 "), ("a.trace.ai", self.mask.scene.encode()+b" 16 "),
                           ("a.interaction.log", b"LEVEL 16 ")):
            file = play/path
            file.write_bytes(file.read_bytes().split(stop)[0])
        for name in ("session.world.log", *(f"peer-{n}.log" for n in range(1, 5))):
            file = play/name
            file.write_bytes(file.read_bytes().split(b"LIFE 16 ")[0])
        return play

    def test_short_capture_reports_actual_peer_progress_without_success(self):
        play = self.short_capture()
        partial = probe.partial_report(play, self.mask, EXIT-1)
        self.assertEqual(partial["first_mask_tick"], GRANT)
        self.assertEqual(partial["shared_ticks"], EXIT-1)
        self.assertTrue(partial["scene_active"])
        self.assertEqual(partial["changes"], [])
        self.assertEqual(partial["buttons"]["12:2:eCond_JustPressedBut"]["accepted"], 0)
        with self.assertRaisesRegex(ValueError, "handoff"):
            probe.check_run(play, self.mask, EXIT-1)

    def test_fourth_dialogue_needs_its_own_held_poll_to_diagnose_a_wait(self):
        self.mask = probe.SCENES["Poloc_40"]
        play = self.short_capture()
        with (play/"a.trace").open("a") as out:
            out.write("EDGE 9 Poloc_40 14 10 13 0 2 3\n")
        old = probe.partial_report(play, self.mask, EXIT-1)
        self.assertEqual(old["dialogue_since"], 9)
        self.assertFalse(old["held_action_wait_observed"])
        with (play/"a.trace.ai").open("a") as out:
            out.write("Poloc_40 15 14 1 eCond_PressedBut 0\n")
        waiting = probe.partial_report(play, self.mask, EXIT-1)
        self.assertTrue(waiting["held_action_wait_observed"])
        self.assertEqual(waiting["first_mask_tick"], GRANT)
        with self.assertRaisesRegex(ValueError, "handoff"):
            probe.check_run(play, self.mask, EXIT-1)

    def test_incomplete_capture_is_nonzero_and_never_opens_a_host(self):
        fixture(self.root, self.mask)
        shutil.rmtree(self.root/"restart")
        seal(self.root, self.mask.scene)
        with patch.object(probe, "record", side_effect=AssertionError), \
                redirect_stderr(StringIO()), redirect_stdout(StringIO()):
            self.assertEqual(probe.main(["--audit", str(self.root)]), 1)

    def test_other_campaign_with_same_mask_is_not_a_restart(self):
        fixture(self.root, self.mask)
        other = self.root/"other"
        other.mkdir()
        fixture(other, self.mask)
        shutil.rmtree(self.root/"restart")
        shutil.move(other/"restart", self.root/"restart")
        seal(self.root, self.mask.scene)
        with self.assertRaisesRegex(ValueError, "different save"):
            probe.audit(self.root)


if __name__ == "__main__":
    unittest.main()
