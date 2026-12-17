"""Use Host Game and Join Game in two to four hidden clients from the private ZIP.

Run python -B -m qa.menu_host_live after packaging. The only server startup
request comes from the first client's native menu. All saves are disposable.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import zipfile

if __package__:
    from .private_live import NAME, PY, ROOT, check_join, join_keys
else:
    from private_live import NAME, PY, ROOT, check_join, join_keys


def host_keys(continue_slot=False, capacity=2):
    keys, marker, _ = (ROOT/"menu/join.txt").read_text().partition("# Select Join Game")
    if not marker:
        raise RuntimeError("Missing Multiplayer input fixture")
    if capacity not in (2, 3, 4):
        raise ValueError("Invalid host capacity")
    if capacity > 2:
        steps = ["DOWN"]*5 + ["ENTER"]*(capacity-2) + ["UP"]*(5-int(continue_slot)) + ["ENTER"]
        return keys + "535 540 ENTER\n" + "".join(
            f"{595+45*i} {600+45*i} {action}\n" for i, action in enumerate(steps))
    select = "595 600 DOWN\n" if continue_slot else ""
    return keys + "535 540 ENTER\n" + select + "660 665 ENTER\n"


def launch(kit, out, env, code, port, control=None, continue_slot=False, capacity=2):
    out.mkdir()
    hosting = control is not None
    (out/"keys").write_text(host_keys(continue_slot, capacity) if hosting else join_keys(port))
    child = dict(env, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1",
                 OSO_COMPAT=code, OSO_PROFILE=str(out/"profile"), OSO_MENU_TRACE=str(out/"menu"),
                 OSO_VIEW_LOG=str(out/"view"), OSO_CAMERA_LOG=str(out/"camera"),
                 OSO_FRAME_BMP=str(out/"shot"), OSO_CAPTURE_AT="495,610,810,975,1068,1900")
    if hosting:
        child["OSO_MENU_HOST"] = str(control)
    with (out/"runtime.log").open("x") as log:
        return subprocess.Popen(PY + ["runtime.py", "client", "client/build/Release/Rayman2.exe",
            str(out/"frames"), "--gl3", "--level", "-", "--input", str(out/"keys"),
            "--frames", str(4450 if capacity > 2 else 3400) if hosting else "2150", "--timeout", "140",
            "--present", "1", "--ini", "LanguageChosen=0"],
            cwd=kit, env=child, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
            creationflags=subprocess.CREATE_NO_WINDOW)


def supervise(instance, client):
    """Keep the original process handle to verify shutdown even after close clears it."""
    server = None
    try:
        while client.poll() is None:
            instance.tick()
            if instance.process is not None:
                if server is None:
                    server = instance.process
                    print("Menu started server", server.pid, flush=True)
                elif instance.process is not server:
                    raise RuntimeError("Unexpected second server")
            if server is not None and server.poll() is not None and client.poll() is None:
                raise RuntimeError("Server exited before the host client")
            time.sleep(.04)
    finally:
        instance.close()
    if server is None or server.poll() != 0:
        raise RuntimeError("Expected one clean server shutdown on host exit")
    return server.pid


def verify(out, seat, port, continue_slot=False, capacity=2):
    level = "Water_10" if continue_slot else "Jail_10"
    menu = (out/"menu").read_text()
    if seat == 1:
        if menu.count(" OSO:Capacity ") != capacity - 2:
            raise RuntimeError("Unexpected player limit selection")
        if capacity > 2:
            labels = menu.partition(" host-start ")[0]
            for size in range(2, capacity+1):
                _, found, labels = labels.partition(f" MAX PLAYERS - {size} ")
                if not found:
                    raise RuntimeError(f"Missing visible player limit {size}")
        remaining = menu
        label = "2 CONTINUE WATER 10" if continue_slot else "1 NEW GAME"
        slot = "OSO:Slot2" if continue_slot else "OSO:Slot1"
        preview = "MAP START - 1 MAP VISITED" if continue_slot else "START A NEW CO-OP STORY"
        for event in ("OSO:HostGame", "host-title", label, preview, slot, "host-start", "host-join", "start-session"):
            _, found, remaining = remaining.partition(f" {event} ")
            if not found:
                raise RuntimeError(f"Missing native menu action {event}")
        if " OSO:JoinGame " in menu or " host-failed " in menu:
            raise RuntimeError("Unexpected fallback during Host Game")
    else:
        check_join(menu, port)
    if f" {level} " not in menu.partition(" start-session ")[2]:
        raise RuntimeError(f"P{seat} did not enter {level}")
    with (out/"frames").open() as source:
        count = sum(f" mode=9 lvl={level} " in line for line in source)
    if count < 100:
        raise RuntimeError(f"Insufficient P{seat} frames on {level}")
    poses = 0
    if continue_slot:
        with (out/"view").open() as source:
            for line in source:
                row = line.split()
                if row[:1] == ["VIEW"] and row[4:6] == ["1", "1"]:
                    if len(row) != 12 or row[2] != str(seat):
                        raise RuntimeError(f"Invalid P{seat} gameplay pose")
                    poses += 1
        if poses < 100:
            raise RuntimeError(f"Missing P{seat} shared gameplay poses")
    # Jail_10's cinematic hides the actors. Require the native scene camera
    # on both screens. Water_10 must instead track each seat's own actor.
    mask = str((1 << capacity) - 1)
    expected = [mask, "1", str(seat)] if continue_slot else ["0", "3", "0"]
    rows = (line.split() for line in (out/"camera").read_text().splitlines())
    ticks = set()
    for r in rows:
        if r[:1] == ["CAMERA"] and r[4:5] == [mask]:
            if len(r) != 9 or r[3] != str(seat) or r[6:] != expected:
                raise RuntimeError(f"Unexpected P{seat} camera on {level}")
            ticks.add(int(r[2]))
    return ticks, poses


def check(kit, work, logs, continue_slot=False, capacity=2):
    # Import the supervisor shipped in this archive, including its net package.
    sys.path.insert(0, str(kit))
    from net.menu_host import MenuHost
    from net.campaign import Campaign
    from net.host_slots import slot_path
    if Path(sys.modules["net.menu_host"].__file__).resolve() != kit/"net/menu_host.py":
        raise RuntimeError("Expected the extracted menu host")
    game = json.loads((ROOT/"client/local.json").read_text())["gog"]
    env = {k:v for k,v in os.environ.items()
           if not k.startswith(("OSO_", "R2_REGRESS_")) and k != "RAYMAN2_USER_DIR"}
    ready = subprocess.check_output(PY+["launch.py", "setup", "--game", game],
                                    cwd=kit, env=env, text=True, timeout=60)
    code, = (r.split()[-1] for r in ready.splitlines()
             if r.startswith("Share this compatibility code with your teammate "))
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    saves = kit/"coop-saves"
    slot = 2 if continue_slot else 1
    save = slot_path(saves, slot)
    if any(slot_path(saves, i).exists() for i in (1, 2, 3)):
        raise RuntimeError("Expected a fresh kit")
    if continue_slot:
        saves.mkdir(exist_ok=True)
        Campaign(save, ["Water_10"], "Water_10", dedicated=True)
        initial = save.read_bytes()
    instance = MenuHost(kit, work/"control", code, ["127.0.0.1"], port=port)
    print("Private loopback", port, "build", code.split("-")[0], flush=True)
    with ThreadPoolExecutor(max_workers=1) as pool:
        first = launch(kit, logs/"1", env, code, port, instance.folder, continue_slot, capacity)
        watch = pool.submit(supervise, instance, first)
        guests = []
        try:
            deadline = time.monotonic() + 50
            while not instance.ready:
                if watch.done():
                    watch.result()
                    raise RuntimeError("Host exited before Join Game")
                if time.monotonic() > deadline:
                    raise RuntimeError("No startup request from Host Game")
                time.sleep(.05)
            for i in range(2, capacity+1):
                guests.append(launch(kit, logs/str(i), env, code, port))
            if any(client.wait(timeout=155) for client in guests + [first]):
                raise RuntimeError("Client failed. See the private runtime logs.")
            pid = watch.result(timeout=45)
        finally:
            for job in guests + [first]:
                if job and job.poll() is None:
                    job.wait(timeout=155)
    saved = json.loads(save.read_text())
    level = "Water_10" if continue_slot else "Jail_10"
    if (saved["level"], saved["revision"]) != (level, 1):
        raise RuntimeError(f"Wrong Story in slot {slot}")
    if continue_slot and save.read_bytes() != initial:
        raise RuntimeError("Existing slot was replaced")
    if any(slot_path(saves, i).exists() for i in (1, 2, 3) if i != slot):
        raise RuntimeError("A different slot was created")
    seats = []
    poses = []
    ticks = []
    for i in range(1, capacity+1):
        out = logs/str(i)
        with (out/"camera").open() as source:
            seat = next((int(r[3]) for r in map(str.split, source)
                         if r[:1] == ["CAMERA"] and r[4:5] == [str((1<<capacity)-1)]), 0)
        if not 1 <= seat <= capacity or seat in seats or (i == 1 and seat != 1):
            raise RuntimeError(f"Bad or missing seat {seat} for client {i}")
        active, samples = verify(out, seat, port, continue_slot, capacity)
        seats.append(seat)
        ticks.append(active)
        poses.append(samples)
    common = set.intersection(*ticks)
    if len(common) < 100:
        raise RuntimeError("Too few simultaneous full-party updates")
    result = dict(build=code.split("-")[0], port=port, server_pid=pid, server_exit=0,
                  slot=slot, level=saved["level"], revision=saved["revision"],
                  camera="local" if continue_slot else "scene", shared_poses=poses,
                  host_seat=1, guest_seats=seats[1:], shared_ticks=len(common))
    (logs/"result.json").write_text(json.dumps(result, indent=2))
    print("PASS Host Game and Join Game", json.dumps(result), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=ROOT/"buildlogs"/(NAME+".zip"))
    parser.add_argument("--continue-slot", action="store_true",
                        help="Seed a private Water_10 Story in slot 2 and select Continue")
    parser.add_argument("--capacity", type=int, choices=(2,3,4), default=2)
    args = parser.parse_args()
    evidence = ROOT/"buildlogs/evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="menu-host-", dir=evidence))
    print("Evidence", logs, flush=True)
    with tempfile.TemporaryDirectory(prefix="Menu host ") as temp:
        work = Path(temp).resolve()
        with zipfile.ZipFile(args.archive) as source:
            source.extractall(work)
        try:
            check(work/NAME, work, logs, args.continue_slot, args.capacity)
        finally:
            for pattern in ("server*.log", "request*.txt", "reply*.txt"):
                for path in (work/"control").glob(pattern):
                    (logs/path.name).write_bytes(path.read_bytes())


if __name__ == "__main__":
    main()
