"""Offline party checks for the optional Bast_22 material diagnostic."""
import asyncio
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import grapple_entry as entry
from qa.grapple_persistence import natural_save
from qa import test_grapple_entry as fixtures
from qa import test_grapple_pair as rescue
from qa.grapple_transfer import verify_transfer
from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot


class TransferProof(unittest.TestCase):
    """Offline fixture only. Nothing here is loaded by the game."""
    def setUp(self):
        trial=rescue.RescueTraceTests()
        trial.setUp()
        self.addCleanup(trial.doCleanups)
        trial.check_award()
        self.folder=trial.folder
        self.source=trial.trace
        meta=self.folder/"route.json"
        meta.write_text(json.dumps(dict(json.loads(meta.read_text()),exit_levels=["Learn_40"]*4)))
        self.source.write_text(self.source.read_text()+"BOUNDARY 40 EXIT learn_40 0\n")
        (self.folder/"z.trace").write_text("VISIT 1 Learn_40\n")
        self.world=self.folder/"test.world.log"
        with self.world.open("w") as out:
            for t in range(1,71):
                if t==40:
                    continue
                cells=world_padding()
                if t>=6:
                    cells[34]|=64
                out.write(f"STATE {t} 0 0 0 1 0 0 0\nKEYS {t} 0 9 0 0\nWORLD {t} 12 12 0 0\n"
                          f"FLAGS {t} 0 0 0 0 0 0 0\nCELLS {t} "+" ".join(map(str,cells))+"\n")
        for seat in range(1,5):
            (self.folder/f"travel-p{seat}.cells.log").write_text("".join(
                row for row in self.world.read_text().splitlines(keepends=True) if row.startswith("CELLS ")))
        profile=self.folder/"profile"/"campaign.json"
        game=Campaign(profile,["Bast_22","Learn_40"],"Bast_22")
        game.advance("Learn_40")
        self.entry=Progress.for_campaign(profile,2).entry
        self.entry.write_bytes(world_snapshot("Learn_40",40,player=True,earned=True))

    def verify(self):
        with patch("builtins.print"):
            return verify_transfer(self.folder)

    def test_retained_exit_needs_a_registered_power_from_this_exact_departure(self):
        self.assertEqual(self.verify(),dict(award=6,exit=40,destination="Learn_40",fields=52,
                                            first_destination=41,peers=4))
        for level,tick,earned in (("Learn_40",39,True),("Bast_22",40,True),("Learn_40",40,False)):
            self.entry.write_bytes(world_snapshot(level,tick,player=True,earned=earned))
            with self.assertRaisesRegex(RuntimeError,"destination entry"):
                self.verify()

    def test_guest_must_keep_the_award_on_the_first_destination_frame(self):
        guest=self.folder/"travel-p3.cells.log"
        guest.write_text("".join(row for row in guest.read_text().splitlines(keepends=True)
                                 if not row.startswith("CELLS 41 ")))
        with self.assertRaisesRegex(RuntimeError,"P3 transfer mismatch at 41"):
            self.verify()

    def test_no_forced_boundary_or_transient_transfer(self):
        base=self.world.read_text()
        for tick in (39,41,70):
            rows=base.splitlines()
            i=next(i for i,row in enumerate(rows) if row.startswith(f"CELLS {tick} "))
            fields=rows[i].split()
            self.assertTrue(int(fields[36]) & 64)
            fields[36]=str(int(fields[36]) & ~64)
            rows[i]=" ".join(fields)
            self.world.write_text("\n".join(rows)+"\n")
            with self.assertRaises(RuntimeError):
                self.verify()
        self.world.write_text(base.replace("FLAGS 41 0","FLAGS 41 1"))
        with self.assertRaisesRegex(RuntimeError,"differs"):
            self.verify()
        self.source.write_text(self.source.read_text().replace(" EXIT "," TEST_EXIT "))
        with self.assertRaisesRegex(RuntimeError,"natural"):
            self.verify()


