"""Offline only: python -B -m unittest qa.test_ly_handoff."""
from contextlib import redirect_stdout, redirect_stderr
from io import BytesIO, StringIO
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import ly_handoff as ly
from qa.test_barrel_panels import pair


DONE, START, GRANT, END = 1020, 1021, 1150, 1400
ANSWERS = [1030+5*i for i in range(24) if i not in (10, 21, 22)]


def throws(run):
    """Extend the two-throw replay by one return and a distinct #19 blast."""
    data = pair()
    events = data["host.trace"].splitlines()[1:]
    events.extend(["EDGE 1 Bast_22 19 14 18 0 1 2", "EDGE 1 Bast_22 48 32 38 0 1 2",
                   "EDGE 1 Bast_22 45 29 35 0 1 6", "EDGE 1 Bast_22 49 29 39 0 1 2",
                   "EDGE 1 Bast_22 34 23 27 0 1 3"])
    calls = data["host.trace.ai"].splitlines()
    movement = data["host.movement.log"].splitlines()
    world = data["session.world.log"].splitlines()
    for lines in (events, calls, movement, world):
        original = lines.copy()
        if lines is movement or lines is world:
            lines[:] = [line for line in original if int(line.split()[1]) <= 527]
        for line in original:
            fields = line.split()
            tick = int(fields[1])
            if tick < 48 or fields[0] == "EDGE" and (tick == 57 or tick == 48 and fields[3] != "21"):
                continue
            fields[1] = str(tick+480)
            if fields[0] == "EDGE" and fields[3] == "22":
                fields[3] = "19"
            if fields[0] == "MOVE1" and tick == 48:
                fields[-3:] = world[526*6].split()[-3:]
            if fields[0] in ("STATE", "MOVE1") and tick >= 304:
                for i, delta in zip((-3, -2, -1), (19.088, .60246, 2.0156)):
                    if tick > 304 or fields[0] == "STATE":
                        fields[i] = str(float(fields[i])+delta)
            if fields[0] == "WORLD" and tick >= 304:
                actor = fields[6].split(",")
                for i, delta in enumerate((19.088, .60246, 2.0156), 6):
                    actor[i] = str(float(actor[i])+delta)
                fields[6] = ",".join(actor)
            lines.append(" ".join(fields))
    pool = data["host.pool.log"]
    for t in range(538, 1018):
        if t == 559:
            pool += "RETIRE 2 2\n"
        if t == 1007:
            pool += "SPAWN 2 3 7 Flash Alw_Explosion_m\nPLACE 2 3 0 191.763 9.2616 -39.7305\n"
        pool += f"FRAME 2 {t}\n"
    (run/"host.pool.log").write_text(pool)
    (run/"host.movement.log").write_text("\n".join(movement)+"\n")
    (run/"shot.log").write_text(data["shot.log"]+"SHOT Bast_22 559 RELEASE 7 10 0 0 0 0 _ _\n"
                                "SHOT Bast_22 1007 ALLOC 7 11 0 0 0 0 Flash Alw_Explosion_m\n")
    return events, calls, world


