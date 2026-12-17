"""Exercise the WGL backbuffer, remote HUD and late joins on a private desktop.
Use --death to exercise the local countdown, F6 camera cycle and return."""
import argparse
from itertools import permutations
import os
from pathlib import Path
import re
import socket
import struct
import subprocess as sp
import sys
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
PY = [sys.executable, "-B"]
NAMES = {1: "Partner", 3: "Three", 4: "FourthPlayerXYZ"}


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def bar_runs(pixels, width, color):
    """Find solid horizontal spans in the BGRA framebuffer, excluding filtered edges."""
    at = 0
    while True:
        start = pixels.find(color * 6, at)
        if start < 0:
            break
        at = start + 24
        while pixels[at:at+4] == color:
            at += 4
        if start % 4 == 0:
            y, x = divmod(start // 4, width)
            end = x + (at-start)//4
            if end <= width:
                yield y, x, end


def bars(pixels, width):
    """Require a fill and a contiguous empty track over several scanlines.

    The driver scales the virtual HUD to the physical monitor. A few blended
    edge pixels between the two solid colors are expected on a scaled display.
    """
    empty = {}
    for y, x, end in bar_runs(pixels, width, bytes.fromhex("524336ff")):
        empty.setdefault(y, []).append((x, end))
    for color in ("5863ffff", "4acbffff", "aae559ff"):
        run = {}
        for y, x, end in bar_runs(pixels, width, bytes.fromhex(color)):
            for grey, last in empty.get(y, []):
                if 0 <= grey-end <= 8:
                    key = (x, end, grey, last)
                    prev, count = run.get(key, (-2, 0))
                    count = count+1 if prev == y-1 else 1
                    run[key] = (y, count)
                    if count == 3:
                        yield color, (end-x)/((end-x)+(last-grey))
                    break


def verify_camera(cameras, death):
    followed = []
    returned = False
    for epoch, tick, local, roster, dead, placed, mode, target in cameras:
        require(local == 2, "Camera changed local identity")
        if mode == 1:
            require(target == 2 and not dead & 2, "Invalid local camera")
            if followed:
                returned = True
        if mode == 2:
            require(death and dead == 2 and target in NAMES and
                    (roster & placed & (1 << (target-1))), "Invalid spectator target")
            require(not returned, "Returned to spectator after respawn")
            if roster == placed == 15 and (not followed or target != followed[-1]):
                followed.append(target)
    if death:
        require(returned and len(followed) >= 3 and set(followed) == set(NAMES),
                f"Missing F6 targets or local camera return {followed}, returned={returned}")
        require(all({1:3, 3:4, 4:1}[a] == b for a,b in zip(followed, followed[1:])),
                f"Unexpected F6 order {followed}")
        print("PASS spectator targets", followed, "then local camera", flush=True)


def audit(folder, death=False):
    cameras = [list(map(int, row.split()[1:])) for row in (folder / "camera").read_text().splitlines()]
    require(any(local == 2 and roster == 15 and mode == 1 for
                epoch, tick, local, roster, dead, placed, mode, target in cameras), "Missing local camera")
    verify_camera(cameras, death)
    seen, names, boxes = set(), set(), {}
    health, countdown = {}, []
    viewport = None
    for row in (folder / "hud").read_text().splitlines():
        if row.startswith("VIEWPORT "):
            _, width, height = map(int, row.split()[1:])
            viewport = (width, height)
            continue
        fields = row.split(maxsplit=9)
        frame, seat, hp, maximum, x, y, w, h = map(int, fields[1:9])
        label = fields[9]
        if seat:
            require(seat in NAMES, "Local overhead label")
            require(0 <= hp <= maximum and maximum > 0, "Invalid health bar")
            if NAMES[seat] == label:
                names.add(seat)
                color = "5863ffff" if 4*hp <= maximum else "4acbffff" if 2*hp <= maximum else "aae559ff"
                health[seat] = color, hp/maximum
        else:
            seen.add(label)
            if label.startswith("P2 RESPAWN "):
                value = int(label.split()[-1])
                if not countdown or value != countdown[-1]:
                    countdown.append(value)
        require(viewport, "Missing virtual HUD dimensions")
        width, height = viewport
        require(0 <= x < x+w <= width and 0 <= y < y+h <= height, "HUD row outside viewport")
        require((x >= width//3+2 or y >= height//5+2) and
                (x+w+2 <= 3*width//4 or y >= 27*height//100+2), "HUD overlaps a native gauge")
        used = boxes.setdefault(frame, [])
        require(all(x+w <= a or a+c <= x or y+h <= b or b+d <= y for a,b,c,d in used),
                "Overlapping HUD rows")
        used.append((x,y,w,h))
    print("HUD notices", sorted(seen), "remote seats", sorted(names), flush=True)
    require({"You joined", "Three joined", "FourthPlayerXYZ joined"} <= seen, "Missing join notice")
    require(names == set(NAMES), "Missing remote name and HP")
    require("TEAM WIPE" not in seen, "Unexpected wipe with live teammates")
    require(countdown == (list(range(10,0,-1)) if death else []),
            f"Unexpected local countdown {countdown}")
    captures = []
    for path in sorted(folder.glob("frame-*.bmp")):
        data = path.read_bytes()
        offset, = struct.unpack_from("<I", data, 10)
        width, height = struct.unpack_from("<ii", data, 18)
        pixels = data[offset:]
        require(data[:2] == b"BM" and len(pixels) == width*height*4, "Malformed framebuffer")
        # Morb_00 starts the party below maximum health. Require three
        # distinct bars, each matching a reported color and HP fraction.
        actual = list(bars(pixels,width))
        if len(actual) == 3 and any(
                all(c == expected and abs(fraction-ratio) <= .04
                    for (c,fraction), (expected,ratio) in zip(order, health.values()))
                for order in permutations(actual)):
            captures.append(path.name)
    require(captures, f"No OpenGL frame contains all three remote health bars {health}")
    print("PASS WGL backbuffer", captures, "camera samples", len(cameras), flush=True)


def idle(sock, done):
    with sock:
        sock.settimeout(.04)
        seq = 0
        deadline = 0
        while not done.is_set():
            try:
                if time.monotonic() >= deadline:
                    seq += 1
                    sock.sendall(("INPUT %d 0\n" % seq).encode())
                    deadline = time.monotonic()+.05
                if not sock.recv(65536):
                    return
            except socket.timeout:
                pass
            except OSError:
                return


def exercise(death=False):
    evidence = ROOT / "buildlogs/evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="renderer-", dir=evidence))
    print("Renderer evidence", out, flush=True)
    done = threading.Event()
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    def join(slot):
        sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        with sock.makefile("rb", buffering=0) as stream:
            require(stream.readline() == f"ID {slot}\n".encode(), "Seat unavailable")
        sock.sendall(("NAME " + NAMES[slot] + "\n").encode())
        threading.Thread(target=idle, args=(sock, done), daemon=True).start()

    with (out / "host.log").open("wb") as stream:
        host = sp.Popen(PY + ["net/host.py", "--port", "0", "--players", "2", "--capacity", "4",
                             "--level", "Morb_00", "--frames", "2700", "--stop-file", str(out/"stop")],
                        cwd=ROOT, env=dict(env, OSO_TEST_DEATH="2") if death else env,
                        stdout=stream, stderr=sp.STDOUT, creationflags=sp.CREATE_NO_WINDOW)
    try:
        until = time.monotonic()+15
        while True:
            match = re.search(r"^READY (\d+)", (out/"host.log").read_text(), re.M)
            if match:
                port = int(match[1])
                break
            require(host.poll() is None and time.monotonic()<until, "No READY")
            time.sleep(.1)
        join(1)
        keys = (ROOT/"menu/join.txt").read_text().split("# Type")[0] + "680 685 DOWN\n"
        for i, digit in enumerate(str(port)):
            t = 720+i*10
            keys += f"{t} {t+2} 0x{'1234567890'.index(digit)+2:02x}\n"
        keys += "800 805 DOWN\n850 855 ENTER\n"
        if death:
            # The gameplay load varies with disk speed. Repeat spaced F6
            # edges across the expected 600-step spectator interval.
            keys += "".join(f"{n} {n+5} 0x40\n" for n in range(1100, 2110, 105))
        (out/"keys").write_text(keys)
        (out/"profile").write_text("Local\n1\n")
        env.update(R2_REGRESS_ADVSET="1", OSO_PACE="1", OSO_FRAME_BMP=str(out/"frame"),
                   OSO_CAPTURE_AT="1000,1130,1260,1470,1600", OSO_PROFILE=str(out/"profile"),
                   OSO_MENU_TRACE=str(out/"menu"), OSO_LABEL_TRACE=str(out/"labels"),
                   OSO_DIAG="1", OSO_VIEW_LOG=str(out/"view"), OSO_GL_LOG=str(out/"gl"),
                   OSO_CAMERA_LOG=str(out/"camera"), OSO_HUD_LOG=str(out/"hud"))
        if death:
            env.update(OSO_TIMER_TRACE=str(out/"timer"),
                       OSO_CAPTURE_AT="1150,1330,1510,1720,1950,2180")
        client = sp.Popen(PY + ["runtime.py", "client", "client/build/Release/Rayman2.exe",
                               str(out/"frames"), "--gl3", "--level", "-", "--input", str(out/"keys"),
                               "--frames", "2300" if death else "1750", "--timeout", "90", "--present", "1",
                               "--ini", "LanguageChosen=0"], env=env, cwd=ROOT, creationflags=sp.CREATE_NO_WINDOW)
        try:
            until = time.monotonic()+100
            while client.poll() is None and time.monotonic()<until:
                if (out/"hud").exists() and "You joined" in (out/"hud").read_text():
                    join(3)
                    join(4)
                    break
                time.sleep(.1)
            require(client.wait(timeout=105)==0, "WGL client failed")
        finally:
            if client.poll() is None:
                sp.run(["taskkill.exe", "/PID", str(client.pid), "/T", "/F"], timeout=8, check=False)
    finally:
        (out/"stop").touch()
        done.set()
        try:
            host.wait(timeout=20)
        except sp.TimeoutExpired:
            sp.run(["taskkill.exe", "/PID", str(host.pid), "/T", "/F"], timeout=8, check=False)
            raise
    require(host.returncode==0, "Renderer host failed")
    audit(out, death)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--death", action="store_true")
    exercise(parser.parse_args().death)
