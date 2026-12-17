"""Observe a fixed item using natural inputs (--route) or a placement diagnostic.

Only the placement diagnostic moves P2 to the item and schedules death at
step 120. Neither mode forces a link or release.
"""
import argparse
import math
from pathlib import Path

from net.protocol import frame_key
from .probe_lums import launch
from .profiles import require

# Actual actor records from the 69-map entry survey. These are QA targets,
# not production bindings. Only this process redirects their MainActor read.
TARGETS = {
    "Water_10": "94:boule_magique:SUN_magic_key",
    "Cask_10": "41:tonneau_boum:BNT_TonneauFuse",
    "Plum_10": "119:prune:BNT_ThePrune",
    "Cask_30": "23:tonneau_boum:BNT_TonneauFuse",
    "Vulca_10": "24:boule_magique:SUN_magic_key",
    "Bast_10": "60:interrupteur:STN_SaveSwitch",
}


def observe(folder, level):
    target = TARGETS[level].split(":")
    folder = Path(folder)
    probe = folder / "probe.log"
    placed = []
    if probe.is_file():
        for row in probe.read_text().splitlines():
            label, name, tick, uid, world, count = row.split()
            if [label, name, uid, world, count] == ["PROBE", level, target[0], "0", "0"]:
                placed.append(int(tick))
    require(len(placed) <= 1, "repeated placement")
    levels, reads = {}, 0
    for row in (folder / "interaction.log").read_text().splitlines():
        if row.startswith("LEVEL "):
            _, wire, native, name = row.split()
            if name == level:
                require(int(wire) not in levels, "repeated frame")
                levels[int(wire)] = int(native)
        elif row.startswith("READ ") and placed:
            _, tick, record, seat, count = row.split()
            if seat == "2" and int(tick) > placed[0] and record == level + ":" + TARGETS[level]:
                reads += int(count)
    require(not placed or placed[0] in levels.values(), "unknown placement tick")
    held, released, dead, seen = [], [], set(), set()
    for raw in (folder / "world.txt").read_bytes().splitlines(keepends=True):
        if not raw.startswith((b"WORLD ", b"LIFE ")):
            continue
        key = frame_key(raw)
        require(key and key not in seen, "invalid or repeated diagnostic record")
        seen.add(key)
        kind, tick = key
        if not placed or levels.get(tick, 0) <= placed[0]:
            continue
        row = raw.decode("ascii").split()
        if kind == b"LIFE":
            if int(row[2]) & 2:
                dead.add(tick)
            continue
        if row[5] != "0":
            continue
        for token in row[6:]:
            actor = token.split(",")
            if actor[:3] != target or len(actor) != 10:
                continue
            status = int(actor[9]) >> 4
            if status == 2:
                held.append(tick)
            if status == 8 and held and tick == held[-1] + 1:
                released.append(tick)
    movement = folder / "movement.log"
    keys = set()
    if movement.exists():
        for row in movement.read_text().splitlines():
            _, _, seat, _, name, _, _, active, *_ = row.split()
            if seat == "2" and name == level and int(active):
                keys.add(int(active))
    return dict(level=level, placed=bool(placed), reads=reads, keys=sorted(keys), held=len(held),
                first_held=held[:1], first_release=released[:1],
                first_death=sorted(dead)[:1], released_while_dead=bool(dead.intersection(released)))


