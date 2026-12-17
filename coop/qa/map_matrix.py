"""Four loopback peers on independent native map starts (Windows).

python -B -m qa.map_matrix --all
python -B -m qa.map_matrix --levels Morb_00 Water_10 --ticks 522 --jobs 2
python -B -m qa.map_matrix --levels Jail_10 End_10 Staff_10 --idle-trace --ticks 600

Each seat drives alone; a separate window checks all four distinct masks.
Responsive requires solo motion and distinct echoes after each release.
Simultaneous displacement is a separate measurement, not inferred from echoes.
Only a responsive result proves this short input smoke. No campaign route,
completion, checkpoint recovery or graphical client coverage is implied.
"""
import argparse
import asyncio
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import traceback

from net.campaign import installed_levels
from net.client import Client
from net.protocol import frame_key
from qa.controls_live import DIRECTIONS, IDLE, ROOT, decode, motion
from qa.parallel_live import HOST, host_hash, retry_names


SUBSCRIBE = b"ROSTER\nGENERATIONS\nACTIVE\nSCENES\nGATES\nEXTRA\nKEYS\nDETAILS\n"
REQUIRED = {"ACTIVE", "SCENE", "EGATE", "LIFE", "EXTRA", "KEYS", "STATE", "WORLD"}
SCOPE = ("Four-peer native map-start smoke: solo motion + distinct echoes; "
         "simultaneous physics reported separately; no campaign or completion credit.")
WARMUP, SETTLE, DRIVE = 36, 10, 18
BLOCK = SETTLE + DRIVE
MIN_ECHO = 10
MIN_WINDOW = WARMUP + 5 * BLOCK + SETTLE
DEFAULT_TICKS = WARMUP + 17 * BLOCK + SETTLE


def select_levels(installed, requested):
    names = {name.casefold(): name for name in installed}
    if not names or len(names) != len(installed):
        raise ValueError("Empty or ambiguous installed map list")
    if requested is None:
        return list(installed)
    keys = [name.casefold() for name in requested]
    if not keys or len(set(keys)) != len(keys):
        raise ValueError("Choose distinct installed maps")
    for key in keys:
        if key not in names:
            raise ValueError("Unknown installed map: " + key)
    return [names[key] for key in keys]


class MatrixClient(Client):
    """Keep Client's protocol validation while consuming roster side records."""
    generations = ()
    roster = 0

    async def _line(self):
        while True:
            line = await super()._line()
            if line.startswith(b"ROSTER "):
                self.roster = int(line.split()[1])
            elif line.startswith(b"GENERATIONS "):
                self.generations = tuple(map(int, line.split()[1:]))
            elif not line.startswith(b"NAME "):
                return line

    async def snapshot(self):
        parts = {}
        current = None
        while True:
            kind, seq, *fields = (await self.receive()).split()
            tick = int(seq)
            if current is not None and tick != current:
                raise ValueError(f"Unpaired records at tick {current} on P{self.slot}")
            current = tick
            # LIFE seconds can differ by recipient; only the death mask is shared.
            parts[kind] = fields[:1] if kind == "LIFE" else fields
            if kind == "WORLD":
                return (tick, self.level_request, self.level_tick, self.roster,
                        self.generations, parts)


def command(step):
    """Even 300 ticks fits two solo rounds and one distinct four-seat block."""
    block, offset = divmod(step - WARMUP, BLOCK)
    if block < 0 or offset < SETTLE:
        return IDLE
    if block == 4:
        return DIRECTIONS
    if block > 4:
        block -= 1
    axis, seat = divmod(block, 4)
    mask = DIRECTIONS[(seat + axis) % 4]
    return tuple(mask if i == seat else 0 for i in range(4))


def simultaneous_motion(samples):
    """Measure only the common mask window. Shared drift is not separation."""
    first, last = samples[0], samples[-1]
    deltas = [(b[0]-a[0], b[1]-a[1]) for a, b in zip(first.xyz, last.xyz)]
    seats, separations = [], {}
    for i, delta in enumerate(deltas):
        trial = motion(samples, i)
        # motion()'s idle-seat comparison applies only to solo probes.
        xy = trial["distance_xy"]
        relative = max(math.dist(delta, other) for other in deltas)
        moved = xy > .05 and trial["moving_steps"] >= 3 and trial["max_step"] < 2
        seats.append(dict(seat=i+1, xy=round(xy, 4), relative_xy=round(relative, 4),
                          moving_steps=trial["moving_steps"], moved=moved))
        for j in range(i+1, 4):
            separations[f"{i+1}-{j+1}"] = [
                round(math.dist(f.xyz[i][:2], f.xyz[j][:2]), 4) for f in (first, last)]
    common = sum(all(math.dist(x[:2], y[:2]) > .001 for x, y in zip(a.xyz, b.xyz))
                 for a, b in zip(samples, samples[1:]))
    return dict(seats=seats, separation_xy=separations, common_moving_steps=common,
                distinct_motion=common >= 3 and all(s["moved"] and s["relative_xy"] > .05
                                                     for s in seats))