def native(run, voted, reentry=False):
    events, calls, world = throws(run)
    events.extend([f"EDGE {DONE} Bast_22 48 32 38 0 2 3", f"EDGE {START} Bast_22 45 29 35 0 6 4"])
    for rule in (1, 2, 3):
        calls.extend([f"Bast_22 1 48 {rule} eCond_IsValidObject 1",
                      f"Bast_22 {DONE} 48 {rule} eCond_IsValidObject 0"])
    calls.append(f"Bast_22 {DONE} 48 4 eCond_Equal 1")
    if reentry:
        calls.append(f"Bast_22 {DONE} 48 4 eCond_IsValidObject 1")
    calls.extend([f"Bast_22 {DONE} 48 4 {ly.CHANGE} -1", f"Bast_22 {START} 45 1 eCond_IsCustomBitSet 1"])
    if reentry:
        # I2r4 checks another object before writing; I3r1 executes immediately
        # after the switch, reusing I2r1's node name but not its operand.
        calls.extend(["Bast_22 1017 48 1 eCond_IsValidObject 1",
                      "Bast_22 1018 48 1 eCond_IsValidObject 0",
                      f"Bast_22 {DONE} 48 4 {ly.SWITCH} -1",
                      f"Bast_22 {DONE} 48 1 eCond_IsValidObject 1",
                      f"Bast_22 {START} 48 3 eCond_IsValidObject 1",
                      f"Bast_22 {START} 45 1 eProc_ActivateObject -1"])
    (run/"accepted.log").write_text("")
    if voted:
        events.append(f"AUTO {START} SCENE 45 1")
        (run/"dialogue").mkdir()
        (run/"dialogue/skip-applied.txt").write_text("1029 1 Bast_22 15\n")
        (run/"accepted.log").write_text("".join(
            f"ACCEPT {1023+i} {1023+i} 1 {i} {i} {i}\n" for i in range(1, 5)))
    for i in range(24):
        t = 1030+5*i
        events.extend([f"EDGE {t-2} Bast_22 49 29 39 0 2 3", f"EDGE {t+2} Bast_22 49 29 39 0 3 2"])
        if t in ANSWERS:
            calls.extend([f"Bast_22 {t-1} 49 1 {ly.HELD} 0", f"Bast_22 {t} 49 1 {ly.HELD} 1",
                          f"Bast_22 {t} 49 2 {ly.CHANGE} -1", f"Bast_22 {t+1} 45 3 eCond_IsCustomBitSet 1",
                          f"Bast_22 {t+1} 45 3 {ly.CHANGE} -1"])
    events.append(f"EDGE {GRANT} Bast_22 45 29 35 0 4 2")
    if voted:
        events.append(f"AUTO {GRANT} END_SCENE 45 1")
    if reentry:
        events.extend([f"EDGE {GRANT} Bast_22 49 29 39 0 2 1", f"EDGE {GRANT} Bast_22 49 29 39 0 1 2"])
        calls.extend([f"Bast_22 {GRANT} 49 1 {ly.SWITCH} -1",
                      f"Bast_22 {GRANT} 49 1 eProc_DesactivateObject -1",
                      f"Bast_22 {GRANT} 49 1 {ly.SWITCH} -1"])
    events.extend(["EDGE 1300 Bast_22 34 23 27 0 3 5", "EDGE 1301 Bast_22 34 23 27 0 5 4",
                   "EDGE 1399 Bast_22 34 23 27 0 4 2", f"BOUNDARY {END} EXIT learn_60 0"])
    calls.extend([f"Bast_22 {GRANT} 45 1 eProc_SetBooleanInArray -1",
                  "Bast_22 1300 34 1 eFunc_DistanceToPerso -1", "Bast_22 1300 34 1 eCond_Lesser 1",
                  "Bast_22 1301 34 1 eFunc_GenerateObject -1", "Bast_22 1301 34 1 eCond_Alw_IsMine 1",
                  "Bast_22 1399 34 1 eCond_Alw_IsMine 1", "Bast_22 1399 34 1 eCond_Equal 1",
                  "Bast_22 1400 34 1 eProc_SetUsedExitIdentifier -1", "Bast_22 1400 34 28 eCond_Equal 1",
                  "Bast_22 1400 34 28 eProc_ChangeMap -1"])
    for name, lines in (("host.trace", events), ("host.trace.ai", calls)):
        lines.sort(key=lambda s: int(s.split()[1]))
        if name == "host.trace":
            lines.insert(0, "VISIT 1 Bast_22")
        (run/name).write_text("\n".join(lines)+"\n")
    (run/"host.life.log").write_text("GRAPPLE_SAVE 1152 GRAPPLE\n")
    (run/"host.interaction.log").write_text("".join(f"LEVEL {t} {t} Bast_22\n" for t in range(1, END+1)))
    return world


