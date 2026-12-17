import unittest

from qa.p2_route import measure


def samples(xs):
    rows, logs = [], {}
    for tick, x in enumerate(xs, 1):
        pos = [x, 291.5, -7]
        mask = 32 if tick == len(xs) else 2
        if rows:
            logs[tick] = ["MOVE1", str(tick), "2", "2", "Learn_10", str(mask),
                          "29439", str(mask), "767", "1", "1", *map(str,rows[-1][3][1])]
        rows.append([tick, "learn_10", 0, [[20,300,-7], pos, [29,296,-7], [29,296,-7]],
                     [0,mask,0,0], [0,mask,0,0]])
    return rows, logs


class Approach(unittest.TestCase):
    def test_sustained_crossing_and_shot(self):
        rows, logs = samples(list(range(20, -15, -1)))
        report = measure(rows, 1, logs)
        self.assertEqual(report["cleared"], 10)
        self.assertEqual(report["first_fire_in_range"], len(rows))
        self.assertEqual(report["reversals"], [])

    def test_actual_reversal_and_no_crossing(self):
        rows, logs = samples(list(range(23, 15, -1)) + list(range(17, 26)))
        report = measure(rows, 1, logs)
        self.assertTrue(report["reversals"])
        self.assertIsNone(report["cleared"])
        self.assertIsNone(report["first_fire_in_range"])

    def test_interference_and_mismatched_clocks(self):
        for field in ("peer", "jump", "mask", "time"):
            rows, logs = samples(list(range(20, -15, -1)))
            if field == "peer":
                rows[10][4][3] = 2
            elif field == "jump":
                rows[10][3][1][0] = -22
            elif field == "mask":
                logs[10][7] = "4"
            else:
                logs[10][11] = "0"
            with self.assertRaises(ValueError):
                measure(rows, 1, logs)
