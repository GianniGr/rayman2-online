#!/usr/bin/env python3
"""Regression run: same input, same engine state hash per frame, in any build.

The exe must be built with the harness (RAYMAN2_REGRESS: CMake option R2_REGRESS, on by default). See Rayman2.exe/src/app/regress.c for what is pinned
and hashed.

  python tools/regress.py all EXE OUTDIR [--base BASEDIR] [--frames 900] [--levels A,B,...]
      everything, unattended: the suite into OUTDIR, the level sweep into OUTDIR/levels, then (with
      --base) the diff of OUTDIR against BASEDIR. Exit code 0 = all ran (and all identical).
      --jobs N (suite, sweep, all): N game instances at once, each in a sandbox of its own
      (build/run_par/OUTDIR_K, tools/run.py R2_RUN_BOX) on a hidden desktop of its own; a sweep batch
      stays one launch, so the results are those of the serial run. Measured on a 4-core laptop: the
      GL3 driver 162 s -> 110 s with 2 (3 gains nothing more).
  python tools/regress.py run EXE OUT [--level Morb_00] [--frames 1800] [--input SCRIPT]
                                      [--record SCRIPT] [--slot N] [--timeout 300] [--gl3 | --vk]
      run EXE in the sandbox (tools/run.py) and write the per-frame hash file OUT
  python tools/regress.py suite EXE OUTDIR [--only NAME ...] [--suite FILE] [--gl3 | --vk]
      run every scenario of tools/regress/suite.txt (level, frames, input script) into
      OUTDIR/NAME.txt
  python tools/regress.py sweep EXE OUTDIR [--levels A,B,...] [--frames 900] [--input SCRIPT]
                                           [--batch 10]
      every level of the install (Data/World/Levels), or the --levels list, FRAMES frames each
      with the same input script, chained in one launch per batch of levels (the harness's level
      list): OUTDIR/levels/LEVEL.txt per level and OUTDIR/levels/status.txt (ok / skipped: did
      not start / crash CODE / hang). A launch that crashes or hangs is resumed after that level.
  python tools/regress.py diff A B [--report FIELD ...]
      compare two hash files: first differing frame and the fields that differ there. With two
      suite folders, every scenario file of A against the same file in B, and A/levels against
      B/levels when A has a sweep (statuses first). A field only one side has (a baseline from
      before the field existed) does not gate; it is listed once.
      --report FIELD: FIELD does not gate; its first difference is reported. Use it to compare
      builds whose arithmetic differs (docs/PLAN.md Phase 2: modern build against VC5 with
      --report actor.matrix); the modern build gates against its own baseline.

Runs are headless on Windows: the game starts on a desktop of its own (CreateDesktop), so its
window and display mode changes never reach the user's screen and it needs no foreground; works for
every build (VC5 reference, retail too). --window runs it on the user's desktop.
Runs are as fast as the machine allows: the clock is virtual, and the driver's flip (which waits for
the display's refresh) is skipped (--present N: every Nth frame; harness R2_REGRESS_PRESENT).
Sound is off (sandbox Snd_Cpa.ini; --sound keeps it): it plays in real time, and at more than 60 fps
the sprite effects that follow it would differ from run to run.
--gl3: the OpenGL 3.3 renderer: the default.
--vk: the Vulkan renderer (CMake R2_GLI_VK), same mode; its device is the first discrete GPU (GLI_Device names none of them).
The display mode is part of the keys; --mode, given too, replaces it.

On Linux (python3 there; EXE is build-linux/Release/Rayman2) the sandbox is tools/run.py's (the user's cache folder).
If Xvfb is installed, every game gets an invisible X server of its own (--window: the user's display).

Exit code 0 = run complete / files identical.
"""
import argparse
import ctypes
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
GL3_KEYS = [("GLI_DllFile", "GliGL3"), ("GLI_Dll", "OpenGL3"), ("GLI_Driver", "display"),
            ("GLI_Device", "OpenGL 3.3"), ("GLI_Mode", "1 - 1920 x 1080 x 16")]
