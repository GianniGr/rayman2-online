"""Launch extracted Quick Play. Type through each test game's private Win32 window."""
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import socket
import subprocess as sp
import sys
import tempfile
import time
import zipfile

from private_build import NAME, ROOT

user = c.WinDLL("user32", use_last_error=True)
enum = c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
user.OpenDesktopW.argtypes = [w.LPCWSTR,w.DWORD,w.BOOL,w.DWORD]
user.OpenDesktopW.restype = w.HANDLE
user.CloseDesktop.argtypes = [w.HANDLE]
user.EnumDesktopWindows.argtypes = [w.HANDLE,enum,w.LPARAM]
user.GetClassNameW.argtypes = [w.HWND,w.LPWSTR,c.c_int]
user.PostMessageW.argtypes = [w.HWND,w.UINT,w.WPARAM,w.LPARAM]


def type_field(box, text, activate=None):
    # The desktop belongs solely to the hidden renderer started in this test.
    desk = user.OpenDesktopW("Rayman2Regress"+box.name,0,False,0x41)
    if not desk:
        raise c.WinError(c.get_last_error())
    windows = []
    @enum
    def find(hwnd, _):
        name = c.create_unicode_buffer(256)
        user.GetClassNameW(hwnd,name,256)
        if name.value.lower()=="rayman2":
            windows.append(hwnd)
        return True
    try:
        user.EnumDesktopWindows(desk,find,0)
        if len(windows)!=1:
            raise RuntimeError("Expected one private Rayman2 window")
        if activate is not None and not user.PostMessageW(windows[0],0x1c,int(activate),0):
            raise c.WinError(c.get_last_error())
        for char in text:
            msg, key = (0x100,0x2e) if char=="\x7f" else (0x102,ord(char))
            if not user.PostMessageW(windows[0], msg,key,1):
                raise c.WinError(c.get_last_error())
    finally:
        user.CloseDesktop(desk)


