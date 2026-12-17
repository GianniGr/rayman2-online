"""Run from the kit root with python -B -m unittest net.test_party -v."""
from itertools import product
import unittest

if __package__:
    from .party import Party, Lease
else:
    from party import Party, Lease


class PartyTests(unittest.TestCase):
    def test_capacity_and_masks(self):
        for capacity in range(1, 5):
            party = Party(capacity)
            seats = [party.join() for _ in range(capacity)]
            self.assertEqual([x.seat for x in seats], list(range(1, capacity + 1)))
            before = party.snapshot()
            self.assertIsNone(party.join())
            self.assertEqual(party.snapshot(), before)
            self.assertEqual(before.loading, (1 << capacity) - 1)
            self.assertEqual(before.playable, 0)
            self.assertFalse(before.wiped)
        for capacity in (0, 5, True, 2.0):
            with self.assertRaises(ValueError):
                Party(capacity)

    def test_exhaustive_four_seat_states(self):
        # Empty, loading alive/dead, ready alive/dead. 5**4 = 625 cases.
        for states in product(range(5), repeat=4):
            party = Party()
            seats = [party.join() for _ in range(4)]
            epoch = party.snapshot().epoch
            for state, lease in zip(states, seats):
                if not state:
                    self.assertTrue(party.leave(lease))
                    continue
                if state in (2, 4):
                    self.assertTrue(party.set_dead(lease, epoch, True))
                if state in (3, 4):
                    self.assertTrue(party.ready(lease, epoch))
            row = party.snapshot()

            def mask(*matches):
                return sum(1 << i for i, state in enumerate(states) if state in matches)

            self.assertEqual(row.occupied, mask(1, 2, 3, 4))
            self.assertEqual(row.loading, mask(1, 2))
            self.assertEqual(row.ready, mask(3, 4))
            self.assertEqual(row.dead, mask(2, 4))
            self.assertEqual(row.playable, mask(3))
            self.assertEqual(row.wiped, 4 in states and all(s in (0, 4) for s in states))
            for state, lease in zip(states, seats):
                self.assertEqual(party.accepts_input(lease, epoch), state == 3)

    def test_reuse_never_accepts_old_connection(self):
        party = Party()
        a, b, c, d = [party.join() for _ in range(4)]
        epoch = party.snapshot().epoch
        for lease in (a, b, c, d):
            party.ready(lease, epoch)
        party.set_dead(b, epoch, True)
        self.assertTrue(party.leave(b))
        self.assertEqual(party.snapshot().playable, 0b1101)
        new = party.join()
        self.assertEqual(new.seat, 2)
        self.assertGreater(new.generation, b.generation)
        self.assertEqual(party.snapshot().loading, 0b0010)
        for stale in (b, Lease(new.seat, new.generation), Party().join(), None):
            self.assertFalse(party.ready(stale, epoch))
            self.assertFalse(party.set_dead(stale, epoch, True))
            self.assertFalse(party.accepts_input(stale, epoch))
            self.assertFalse(party.leave(stale))
        self.assertTrue(party.ready(new, epoch))
        self.assertEqual(party.snapshot().playable, 15)

    def test_load_does_not_revive_or_accept_stale_messages(self):
        party = Party()
        first, second = party.join(), party.join()
        old = party.snapshot().epoch
        for lease in (first, second):
            party.ready(lease, old)
            party.set_dead(lease, old, True)
        self.assertTrue(party.snapshot().wiped)
        epoch = party.begin_load()
        self.assertFalse(party.snapshot().wiped)
        self.assertEqual(party.snapshot().dead, 3)
        self.assertFalse(party.ready(first, old))
        self.assertFalse(party.set_dead(second, old, False))
        self.assertTrue(party.ready(first, epoch))
        self.assertTrue(party.ready(first, epoch))
        self.assertFalse(party.accepts_input(first, epoch))
        self.assertTrue(party.set_dead(first, epoch, False))
        self.assertTrue(party.ready(second, epoch))
        self.assertFalse(party.accepts_input(first, old))
        self.assertTrue(party.accepts_input(first, epoch))
        self.assertFalse(party.accepts_input(second, epoch))
        self.assertFalse(party.snapshot().wiped)

    def test_invalid_events_leave_state_alone(self):
        party = Party()
        lease = party.join()
        before = party.snapshot()
        for bad in (None, True, "1", 1.0, -1):
            self.assertFalse(party.ready(lease, bad))
            self.assertFalse(party.set_dead(lease, bad, True))
            self.assertFalse(party.accepts_input(lease, bad))
        self.assertFalse(party.set_dead(lease, before.epoch, 1))
        self.assertEqual(party.snapshot(), before)


if __name__ == "__main__":
    unittest.main()
