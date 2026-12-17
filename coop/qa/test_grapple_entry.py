"""Synthetic controls for P4 replacement and post-jump projectile evidence."""
import contextlib
import asyncio
import io
import json
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest.mock import AsyncMock, patch

if __package__:
    from . import grapple_unlock
    from .grapple_entry import audit_action, audit_air_shot
else:
    import grapple_unlock
    from grapple_entry import audit_action, audit_air_shot

from qa import grapple_persistence as persistence


class EntryTests(unittest.TestCase):
    def setUp(self):
        private=tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder=Path(private.name)
        meta={"level":"Bast_22","late_entry":{"released":40,"begin":80,"end":300}}
        (self.folder/"route.json").write_text(json.dumps(meta))

    def replay(self,*,locked=False,mask=None,new=5,lease=5,rise=2,desync=False):
        with (self.folder/"host.world.log").open("w") as out, \
                (self.folder/"fresh-p4.cells.log").open("w") as raw, \
                (self.folder/"host.movement.log").open("w") as motion:
            for t in range(1,301):
                owner=4 if t<40 else 0 if t<75 else new
                cells=[0]*45
                cells[34]=0 if locked or t<20 else 64
                power=f"CELLS {t} "+" ".join(map(str,cells))+"\n"
                z=rise if 145<=t<180 else 0
                held=16 if 140<=t<152 else 32 if 162<=t<174 else 0
                out.write(power+f"OWNERS {t} 1 2 3 {owner}\nSTATE {t} 1 2 3 1 4 5 6\n"
                          f"EXTRA {t} 12 0 0 0 12 30 1 2 {z} 12 30\n"
                          f"KEYS {t} 0 0 0 {held} 1 1 1 1 1 1 1 1\nWORLD {t} 12 12 0 0\n")
                if t>=80:
                    raw.write(power.replace(" 64 "," 0 ") if desync and t==90 else power)
                    motion.write(f"MOVE1 {t} 4 {new} Bast_22 {held} 63 {held} 0 0 0 1 2 {z}\n")
        (self.folder/"shot.log").write_text(
            f"SHOT Bast_22 165 ALLOC 1 4 0 4 {lease} 1 projectiles Alw_Projectile_\n"
            f"SHOT Bast_22 205 RELEASE 1 4 0 4 {lease} 1 _ _\n")
        (self.folder/"grapple.log").write_text(
            "QUERY 168 65538 1 1 1 0\n"+"QUERY 170 65539 1 8 1 0\n"+
            ("QUERY 169 65538 1 8 1 0\n" if (not locked if mask is None else mask) else ""))
        with patch.object(grapple_unlock,"audit",return_value=(8,15,20)), \
                contextlib.redirect_stdout(io.StringIO()):
            return audit_action(self.folder,locked)

    def test_new_owner_must_jump_and_query_grapple_material(self):
        self.assertEqual(self.replay()["mask_8"],1)
        for kwargs in ({"new":4},{"lease":4},{"rise":0},{"desync":True},{"mask":False}):
            with self.subTest(kwargs=kwargs), self.assertRaises(RuntimeError):
                self.replay(**kwargs)

    def test_locked_air_shot_is_a_separate_control(self):
        self.assertEqual(self.replay(locked=True)["mask_8"],0)
        with self.assertRaisesRegex(RuntimeError,"material"):
            self.replay(locked=True,mask=True)

    def test_pooled_reuse_cannot_supply_grapple_material(self):
        self.replay()
        shots=self.folder/"shot.log"
        shots.write_text(shots.read_text().split("SHOT Bast_22 205")[0] +
                         "SHOT Bast_22 168 ALLOC 1 5 0 0 0 0 debris debris\n")
        with self.assertRaisesRegex(RuntimeError,"slot reuse"):
            audit_air_shot(self.folder,80,300,4,5)

    def test_a_second_jump_or_a_lease_change_is_not_one_trial(self):
        self.replay()
        path=self.folder/"host.world.log"
        original=path.read_text()
        path.write_text(original.replace("KEYS 148 0 0 0 16", "KEYS 148 0 0 0 0"))
        with self.assertRaisesRegex(RuntimeError,"jump"):
            audit_air_shot(self.folder,80,300,4,5)
        path.write_text(original.replace("OWNERS 50 1 2 3 0","OWNERS 50 1 7 3 0"))
        with patch.object(grapple_unlock,"audit",return_value=(8,15,20)), \
                self.assertRaisesRegex(RuntimeError,"ownership"):
            audit_action(self.folder)

    def test_replay_drives_p2_by_restored_wire_ticks(self):
        async def fake_session(folder,profile,frames,*,level,receiver):
            self.assertEqual(level,"Bast_22")
            self.assertGreater(frames,335)
            reader=asyncio.StreamReader()
            peer=SimpleNamespace(reader=reader,slot=2,send_extended=AsyncMock())
            for t in range(6001,6001+frames):
                reader.feed_data(f"FLAGS {t} 0\nCELLS {t} 0\nWORLD {t} 12 12 0 0\n".encode())
            reader.feed_eof()
            await receiver(peer,folder)
            masks=[call.args[0] for call in peer.send_extended.await_args_list]
            changes=[mask for i,mask in enumerate(masks) if i==0 or mask!=masks[i-1]]
            self.assertEqual(changes,[0,16,0,32,0])
            self.assertEqual(len((folder/"2.cells").read_text().splitlines()),frames)
        with patch.object(persistence,"session",fake_session):
            asyncio.run(persistence.replay_action(self.folder,None,6000))

    def test_existing_p2_and_fresh_p4_must_both_query_mask_eight(self):
        self.replay()
        path=self.folder/"host.world.log"
        prior=path.read_text().splitlines()
        output=[]
        for line in prior:
            row=line.split()
            t=int(row[1])
            if row[0]=="OWNERS":
                row[5]="4"
            if row[0]=="STATE":
                row[8]="2" if 145<=t<180 else "0"
            if row[0]=="KEYS":
                row[3],row[5]=row[5],row[3]
            output.append(" ".join(row))
        def shifted(line,index=1):
            row=line.split()
            row[index]=str(int(row[index])+300)
            if row[0]=="CELLS":
                row[36]="64"
            return " ".join(row)
        output.extend(map(shifted,prior))
        path.write_text("\n".join(output)+"\n")
        raw=self.folder/"fresh-p4.cells.log"
        raw.write_text("".join(shifted(line)+"\n" for line in raw.read_text().splitlines()))
        for name,index in (("host.movement.log",1),("shot.log",2),("grapple.log",1)):
            path=self.folder/name
            original=path.read_text()
            path.write_text(original.replace(" 4 5 Bast_22 "," 2 2 Bast_22 ").replace(" 0 4 5 1 "," 0 2 2 1 ")+
                            "".join(shifted(line,index)+"\n" for line in original.splitlines()))
        meta={"level":"Bast_22","rescuer":{"begin":80,"end":300},
              "late_entry":{"original":305,"released":340,"begin":380,"end":600}}
        (self.folder/"route.json").write_text(json.dumps(meta))
        with patch.object(grapple_unlock,"audit",return_value=(8,15,20)), \
                contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(audit_action(self.folder)["launch"],465)
            path=self.folder/"grapple.log"
            path.write_text(path.read_text().replace("QUERY 169 65538","QUERY 169 65539"))
            with self.assertRaisesRegex(RuntimeError,"material"):
                audit_action(self.folder)

    def test_p2_restart_action_must_match_local_ticks(self):
        self.replay()
        def update(line):
            fields=line.split()
            fields[1]=str(int(fields[1])+6000)
            if fields[0]=="KEYS":
                fields[3],fields[5]=fields[5],fields[3]
            elif fields[0]=="STATE":
                fields[8]="2" if 6145<=int(fields[1])<6180 else "0"
            return " ".join(fields)+"\n"
        path=self.folder/"host.world.log"
        path.write_text("".join(update(line) for line in path.read_text().splitlines()))
        path=self.folder/"host.movement.log"
        path.write_text(path.read_text().replace(" 4 5 Bast_22 "," 2 2 Bast_22 "))
        path=self.folder/"shot.log"
        path.write_text(path.read_text().replace(" 0 4 5 1 "," 0 2 2 1 "))
        result=audit_air_shot(self.folder,6080,6300,2,2,offset=6000)
        self.assertEqual(result["launch"],6165)
        with self.assertRaisesRegex(RuntimeError,"input|samples"):
            audit_air_shot(self.folder,6080,6300,2,2,offset=6001)
        logs=self.folder/"logs"
        logs.mkdir()
        for path in self.folder.glob("*.log"):
            if path.name!="fresh-p4.cells.log":
                (logs/path.name).write_bytes(path.read_bytes())
        world=logs/"host.world.log"
        world.write_text("".join(line if not line.startswith("OWNERS ") else
                                 " ".join(line.split()[:4])+" 0 0\n"
                                 for line in world.read_text().splitlines(True)))
        for seat in (1,2):
            (self.folder/f"{seat}.cells").write_text("".join(line for line in
                world.read_text().splitlines(True) if line.startswith("CELLS ")))
        timeline=logs/"host.interaction.log"
        timeline.write_text("".join(f"LEVEL {6000+t} {t} Bast_22\n" for t in range(1,301)))
        with patch.object(persistence,"WINDOW",(80,300)):
            self.assertEqual(persistence.verify_action(self.folder,6000)["launch"],6165)
            timeline.write_text(timeline.read_text().replace("6165 165","6165 166"))
            with self.assertRaisesRegex(RuntimeError,"timeline"):
                persistence.verify_action(self.folder,6000)


if __name__=="__main__":
    unittest.main()
