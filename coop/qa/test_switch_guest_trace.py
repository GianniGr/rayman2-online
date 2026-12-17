"""Offline checks for guest decision observation."""
import asyncio
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa.switch_guest_trace import guest, instrument, START, TRACE, GUARD, late_guest


class GuestTraceTests(unittest.TestCase):
    def test_door_trace_retains_native_read_write_and_host_watch(self):
        from qa.install_door_trace import patch, CALLBACK, COND, OBSERVE, WRITE
        for nl in (b"\n",b"\r\n"):
            body = nl.join((b"case eProc_ChangeOneCustomBit:", b"      unsigned long ulMask = effect();",
                            b"      M_EvalNextParameter(&stParam);",WRITE,b"case eProc_ChangeManyCustomBits:"))
            for name, anchor in (("oso_director.h",CALLBACK),("oso_ai_watch.h",OBSERVE),
                                 ("AI/Procedur.c",body),("AI/Cond.c",COND)):
                original = nl + anchor + nl
                out = patch(name,original)
                self.assertEqual(out.count(b"effect()"),original.count(b"effect()"))
                self.assertEqual(out.count(b"M_EvalNextParameter("),original.count(b"M_EvalNextParameter("))
                self.assertNotIn(b"\n",out.replace(nl,b""))
                if name=="AI/Procedur.c":
                    self.assertLess(out.index(WRITE),out.index(b'"WRITE"'))
                else:
                    self.assertEqual(out.count(anchor),1)
                for bad in (out,original+original,b""):
                    with self.assertRaises(ValueError):
                        patch(name,bad)

    def test_guest_observer_precedes_original_guard(self):
        for nl in (b"\n",b"\r\n"):
            src = nl.join((START,b"{",b"    int i;",GUARD,b"    oso_director_visit();",b"}"))
            out = instrument(src)
            self.assertEqual(out.replace(TRACE.replace(b"\n",nl),b""),src)
            self.assertLess(out.index(b'getenv("OSO_SWITCH_EDGE_LOG")'),out.index(GUARD))
            for bad in (out,src+src,src.replace(GUARD,b""),src.replace(START,b"")):
                with self.assertRaises(ValueError):
                    instrument(bad)

    def test_guest_edges_require_current_native_application(self):
        setup = "SWITCH_EDGE Morb_20 0 1 4 19 16 18 1 3".split()
        door = "SWITCH_EDGE Morb_20 824 800 4 19 16 18 3 4".split()
        fan = "SWITCH_EDGE Morb_20 825 804 4 15 12 14 1 2".split()
        applied = {821,824,825}
        result = guest(4,applied,[setup,door,fan])
        self.assertEqual(result["door"],(800,824))
        self.assertEqual(result["fan"],(804,825))
        for bad in ([setup],[door],[fan,door],[door,door,fan],
                    [door[:5]+["27"]+door[6:],fan],
                    [door[:2]+["819"]+door[3:],fan],
                    [door,fan[:4]+["3"]+fan[5:]]):
            with self.assertRaises(ValueError):
                guest(4,applied,bad)

    def test_old_guest_or_transient_boolean_cannot_certify_late_join(self):
        def frame(t,lease):
            return [f"OWNERS {t} 1 2 {lease} 0".split(), f"EXTRA {t} {4 if lease else 0}".split(),
                    f"WORLD {t} 9 9 1 0 28,interrupteur,OLD_interrupteu,14,0,0,1,1,1,3".split()]
        world = frame(821,0)+frame(940,3)+frame(941,3)+frame(945,3)
        commit = ["COMMIT 940 3 Morb_20 0".split()]
        applied = ["SWITCH_APPLY Morb_20 941 3 28 6 1 0 1".split(),
                   "SWITCH_APPLY Morb_20 945 3 28 6 1 1 1".split()]
        edges = ["SWITCH_EDGE Morb_20 941 2 3 19 16 18 3 4".split(),
                 "SWITCH_EDGE Morb_20 945 6 3 15 12 14 1 2".split()]
        self.assertEqual(late_guest(821,world,commit,applied,edges)["first_commit"],940)
        for bad in (dict(world=frame(821,3)+world[3:]),dict(world=world[:-3]+frame(945,9)),
                    dict(world=world[:3]+frame(900,0)+world[3:]+frame(943,9)),
                    dict(world=world+["OWNERS 943 1 4 3 0".split()]),
                    dict(world=world+["EXTRA 820 4".split()]),
                    dict(commits=commit+["COMMIT 945 3 Morb_20 1".split()]),
                    dict(commits=["COMMIT 821 3 Morb_20 0".split()]),
                    dict(commits=["COMMIT 940 3 Morb_20 1".split()]),
                    dict(readbacks=[applied[0][:-3]+["0","0","0"],applied[1]]),
                    dict(readbacks=[applied[0],applied[1][:-2]+["0","1"]]),
                    dict(edges=[edges[0][:2]+["940"]+edges[0][3:],edges[1]])):
            args = dict(world=world,commits=commit,readbacks=applied,edges=edges)
            args.update(bad)
            with self.assertRaises(ValueError):
                late_guest(821,**args)

    def test_early_fan_requires_fresh_start_and_native_door_timer(self):
        setup = "SWITCH_EDGE Morb_20 1035 1 3 19 16 18 1 3".split()
        fan = "SWITCH_EDGE Morb_20 1035 2 3 15 12 14 1 2".split()
        door = "SWITCH_EDGE Morb_20 1057 23 3 19 16 18 3 4".split()
        applied = {1035, 1057}
        edges = [setup,fan,door]
        timer = [r.split() for r in (
            "DOOR 3 1035 3 19 19 eFunc_GetElapsedTime -1 0 0 0 46 46",
            "DOOR 3 1035 3 19 19 eCond_Greater 0 0 0 0 46 46",
            "DOOR 23 1057 3 19 19 eFunc_GetElapsedTime -1 0 0 0 46 46",
            "DOOR 23 1057 3 19 19 eCond_Greater 1 0 0 0 46 46",
            "DOOR 23 1057 3 19 28 READ 1 134217728 134217760 134217760 46 46",
            "DOOR 23 1057 3 19 19 eCond_IsCustomBitSet 1 0 0 0 46 46",
            "DOOR 23 1057 3 19 19 eProc_ChangeMyComport -1 0 0 0 46 46")]
        self.assertEqual(guest(3,applied,edges,timer)["door_wait_ticks"], [3])
        for bad in (None, timer[2:], timer[:-1]):
            with self.assertRaises(ValueError):
                guest(3,applied,edges,bad)
        with self.assertRaises(ValueError):
            guest(3,applied,[fan,door],timer)
        for field in (1,2,3,4,5,7,8,9,10):
            broken = [r[:] for r in timer]
            broken[4][field] = "0"
            with self.assertRaises(ValueError):
                guest(3,applied,edges,broken)


