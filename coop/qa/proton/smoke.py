"""Public-release startup checks only. No account, GOG files or live network peers."""
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess as sp
import time
import traceback

root = Path(os.environ["RUNNER_TEMP"]) / "rt-proton"
out = root / "results"
proton = root / "GE-Proton11-20-x86_64/proton"
kit = root / "OpenSpace-Coop"
python = root / "python/python.exe"
client = kit / "client/build/Release"
server = kit / "patched/build/Release"
env = dict(os.environ, STEAM_COMPAT_DATA_PATH=str(root / "compat"),
           STEAM_COMPAT_CLIENT_INSTALL_PATH=str(root / "steam"), PROTON_LOG_DIR=str(root))
rows = []


def screenshot(name):
    sp.run(["import", "-window", "root", str(out / (name + ".png"))], timeout=10)


def launcher_visible(proc):
    for _ in range(55):
        if proc.poll() is not None:
            return False
        ids = sp.run(["xdotool", "search", "--onlyvisible", "--name", "^RayTogether$"],
                     capture_output=True, text=True).stdout.split()
        for wid in ids:
            lines = sp.run(["xdotool", "getwindowgeometry", "--shell", wid],
                           capture_output=True, text=True).stdout
            sizes = dict(re.findall(r"(WIDTH|HEIGHT)=(\d+)", lines))
            if int(sizes.get("WIDTH", 0)) >= 850 and int(sizes.get("HEIGHT", 0)) >= 480:
                time.sleep(3)
                again = sp.run(["xdotool", "search", "--onlyvisible", "--name", "^RayTogether$"],
                               capture_output=True, text=True).stdout.split()
                if proc.poll() is None and wid in again:
                    return True
        time.sleep(1)
    return False


def probe(name, cwd, args, marker=None, gui=False, engine=False):
    console = out / (name + ".txt")
    trace = root / "steam-0.log"
    trace.unlink(missing_ok=True)
    visible = False
    timed = False
    with console.open("wb") as stream:
        proc = sp.Popen([str(proton), "run", *map(str, args)], cwd=cwd, env=env,
                        start_new_session=True, stdout=stream, stderr=sp.STDOUT)
        try:
            if gui:
                visible = launcher_visible(proc)
            else:
                try:
                    proc.wait(timeout=18 if engine else 100)
                except sp.TimeoutExpired:
                    timed = True
            if gui or engine:
                screenshot(name)
        finally:
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGTERM)
                try:
                    proc.wait(timeout=6)
                except sp.TimeoutExpired:
                    os.killpg(proc.pid, signal.SIGKILL)
                    proc.wait()
    log = ""
    if trace.exists():
        log = trace.read_text(errors="replace")
        shutil.move(trace, out / (name + ".log"))
    text = console.read_text(errors="replace")
    print(name, "exit", proc.returncode, "timeout", timed, flush=True)
    print(text[-1300:])
    errors = [line[:280] for line in log.splitlines() if re.search(
        r"err:|unhandled exception|wineserver:|could not load|not found|Unhandled Exception|FileNotFoundException",
        line, re.I)]
    print("\n".join(errors[-10:]))
    if gui:
        return ("PASS", "Main window visible for 3 seconds") if visible else (
            "FAIL", "No stable full-size RayTogether window")
    if engine:
        loaded = any("loaddll:" in line and "rayman2.exe" in line.lower() and "native" in line
                     for line in log.splitlines())
        if not loaded or any("import_dll" in x or "importing dlls" in x.lower() for x in errors):
            return "FAIL", "Could not confirm executable and DLL loading"
        return "PARTIAL", "EXE mapped only. No GOG files. " + (
            "Stopped at timeout" if timed else f"Exit {proc.returncode}")
    if not timed and proc.returncode == 0 and marker in text:
        return "PASS", marker
    return "FAIL", "Timeout" if timed else f"Exit {proc.returncode} or missing {marker}"


def run(name, *args, **kwargs):
    print("::group::" + name, flush=True)
    try:
        status, detail = probe(name, *args, **kwargs)
    except Exception as exc:
        traceback.print_exc()
        status, detail = "FAIL", type(exc).__name__
    rows.append((name, status, detail))
    print("::endgroup::", flush=True)
    print(name, status, detail, flush=True)


sp.run(["glxinfo", "-B"], check=False)
run("control", root, ["cmd.exe", "/c", "echo PROTON_OK"], "PROTON_OK")
for kind in ("slots", "tcp", "jobs"):
    run(kind, kit, [python, "-B", "-u", "proton_test.py", kind], kind.upper() + "_OK")
run("opengl", client, [client / "wgl-test.exe"], "WGL_OK")
run("client", client, [client / "Rayman2.exe"], engine=True)
run("headless", server, [server / "Rayman2.exe"], engine=True)
run("launcher", root / "launcher", [root / "launcher/RayTogether.exe"], gui=True)

with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
    print("## Rayman 2 Online v0.5.1 and RayTogether v0.1.7", file=summary)
    print("GE-Proton11-20 on Xvfb with software rendering. No GOG data or credentials. "
          "The launcher check looks for its window. The engine checks only inspect loading. "
          "No gameplay, live lobby, multiplayer sync or saved campaign is tested.\n", file=summary)
    print("| Probe | Result | Observation |\n|---|---|---|", file=summary)
    for row in rows:
        print("| " + " | ".join(row) + " |", file=summary)
raise SystemExit(int(any(status == "FAIL" for _, status, _ in rows)))
