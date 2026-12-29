"""Supervise one game's optional private Story host. No shell or shared IPC."""
import ctypes
import os
from pathlib import Path
import re
import subprocess
import sys
import time

from .host_slots import select_slot, slot_rows


class ServerJob:
    """Keep the relay and its native descendants tied to this launcher."""
    def __init__(self, process):
        from ctypes import wintypes as w
        class Basic(ctypes.Structure):
            _fields_ = [("times",ctypes.c_longlong*2), ("flags",w.DWORD),
                        ("minimum",ctypes.c_size_t), ("maximum",ctypes.c_size_t),
                        ("limit",w.DWORD), ("affinity",ctypes.c_size_t),
                        ("priority",w.DWORD), ("scheduling",w.DWORD)]
        class Extended(ctypes.Structure):
            _fields_ = [("basic",Basic), ("io",ctypes.c_ulonglong*6),
                        ("memory",ctypes.c_size_t*4)]
        api = self.api = ctypes.WinDLL("kernel32",use_last_error=True)
        api.CreateJobObjectW.argtypes = [w.LPVOID,w.LPCWSTR]
        api.CreateJobObjectW.restype = w.HANDLE
        api.SetInformationJobObject.argtypes = [w.HANDLE,ctypes.c_int,w.LPVOID,w.DWORD]
        api.AssignProcessToJobObject.argtypes = [w.HANDLE,w.HANDLE]
        api.CloseHandle.argtypes = [w.HANDLE]
        self.handle = api.CreateJobObjectW(None,None)
        if not self.handle:
            raise ctypes.WinError(ctypes.get_last_error())
        settings = Extended()
        settings.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not (api.SetInformationJobObject(self.handle,9,ctypes.byref(settings),ctypes.sizeof(settings))
                and api.AssignProcessToJobObject(self.handle,int(process._handle))):
            error = ctypes.get_last_error()
            self.close()
            raise ctypes.WinError(error)

    def close(self):
        if self.handle:
            self.api.CloseHandle(self.handle)
            self.handle = None


def host_addresses(root):
    if (root/"launch.py").is_file():
        import launch
    else:
        from private_kit import launch
    lan, vpn = launch.adapter_ips()
    options = sorted(vpn)+sorted(lan)
    options = options[:15]+["127.0.0.1"]
    try:
        saved = (root/"server-ip.txt").read_text(encoding="ascii").strip()
        if saved in options:
            options.insert(0,options.pop(options.index(saved)))
    except (OSError,ValueError):
        pass
    return options