def divergence(group):
    """First differing field per record, in P1..P4 order; bound entity previews."""
    rows = []
    for tick, level, first, roster, owners, parts in group:
        rows.append(dict(parts, TICK=[tick], LEVEL=[level], LEVEL_TICK=[first],
                         ROSTER=[roster], GENERATIONS=owners))
    differences = {}
    for kind in sorted(set().union(*rows)):
        values = [row.get(kind, ()) for row in rows]
        for i in range(max(map(len, values))):
            fields = [v[i] if i < len(v) else None for v in values]
            if len(set(fields)) > 1:
                differences[kind] = dict(index=i, by_peer=[str(v)[:96] for v in fields])
                break
    return dict(ticks=[row[0] for row in group], records=list(differences),
                differences=differences)


class Probe:
    def __init__(self, level, ticks):
        self.level, self.ticks = level, ticks
        self.scene = self.gate = self.dead = 0
        self.health = [dict(deaths=0, dead_ticks=0, ownership_lost_ticks=0) for _ in range(4)]
        self.data = dict(agreed_ticks=0, owned_ticks=0, neutral_ticks=0,
                         scene_ticks=0, scenes=0, gate_ticks=0)
        self.releases = []
        self.release_tick = None
        self.reset_controls(ticks)

    def reset_controls(self, remaining):
        # Reserve one distinct block and a final neutral tail. Never give just
        # the early seats another trial at an awkward budget or after an intro.
        blocks = (remaining - WARMUP - SETTLE) // BLOCK
        rounds = (blocks - 1) // 4
        self.drive_until = WARMUP + (4 * rounds + 1) * BLOCK if rounds >= 1 else 0
        self.inputs = IDLE
        self.step = self.neutral = 0
        self.window = []
        self.priming = self.longest = 0
        self.seats = [dict(seat=i+1, trials=0, echoes=0, moved=False) for i in range(4)]
        self.distinct = dict(masks=DIRECTIONS, common_ticks=0, longest=0, confirmed=False,
                             physical=None)

    def observe(self, group):
        """One WORLD per socket. Stop on a gap or boundary; never stitch runs."""
        d = self.data
        if len(group) != 4 or any(row != group[0] for row in group[1:]):
            d["divergence"] = divergence(group)
            raise ValueError(f"Peer disagreement: {d['divergence']}")
        tick, level, first, roster, owners, parts = group[0]
        if tick != d["agreed_ticks"] + 1 or REQUIRED - parts.keys():
            d["incomplete"] = dict(expected=d["agreed_ticks"] + 1, got=tick,
                                   missing=sorted(REQUIRED - parts.keys()))
            return False
        if first != 1 or not level or level.casefold() != self.level.casefold():
            if tick == 1:
                raise ValueError(f"Wrong initial map: {level} at {first}")
            d["boundary"] = [tick, level]
            return False
        # Protocol-valid WORLD can explicitly declare an incomplete entity set.
        world = parts["WORLD"]
        raw = f"WORLD {tick} {' '.join(world)}\n".encode("ascii")
        if frame_key(raw) != (b"WORLD", tick) or world[3] != "0":
            d["incomplete"] = dict(tick=tick, world=world[:4],
                                   reason="truncated_world" if world[3:4] == ["1"] else "invalid_world")
            return False
        d["agreed_ticks"] = tick
        d.setdefault("generations", owners)
        active = int(parts["ACTIVE"][0]) & roster
        if len(owners) != 4 or not all(owners) or len(set(owners)) != 4:
            raise ValueError(f"Invalid seat generations at {tick}: {owners}")
        scene, gate, dead = (int(parts[k][0]) for k in ("SCENE", "EGATE", "LIFE"))
        d["scenes"] += bool(scene and scene != self.scene)
        d["scene_ticks"] += bool(scene)
        d["gate_ticks"] += gate
        if (scene or gate) and not (self.scene or self.gate):
            if self.release_tick is not None:
                self.releases.append(self.release_summary(tick - 1))
            self.release_tick = None
            self.reset_controls(0)
        elif not (scene or gate) and (self.scene or self.gate):
            self.release_tick = tick
            self.reset_controls(self.ticks - tick + 1)
        self.scene, self.gate = scene, gate
        for i, seat in enumerate(self.health):
            bit = 1 << i
            if owners[i] != d["generations"][i]:
                active &= ~bit
            if not active & bit:
                seat["ownership_lost_ticks"] += 1
                seat.setdefault("first_lost", tick)
            if dead & bit:
                seat["dead_ticks"] += 1
                seat["deaths"] += not (self.dead & bit)
                seat.setdefault("first_dead", tick)
        self.dead = dead
        d["owned_ticks"] += active == 15
        frame = decode(tick, parts)
        if scene or gate or dead or active != 15 or frame is None:
            if frame is None and not (scene or gate or dead or active != 15):
                d.setdefault("missing_actor", tick)
            self.inputs, self.neutral, self.priming = IDLE, 0, 0
            self.window.clear()
        else:
            self.advance(frame)
        return tick < self.ticks

    def advance(self, frame):
        # Require a settled neutral baseline, then an uninterrupted tail of
        # exact one-seat echoes. Never credit another seat, gravity or a warp.
        if self.inputs == IDLE:
            self.neutral = self.neutral + 1 if frame.held == IDLE else 0
            self.data["neutral_ticks"] += frame.held == IDLE
        elif frame.held == self.inputs:
            self.window.append(frame)
            self.longest = max(self.longest, len(self.window))
            if self.inputs == DIRECTIONS:
                # Count only fully owned, aligned four-peer WORLD ticks.
                self.distinct["common_ticks"] += 1
                if len(self.window) > self.distinct["longest"]:
                    self.distinct.update(longest=len(self.window),
                                         ticks=[self.window[0].tick, frame.tick])
                    if len(self.window) >= 2:
                        self.distinct["physical"] = simultaneous_motion(self.window)
        else:
            self.window.clear()
        self.step += 1
        following = command(self.step) if self.step < self.drive_until else IDLE
        if following == self.inputs:
            return
        if following != IDLE:
            self.priming, self.longest = self.neutral, 0
        else:
            self.finish_drive(frame)
        self.neutral, self.inputs = 0, following
        self.window.clear()

    def finish_drive(self, frame):
        # A long prefix followed by a dropped mask is not a successful tail.
        primed = self.priming >= 5
        matched = primed and len(self.window) >= MIN_ECHO
        if not matched:
            if not primed:
                reason = "unprimed"
            elif self.longest >= MIN_ECHO:
                reason = "echo_lost"
            else:
                reason = "short_echo" if self.longest else "no_echo"
            self.data.setdefault("misses", []).append(dict(
                ticks=[frame.tick-DRIVE+1, frame.tick], masks=self.inputs, last_held=frame.held,
                reason=reason, primed=primed, neutral_ticks=self.priming,
                longest_echo=self.longest, tail_echo=len(self.window)))
        if self.inputs == DIRECTIONS:
            self.distinct["confirmed"] = matched
        else:
            index = next(i for i, mask in enumerate(self.inputs) if mask)
            seat = self.seats[index]
            seat["trials"] += 1
            if matched:
                trial = motion(self.window, index)
                seat["echoes"] += 1
                if not seat["moved"]:
                    seat.update(moved=trial["moved"], mask=trial["mask"], ticks=trial["ticks"],
                                xy=round(trial["distance_xy"], 4),
                                idle_xy=round(trial["max_idle_xy"], 4),
                                peak=round(trial["max_step"], 4))
            elif seat["echoes"]:
                self.health[index].setdefault("lost_control", frame.tick)

    def control_issue(self):
        if self.step < MIN_WINDOW:
            return "insufficient_release_budget"
        if not all(s["trials"] and s["echoes"] == s["trials"] for s in self.seats):
            return "missing_solo_echo"
        if not self.distinct["confirmed"]:
            return "missing_distinct_echo"
        if not all(s["moved"] for s in self.seats):
            return "missing_motion"
        if self.neutral < 5:
            return "missing_neutral"
        return None

    def release_summary(self, end):
        return dict(start=self.release_tick, end=end, reason=self.control_issue(),
                    moved=[s["seat"] for s in self.seats if s["moved"]],
                    distinct_echo=self.distinct["confirmed"])

    def result(self):
        d = self.data
        releases = list(self.releases)
        if self.release_tick is not None:
            releases.append(self.release_summary(d["agreed_ticks"]))
        seats = [dict(s, **h) for s, h in zip(self.seats, self.health)]
        status = "incomplete"
        if "divergence" in d or "error" in d:
            status, reason = "failed", "peer_divergence" if "divergence" in d else "error"
        elif any(s["deaths"] or s["ownership_lost_ticks"] or "lost_control" in s for s in seats):
            status, reason = "failed", "death_or_control_loss"
        elif "boundary" in d:
            reason = "boundary"
        elif "incomplete" in d:
            reason = d["incomplete"].get("reason", "missing_data")
        elif "missing_actor" in d:
            reason = "missing_actor"
        elif d["agreed_ticks"] != self.ticks:
            reason = "short_run"
        elif self.scene or self.gate:
            status, reason = "scripted", "still_locked"
        else:
            reason = self.control_issue() or next((r["reason"] for r in releases if r["reason"]), None)
            if reason is None:
                status = "responsive"
        return dict(d, status=status, reason=reason, end_neutral=self.neutral,
                    releases=releases, seats=seats, simultaneous=self.distinct)


