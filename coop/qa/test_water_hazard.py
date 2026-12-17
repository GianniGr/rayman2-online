"""Synthetic host recordings for the Water_10 verifier, independent of game data."""
import contextlib
import io
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .water_hazard import audit
else:
    from water_hazard import audit


class WaterHazardTests(unittest.TestCase):
    def setUp(self):
        private=tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder=Path(private.name)
        (self.folder/"ability.json").write_text(
            '{"level":"Water_10","pair_p1":4,"trials":[{"start":1,"end":200}]}')
        self.trace=self.folder/"host.trace"
        self.control=(
            "VISIT 1 Water_10\nEDGE 1 Water_10 41 25 34 0 1 2\n"
            "EDGE 22 Water_10 1 0 0 0 37 10\nEDGE 22 Water_10 41 25 34 0 2 3\n"
            "EDGE 22 Water_10 1 0 0 0 10 11\nEDGE 26 Water_10 1 0 0 0 15 22\n")
        self.trace.write_text(self.control)
        (self.folder/"host.interaction.log").write_text("".join(
            f"LEVEL {t} {t} Water_10\n" for t in range(1,201)))

    def record(self,miss=(),stay_dry=(3,),no_clip=(),unpaired=False,void=()):
        # P3 stays dry in the positive control. Every submerged seat must
        # trigger its own animation, native death and zero-HP LIFE update.
        start={1:21,2:20,3:46,4:19}
        death={i:t+109 for i,t in start.items() if i not in stay_dry and i not in miss}
        (self.folder/"host.life.log").write_text("".join(
            f"DEATH {tick-1} {1<<(seat-1)}\n" for seat,tick in death.items()))
        with (self.folder/"host.world.log").open("w") as out:
            for t in range(1,201):
                dead=sum(1<<(seat-1) for seat,tick in death.items() if t>=tick)
                hp={i:0 if dead&(1<<(i-1)) else 12 for i in start}
                pos,clips={},[]
                for i,begin in start.items():
                    z=-78.0 if t<begin or i in stay_dry else -79.4
                    if i in void and t>begin+10:
                        z-=.5*(t-begin-10)
                    pos[i]=f"-140 -234 {z}"
                    clip=143 if i not in no_clip and begin+5<=t<death.get(i,0) else 2
                    clips.append(str(clip<<16))
                out.write(
                    f"CELLS {t}"+(" 0"*45)+"\n"
                    f"OWNERS {t} 1 2 3 4\nLIFE {t} {dead} 0 0 0 0\n"
                    f"STATE {t} {pos[1]} 1 {pos[2]}\n"
                    f"EXTRA {t} 12 {pos[3]} {hp[3]} 30 {pos[4]} {hp[4]} 30\n"
                    f"KEYS {t} 8 9 0 {1 if unpaired else 8} 1 1 1 1 {' '.join(clips)}\n"
                    f"WORLD {t} {hp[1]} {hp[2]} 1 0 "
                    "41,piranhapeti,MIC_BancDePiran,46,0,0,-136.913,-240.892,-77.8085\n")
        with contextlib.redirect_stdout(io.StringIO()):
            return audit(self.folder)

    def test_native_death_for_every_exposed_seat_leaves_dry_player_live(self):
        self.assertEqual(self.record(),{1:21,2:20,4:19})

    def trial(self,extra="",omit="",solo=False):
        self.trace.write_text(self.control)
        self.record()
        if not solo:
            self.trace.write_text(
                "VISIT 1 Water_10\nEDGE 1 Water_10 41 25 34 0 1 2\n"
                "EDGE 26 Water_10 1 0 0 0 37 15\nEDGE 26 Water_10 1 0 0 0 15 22\n")
        with (self.folder/"host.life.log").open("a") as out:
            for seat,crossing in ((1,21),(2,20),(4,19)):
                for name,delay in (("HIT",1),("CAMERA",5),("CLEAR",109)):
                    if not (seat==2 and name==omit):
                        out.write(f"SCHOOL {crossing+delay} {seat} {name} 143\n")
            out.write(extra)
        with contextlib.redirect_stdout(io.StringIO()):
            return audit(self.folder,trial=True)

    def test_trial_requires_native_reaction_and_per_seat_camera_guard(self):
        self.assertEqual(self.trial(),{1:21,2:20,4:19})
        with self.assertRaisesRegex(RuntimeError,"missing or repeated"):
            self.trial(omit="CAMERA")
        with self.assertRaisesRegex(RuntimeError,"disagree with host route"):
            self.trial(omit="CLEAR",extra="SCHOOL 190 2 CLEAR 143\n")

    def test_trial_cannot_hit_dry_guest_or_enter_solo_branch(self):
        with self.assertRaisesRegex(RuntimeError,"Unexpected or missing"):
            self.trial(extra="SCHOOL 20 3 HIT 143\n")
        with self.assertRaisesRegex(RuntimeError,"Solo piranha branch"):
            self.trial(solo=True)

    def test_trial_rejects_power_change(self):
        self.trial()
        path=self.folder/"host.world.log"
        line="CELLS 30"+" 0"*30
        path.write_text(path.read_text().replace(line+" 0",line+" 4"))
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(RuntimeError,"power bits"):
            audit(self.folder,trial=True)

    def test_live_hazard_checks_raw_logs_before_the_report_is_written(self):
        self.trial()
        report={"level":"Water_10","pair_p1":4,"hazard":True,"passed":False,
                "trials":[{"start":1,"end":200}]}
        (self.folder/"ability.json").write_text("{}")
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(audit(self.folder,report=report),{1:21,2:20,4:19})
        path=self.folder/"host.world.log"
        path.write_text(path.read_text().replace("KEYS 47 8 9 0","KEYS 47 8 9 2"))
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(RuntimeError,"living P3"):
            audit(self.folder,report=report)

    def test_live_hazard_cannot_pass_if_p2_avoids_the_pool(self):
        self.record(stay_dry=(2,3))
        report={"level":"Water_10","pair_p1":4,"hazard":True,
                "trials":[{"start":1,"end":200}]}
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(RuntimeError,"exactly P1"):
            audit(self.folder,report=report)

    def test_original_failure_all_guests_bypass_the_school(self):
        with self.assertRaisesRegex(RuntimeError,"P2 at 20, P3 at 46, P4 at 19"):
            self.record(miss=(2,3,4),stay_dry=())

    def test_missed_unpaired_guest_also_fails(self):
        with self.assertRaisesRegex(RuntimeError,"P3 at 46"):
            self.record(miss=(3,),stay_dry=(2,))

    def test_unrelated_death_or_unbounded_fall_cannot_pass(self):
        for kwargs in ({"no_clip":(4,)},{"void":(4,)}):
            with self.subTest(kwargs=kwargs), self.assertRaisesRegex(RuntimeError,"P4 at 19"):
                self.record(**kwargs)

    def test_pair_must_approach_and_cross_together(self):
        with self.assertRaisesRegex(RuntimeError,"matched approach"):
            self.record(unpaired=True)
        with self.assertRaisesRegex(RuntimeError,"threshold crossings"):
            self.record(stay_dry=(4,))

    def test_another_school_or_visit_is_inconclusive(self):
        original=self.trace.read_text()
        self.trace.write_text(original.replace("41 25 34 0 2 3","42 25 34 0 2 3"))
        with self.assertRaisesRegex(RuntimeError,"school activation"):
            self.record()
        self.trace.write_text(original+"VISIT 2 Water_10\n")
        with self.assertRaisesRegex(RuntimeError,"single Water_10"):
            self.record()

    def test_spectator_state_must_persist(self):
        self.record()
        world=self.folder/"host.world.log"
        world.write_text(world.read_text().replace("LIFE 132 11 ","LIFE 132 3 "))
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(RuntimeError,"P4 at 19"):
            audit(self.folder)

    def test_missed_second_crossing_after_recovery(self):
        self.record()
        path=self.folder/"ability.json"
        path.write_text(path.read_text().replace('"end":200','"end":920'))
        world=self.folder/"host.world.log"
        last=[row.split() for row in world.read_text().splitlines() if row.split()[1]=="200"]
        with world.open("a") as out,(self.folder/"host.interaction.log").open("a") as levels:
            for t in range(201,921):
                levels.write(f"LEVEL {t} {t} Water_10\n")
                for row in last:
                    row[1]=str(t)
                    if t>=728 and row[0]=="LIFE":
                        row[2]="3"
                    if t>=728 and row[0]=="EXTRA":
                        row[10]="-78.0" if t<750 else "-79.4"
                        row[11]="12"
                    out.write(" ".join(row)+"\n")
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(RuntimeError,"P4 at 750"):
            audit(self.folder)


if __name__=="__main__":
    unittest.main()