class PartyCells(unittest.TestCase):
    def setUp(self):
        private=tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder=Path(private.name)
        self.prior=(11,12,13,14)
        self.entry={"original":130,"begin":160,"end":180}
        self.rescuer={"begin":90}
        self.owners={t:self.prior if t<=130 else (11,12,13,0 if t<150 else 15)
                     for t in range(1,181)}
        self.world={t:(0,)*34+(64 if t>=70 else 0,)+(0,)*10 for t in self.owners}
        for seat in range(1,5):
            self.write(seat,self.world)

    def write(self,seat,rows):
        path=self.folder/f"original-p{seat}.cells.log"
        path.write_text("".join(f"CELLS {t} "+" ".join(map(str,row))+"\n"
                                for t,row in rows.items() if seat!=4 or t<=130))

    def audit(self):
        return entry.audit_party_cells(self.folder,self.world,self.owners,
                                       self.prior,self.entry,70,self.rescuer)

    def test_first_native_save_may_precede_the_retained_checkpoint(self):
        log=self.folder/"host.life.log"
        for kind in ("GRAPPLE","SAI","PLACEMENT","OVERLAP"):
            for tick in (70,79,100):
                with self.subTest(kind=kind,tick=tick):
                    log.write_text(f"OTHER 53\nGRAPPLE_SAVE {tick} {kind}\n")
                    self.assertEqual(natural_save(self.folder,{},70,100),dict(tick=tick,source=kind))

    def test_automatic_checkpoint_needs_one_real_post_award_publication(self):
        log=self.folder/"host.life.log"
        row="GRAPPLE_SAVE 80 GRAPPLE\n"
        for contents in ("",row*2,"GRAPPLE_SAVE 80 TEST","GRAPPLE_SAVE 80",
                         "GRAPPLE_SAVE 69 SAI","GRAPPLE_SAVE 101 OVERLAP","GRAPPLE_SAVE X SAI"):
            with self.subTest(contents=contents), self.assertRaises(RuntimeError):
                log.write_text(contents)
                natural_save(self.folder,{},70,100)
        log.write_text(row)
        with self.assertRaisesRegex(RuntimeError,"Diagnostic"):
            natural_save(self.folder,{"test_checkpoint":95},70,100)

    def test_p4_can_leave_while_the_remaining_party_keeps_the_unlock(self):
        self.assertEqual(self.audit(),dict(begin=40,original_end=130,continuing_end=180,award=70))
        self.owners[146]=(11,19,13,0)
        with self.assertRaisesRegex(RuntimeError,"P2 identity"):
            self.audit()

    def test_three_continuing_peers_earn_the_power_while_p2_is_absent(self):
        gap=(11,0,13,14)
        current=(11,15,13,14)
        owners={t:self.prior if t<55 else gap if t<90 else current for t in self.world}
        window=dict(original=50,released=53,active=91,begin=95,end=120)
        self.write(2,{t:r for t,r in self.world.items() if t<=50})
        fresh=self.folder/"fresh-p2.cells.log"
        fresh.write_bytes((self.folder/"original-p4.cells.log").read_bytes())

        def verify():
            return entry.audit_departure_cells(self.folder,self.world,owners,window,10,46,60,70)

        self.assertEqual(verify(),15)
        for tick,value in ((24,gap),(60,self.prior),(69,current),(90,self.prior),(119,gap)):
            before=owners[tick]
            owners[tick]=value
            with self.subTest(tick=tick), self.assertRaises(RuntimeError):
                verify()
            owners[tick]=before
        fresh.write_text(fresh.read_text().replace("CELLS 91 ", "CELLS 192 "))
        with self.assertRaisesRegex(RuntimeError,"Fresh P2"):
            verify()

    def test_rescuer_departure_uses_the_second_socket_and_keeps_other_readers(self):
        async def replay():
            def client(slot):
                return SimpleNamespace(slot=slot,save_cells=Mock(),leave=AsyncMock(),
                                       writer=SimpleNamespace(write=Mock(),drain=AsyncMock()))
            peers=[SimpleNamespace(client=client(i)) for i in range(1,5)]
            original=peers[1]
            route=entry.RescuerDeparture(None,peers,folder=self.folder,rest=1200)
            route.tasks=[None]+[asyncio.create_task(asyncio.sleep(100)) for _ in peers]
            survivors=route.tasks[1],route.tasks[3],route.tasks[4]
            route.ticks=Mock(side_effect=[(130,)*4,(135,)*3])
            route.wait=AsyncMock()
            route.air_shot=AsyncMock(return_value={"begin":1400,"end":1610})
            fresh=client(2)
            replacement=SimpleNamespace(client=fresh,frames={1341:None},receive=AsyncMock())
            report={"level":"Bast_22","returns":[{},{"reason":"Completed the third throw input"}]}
            with patch.object(entry.AllPanels,"play",AsyncMock()), \
                    patch.object(entry.RecordingClient,"connect",AsyncMock(return_value=fresh)), \
                    patch.object(entry,"Peer",return_value=replacement):
                await route.play("unused",report)
            self.assertEqual(survivors,(route.tasks[1],route.tasks[3],route.tasks[4]))
            self.assertEqual(route.peers[1],replacement)
            original.client.leave.assert_awaited_once()
            self.assertEqual(route.final_rest,180)
            route.air_shot.assert_awaited_once_with(2)
            fresh.save_cells.assert_called_once_with(self.folder,"fresh-p2")
            for task in route.tasks[1:]:
                task.cancel()
            await asyncio.gather(*route.tasks[1:],return_exceptions=True)
        asyncio.run(replay())

    def test_p4_must_receive_power_on_first_active_frame_before_idle_window(self):
        info=dict(self.entry,released=135,active=150)
        peer=dict(self.world)
        entry.audit_fresh_cells(self.world,peer,self.owners,self.owners[160],info,64)
        peer[150]=self.world[69]
        with self.assertRaisesRegex(RuntimeError,"at 150"):
            entry.audit_fresh_cells(self.world,peer,self.owners,self.owners[160],info,64)

    def test_every_original_socket_needs_matching_power_before_and_after_grant(self):
        for seat,t in ((4,69),(2,70),(1,125),(3,149),(1,180)):
            with self.subTest(seat=seat,t=t):
                rows=dict(self.world)
                rows[t]=self.world[69 if t>=70 else 70]
                self.write(seat,rows)
                with self.assertRaisesRegex(RuntimeError,f"P{seat} power cells"):
                    self.audit()
                self.write(seat,self.world)

    def test_repeated_progress_loss_or_an_omitted_frame_fails(self):
        for missing in (False,True):
            rows=dict(self.world)
            if missing:
                del rows[152]
            else:
                rows[152]=rows[69]
            for seat in range(1,5):
                self.write(seat,rows)
            with self.assertRaisesRegex(RuntimeError,"power cells"):
                entry.audit_party_cells(self.folder,rows,self.owners,self.prior,self.entry,70,self.rescuer)

    def test_original_and_fresh_subscriptions_are_independent(self):
        async def replay():
            async def connect(*args,**kwargs):
                writer=SimpleNamespace(write=Mock(),drain=AsyncMock())
                return entry.RecordingClient(None,writer,4)
            with patch.object(entry.Client,"connect",connect), \
                    patch.object(entry.Client,"receive",AsyncMock(side_effect=["CELLS 1 4","KEYS 1 2","CELLS 2 3"])):
                a,b=[await entry.RecordingClient.connect("unused",claim=True) for _ in range(2)]
                await a.receive()
                await a.receive()
                await b.receive()
                for client in (a,b):
                    client.writer.write.assert_called_once_with(b"CELLS\n")
                self.assertEqual(a.cells,["CELLS 1 4"])
                self.assertEqual(b.cells,["CELLS 2 3"])
        asyncio.run(replay())

    def test_replacement_activation_uses_its_own_first_complete_frame(self):
        async def replay():
            def client(slot):
                return SimpleNamespace(slot=slot,save_cells=Mock(),leave=AsyncMock(),
                                       writer=SimpleNamespace(write=Mock(),drain=AsyncMock()))
            peers=[SimpleNamespace(client=client(i),frames={50:None}) for i in range(1,5)]
            original=peers[3].client
            route=entry.LateEntry(None,peers,folder=self.folder,rest=1200)
            route.tasks=[None]*4+[asyncio.create_task(asyncio.sleep(100))]
            route.ticks=Mock(side_effect=[(130,)*4,(135,)*3])
            route.wait=AsyncMock()
            route.air_shot=AsyncMock(side_effect=[{"begin":80,"end":120},{"begin":180,"end":390}])
            fresh=client(4)
            replacement=SimpleNamespace(client=fresh,frames={173:None,174:None},receive=AsyncMock())
            report={"level":"Bast_22"}
            with patch.object(entry.AllPanels,"play",AsyncMock()), \
                    patch.object(entry.RecordingClient,"connect",AsyncMock(return_value=fresh)), \
                    patch.object(entry,"Peer",return_value=replacement),patch("builtins.print"):
                await route.play("unused",report)
            await route.tasks[-1]
            original.leave.assert_awaited_once()
            self.assertEqual(report["late_entry"],dict(original=130,released=135,active=173,
                                                       begin=180,end=390))
            original.save_cells.assert_called_once_with(self.folder,"original-p4")
            fresh.save_cells.assert_called_once_with(self.folder,"fresh-p4")
        asyncio.run(replay())

    def test_exit_driver_stops_input_on_first_real_level_message(self):
        async def replay():
            def client(slot):
                return SimpleNamespace(slot=slot,save_cells=Mock(),send_extended=AsyncMock(),
                                       level="Bast_22",receive=asyncio.Event().wait)
            peers=[SimpleNamespace(client=client(i)) for i in range(1,5)]
            route=entry.Departure(None,peers,folder=self.folder,rest=1200,route=[(200,4),(60,8)])
            route.tasks=[None]+[asyncio.create_task(asyncio.sleep(100)) for _ in peers]
            tick=200
            route.ticks=lambda: (tick,)*4
            async def wait(predicate,*_):
                nonlocal tick
                self.assertFalse(predicate())
                tick+=90
                for peer in peers:
                    peer.client.level="Learn_40"
                self.assertTrue(predicate())
            route.wait=wait
            report={}
            with patch.object(entry.AllPanels,"play",AsyncMock()):
                await route.play("unused",report)
            for task in route.tasks[1:]:
                task.cancel()
            await asyncio.gather(*route.tasks[1:],return_exceptions=True)
            self.assertEqual(report["exit_inputs"],[(200,290,4)])
            self.assertEqual([x.args[0] for x in peers[1].client.send_extended.await_args_list],[4,0])
            self.assertEqual(report["exit_levels"],["Learn_40"]*4)
            for seat,peer in enumerate(peers,1):
                peer.client.save_cells.assert_called_once_with(self.folder,f"travel-p{seat}")
        asyncio.run(replay())

    def test_replacement_only_evidence_or_mounted_fire_cannot_pass(self):
        prior=fixtures.EntryTests()
        prior.setUp()
        self.addCleanup(prior.doCleanups)
        prior.replay()
        with self.assertRaisesRegex(RuntimeError,"original party"):
            entry.audit_action(prior.folder,require_party=True)
        log=prior.folder/"host.movement.log"
        base=log.read_text()
        for flags in (1,2,4,8,16,24,32):
            with self.subTest(flags=flags):
                log.write_text(base.replace(" 32 63 32 0 0 0 ",f" 32 63 32 0 {flags} 0 "))
                with self.assertRaisesRegex(RuntimeError,"airborne"):
                    entry.audit_air_shot(prior.folder,80,300,4,5)


if __name__=="__main__":
    unittest.main()
