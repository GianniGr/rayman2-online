"""Offline tests for the Morb_20 checkpoint replay evidence."""
from pathlib import Path
import tempfile
import unittest

if __package__:
    from . import switch_reload as probe
else:
    import switch_reload as probe
from net.checkpoints import checksum, valid_scripts, validate


class SwitchReload(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory(prefix="oso-switch-proof-")
        self.addCleanup(private.cleanup)
        self.root = Path(private.name)

    def test_require_exact_switch_identity_and_active_boolean(self):
        def capture(uid=28, value=1, index=6):
            header = probe.HEADER.pack(b"OSC5", b"Morb_20", probe.SAVE_AT, 0, 0, -1, 0)
            script = probe.SCRIPT.pack(uid, 20, 22, index, 1, 0, 0, 0, 0, bytes([value]))
            body = header + bytes(12) + (1).to_bytes(4, "little") + script
            return body + checksum(body).to_bytes(4, "little")
        row = f"CP1 Morb_20 {probe.SAVE_AT} 1 2 3 4 5 6\n".encode()
        self.assertEqual(probe.switch_record(row, capture()), (28, 20, 22, 6))
        for bad in (capture(value=0), capture(value=2), capture(uid=27), capture(index=5)):
            self.assertFalse(validate(row, bad, probe.LEVEL, probe.SAVE_AT))
            with self.assertRaises(RuntimeError):
                probe.switch_record(row, bad)
        # A local tag can never appear in an entry transfer, another map,
        # a duplicate record, or a malformed identity with a valid checksum.
        raw = capture()[-probe.SCRIPT.size - 8:-4]
        self.assertFalse(valid_scripts(raw, set(), level="Water_10"))
        self.assertFalse(valid_scripts(raw, set(), level=probe.LEVEL, player=True))
        self.assertFalse(valid_scripts(raw, {(28, 6)}, level=probe.LEVEL))
        for i in range(probe.SCRIPT.size):
            change = bytearray(raw)
            change[4 + i] ^= 1
            self.assertFalse(valid_scripts(change, set(), level=probe.LEVEL))

    def test_door_initialization_alone_cannot_pass(self):
        path = self.root / "host.trace"
        init = "VISIT 1 Morb_20\nEDGE 1 Morb_20 19 16 18 0 1 3\n"
        fan = "EDGE 3 Morb_20 15 12 14 0 1 2\n"
        door = "EDGE 120 Morb_20 19 16 18 0 3 4\n"
        path.write_text(init + fan + door)
        self.assertEqual(probe.decisions(path), dict(door=120, fan=3))
        for incomplete in (init, init + fan, init + door, init + fan + door + door):
            path.write_text(incomplete)
            with self.assertRaises(RuntimeError):
                probe.decisions(path)

    def test_both_peers_must_see_linked_state_after_each_recovery(self):
        wipe = probe.SAVE_AT + probe.WIPE_AT
        boundary = wipe + 89
        switch = "28,interrupteur,OLD_interrupteu,14,0,0,0,1,2,3"
        rows = "".join(f"LIFE {t} {1 if t == wipe - 180 else 3 if wipe <= t <= boundary else 0} 0\n"
                       f"STATE {t} 1 2 3 1 4 5 6\nWORLD {t} 12 12 1 0 {switch}\n"
                       for t in range(probe.SAVE_AT + 1, boundary + 91))
        world = self.root / "test.world.log"
        first, second = (self.root / f"peer-{seat}.frames" for seat in (1, 2))
        for path in (world, first, second):
            path.write_text(rows)
        expected = b"1 2 3 1 4 5 6".split()
        verified = probe.verify_frames(self.root, boundary, expected)
        self.assertEqual(verified["live_windows"], [90, 90])
        self.assertEqual(verified["host_ticks"], verified["shared_ticks"])
        with self.assertRaisesRegex(RuntimeError, "Incorrect checkpoint positions"):
            probe.verify_frames(self.root, boundary, b"1 2 3 1 4 5 7".split())
        changed = rows.replace(f"WORLD {boundary + 1} 12 12 1 0 {switch}",
                               f"WORLD {boundary + 1} 12 12 1 0 {switch[:-1]}1")
        second.write_text(changed)
        with self.assertRaisesRegex(RuntimeError, "Peer differed"):
            probe.verify_frames(self.root, boundary, expected)
        world.write_text(changed)
        with self.assertRaisesRegex(RuntimeError, "lost its linked signal"):
            probe.verify_frames(self.root, boundary, expected)


if __name__ == "__main__":
    unittest.main()
