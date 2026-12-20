"""Exercise the actual ZIP on loopback with two hidden WGL guests and a new host."""
import json
import os
from pathlib import Path
import socket
import subprocess as sp
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PY = [sys.executable, "-B"]
NAME = "OpenSpace-Coop"


def join_keys(port):
    keys = (ROOT/"menu/join.txt").read_text().split("# Type 28772")[0]
    for index, digit in enumerate(str(port)):
        tick = 720 + 10*index
        keys += f"{tick} {tick+2} 0x{'1234567890'.index(digit)+2:02x}\n"
    return keys + "800 805 DOWN\n850 855 ENTER\n"


def check_join(menu, port):
    # Old recordings remain replayable. Require this page on new live runs.
    after = menu.partition(" OSO:JoinGame ")[2]
    if " join-title " not in after or f" OSO:Join 127.0.0.1 {port} " not in after:
        raise RuntimeError("Guest did not connect through Join Game")


def story_keys(port, idx, restart):
    keys = join_keys(port)
    # Fresh ZIP smoke checks specifically require a visible unanimous vote.
    # Begin after Join Game, allowing for different loading times on each PC.
    presses = range(1290,2800,160) if restart else range(970,2800,80)
    keys += "".join(f"{n} {n+4} ENTER\n" for n in presses)
    if not restart:
        n = 7470 if idx == 1 else 7680
        keys += f"{n} {n+35} UP\n"
    return keys


def play(kit, logs, restart, code):
    logs.mkdir()
    stop = logs/"stop"
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    jobs = []
    # Never occupy a player's default server port during the automated run.
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        port=str(sock.getsockname()[1])
    host = sp.Popen(PY+["launch.py", "server", "--story", "--ip", "127.0.0.1", "--port",port,"--stop-file", str(stop)],
                    cwd=kit, env=env, stdout=sp.PIPE, stderr=sp.STDOUT, text=True)
    try:
        start = []
        for line in host.stdout:
            print(line.strip(),flush=True)
            start.append(line)
            if line.strip()=="READY "+port:
                break
        else:
            raise RuntimeError("Host did not start")
        if restart and not any("Online campaign Jail_20 visit 2 " in r for r in start):
            raise RuntimeError("Wrong restart level")
        for idx in (1,2):
            out = logs/str(idx)
            out.mkdir()
            (out/"keys").write_text(story_keys(port, idx, restart))
            child = dict(env, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1", OSO_COMPAT=code,
                         OSO_PROFILE=str(out/"profile"), OSO_MENU_TRACE=str(out/"menu"),
                         OSO_VIEW_LOG=str(out/"view"),OSO_CAMERA_LOG=str(out/"camera.log"),
                         OSO_APPLY_LOG=str(out/"apply.log"), OSO_GL_LOG=str(out/"gl.log"),
                         OSO_HUD_LOG=str(out/"hud.log"),
                         OSO_FRAME_BMP=str(out/"shot"), OSO_CAPTURE_AT="1500" if restart else "1500,7300,7800")
            jobs.append(sp.Popen(PY+["runtime.py","client","client/build/Release/Rayman2.exe",
                           str(out/"frames"),"--gl3","--level","-","--input",str(out/"keys"),
                           "--frames","2100" if restart else "8050","--timeout","210","--present","1",
                           "--ini","LanguageChosen=0"], cwd=kit, env=child))
        codes = [job.wait(timeout=230) for job in jobs]
    finally:
        stop.touch()
        try:
            trace = host.communicate(timeout=28)[0]
        except sp.TimeoutExpired:
            host.terminate()
            trace = host.communicate(timeout=8)[0]
        print(trace,flush=True)
        (logs/"host.txt").write_text("".join(start)+trace)
        for job in jobs:
            if job.poll() is None:
                job.wait(timeout=225)
    if host.returncode or any(codes):
        raise RuntimeError((host.returncode,codes))
    for idx in ("1","2"):
        check_join((logs/idx/"menu").read_text(), port)
    saved = json.loads((kit/"coop-saves/story.json").read_text())
    if saved["level"].lower()!="jail_20" or saved["revision"]!=2:
        raise RuntimeError("Unexpected shared save")
    verify_guests(logs, restart)
    if not restart:
        print("PASS both clients displayed the current vote",verify_vote_hud(logs),flush=True)


def verify_vote_hud(logs):
    results={}
    for idx in ("1","2"):
        rows=(logs/idx/"hud.log").read_text().splitlines()
        observed=[]
        for line in rows:
            row=line.split()
            if row[:1]!=["HUD"] or row[9:10]!=["SKIP"]:
                continue
            if row[2]!="0" or min(map(int,row[7:9]))<=0 or row[-2:]!=["OF","2"]:
                raise RuntimeError("Invalid vote label")
            observed.append(" ".join(row[9:]))
        initial="SKIP ENTER TO VOTE 0 OF 2"
        done="SKIP VOTED 2 OF 2"
        if initial not in observed or done not in observed[observed.index(initial)+1:]:
            raise RuntimeError("Missing initial prompt or unanimous vote on guest "+idx)
        results[idx]=dict(prompts=observed.count(initial),confirmed=observed.count(done))
    return results


