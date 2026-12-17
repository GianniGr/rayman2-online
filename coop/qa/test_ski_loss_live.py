"""Offline only. python -B -m unittest qa.test_ski_loss_live"""
import asyncio
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import ski_loss_live as loss
from qa.test_ski_ride import RELEASE, SOCKETS, installed


OLD = loss.ROOT/"buildlogs/evidence/ski-ride-8ig5owdx/neutral"
TICKS = 1635


def journals(direction=1):
    """Neutral r15 chronology, synthetic shared callback receipt and second process."""
    opening = """VISIT 1 Ski_60
EDGE 1 Ski_60 37 21 27 0 1 2
EDGE 1 Ski_60 1 0 0 1 1 14
EDGE 2 Ski_60 1 0 0 1 14 2
EDGE 2 Ski_60 1 0 0 0 1 10
EDGE 2 Ski_60 37 21 27 0 2 4
EDGE 2 Ski_60 1 0 0 0 10 11
EDGE 3 Ski_60 36 20 26 0 1 2
EDGE 17 Ski_60 36 20 26 0 2 3
EDGE 30 Ski_60 36 20 26 0 3 10"""
    trace = opening+"""
EDGE 68 Ski_60 36 20 26 0 10 4
EDGE 593 Ski_60 53 9 22 0 1 2
EDGE 813 Ski_60 36 20 26 0 4 11
EDGE 814 Ski_60 1 0 0 0 11 10
EDGE 815 Ski_60 37 21 27 0 4 6
EDGE 815 Ski_60 37 21 27 0 6 5
EDGE 815 Ski_60 1 0 0 0 10 3
EDGE 829 Ski_60 1 0 0 0 3 10
EDGE 830 Ski_60 1 0 0 0 10 11
EDGE 834 Ski_60 1 0 0 0 11 15
EDGE 834 Ski_60 1 0 0 0 15 22
EDGE 861 Ski_60 37 21 27 0 5 3
BOUNDARY 1575 WIPE Ski_60 0"""
    mount = ["Ski_60 3 36 1 eProc_SetMainActor -1"]
    mount.extend(f"Ski_60 {t} 36 2 eProc_ReadAnalogJoystick -1" for t in range(4, 46))
    ai = mount+"""Ski_60 814 36 2 eProc_SetMainActor -1
Ski_60 814 36 2 SKI_LOSS_SWAP 1
Ski_60 814 36 2 eProc_FixePositionPerso -1
Ski_60 814 36 2 eProc_ChangeOneCustomBit -1
Ski_60 814 36 2 eMetaAction_FrozenWait -1
Ski_60 815 37 4 eCond_IsValidObject 1
Ski_60 815 37 4 eCond_Not 0
Ski_60 815 37 4 eCond_IsCustomBitSet 1
Ski_60 815 37 4 eCond_Ou 1
Ski_60 815 37 4 eProc_ChangeMyComport -1
Ski_60 815 36 2 eMetaAction_FrozenWait -1
Ski_60 815 36 2 eProc_FixePositionPerso -1
Ski_60 861 37 1 eFunc_GetTime -1
Ski_60 861 37 1 eProc_SetActionReturn -1
Ski_60 861 37 1 eProc_ChangeMyComport -1
Ski_60 861 37 1 SKI_LOSS_TIMER 1""".splitlines()
    for t in range(862, 1487):
        for node in ("eCond_IsTimeElapsed", "eCond_Et"):
            ai.append(f"Ski_60 {t} 37 2 {node} {int(t == 1486)}")
        if t == 938:
            ai.append("Ski_60 938 1 1 eProc_PlayerIsDead -1")
            ai.append("Ski_60 938 1 1 SKI_LOSS_FALL 1")
    ai.append("Ski_60 1486 37 2 eProc_PlayerIsDead -1")
    ai.append("Ski_60 1486 37 2 SKI_LOSS_CALLBACK 1")
    life = ["PAUSE 1 1 0"]+[f"LIFE {t} 0 0 0 0 0" for t in range(60, 938, 60)]
    life.extend(["DEATH_VIEW 938 1 22 5", "DEATH 937 1", "LIFE 938 1 10 0 0 1"])
    life.extend(f"LIFE {t} 1 10 0 0 1" for t in range(960, 1486, 60))
    life.extend(["DEATH 1485 15", "LIFE 1486 15 0 0 0 4"])
    credit = """BUNDLE Ski_60 795 53 3 50 45 255 4
CONTACT Ski_60 795 53 1 1 1 1 0 5
VAR 0 3 4 0 71 71
VAR 0 4 1 0 1 1
VAR 0 5 1 0 0 5
VAR 3 43 1 0 50 45
VAR 3 45 1 128 255 4
KEYBIT 71 2 0 1984"""
    files = {"01.trace": [trace], "01.trace.ai": ai, "01.life.log": life,
             "01.credit.log": [credit], "01.pickup.log": ["TAKEN_OR_DEAD Ski_60 795 53 Lums 1 1 3"],
             "02.trace": [opening], "02.trace.ai": mount, "02.life.log": life[:2],
             "01.interaction.log": [], "02.interaction.log": [], "session.world.log": [],
             "relay.input.log": [], "native.input.log": []}
    for i in loss.SEATS:
        files[f"p{i}.log"] = [f"ID {i}", "TIMED 1", "ROSTER 15", "GENERATIONS 1 2 3 4",
                               "HEADING 1", "LEVEL 1 Ski_60"]
    seq, keys = 0, (0,)*4

    def send(t, source, masks):
        nonlocal seq, keys
        seq += 1
        keys = masks
        for i, mask in enumerate(masks, 1):
            files[f"p{i}.log"].append(f"INPUTT {seq} {mask} {source}")
            status = "OK" if source else "STALE"
            files["relay.input.log"].extend([
                f"RECV {t*2+1} {i} {i} {seq} {mask} {t} {source} {status}",
                f"COMMIT {t*2+1} {i} {i} {seq} {mask} {t} {i if source else 0} {status}"])

    send(0, 0, keys)
    for t in range(1, TICKS+1):
        restart = t > 1575
        u = t-1575 if restart else t
        files["02.interaction.log" if restart else "01.interaction.log"].append(f"LEVEL {t} {u} Ski_60")
        mask = 15 if 1486 <= t <= 1575 else 1 if 938 <= t < 1486 else 0
        clock = 10 if mask == 1 else 0
        adult = 0 if mask else 10 if 834 <= t < 938 else 12
        guest = 0 if mask == 15 else 12
        x = round(direction*.04*max(0, min(15, u-9)), 3) if restart else 0
        y = round(-.36*max(0, min(u, 814)-3), 3)
        vehicle = []
        if u > 814:
            vehicle = [f"VEHICLE {t} {RELEASE}"]
        elif u > 3:
            vehicle = [installed(t, x, y, 0)]
        actors = [f"37,serpent_ski,MIC_NewSerpentS,46,0,0,0,{y-8},-2"]
        if u <= 3 or u > 814:
            actors.append(f"36,Rayman_ski,MIC_NewRaymanSk,46,12,30,0,{y},{-40 if u > 814 else 0}")
        if u >= 593:
            actors.append(f"53,Lums,CHR_lums_basic,{43 if u >= 795 else 46},0,0,0,0,0")
        cells = [0]*45
        cells[32:34] = [12, 12]
        cells[2] = 1984 if u >= 795 else 0
        credit = "1 0 5" if u >= 795 else "0 0 -1"
        common = [f"CREDIT {t} {credit}", f"FLAGS {t} 0 0 {4 if u >= 795 else 255} 0 0 0 0",
                  f"CELLS {t} "+" ".join(map(str, cells)), f"MAXHP {t} 30 30", f"SCENE {t} 0",
                  f"EGATE {t} 0", f"EXTRA {t} 12 0 0 0 {guest} 30 0 0 0 {guest} 30",
                  f"KEYS {t} {keys[0]} 0 0 0 1 1 1 1 0 0 0 0"]
        pair = [f"STATE {t} {x} {y} 0 1 0 0 0",
                f"WORLD {t} {adult} {guest} {len(actors)} 0 "+" ".join(actors)]
        applied = seq if not mask and u > 3 else 0
        files["session.world.log"].extend([f"LIFE {t} {mask} {clock} 0 0 0", *common, *vehicle,
            f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} {int(bool(applied))} {applied} 0 0 0 0 0 0", *pair])
        for i in loss.SEATS:
            if u > 3 and mask != 15:
                files["native.input.log"].append(f"POLL {t*2} {i} {seq} {i} {keys[i-1]} 0 OK 0")
            files[f"p{i}.log"].extend([f"LIFE {t} {mask} {clock}", *common,
                f"ACTIVE {t} 15", *vehicle, f"SAMPLE {t} {applied if i == 1 else 0}", *pair])
        files["native.input.log"].append(f"FRAME {t*2} {t}")
        if u % 3 == 0 and t < TICKS:
            send(t, 0 if mask == 15 else t, (4, 8, 24, 72) if restart and 9 <= u < 24 else (0,)*4)
        if t == 1575:
            send(t, 0, keys)
    return {k: "\n".join(v)+"\n" for k, v in files.items()}


class LossTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = journals()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def capture(self):
        plan = dict(mode="direct", level="Ski_60", test="scripted-loss", drive="neutral",
                    ticks=TICKS, sna=loss.PROFILE.digest, host="a"*64)
        (self.folder/"route.json").write_text(json.dumps(plan))
        for name, data in self.files.items():
            (self.folder/name).write_text(data, encoding="ascii")

    def edit(self, name, old, new):
        data = self.files[name]
        self.assertIn(old, data)
        (self.folder/name).write_text(data.replace(old, new), encoding="ascii")

    def reject(self, *labels):
        result = loss.inspect(self.folder)
        self.assertFalse(result["passed"])
        for label in labels:
            self.assertIn(label, result["errors"], result)

    @unittest.skipUnless(OLD.is_dir(), "Local r15 evidence not installed")
    def test_real_r15_unowned_timeout_cannot_pass(self):
        result = loss.inspect(OLD)
        self.assertFalse(result["passed"])
        self.assertIn("UNOWNED", result["errors"]["loss"])
        self.assertIn("accounting", result["errors"])
        first = result["visits"][0]
        self.assertEqual((first["return"], first["timer_start"], first["solo"], first["death"]),
                         (814, 861, 938, 1486))
        self.assertEqual(first["life_events"][:2], [["DEATH", "937", "1"], ["UNOWNED", "1485"]])
        self.assertEqual(result["life"], [(1, "0"), (938, "1")])

    def test_shared_timeout_then_fresh_input_on_same_owners(self):
        self.capture()
        result = loss.audit(self.folder)
        self.assertEqual(result["life"], [(1, "0"), (938, "1"), (1486, "15"), (1576, "0")])
        self.assertEqual(result["wipe_frames"], 90)
        self.assertEqual(result["visits"][0]["receipts"], loss.RECEIPTS)
        self.assertEqual(result["restored_owners"], ["1", "2", "3", "4"])
        second = result["visits"][1]
        self.assertEqual((second["held"], second["held_reads"]), ((10, 24), 15))
        self.assertAlmostEqual(second["cross_track"], .6)
        self.assertEqual(second["vehicle"]["first"], 4)

    def test_exact_native_receipts_required_only_on_first_visit(self):
        self.capture()
        for old, new in (("Ski_60 814 36 2 SKI_LOSS_SWAP 1\n", ""),
                         ("861 37 1 SKI_LOSS_TIMER", "861 37 2 SKI_LOSS_TIMER"),
                         ("938 1 1 SKI_LOSS_FALL", "938 36 1 SKI_LOSS_FALL"),
                         ("SKI_LOSS_CALLBACK 1", "SKI_LOSS_CALLBACK 0"),
                         ("SKI_LOSS_CALLBACK 1", "SKI_LOSS_CALLBACK 1\nSki_60 1486 37 2 SKI_LOSS_CALLBACK 1"),
                         ("eProc_SetMainActor -1\nSki_60 814 36 2 SKI_LOSS_SWAP 1",
                          "SKI_LOSS_SWAP 1\nSki_60 814 36 2 eProc_SetMainActor -1")):
            with self.subTest(old=old):
                self.edit("01.trace.ai", old, new)
                self.reject("loss")
        self.capture()
        self.edit("02.trace.ai", "eProc_SetMainActor -1", "eProc_SetMainActor -1\nSki_60 3 36 1 SKI_LOSS_SWAP 1")
        self.reject("remount")

    def test_only_exact_callbacks_and_timer_chain(self):
        self.capture()
        for old, new in (("814 36 2 eProc_SetMainActor", "814 36 1 eProc_SetMainActor"),
                         ("815 36 2 eProc_FixePositionPerso", "815 36 2 eProc_None"),
                         ("eFunc_GetTime", "eFunc_GetHitPoints"),
                         ("938 1 1 eProc_PlayerIsDead", "938 1 1 eProc_None"),
                         ("1485 37 2 eCond_IsTimeElapsed 0", "1485 37 2 eCond_IsTimeElapsed 1"),
                         ("1486 37 2 eCond_Et 1", "1486 37 2 eCond_Et 0"),
                         ("1486 37 2 eProc_PlayerIsDead", "1486 37 2 eProc_PlayerIsDeadWithPlacement"),
                         ("1486 37 2 eProc_PlayerIsDead", "1486 1 2 eProc_PlayerIsDead"),
                         ("1486 37 2 eProc_PlayerIsDead", "1486 37 1 eProc_PlayerIsDead"),
                         ("SKI_LOSS_CALLBACK 1", "SKI_LOSS_CALLBACK 1\nSki_60 1487 37 2 eCond_Et 0"),
                         ("1486 37 2 eProc_PlayerIsDead", "1487 37 2 eProc_PlayerIsDead")):
            with self.subTest(new=new):
                self.edit("01.trace.ai", old, new)
                self.reject("loss")

    def test_no_forced_or_partial_life(self):
        self.capture()
        for old, new in (("DEATH 937 1", "DEATH 937 15"), ("DEATH 1485 15", "UNOWNED 1485"),
                         ("DEATH 1485 15", "DEATH 1485 14"), ("LIFE 960 1 10", "LIFE 960 1 9"),
                         ("LIFE 1486 15", "LIFE 1486 1")):
            with self.subTest(new=new):
                self.edit("01.life.log", old, new)
                self.reject("loss")
        self.capture()
        self.edit("01.trace", "BOUNDARY 1575 WIPE", "BOUNDARY 1575 TEST_EXIT")
        self.edit("02.interaction.log", "LEVEL 1576 1 ", "LEVEL 1576 1576 ")
        self.reject("loss", "remount")
        self.capture()
        self.edit("01.trace", "37 21 27 0 5 3", "37 21 27 0 1 3")
        self.edit("02.trace", "36 20 26 0 1 2", "36 20 25 0 1 2")
        self.reject("loss", "remount")

    def test_unanimous_bad_frames_still_fail(self):
        self.capture()
        for old, new, label in (("WORLD 938 0 12", "WORLD 938 12 12", "party"),
                                ("WORLD 1487 0 0", "WORLD 1487 0 12", "party"),
                                ("WORLD 1576 12 12", "WORLD 1576 10 12", "party"),
                                ("VEHICLE 1579 36 20 26 2 1 1", "VEHICLE 1579 36 20 26 2 1 9", "remount/vehicle"),
                                ("CELLS 1576 0 0 0 ", "CELLS 1576 0 0 1984 ", "accounting"),
                                ("CREDIT 938 1 0 5", "CREDIT 938 1 0 -1", "accounting")):
            with self.subTest(old=old):
                for name in ("session.world.log", *SOCKETS):
                    self.edit(name, old, new)
                self.reject(label)

    def test_credit_receipts_owners_and_sockets(self):
        self.capture()
        self.edit("01.credit.log", "KEYBIT 71 2 0 1984\n", "")
        self.edit("session.world.log", "OWNERS 1577 1 2 3 4", "OWNERS 1577 1 2 3 5")
        self.edit("p1.log", "LIFE 938 1 10", "LIFE 938 1 0")
        self.edit("p2.log", "ACTIVE 1576 15", "ACTIVE 1576 14")
        self.edit("p3.log", "CREDIT 795 1 0 5", "CREDIT 795 0 0 -1")
        self.edit("p4.log", "SAMPLE 1586 0", "SAMPLE 1586 5")
        self.reject("accounting", "party", "p1", "p2", "p3", "p4")

    def test_after_restart_signed_delivery_and_real_control_required(self):
        self.capture()
        for name, old, new in (("native.input.log", "POLL 3174 3 ", "POLL 3174 4 "),
                               ("native.input.log", "POLL 3174 1 530 ", "POLL 3174 1 10 "),
                               ("relay.input.log", "COMMIT 3169 2 2 ", "COMMIT 3169 2 7 "),
                               ("relay.input.log", "COMMIT 3169 4 4 ", "COMMIT 3171 4 4 "),
                               ("02.trace.ai", "eProc_ReadAnalogJoystick", "eProc_None")):
            with self.subTest(old=old):
                self.edit(name, old, new)
                self.reject("delivery")
                (self.folder/name).write_text(self.files[name], encoding="ascii")
        self.edit("session.world.log", "SAMPLES 1587 1 530 0 0", "SAMPLES 1587 1 530 2 530")
        self.edit("p2.log", "SAMPLE 1587 0", "SAMPLE 1587 530")
        self.reject("party", "delivery")

    def test_guest_direction_cannot_substitute_for_pilot_response(self):
        self.files = journals(direction=-1)
        self.capture()
        self.reject("response")

    def test_stream_waits_for_remount_and_uses_only_timed_input(self):
        peer = SimpleNamespace(slot=1, seq=0, writer=Mock(drain=AsyncMock()))
        replies = []
        for t in (9, 1575, 1579, 1584, 1599):
            replies.extend([f"LIFE {t} {15 if t == 1575 else 0} 0\n", f"SCENE {t} 0\n",
                            installed(t, 0, 0, 0)+"\n", f"WORLD {t} 12 12 0 0\n"])
        peer.reader = Mock(readline=AsyncMock(side_effect=[r.encode() for r in replies]+[b""]))
        asyncio.run(loss.stream(peer, self.folder, TICKS, loss.PROFILE, "neutral"))
        writes = [c.args[0] for c in peer.writer.write.call_args_list]
        self.assertIn(b"CREDITS\nFLAGS\nCELLS\n", writes[0])
        self.assertEqual(writes[1:], [b"INPUTT 1 0 0\n", b"INPUTT 2 0 9\n", b"INPUTT 3 0 0\n",
                                      b"INPUTT 4 4 1584\n", b"INPUTT 5 0 1599\n"])

    def test_private_recorder_strips_forcing_and_isolates_profile(self):
        exe = self.folder/"patched/build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.write_bytes(b"fixture")

        async def fake(work, folder, ticks, profile, arm):
            self.assertEqual(list(work.iterdir()), [])
            self.assertEqual(Path(os.environ["OSO_PROFILE"]), work/"profile")
            self.assertEqual(os.environ["OSO_AI_WATCH"], "1,37,36")
            self.assertEqual(Path(os.environ["OSO_INPUT_AUDIT"]), folder)
            self.assertIs(loss.ride.stream, loss.stream)
            self.assertFalse(any(k in os.environ for k in ("OSO_TEST_DEATH", "OSO_TEST_WIPE", "R2_REGRESS_INPUT")))

        with patch.object(loss, "ROOT", self.folder), patch.object(loss.ride, "layout"), \
                patch.object(loss.ride.ski, "levels"), patch.object(loss.ride.ski, "image"), \
                patch.object(loss.ski_loss_profiles, "loss_profile"), patch.object(loss.ride, "session", fake), \
                patch.dict(os.environ, OSO_TEST_DEATH="1", OSO_TEST_WIPE="1", R2_REGRESS_INPUT="forced"):
            folder = loss.record()
            self.assertEqual(json.loads((folder/"route.json").read_text())["test"], "scripted-loss")
            self.assertIsNot(loss.ride.stream, loss.stream)


if __name__ == "__main__":
    unittest.main()
