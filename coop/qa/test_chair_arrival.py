"""python -B -m unittest qa.test_chair_arrival"""
import json
from pathlib import Path
import tempfile
import unittest

from qa.chair_arrival import verify


# Reduced from the idle trace. Interleaved unrelated actor edges are legal.
TRACE = """VISIT 1 Seat_11
EDGE 1 Seat_11 1 0 0 1 1 14
EDGE 1 Seat_11 24 18 21 0 1 3
EDGE 1 Seat_11 44 28 35 0 1 4
EDGE 2 Seat_11 1 0 0 0 1 10
EDGE 2 Seat_11 1 0 0 0 10 11
EDGE 2 Seat_11 1 0 0 1 14 2
EDGE 75 Seat_11 51 30 40 0 1 4
EDGE 75 Seat_11 1 0 0 1 2 14
EDGE 75 Seat_11 1 0 0 0 11 10
EDGE 75 Seat_11 51 30 40 0 4 2
EDGE 75 Seat_11 1 0 0 0 10 26
EDGE 75 Seat_11 1 0 0 1 14 12
EDGE 75 Seat_11 50 30 39 0 1 2
EDGE 172 Seat_11 44 28 35 0 4 2
EDGE 176 Seat_11 50 30 39 0 2 3
EDGE 178 Seat_11 51 30 40 0 2 3
EDGE 184 Seat_11 1 0 0 0 26 10
EDGE 184 Seat_11 1 0 0 1 12 14
EDGE 184 Seat_11 1 0 0 0 10 4
EDGE 184 Seat_11 1 0 0 1 14 5
EDGE 184 Seat_11 1 0 0 0 4 27
EDGE 198 Seat_11 1 0 0 0 27 3
EDGE 198 Seat_11 1 0 0 1 5 3
EDGE 243 Seat_11 1 0 0 0 3 41
EDGE 243 Seat_11 1 0 0 1 3 1
EDGE 243 Seat_11 1 0 0 0 41 2
EDGE 243 Seat_11 1 0 0 1 1 4
EDGE 297 Seat_11 44 28 35 0 2 5
EDGE 360 Seat_11 44 28 35 0 5 6
EDGE 423 Seat_11 44 28 35 0 6 7
EDGE 548 Seat_11 44 28 35 0 7 3
"""
START = (146, -445, -208)
END = (189.446, -420.448, -218.919)


def xyz(pos):
    return " ".join(map(str, pos))


def point(t, i, intro, release):
    if not i and t < 243:
        travel = min(1, max(0, (t-74)/104))
        drop = max(0, (t-183)/60)
        return (146+32*travel+(END[0]-178)*drop, -445+25*travel+(END[1]+420)*drop,
                -208+(END[2]+208)*drop)
    if i and t < release:
        return START
    step = min(23, max(0, t-590-52*i)) if intro else 0
    return (END[0]+step/10, *END[1:])