class IdleProbe(Probe):
    """Keep inputs neutral to isolate opening damage from pilot-induced falls."""
    def advance(self, frame):
        pass

    def observe(self, group):
        more = super().observe(group)
        tick, _, _, _, _, parts = group[0]
        if self.data["agreed_ticks"] == tick:
            frame = decode(tick, parts)
            if frame is None or any(frame.held):
                raise ValueError(f"Missing or non-neutral seat at {tick}")
            self.data["neutral_ticks"] += 1
            hp = list(map(int, (*parts["WORLD"][:2], parts["EXTRA"][4], parts["EXTRA"][9])))
            for i, seat in enumerate(self.health):
                z = frame.xyz[i][2]
                seat.setdefault("start_z", z)
                seat["min_z"] = min(seat.get("min_z", z), z)
                if hp[i] < seat.get("last_hp", hp[i]):
                    seat.setdefault("first_damage", tick)
                seat.update(last_hp=hp[i], last_z=z)
        return more

    def result(self):
        report = super().result()
        if report["status"] != "failed" and any("first_damage" in s for s in self.health):
            report.update(status="failed", reason="idle_damage")
        elif report["reason"] in ("still_locked", "insufficient_release_budget"):
            report.update(status="idle_observed", reason=None)
        return report


async def exercise(host, log, clients, probe):
    while True:
        if host.poll() is not None:
            raise RuntimeError(f"Host exited before READY ({host.returncode})")
        ready = re.search(rb"^READY (\d+)\r?$", log.read_bytes(), re.M)
        if ready:
            break
        await asyncio.sleep(.05)
    for _ in range(4):
        clients.append(await MatrixClient.connect("127.0.0.1:" + ready[1].decode(), claim=True))
    clients.sort(key=lambda c: c.slot)
    if [c.slot for c in clients] != [1, 2, 3, 4]:
        raise ValueError("Expected seats 1 through 4")
    for client in clients:
        client.writer.write(SUBSCRIBE)
        await client.writer.drain()

    await drive_clients(clients, probe)


