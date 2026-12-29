"""The host accepts only the local Radmin IP, and the two launchers stay independent."""
import asyncio
from contextlib import redirect_stdout, redirect_stderr
import hashlib
import io
import json
import os
import re
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
from types import ModuleType, SimpleNamespace
import unittest
from unittest.mock import patch

from private_kit import launch
from net import host
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import peer_check
from qa.private_build import NET, cmd, subset


class SplitLauncher(unittest.TestCase):
    def test_radmin_only_on_assigned_adapter(self):
        with patch.dict(launch.os.environ, SystemRoot="C:/Windows"), \
             patch.object(subprocess,"CREATE_NO_WINDOW",0,create=True), \
             patch.object(subprocess,"run",return_value=subprocess.CompletedProcess(
                 [],0,stdout=b"26.10.20.30\r\n9.9.9.9\r\n")) as query:
            addresses=launch.radmin_ips()
            self.assertEqual(addresses,{"26.10.20.30"})
            self.assertIn("Famatech Radmin VPN",query.call_args.args[0][-1])
            self.assertEqual(launch.private_ip("26.10.20.30",addresses),"26.10.20.30")
            for address in ("26.10.20.31","0.0.0.0","9.9.9.9","26.10.20.30:28772"):
                with self.assertRaises(ValueError):
                    launch.private_ip(address,addresses)

    def test_no_adapter_does_not_open_public_binding(self):
        with patch.dict(launch.os.environ, SystemRoot="C:/Windows"), \
             patch.object(subprocess,"CREATE_NO_WINDOW",0,create=True), \
             patch.object(subprocess,"run",side_effect=OSError):
            self.assertEqual(launch.radmin_ips(),set())
            with self.assertRaises(ValueError):
                launch.private_ip("26.10.20.30")
        for ip in ("127.0.0.1","192.168.10.8","10.3.2.1","172.30.0.4"):
            self.assertEqual(launch.private_ip(ip),ip)

    def test_launchers_have_distinct_entry_points(self):
        for action, other in (("server","play"), ("play","server")):
            script=cmd(action).decode("ascii").lower()
            self.assertEqual(script.count("launch.py "+action+" %*"),2)
            self.assertNotIn("launch.py "+other,script)
            self.assertNotIn(other+".cmd",script)

    def test_only_active_private_adapters_are_offered(self):
        data = b"127.0.0.1\n10.3.2.1\n10.3.2.1\n26.1.2.3\n100.64.2.1\n169.254.2.1\n203.0.113.8\n"
        with patch.dict(os.environ, SystemRoot="C:/Windows"), \
                patch.object(subprocess,"CREATE_NO_WINDOW",0,create=True), \
                patch.object(subprocess,"run",return_value=subprocess.CompletedProcess([],0,data)) as run:
            self.assertEqual(launch.adapter_ips(), ({"10.3.2.1","100.64.2.1"},{"26.1.2.3"}))
            query = run.call_args.args[0][-1]
            self.assertIn("OperationalStatus -eq 'Up'",query)
            self.assertIn("-notlike '26.*'",query)
        with self.assertRaises(ValueError):
            launch.private_ip("203.0.113.8",{"203.0.113.8"})
        for address in ("127.0.0.2","::1","10.0.0.01","127.0.0.1:28772","localhost"):
            with self.assertRaises(ValueError):
                launch.private_ip(address)