class MenuHost:
    def __init__(self, root, folder, compat, addresses, port=28772):
        self.root = Path(root).resolve()
        self.saves = self.root/"coop-saves"
        self.folder = Path(folder).resolve()
        self.folder.mkdir(parents=True,exist_ok=False)
        self.addresses = tuple(addresses[:16])
        self.compat, self.port = compat, port
        self.serial = 0
        self.ready = False
        self.process = self.job = None
        self._write("net0","\n".join(self.addresses))
        self._slots()

    def _write(self, name, value):
        tmp = self.folder/(name+".new")
        tmp.write_text(value+"\n",encoding="ascii")
        for attempt in range(5):
            try:
                tmp.replace(self.folder/(name+".txt"))
                return
            except PermissionError:
                if attempt==4:
                    raise
                time.sleep(.01)

    def _slots(self):
        for i,(label,detail) in enumerate(slot_rows(self.saves),1):
            self._write("slot"+str(i),label+"\n"+detail)

    def _start(self, slot, index, capacity):
        path = select_slot(self.saves,slot)
        self.stop_file = self.folder/f"stop{self.serial}"
        self.log = self.folder/f"server{self.serial}.log"
        cmd = [sys.executable,"-E","-s","-B","-u","-m","net.menu_server",
               "--campaign",str(path),"--ip",self.addresses[index],"--port",str(self.port),
               "--compat",self.compat,"--capacity",str(capacity),"--stop-file",str(self.stop_file)]
        env = {k:v for k,v in os.environ.items()
               if not k.startswith(("OSO_","R2_REGRESS_")) and k not in ("R2_RUN_BOX","RAYMAN2_USER_DIR")}
        with self.log.open("xb") as log:
            self.process = subprocess.Popen(cmd,cwd=self.root,env=env,stdin=subprocess.DEVNULL,
                                            stdout=log,stderr=subprocess.STDOUT,
                                            creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            self.job = ServerJob(self.process)
        except Exception:
            self.process.terminate()
            self.process.wait()
            self.process = None
            raise
        self.deadline = time.monotonic()+45
        self.ready = False

    def _stop(self):
        served, self.ready = self.ready, False
        if self.process is None:
            return
        try:
            if self.process.poll() is None:
                self.stop_file.touch()
                try:
                    # Longer than stop_engine in host.py takes at most.
                    self.process.wait(timeout=45)
                except subprocess.TimeoutExpired:
                    pass
        finally:
            self.job.close()
            self.process.wait(timeout=5)
            if served:
                keep_ends(self.log, getattr(self, "note", None), self.process.returncode)
            self.process = self.job = None

    def tick(self):
        request = self.folder/f"request{self.serial+1}.txt"
        if request.is_file():
            self.serial += 1
            self._stop()
            try:
                command = request.read_text(encoding="ascii").strip()
                match = re.fullmatch(r"([0-3]) ([0-9]{1,2}) ([234])",command)
                if not match or int(match[2])>=len(self.addresses):
                    raise ValueError("Invalid hosting choice")
                if match[1]=="0":
                    self._slots()
                    return
                self._start(int(match[1]),int(match[2]),int(match[3]))
            except ValueError:
                self._write(f"reply{self.serial}","CHECK HOST SAVE")
            except (OSError,subprocess.SubprocessError):
                self._write(f"reply{self.serial}","HOST START FAILED")
        if not self.process:
            return
        exited = self.process.poll() is not None
        if self.ready and not exited:
            return
        data = self.log.read_bytes()[-16384:]
        bound = re.search(rb"(?m)^READY ([0-9]{1,5})\r?\n",data)
        if not exited and bound:
            self._write(f"reply{self.serial}","READY "+bound[1].decode("ascii"))
            self.ready = True
        elif exited or time.monotonic()>self.deadline:
            self._stop()
            message = "HOST START FAILED" if exited else "HOST TIMED OUT"
            if b"10048" in data or b"already in use" in data:
                message = "HOST PORT IN USE"
            elif b"10049" in data:
                message = "CHECK HOST IP"
            elif b"Cannot lock " in data:
                message = "SAVE IN USE"
            self._write(f"reply{self.serial}",message)
            self._slots()

    def close(self):
        self._stop()


SERVER_SAYS = ("The engine rejected the campaign rules", "Snapshot relay stopped", "No world progress", "Engine exceeded the active session timeout",
               "The engine did not emit snapshots", "Timed out publishing seats", "Invalid engine boundary", "Checkpoint", "Wipe", "Cannot lock")


def keep_ends(log, note, code):
    """Why the hosted game ended by itself, in the player's folder. See shared/play/hostword.py."""
    if note is None:
        return
    try:
        lines = log.read_bytes()[-65536:].decode("ascii", "replace").splitlines()
        said = [x for x in lines if re.fullmatch(r"HOST ENDED [\w :.,+-]{1,200}", x)][-4:]
        if not said and code:
            last = lines[-1] if lines else ""
            said = [f"SERVER ENDED {code} " + next((x for x in SERVER_SAYS if last.startswith(x)), "other")]
        if said:
            now = int(ctypes.windll.kernel32.GetTickCount()) & 0xffffffff if os.name == "nt" else 0
            full = note.is_file() and note.stat().st_size > 32768
            with note.open("w" if full else "a", encoding="ascii") as f:
                f.writelines(f"{now} {x}\n" for x in said)
    except OSError:
        pass


def run_client(root, box, client, env, compat):
    from .server import local_server_tag
    host = MenuHost(root,box/"host-control",compat,host_addresses(root))
    env["OSO_MENU_HOST"] = str(host.folder)
    if env.get("OSO_PROFILE"):
        host.note = Path(re.sub(r"(?i)\.txt$", "", env["OSO_PROFILE"]) + "-link.txt")
    env["OSO_LOCAL_SERVER"] = local_server_tag(root,compat)
    game = subprocess.Popen([client],cwd=box,env=env)
    try:
        while game.poll() is None:
            host.tick()
            time.sleep(.05)
        return game.returncode
    finally:
        host.close()
