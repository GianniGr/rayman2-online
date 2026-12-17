import unittest

from coop3.combat import (
    Actor, Combat, Despawn, Enter, Health, Life, Move, Roster, Shot, Stamp,
)


class CombatTests(unittest.TestCase):
    def setUp(self):
        self.host = object()
        self.sim = Combat(10, 5, self.host)
        self.seq = 0
        self.one = Actor(1, 1, 1, 7)
        self.four = Actor(2, 1, 4, 9)
        self.enemy = Actor(3, 1)
        self.ball = Actor(4, 1)
        self.caps = (5, 8, 11, 14)
        self.start = (1, 2, 3)
        self.velocity = (0, 0, 1)
        self.send(Roster((7, 0, 0, 9), True))
        self.send(Enter(self.one, (6,)))
        self.send(Enter(self.four, (6,)))
        self.send(Enter(self.enemy, self.caps))
        self.assertEqual(self.sim.snapshot().participants, 9)

    def send(self, event, tick=1):
        self.seq += 1
        return self.sim.apply(self.host, Stamp(10, 5, tick, self.seq), event)

    def life(self, actor):
        return next(v for v in self.sim.snapshot().lives if v.actor == actor)

    def fire(self, owner, target):
        return self.send(Shot(self.ball, owner, target, self.start, self.velocity))

    def test_only_ordered_host_callbacks(self):
        old = self.sim.snapshot()
        hit = Health(self.enemy, 8, 3, self.one)
        for key, stamp in [
            (object(), Stamp(10, 5, 1, 100)),
            (self.host, Stamp(11, 5, 1, 100)),
            (self.host, Stamp(10, 4, 1, 100)),
            (self.host, Stamp(10, 5, True, 100)),
            (self.host, Stamp(10, 5, 2, self.seq)),
        ]:
            self.assertIsNone(self.sim.apply(key, stamp, hit))
        self.assertEqual(self.sim.snapshot(), old)
        first = self.send(hit, 2)
        self.assertEqual((first.owner, first.damage), (self.one, 5))
        self.assertIsNone(self.send(Health(self.enemy, 3, 0, self.one), 1))
        self.assertIsNone(self.send(hit, 2))
        self.assertIsNotNone(self.send(Health(self.enemy, 3, 8), 2))
        self.assertIsNone(self.sim.apply(self.host, first.stamp, hit))
        self.assertEqual(self.life(self.enemy).hp, 8)

    def test_move_cannot_retarget_previous_shot(self):
        self.assertIsNotNone(self.fire(self.enemy, self.four))
        old = self.sim.snapshot()
        self.assertIsNotNone(self.send(Move(self.ball, (1, 2, 4), self.velocity)))
        second = Shot(Actor(5, 1), self.enemy, self.one, self.start, (1, 0, 0))
        self.assertIsNotNone(self.send(second))
        first = self.sim.snapshot().shots[0]
        self.assertEqual(old.shots[0].position, self.start)
        self.assertEqual(first.position, (1, 2, 4))
        self.assertEqual(first.target, self.four)
        self.assertFalse(self.sim.allows(self.ball, self.one))
        self.assertIsNone(self.send(Health(self.one, 6, 4, self.ball)))
        self.assertTrue(self.sim.allows(self.ball, self.four))
        result = self.send(Health(self.four, 6, 0, self.ball))
        self.assertEqual(result.owner, self.enemy)
        self.assertTrue(result.defeated)
        self.assertIsNone(result.reward)
        self.assertEqual(self.sim.snapshot().shots, (second,))
        self.assertIsNone(self.send(Health(self.four, 0, 6)))

    def test_no_friendly_fire_or_self_hits(self):
        self.assertFalse(self.sim.allows(self.one, self.one))
        self.assertFalse(self.sim.allows(self.one, self.four))
        self.assertIsNone(self.fire(self.one, self.four))
        self.assertIsNotNone(self.fire(self.one, None))
        for source in (self.one, self.ball, None):
            self.assertIsNone(self.send(Health(self.four, 6, 5, source)))
        self.assertEqual(self.life(self.four).hp, 6)
        self.assertEqual(self.send(Health(self.enemy, 8, 1, self.ball)).owner, self.one)
        self.assertIsNone(self.send(Health(self.enemy, 1, 0, self.ball)))

    def test_once_per_life_and_shot(self):
        self.fire(self.four, self.enemy)
        hit = Health(self.enemy, 8, 0, self.ball)
        result = self.send(hit)
        self.assertEqual(result.reward, (10, 5, 3, 1))
        self.assertEqual(result.owner, self.four)
        self.assertEqual(self.sim.snapshot().shots, ())
        self.assertIsNone(self.sim.apply(self.host, result.stamp, hit))
        self.assertIsNone(self.send(Health(self.enemy, 8, 0, self.one)))
        self.send(Roster((7, 0, 0, 0), True))
        self.assertEqual(self.life(self.enemy).hp, 0)
        self.assertIsNone(self.send(Despawn(self.enemy)).reward)
        self.assertIsNone(self.send(Enter(self.enemy, self.caps)))
        new = Actor(3, 2)
        self.send(Enter(new, self.caps))
        self.assertIsNone(self.send(Health(self.enemy, 5, 0, self.one)))
        self.assertEqual(self.send(Health(new, 5, 0, self.one)).reward, (10, 5, 3, 2))

    def test_no_credit_for_unknown_enemy_damage(self):
        result = self.send(Health(self.enemy, 8, 0))
        self.assertTrue(result.defeated)
        self.assertIsNone(result.owner)
        self.assertIsNone(result.reward)

    def test_disconnect_spectator_and_seat_reuse(self):
        self.fire(self.four, self.enemy)
        self.send(Health(self.enemy, 8, 3, self.one))
        self.send(Roster((7, 0, 0, 0), True))
        self.assertEqual(self.life(self.enemy), Life(self.enemy, 2, 5))
        self.assertEqual(self.sim.snapshot().shots, ())
        self.assertIsNone(self.send(Roster((7, 0, 0, 10), True)))
        new = Actor(2, 2, 4, 10)
        self.assertIsNone(self.send(Enter(new, (6,))))
        self.assertIsNone(self.send(Roster((7, 0, 0, 9))))
        self.send(Roster((7, 0, 0, 10)))
        self.assertEqual(self.life(self.enemy), Life(self.enemy, 3, 8))
        self.assertIsNotNone(self.send(Enter(new, (6,))))
        for stale in (self.ball, self.four, Actor(2, 2, 4, 9)):
            self.assertIsNone(self.send(Health(self.enemy, 3, 0, stale)))
        self.assertEqual(self.send(Health(self.enemy, 3, 0, new)).owner, new)

    def test_despawn_invalid_updates_and_recycled_id(self):
        self.fire(self.one, self.enemy)
        self.assertIsNone(self.send(Move(self.ball, (1, 2, float("nan")), self.velocity)))
        self.assertIsNotNone(self.send(Despawn(self.ball)))
        self.assertIsNone(self.fire(self.one, self.enemy))
        new = Actor(self.ball.uid, 2)
        self.assertIsNotNone(self.send(Shot(new, self.one, None, self.start, self.velocity)))
        self.assertIsNone(self.send(Despawn(self.ball)))
        self.assertIsNone(self.send(Move(self.ball, self.start, self.velocity)))
        self.assertIsNone(self.send(Health(self.enemy, 8, -1, new)))
        self.assertIsNone(self.send(Health(self.enemy, 8, False, new)))
        self.assertEqual(self.sim.snapshot().shots[0].actor, new)
        self.assertIsNotNone(self.send(Despawn(self.one)))
        self.assertEqual(self.sim.snapshot().shots, ())

    def test_all_sizes_and_rounding(self):
        self.send(Health(self.enemy, 8, 1, self.one))
        for gens, maximum, hp in [
            ((7, 1, 2, 9), 14, 2), ((7, 1, 0, 9), 11, 2),
            ((7, 0, 0, 9), 8, 1), ((7, 0, 0, 0), 5, 1),
        ]:
            self.assertIsNotNone(self.send(Roster(gens)))
            self.assertEqual(self.life(self.enemy), Life(self.enemy, hp, maximum))
            self.assertEqual(self.life(self.one), Life(self.one, 6, 6))
        self.assertIsNone(self.send(Enter(Actor(10, 1), (10, 20, 30, 256))))
        with self.assertRaises(ValueError):
            Actor(20, 1, 2, 0)