async def drive_clients(clients, probe):
    # Serialize edges and heartbeats so an old heartbeat cannot overtake the
    # next drive or its neutral release. Drain each edge before the next WORLD.
    sending = asyncio.Lock()

    async def send():
        async with sending:
            await asyncio.gather(*(c.send_extended(mask) for c, mask in zip(clients, probe.inputs)))

    async def inputs():
        while True:
            await send()
            await asyncio.sleep(.05)

    async def receive():
        while True:
            group = await asyncio.gather(*(c.snapshot() for c in clients))
            before = probe.inputs
            more = probe.observe(group)
            if probe.inputs != before:
                await send()
            if not more:
                return

    tasks = [asyncio.create_task(fn()) for fn in (inputs, receive)]
    try:
        done, _ = await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
        for task in done:
            task.result()
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)


def launch(profile, level):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    for key in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP", "TMPDIR"):
        env[key] = str(profile)
    env["PYTHONIOENCODING"] = "utf-8"
    args = [sys.executable, "-B", "-u", "net/host.py", "--bind", "127.0.0.1",
            "--port", "0", "--players", "4", "--capacity", "4", "--persistent",
            "--level", level, "--campaign", str(profile / "story.json"),
            "--pause-budget", "15", "--stop-file", str(profile / "stop")]
    return args, env


def shutdown(host, stop):
    try:
        stop.touch()
        code = host.wait(timeout=25)
    finally:
        if host.poll() is None:
            subprocess.run(["taskkill.exe", "/PID", str(host.pid), "/T", "/F"],
                           timeout=6, check=False, creationflags=subprocess.CREATE_NO_WINDOW)
            host.wait(timeout=3)
    if code:
        raise RuntimeError(f"Host exited with code {code}")


