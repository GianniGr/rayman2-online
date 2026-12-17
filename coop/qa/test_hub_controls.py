import json
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .hub_controls import audit, dialogue_report
else:
    from hub_controls import audit, dialogue_report


class HubControls(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.logs = Path(scratch.name)
        (self.logs/"DIAGNOSTIC-SYNTHETIC.txt").touch()
        (self.logs/"run.trace").write_text("VISIT 1 Mapmonde\n")
        (self.logs/"run.movement.log").write_text("MOVE1 4 2 2 Mapmonde 1 1 1 0 0 18743297 0 0 0\n")
        (self.logs/"run.heading.log").write_text("HEADING1 4 2 2 Mapmonde 1 0 0 0 0 -1\n")
        frames, records = [], []
        for t in range(1, 6):
            mask = [int(t == 2), int(t == 4), 0, 0]
            sent = [int(t == 1), int(t == 3), 0, 0]
            receipt = "1 5" if t == 2 else "0 0"
            y = 13 if t == 5 else 0
            frames.append(json.dumps([t, "mapmonde", 0,
                                      [[0, 0, 0], [0, y, 0], [0, 0, 0], [0, 0, 0]], mask, sent]))
            records.extend([f"LIFE {t} 0 0", f"SCENE {t} 0", f"EGATE {t} 0",
                            f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} {receipt} 0 0 0 0 0 0",
                            f"KEYS {t} {mask[0]} {mask[1]} 0 0 1 1 1 1 18743297 18743297 0 0",
                            f"STATE {t} 0 0 0 1 0 {y} 0", f"EXTRA {t} 12 0 0 0 0 0 0 0 0 0 0",
                            f"WORLD {t} 0 0 2 0 14,pastille,YAM_Pastille,110,0,0,0,0,0 "
                            "13,pastille,YAM_Pastille,238,0,0,0,13,0"])
        self.world = self.logs/"run.world.log"
        self.world.write_text("\n".join(records))
        (self.logs/"frames.jsonl").write_text("\n".join(frames))

    def test_receipt_is_not_movement(self):
        primary, clone = audit(self.logs)
        self.assertEqual((primary["receipts"], primary["markers"]), (1, [14, 14]))
        self.assertEqual((clone["axis_ticks"], clone["markers"]), (1, [14, 13]))

    def test_inventory_all_peers_bound_to_host_except_native_exit(self):
        from qa.hub_controls import check_inventory
        flags, cells = [0,0,4,2,0,0,0], [0]*45
        cells[26] = 384
        host, receipts = [], []
        for tick in range(1, 4):
            if tick != 2:
                host.extend([f"FLAGS {tick} " + " ".join(map(str,flags)),
                             f"CELLS {tick} " + " ".join(map(str,cells))])
            host.append(f"WORLD {tick} 0 0 0 0")
            receipts.append(json.dumps([tick, [None if tick == 2 else [flags,cells]]*4]))
        self.world.write_text("\n".join(host))
        frames = self.logs/"frames.jsonl"
        frames.write_text('[1,"mapmonde"]\n[2,"mapmonde"]\n[3,"learn_30"]\n')
        inventory = self.logs/"inventory.jsonl"
        inventory.write_text("\n".join(receipts))
        check_inventory(self.logs)
        inventory.write_text("\n".join(receipts).replace("384", "128", 1))
        with self.assertRaisesRegex(ValueError,"disagreement"):
            check_inventory(self.logs)
        inventory.write_text("\n".join(receipts))
        frames.write_text(frames.read_text().replace("learn_30", "mapmonde"))
        with self.assertRaisesRegex(ValueError,"outside EXIT"):
            check_inventory(self.logs)

    def test_earned_audit_rejects_mislabeled_or_unrelated_sources(self):
        source = self.logs/"upper"
        source.mkdir()
        checkpoint = self.logs/"checkpoint"
        with self.assertRaisesRegex(ValueError, "Synthetic"):
            audit(self.logs, earned=(source, checkpoint))
        (self.logs/"DIAGNOSTIC-SYNTHETIC.txt").unlink()
        with self.assertRaisesRegex(ValueError, "Expected synthetic"):
            audit(self.logs)
        (source/"campaign.json").write_text("{}")
        for name, synthetic, error in (("elsewhere", False, "Wrong hub"),
                                       ("upper", True, "Wrong hub"),
                                       ("upper", False, "Changed initial")):
            (self.logs/"probe.json").write_text(json.dumps(
                dict(source=name, synthetic=synthetic, files={"campaign.json": "stale"})))
            with self.assertRaisesRegex(ValueError, error):
                audit(self.logs, earned=(source, checkpoint))
        (source/"DIAGNOSTIC-SYNTHETIC.txt").touch()
        with self.assertRaisesRegex(ValueError, "Synthetic"):
            audit(self.logs, earned=(source, checkpoint))

    def test_onward_selection_stays_at_new_marker(self):
        from campaign.hub_resume_probe import controls
        onward = [controls("select", tick) for tick in range(1750)]
        replay = [controls("replay", tick) for tick in range(1750)]
        for commands in (onward, replay):
            jump = commands.index((16, 0, 0, 0))
            edges = [t for t in range(1, jump) if commands[t][0] == 32 and not commands[t-1][0]]
            self.assertGreaterEqual(len(edges), 6)
            self.assertFalse(any(any(cmd[1:]) for cmd in commands))
        self.assertFalse(any(cmd[0] & 15 for cmd in onward))
        self.assertIn((1, 0, 0, 0), replay[:jump])

    def test_reject_stale_receipt_or_held_encounter(self):
        original = self.world.read_text()
        for before, after in (("SAMPLES 2 1 5", "SAMPLES 2 2 5"), ("EGATE 3 0", "EGATE 3 1"),
                              ("OWNERS 2 1", "OWNERS 2 5"), ("KEYS 4 0 1", "KEYS 4 0 0")):
            with self.subTest(before=before), self.assertRaises(ValueError):
                self.world.write_text(original.replace(before, after))
                audit(self.logs)

    def test_reject_missing_clone_key(self):
        path = self.logs/"run.movement.log"
        path.write_text(path.read_text().replace("1 1 1 0", "1 1 0 0"))
        with self.assertRaisesRegex(ValueError, "Clone input"):
            audit(self.logs)

    def test_dialogue_requires_actor_pulse_edges_exit_and_travel(self):
        ticks = list(range(472, 712, 47))
        events = ["Mapmonde 440 84 1 eFunc_TextAffiche -1"]
        events.extend(f"Mapmonde {t} 84 1 eCond_JustPressedBut 1" for t in ticks)
        events.append(f"Mapmonde {ticks[-1]} 84 2 eProc_ChangeMyComport -1")
        pulses = [dict(seat=1, mask=32, ticks=[t, t+8]) for t in ticks]
        pulses.append(dict(seat=1, mask=1, ticks=[1152, 1431], markers=[14, 13], peak_travel=12.7478))
        self.assertEqual(dialogue_report(events, pulses, ticks)["confirmed"], ticks)
        for records, controls, active in ((events, pulses, ticks[1:]), (events, pulses[1:], ticks),
                                          (events, pulses[:-1], ticks), (events[:-1], pulses, ticks),
                                          (events[1:], pulses, ticks), (events+[events[1]], pulses, ticks)):
            with self.assertRaises(ValueError):
                dialogue_report(records, controls, active)


class DestinationPilot(unittest.TestCase):
    def test_destination_requires_released_independent_motion(self):
        from campaign.hub_resume_probe import DestinationControls
        from qa.controls_live import Frame, IDLE
        pilot = DestinationControls()
        xyz = [0.0]*4
        command = IDLE
        for t in range(1, 950):
            if t == 200:
                pilot.release = 220
            scene = 320 <= t < 330
            # First the entire party drifts. A scene interrupts the retry.
            # Then even opposed buttons drive P1 in the same direction.
            for i, mask in enumerate(command):
                if mask or (t < 280 and any(command)):
                    xyz[i] += -.1 if t > 500 and mask in (2, 8) else .1
            frame = Frame(t, tuple((x, 0, 0) for x in xyz), command, None)
            command = pilot.step(scene, frame)
            if t <= 265 or scene:
                self.assertEqual(command, IDLE)
            if t <= 500:
                self.assertLess(len(pilot.moves), 2)
        self.assertEqual([m["seat"] for m in pilot.moves], [1, 1, 2, 3, 4])
        self.assertEqual([m["mask"] for m in pilot.moves[:2]], [2, 1])
        self.assertEqual(command, IDLE)