def verify_guests(logs, restart):
    seats = set()
    for idx in ("1","2"):
        out = logs/idx
        menu = (out/"menu").read_text().lower()
        print(menu[-370:],flush=True)
        if "jail_20" not in menu or ("jail_10" not in menu and not restart):
            raise RuntimeError("Missing destination")
        with (out/"frames").open() as stream:
            levels = [line.split()[3].lower() for line in stream if "mode=9 lvl=" in line]
        if levels[-100:] != ["lvl=jail_20"]*100 or (("lvl=jail_10" in levels) == restart):
            raise RuntimeError(f"Guest {idx} engine did not stay in Jail_20")
        cameras = [row.split() for row in (out/"camera.log").read_text().splitlines()]
        observed = {r[3] for r in cameras if r[4]=="3"}
        if len(observed)!=1:
            raise RuntimeError("Missing or changing seat")
        seat = next(iter(observed))
        ticks = {int(r[2]) for r in cameras if r[4]=="3" and r[3]==seat}
        if len(ticks)<200:
            raise RuntimeError("Camera has too few distinct server updates")
        if not restart:
            own = [r for r in cameras if r[4]=="3" and r[7:]==["1",seat]]
            if len(own)<50:
                raise RuntimeError("Camera did not return to the local player")
            rows = [r.split() for r in (out/"view").read_text().splitlines()]
            poses = [r for r in rows if r[0]=="VIEW" and r[2]==seat and r[4:6]==["1","1"]]
            if len(poses)<50 or any(len({r[c] for r in poses})<3 and
                                    len({r[c+1] for r in poses})<3 for c in (6,9)):
                raise RuntimeError("Missing two moving actors")
        print("Seat",seat,"Jail_20 frames",levels.count("lvl=jail_20"),"camera ticks",len(ticks),flush=True)
        seats.update(observed)
        images = sorted(out.glob("shot-*.bmp"))
        if not images or not any(len(set(p.read_bytes()[54::97])) >= 16 for p in images[-2:]):
            raise RuntimeError("Missing graphical output")
    if seats != {"1","2"}:
        raise RuntimeError("Duplicate seat")
    print("PASS two WGL clients", "restart" if restart else "opening",flush=True)


def verify_story_check(kit, logs, missing):
    """Run the actual launcher between play sessions. Nothing may be repaired yet."""
    saves = kit/"coop-saves"
    def snapshot():
        return {p.name:(p.stat().st_mtime_ns,p.read_bytes()) for p in saves.iterdir()}
    before = snapshot()
    report = sp.check_output(["cmd.exe", "/d", "/c", "Server.cmd", "--recovery-check"],
                             cwd=kit, text=True, stdin=sp.DEVNULL, timeout=30)
    if before != snapshot():
        raise RuntimeError("Read-only Story check changed saved data")
    if ("Saved Story. Jail_20, visit 2." not in report or "Private Story copy code " not in report
            or "READY " in report or ("main Story file is missing" in report) != missing):
        raise RuntimeError("Incorrect campaign recovery preview: " + report)
    (logs/("mirror.txt" if missing else "check.txt")).write_text(report)


def main():
    logs = Path(tempfile.mkdtemp(prefix="private-",dir=ROOT/"buildlogs/evidence"))
    print("Evidence",logs,flush=True)
    with tempfile.TemporaryDirectory(prefix="Coop test ") as temp:
        with zipfile.ZipFile(ROOT/"buildlogs"/(NAME+".zip")) as z:
            z.extractall(temp)
        kit = Path(temp)/NAME
        game = json.loads((ROOT/"client/local.json").read_text())["gog"]
        ready = sp.check_output(PY+["launch.py","setup","--game",game], cwd=kit, text=True)
        print(ready, flush=True)
        code, = (line.split()[-1] for line in ready.splitlines() if
                 line.startswith("Share this compatibility code with your teammate "))
        play(kit,logs/"fresh",False,code)
        if "--recover-mirror" in sys.argv:
            verify_story_check(kit, logs, False)
            # Only the just-created temporary kit is changed. Keep the
            # original JSON outside its save folder for a byte comparison.
            profile = kit/"coop-saves/story.json"
            original = kit/"pre-recovery.json"
            profile.rename(original)
            verify_story_check(kit, logs, True)
        play(kit,logs/"resume",True,code)
        if "--recover-mirror" in sys.argv:
            if profile.read_bytes()!=original.read_bytes():
                raise RuntimeError("Recovered Story differs from the original commit")
            print("PASS read-only Story checks, exact mirror recovery and graphical restart")


if __name__ == "__main__":
    main()

