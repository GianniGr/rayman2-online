import unittest
from pathlib import Path
import tempfile
from qa.gameplay_coverage import coverage, sample


class MapExercise(unittest.TestCase):
    def test_distinct_inputs_require_current_owners_scene_and_contiguous_lease(self):
        def frame(t, keys="1 2", owner=2, scene=0):
            return (f"OWNERS {t} 1 {owner} 0 0\nKEYS {t} {keys} 0 0\nSCENE {t} {scene}\n"
                    f"STATE {t} 0 0 0 1 0 0 0\nWORLD {t} 12 12 0 0\n").encode().splitlines(True)
        rows = frame(1)+frame(2)+frame(3,owner=3)+frame(5)+frame(6,"2 2")+frame(7,scene=77)
        rows += frame(8,owner=1)+frame(9,"0 1")+frame(10)[1:]
        stats = sample(rows,concurrency=True)
        self.assertEqual((stats["simultaneous"],stats["distinct"],stats["longest_distinct"]),(5,4,2))

    def test_requires_matching_two_player_frames(self):
        rows = [b"OWNERS 2 1 4 0 0\n",b"KEYS 2 0 2 0 0\n",b"SCENE 2 0\n",
                b"STATE 2 0 0 0 1 0 0 0\n",b"WORLD 2 12 12 0 0\n"]
        self.assertEqual(sample(rows+rows),dict(paired=1,controls=1,scene=0))
        for index, bad in ((0,b"OWNERS 2 1 0 0 0\n"),(3,b"STATE 1 0 0 0 1 0 0 0\n"),
                           (4,b"WORLD 2 12 -1 0 0\n"),(4,b"WORLD 2 12 12 0 1\n")):
            trial=rows.copy()
            trial[index]=bad
            self.assertEqual(sample(trial)["paired"],0)
        rows[2]=b"SCENE 2 38\n"
        self.assertEqual(sample(rows),dict(paired=1,controls=0,scene=1))

    def test_synthetic_progress_cannot_inflate_coverage(self):
        with tempfile.TemporaryDirectory() as root:
            for name in ("diagnostic-only-test", "survey-short", "marked", "regular"):
                folder = Path(root)/name
                folder.mkdir()
                (folder/"sample.trace").write_bytes(b"VISIT 1 Learn_10\n")
                (folder/"sample.world.log").write_bytes(b"".join(
                    f"STATE {i} 0 0 0 1 0 0 0\nWORLD {i} 12 12 0 0\n".encode()
                    for i in range(100)))
            (Path(root)/"marked"/"DIAGNOSTIC-SYNTHETIC.txt").touch()
            result = coverage(Path(root))["Learn_10"]
            self.assertEqual(result["runs"],1)
            self.assertEqual(result["most_controls"]["folder"], "regular")