def execute(level, ticks, timeout, folder, idle=False):
    start = time.monotonic()
    probe = (IdleProbe if idle else Probe)(level, ticks)
    log = folder / (level + ".log")
    clients = []
    with log.open("xb") as stream:
        try:
            with tempfile.TemporaryDirectory(prefix="oso-matrix-") as directory:
                profile = Path(directory)
                args, env = launch(profile, level)
                if idle:
                    trace = folder / level
                    trace.mkdir()
                    args.extend(["--trace-dir", str(trace), "--record-world"])
                    env["OSO_AI_WATCH"] = "pool"
                host = subprocess.Popen(args, cwd=ROOT, env=env, stdin=subprocess.DEVNULL,
                                        stdout=stream, stderr=subprocess.STDOUT,
                                        creationflags=subprocess.CREATE_NO_WINDOW)

                async def run():
                    try:
                        await asyncio.wait_for(exercise(host, log, clients, probe), timeout)
                    finally:
                        for client in clients:
                            client.writer.close()
                try:
                    asyncio.run(run())
                finally:
                    shutdown(host, profile / "stop")
        except Exception as exc:
            probe.data["error"] = repr(exc)
            stream.write(traceback.format_exc().encode("utf-8"))
        result = probe.result()
        result["seconds"] = round(time.monotonic() - start, 2)
        if result["status"] != "responsive":
            result["log"] = log.name
            stream.write(("\n" + json.dumps(result) + "\n").encode("utf-8"))
    if "log" not in result:
        log.unlink()
    return result


def run(levels, ticks, jobs, timeout, base, executable=None, idle=False):
    base.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="map-matrix-", dir=base))
    report = dict(scope=SCOPE, requested=levels, ticks=ticks, jobs=jobs, timeout=timeout, results={})
    report["idle"] = idle
    if idle:
        report["scope"] = "Neutral four-peer opening diagnostic only; no movement or campaign credit."
    if executable:
        report["host_sha256"] = host_hash(executable)
    print(report["scope"], folder, flush=True)
    started = time.monotonic()

    def save():
        report["counts"] = Counter(r["status"] for r in report["results"].values())
        tmp = folder / "result.tmp"
        tmp.write_text(json.dumps(report, indent=2, allow_nan=False), encoding="utf-8")
        tmp.replace(folder / "result.json")

    save()
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        tasks = {pool.submit(execute, n, ticks, timeout, folder, idle): n for n in levels}
        for task in as_completed(tasks):
            level = tasks[task]
            try:
                result = task.result()
            except Exception as exc:
                result = dict(status="failed", error=repr(exc))
            report["results"][level] = result
            save()
            print(level, result["status"], flush=True)
    report["wall_seconds"] = round(time.monotonic()-started, 2)
    report["case_seconds"] = round(sum(item.get("seconds", 0) for item in report["results"].values()), 2)
    save()
    if executable and host_hash(executable) != report["host_sha256"]:
        report["error"] = "Host changed during the batch"
        save()
        raise RuntimeError(report["error"])
    print("Map-start smoke:", dict(report["counts"]), flush=True)
    return report["counts"]["idle_observed" if idle else "responsive"] == len(levels)


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    maps = cli.add_mutually_exclusive_group(required=True)
    maps.add_argument("--all", action="store_true", help="All installed campaign identifiers")
    maps.add_argument("--levels", nargs="+", help="Distinct installed map names")
    maps.add_argument("--retry-from", type=Path, help="Retry nonresponsive or unfinished maps from result.json")
    cli.add_argument("--jobs", type=int, choices=range(1, 7), default=3)
    cli.add_argument("--ticks", type=int, default=DEFAULT_TICKS,
                     help="300..3600 WORLD ticks per map (default 522: four solo axes per seat)")
    cli.add_argument("--timeout", type=int, default=90, help="Seconds per case before bounded shutdown")
    cli.add_argument("--idle-trace", action="store_true", help="Hold neutral and preserve per-map native traces")
    args = cli.parse_args()
    if not 300 <= args.ticks <= 3600 or args.timeout <= 0:
        cli.error("Use 300..3600 ticks and a positive timeout")
    if os.name != "nt":
        cli.error("Windows native host required")
    try:
        config = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
        installed = installed_levels(Path(config["gog"]).parent / "Data/World/Levels")
        requested = retry_names(args.retry_from, matrix=True, idle=args.idle_trace) if args.retry_from else args.levels
        levels = select_levels(installed, requested)
    except (OSError, KeyError, TypeError, ValueError) as exc:
        cli.error(str(exc))
    return 0 if run(levels, args.ticks, args.jobs, args.timeout, ROOT / "buildlogs", HOST, args.idle_trace) else 1


if __name__ == "__main__":
    raise SystemExit(main())