def streams(run, entry, voted=False, world=None):
    end = END if world else 0
    fields = ly.world_values(entry)
    flags = " ".join(map(str, fields[:7]))
    def cells(t, owned):
        words = list(fields[7:])
        if not owned:
            words[34] &= ~64
        return f"CELLS {t} "+" ".join(map(str, words))
    (run/"checkpoint-state.entry").write_bytes(entry)
    (run/"checkpoint.log").write_text("ENTRY Learn_60 PLAYER\n")
    (run/"entry-update.log").write_text(f"ENTRY Learn_60\nFLAGS 1 {flags}\n{cells(1, False)}\n"
                                       f"APPLIED 1\nFLAGS 2 {flags}\n{cells(2, True)}\n")
    level = "Bast_22" if end else "Learn_60"
    (run/"route.json").write_text(json.dumps(dict(level=level, seat=2, watch=ly.WATCH)))
    prefix = "CAMPAIGN 1 Bast_22 1\nChanging level Bast_22 -> Learn_60\n" if end else ""
    (run/"host.log").write_text(prefix+f"CAMPAIGN 2 Learn_60 {end+1}\n")
    dest = run/"arrival" if end else run
    dest.mkdir(exist_ok=True)
    (dest/"arrival.trace").write_text("VISIT 1 Learn_60\n")
    (dest/"arrival.interaction.log").write_text("".join(
        f"LEVEL {t+end} {t} Learn_60\n" for t in range(1, ly.REST+1)))
    wire = ["LEVEL 1 Bast_22"] if end else []
    host = []
    for t in range(1, end+ly.REST+1):
        if t == end+1:
            wire.append(f"LEVEL {t} Learn_60 152 1 2")
        if world and t <= 1017:
            state, extra, keys, owners, life, actors = world[(t-1)*6:t*6]
            actors = [item for item in actors.split()[6:] if "sparadrap" not in item]
        else:
            p1 = "152 -220 -25" if t >= 1300 else "0 0 0"
            state = f"STATE {t} {p1} 1 1 2 3"
            extra, owners, life = f"EXTRA {t} 12 1 2 3 12 30 1 2 3 12 30", f"OWNERS {t} 1 2 3 4", f"LIFE {t} 0 0 0 0 0"
            mask = 32 if not voted and t in ANSWERS else int(1290 <= t <= 1300)
            keys, actors = f"KEYS {t} {mask} 0 0 0", []
        if t < end:
            for uid, hit in ((23, 57), (22, 537), (19, 1017)):
                pos = ",".join(map(str, ly.barrels.PANELS[uid]))
                actors.append(f"{uid},sparadrap_metal,STN_sparadrap_m,{11 if t > hit else 14},0,0,{pos}")
        common = [f"SCENE {t} {int(voted and START <= t < GRANT)}", keys]
        if t != end:
            common.extend([f"FLAGS {t} {flags}", cells(t, not end or t >= GRANT)])
        host.extend([state, extra, owners, life, *common, f"WORLD {t} 12 12 {len(actors)} 0 "+" ".join(actors)])
        wire.extend([*common, f"ACTIVE {t} 15"])
        if voted and t in (START, 1024, 1025, 1026, 1027):
            wire.append(f"VOTE {t} 1 15 {0 if t == START else (1 << (t-1023))-1}")
    (run/"session.world.log").write_text("\n".join(host)+"\n")
    for seat in range(1, 5):
        (run/f"peer-{seat}.log").write_text("\n".join(wire)+"\n")


def seal(folder):
    meta = dict(version=1, mode="diagnostic-start", watch=ly.WATCH, host_sha256="b"*64,
                rules_sha256=ly.digest(ly.RULES), files=ly.inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta))