class LateLaunchTests(unittest.IsolatedAsyncioTestCase):
    async def test_p2_launches_once_on_first_complete_active_switch_then_idles(self):
        from qa.switch_live import feedback_route
        from qa import p2_combat_live as combat
        done = asyncio.Event()
        current = 0
        commands, launches = [], []
        switch = "28,interrupteur,OLD_interrupteu,14,0,0,1,1,1"
        worlds = [f"1 0 {switch},1", f"1 1 {switch},3", f"1 0 {switch.replace('OLD_', 'NEW_')},3",
                  f"2 0 {switch},3", f"1 0 {switch}", f"1 0 {switch},3",
                  f"1 0 {switch},3", f"1 0 {switch},1"]
        lines = []
        for t, world in enumerate(worlds, 100):
            lines.extend([f"STATE {t} 1 1 1 1 2 2 2", f"KEYS {t} 0 0 0 0 12 13",
                          f"ACTIVE {t} 3", f"WORLD {t} 9 9 {world}"])

        async def host(folder,args,closed):
            self.assertEqual((args.players,args.capacity,args.frames),(2,3,2350))
            args.port = 1234
            await done.wait()

        async def receive():
            nonlocal current
            if not lines:
                done.set()
                raise EOFError
            line = lines.pop(0)
            current = int(line.split()[1])
            return line

        async def join(port):
            launches.append((current,port))

        peers = [Mock(slot=i, send_extended=AsyncMock(), close=AsyncMock(),
                      writer=Mock(drain=AsyncMock())) for i in (1,2)]
        peers[0].receive = AsyncMock(side_effect=EOFError)
        peers[1].receive = receive
        peers[1].send_extended.side_effect = lambda mask: commands.append((current,mask))
        with tempfile.TemporaryDirectory() as tmp, patch.object(combat.host,"session",host), \
                patch.object(combat.Client,"connect",AsyncMock(side_effect=peers)), \
                patch("qa.switch_live.observe"), patch("qa.switch_live.Pilot.commands", return_value=(1,32)):
            (Path(tmp)/"test.world.log").touch()
            await asyncio.wait_for(feedback_route(Path(tmp),Path(tmp),on_late=join), 2)
        self.assertEqual(launches,[(105,1234)])
        self.assertIn((100,32),commands)
        self.assertEqual([cmd for cmd in commands if cmd[0]>=105],[(105,0)])
        for peer in peers:
            peer.send_extended.assert_awaited_with(0)