VK_KEYS = [("GLI_DllFile", "GliVK"), ("GLI_Dll", "Vulkan"), ("GLI_Driver", "display"),
           ("GLI_Device", "Vulkan"), ("GLI_Mode", "1 - 1920 x 1080 x 16")]
sys.path.insert(0, HERE)
import run  # noqa: E402

DEFAULT_INPUT = os.path.join(HERE, "regress", "morb_00.txt")
DEFAULT_PLAY = os.path.join(HERE, "regress", "play.txt")
DEFAULT_SUITE = os.path.join(HERE, "regress", "suite.txt")
LEVELS = "levels"            # the sweep's subfolder of an OUTDIR
STATUS = "status.txt"        # the sweep's per-level outcome, in LEVELS


def rc_text(rc):
    return ("exit 0" if rc == 0 else "TIMEOUT" if rc is None else "signal %d" % -rc if rc < 0
            else "exit 0x%08X" % (rc & 0xFFFFFFFF))


def launch(a, out, env_add, timeout):
    """EXE in a fresh sandbox with the harness variables env_add; the exit code, None on timeout."""
    if run.WINDOWS and not os.environ.get("R2_RUN_BOX"):    # a worker leaves its siblings running
        subprocess.run(["taskkill", "/F", "/IM", "Rayman2.exe"], capture_output=True)
        time.sleep(0.5)
    exe = run.build_sandbox(os.path.abspath(a.exe))
    if not a.sound:
        sound_off()
    for key, value in (VK_KEYS if a.vk else GL3_KEYS):
        run.set_ini(os.path.join(run.BOX, "ubi.ini"), key, value)
    for kv in a.ini:
        key, value = kv.split("=", 1)
        run.set_ini(os.path.join(run.BOX, "ubi.ini"), key, value)
    if a.mode:
        run.set_mode(os.path.join(run.BOX, "ubi.ini"), a.mode)
    if os.path.exists(out):
        os.remove(out)
    # the options and saves go through one TT.tmp in the temp folder: parallel workers sharing it read
    # each other's half-written file (fn_bLoadGameOptions sizes a stack buffer by a field of it)
    temp = os.path.join(run.BOX, "Temp")
    os.makedirs(temp, exist_ok=True)
    if a.shots:
        folder, frames = a.shots
        os.makedirs(folder, exist_ok=True)
        env_add = dict(env_add, R2_REGRESS_SHOT=os.path.abspath(folder), R2_REGRESS_SHOT_FRAMES=frames)
        a.present = 1
        run.set_ini(os.path.join(run.BOX, "ubi.ini"), "VSync", "0")
    env = dict(os.environ, R2_REGRESS_OUT=out, R2_REGRESS_PRESENT=str(a.present), TMP=temp, TEMP=temp, **env_add)
    if run.WINDOWS and not a.window:
        return launch_on_desktop(exe, run.BOX, env, timeout)
    server = None if run.WINDOWS or a.window else private_display(env)
    p = subprocess.Popen([exe], cwd=run.BOX, env=env)
    try:
        return p.wait(timeout)
    except subprocess.TimeoutExpired:
        p.kill()
        p.wait()
        return None
    finally:
        if server:
            server.terminate()
            server.wait()


def offer_screen_mode(env):
    """Xvfb 26.1 offers one display mode, 1280x1024, whatever its screen size: the game then runs in
    5:4 and places its 2D objects differently than in the reference (1920x1080). The mode of the
    screen is added where it is missing."""
    if not shutil.which("xrandr"):
        print("regress: no xrandr, the virtual screen's mode is not checked", file=sys.stderr)
        return

    def xrandr(*args):
        return subprocess.run(["xrandr", *args], env=env, capture_output=True, text=True)

    listed = xrandr().stdout
    if "1920x1080 " in listed:
        return
    output = next((x.split()[0] for x in listed.splitlines() if " connected" in x), None)
    if output is None:
        raise RuntimeError("Xvfb has no display output: %s" % listed)
    xrandr("--newmode", "1920x1080", "148.5", "1920", "2008", "2052", "2200", "1080", "1084", "1089", "1125")
    xrandr("--addmode", output, "1920x1080")
    xrandr("--output", output, "--mode", "1920x1080")
    if "1920x1080 " not in xrandr().stdout:
        raise RuntimeError("the virtual screen does not take 1920x1080")