def fixture(folder, voted=False, reentry=False, checkpoint=1152):
    run, restart = folder/"play", folder/"restart"
    before = run/"before"
    before.mkdir(parents=True)
    restart.mkdir()
    (folder/ly.DIAGNOSTIC).touch()
    game = Campaign(run/"campaign.json", [ly.SOURCE, ly.TARGET], ly.SOURCE, dedicated=True)
    slot = Progress.for_campaign(run/"campaign.json", 1)
    (before/"checkpoint.txt").write_text(f"CP1 Bast_22 {checkpoint} 1 2 3 4 5 6\n")
    (before/"checkpoint-state.bin").write_bytes(world_snapshot(ly.SOURCE, checkpoint, earned=checkpoint >= GRANT))
    slot.save(before, ly.SOURCE)
    ly.copy_slot(run, before)
    entry = world_snapshot(ly.TARGET, END, earned=True, player=True)
    game.advance(ly.TARGET, (152, 1, 2), prepare=Progress.prepare_transfer(entry))
    (run/"checkpoint-state.exit").write_bytes(entry)
    (run/"exit-proof.txt").write_text("1400 Bast_22 learn_60 0\n")
    (run/"transition-entry.txt").write_text("1400 152 1 2\n")
    (run/"transition.txt").write_text("1400 learn_60\n")
    streams(run, entry, voted, native(run, voted, reentry))
    ly.copy_slot(run, restart)
    (restart/"initial.json").write_text(json.dumps(ly.companions(restart)))
    streams(restart, entry)
    seal(folder)


class HandoffTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)

    def test_complete_replay_and_unanimous_dialogue(self):
        fixture(self.folder, True)
        result = ly.audit(self.folder)
        self.assertEqual(result["panels"], [23, 22, 19])
        self.assertEqual(result["world_bit_1095"], GRANT)
        self.assertEqual(result["dialogue"], dict(answers=ANSWERS, votes=[1024, 1025, 1026, 1027]))
        self.assertEqual(result["restart"], "entry")
        self.reject("play/accepted.log", "1 3 3 3", "1 3 5 3", "lease")
        self.reject("play/dialogue/skip-applied.txt", "1029", "1027", "approval")
        self.reject("play/host.trace", "4 2\nAUTO", "4 8\nAUTO", "award behavior")

    def reject(self, name, old, new, reason):
        path = self.folder/name
        original = path.read_text()
        self.assertIn(old, original)
        path.write_text(original.replace(old, new, 1))
        seal(self.folder)  # exercise semantic checks independently of hashes
        with self.assertRaisesRegex((ValueError, RuntimeError), reason):
            ly.audit(self.folder)
        path.write_text(original)

    def test_controller_reentry_and_speaker_reset(self):
        fixture(self.folder, voted=True, reentry=True)
        result = ly.audit(self.folder)
        self.assertEqual(result["controller_completed"], DONE)
        self.assertEqual(result["retired"][19], 1018)
        self.assertEqual(result["dialogue"]["votes"], [1024, 1025, 1026, 1027])
        self.assertEqual(ly.diagnose(self.folder)["validity"], {r: (DONE, 0) for r in (1, 2, 3)})
        ai = "play/host.trace.ai"
        for edit in (
            (ai, "1 48 2 eCond_IsValidObject 1", "1 48 5 eCond_IsValidObject 1", "machine 22"),
            (ai, "1017 48 1 eCond_IsValidObject 1", "1017 48 1 eCond_IsValidObject 0", "retirement"),
            (ai, "1020 48 1 eCond_IsValidObject 0", "1020 48 1 eCond_IsValidObject 1", "machine 19"),
            (ai, "1020 48 4 eCond_Equal 1", "1020 48 4 eCond_Equal 0", "threshold"),
            (ai, "1020 48 4 eProc_ChangeOneCustomBit", "1020 48 5 eProc_ChangeOneCustomBit", "threshold"),
            (ai, "1020 48 4 eProc_ChangeMyComport", "1020 48 3 eProc_ChangeMyComport", "machine 19"),
            (ai, "1021 45 1 eProc_ActivateObject", "1021 45 2 eProc_ActivateObject", "speaker reset"),
            (ai, "1150 49 1 eProc_DesactivateObject", "1150 49 2 eProc_DesactivateObject", "speaker reset"),
            ("play/host.trace", "19 14 18 0 2 3", "19 14 18 0 2 4", "panel hits"),
            ("play/host.trace", "49 29 39 0 2 1", "49 29 39 0 2 3", "caption intervals"),
            ("play/accepted.log", "ACCEPT 1027 1027 1 4 4 4\n", "", "unanimous"),
            ("play/peer-2.log", "VOTE 1027 1 15 15", "VOTE 1027 1 15 7", "votes"),
            ("play/host.life.log", "GRAPPLE_SAVE 1152", "GRAPPLE_SAVE 1149", "award window"),
        ):
            with self.subTest(edit=edit):
                self.reject(*edit)

    def test_movie_reset_cannot_use_unvoted_space(self):
        fixture(self.folder, reentry=True)
        with self.assertRaisesRegex(ValueError, "speaker reset"):
            ly.audit(self.folder)

    def test_space_and_negative_controls(self):
        fixture(self.folder)
        self.assertEqual(ly.audit(self.folder)["dialogue"]["votes"], [])
        for edit in (
            ("play/host.trace.ai", "1150 45 1", "1150 45 2", "unique Ly"),
            ("play/host.trace.ai", "1030 49 1 eCond_PressedBut 1", "1030 49 1 eCond_PressedBut 0", "21 distinct"),
            ("play/host.trace.ai", "1031 45 3", "1031 45 1", "acknowledgment"),
            ("play/host.trace.ai", "1085 49 1 eCond_PressedBut 1", "1080 49 1 eCond_PressedBut 1", "unordered"),
            ("play/host.trace.ai", "1400 34 28 eProc", "1400 34 27 eProc", "requester"),
            ("play/session.world.log", " 0 "+"2147483648 "*9+"2147483648\n",
             " 64 "+"2147483648 "*9+"2147483648\n", "clear to set"),
            ("play/host.trace", "1400 EXIT", "1400 TEST_EXIT", "native EXIT"),
            ("play/host.movement.log", "MOVE1 974 2 2", "MOVE1 974 2 8", "input"),
            ("play/host.life.log", "GRAPPLE_SAVE", "FORCED", "grapple save"),
            ("play/peer-4.log", "CELLS 1150 2147483648", "CELLS 1150 0", "mismatch"),
            ("play/transition-entry.txt", "152 1", "150 1", "entry bytes"),
            ("play/route.json", '"seat": 2', '"seat": 2, "synthetic_grapple_bit": 1095', "Synthetic"),
            ("restart/entry-update.log", "APPLIED 1", "APPLIED 0", "application"),
            ("restart/peer-2.log", "CELLS 1 2147483648", "CELLS 1 0", "mismatch"),
            ("restart/arrival.interaction.log", "LEVEL 1 1", "LEVEL 2 1", "clock"),
        ):
            with self.subTest(edit=edit):
                self.reject(*edit)

    def partial(self, **options):
        fixture(self.folder, **options)
        run = self.folder/"play"
        for path in (run/"before").iterdir():
            shutil.copyfile(path, run/path.name)
        (run/"host.log").write_text("CAMPAIGN 1 Bast_22 1\n")
        for path in (run/"host.trace", run/"host.trace.ai", run/"host.interaction.log",
                     run/"session.world.log", *run.glob("peer-*.log")):
            path.write_text("".join(line for line in path.read_text().splitlines(keepends=True)
                                    if int(line.split()[1]) < 1290))
        for name in ("checkpoint-state.entry", "entry-update.log"):
            (run/name).unlink()
        shutil.rmtree(self.folder/"restart")
        shutil.rmtree(run/"arrival")
        return run

    def test_partial_grant_preserves_save_diagnosis_without_exit_credit(self):
        run = self.partial()
        result = ly.diagnose(self.folder)
        self.assertFalse(result["verified"])
        self.assertEqual(result["primary_save"], {"tick": 1152, "source": "GRAPPLE"})
        self.assertEqual(result["shared_through"], GRANT+30)
        (run/"checkpoint-state.bin").write_bytes(world_snapshot(ly.SOURCE, 1152))
        self.assertIn("Changed rescue checkpoint", ly.diagnose(self.folder)["incomplete_rescue"])
        seal(self.folder)
        with self.assertRaisesRegex(ValueError, "boundary"):
            ly.audit(self.folder)

    def test_voted_grant_does_not_promote_a_pregrant_checkpoint(self):
        run = self.partial(voted=True, reentry=True, checkpoint=900)
        (run/"host.life.log").write_text("")
        result = ly.diagnose(self.folder)
        self.assertFalse(result["verified"])
        self.assertNotIn("primary_save", result)
        self.assertEqual(result["rescue"]["world_bit_1095"], GRANT)
        self.assertIn("900 predates grant at 1150", result["incomplete_rescue"])
        (run/"accepted.log").write_text("")
        result = ly.diagnose(self.folder)
        self.assertNotIn("rescue", result)
        self.assertIn("unanimous", result["incomplete_rescue"])

    def test_incomplete_capture_never_asserts_or_launches(self):
        path = self.folder/"one.trace"
        path.write_text("VISIT 1 Bast_22\nEDGE 3 Bast_22 23 14 18 0 2 3\n")
        path.with_suffix(".trace.ai").write_text("Bast_22 8 48 3 eCond_IsValidObject 0\n")
        output = StringIO()
        with patch.object(ly, "record") as launch, redirect_stdout(output), redirect_stderr(output):
            args = ["--audit", str(self.folder)]
            self.assertEqual(ly.main(args+["--observe"]), 0)
            self.assertEqual(ly.main(args), 1)
            launch.assert_not_called()
        self.assertIn('"verified": false', output.getvalue())
        self.assertNotIn("PASS", output.getvalue())

    def test_partial_host_carry_is_visible_despite_pilot_stop(self):
        run = self.folder
        (run/"route.json").write_text(json.dumps(dict(resupply="Missing P2 carry of barrel 21",
                                                      approach=dict(end=1673))))
        (run/"host.trace").write_text("VISIT 1 Bast_22\nEDGE 1588 Bast_22 21 16 20 0 6 4\n")
        barrel = "21,tonneau_boum,BNT_TonneauFuse,14,0,0,184.253,-70.4349,-46.2343"
        (run/"session.world.log").write_text(
            f"WORLD 1588 12 12 1 0 {barrel},32\nWORLD 1589 12 12 1 0 {barrel},32\n"
            f"WORLD 1590 12 12 1 1 {barrel},32\nWORLD 1591 12 12 1 0 {barrel},16\n"
            f"WORLD 1673 12 12 1 0 {barrel},32\n")
        result = ly.diagnose(run)
        self.assertFalse(result["verified"])
        self.assertEqual(result["approach"]["end"], 1673)
        self.assertEqual(result["edges"], [(1588, 21, 6, 4)])
        self.assertEqual(result["host_p2_carry"], [[1588, 1589], [1673, 1673]])

    def test_prompt_wait_release_and_vote_gate(self):
        prompt = ly.Prompt()
        stream = BytesIO(b"Bast_22 9 45 1 eCond_PressedBut 0\nBast_22 10 49 1 eCond_PressedBut 0")
        prompt.update(stream, 10)
        self.assertEqual(prompt.command(10, 0, "auto"), 0)
        pos = stream.tell()
        stream.seek(0, 2)
        stream.write(b"\n")
        stream.seek(pos)
        prompt.update(stream, 9)
        self.assertEqual(prompt.command(9, 0, "auto"), 0)
        prompt.update(stream, 10)
        self.assertEqual(prompt.command(10, 0, "auto"), 32)
        prompt.update(BytesIO(b"Bast_22 11 49 1 eCond_PressedBut 1\n"), 11)
        self.assertEqual(prompt.command(11, 0, "auto"), 0)
        prompt.update(BytesIO(b"Bast_22 13 49 1 eCond_PressedBut 0\n"), 13)
        self.assertEqual(prompt.command(13, 0, "auto"), 0)
        self.assertEqual(prompt.command(13, 7, "auto"), "vote")
        self.assertEqual(prompt.command(13, 7, "space"), 0)
        self.assertEqual(prompt.command(100, 7, "auto"), 0)


if __name__ == "__main__":
    unittest.main()
