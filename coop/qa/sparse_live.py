"""Exercise sparse player slots and native HP scaling on a private Water_10 host."""
import argparse
import asyncio
import json
import os
from pathlib import Path
import re
import subprocess as sp
import sys
import tempfile
import time
from typing import NamedTuple

if __package__:
    from .controls_live import Client, Exercise, Frame, IDLE, ROOT, check, motion
    from .flag_sync import samples as host_samples
    from .rejoin_live import audit_link
else:
    from controls_live import Client, Exercise, Frame, IDLE, ROOT, check, motion
    from flag_sync import samples as host_samples
    from rejoin_live import audit_link


class MeasuredClient(Client):
    """Keep only the numeric rows needed by the reconnect receipt audit."""
    async def _line(self):
        while True:
            line = await super()._line()
            parts = line.split()
            kind = parts[0] if parts else None
            if kind == b"SAMPLE":
                self.timeline.append((b"SAMPLE", int(parts[1]), int(parts[2])))
            elif line != b"TIMED 1\n":
                if kind in (b"LEVEL", b"STATE", b"WORLD"):
                    self.timeline.append((kind, int(parts[1])))
                return line

    async def send_extended(self, mask):
        source = self.last.get(b"WORLD", 0)
        self.seq += 1
        self.timeline.append((b"INPUTT", self.seq, mask, source))
        self.writer.write(f"INPUTT {self.seq} {mask} {source}\n".encode("ascii"))
        await self.writer.drain()


class Sample(NamedTuple):
    active: int
    motion: Frame
    crabs: tuple


def decode(tick, parts, world):
    if not {"ACTIVE", "EXTRA", "KEYS", "STATE"}.issubset(parts):
        return None
    active = int(parts["ACTIVE"][0])
    state, extra = parts["STATE"], parts["EXTRA"]
    if state[3] != "1" or int(extra[0]) != active & 12:
        return None
    # Legacy STATE can contain a placeholder when P1 or P2 are absent.
    # Do not include an absent hero in the independent motion measurement.
    xyz = tuple(tuple(map(float, p)) if active & (1 << i) else (0., 0., 0.)
                for i, p in enumerate((state[:3], state[4:7], extra[1:4], extra[6:9])))
    keys = tuple(map(int, parts["KEYS"]))
    frame = Frame(tick, xyz, keys[:4], keys[4:8])
    crabs = tuple(sorted((int(r[0]), int(r[4]), int(r[5]))
                         for r in (item.split(",") for item in world[6:])
                         if r[1:3] == ["crab", "MIC_Krab"] and r[0] in ("86", "89")))
    return Sample(active, frame, crabs)


class Observer:
    def __init__(self, client):
        self.client = client
        self.frames = {}
        self.mask = 0
        self.tasks = [asyncio.create_task(self.receive()), asyncio.create_task(self.heartbeat())]

    async def heartbeat(self):
        while True:
            await self.client.send_extended(self.mask)
            await asyncio.sleep(.05)

    async def receive(self):
        current, parts = None, {}
        while True:
            row = (await self.client.receive()).split()
            check(self.client.level == "Water_10", "Unexpected map")
            kind, tick = row[0], int(row[1])
            if tick != current:
                current, parts = tick, {}
            if kind == "WORLD":
                self.frames[tick] = decode(tick, parts, row)
            else:
                parts[kind] = row[2:]

    async def stop(self, reserve=False):
        for task in self.tasks:
            task.cancel()
        await asyncio.gather(*self.tasks, return_exceptions=True)
        if reserve:
            await self.client.close()
        else:
            await self.client.leave()