def capture(root, intro=False, release=549, stagger=True):
    folder = root if intro else root/"Seat_11"
    folder.mkdir(exist_ok=True)
    joined = [1, 21, 40, 58] if intro and stagger else [1]*4
    ticks = 781 if intro else 600
    world, moves, life = [], [], []
    for t in range(1, ticks+1):
        pos = [point(t, i, intro, release) for i in range(4)]
        owners = [i+1 if t >= joined[i] else 0 for i in range(4)]
        keys = [1 << i if intro and 0 <= t-590-52*i < 24 else 0 for i in range(4)]
        extra = [f"{xyz(pos[i])} 12 30" if owners[i] else "0 0 0 0 0" for i in (2, 3)]
        chair = xyz(pos[0]).replace(" ", ",")
        world.extend([f"LIFE {t} 0 0 0 0 0", f"MAXHP {t} 30 {30 if owners[1] else 0}",
                      f"EXTRA {t} {sum(1<<i for i in (2,3) if owners[i])} {' '.join(extra)}",
                      f"OWNERS {t} {xyz(owners)}", f"SCENE {t} 0", f"EGATE {t} 0",
                      f"KEYS {t} {xyz(keys)} 1 1 1 1 1 1 1 1",
                      f"STATE {t} {xyz(pos[0])} 1 {xyz(pos[1])}"])
        if t < 184:
            world.append(f"PLATFORM {t} 1 51,32767,0,0,0,32767,0,R{int(t>1)}")
        world.append(f"WORLD {t} 12 {12 if owners[1] else -1} 3 0 "
                     f"51,new_chaise_russ,YLT_SiegeRusse,46,0,0,{chair} "
                     f"50,new_chaise_russ,BNT_SupportDuSi,46,0,0,{chair} "
                     "44,Gen_VIM,VIM_Cine_fin_se,46,3,3,179,-417,-210")
        for i in range(1, 4):
            if owners[i]:
                before = pos[i] if t == release else point(t-1, i, intro, release)
                moves.append(f"MOVE1 {t} {i+1} {2**32+i} Seat_11 {keys[i]} 29439 {keys[i]} "
                             f"767 {int(t>release)} 1 {xyz(before)}")
        if t % 60 == 0:
            mask = 15 if t >= 600 else int(t >= 300)
            life.append(f"LIFE {t} 0 0 {mask} {mask} 0")
    (folder/"run.trace").write_text(TRACE)
    (folder/"run.movement.log").write_text("\n".join(moves)+"\n")
    (folder/"run.life.log").write_text("\n".join(life)+"\n")
    (folder/"session.world.log").write_text("\n".join(world)+f"\nOWNERS {ticks+1} 0 0 0 0\n")
    if intro:
        trials = []
        for i in range(4):
            first = 590+52*i
            trial = dict(seat=i+1, mask=1<<i, ticks=[first, first+23], moved=True,
                         start=END, end=point(first+23, i, True, release), pad_samples=18)
            trials.append([trial])
        report = dict(level="Seat_11", passed=True, joined=joined, handoff=560, motion=trials,
                      join_ticks=[18, 36, 54] if stagger else [0]*3)
        (root/"intro.json").write_text(json.dumps(report))
    else:
        seats = [dict(seat=i, start_z=-208, min_z=END[2], last_z=END[2], last_hp=12,
                      deaths=0, dead_ticks=0, ownership_lost_ticks=0) for i in range(1, 5)]
        case = dict(status="idle_observed", reason=None, agreed_ticks=ticks, owned_ticks=ticks,
                    neutral_ticks=ticks, generations=owners, seats=seats)
        report = dict(idle=True, ticks=ticks, requested=["Seat_11"], results={"Seat_11": case},
                      scope="Neutral four-peer opening diagnostic only; no movement or campaign credit.")
        (root/"result.json").write_text(json.dumps(report))
    return folder


