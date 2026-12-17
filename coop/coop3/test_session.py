import unittest
from coop3.session import Session
from coop3.combat import Actor, Enter, Health


class Coordination(unittest.TestCase):
    def setUp(self):
        self.s = Session(1, "A", [("A", "B", b"abc")])
        self.a, self.b = self.add(), self.add()
        self.s.sample(1)

    def add(self):
        lease = self.s.join()
        self.assertTrue(self.s.ready(lease, 1))
        return lease

    def fight(self):
        s = self.s
        self.assertTrue(s.begin_boss(55))
        self.assertEqual(s.sample(2)["regroup"], 3)
        self.assertFalse(s.placed(self.a, 54))
        self.assertTrue(s.placed(self.a, 55))
        self.assertTrue(s.placed(self.b, 55))
        self.assertEqual(s.sample(3)["playable"], 3)

    def test_local_heal_shared_progress_and_wipe(self):
        s = self.s
        for i, lease in enumerate((self.a, self.b), 1):
            actor = Actor(i, 1, i, lease.generation)
            self.assertTrue(s.observe_combat(Enter(actor, (30,), 12)))
        self.assertTrue(s.pickup(self.b, 33, "red", 5))
        self.assertEqual([x.hp for x in s.combat.snapshot().lives], [12, 17])
        self.assertFalse(s.pickup(self.a, 33, "red", 5))
        self.assertTrue(s.pickup(self.a, 44, "yellow"))
        self.assertFalse(s.pickup(self.b, 44, "yellow"))
        self.assertTrue(s.pickup(self.b, 23, "ability", "swim"))
        self.assertTrue(s.checkpoint(self.a, 46))
        saved = s.rewards()
        self.assertTrue(s.pickup(self.a, 45, "yellow"))
        s.death(self.a)
        s.sample(2)
        self.assertFalse(s.recover_rewards(46))
        self.assertEqual(s.yellow, 2)
        s.death(self.b)
        s.sample(3)
        self.assertFalse(s.recover_rewards(47))
        self.assertTrue(s.recover_rewards(46))
        self.assertEqual(s.rewards(), saved)

    def test_spectator_does_not_prevent_wipe(self):
        self.fight()
        s = self.s
        self.add()
        self.assertEqual(s.sample(4)["watching"], 4)
        self.assertTrue(s.death(self.a))
        self.assertEqual(s.sample(5)["playable"], 2)
        self.assertFalse(s.revived(self.a))
        self.assertTrue(s.death(self.b))
        self.assertFalse(s.phase(55, 1, 3, finished=True))
        self.assertEqual(s.sample(6)["pending"], ("restore", "A", None))

    def test_only_spectators_left_after_disconnect(self):
        self.fight()
        s = self.s
        self.add()
        self.add()
        self.assertIsNone(s.join())
        self.assertEqual(s.sample(4)["watching"], 12)
        s.leave(self.a)
        self.assertEqual(s.sample(5)["playable"], 2)
        s.leave(self.b)
        self.assertFalse(s.phase(55, 1, 3, finished=True))
        self.assertEqual(s.sample(6)["pending"], ("restore", "A", None))

    def test_nested_scene_and_late_join(self):
        self.fight()
        s = self.s
        late = self.add()
        self.assertTrue(s.flow.director.begin(6, 1))
        self.assertFalse(s.sample(4)["playable"])
        self.assertTrue(s.flow.director.finish(1, 1))
        self.assertEqual(s.sample(5)["playable"], 3)
        self.assertTrue(s.phase(55, 1, 3, finished=True))
        self.assertEqual(s.sample(6)["place"], 4)
        self.assertTrue(s.revived(late))
        self.assertEqual(s.sample(7)["playable"], 7)

    def test_boss_callback_during_outro(self):
        self.fight()
        s = self.s
        late = self.add()
        self.assertTrue(s.flow.director.begin(6, 1))
        self.assertTrue(s.phase(55, 1, 3, finished=True))
        outro = s.sample(4)
        self.assertEqual((outro["playable"], outro["place"]), (0, 0))
        self.assertFalse(s.revived(late))
        self.assertTrue(s.flow.director.finish(1, 1))
        self.assertEqual(s.sample(5)["place"], 4)
        self.assertTrue(s.revived(late))

    def test_pause_resume_and_old_seat(self):
        s = self.s
        old = s.streams[1]
        s.pause(self.a, 1, True)
        self.assertEqual(s.sample(2)["playable"], 2)
        s.pause(self.b, 1, True)
        self.assertTrue(s.sample(3)["frozen"])
        self.assertIsNone(s.observe_combat(Enter(Actor(88, 1), (10,15,20,25))))
        s.pause(self.a, 1, False)
        self.assertEqual(s.sample(4)["playable"], 1)
        self.assertIsNot(old, s.streams[1])
        s.leave(self.a)
        self.add()
        self.assertFalse(s.pause(self.a, 1, True))
        self.assertFalse(s.exit(self.a, "B", b"abc"))

    def test_combat_preserves_fraction_on_disconnect(self):
        s = self.s
        enemy = Actor(42,1)
        self.assertIsNotNone(s.observe_combat(Enter(enemy,(30,45,60,75))))
        self.assertTrue(s.observe_combat(Health(enemy,45,30)))
        s.death(self.a)
        s.sample(2)
        self.assertEqual(s.combat.snapshot().lives[0].maximum,45)
        s.leave(self.a)
        s.sample(3)
        self.assertEqual(s.combat.snapshot().lives[0].hp,20)
        self.assertTrue(s.exit(self.b, "B", b"abc"))
        self.assertEqual(s.sample(4)["pending"], ("level","B",b"abc"))