class RosterExercise(Exercise):
    def __init__(self, host, address, report):
        super().__init__(host, [])
        self.address = address
        self.report = report
        self.links = {3: [], 4: []}

    async def join(self, slot, resume=None):
        measured = self.report.get("extra_leases") and slot in self.links
        kind = MeasuredClient if measured else Client
        # Only the initial P3/P4 links will exercise ticket recovery.
        claim = bool(measured and not self.links[slot])
        client = await kind.connect(self.address, claim=claim, resume=resume)
        if measured:
            client.timeline = []
            self.links[slot].append(dict(seat=slot, timeline=client.timeline))
            client.writer.write(b"TIMED\nSAMPLES\n")
        client.writer.write(b"ACTIVE\nEXTRA\nKEYS\n")
        peer = Observer(client)
        self.peers.append(peer)
        self.tasks.extend(peer.tasks)
        check(client.slot == slot, f"Expected seat {slot}, assigned {client.slot}")
        if resume:
            check(client.token and client.token != resume, "Missing rotated reconnect ticket")

    async def leave(self, slot, reserve=False):
        peer = next(p for p in self.peers if p.client.slot == slot)
        self.peers.remove(peer)
        for task in peer.tasks:
            self.tasks.remove(task)
        token = peer.client.token
        await peer.stop(reserve)
        if reserve:
            check(token, f"Missing P{slot} reservation")
            return token

    async def window(self, name, commands=IDLE, count=18, seconds=6):
        active = sum(1 << (p.client.slot-1) for p in self.peers)
        expected = min(255, (3 * (len(self.peers)+1) + 1) // 2)
        expected_crabs = tuple((cid, expected, expected) for cid in (86, 89))
        for p in self.peers:
            p.mask = commands[p.client.slot-1]
        cursor = max(self.ticks())
        samples = []
        latest = None

        def enough():
            nonlocal cursor, latest
            while cursor < min(self.ticks()):
                cursor += 1
                group = [p.frames.get(cursor) for p in self.peers]
                if None in group:
                    samples.clear()
                    continue
                latest = group[0]
                check(all(s == latest for s in group), f"Peer divergence at tick {cursor}")
                if (latest.active != active or latest.motion.held != commands
                        or latest.crabs != expected_crabs):
                    samples.clear()
                    continue
                samples.append(latest.motion)
                if len(samples) >= count:
                    return True
            return False

        try:
            await self.wait(enough, f"Missing {name} active={active} keys={commands}", seconds)
        except RuntimeError as error:
            raise RuntimeError(f"{error}, last sample={latest}") from error
        self.report["windows"].append(dict(name=name, active=active, keys=commands,
            ticks=[samples[0].tick, samples[-1].tick], crabs=latest.crabs))
        return samples

    async def run(self):
        for slot in range(1, 5):
            await self.join(slot)
            await self.window(f"join {slot}", seconds=45 if slot == 1 else 6)
            # The Water_10 opening drives P1 through tick 212 in the recorded
            # visit. Compare joins inside it with joins after the intro.
            if slot == 1 and self.report["after_intro"]:
                await self.window("P1 intro", count=240, seconds=12)
        await self.window("held before P1 leaves", (1, 2, 0, 0), 8)
        await self.leave(1)
        await self.window("held before P2 leaves", (0, 2, 0, 0), 8)
        await self.leave(2)
        await self.window("P3 and P4 alone", count=30)
        if not self.report["after_intro"]:
            await self.window("intro recovery", count=135, seconds=8)
        # A long right pulse (8) from the Water_10 spawn can trigger the
        # Mapmonde exit before the handoffs finish. Probe along the shore
        # instead. Keep the distinct 4/8 handoff inputs and audits below.
        for index, directions in ((2, (4, 1, 2)), (3, (1, 4, 2))):
            trials = []
            for direction in directions:
                await self.window("settle", count=24)
                commands = tuple(direction if i == index else 0 for i in range(4))
                trial = motion(await self.window(f"move P{index+1}", commands, 24), index)
                trials.append(trial)
                if trial["moved"]:
                    break
            self.report["motion"].append(trials)
            check(trial["moved"], f"No independent P{index+1} movement: {trials}")
        await self.window("both extras moving", (0, 0, 1, 2), 8)
        await self.window("settle before replacement")
        for slot in (1, 2):
            await self.join(slot)
            await self.window(f"replace {slot}")
        await self.window("replacement inputs", (4, 8, 0, 0))
        await self.window("replacement release")
        if self.report.get("extra_leases"):
            for slot in (3, 4):
                def command(mask):
                    return tuple(mask if seat == slot else 0 for seat in range(1, 5))

                # Cut while held. Never send a release on behalf of the old
                # owner. Keep three other peers connected throughout.
                await self.window(f"P{slot} held", command(4), 10)
                token = await self.leave(slot, reserve=True)
                await self.window(f"P{slot} reserved")
                await self.join(slot, resume=token)
                await self.window(f"P{slot} resumed")
                await self.window(f"P{slot} held again", command(8), 10)
                await self.leave(slot)
                await self.window(f"P{slot} empty")
                await self.join(slot)
                await self.window(f"P{slot} replaced")
                await self.window(f"P{slot} fresh input", command(2), 10)
                await self.window(f"P{slot} released")


def audit_leases(trace, report):
    owners, keys = {}, {}
    with trace.open() as stream:
        for line in stream:
            if line.startswith(("OWNERS ", "KEYS ")):
                kind, tick, *values = line.split()
                (owners if kind == "OWNERS" else keys)[int(tick)] = list(map(int, values[:4]))
    windows = {w["name"]: w for w in report["windows"]}
    original = owners[windows["join 4"]["ticks"][0]]
    final = owners[windows["replace 2"]["ticks"][0]]
    report["owners"] = [original, final]
    check(len(set(original + final[:2])) == 6 and 0 not in original + final and
          original[2:] == final[2:], f"Unexpected native ownership change: {original} -> {final}")
    for window in report["windows"]:
        first, last = window["ticks"]
        for t in range(first, last+1):
            check(keys[t] == list(window["keys"]), f"Host key mismatch at {t}")
            check(sum(1 << i for i, owner in enumerate(owners[t]) if owner) == window["active"],
                  f"Host presence mismatch at {t}")
    for i in (0, 1):
        cleared = []
        replaced = []
        for t, ids in owners.items():
            if not windows["join 4"]["ticks"][1] < t <= windows["replace 2"]["ticks"][1]:
                continue
            if not ids[i]:
                cleared.append(t)
            elif ids[i] == final[i]:
                replaced.append(t)
            elif ids[i] == original[i] and not cleared:
                continue
            else:
                raise RuntimeError(f"Unexpected P{i+1} lease at tick {t}")
            check(keys[t][i] == 0, f"Stale action in empty or replacement P{i+1} at tick {t}")
        check(cleared and replaced and max(cleared) < min(replaced),
              f"Missing clean release before P{i+1} replacement")
        report.setdefault("seat_changes", []).append(dict(seat=i+1, empty=cleared[0], new=replaced[0]))


def audit_extras(trace, report, links):
    """Audit every host tick, including the gaps between aligned peer windows."""
    windows = {w["name"]: w["ticks"] for w in report["windows"]}
    owners, keys, reads, life, scenes = (host_samples(trace, host=True, channel=kind)
                                        for kind in (b"OWNERS", b"KEYS", b"SAMPLES", b"LIFE", b"SCENE"))
    roster = list(report["owners"][-1])
    seen = {owner for row in report["owners"] for owner in row}
    handoffs = []
    for seat in (3, 4):
        i = seat - 1
        names = ("held", "reserved", "resumed", "held again", "empty", "replaced", "fresh input", "released")
        spans = [windows[f"P{seat} {name}"] for name in names]
        check(all(a < b for a, b in spans) and all(a[1] < b[0] for a, b in zip(spans, spans[1:])),
              f"Unordered P{seat} handoff windows")
        check(len(links[seat]) == 3, f"Missing P{seat} connection")
        attempts = [audit_link(link, reads, keys) for link in links[seat]]
        original, resumed, fresh = [gen for gen, _ in attempts]
        check(original == roster[i] and resumed and fresh and resumed != fresh
              and not seen.intersection((resumed, fresh)), f"Invalid P{seat} input generations")
        seen.update((resumed, fresh))
        proof = []
        for (_, receipts), window, mask in zip(attempts, (0, 3, 6), (4, 8, 2)):
            start, end = spans[window]
            held = [t for t in receipts if start <= t <= end and keys[t][i] == mask]
            check(held, f"Missing P{seat} held receipt for mask {mask}")
            seq, source = receipts[held[-1]]
            proof.append(dict(mask=mask, tick=held[-1], sequence=seq, source=source, receipts=len(held)))

        # A resume rotates the input generation and preserves actor identity.
        # A voluntary leave must change both, with no inherited command.
        phases = [(original, original, 4), (0, 0, 0), (original, resumed, 8),
                  (0, 0, 0), (fresh, fresh, 2)]
        phase = 0
        changes = []
        for t in range(spans[0][0], spans[-1][1] + 1):
            check(all(t in channel for channel in (owners, keys, reads, life, scenes)),
                  f"Missing P{seat} handoff tick {t}")
            check(not life[t][0] and not scenes[t][0], f"Interrupted P{seat} handoff at {t}")
            check(all(owners[t][s] == roster[s] and not keys[t][s] for s in range(4) if s != i),
                  f"Another seat changed at {t}")
            if owners[t][i] != phases[phase][0]:
                phase += 1
                check(phase < len(phases) and owners[t][i] == phases[phase][0],
                      f"Unexpected P{seat} owner at {t}")
                changes.append(t)
            for n, (a, b) in enumerate(spans):
                if a <= t <= b:
                    check(phase == (0, 1, 2, 2, 3, 4, 4, 4)[n] and
                          keys[t][i] == (4, 0, 0, 8, 0, 0, 2, 0)[n],
                          f"Wrong P{seat} {names[n]} state at {t}")
            _, expected, allowed = phases[phase]
            if (phase == 2 and t <= spans[2][1]) or (phase == 4 and t <= spans[5][1]):
                allowed = 0
            generation = reads[t][2*i]
            check(keys[t][i] in (0, allowed) and generation in (0, expected)
                  and (not keys[t][i] or generation == expected), f"Stale P{seat} input at {t}")
        roster[i] = fresh
        handoffs.append(dict(seat=seat, generations=[original, resumed, fresh], reserved=changes[0],
                             resumed=changes[1], empty=changes[2], replaced=changes[3], held=proof))
    return handoffs


async def main(folder, after_intro=False, extra_leases=False):
    root = ROOT / "buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    evidence = Path(tempfile.mkdtemp(prefix="sparse-", dir=str(root)))
    print("Sparse evidence:", evidence, flush=True)
    stop, log = folder / "stop", evidence / "host.log"
    report = dict(windows=[], motion=[], passed=False, after_intro=after_intro)
    if extra_leases:
        report["extra_leases"] = True
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env["OSO_SCALING_LOG"] = str(evidence / "scaling.log")
    with log.open("wb") as stream:
        host = sp.Popen([sys.executable, "-B", "net/host.py", "--bind", "127.0.0.1",
                         "--port", "0", "--players", "1", "--capacity", "4", "--level", "Water_10",
                         "--campaign", str(folder / "campaign.json"), "--frames", "6000",
                         "--trace-dir", str(evidence), "--record-world", "--stop-file", str(stop)],
                        cwd=ROOT, env=env, stdin=sp.DEVNULL, stdout=stream, stderr=sp.STDOUT,
                        creationflags=sp.CREATE_NO_WINDOW)
    scenario = None
    try:
        try:
            deadline = time.monotonic() + 15
            while True:
                check(host.poll() is None and time.monotonic() < deadline, "Missing READY")
                ready = re.search(rb"^READY (\d+)\r?$", log.read_bytes(), re.M)
                if ready:
                    break
                await asyncio.sleep(.05)
            scenario = RosterExercise(host, f"127.0.0.1:{int(ready[1])}", report)
            await asyncio.wait_for(scenario.run(), 95)
        finally:
            stop.touch()
            if scenario:
                await asyncio.gather(*(p.stop() for p in scenario.peers), return_exceptions=True)
            deadline = time.monotonic() + 25
            while host.poll() is None and time.monotonic() < deadline:
                await asyncio.sleep(.1)
            if host.poll() is None:
                sp.run(["taskkill.exe", "/PID", str(host.pid), "/T", "/F"],
                       creationflags=sp.CREATE_NO_WINDOW, timeout=6, check=False)
                host.wait(timeout=3)
                raise RuntimeError("Host exceeded clean shutdown deadline")
        check(host.returncode == 0, f"Host exited with {host.returncode}")
        trace, = evidence.glob("*.world.log")
        audit_leases(trace, report)
        if extra_leases:
            report["handoffs"] = audit_extras(trace, report, scenario.links)
            print("Extra seat handoffs", report["handoffs"], flush=True)
        report["passed"] = True
        print("PASS sparse seats", report["owners"], "crab HP 3/5/6/8", flush=True)
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        (evidence / "sparse.json").write_text(json.dumps(report, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--after-intro", action="store_true", help="Join P2-P4 after the opening sequence")
    parser.add_argument("--extra-leases", action="store_true",
                        help="Disconnect, resume and replace P3 and P4 while holding controls")
    args = parser.parse_args()
    check(os.name == "nt", "Windows native build required")
    with tempfile.TemporaryDirectory(prefix="oso-sparse-") as directory:
        asyncio.run(main(Path(directory), args.after_intro, args.extra_leases))
