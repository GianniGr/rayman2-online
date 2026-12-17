"""Offline evidence and input checks for private multiplayer menus."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

from qa import menu_host_live as live


class MenuHostLive(unittest.TestCase):
    def test_guest_enters_join_before_typing_and_host_uses_slot_one(self):
        def commands(keys):
            return [row.split()[2] for row in keys.splitlines() if row and row[0].isdigit()]
        common = ["ENTER", "DOWN", "DOWN", "ENTER"]
        self.assertEqual(commands(live.host_keys()), common+["ENTER", "ENTER"])
        self.assertEqual(commands(live.host_keys(True)), common+["ENTER", "DOWN", "ENTER"])
        for size in (3, 4):
            self.assertEqual(commands(live.host_keys(True, size)),
                             common+["ENTER"]+["DOWN"]*5+["ENTER"]*(size-2)+["UP"]*4+["ENTER"])
        with self.assertRaises(ValueError):
            live.host_keys(False, 5)
        join = commands(live.join_keys(31760))
        self.assertEqual(join[:7], common+["DOWN", "ENTER", "0x02"])
        self.assertEqual(join[-7:], ["0x04", "0x02", "0x08", "0x07", "0x0b", "DOWN", "ENTER"])

    def test_four_players_requires_visible_limits_and_complete_placement(self):
        actions = ["OSO:HostGame", "host-title", "2 CONTINUE WATER 10", "MAX PLAYERS - 2",
                   "OSO:Capacity", "MAX PLAYERS - 3", "OSO:Capacity", "MAX PLAYERS - 4",
                   "MAP START - 1 MAP VISITED", "OSO:Slot2", "host-start", "host-join", "start-session", "Water_10"]
        with tempfile.TemporaryDirectory() as work:
            out = Path(work)
            menu = "".join(f"{i} {event} 127.0.0.1 31760 ok\n" for i,event in enumerate(actions))
            (out/"frames").write_text("1 mode=9 lvl=Water_10 other\n"*100)
            (out/"view").write_text("VIEW 1 1 0 1 1 1 2 3 4 5 6\n"*100)
            (out/"camera").write_text("CAMERA 3 11 1 15 0 15 1 1\n")
            (out/"menu").write_text(menu)
            self.assertEqual(live.verify(out, 1, 31760, True, 4), ({11},100))
            for size in (2,3,4):
                (out/"menu").write_text(menu.replace(f"MAX PLAYERS - {size}", ""))
                with self.assertRaisesRegex(RuntimeError, "visible player limit"):
                    live.verify(out, 1, 31760, True, 4)
            (out/"menu").write_text(menu)
            (out/"camera").write_text("CAMERA 3 11 1 15 0 7 1 1\n")
            with self.assertRaisesRegex(RuntimeError, "camera"):
                live.verify(out, 1, 31760, True, 4)

    def test_supervisor_verifies_original_server_after_close(self):
        for status in (0, 1, None):
            process = Mock(pid=1729)
            process.poll.side_effect = [None, status]
            controller = Mock(process=process)
            controller.close.side_effect = lambda: setattr(controller, "process", None)
            client = Mock()
            client.poll.side_effect = [None, 0]
            with patch.object(live.time, "sleep"), patch("builtins.print"):
                if status == 0:
                    self.assertEqual(live.supervise(controller, client), process.pid)
                else:
                    with self.assertRaises(RuntimeError):
                        live.supervise(controller, client)
            controller.close.assert_called_once()

    def test_host_and_guest_must_use_their_own_actions_and_seats(self):
        host = ["OSO:HostGame", "host-title", "1 NEW GAME", "START A NEW CO-OP STORY", "OSO:Slot1", "host-start", "host-join"]
        join = ["OSO:JoinGame", "join-title", "OSO:Join"]
        with tempfile.TemporaryDirectory() as work:
            out = Path(work)
            (out/"frames").write_text("1 mode=9 lvl=Jail_10 other\n"*100)
            def trace(actions):
                (out/"menu").write_text("".join(
                    f"{t} {event} 127.0.0.1 31760 ok\n"
                    for t, event in enumerate(actions+["start-session", "Jail_10"])))
            for seat, actions in ((1,host), (2,join)):
                (out/"camera").write_text(f"CAMERA 4 100 {seat} 3 0 0 3 0\n")
                trace(actions)
                self.assertEqual(live.verify(out, seat, 31760), ({100},0))
                for bad in (actions[1:], actions[:-1], join if seat==1 else host):
                    trace(bad)
                    with self.assertRaises(RuntimeError):
                        live.verify(out, seat, 31760)
                trace(actions)
                for camera in (f"{3-seat} 3 0 0 3 0", f"{seat} 3 0 3 1 {seat}"):
                    (out/"camera").write_text(f"CAMERA 4 100 {camera}\n")
                    with self.assertRaisesRegex(RuntimeError, "camera"):
                        live.verify(out, seat, 31760)

    def test_continue_needs_saved_slot_and_gameplay_on_both_clients(self):
        host = ["OSO:HostGame", "host-title", "2 CONTINUE WATER 10", "MAP START - 1 MAP VISITED", "OSO:Slot2", "host-start", "host-join"]
        join = ["OSO:JoinGame", "join-title", "OSO:Join"]
        with tempfile.TemporaryDirectory() as work:
            out = Path(work)
            (out/"frames").write_text("1 mode=9 lvl=Water_10 other\n"*100)
            for seat, actions in ((1,host), (2,join)):
                menu = "".join(f"{t} {event} 127.0.0.1 31760 ok\n"
                               for t, event in enumerate(actions+["start-session", "Water_10"]))
                (out/"menu").write_text(menu)
                (out/"camera").write_text(f"CAMERA 4 100 {seat} 3 0 3 1 {seat}\n")
                pose = f"VIEW 1 {seat} 0 1 1 1 2 3 4 5 6\n"
                (out/"view").write_text(pose*100)
                self.assertEqual(live.verify(out, seat, 31760, True), ({100},100))
                if seat == 1:
                    for old, new in (("CONTINUE WATER 10","NEW GAME"), ("Slot2","Slot1")):
                        (out/"menu").write_text(menu.replace(old,new))
                        with self.assertRaisesRegex(RuntimeError, "menu action"):
                            live.verify(out, seat, 31760, True)
                    (out/"menu").write_text(menu)
                (out/"view").write_text(pose*99)
                with self.assertRaisesRegex(RuntimeError, "poses"):
                    live.verify(out, seat, 31760, True)