class PrivateLauncher(unittest.TestCase):
    """Run launch.py in an isolated synthetic kit, with no executable or adapter access."""
    @classmethod
    def setUpClass(cls):
        source = Path(peer_check.__file__).read_text()
        packaged = (source.split("ROOT =")[0] + "from net.campaign import installed_levels\n" +
                    subset(source, "SHARED =", "def native_files"))
        cls.compatibility = ModuleType("compatibility")
        exec(compile(packaged,"compatibility.py","exec"),cls.compatibility.__dict__)

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        base = Path(temp.name)
        self.root, self.game = base/"kit", base/"game"
        self.saved = self.root/"server-ip.txt"
        self.addCleanup(os.chdir, Path.cwd())
        for role in ("client","patched"):
            (self.root/role).mkdir(parents=True)
        for name in ("Rayman2.exe","ubi.ini","DLL/Snd_Cpa.ini","Data/Game.dsb"):
            path = self.game/name
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(b"fixture")
        levels = self.game/"Data/World/Levels"
        levels.mkdir(parents=True)
        for name in peer_check.SHARED:
            (levels/name).write_bytes(b"shared")
        for level in ("Jail_10","Jail_20","Water_10"):
            (levels/level).mkdir()
            for ext in peer_check.MAP_TYPES:
                (levels/level/(level+ext)).write_bytes(level.encode())
        (self.root/"example").write_bytes(b"fixture")
        (self.root/"launch.py").write_bytes(Path(launch.__file__).read_bytes())
        sums = {n:hashlib.sha256((self.root/n).read_bytes()).hexdigest() for n in ("example", "launch.py")}
        manifest = json.dumps(sums, indent=2, sort_keys=True).encode()
        (self.root/"checksums.json").write_bytes(manifest)
        self.build = hashlib.sha256(manifest).hexdigest()[:12]
        self.cfg = self.root/"client/local.json"
        self.cfg.write_text(json.dumps({"gog":str(self.game/"Rayman2.exe")}),encoding="ascii")
        self.servers = []
        self.out = io.StringIO()

    async def accept(self, options):
        self.servers.append(options)
        options.on_ready(options.port)

    def launch(self,*args,answer="",run=None,start=None):
        with patch.object(launch,"ROOT",self.root), patch.dict(os.environ), \
                patch.object(launch,"sys",SimpleNamespace(platform="win32",version_info=sys.version_info,
                                                         executable=sys.executable)), \
                patch.dict(sys.modules, compatibility=self.compatibility), \
                patch.object(sys,"argv",["launch.py",*args]), patch("builtins.input",return_value=answer), \
                patch.object(launch,"adapter_ips",return_value=({"10.2.3.4"},{"26.7.8.9"})), \
                patch.object(host,"run",run or self.accept), \
                patch.object(subprocess,"Popen",side_effect=start or AssertionError("unexpected process")), \
                redirect_stdout(self.out), redirect_stderr(self.out):
            return launch.main()

    def story_fixture(self, directory=None):
        directory = directory or self.root/"coop-saves"
        path = directory/"story.json"
        game = host.Campaign(path, ("Jail_10","Jail_20","Learn_10"),"Jail_10",dedicated=True)
        game.advance("Jail_20")
        entry = world_snapshot("Learn_10",100,player=True)
        game.advance("Learn_10",prepare=Progress.prepare_transfer(entry))
        slot = Progress.for_campaign(path,3)
        scratch = directory.parent/"scratch"
        scratch.mkdir(exist_ok=True)
        for t in (108,115):
            (scratch/"checkpoint.txt").write_bytes(f"CP1 Learn_10 {t} 1 2 3 4 5 6\n".encode())
            (scratch/"checkpoint-state.bin").write_bytes(world_snapshot(
                "Learn_10",t,cage=t==115,cage_count=int(t==115)))
            self.assertEqual(slot.save(scratch,"Learn_10"),t)
        return path, slot

    def inventory(self):
        return {p.relative_to(self.root.parent):(p.stat().st_mtime_ns,p.read_bytes())
                for p in self.root.parent.rglob("*") if p.is_file()}

    def check_story(self,*args):
        before=self.inventory()
        self.out=io.StringIO()
        with patch.object(launch,"setup",side_effect=AssertionError("setup")), \
                patch.object(launch,"select_address",side_effect=AssertionError("address")), \
                patch.object(launch,"check_game",side_effect=AssertionError("game")):
            try:
                self.assertEqual(self.launch("server","--recovery-check",*args),0)
            finally:
                self.assertEqual(self.inventory(),before)
                self.assertFalse(self.servers)
        return self.out.getvalue()

    def test_launcher_slots_are_read_only_and_refuse_stale_selection(self):
        self.assertEqual(self.launch("--launcher-v1","slots"), 0)
        self.assertEqual(json.loads(self.out.getvalue()), [{"State":"new"}]*3)
        folder = self.root/"coop-saves"
        self.assertFalse(folder.exists())
        self.story_fixture()
        before = {p.name:p.read_bytes() for p in folder.iterdir()}
        self.out = io.StringIO()
        self.launch("--launcher-v1","slots")
        story = json.loads(self.out.getvalue())[0]
        self.assertEqual((story["State"],story["Map"]), ("continue","Learn_10"))
        self.assertEqual(story["Level"], "The Woods of Light")
        args = ("--launcher-v1","server",str(self.game/"Rayman2.exe"),"10.2.3.4",
                "28772","4","1",str(self.root/"stop"))
        with self.assertRaisesRegex(ValueError, "selected story changed"):
            self.launch(*args,"new")
        self.assertEqual(before,{p.name:p.read_bytes() for p in folder.iterdir()})
        async def accept(options):
            self.servers.append(options)
        self.launch(*args,story["Identity"],run=accept)
        self.assertEqual(len(self.servers),1)
        self.assertTrue(self.servers[0].include_loopback)
        self.assertEqual(self.servers[0].campaign,folder/"story.json")

    def test_recovery_check_precedes_setup_address_and_new_save(self):
        self.cfg.unlink()
        self.saved.write_text("invalid setting")
        self.assertIn("No Story save found",self.check_story("--story"))
        self.assertFalse((self.root/"coop-saves").exists())
        for bad in (("play","--recovery-check"), ("setup","--recovery-check"),
                    ("server","--recovery-check","--game","ignored"),
                    ("server","--recovery-check","--port","28772"),
                    ("server","--recovery-check","--choose-ip"),
                    ("server","--recovery-check","--ip","127.0.0.1")):
            with self.assertRaises(SystemExit):
                self.launch(*bad)
        self.assertFalse(self.servers)

    def test_read_only_other_build_and_incomplete_copy(self):
        old = self.root.parent/"previous build"/"coop-saves"
        path, slot = self.story_fixture(old)
        local = self.root/"coop-saves"
        def code(output):
            return re.search(r"Private Story copy code ([0-9a-f]{20})",output)[1]
        previous=self.check_story(str(old))
        self.assertIn("Learn_10, visit 3",previous)
        self.assertIn("primary save at tick 115",previous)
        self.assertFalse(local.exists())
        shutil.copytree(old,local)
        (local/"story.json.host.lock").write_text("unrelated lock")
        self.assertEqual(code(previous),code(self.check_story()))
        (local/slot.path.name).unlink()
        report=self.check_story()
        self.assertNotEqual(code(previous),code(report))
        self.assertIn("earned reserve at tick 115",report)
        (local/slot.earned.name).unlink()
        self.assertIn("backup save at tick 108",self.check_story())
        (local/slot.entry.name).unlink()
        self.assertIn("verified reserve",self.check_story())
        (local/slot.entry_reserve.name).unlink()
        with self.assertRaisesRegex(ValueError,"committed World transfer"):
            self.check_story()
        with self.assertRaisesRegex(ValueError,"complete original"):
            self.launch("server","--story")
        self.assertFalse(self.saved.exists() or self.servers)
        self.assertTrue(path.exists() and slot.path.exists())

    def test_missing_profile_requires_a_confirmed_mirror(self):
        path,slot=self.story_fixture()
        path.unlink()
        self.assertIn("recover a verified copy",self.check_story())
        self.assertFalse(path.exists())
        Path(str(path)+".recovery").unlink()
        with self.assertRaisesRegex(ValueError,"missing"):
            self.check_story()
        with self.assertRaisesRegex(ValueError,"missing"):
            self.launch("server","--story")
        self.assertFalse(self.servers or self.saved.exists() or path.exists())

    def test_story_startup_is_explicit_about_entrance_and_party(self):
        path,slot=self.story_fixture()
        slot.path.unlink()
        slot.backup.unlink()
        slot.earned.unlink()
        self.assertIn("map entrance",self.check_story())
        self.launch("server","--story","--ip","127.0.0.1")
        self.assertEqual(self.servers[0].campaign,path)
        self.assertIn("2 players required, 2 seats",self.out.getvalue())
        self.assertIn("No saved position",self.out.getvalue())

    def test_completed_story_does_not_offer_resume_or_open_server(self):
        from net.test_completion import credits, dismiss
        folder = self.root/"coop-saves"
        folder.mkdir()
        path = folder/"story.json"
        route = credits(folder, path)
        self.assertTrue(dismiss(folder, route, path))
        before = self.inventory()
        self.assertIn("Story complete", self.check_story())
        with patch.object(launch, "setup", side_effect=AssertionError("setup")):
            self.assertEqual(self.launch("server", "--story"), 0)
        self.assertNotIn("Resume at", self.out.getvalue())
        self.assertNotIn("incomplete copy", self.out.getvalue())
        self.assertFalse(self.servers)
        self.assertEqual(before, self.inventory())

    def test_old_map_only_and_misplaced_folder(self):
        folder=self.root/"coop-saves"
        path=folder/"story.json"
        old=host.Campaign(path,("Jail_10","Jail_20"),"Jail_10")
        old.advance("Jail_20")
        self.assertIn("incomplete copy",self.check_story())
        (folder/"coop-saves").mkdir()
        with self.assertRaisesRegex(ValueError,"nested"):
            self.check_story()
        with self.assertRaisesRegex(ValueError,"local copy"):
            self.check_story(r"\\invalid\remote\coop-saves")

    @unittest.skipUnless(os.name=="nt","Generated Windows command")
    def test_generated_server_cmd_checks_story_without_setup_or_runtime(self):
        path,slot=self.story_fixture()
        slot.path.unlink()
        (self.root/"net").mkdir()
        (self.root/"Server.cmd").write_bytes(cmd("server"))
        shutil.copyfile(launch.__file__,self.root/"launch.py")
        for mod in NET:
            shutil.copyfile(Path(host.__file__).with_name(mod+".py"),self.root/"net"/(mod+".py"))
        self.cfg.unlink()
        before=self.inventory()
        result=subprocess.run([os.environ["COMSPEC"],"/d","/c","Server.cmd","--recovery-check"],
                              cwd=self.root,stdin=subprocess.DEVNULL,timeout=20,
                              stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,
                              creationflags=subprocess.CREATE_NO_WINDOW)
        self.assertEqual(result.returncode,0,result.stdout)
        self.assertIn("earned reserve at tick 115",result.stdout)
        self.assertNotIn("READY",result.stdout)
        self.assertNotIn("Choose the host",result.stdout)
        self.assertEqual(self.inventory(),before)

    def test_quick_play_remembers_only_after_success_and_only_once(self):
        async def open_listener(options):
            self.assertFalse(self.saved.exists())
            self.assertNotIn("Both players connect",self.out.getvalue())
            await self.accept(options)
            self.assertEqual(self.saved.read_text().strip(),"10.2.3.4")
            self.saved.write_text("127.0.0.1\n")
            options.on_ready(options.port)
            self.assertEqual(self.saved.read_text().strip(),"127.0.0.1")
        self.launch("server",answer="1",run=open_listener)
        server, = self.servers
        self.assertEqual((server.players,server.capacity,server.port,server.level),(2,2,28772,"Water_10"))
        self.assertTrue(server.persistent and server.session_status and not server.campaign)
        self.assertIn("Both players connect to 10.2.3.4 port 28772",self.out.getvalue())

    def test_standalone_party_size_keeps_the_two_player_start(self):
        for size, mode in ((3, []), (4, ["--story"])):
            self.launch("server", "--capacity", str(size), "--ip", "127.0.0.1", *mode)
            server = self.servers[-1]
            self.assertEqual((server.players, server.capacity), (2, size))
            self.assertIn(f"2 players required, {size} seats", self.out.getvalue())
        for args in (("play",), ("setup",), ("server", "--recovery-check")):
            with self.assertRaises(SystemExit):
                self.launch(*args, "--capacity", "4")

    def test_story_and_one_run_overrides_preserve_saved_local_address(self):
        self.saved.write_bytes(b"127.0.0.1\r\n")
        self.launch("server","--story","--choose-ip","--port","29000",answer="2")
        self.launch("server","--ip","192.168.10.11")
        self.launch("server")
        story, once, default = self.servers
        self.assertEqual((str(story.bind),story.level,story.port),("26.7.8.9","Jail_10",29000))
        self.assertTrue(story.story and story.campaign and story.persistent and story.capacity==2)
        self.assertEqual((str(once.bind),str(default.bind)),("192.168.10.11","127.0.0.1"))
        self.assertEqual(self.saved.read_bytes(),b"127.0.0.1\r\n")
        self.assertIn("THIS PC ONLY",self.out.getvalue())

    def test_remembered_radmin_is_checked_and_manual_selection_is_transient(self):
        self.launch("server",answer="26.7.8.9")
        before = self.saved.read_bytes()
        self.launch("server","--story")
        self.launch("server","--choose-ip",answer="1")
        self.assertEqual([str(s.bind) for s in self.servers],["26.7.8.9","26.7.8.9","10.2.3.4"])
        self.assertEqual(self.saved.read_bytes(),before)

    def test_concurrent_first_selection_is_preserved(self):
        async def open_listener(options):
            self.saved.write_text("192.168.10.11\n")
            options.on_ready(options.port)
        self.launch("server",answer="1",run=open_listener)
        self.assertEqual(self.saved.read_text(),"192.168.10.11\n")
        self.assertIn("Keeping the existing",self.out.getvalue())

    def test_existing_installation_settings_are_byte_preserved(self):
        custom = json.dumps({"gog":str(self.game/"Rayman2.exe"),"local_preferences":{"x":True}},
                            indent=4).encode()
        other = self.root/"patched/local.json"
        self.cfg.write_bytes(custom)
        other.write_bytes(custom)
        self.launch("server","--ip","127.0.0.1")
        self.assertEqual(self.cfg.read_bytes(),custom)
        self.assertEqual(other.read_bytes(),custom)
        self.assertFalse(self.saved.exists())

    def test_unsaved_manual_address_and_transient_selection(self):
        self.launch("server","--ip","10.2.3.4")
        self.launch("server","--choose-ip",answer="2")
        self.assertFalse(self.saved.exists())
        self.launch("server",answer="")
        self.assertEqual(self.saved.read_text().strip(),"127.0.0.1")

    def test_stale_saved_radmin_and_invalid_text_never_fall_back(self):
        for old in (b"26.1.2.3",b"203.0.113.7",b"127.0.0.1:3000",b"\xff",b""):
            self.saved.write_bytes(old)
            with self.assertRaisesRegex(ValueError,"choose-ip"):
                self.launch("server")
            self.assertEqual(self.saved.read_bytes(),old)
        self.assertFalse(self.servers)

    def test_address_in_use_and_unavailable_never_save_or_advertise(self):
        for code, reason in ((10048,"already in use"),(10049,"unavailable"),(10013,"denied")):
            async def fail(options):
                raise OSError(code,"simulated")
            with self.assertRaisesRegex(ValueError,reason):
                self.launch("server",answer="10.2.3.4",run=fail)
            self.assertFalse(self.saved.exists())
            self.assertNotIn("Both players connect", self.out.getvalue())

    def test_runtime_error_after_ready_is_not_disguised_as_a_bind_error(self):
        async def fail(options):
            options.on_ready(options.port)
            raise OSError(10048,"after startup")
        with self.assertRaisesRegex(OSError,"after startup"):
            self.launch("server","--ip","127.0.0.1",run=fail)

    def test_unavailable_discovery_still_allows_manual_private_ipv4(self):
        with patch.object(launch,"adapter_ips",return_value=(set(),set())), \
                patch("builtins.input",return_value="192.168.10.1"), redirect_stdout(self.out):
            self.assertEqual(launch.select_address(self.saved),("192.168.10.1",True))
        with patch.object(launch,"adapter_ips",return_value=(set(),set())), \
                patch("builtins.input",side_effect=EOFError), redirect_stdout(self.out):
            with self.assertRaisesRegex(ValueError,"No address selected"):
                launch.select_address(self.saved)
        self.assertFalse(self.saved.exists())

    def test_bad_options_rejected_before_start(self):
        for args in (("server","--port","65536"),("server","--port","0"),
                     ("server","--ip","127.0.0.1","--choose-ip"),("play","--story")):
            with self.assertRaises(SystemExit):
                self.launch(*args)
        with self.assertRaises(ValueError):
            self.launch("server",answer="9999")
        self.assertFalse(self.servers or self.saved.exists())

    def test_compare_without_rewriting_settings_or_preparing_game(self):
        data = peer_check.group(peer_check.level_files(self.root/"client"))
        before = self.cfg.read_bytes()
        code = self.build+"-"+data
        self.launch("setup","--compare",code.upper())
        self.assertIn("level data match", self.out.getvalue())
        self.assertNotIn(str(self.game),self.out.getvalue())
        for other, reason in (("000000000000-"+data,"builds differ"),
                              (self.build+"-"+"f"*24,"game data differs"),("invalid","full compatibility")):
            with self.assertRaisesRegex(ValueError,reason):
                self.launch("setup","--compare",other)
        self.assertEqual(self.cfg.read_bytes(),before)
        self.assertFalse((self.root/"patched/local.json").exists())
        self.assertFalse(self.servers or self.saved.exists())

    def test_incomplete_files_produce_actionable_errors(self):
        (self.game/"Data/World/Levels/Water_10/Water_10.sna").unlink()
        with self.assertRaisesRegex(ValueError,"Water_10"):
            self.launch("server")
        with self.assertRaisesRegex(ValueError,"installed game data"):
            self.launch("setup","--compare","x")
        (self.root/"example").unlink()
        with self.assertRaisesRegex(ValueError,"Re-extract"):
            self.launch("play")
        self.assertFalse(self.servers)

    def test_v1_waits_for_supervisor_and_propagates_exit_status(self):
        code = self.build+"-"+peer_check.group(peer_check.level_files(self.root/"client"))
        inherited = dict.fromkeys(("OSO_TEST","R2_REGRESS_TEST","QA_TEST","P1081_TEST",
                                   "RAYMAN2_USER_DIR"),"discard")
        play = ModuleType("play")
        def supervise():
            self.assertEqual(sys.argv,["play.py","--compatibility",code])
            self.assertTrue(inherited.keys().isdisjoint(os.environ))
            self.assertEqual(os.environ["PLAY_TEST_KEEP"],"keep")
            return 17

        # self.launch substitutes a platform-only sys stub. Play shares sys with launch.
        original = launch.launcher_v1
        def dispatch(*args):
            previous = sys.argv
            with patch.object(launch,"sys",sys):
                result = original(*args)
                self.assertIs(sys.argv,previous)
                return result

        with patch.dict(os.environ,inherited,PLAY_TEST_KEEP="keep"), \
                patch.dict(sys.modules,play=play), \
                patch.object(play,"main",create=True,side_effect=supervise) as call, \
                patch.object(launch,"launcher_v1",dispatch):
            self.assertEqual(self.launch("--launcher-v1","play",str(self.game)),17)
        call.assert_called_once_with()
        self.assertFalse(self.servers or self.saved.exists())

    def test_play_starts_only_the_windowless_client_supervisor(self):
        started=[]
        with patch.object(subprocess,"CREATE_NO_WINDOW",0x8000000,create=True):
            self.assertEqual(self.launch("play",start=lambda cmd,**kw:started.append((cmd,kw))),0)
        ((cmd,opts),)=started
        code = self.build+"-"+peer_check.group(peer_check.level_files(self.root/"client"))
        self.assertEqual(cmd,[sys.executable,"-B","play.py","--compatibility",code])
        self.assertEqual(opts["creationflags"],0x8000000)
        self.assertFalse(self.servers or self.saved.exists())

    def test_play_preparation_never_starts_server(self):
        with patch.object(subprocess,"call",return_value=0) as call:
            self.assertEqual(self.launch("play","--prepare-only"),0)
        code = self.build+"-"+peer_check.group(peer_check.level_files(self.root/"client"))
        call.assert_called_once_with([sys.executable,"-B","play.py","--compatibility",code,"--prepare-only"])
        self.assertFalse(self.servers or self.saved.exists())
        self.launch("server","--ip","127.0.0.1")
        self.assertEqual(self.servers[0].compatibility,code)
        (self.game/"Data/World/Levels/Water_10/Water_10.sna").write_bytes(b"changed")
        self.launch("server","--ip","127.0.0.1","--story")
        self.assertNotEqual(self.servers[1].compatibility,code)

    def test_host_calls_ready_after_listener_and_before_engine(self):
        (self.root/"runtime.py").touch()
        exe = self.root/"patched/build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.touch()
        async def simulate():
            closed = asyncio.Event()
            events = []
            args = SimpleNamespace(bind="127.0.0.1", port=29111, players=2, frames=60,
                                   compatibility=self.build+"-"+peer_check.group(peer_check.level_files(self.root/"client")),
                                   on_ready=events.append)
            async def relay(folder, port, bind, **options):
                self.assertEqual(events,[])
                self.assertEqual(options["compatibility"],args.compatibility)
                options["ready"](port)
                closed.set()
            with patch.object(host,"ROOT",self.root),patch.object(host,"serve",relay), \
                    patch.object(host,"engine_environment",side_effect=AssertionError("engine blocked")), \
                    redirect_stdout(self.out):
                await asyncio.wait_for(host.session(self.root,args,closed),2)
            self.assertEqual(events,[29111])
        asyncio.run(simulate())

