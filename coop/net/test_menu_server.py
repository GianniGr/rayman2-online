"""Exercise the menu CLI and production relay without an installed game."""
import asyncio
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

from net import host, menu_server, server


CODE = "0123456789ab-" + "cdef" * 6
JOIN = f"JOIN 1 {CODE}\n".encode()


def command(root):
    return ["--campaign", str(root / "slot 2" / "story.json"), "--ip", "127.0.0.1",
            "--port", "0", "--stop-file", str(root / "stop"), "--compat", CODE]


class MenuOptions(unittest.TestCase):
    def test_selectable_capacity_still_allows_solo_start(self):
        for capacity in (2,3,4):
            opts=menu_server.parse_args(command(Path("save"))+["--capacity",str(capacity)])
            self.assertEqual((opts.players,opts.capacity),(1,capacity))
        for value in ("0","1","5","3.5"):
            with redirect_stderr(StringIO()),self.assertRaises(SystemExit):
                menu_server.parse_args(command(Path("save"))+["--capacity",value])

    def test_solo_story_uses_the_supplied_slot_and_normal_checkpoint_pipeline(self):
        opts = menu_server.parse_args(command(Path("save")))
        self.assertEqual(opts.campaign, Path("save/slot 2/story.json"))
        self.assertEqual(opts.stop_file, Path("save/stop"))
        self.assertEqual((opts.level, opts.players, opts.capacity), ("Jail_10", 1, 2))
        self.assertTrue(opts.story and opts.persistent and opts.local_first)
        self.assertEqual(opts.compatibility, CODE)
        self.assertTrue(host.frame_budget(opts)[0])
        self.assertEqual(host.parse_args(["--story"]).players, 2)

    def test_closed_before_launch_does_not_create_save_or_listener(self):
        with tempfile.TemporaryDirectory() as work, patch.object(host, "run") as run:
            root = Path(work)
            (root / "stop").touch()
            menu_server.main(command(root))
            run.assert_not_called()
            self.assertFalse((root / "slot 2").exists())

    def test_rejects_bad_addresses_ports_and_packages(self):
        for flag, value in (("--ip", "0.0.0.0"), ("--ip", "8.8.8.8"),
                            ("--ip", "26.1.2.3"), ("--port", "65536"),
                            ("--port", "-1"), ("--compat", ""), ("--compat", CODE.upper())):
            args = command(Path("save"))
            args[args.index(flag) + 1] = value
            with self.subTest(value=value), patch.object(menu_server.launch, "radmin_ips", return_value=set()), \
                    redirect_stderr(StringIO()), self.assertRaises(SystemExit):
                menu_server.parse_args(args)


class MenuAdmission(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.seats = server.LiveSeats(2, CODE, local_first=True)
        self.players = {}

    def connect(self, local, greeting=JOIN):
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        link.get_extra_info.side_effect = {
            "sockname": ("192.168.1.7", 12345),
            "peername": ("192.168.1.7" if local else "192.168.1.8", 54321),
        }.get
        peer = server.Peer(self.players, self.seats)
        peer.connection_made(link)
        self.addCleanup(peer.connection_lost, None)
        peer.data_received(greeting)
        return peer

    async def test_local_player_first_then_guest_and_only_two_seats(self):
        self.assertIsNone(self.connect(False).lease)
        self.assertIsNone(self.connect(True, b"JOIN\n").lease)
        self.assertIsNone(self.connect(True, JOIN.replace(b"012", b"fff")).lease)
        self.assertFalse(self.players)
        owner = self.connect(True)
        self.assertEqual(owner.slot, 1)
        self.assertIsNone(self.connect(False).lease)
        owner.data_received(b"INPUT 1 0\n")
        self.assertEqual(self.seats.snapshot().ready, 1)
        guest = self.connect(False)
        self.assertEqual(guest.slot, 2)
        self.assertIsNone(self.connect(False).lease)
        self.players.pop(1)
        self.seats.release(owner)
        self.assertIsNone(self.connect(False).lease)
        self.assertEqual(self.connect(True).slot, 1)

    async def test_standalone_host_has_no_local_first_restriction(self):
        self.seats = server.LiveSeats(2, CODE)
        self.assertEqual(self.connect(False).slot, 1)

    async def test_ready_then_cancel_before_first_join_releases_campaign(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            exe = root / "patched/build/Release/Rayman2.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            (root / "runtime.py").touch()
            (root / "Data/World/Levels/Jail_10").mkdir(parents=True)
            (root / "patched/local.json").write_text(json.dumps({"gog": str(root / "game.exe")}))
            (root / "campaign").mkdir()
            (root / "campaign/reviewed.rules").write_text("# test\n")
            (root / "private_kit").mkdir()
            (root / "private_kit/launch.py").write_bytes(Path(menu_server.launch.__file__).read_bytes())
            options = menu_server.parse_args(command(root))
            ready = asyncio.get_running_loop().create_future()
            options.on_ready = ready.set_result
            with patch.object(host, "ROOT", root), patch.object(host.subprocess, "Popen") as start, \
                    redirect_stdout(StringIO()) as output:
                task = asyncio.create_task(host.run(options))
                try:
                    port = await asyncio.wait_for(ready, 3)
                    self.assertIn(f"READY {port}", output.getvalue().splitlines())
                    self.assertEqual(options.port, port)
                finally:
                    options.stop_file.touch()
                    await asyncio.wait_for(task, 4)
                start.assert_not_called()
            with host.campaign_writer(options.campaign):
                self.assertEqual(host.recovery_report(options.campaign)["level"], "Jail_10")


if __name__ == "__main__":
    unittest.main()