def private_display(env):
    """Linux: an invisible X server (Xvfb) of its own for this game, set in env; None if Xvfb is not
    installed (the game then runs on the user's display). One per game: fullscreen games on one
    server take the screen mode from each other, and all but one wait forever at the start."""
    if not shutil.which("Xvfb"):
        return None
    r, w = os.pipe()
    server = subprocess.Popen(["Xvfb", "-displayfd", str(w), "-screen", "0", "1920x1080x24", "-nolisten", "tcp",
                               "-noreset"], pass_fds=(w,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(w)
    with os.fdopen(r) as f:
        number = f.readline().strip()           # written once the server accepts connections
    if not number:
        server.wait()
        raise RuntimeError("Xvfb did not start: exit %s" % server.returncode)
    env.update(DISPLAY=":" + number, SDL_VIDEODRIVER="x11")
    env.pop("WAYLAND_DISPLAY", None)
    env.pop("XAUTHORITY", None)
    offer_screen_mode(env)
    return server


def sound_off():
    """Sound_ON_OFF=OFF in the sandbox's DLL/Snd_Cpa.ini. Sound plays in real time: in a run faster
    than 60 fps, sprite effects that follow it differ from run to run (measured: two runs, plain
    sprite counts in 2 of 10 levels; every other field identical, also against a run with sound).
    DLL/ is often a junction to the install's folder: it becomes a folder of hardlinks first (as
    run.py makes it for a build with modules of its own; run.py turns it back), and only the
    sandbox's link of the file is replaced, never the install's file."""
    box = os.path.join(run.BOX, "DLL")
    if os.path.isjunction(box) or os.path.islink(box):
        target = os.path.realpath(box)
        if os.path.islink(box):
            os.remove(box)                      # Linux symlink: unlinked, as rmdir refuses it
        else:
            os.rmdir(box)                       # the link only
        run.mirror(box, target)
    ini = os.path.join(box, "Snd_Cpa.ini")
    data = open(ini, "rb").read()
    if b"Sound_ON_OFF=ON" not in data:
        return
    if os.path.realpath(os.path.dirname(ini)) != os.path.realpath(box) or os.path.islink(box):
        raise RuntimeError("sandbox DLL/ is not a folder of its own: %s" % box)
    os.remove(ini)                              # this folder's hardlink only
    with open(ini, "wb") as f:
        f.write(data.replace(b"Sound_ON_OFF=ON", b"Sound_ON_OFF=OFF"))


HIDDEN_DESKTOP = "Rayman2Regress"


def launch_on_desktop(exe, cwd, env, timeout):
    """exe on the desktop HIDDEN_DESKTOP of the user's window station (created if needed, never
    shown); the exit code, None on timeout (the process is then killed)."""
    from ctypes import wintypes as w
    k32, u32 = ctypes.WinDLL("kernel32", use_last_error=True), ctypes.WinDLL("user32", use_last_error=True)

    class STARTUPINFO(ctypes.Structure):
        _fields_ = [("cb", w.DWORD), ("lpReserved", w.LPWSTR), ("lpDesktop", w.LPWSTR), ("lpTitle", w.LPWSTR),
                    ("dwX", w.DWORD), ("dwY", w.DWORD), ("dwXSize", w.DWORD), ("dwYSize", w.DWORD),
                    ("dwXCountChars", w.DWORD), ("dwYCountChars", w.DWORD), ("dwFillAttribute", w.DWORD),
                    ("dwFlags", w.DWORD), ("wShowWindow", w.WORD), ("cbReserved2", w.WORD),
                    ("lpReserved2", ctypes.c_void_p), ("hStdInput", w.HANDLE), ("hStdOutput", w.HANDLE),
                    ("hStdError", w.HANDLE)]

    class PROCESS_INFORMATION(ctypes.Structure):
        _fields_ = [("hProcess", w.HANDLE), ("hThread", w.HANDLE), ("dwProcessId", w.DWORD), ("dwThreadId", w.DWORD)]

    u32.CreateDesktopW.restype = w.HANDLE
    u32.CreateDesktopW.argtypes = [w.LPCWSTR, w.LPCWSTR, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
    u32.CloseDesktop.argtypes = [w.HANDLE]
    k32.CreateProcessW.argtypes = [w.LPCWSTR, w.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, w.BOOL, w.DWORD,
                                   ctypes.c_void_p, w.LPCWSTR, ctypes.POINTER(STARTUPINFO),
                                   ctypes.POINTER(PROCESS_INFORMATION)]
    k32.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
    k32.GetExitCodeProcess.argtypes = [w.HANDLE, ctypes.POINTER(w.DWORD)]
    k32.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
    k32.CloseHandle.argtypes = [w.HANDLE]
    GENERIC_ALL, CREATE_UNICODE_ENVIRONMENT, WAIT_TIMEOUT = 0x10000000, 0x00000400, 0x102

    name = HIDDEN_DESKTOP + (os.path.basename(os.environ["R2_RUN_BOX"]) if os.environ.get("R2_RUN_BOX") else "")
    desk = u32.CreateDesktopW(name, None, None, 0, GENERIC_ALL, None)
    if not desk:
        raise OSError("CreateDesktop failed: %d" % ctypes.get_last_error())
    block = ctypes.create_unicode_buffer("".join("%s=%s\0" % kv for kv in env.items()) + "\0")
    si = STARTUPINFO(cb=ctypes.sizeof(STARTUPINFO), lpDesktop=name)    # a worker's desktop of its own
    pi = PROCESS_INFORMATION()
    cmd = ctypes.create_unicode_buffer('"%s"' % exe)
    try:
        if not k32.CreateProcessW(exe, cmd, None, None, False, CREATE_UNICODE_ENVIRONMENT, block, cwd,
                                  ctypes.byref(si), ctypes.byref(pi)):
            raise OSError("CreateProcess failed: %d" % ctypes.get_last_error())
        if k32.WaitForSingleObject(pi.hProcess, int(timeout * 1000)) == WAIT_TIMEOUT:
            k32.TerminateProcess(pi.hProcess, 1)
            k32.WaitForSingleObject(pi.hProcess, 10000)
            rc = None
        else:
            code = w.DWORD()
            k32.GetExitCodeProcess(pi.hProcess, ctypes.byref(code))
            rc = code.value
        k32.CloseHandle(pi.hThread)
        k32.CloseHandle(pi.hProcess)
        return rc
    finally:
        u32.CloseDesktop(desk)


def do_run(a):
    out = os.path.abspath(a.out)
    env = {"R2_REGRESS_FRAMES": str(a.frames)}
    if a.level and a.level != "-":
        env["R2_REGRESS_LEVEL"] = a.level
    if getattr(a, "slot", None):
        env["R2_REGRESS_SLOT"] = str(a.slot)
    if a.record:
        env["R2_REGRESS_RECORD"] = os.path.abspath(a.record)
        a.present = 1                      # someone plays: every frame on screen
    else:
        env["R2_REGRESS_INPUT"] = os.path.abspath(a.input)
    t0 = time.time()
    rc = launch(a, out, env, a.timeout)
    n = sum(1 for _ in open(out)) if os.path.exists(out) else 0
    print("%s: %d frames in %.0fs, %s" % (os.path.basename(out), n, time.time() - t0, rc_text(rc)))
    return 0 if rc == 0 else 1


def read_suite(path):
    """[(name, level or None, frames, input script)] from a suite file."""
    out = []
    for line in open(path):
        f = line.split("#", 1)[0].split()
        if f:
            out.append((f[0], None if f[1] == "-" else f[1], int(f[2]),
                        os.path.join(os.path.dirname(os.path.abspath(path)), f[3])))
    return out


def do_suite(a):
    os.makedirs(a.outdir, exist_ok=True)
    if a.jobs > 1:
        return run_tasks(a, suite_tasks(a))
    rc = 0
    for name, level, frames, script in read_suite(a.suite):
        if a.only and name not in a.only:
            continue
        r = argparse.Namespace(exe=a.exe, out=os.path.join(a.outdir, name + ".txt"), level=level,
                               frames=frames, input=script, record=None, timeout=a.timeout, mode=a.mode,
                               gl3=a.gl3, vk=a.vk, window=a.window, present=a.present, sound=a.sound,
                               ini=a.ini, shots=a.shots)
        rc |= do_run(r)
    return rc


# ---- level sweep ----------------------------------------------------------------------------

def install_levels():
    """The level folders of the install's Data/World/Levels, sorted."""
    root = os.path.join(run.game_dir(), "Data", "World", "Levels")
    return sorted(n for n in os.listdir(root) if os.path.isdir(os.path.join(root, n)))


def split_sweep(raw):
    """{level: (frame lines, skipped)} in request order, from a harness output with a level list."""
    out, cur = {}, None
    for line in open(raw) if os.path.exists(raw) else []:
        if line.startswith("# level "):
            cur = line[8:].strip()
            out[cur] = ([], False)
        elif line.startswith("# skipped ") and cur is not None:
            out[cur] = (out[cur][0], True)
        elif cur is not None and not line.startswith("#"):
            out[cur][0].append(line)
    return out


def do_sweep(a):
    if a.jobs > 1:
        tasks, merge = sweep_tasks(a)
        rc = run_tasks(a, tasks)
        return rc | merge()
    levels = a.levels.split(",") if a.levels else install_levels()
    folder = os.path.join(os.path.abspath(a.outdir), LEVELS)
    os.makedirs(folder, exist_ok=True)
    raw = os.path.join(folder, "_launch.log")
    env = {"R2_REGRESS_FRAMES": str(a.frames), "R2_REGRESS_INPUT": os.path.abspath(a.input)}
    status, rc_all, todo = {}, 0, list(levels)
    t_all = time.time()
    while todo:
        batch = todo[:a.batch]
        t0 = time.time()
        rc = launch(a, raw, dict(env, R2_REGRESS_LEVEL=",".join(batch)), a.level_timeout * len(batch))
        seen = split_sweep(raw)
        done = 0
        for i, level in enumerate(batch):
            if level not in seen:
                break
            lines, skipped = seen[level]
            with open(os.path.join(folder, level + ".txt"), "w", newline="") as f:
                f.writelines(lines)
            finished = i + 1 < len(batch) and batch[i + 1] in seen or rc == 0
            if skipped:
                status[level] = "skipped"
            elif finished:
                status[level] = "ok"
            else:
                status[level] = "hang" if rc is None else "crash " + rc_text(rc)
            print("  %-10s %5d frames  %s" % (level, len(lines), status[level]))
            done = i + 1
            if not finished and not skipped:
                break
        if done == 0:                      # nothing requested: the launch failed before the first level
            status[batch[0]] = "crash before the level: " + rc_text(rc)
            print("  %-10s %s" % (batch[0], status[batch[0]]))
            done = 1
        if any(not status[lv].startswith(("ok", "skipped")) for lv in batch[:done]):
            rc_all = 1
        print("batch of %d: %.0fs, %s" % (done, time.time() - t0, rc_text(rc)))
        todo = todo[done:]
    with open(os.path.join(folder, STATUS), "w", newline="") as f:
        for level in levels:
            f.write("%s %s\n" % (level, status.get(level, "not run")))
    if os.path.exists(raw):
        os.remove(raw)
    bad = [lv for lv in levels if not status.get(lv, "").startswith("ok")]
    print("sweep: %d levels in %.0fs, %d ok%s" % (len(levels), time.time() - t_all, len(levels) - len(bad),
                                                 (", not ok: " + " ".join(bad)) if bad else ""))
    return rc_all


def do_all(a):
    os.makedirs(a.outdir, exist_ok=True)
    if a.jobs > 1:
        tasks, merge = sweep_tasks(a)
        rc = run_tasks(a, tasks + suite_tasks(a))      # the long sweep batches first
        rc |= merge()
    else:
        rc = do_suite(a)
        rc |= do_sweep(a)
    if a.base:
        print("diff %s %s:" % (a.base, a.outdir))
        rc |= do_diff(argparse.Namespace(a=a.base, b=a.outdir, report=a.report, quiet=True))
    print("all: %s" % ("OK" if rc == 0 else "FAILED (see above)"))
    return rc


# ---- parallel runs (--jobs N) ----------------------------------------------------------------
# Each task is this script run as a child (suite --only NAME, or sweep of one batch of levels) in a
# sandbox of its own (tools/run.py R2_RUN_BOX), N at a time. A batch keeps its levels chained in one
# launch, as the serial sweep chains them, so the results are the same; only a crash or hang resumes
# inside its own batch instead of shifting the following batches.

def launch_argv(a):
    out = ["--timeout", str(a.timeout), "--present", str(a.present)]
    if a.mode:
        out += ["--mode", a.mode]
    out += ["--" + f for f in ("gl3", "vk", "window", "sound") if getattr(a, f)]
    for kv in a.ini:
        out += ["--ini", kv]
    if a.shots:
        out += ["--shots", os.path.abspath(a.shots[0]), a.shots[1]]
    return out


def suite_tasks(a):
    return [("suite " + name, ["suite", a.exe, a.outdir, "--suite", a.suite, "--only", name] + launch_argv(a))
            for name, _, _, _ in read_suite(a.suite) if not a.only or name in a.only]


def sweep_tasks(a):
    """([(label, argv)], merge): one task per batch into OUTDIR/levels/_jobK; merge() moves the level
    files into OUTDIR/levels, writes status.txt as the serial sweep does and returns its exit code."""
    levels = a.levels.split(",") if a.levels else install_levels()
    folder = os.path.join(os.path.abspath(a.outdir), LEVELS)
    os.makedirs(folder, exist_ok=True)
    parts = [levels[i:i + a.batch] for i in range(0, len(levels), a.batch)]
    tmp = [os.path.join(folder, "_job%d" % k) for k in range(len(parts))]
    tasks = [("sweep %s..%s" % (part[0], part[-1]),
              ["sweep", a.exe, tmp[k], "--levels", ",".join(part), "--batch", str(a.batch), "--frames", str(a.frames),
               "--input", os.path.abspath(a.input), "--level-timeout", str(a.level_timeout)] + launch_argv(a))
             for k, part in enumerate(parts)]
    t0 = time.time()

    def merge():
        status = {}
        for t in tmp:
            sub = os.path.join(t, LEVELS)
            if os.path.exists(os.path.join(sub, STATUS)):
                for line in open(os.path.join(sub, STATUS)).read().splitlines():
                    lv, st = line.split(" ", 1)
                    status[lv] = st
            for name in os.listdir(sub) if os.path.isdir(sub) else []:
                if name.endswith(".txt") and name != STATUS:
                    os.replace(os.path.join(sub, name), os.path.join(folder, name))
            shutil.rmtree(t, ignore_errors=True)
        with open(os.path.join(folder, STATUS), "w", newline="") as f:
            for level in levels:
                f.write("%s %s\n" % (level, status.get(level, "not run")))
        bad = [lv for lv in levels if not status.get(lv, "").startswith("ok")]
        print("sweep: %d levels in %.0fs, %d ok%s" % (len(levels), time.time() - t0, len(levels) - len(bad),
                                                     (", not ok: " + " ".join(bad)) if bad else ""))
        return 1 if any(not status.get(lv, "").startswith(("ok", "skipped")) for lv in levels) else 0
    return tasks, merge


def run_tasks(a, tasks):
    """Run the tasks a.jobs at a time, each child's output printed whole when it ends; 0 = all exit 0."""
    boxes = [os.path.join(run.ROOT, "build", "run_par", "%s_%d" % (os.path.basename(os.path.abspath(a.outdir)), k))
             for k in range(a.jobs)]
    os.makedirs(os.path.dirname(boxes[0]), exist_ok=True)
    free, running, rc = list(boxes), [], 0
    todo = list(tasks)
    while todo or running:
        while todo and free:
            label, argv = todo.pop(0)
            box = free.pop(0)
            log = open(box + ".log", "w+")
            p = subprocess.Popen([sys.executable, os.path.abspath(__file__)] + argv, stdout=log,
                                 stderr=subprocess.STDOUT, env=dict(os.environ, R2_RUN_BOX=box))
            running.append((label, p, box, log, time.time()))
        time.sleep(0.5)
        for item in [r for r in running if r[1].poll() is not None]:
            label, p, box, log, t0 = item
            running.remove(item)
            log.seek(0)
            print("[%s: %.0fs, exit %d]" % (label, time.time() - t0, p.returncode))
            sys.stdout.write(log.read())
            sys.stdout.flush()
            log.close()
            os.remove(box + ".log")
            rc |= 1 if p.returncode else 0
            free.append(box)
    return rc


# ---- diff -----------------------------------------------------------------------------------

def parse(line):
    parts = line.split()
    return int(parts[0]), parts[1], dict(p.split("=", 1) for p in parts[2:])


def frame_lines(path):
    return [x for x in open(path).read().splitlines() if x and not x.startswith("#")]


def diff_status(path_a, path_b):
    sa = dict(x.split(" ", 1) for x in open(path_a).read().splitlines() if x)
    sb = dict(x.split(" ", 1) for x in open(path_b).read().splitlines() if x) if os.path.exists(path_b) else {}
    changed = [(lv, sa[lv], sb.get(lv, "missing")) for lv in sa if sa[lv] != sb.get(lv, "missing")]
    for lv, x, y in changed:
        print("  status %-10s %s | %s" % (lv, x, y))
    return 1 if changed else 0


def diff_folder(dir_a, dir_b, report, quiet, counts):
    rc = 0
    for name in sorted(n for n in os.listdir(dir_a) if n.endswith(".txt") and n != STATUS):
        b = os.path.join(dir_b, name)
        if not os.path.exists(b):
            print("%s: missing in %s" % (name[:-4], dir_b))
            counts["missing"] += 1
            rc = 1
            continue
        if not quiet:
            print("%s:" % name[:-4])
        r = diff_files(os.path.join(dir_a, name), b, report, name[:-4] + ": " if quiet else None)
        counts["differ" if r else "identical"] += 1
        rc |= r
    return rc


def do_diff(a):
    if not os.path.isdir(a.a):
        return diff_files(a.a, a.b, a.report)
    quiet = getattr(a, "quiet", False)
    counts = {"identical": 0, "differ": 0, "missing": 0}
    rc = diff_folder(a.a, a.b, a.report, quiet, counts)
    la, lb = os.path.join(a.a, LEVELS), os.path.join(a.b, LEVELS)
    if os.path.isdir(la):
        print("%s:" % LEVELS)
        if os.path.exists(os.path.join(la, STATUS)):
            rc |= diff_status(os.path.join(la, STATUS), os.path.join(lb, STATUS))
        if os.path.isdir(lb):
            rc |= diff_folder(la, lb, a.report, True, counts)
        else:
            print("  missing in %s" % a.b)
            rc = 1
    print("summary: %(identical)d identical, %(differ)d differ, %(missing)d missing" % counts)
    return rc


def diff_files(path_a, path_b, report, prefix=None):
    """prefix: one line per file, starting with it (sweeps); None: the file's name was printed."""
    say = (lambda s: print(prefix + s)) if prefix is not None else print
    la, lb = frame_lines(path_a), frame_lines(path_b)
    reported = {}                                   # field -> first frame where it differs
    one_side = set()                                # fields only one file has: not compared
    rc = 0
    for x, y in zip(la, lb):
        if x == y:
            continue
        fa, ha, da = parse(x)
        fb, hb, db = parse(y)
        one_side.update(k for k in da if k not in db)
        one_side.update(k for k in db if k not in da)
        keys = [k for k in da if k in db and da[k] != db[k]]
        for k in keys:
            if k in report and k not in reported:
                reported[k] = (fa, da.get(k), db.get(k))
        gating = [k for k in keys if k not in report]
        if gating:
            say("first difference at frame %d (mode %s, level %s)" % (fa, da.get("mode"), da.get("lvl")))
            for k in gating:
                print("  %-14s %s | %s" % (k, da.get(k), db.get(k)))
            rc = 1
            break
    else:
        if len(la) != len(lb):
            say("identical for %d frames, then lengths differ: %d | %d" % (min(len(la), len(lb)), len(la), len(lb)))
            rc = 1
        elif report:
            say("identical: %d frames (except reported fields)" % len(la))
        else:
            say("identical: %d frames" % len(la))
    if one_side and prefix is None:
        print("  not compared (only one side has them): %s" % " ".join(sorted(one_side)))
    for k in report:
        if k in reported:
            print("  reported: %-14s first difference at frame %d (%s | %s)" % ((k,) + reported[k]))
        elif rc == 0 and prefix is None:
            print("  reported: %-14s identical" % k)
    return rc


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)

    def launch_args(p, timeout):
        p.add_argument("--timeout", type=float, default=timeout)
        p.add_argument("--mode", help="display mode WxH (default: the install's ubi.ini, 1920x1080)")
        p.add_argument("--gl3", action="store_true", help="the OpenGL 3.3 renderer (default)")
        p.add_argument("--vk", action="store_true", help="the Vulkan renderer (R2_GLI_VK builds)")
        p.add_argument("--window", action="store_true", help="run on the user's desktop (runs are headless by default)")
        p.add_argument("--sound", action="store_true",
                       help="keep sound on (off by default: it plays in real time, see sound_off)")
        p.add_argument("--ini", action="append", default=[], metavar="KEY=VALUE",
                       help="set a key in the sandbox's ubi.ini (repeatable), e.g. a Port Options setting")
        p.add_argument("--shots", nargs=2, metavar=("DIR", "FRAMES"),
                       help="the pictures of these frames of every level (60,300-310) as DIR/LEVEL_FRAME.bmp; "
                            "compare two folders with tools/shotdiff.py")
        p.add_argument("--jobs", type=int, default=1, metavar="N",
                       help="suite/sweep/all: N game instances at once, each in a sandbox of its own (default 1)")
        p.add_argument("--present", type=int, default=0, metavar="N",
                       help="present every Nth frame (default 0: never; the flip waits for the display's refresh, "
                            "so 1 holds the run to ~60 fps). The hashes do not depend on it")

    def sweep_args(p):
        p.add_argument("--levels", help="comma-separated level names (default: every level of the install)")
        p.add_argument("--frames", type=int, default=900, help="frames per level (default 900: 15 s)")
        p.add_argument("--input", default=DEFAULT_PLAY, help="input script, the same in every level")
        p.add_argument("--batch", type=int, default=10, help="levels per launch")
        p.add_argument("--level-timeout", type=float, default=120, help="seconds per level before a launch counts as hung")

    r = sub.add_parser("run")
    r.add_argument("exe")
    r.add_argument("out")
    r.add_argument("--level", default="Morb_00", help='"-": none, the input script starts in the menu')
    r.add_argument("--frames", type=int, default=1800)
    r.add_argument("--input", default=DEFAULT_INPUT)
    r.add_argument("--record")
    r.add_argument("--slot", type=int, help="load the save folder SlotN before the level")
    launch_args(r, 300)
    u = sub.add_parser("suite")
    u.add_argument("exe")
    u.add_argument("outdir")
    u.add_argument("--suite", default=DEFAULT_SUITE)
    u.add_argument("--only", action="append", default=[], metavar="NAME", help="scenario to run (repeatable)")
    launch_args(u, 300)
    w = sub.add_parser("sweep")
    w.add_argument("exe")
    w.add_argument("outdir")
    sweep_args(w)
    launch_args(w, 300)
    al = sub.add_parser("all")
    al.add_argument("exe")
    al.add_argument("outdir")
    al.add_argument("--base", help="folder of an earlier 'all' (or suite) run to diff against")
    al.add_argument("--suite", default=DEFAULT_SUITE)
    al.add_argument("--report", action="append", default=[], metavar="FIELD")
    sweep_args(al)
    launch_args(al, 300)
    d = sub.add_parser("diff")
    d.add_argument("a")
    d.add_argument("b")
    d.add_argument("--report", action="append", default=[], metavar="FIELD",
                   help="field reported at its first difference, not gating (repeatable)")
    a = ap.parse_args()
    if a.cmd == "all":
        a.only = []
    return {"run": do_run, "suite": do_suite, "sweep": do_sweep, "all": do_all, "diff": do_diff}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