def audit_watch(folder):
    """Match the Cask_30 opening take and throw against the native AI trace.

    Generate the isolated recording with python -B qa/coverage.py --isolated
    --levels Cask_30 --frames 460 --watch 23 --press SPACE --press-at 375.
    """
    folder = Path(folder)
    trace, = folder.glob("*.trace.ai")
    world, = folder.glob("*/world.txt")
    interactions, = folder.glob("*.interaction.log")
    calls = [r.split() for r in trace.read_text().splitlines()]
    def ticks(name):
        return [int(r[1]) for r in calls if r[0] == "Cask_30" and r[2] == "23" and r[4] == name]

    copies = ticks("eProc_SetPersoAtModulePosition")
    require(len(copies) >= 30 and copies == list(range(copies[0], copies[-1]+1)), "incomplete module copies")
    release = copies[-1]+1
    require(release in ticks("eProc_ImposeSpeed"), "missing native throw")
    levels = {}
    for row in interactions.read_text().splitlines():
        if row.startswith("LEVEL "):
            _, wire, native, name = row.split()
            if name == "Cask_30":
                require(int(wire) not in levels, "repeated wire tick")
                levels[int(wire)] = int(native)
    heroes, items = {}, {}
    for line in world.read_bytes().splitlines(keepends=True):
        if not line.startswith((b"WORLD ", b"STATE ")):
            continue
        key = frame_key(line)
        require(key, "invalid diagnostic record")
        t = levels.get(key[1])
        if t is None or t < copies[0]-1 or t > release+12:
            continue
        row = line.decode("ascii").split()
        if key[0] == b"STATE":
            require(t not in heroes and row[5] == "1", "missing second player")
            heroes[t] = tuple(map(float,row[2:5]))
            continue
        require(t not in items and row[5] == "0", "incomplete barrel snapshot")
        actor, = (a.split(",") for a in row[6:] if a.startswith("23,tonneau_boum,BNT_TonneauFuse,"))
        items[t] = (int(actor[9]) >> 4 if len(actor) == 10 else 0, tuple(map(float,actor[6:9])))
    for t in range(copies[0]-1, release+13):
        expected = 0 if t < copies[0] else 1 if t < release else 8
        require(t in heroes and t in items and items[t][0] == expected, f"wrong barrel owner at {t}")
    require(max(math.dist(heroes[t],items[t][1]) for t in copies) < 3, "held barrel detached")
    require(math.dist(heroes[release+12],items[release+12][1]) > 5, "no flight after release")
    return dict(level="Cask_30", actor=23, owner=1, held=len(copies), take=copies[0], release=release)


if __name__ == "__main__":
    from .barrel_route import ROUTE_TARGETS, observe_route, run, verify_route

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--route", choices=tuple(ROUTE_TARGETS),
                        help="Use two ordinary loopback players, no scripted placement or death")
    replay = parser.add_mutually_exclusive_group()
    replay.add_argument("--observe-route", type=Path,
                        help="With --route, summarize recorded P2 range and native events offline")
    replay.add_argument("--verify-route", type=Path,
                        help="With --route, verify an instrumented capture offline instead of launching")
    parser.add_argument("--watch-audit", type=Path, help="Audit an isolated Cask_30 --watch 23 survey without launching")
    parser.add_argument("--side", action="store_true", help="Approach instead of landing on the item")
    parser.add_argument("--press", type=int, default=0, choices=(0, 1, 2, 4, 8, 32, 64),
                        help="Pulse P2 up/down/left/right, Space or Ctrl after placement")
    parser.add_argument("levels", nargs="*")
    args = parser.parse_args()
    if args.route:
        if args.watch_audit or args.side or args.press or args.levels:
            parser.error("--route takes only the barrel level")
        if args.verify_route:
            proof = verify_route(args.verify_route,args.route,ROUTE_TARGETS[args.route].split(":"))
            print("PASS native P2 contact, carry and throw",proof)
        elif args.observe_route:
            print("OBSERVATION ONLY",observe_route(args.observe_route,args.route,ROUTE_TARGETS[args.route].split(":")))
        else:
            run(args.route,ROUTE_TARGETS[args.route])
        raise SystemExit(0)
    if args.verify_route or args.observe_route:
        parser.error("Replay requires --route LEVEL")
    if args.watch_audit:
        print("PASS native barrel hold and release",audit_watch(args.watch_audit))
        raise SystemExit(0)
    levels = args.levels or ["Water_10", "Cask_10", "Plum_10"]
    for level in levels:
        require(level in TARGETS, "choose a surveyed target")
        folder = launch([level], frames=180, item=level + ":" + TARGETS[level],
                        press=args.press, side=args.side)
        print(observe(folder, level), flush=True)
