"""Repeat isolated native host checks with python -B -m qa.parallel_live.

Each child owns its loopback listener, temporary campaign, native process
and shutdown deadline. Build once before starting. Never rebuild mid-run.
Use --extended for the full gameplay queue, or --only to replay failed cases.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "patched/build/Release/Rayman2.exe"
# Include only scenarios with private saves, an ephemeral port and a
# bounded native shutdown. No shared caches, installers or desktop clients.
CASES = {
    "combat": ("p2_combat_live --defeat", "PASS {"),
    "checkpoint": ("checkpoint_live --fallback", "PASS single death, full wipe"),
    "boss": ("boss_lease_live --level Helic_30 --case expire --observer 2 3 4", "PASS boss lease"),
    "seats": ("sparse_live --extra-leases", "PASS sparse seats"),
    "scenes": ("sequence_live", "PASS two mid-level scenes"),
    "credits": ("skip_live --four --dismiss 90", "PASS unanimous native skip"),
    "controls": ("controls_live", "PASS controls"),
    "transfer": ("checkpoint_live --transfer", "PASS transferred and recaptured"),
}
CORE = tuple(CASES)
CASES.update({
    "hover": ("ability_live", "PASS independent airborne second presses"),
    "landing": ("ability_live --safe-return", "PASS P2 waited"),
    "falls": ("ability_live --natural-return", "PASS natural deaths"),
    "swimming": ("ability_live --swim-opening", "PASS Whale_10 opening"),
    "water-join": ("water_join_live", "PASS P4 late join during P1 water death"),
    "water-replace": ("water_join_live --replace", "PASS P1 replacement"),
    "water-resume": ("water_join_live --resume", "PASS P1 reserved return"),
    "portal": ("p2_combat_live --portal", "PASS {"),
    "guardian": ("p2_combat_live --guardian-catch-death", "PASS {"),
    "water-hazard": ("ability_live --hazard", "PASS native piranha death"),
    "boss-resume": ("boss_lease_live --level Helic_30 --case resume", "PASS boss lease"),
    "rhop": ("boss_lease_live --level Rhop_10 --case expire --observer 2 3 4", "PASS boss lease"),
    "pickup-restart": ("pickup_transfer", "PASS native host pickup transfer and restart"),
    "late-learn": ("intro_live --level Learn_10:1520 --join-ticks 1420 1460 1478", "PASS Learn_10 joins"),
    "intro-rodeo": ("intro_live --level Rodeo_10:1360", "PASS Rodeo_10 joins"),
    "intro-bast": ("intro_live --level Bast_10:530", "PASS Bast_10 joins"),
    "intro-morb": ("intro_live --level Morb_20:134", "PASS Morb_20 joins"),
    "intro-chair": ("intro_live --level Seat_11:600", "PASS Seat_11 joins"),
    "recap": ("recap_live --players 4", "PASS native recap"),
    "recap-sparse": ("recap_live --players 4 --vacate-first", "PASS native recap"),
    "recap-two": ("recap_live --players 2", "PASS native recap"),
    "recap-three": ("recap_live --players 3 --vacate-first", "PASS native recap"),
})


def execute(name, folder):
    command, receipt = CASES[name]
    log = folder / (name + ".log")
    env = {k:v for k,v in os.environ.items()
           if not k.startswith(("OSO_", "R2_REGRESS_", "R2_RUN_BOX"))}
    env["PYTHONIOENCODING"] = "utf-8"
    start = time.monotonic()
    with log.open("xb") as stream:
        result = subprocess.run([sys.executable, "-B", "-u", "-m", *("qa."+command).split()],
                                cwd=ROOT, env=env, stdin=subprocess.DEVNULL,
                                stdout=stream, stderr=subprocess.STDOUT, check=False)
    lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
    matched = any(line.startswith(receipt) for line in lines)
    evidence = []
    for line in lines:
        prefix, found, path = line.partition(str(ROOT))
        if found and prefix.lower().strip().rstrip(":").endswith("evidence"):
            evidence.append(path.lstrip("/\\"))
    return dict(passed=result.returncode==0 and matched, exit_code=result.returncode,
                receipt=matched, log=log.name, evidence=evidence,
                seconds=round(time.monotonic()-start,2))


def retry_names(path, *, matrix=False, idle=False):
    """Include unfinished cases too; do not silently skip an interrupted job."""
    data = json.loads(path.read_bytes())
    requested, results = data["requested"], data["results"]
    if not isinstance(requested, list if matrix else dict) or not isinstance(results, dict):
        raise ValueError("Wrong batch report type")
    if matrix and data.get("idle", False) is not idle:
        raise ValueError("Retry with the same --idle-trace setting")
    if not all(isinstance(name, str) and isinstance(results.get(name, {}), dict)
               for name in requested):
        raise ValueError("Malformed batch case")
    if not matrix and any(name not in CASES or CASES[name][0] != cmd for name, cmd in requested.items()):
        raise ValueError("Unknown or changed scenario in report")
    def verified(row):
        if matrix:
            return row.get("status") == ("idle_observed" if idle else "responsive")
        return row.get("passed") is True
    names = [name for name in requested if data.get("error") or not verified(results.get(name, {}))]
    if not names:
        raise ValueError("No outstanding cases")
    return names


def host_hash(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(names, jobs, folder, executable=None):
    if not names or len(set(names)) != len(names) or not 1 <= jobs <= 6:
        raise ValueError("Choose distinct checks and one to six workers")
    report = dict(passed=False, jobs=jobs, requested={n:CASES[n][0] for n in names}, results={},
                  scope="Isolated diagnostic scenarios. Not earned campaign evidence.")
    started = time.monotonic()
    if executable:
        report["host_sha256"] = host_hash(executable)
    def save():
        tmp = folder / "result.tmp"
        tmp.write_text(json.dumps(report,indent=2),encoding="utf-8")
        tmp.replace(folder / "result.json")
    save()
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        pending = {pool.submit(execute,n,folder):n for n in names}
        for task in as_completed(pending):
            name = pending[task]
            try:
                status = task.result()
            except Exception as error:
                status = dict(passed=False, error=repr(error))
            report["results"][name] = status
            save()
            print("PASS" if status["passed"] else "FAIL",name,flush=True)
    report["passed"] = all(item["passed"] for item in report["results"].values())
    report["wall_seconds"] = round(time.monotonic()-started,2)
    report["case_seconds"] = round(sum(item.get("seconds",0) for item in report["results"].values()),2)
    if executable and host_hash(executable) != report["host_sha256"]:
        report.update(passed=False, error="Host changed during the batch")
    save()
    return report["passed"]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--jobs",type=int,choices=range(1,7),default=6)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--only",choices=CASES,nargs="+")
    mode.add_argument("--extended", action="store_true", help="Include all movement, water, combat, intro and recovery cases")
    mode.add_argument("--retry-from", type=Path, help="Previous parallel-live result.json")
    args = cli.parse_args()
    if os.name != "nt":
        cli.error("Windows native host required")
    if args.only and len(args.only)!=len(set(args.only)):
        cli.error("Select each check only once")
    try:
        names = retry_names(args.retry_from) if args.retry_from else (
            args.only or (list(CASES) if args.extended else list(CORE)))
    except (OSError, KeyError, ValueError, TypeError) as exc:
        cli.error(str(exc))
    base = ROOT / "buildlogs"
    base.mkdir(exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="parallel-live-",dir=base))
    print("Parallel run",folder,flush=True)
    raise SystemExit(0 if run(names,args.jobs,folder,HOST) else 1)