class ChairArrival(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def corrupt(self, path, old, new, reason):
        text = path.read_text()
        self.assertIn(old, text)
        self.addCleanup(path.write_text, text)
        path.write_text(text.replace(old, new, 1))
        with self.assertRaisesRegex(ValueError, reason):
            verify(self.root)
        path.write_text(text)

    def test_idle_release_and_native_support(self):
        folder = capture(self.root)
        result = verify(folder)
        self.assertEqual((result["release"], result["support"]), (549, 540))
        self.assertEqual(result["guest_grounded"], [550]*3)
        self.assertNotIn("motion", result)
        self.corrupt(folder/"run.life.log", "540 0 0 1 1", "540 0 0 1 0", "safe P1")
        self.corrupt(folder/"run.life.log", "600 0 0 15 15", "600 0 0 15 7", "supported party")
        self.corrupt(folder/"run.trace", "51 30 40 0 2 3", "51 30 40 0 2 4", "chair path")
        self.corrupt(folder/"run.trace", "548 Seat_11", "547 Seat_11", "timing")
        self.corrupt(folder/"session.world.log", ",R1\nWORLD 178", ",R3\nWORLD 178", "passenger")
        self.corrupt(folder/"session.world.log", "BNT_SupportDuSi", "YLT_SiegeRusse", "actor 50")
        self.corrupt(self.root/"result.json", '"owned_ticks": 600', '"owned_ticks": 599', "agreement")

    def test_no_early_placement_or_unbounded_wait(self):
        for t in (184, 243, 548, 601):
            with self.subTest(t=t):
                capture(self.root, release=t)
                with self.assertRaisesRegex(ValueError, "early|handoff"):
                    verify(self.root)
        capture(self.root, release=552)
        self.assertEqual(verify(self.root/"result.json")["release"], 552)

    def test_joins_health_leases_and_continuity(self):
        folder = capture(self.root, intro=True)
        result = verify(self.root/"intro.json")
        self.assertEqual(result["joined"], [1, 21, 40, 58])
        self.assertEqual(result["guest_leases"], [2**32+i for i in range(1, 4)])
        self.assertEqual(len(result["motion"]), 4)
        self.corrupt(folder/"intro.json", "[18, 36, 54]", "[18, 36, 57]", "joins")
        self.corrupt(folder/"session.world.log", "OWNERS 547 1 2 3 4", "OWNERS 547 1 2 3 5", "Owner")
        self.corrupt(folder/"session.world.log", "WORLD 549 12 12", "WORLD 549 12 8", "HP changed")
        self.corrupt(folder/"session.world.log", "LIFE 500 0", "LIFE 500 4", "Death")
        self.corrupt(folder/"session.world.log", "EGATE 440 0\n", "", "missing")
        self.corrupt(folder/"run.movement.log", "MOVE1 549 2 4294967297", "MOVE1 549 2 1", "Lease")
        self.corrupt(folder/"run.movement.log", "MOVE1 548 3", "MOVE1 547 3", "duplicate")
        self.corrupt(folder/"run.life.log", "LIFE 540", "DEATH 535 4\nLIFE 540", "life event")

    def test_motion_is_recomputed_and_must_reach_native_pad(self):
        folder = capture(self.root, intro=True, stagger=False)
        self.assertEqual(verify(folder)["joined"], [1]*4)
        self.corrupt(folder/"run.movement.log", "Seat_11 4 29439 4", "Seat_11 4 29439 0", "IPT")
        self.corrupt(folder/"intro.json", '"mask": 8', '"mask": 2', "Motion report")
        self.corrupt(folder/"intro.json", '"passed": true', '"passed": false', "did not pass")
        # Leave all four successful receipts but remove P4's actual travel.
        path = folder/"session.world.log"
        lines = path.read_text().splitlines()
        for n, line in enumerate(lines):
            if line.startswith("EXTRA ") and int(line.split()[1]) >= 746:
                lines[n] = " ".join(line.split()[:8])+" "+xyz(END)+" 12 30"
        path.write_text("\n".join(lines)+"\n")
        path = folder/"run.movement.log"
        lines = path.read_text().splitlines()
        for n, line in enumerate(lines):
            if line.split()[2] == "4" and int(line.split()[1]) >= 746:
                lines[n] = " ".join(line.split()[:-3])+" "+xyz(END)
        path.write_text("\n".join(lines)+"\n")
        with self.assertRaisesRegex(ValueError, "Motion report"):
            verify(folder)

    def test_native_checkpoint_receipt_is_not_a_life_sample(self):
        folder = capture(self.root, intro=True)
        world, life = folder/"session.world.log", folder/"run.life.log"
        marker = "52,GenCheckpoint,CHR_CheckP,78,0,0,191.146,-420.448,-218.919"
        rows = world.read_text().splitlines()
        for i, row in enumerate(rows):
            if row.startswith("WORLD 763 "):
                rows[i] = row.replace("12 12 3 0", "12 12 4 0")+" "+marker
        world.write_text("\n".join(rows)+"\n")
        receipt = "MARKER_SAVE Seat_11 763 52 4 15 0 191.146 -420.448 -218.919 "+xyz(END)
        life.write_text(life.read_text().replace("LIFE 780", receipt+"\nLIFE 780")+
                        "HOST_VIEW 782 2 14\n")
        result = verify(folder)
        self.assertEqual((result["support"], result["release"]), (540, 549))
        for old, new in (("Seat_11", "Seat_10"), ("763 52", "763 53"), ("52 4", "52 1"),
                         ("15 0", "7 0"), ("15 0", "15 1"), ("191.146", "nan"),
                         ("189.446", "999"), ("189.446", ""), ("MARKER_SAVE", "SAVE")):
            with self.subTest(change=new):
                self.corrupt(life, receipt, receipt.replace(old, new), "MARKER_SAVE|life event")
        self.corrupt(life, receipt, receipt+"\n"+receipt, "Unmatched MARKER_SAVE")
        self.corrupt(life, "LIFE 780 0 0 15 15 0\n", "", "LIFE coverage")
        self.corrupt(life, receipt, receipt+"\nDEATH 764 8", "life event")

    def test_original_falling_guests(self):
        folder = Path(__file__).resolve().parents[1]/"buildlogs/map-matrix-hlj8jym6"
        if not (folder/"result.json").exists():
            self.skipTest("Local pre-fix recording unavailable")
        with self.assertRaisesRegex(ValueError, "P2 fell or moved early at 16"):
            verify(folder)


if __name__ == "__main__":
    unittest.main()