def check(kit, logs):
    game = json.loads((ROOT/"client/local.json").read_text())["gog"]
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    def cmd(*args):
        return ["cmd.exe","/d","/c",*args]
    def setup(*args, expected=0):
        run=sp.run(cmd("Setup.cmd",*args),input="\n",text=True,cwd=kit,env=env,timeout=60,
                   stdout=sp.PIPE,stderr=sp.STDOUT)
        print(run.stdout,flush=True)
        if run.returncode!=expected:
            raise RuntimeError("Unexpected compatibility check result")
        return run.stdout
    ready=setup("--game",game)
    code,=(line.split()[-1] for line in ready.splitlines() if
           line.startswith("Share this compatibility code with your teammate "))
    if "installed level data match" not in setup("--compare",code):
        raise RuntimeError("Compatibility check missed matching game data")
    other=("0" if code[0]!="0" else "1")+code[1:]
    if "builds differ" not in setup("--compare",other,expected=1):
        raise RuntimeError("Compatibility check missed a different build")
    sp.run(cmd("Play.cmd","--prepare-only"), cwd=kit,env=env,stdin=sp.DEVNULL,check=True,timeout=45)
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        port=str(sock.getsockname()[1])
    stop=logs/"stop"
    # Direct the server only to loopback. Keep the port different from the default.
    (kit/"server-ip.txt").write_text("127.0.0.1\n")
    host=sp.Popen(cmd("Server.cmd","--port",port,"--stop-file",str(stop)),cwd=kit,env=env,
                  text=True,stdin=sp.DEVNULL,stdout=sp.PIPE,stderr=sp.STDOUT)
    jobs=[]
    try:
        for line in host.stdout:
            print(line.strip(),flush=True)
            if line.strip()=="READY "+port:
                break
        else:
            raise RuntimeError("Server did not start")
        script=(ROOT/"menu/join.txt").read_text().split("# Type")[0]
        script+="820 825 DOWN\n1130 1135 DOWN\n1220 1225 ENTER\n1820 1860 UP\n"
        for index in ("1","2"):
            out=logs/index
            out.mkdir()
            (out/"keys").write_text(script)
            child=dict(env,R2_REGRESS_ADVSET="1",OSO_DEMO_WINDOW="1",OSO_PACE="1",OSO_COMPAT=code,
                       OSO_PROFILE=str(out/"profile"), OSO_MENU_TRACE=str(out/"menu"),
                       OSO_VIEW_LOG=str(out/"view"), OSO_CAMERA_LOG=str(out/"camera"),
                       OSO_FRAME_BMP=str(out/"screen"),OSO_CAPTURE_AT="495,705,1020,2100")
            p=sp.Popen([sys.executable,"-B","runtime.py","client","client/build/Release/Rayman2.exe",
                        str(out/"frames"),"--gl3","--level","-","--input",str(out/"keys"),
                        "--frames","2400","--timeout","75","--present","1","--ini","LanguageChosen=0"],
                       cwd=kit,env=child,stdout=sp.PIPE,stderr=sp.STDOUT,text=True)
            line=p.stdout.readline().strip()
            if not line.startswith("R2_RUN_BOX "):
                raise RuntimeError(line)
            box=Path(line.split(" ",1)[1])
            if box.parent!=kit or not box.name.startswith("r2run-"):
                raise RuntimeError("Unexpected client box")
            jobs.append((p,box,out))
        for row, sequence in (("Refresh1","10.9.4.77\x7f127,0.0.3\b1"),("Refresh2","9\x7f"+port)):
            for p,box,out in jobs:
                deadline=time.monotonic()+26
                # The root menu uses the same row numbers as the address form.
                while not (out/"menu").exists() or "OSO:"+row not in (
                        out/"menu").read_text().partition(" OSO:JoinGame ")[2]:
                    if p.poll() is not None or time.monotonic()>deadline:
                        raise RuntimeError("No focus "+row)
                    time.sleep(.015)
                type_field(box,sequence)
                print("Sent Windows text",out.name,row,flush=True)
        p,box,out=jobs[0]
        deadline=time.monotonic()+25
        while "Water_10 " not in (out/"menu").read_text():
            if p.poll() is not None or time.monotonic()>deadline:
                raise RuntimeError("No online session for activation check")
            time.sleep(.025)
        time.sleep(1)
        type_field(box,"",False)
        time.sleep(.35)
        type_field(box,"",True)
        print("Sent WM_ACTIVATEAPP loss and restore to first online guest",flush=True)
        for p,_,out in jobs:
            trace=p.communicate(timeout=90)[0]
            print(trace,flush=True)
            if p.returncode:
                raise RuntimeError("Renderer failed")
    finally:
        stop.touch()
        print(host.communicate(timeout=35)[0],flush=True)
        for p,_,_ in jobs:
            if p.poll() is None:
                p.wait(timeout=85)
    if host.returncode:
        raise RuntimeError("Server exited with error")
    seats=set()
    for _,_,out in jobs:
        events=(out/"menu").read_text()
        for event in ("OSO:JoinGame ", "join-title ", "edit 10.9.4.77 ", "edit 127.0.0.3 ",
                      "OSO:Join 127.0.0.1 "+port+" ","Water_10 "):
            if event not in events:
                raise RuntimeError("Missing "+event)
        rows=[l.split() for l in (out/"view").read_text().splitlines() if l.startswith("VIEW ")]
        both=[r for r in rows if r[4:6]==["1","1"]]
        if len(both)<100 or len({r[2] for r in both})!=1:
            raise RuntimeError("Expected two players on each screen")
        seats.add(both[0][2])
        print("Guest",out.name,"seat",both[0][2],"shared poses",len(both),flush=True)
    if seats!={"1","2"}:
        raise RuntimeError("Duplicate seat")
    print("PASS Windows IP and port edits, dedicated server and two graphical guests")


if __name__=="__main__":
    logs=Path(tempfile.mkdtemp(prefix="split-",dir=ROOT/"buildlogs/evidence"))
    print("Evidence",logs,flush=True)
    with tempfile.TemporaryDirectory(prefix="Split test ") as temp:
        with zipfile.ZipFile(ROOT/"buildlogs"/(NAME+".zip")) as z:
            z.extractall(temp)
        check(Path(temp)/NAME,logs)

