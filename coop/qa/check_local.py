"""Run project checks locally, capturing results without opening game windows."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import traceback

ROOT = Path(__file__).resolve().parents[1]
PY = [sys.executable, "-B"]
os.chdir(ROOT)
sys.path.insert(0, str(ROOT))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true", help="Refresh and rebuild the disposable host and client")
    live = parser.add_mutually_exclusive_group()
    live.add_argument("--live", action="store_true", help="Use hidden native clients with temporary profiles and saves")
    live.add_argument("--entry-live", action="store_true",
                      help="Focus live tests on map opening, handoff and exit. Keep full-suite evidence separate.")
    args = parser.parse_args()
    prefix = "entry" if args.entry_live else "coop"
    out = ROOT / "buildlogs" / (prefix + "-check.txt")
    detail_prefix = "entry-check-" if args.entry_live else "check-"
    out.parent.mkdir(exist_ok=True)
    failed = []
    stages = []
    with out.open("w", encoding="utf-8") as log:
        def note(value):
            print(value, file=log, flush=True)
            print(value, flush=True)

        def run(label, command, timeout=180, tail=None):
            step = dict(name=label, passed=False)
            stages.append(step)
            note("\n--- " + label + " ---")
            try:
                result = subprocess.run(command, cwd=ROOT, stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, timeout=timeout)
                output = result.stdout.decode("utf-8", errors="replace")
                if result.returncode and tail:
                    for path in tail:
                        if path.is_file():
                            raw = path.read_bytes()
                            output += "\n" + raw.decode("utf-16" if raw.startswith(b"\xff\xfe")
                                                         else "utf-8", errors="replace")[-4500:]
                if output.strip():
                    # Preserve compiler output locally while keeping the main log readable.
                    detail = out.parent / (detail_prefix + label.lower().replace(" ", "-").replace(",", "") + ".txt")
                    detail.write_text(output,encoding="utf-8")
                    step["log"] = detail.name
                    if result.returncode:
                        note(output.strip()[-11500:])
                    else:
                        lines=[line for line in output.splitlines() if not any(t in line for t in
                               ("warning C4996", "Installed OSO ", "Installed native Multiplayer", "R2_RUN_BOX "))]
                        note("\n".join(lines)[-4500:])
                if result.returncode:
                    raise RuntimeError("exit " + str(result.returncode))
            except Exception as exc:
                if isinstance(exc, subprocess.TimeoutExpired) and exc.output:
                    note(exc.output.decode("utf-8", errors="replace")[-4500:])
                step["error"] = str(exc)
                note("FAILED " + label + " " + str(exc))
                failed.append(label)
                return False
            note("PASS " + label)
            step["passed"] = True
            return True

        try:
            note("Co-op checks with Python " + sys.version.split()[0])
            ps = shutil.which("pwsh") or shutil.which("powershell")
            setup = Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / (
                "Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat")
            if not shutil.which("cl") and setup.is_file():
                cmd = 'call "' + str(setup) + '" >nul && set'
                env = subprocess.run(cmd, shell=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                     timeout=45, text=True, errors="replace")
                if env.returncode == 0:
                    for line in env.stdout.splitlines():
                        name, sep, value = line.partition("=")
                        if sep and name:
                            os.environ[name] = value
            for tool in ("pwsh", "node", "cl", "clang", "gcc"):
                note(tool + (" found" if shutil.which(tool) else " unavailable"))
            from qa import verify_waves as suite
            run("Source inventory", PY + ["-c", "from qa.verify_waves import sources; print(len(list(sources())), 'sources')"])
            # Includes full campaign journal replays. Preserve the active test
            # name on timeout so a slow replay is distinguishable from a hang.
            run("Python and loopback tests", PY + ["-m", "unittest", "-v", *suite.MODULES], 1800)
            run("Presentation tests", ["node", "qa/test_presentation.js"])
            run("Native fixtures", PY + ["-c",
                 "from pathlib import Path\nimport tempfile\nfrom qa.verify_waves import native_checks\n"
                 "with tempfile.TemporaryDirectory() as d:\n    raise SystemExit(0 if native_checks(Path(d)) else 2)"], 300)
            if os.name == "nt" and shutil.which("cl"):
                run("Virtual gamepad inputs", PY + ["wgl/pad_sdk.py"])
                run("Installed script fixtures", PY + ["-m", "qa.retail_fixtures"])
                run("Native client join compatibility and feedback", PY + ["-m", "qa.guest_loopback"], 100)
                run("Native client loopback and recovery", PY + ["-m", "qa.guest_loopback", "--unstable"], 100)
            ready = run("Host and client installer check", PY + ["refresh.py", "--check-only", "patched", "client"])
            if args.build and ready:
                if not ps:
                    raise RuntimeError("PowerShell unavailable")
                if not all((ROOT / x / "CMakeLists.txt").is_file() for x in ("patched", "client")):
                    raise RuntimeError("Existing disposable builds required")
                if run("Refresh disposable copies", PY + ["refresh.py", "patched", "client"]):
                    for name in ("patched", "client"):
                        if name == "client" and not run("WGL client installer", PY + ["wgl/install.py", "client"]):
                            continue
                        logs = [out.parent / (name + "-" + kind + ".log") for kind in ("config", "build")]
                        run(name + " build", [ps, "-NoProfile", "-File", str(ROOT / "build.ps1"),
                                              "-Source", name], 1200, logs)
                    if not {"patched build", "WGL client installer", "client build"}.intersection(failed):
                        run("Host and guest shared files", PY + ["qa/peer_check.py", "local"])
            elif args.build:
                note("Build skipped because the installer check failed.")
            if args.live or args.entry_live:
                if args.build and (not ready or "Refresh disposable copies" in failed or "patched build" in failed):
                    note("Hidden tests skipped because there was no new host build.")
                else:
                    if not args.entry_live:
                        run("Hidden menu and map restart", PY + ["menu/test_menu.py", "patched", "--campaign"], 100)
                        run("Two native clients and fresh host resume", PY + ["qa/campaign_live.py"], 310)
                    run("Four native clients, input acknowledgements and map transfer", PY + ["qa/campaign_live.py", "--four", "--sample-controls"], 170)
                    if not args.entry_live:
                        run("Four native guests deliver every one-step jump", PY + ["qa/campaign_live.py",
                            "--four", "--sample-taps", "--require-delivery"], 170)
                        run("Server and client enemy positions", PY + ["qa/campaign_live.py", "--enemy"], 170)
                        run("P2 defeats a spider and earns one kill credit", PY + ["qa/p2_combat_live.py", "--defeat"], 190)
                        run("Guardian pursues P2 and the catch kills only P2", PY + ["qa/p2_combat_live.py", "--guardian-catch-death"], 140)
                        run("Second player triggers a native portal exit", PY + ["qa/p2_combat_live.py", "--portal"], 200)
                        run("P2 switch activation and two native guest readbacks", PY + ["qa/switch_guests.py"], 180)
                        run("P2 switch after fresh host and wipe", PY + ["qa/switch_reload.py"], 200)
                        run("Moving platform translation and rotation", PY + ["qa/campaign_live.py", "--platform"], 170)
                        run("Fixed barrel carry and release", PY + ["qa/campaign_live.py", "--barrel"], 180)
                        run("Join loss before first frame", PY + ["qa/rejoin_live.py", "--startup", "--impairment"], 175)
                        run("Native client connection loss and recovery", PY + ["qa/rejoin_live.py"], 155)
                        run("Two guests steer under network jitter", PY + ["qa/rejoin_live.py", "--jitter-controls"], 195)
                        run("Rejoin across campaign transfer", PY + ["qa/rejoin_live.py", "--transfer", "--samples"], 175)
                        run("Single death, party wipe and host checkpoint recovery", PY + ["qa/checkpoint_live.py", "--fallback"], 225)
                        run("Opening restore after party expansion", PY + ["-m", "qa.wgl_checkpoint", "--record",
                            "--players", "2", "--restore-players", "4"], 320)
                        run("Opening restore after tutorial landing", PY + ["-m", "qa.wgl_checkpoint", "--record",
                            "--level", "Learn_10"], 360)
                        run("Independent controls and pause", PY + ["qa/controls_live.py"], 160)
                        run("Independent jumps and hover", PY + ["qa/ability_live.py"], 160)
                        run("Respawn after a safe landing", PY + ["qa/ability_live.py", "--safe-return"], 160)
                        run("Natural falls and independent returns", PY + ["qa/ability_live.py", "--natural-return"], 200)
                        run("Swimming after map opening", PY + ["qa/ability_live.py", "--swim-opening"], 200)
                        run("Water hazard catches three players and spares the dry seat", PY + ["qa/ability_live.py", "--hazard"], 165)
                        run("P4 joins while P1 is caught in the water", PY + ["qa/water_join_live.py"], 135)
                        run("P1 leaves while spectating and a replacement takes control", PY + ["qa/water_join_live.py", "--replace"], 135)
                        run("P1 resumes the original spectator timer", PY + ["qa/water_join_live.py", "--resume"], 135)
                        run("Moving rider death and return", PY + ["qa/ability_live.py", "--contact", "Plum_10", "--detach"], 140)
                    run("Sparse seats, intro control and scaling", PY + ["qa/sparse_live.py"] +
                        ([] if args.entry_live else ["--extra-leases"]), 180)
                    run("Four independent seats after three map openings", PY + ["qa/intro_live.py"], 480)
                    if args.entry_live:
                        run("Intermediate opening states", PY + ["qa/intro_live.py", "--level", "Bast_10:530",
                                                               "--level", "Morb_20:134"], 360)
                        run("Join just before control returns", PY + ["qa/intro_live.py", "--level", "Learn_10:1520",
                                                                   "--join-ticks", "1420", "1460", "1478"], 240)
                    run("Repeated scenes, late arrivals and control return", PY + ["qa/sequence_live.py"], 180)
                    run("Unanimous skip and native credits transition", PY + ["qa/skip_live.py", "--four", "--dismiss", "90"], 180)
                    if not args.entry_live:
                        run("Late spectator and guardian targeting with test lock", PY + ["qa/campaign_live.py", "--late-boss"], 180)
                        run("Host pickup and script fields on two guests", PY + ["qa/campaign_live.py", "--pickup"], 180)
                        run("Shared credit after returning to a map", PY + ["qa/sync_live.py", "revisit"], 180)
                        run("Registered array on native wipe", PY + ["qa/sync_live.py", "checkpoint"], 180)
                        run("Recovery from collectible ledger alone", PY + ["qa/sync_live.py", "ledger"], 180)
                        run("Registered fields across exit and restart", PY + ["qa/pickup_transfer.py"], 240)
                        if args.build and not {"WGL client installer", "client build"}.intersection(failed):
                            run("OpenGL spectator switch and respawn", PY + ["qa/renderer_live.py", "--death"], 220)
                        run("Boss reconnect and eight-second expiry with test lock", PY + ["qa/boss_lease_live.py"], 260)
                        for level in ("Helic_30","Rhop_10"):
                            run(level + " three spectators restore and reenter combat", PY + ["qa/boss_lease_live.py",
                                "--level",level,"--case","expire","--observer","2","3","4"], 345)
                        run("Native Lum awards and world counters", PY + ["-m", "world.probe_lums"], 180)
                        run("Second Lum model and cumulative credit", PY + ["-m", "world.probe_lums", "--basic"], 180)
                        run("Campaign map entry survey", PY + ["qa/coverage.py"], 560)
        except Exception:
            failed.append("launcher")
            note(traceback.format_exc())
        builds = {}
        for name in ("patched","client"):
            path = ROOT / name / "build" / "Release" / "Rayman2.exe"
            if path.is_file():
                builds[name] = hashlib.sha256(path.read_bytes()).hexdigest()
        renderer = ROOT / "client/build/Release/DLL/GliGL3vf.dll"
        mapper = ROOT / "client/build/Release/map_pad.exe"
        if args.build and not mapper.is_file():
            failed.append("Controller mapper missing")
        summary = dict(passed=not failed, build=args.build, live=args.live or args.entry_live,
                       mapper_sha256=hashlib.sha256(mapper.read_bytes()).hexdigest() if mapper.is_file() else None,
                       renderer_sha256=hashlib.sha256(renderer.read_bytes()).hexdigest() if renderer.is_file() else None,
                       scope=prefix,
                       failed=failed, stages=stages, executable_sha256=builds)
        (out.parent/(prefix+"-result.json")).write_text(json.dumps(summary,indent=2),encoding="utf-8")
        note("\nRESULT " + ("failed or incomplete: " + ", ".join(failed) if failed else "passed"))
        note("Log saved in buildlogs/" + out.name)
    return int(bool(failed))


if __name__ == "__main__":
    sys.exit(main())
