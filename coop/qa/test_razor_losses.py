"""Post-reset #20 contact provenance. Synthetic records are not a capture."""
from types import SimpleNamespace
import unittest

from qa import razor_intermission as ri, razor_victory as victory
from qa.test_razor_victory import check, fixture


SUB = (1, "eFunc_SubAndGetHitPoints", -1)
CHANGE = (1, "eProc_ChangeMyComportAndMyReflex", -1)
READ = (1, "eCond_HitByCollider", 1)
TYPE = (1, "eFunc_GetColliderType", -1)
VECTOR = (1, "eFunc_GetColliderVector", -1)
CALLS = [READ, TYPE, VECTOR, SUB, (1, "eCond_Lesser", 0)]
PAIR = [("READ", 10, 1, 1), ("SHELL", 10, 1, 1)]
SITE = ri.Event("SUBGET", 20, 20, 1, -1, 110, 34, 60, 1, 1, 15, 4, 100, -1, 1)
LOSS = ri.Loss(1, 35, 34, 1, 0, 1, 2, 1)


class ArenaLoss(unittest.TestCase):
    def replay(self, event=SITE, loss=LOSS, rows=PAIR, calls=CALLS, edges=(), seats=(1,),
               between=(), combat=None):
        t = 22081
        r = SimpleNamespace(returns={9610: None}, hits={t: combat or loss[:6]}, contacts={t: rows},
                            ops={(t, 20): calls}, edges={t: list(edges)}, living={t: seats})
        native = ri.Intermission(r, {}, {})
        native.marks["ready"] = 17878
        native.hp, native.maximum = loss.before, 60
        native.phases = {(20, 0): event.intel, (20, 1): event.reflex}
        native.actions(t, [event, *between, loss, *edges])
        return native.out["losses"]

    def test_owner_zero_does_not_identify_a_fall_or_an_r4_writer(self):
        unowned = LOSS._replace(owner=0, cause=0)
        read100 = [("READ", 100, 0, 1)]
        for rows in (read100, [], PAIR, [("READ", 10, 0, 1)], read100+PAIR):
            with self.subTest(rows=rows), self.assertRaisesRegex(ValueError, "unverified R4 source"):
                self.replay(loss=unowned, rows=rows)
        for rows in (read100, read100+[("SHELL", 100, 1, 1)], PAIR[:1], PAIR[::-1],
                     PAIR+PAIR, [("READ", 10, 1, 0), PAIR[1]]):
            with self.subTest(rows=rows), self.assertRaisesRegex(ValueError, "unverified contact"):
                self.replay(rows=rows)

    def test_owned_r4_requires_one_matching_dispatch_and_receipt(self):
        self.assertEqual(self.replay(), [dict(frame=22081, **LOSS._asdict())])
        for fields in (dict(rule=2), dict(intel=9), dict(reflex=2), dict(cursor=128),
                       dict(arg=2), dict(caller=24), dict(same=0), dict(hp=33)):
            with self.subTest(fields=fields), self.assertRaises(ValueError):
                self.replay(event=SITE._replace(**fields))
        for calls in (CALLS[1:], [TYPE, READ]+CALLS[2:], [READ]+CALLS, CALLS[:2]+CALLS[3:],
                      [READ, (2, *TYPE[1:])]+CALLS[2:], CALLS[:-1]+[(1, "eCond_Lesser", 1)]):
            with self.subTest(calls=calls), self.assertRaises(ValueError):
                self.replay(calls=calls)
        for change in (dict(loss=LOSS._replace(cause=0)), dict(loss=LOSS._replace(same=0)),
                       dict(combat=LOSS._replace(owner=2)[:6]), dict(seats=(2,))):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.replay(**change)
        with self.assertRaisesRegex(ValueError, "interrupted SUBGET"):
            self.replay(between=[SITE._replace(op="CLEAR")])

    def test_lethal_r4_needs_the_terminal_reflex_and_still_needs_an_owner(self):
        event = SITE._replace(hp=0)
        loss = LOSS._replace(before=1, after=0, defeated=1)
        calls = CALLS[:-1]+[(1, "eCond_Lesser", 1), CHANGE]
        edges = [ri.Edge(20, 0, 15, 12, 25, 1), ri.Edge(20, 1, 4, 2, 4, 1)]
        self.assertEqual(self.replay(event, loss, PAIR, calls, edges), [dict(frame=22081, **loss._asdict())])
        with self.assertRaisesRegex(ValueError, "loss transition"):
            self.replay(event, loss, PAIR, calls, edges[:1])
        with self.assertRaisesRegex(ValueError, "unverified R4 source"):
            self.replay(event, loss._replace(owner=0, cause=0), [("READ", 100, 0, 1)], calls, edges)

    def test_i9_fall_can_be_lethal_with_one_hp_and_never_credits_a_seat(self):
        for hp in (35, 2, 1):
            after = max(0, hp-2)
            killed = int(not after)
            event = SITE._replace(intel=9, reflex=2, cursor=128, arg=2, hp=after)
            loss = ri.Loss(1, hp, after, hp-after, killed, 0, 0, 1)
            calls = [SUB, (1, "eCond_Lesser", killed), CHANGE]
            edges = [ri.Edge(20, 0, 9, 12 if killed else 15, 25, 1)]
            if not killed:
                edges.append(ri.Edge(20, 1, 2, 4, 4, 1))
            args = dict(event=event, loss=loss, rows=[], calls=calls, edges=edges)
            self.assertEqual(self.replay(**args), [dict(frame=22081, **loss._asdict())])
            for change in (dict(event=event._replace(reflex=4)), dict(event=event._replace(arg=1)),
                           dict(loss=loss._replace(owner=1, cause=2)), dict(rows=PAIR),
                           dict(rows=[("READ", 100, 0, 1)]), dict(calls=[READ]+calls),
                           dict(calls=calls[:-1]), dict(edges=[])):
                with self.subTest(hp=hp, change=change), self.assertRaises(ValueError):
                    self.replay(**{**args, **change})

    def test_priority_ten_cannot_borrow_a_charge_or_reuse_a_mailbox(self):
        f = fixture(contact=True)
        self.assertTrue(check(**f)["victory"])
        write = "IMPACT Rhop_10 48 20 16 19 WRITE 10 1 1"
        i = f["impact"].index(write)
        charge = write.replace("10 1 1", "100 0 1")
        for replacement in ([], [charge]*4, [charge, write], [write.replace("10 1 1", "10 1 0")],
                            [write.replace("10 1 1", "10 2 1")], [write.replace(" 48 ", " 43 ")]):
            with self.subTest(replacement=replacement), self.assertRaisesRegex(ValueError, "WRITE"):
                check(**dict(f, impact=f["impact"][:i]+replacement+f["impact"][i+1:]))
        # A previous accepted READ empties the mailbox.
        with self.assertRaisesRegex(ValueError, "WRITE"):
            check(**dict(f, impact=f["impact"][:i+3]+f["impact"][i+4:]))


if __name__ == "__main__":
    unittest.main()
