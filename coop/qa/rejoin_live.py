"""Run two hidden Windows clients against one temporary loopback campaign."""
import argparse
import asyncio
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import subprocess as sp
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
LOCAL = "127.0.0.1"
PULSES = ((("UP", 1), ("LEFT", 4)), (("DOWN", 2), ("RIGHT", 8)))


def check(ok, reason):
    if not ok:
        raise RuntimeError(reason)


class DelayedReader:
    """Schedule lines in parallel, releasing them in TCP order with bounded jitter.

    Sleeping once per record in the forwarding loop would impose a growing
    backlog on a 60 Hz host with many records in each frame.
    """
    DELAYS_MS = (35, 54, 43, 61, 30, 48, 39, 65)

    def __init__(self, source, stats, phase):
        self.source = source
        self.stats = stats
        self.phase = phase
        self.queue = asyncio.Queue(maxsize=256)
        self.stats.update(lines=0, min_ms=None, max_ms=None, max_queue=0, max_observed_ms=0)

    async def pump(self):
        due = 0.
        index = 0
        while True:
            try:
                data = await self.source.readline()
            except (OSError, ValueError) as error:
                await self.queue.put((0., 0., 0, error))
                return
            start = time.monotonic()
            delay = self.DELAYS_MS[(index + self.phase) % len(self.DELAYS_MS)]
            due = max(due, start + delay / 1000)
            await self.queue.put((due, start, delay, data))
            self.stats["max_queue"] = max(self.stats["max_queue"], self.queue.qsize())
            if not data:
                return
            index += 1

    async def readline(self):
        due, start, delay, data = await self.queue.get()
        if isinstance(data, Exception):
            raise data
        remaining = due - time.monotonic()
        if remaining > 0:
            await asyncio.sleep(remaining)
        if data:
            self.stats["lines"] += 1
            self.stats["min_ms"] = min(self.stats["min_ms"] or delay, delay)
            self.stats["max_ms"] = max(self.stats["max_ms"] or delay, delay)
            self.stats["max_observed_ms"] = max(self.stats["max_observed_ms"],
                                                round((time.monotonic() - start) * 1000, 1))
        return data


class Proxy:
    def __init__(self, port, transfer_log=None, impairment=False, phase=0, startup=False, samples=False):
        self.port = port
        self.transfer_log = transfer_log
        self.impairment = impairment
        self.phase = phase
        self.startup = startup
        self.samples = samples
        self.links = []
        self.pending = set()
        self.started = time.monotonic()

    def event(self, link, name):
        link["events"].append([round(time.monotonic() - self.started, 3), name, link["tick"]])

    def report(self):
        # Explicit allowlist. Neither tickets nor their hashes belong in evidence.
        return [{key: row.get(key) for key in ("attempt", "seat", "tick", "events", "delays")}
                for row in self.links]

    async def accept(self, client, downstream):
        task = asyncio.current_task()
        self.pending.add(task)
        link = dict(socket=downstream, tick=0, attempt=len(self.links)+1, events=[])
        if self.samples:
            link["timeline"] = []
        self.links.append(link)
        self.event(link, "accepted")
        upstream = None
        jobs = []
        try:
            if len(self.links) > 1:
                await asyncio.sleep(.65)  # Keep the host running through the loss.
                if self.transfer_log:
                    # Admit the victim once the supervisor has retired the old
                    # world, before the next engine necessarily emits a frame.
                    deadline = time.monotonic() + 3
                    while "Changing level Morb_00 -> Water_10" not in read(self.transfer_log):
                        if time.monotonic() >= deadline:
                            self.event(link, "transfer not staged")
                            return
                        await asyncio.sleep(.025)
                    self.event(link, "transfer staged")
            host, upstream = await asyncio.open_connection(LOCAL, self.port)
            self.event(link, "upstream connected")

            async def pipe(reader, writer, from_host):
                while True:
                    line = await reader.readline()
                    if not line:
                        return "host EOF" if from_host else "client EOF"
                    fields = line.split()
                    if from_host and fields[0] == b"ID":
                        link["seat"] = int(fields[1])
                        self.event(link, "seat assigned")
                    if from_host and fields[0] == b"FULL":
                        self.event(link, "refused")
                    if from_host and fields[0] == b"LEVEL" and fields[2] in (b"Morb_00", b"Water_10"):
                        self.event(link, fields[2].decode("ascii"))
                    if not from_host and fields[0] == b"LEAVE":
                        self.event(link, "left")
                    if (self.startup and link["attempt"] == 1 and not from_host
                            and fields[0] in (b"INPUT", b"INPUTX", b"INPUTT")):
                        # The host starts only after two seats send input.
                        # Keep it in the lobby until this client has resumed.
                        if link.get("token"):
                            link["held"] = link.get("held", 0) + 1
                            if link["held"] == 1:
                                self.event(link, "holding startup input")
                        continue
                    if not from_host and fields[0] == b"INPUTT" and not link.get("timed"):
                        self.event(link, "timed heartbeat")
                        link["timed"] = True
                    if self.samples:
                        # Keep only numeric events actually forwarded by this
                        # pipe. Ticket exchanges must never enter a timeline.
                        if from_host and fields[0] in (b"LEVEL", b"STATE", b"WORLD", b"WREF"):
                            kind = b"WORLD" if fields[0] == b"WREF" else fields[0]
                            link["timeline"].append((kind, int(fields[1])))
                        elif from_host and fields[0] == b"SAMPLE":
                            link["timeline"].append((b"SAMPLE", int(fields[1]), int(fields[2])))
                        elif not from_host and fields[0] == b"INPUTT":
                            link["timeline"].append((b"INPUTT", *map(int, fields[1:4])))
                    if from_host and fields[0] in (b"WORLD", b"WREF"):
                        first = not link["tick"]
                        link["tick"] = int(fields[1])
                        if first:
                            self.event(link, "first world")
                    if fields[0] == (b"TOKEN" if from_host else b"RESUME"):
                        if re.fullmatch(rb"[0-9a-f]{64}", fields[1]):
                            link["token" if from_host else "proof"] = sha256(fields[1]).digest()
                            self.event(link, "ticket issued" if from_host else "resume requested")
                    writer.write(line)
                    await writer.drain()

            if self.impairment:
                link["delays"] = {"host_to_client": {}, "client_to_host": {}}
                host = DelayedReader(host, link["delays"]["host_to_client"], self.phase)
                client = DelayedReader(client, link["delays"]["client_to_host"], self.phase + 3)
                jobs.extend([asyncio.create_task(host.pump()), asyncio.create_task(client.pump())])
            pipes = [asyncio.create_task(pipe(host, downstream, True)),
                     asyncio.create_task(pipe(client, upstream, False))]
            jobs.extend(pipes)
            done, _ = await asyncio.wait(pipes, return_when=asyncio.FIRST_COMPLETED)
            for job in done:
                self.event(link, job.result())
        except (OSError, ValueError, IndexError) as error:
            self.event(link, type(error).__name__)
        except asyncio.CancelledError:
            self.event(link, "test shutdown")
            raise
        finally:
            self.event(link, "closed")
            downstream.close()
            if upstream:
                upstream.close()
            for job in jobs:
                job.cancel()
            await asyncio.gather(*jobs, return_exceptions=True)
            self.pending.discard(task)

    async def close(self):
        for task in list(self.pending):
            task.cancel()
        await asyncio.gather(*self.pending, return_exceptions=True)


def read(path):
    try:
        return path.read_text(errors="replace")
    except (FileNotFoundError, PermissionError):
        return ""


def commits(folder):
    return [(int(tick), int(slot), level, int(resumed)) for tick, slot, level, resumed in
            re.findall(r"^COMMIT (\d+) (\d) (\w+) ([01])$", read(folder / "commit"), re.M)]


def audit_link(link, host, keys, cut=0):
    """A resumed seat has a new lease and starts its input counter over."""
    seat = link["seat"]
    sent, receipts = {}, {}
    paired = set()
    floor = cut + 1
    state = generation = previous = 0
    for kind, *args in link["timeline"]:
        if kind == b"LEVEL":
            floor = max(floor, args[0])
            paired.clear()
            state = 0
        elif kind == b"STATE":
            state = args[0]
        elif kind == b"WORLD":
            if args[0] == state:
                paired.add(state)
        elif kind == b"INPUTT":
            seq, mask, source = args
            check(seq not in sent, "Repeated INPUTT sequence on one socket")
            # A neutral startup heartbeat may precede the first complete frame.
            if source in paired and source >= floor:
                sent[seq] = (mask, source)
        elif kind == b"SAMPLE":
            tick, seq = args
            if not seq:
                continue
            check(seq in sent and seq >= previous, "Sample for unsubmitted or superseded input")
            mask, source = sent[seq]
            check(floor <= source < tick and source in paired, "Sample crossed a retired map or socket")
            check(tick in host and tick in keys and tick not in receipts, "Missing or repeated host tick")
            gen, consumed = host[tick][2*seat-2:2*seat]
            check(gen and generation in (0, gen) and consumed == seq and keys[tick][seat-1] == mask,
                  "Sample disagrees with host lease, sequence or keys")
            generation, previous = gen, seq
            receipts[tick] = (seq, source)
    return generation, receipts


def audit_samples(folder, proxies, cut, startup):
    if __package__:
        from .flag_sync import samples
    else:
        from flag_sync import samples
    world, = (folder / "capture").glob("*.world.log")
    host = samples(world, host=True, channel=b"SAMPLES")
    keys = samples(world, host=True, channel=b"KEYS")
    summary = []
    for index, proxy in enumerate(proxies):
        links = [link for link in proxy.links if link.get("seat")]
        seat = links[0]["seat"]
        rows = read(folder / str(index) / "samples").splitlines()
        native = {}
        for line in rows:
            name, tick, slot, seq = line.split()
            check(name == "SAMPLE" and int(slot) == seat and int(tick) not in native,
                  "Invalid or duplicate native input readback")
            native[int(tick)] = int(seq)
        old = 0
        for attempt, link in enumerate(links):
            generation, receipts = audit_link(link, host, keys, cut if attempt else 0)
            if attempt and not startup:
                check(generation != old, "Resume reused the first input generation")
            old = generation
            before = not index and not attempt
            observed = {tick: seq for tick, seq in native.items() if index or (tick <= cut) == before}
            for tick, seq in observed.items():
                check(tick in receipts and receipts[tick][0] == seq, "Unmatched native sample")
            count = len(set(observed.values()))
            if startup and before:
                check(not receipts and not observed, "Unexpected input before host startup")
            else:
                check(count >= (1 if before else 10), "Insufficient measured inputs on a connection")
            summary.append(dict(seat=seat, attempt=link["attempt"], generation=generation,
                                distinct=count, wire=len(receipts), native=len(observed),
                                first_source=min((source for _, source in receipts.values()), default=0)))
    return summary


def jitter_pulses(row, receipts, keys):
    """Require two distinct steering pulses with acknowledged neutral releases."""
    sent = {seq: data for (_, seq), data in row.sent.items()}
    groups = []
    for seq, tick in row.returned.items():
        mask, source, _ = sent[seq]
        check(receipts.get(tick) == (seq, source) and keys[tick][row.seat-1] == mask,
              f"Unmatched native receipt on P{row.seat} at {tick}")
        if not groups or groups[-1][0] != mask:
            groups.append((mask, []))
        groups[-1][1].append((tick, tick-source, row.outstanding[seq]))
    first, second = PULSES[row.client-1]
    check([g[0] for g in groups] == [0, first[1], 0, second[1], 0],
          f"Missing or unexpected pulse or release on P{row.seat}")
    proof = []
    for index in (1, 3):
        mask, pulses = groups[index]
        ticks, ages, newer = zip(*pulses)
        check(len(ticks) >= 2 and max(newer) >= 1 and max(ages) >= 3,
              f"Insufficient delayed acknowledgements for P{row.seat} mask {mask}")
        proof.append(dict(mask=mask, distinct=len(ticks), first=ticks[0], last=ticks[-1],
                          release=groups[index+1][1][0][0], source_age_ticks=[min(ages), max(ages)],
                          newer_sent=max(newer)))
    return proof


def replay_preview(points, corrected, previous, epoch, first, step, continuous, *, airborne=False):
    """Reconstruct the projected offset from independently logged native movement."""
    def limit(x, y):
        scale = .5 / max(.5, abs(x)+abs(y))
        return x*scale, y*scale

    check(continuous in (0,1), "Invalid reconciliation marker")
    x = y = 0.
    for index in range(first,step+1):
        check(index in points and index-1 in points and
              corrected[index][0] == corrected[index-1][0] == epoch,
              "Missing native step or changed motion epoch")
        before, target = points[index]
        base = points[index-1][1]
        dx, dy, dz = (a-b for a,b in zip(before,base))
        hx, hy, hz = (a-b for a,b in zip(target,base))
        check(math.hypot(dx,dy) <= .40001 and abs(dz) <= (.25001 if airborne else .15001) and
              math.hypot(hx,hy) <= .60001 and abs(hz) <= (.50001 if airborne else .15001),
              "Preview crossed a discontinuity")
        if airborne and not corrected[index][4] & 15:
            dx = dy = 0.
        x += dx
        y += dy
    x,y = limit(x,y)
    if continuous:
        check(previous and previous[:2] == (epoch,step-1), "Missing prior visible point")
        cx,cy = previous[2]+dx-hx,previous[3]+dy-hy
        check(cx*x+cy*y >= -1e-6, "Correction reverses intended travel")
        x += cx
        y += cy
    return limit(x*.5,y*.5)


def replay_limit(points, previous, step, projected):
    """Rebuild the late-walk budget from adjacent native placements."""
    px, py = previous[2:4]
    before, target = points[step]
    base = points[step-1][1]
    dx, dy = before[0]-base[0], before[1]-base[1]
    hx, hy = target[0]-base[0], target[1]-base[1]
    x, y = projected
    prior = math.hypot(px, py)
    check(prior and dx*px+dy*py > -1e-6 and dx*x+dy*y > -1e-6, "Invalid walk direction")
    along = (px*hx+py*hy)/prior
    cap = max(.125, min(max(.25, .75*prior), prior+math.hypot(dx, dy)-.5*along))
    share = .25 if along < 0 else .5
    u, v = x+share*hx, y+share*hy
    length = math.hypot(u, v)
    check(length and length >= cap-.00001, "Unnecessary walk limit")
    u, v = u*cap/length-share*hx, v*cap/length-share*hy
    scale = .5/max(.5, abs(u)+abs(v))
    u, v = u*scale, v*scale
    dot, left, old = x*u+y*v, u*u+v*v, x*x+y*y
    check(.00000399 < left <= old+.00001 and dot > 0 and
          dot*dot >= .75*old*left-1e-7 and u*dx+v*dy > -1e-6, "Invalid walk limit")
    return u, v


def replay_commands(points, steps, first, step, projected):
    """Partition independent observations at completed command boundaries."""
    dx, dy = (points[step][0][k]-points[step-1][1][k] for k in (0,1))
    x = y = 0.
    for start, end in zip(steps, steps[1:]+[step]):
        if start < first:
            continue
        check(start < end, "Unmeasured pending command")
        x, y = x*.5, y*.5
        for n in range(start+1, end+1):
            u, v = (points[n][0][k]-points[n-1][1][k] for k in (0,1))
            check(math.hypot(u,v) > .00199 and
                  u*dx+v*dy >= math.sqrt(.75)*math.hypot(u,v)*math.hypot(dx,dy)-1e-7,
                  "Blocked or turning command")
            x += u/(end-start)
            y += v/(end-start)
    a, b = projected
    size, old = math.hypot(x,y), math.hypot(a,b)
    hx, hy = (points[step][1][k]-points[step-1][1][k] for k in (0,1))
    check(a*hx+b*hy <= .00001 and 0 < size <= old+.00001 and x*a+y*b >= math.sqrt(.75)*size*old-1e-7,
          "Invalid command replay")
    x, y = (a+x)*.5, (b+y)*.5
    scale = .5/max(.5, abs(x)+abs(y))
    return x*scale, y*scale


def check_walk_recovery(points, previous, step, projected, elapsed, continuous, anim,
                        mask, held, source, tick, ack, count):
    """Only a newly returned command from the preceding placement can qualify."""
    before, target = points[step]
    base = points[step-1][1]
    dx, dy = before[0]-base[0], before[1]-base[1]
    hx, hy = target[0]-base[0], target[1]-base[1]

    def aligned(x, y):
        return x*hx+y*hy >= math.sqrt(.75)*math.hypot(x,y)*math.hypot(hx,hy)-1e-7

    check(previous and 5 <= elapsed <= 7 and not continuous and
          anim >> 16 == 2 and anim & 65535 and mask == held and
          source == tick-elapsed and 0 < step-ack == count < elapsed and
          (previous[2]+dx-hx)*projected[0]+(previous[3]+dy-hy)*projected[1] <= 1e-6 and
          before[2] == base[2] == target[2] and math.hypot(hx,hy) >= .39999 and
          .09999 <= math.hypot(dx,dy) <= .18001 and
          aligned(*previous[2:4]) and aligned(dx,dy) and aligned(*projected),
          "Invalid walk recovery")


def replay_pace(points, previous, epoch, step, projected, continuous, repeated):
    """Debit forward host motion from the previous displayed point."""
    check(previous and previous[:2] == (epoch,step-1), "Missing pace origin")
    px, py = previous[2:4]
    before, target = points[step]
    base = points[step-1][1]
    dx, dy = before[0]-base[0], before[1]-base[1]
    hx, hy = target[0]-base[0], target[1]-base[1]
    x, y = projected
    size = math.hypot(x,y)
    speed = math.hypot(dx,dy)
    check(size and speed >= .00399 and min(px*x+py*y, dx*x+dy*y) >= -1e-6, "Invalid pace direction")
    if repeated:
        check(continuous and hx == hy == 0, "Invalid repeated run")
    else:
        check((hx or hy) and hx*x+hy*y > -1e-6, "No host progress")
    prior = ((px-hx)*x+(py-hy)*y)/size
    cap = max(prior, .5*speed, min(2.5*speed, prior+(.5 if repeated else 1)*(dx*x+dy*y)/size))
    check(cap+.00099 < size, "Unnecessary pace correction")
    if continuous:
        cap += (size-cap)*.25
    u, v = x/size, y/size
    x, y = u*cap, v*cap
    side = ((py+dy-hy)*u-(px+dx-hx)*v)*.5
    if side*(dy*u-dx*v)>0:
        side = math.copysign(min(abs(side),.5*abs(dy*u-dx*v),size-cap,.5*cap),side)
        x, y = x-v*side, y+u*side
    along = x*dx+y*dy
    needed = (px-hx)*dx+(py-hy)*dy
    check(along > 0, "Invalid pace projection")
    if needed>along:
        x, y = x*needed/along, y*needed/along
    scale = .5/max(.5,abs(x)+abs(y))
    x, y = x*scale, y*scale
    check(math.hypot(x,y) < size-.00049 and x*dx+y*dy>=needed-2e-6, "Invalid pace result")
    return x, y


def replay_taper(points, previous, step, projected, last):
    """Rebuild the crossing or expiry radius from host and guest travel."""
    before, target = points[step]
    base = points[step-1][1]
    dx, dy = before[0]-base[0], before[1]-base[1]
    hx, hy = target[0]-base[0], target[1]-base[1]
    u, v = projected
    size = math.hypot(u,v)
    px, py = previous[2:4]
    crossing = (math.hypot(hx,hy) > .00399 and
                hx*dx+hy*dy <= .5*math.hypot(dx,dy)*math.hypot(hx,hy)+1e-6)
    along = u*dx+v*dy
    check(math.hypot(dx,dy) > .00399 and along > 0 and (last or crossing), "Invalid walk taper")
    if last:
        cap = max(.125,.5*math.hypot(px,py))
    else:
        needed = (px-hx)*dx+(py-hy)*dy
        cap = max(.25,.75*math.hypot(px,py),size*needed/along)
    check(size > cap+.00099, "Unnecessary walk taper")
    return u*cap/size,v*cap/size


def replay_brake(points, corrected, previous, epoch, step):
    """Split only the distance left between the last visible pose and the new host."""
    check(previous and previous[:2] == (epoch, step-1) and step-1 in corrected and
          step in corrected, "Missing brake origin")
    before, target = points[step]
    base = points[step-1][1]
    dx, dy, dz = (a-b for a, b in zip(before, base))
    hx, hy, hz = (a-b for a, b in zip(target, base))
    px, py = previous[2:4]
    x, y = px-hx, py-hy
    along = x*px + y*py
    left, initial = x*x+y*y, px*px+py*py
    check(math.hypot(dx, dy) <= .40001 and math.hypot(hx, hy) <= .60001 and
          max(abs(dz), abs(hz)) <= .15001 and .00000399 < left <= initial+.00001 and
          along > 0 and along*along >= .75*left*initial-1e-7 and dx*x+dy*y > -1e-7,
          "Release moved away, overshot or crossed a discontinuity")
    return x*.5, y*.5


def replay_burst(row, keys, targets, history, corrected, points, writes, epoch, tick, step, seq, ack):
    from struct import pack, unpack
    old, now = corrected.get(step-1), corrected.get(step)
    seat = row.seat
    check(old and now and old[0] == epoch and old[2] == seat and
          now[:4] == (epoch, tick, seat, seq) and not old[5] and not now[5] and
          3 <= tick-old[1] <= 6 and old[3] == row.readbacks.get(old[1]) and
          seq == row.readbacks.get(tick) and
          history.get((epoch,seq)) == ack and ack < step <= ack+12, "Invalid burst anchor")
    mask = old[4]
    first = prior = None
    for t in range(old[1],tick+1):
        anim = keys[t][seat+7]
        held = keys[t][seat-1]
        receipt = row.readbacks.get(t)
        check(anim >> 16 == 2 and anim & 65535 and held in (0,mask) and
              held < 16 and held & 3 != 3 and held & 12 != 12 and
              (epoch,receipt) in history and row.sent[epoch,receipt][0] == held and
              (t,seat) in targets, "Invalid burst frame")
        mask = held
        point = unpack("=fff",targets[t,seat])
        if prior:
            dx, dy = point[0]-prior[0], point[1]-prior[1]
            length = math.hypot(dx,dy)
            first = first or (dx,dy)
            check(point[2] == prior[2] and .099999 <= length <= .180001 and
                  dx*first[0]+dy*first[1] >= math.sqrt(.94)*length*math.hypot(*first)-1e-7,
                  "Invalid burst path")
        prior = point
    newest, pending = writes[step]
    check(newest-seq == pending <= 32, "Invalid burst history")
    for n in range(seq+1,newest+1):
        held = row.sent.get((epoch,n),(None,))[0]
        check(held in (0,mask), "Invalid burst command")
        mask = held
    before = unpack("=fff",pack("=fff",*points[step][0]))
    base = unpack("=fff",targets[old[1],seat])
    u,v = before[0]-base[0], before[1]-base[1]
    speed = math.hypot(u,v)
    check(before[2] == base[2] and speed <= .062501 and
          u*dx+v*dy >= math.sqrt(.75)*length*speed-1e-7, "Invalid burst coast")
    debit = min(.5*length,.75*(.18-length))
    check(debit >= .003999, "Invalid burst budget")
    scale = -debit/length
    return dx*scale, dy*scale


def audit_preview(logs, row, pulses, *, world=None, keys=None):
    """Cross-check visual lead against independently verified guest files.

    PRESENT is a camera or viewport call and its exact transform restoration.
    No rendered image or gameplay-state replay is inferred from this evidence.
    """
    prefix = f"client-{row.client}"
    history = {}
    for line in read(logs / f"{prefix}.history.log").splitlines():
        seq, _, _, step, _, epoch, *_ = map(int, line.split()[1:])
        history[epoch, seq] = step
    corrected, points, writes = {}, {}, {}
    for line in read(logs / f"{prefix}.correction.log").splitlines():
        fields = line.split()
        epoch, tick, step, seat, seq, host, local, newest, pending, riding = map(int, fields[1:11])
        target, after = fields[14:17], fields[17:20]
        if not riding and target == after:
            writes[step] = newest, pending
            corrected[step] = (epoch, tick, seat, seq, host, local)
            points[step] = tuple(map(float,fields[11:14])), tuple(map(float,target))
    lines = read(logs / f"{prefix}.preview.log").splitlines()
    # Morb_00 can start with a short native fall before the first steering
    # pulse. Audit these against the same journals as a deliberate jump.
    air = None
    if world and any(line.startswith("AIR_") for line in lines):
        from view.air_preview import audit_air
        air = audit_air(world, logs, row, keys, require_jump=False)
    before_camera, before_viewport, presented = set(), set(), set()
    camera = viewport = last_step = 0
    peak = 0.
    early = False
    previous = None
    replayed = rebased = receipts = 0
    brakes, brake_pairs = 0, set()
    targets = None
    bursts = set()
    braking = False
    max_error = 0.
    for line in lines:
        kind, *fields = line.split()
        if air and kind in ("AIR_PREVIEW", "AIR_PRESENT"):
            previous = None
            continue
        tapered = kind == "PREVIEW" and len(fields) in (13,14,15,16) and fields[-1] == "TAPER"
        if tapered:
            fields.pop()
        paced = kind == "PREVIEW" and len(fields) in (13,14,15) and fields[-1] == "PACE"
        if paced:
            fields.pop()
        commands = kind == "PREVIEW" and len(fields) in (13,14) and fields[-1] == "REPLAY"
        if commands:
            fields.pop()
        limited = kind == "PREVIEW" and len(fields) == 13 and fields[-1] == "LIMIT"
        if limited:
            fields.pop()
        if kind == "PREVIEW" and len(fields) in (11,12):
            braking = False
            epoch, tick, step, seat, seq, ack, mask, count, first = map(int, fields[:9])
            x, y = map(float, fields[9:11])
            pulse = next((p for p in pulses if p["mask"] == mask), None)
            actual = corrected.get(step)
            check(pulse and actual and step > last_step and seat == row.seat and
                  actual == (epoch, tick, seat, seq, row.sent[epoch, seq][0], mask) and
                  history.get((epoch, seq)) == ack and ack < first <= step <= ack + 12 and
                  step-first+1 == count and .001 <= math.hypot(x, y) <= .500001,
                  f"Unverified preview on P{row.seat} at step {step}")
            if len(fields) == 12:
                continuous = int(fields[-1])
                expected = replay_preview(points, corrected, previous, epoch, first, step, continuous)
                if limited or commands or tapered:
                    newest, pending = writes[step]
                    held, source, queued = row.sent[epoch, seq]
                    spans = []
                    check(continuous and (step-ack > 6 or not (limited or commands)) and
                          mask and held in (0, mask) and
                          0 < pending == newest-seq <= 32 and
                          all(corrected[n][5] == mask for n in range(first, step+1)),
                          "Invalid delayed walk")
                    for j in range(seq+1, newest+1):
                        command, tick_sent, captured = row.sent.get((epoch,j), (None,0,0))
                        check((command == mask or (not commands and command == held == 0)) and
                              source <= tick_sent <= tick and queued < captured <= step,
                              "Invalid pending walk")
                        spans.append(captured)
                        held, source, queued = command, tick_sent, captured
                    check(held == mask, "Missing pending walk")
                if limited:
                    expected = replay_limit(points, previous, step, expected)
                if commands:
                    check(step-ack == 12 and pending >= 2 and mask < 16 and mask & 3 != 3 and mask & 12 != 12,
                          "Invalid command history")
                    if keys is not None:
                        anim = keys[tick][seat+7]
                        check(anim & 65535 and anim >> 16 in (0,1,2,3,12,159), "Invalid command clip")
                    expected = replay_commands(points, spans, first, step, expected)
                if paced:
                    combined = actual[4] | mask
                    elapsed = tick-corrected[step-1][1]
                    if elapsed > 4:
                        check(keys is not None and tick in keys and
                              all(corrected[n][5] == mask for n in range(first,step+1)),
                              "Missing recovery clip or interrupted run")
                        check_walk_recovery(points, previous, step, expected, elapsed, continuous,
                                            keys[tick][seat+7], mask, actual[4], row.sent[epoch,seq][1],
                                            tick, ack, count)
                    else:
                        check(elapsed >= 0, "Invalid pace interval")
                    repeated = not elapsed
                    check(count >= 2 and actual[4] and mask and combined < 16 and
                          combined & 3 != 3 and combined & 12 != 12, "Invalid pace history")
                    if keys is not None:
                        anim = keys[tick][seat+7]
                        check(anim & 65535 and anim >> 16 in ((2,) if repeated else (0,1,2,3,12,159)),
                              "Invalid pace clip")
                    expected = replay_pace(points, previous, epoch, step, expected, continuous, repeated)
                if tapered:
                    check(count >= 2 and mask < 16 and mask & 3 != 3 and mask & 12 != 12,
                          "Invalid taper history")
                    if keys is not None:
                        anim = keys[tick][seat+7]
                        check(anim & 65535 and anim >> 16 in (0,1,2,3,12,159), "Invalid taper clip")
                    last = step-ack == 12 and pending >= 2 and tick-row.sent[epoch,seq][1] >= 9
                    expected = replay_taper(points, previous, step, expected, last)
                error = math.dist(expected,(x,y))
                check(error <= .0002, f"Bad reconciliation on P{seat} at step {step}")
                replayed += 1
                rebased += continuous
                receipts += int(bool(continuous and previous[4] != seq))
                max_error = max(max_error,error)
                previous = epoch,step,x,y,seq
            else:
                previous = None
            last_step, early = step, tick < pulse["first"]
            camera_seen = False
            peak = max(peak, math.hypot(x, y))
        elif kind == "BURST" and len(fields) == 8:
            epoch, tick, step, seat, seq, ack = map(int, fields[:6])
            x, y = map(float, fields[6:])
            check(world and keys and seat == row.seat and step > last_step+1 and
                  0 < math.hypot(x,y) <= .054001, "Unverified burst")
            if targets is None:
                if __package__:
                    from .input_samples import _targets
                else:
                    from input_samples import _targets
                targets = _targets(world)
            expected = replay_burst(row, keys, targets, history, corrected, points, writes,
                                    epoch, tick, step, seq, ack)
            error = math.dist(expected,(x,y))
            check(error <= .0002, f"Bad burst correction on P{seat} at step {step}")
            max_error = max(max_error,error)
            bursts.add(step)
            previous = None
            last_step, early, camera_seen, braking = step, False, False, False
        elif kind == "BRAKE" and len(fields) == 8:
            epoch, tick, step, seat, seq, ack = map(int, fields[:6])
            x, y = map(float, fields[6:])
            old = corrected.get(step-1)
            check(previous and old and seat == row.seat and old[5] and
                  corrected.get(step) == (epoch, tick, seat, seq, old[5], 0) and
                  history.get((epoch, seq)) == ack and ack < step <= ack+12 and
                  row.sent[epoch, seq][0] == old[5] and .001 <= math.hypot(x, y) <= .250001,
                  f"Unverified release on P{row.seat} at step {step}")
            expected = replay_brake(points, corrected, previous, epoch, step)
            error = math.dist(expected, (x, y))
            check(error <= .0002, f"Bad braking correction on P{seat} at step {step}")
            max_error = max(max_error, error)
            brakes += 1
            previous = None
            braking = True
            last_step, early, camera_seen = step, False, False
        elif kind == "PRESENT" and len(fields) == 5:
            render, step = map(int, fields[:2])
            dx, dy = map(float, fields[2:4])
            check(last_step and step == last_step and render in (1, 2) and fields[4] == "1"
                  and math.hypot(dx-x, dy-y) < .001 and math.hypot(dx, dy) > 0,
                  f"Preview draw or restoration failed on P{row.seat} at step {step}")
            if render == 1:
                camera += 1
                camera_seen = True
                if early:
                    before_camera.add(mask)
            else:
                viewport += 1
                if braking and camera_seen:
                    brake_pairs.add(step)
                if early:
                    before_viewport.add(mask)
                    if camera_seen:
                        presented.add(mask)
        else:
            raise RuntimeError(f"Malformed preview evidence on P{row.seat}")
    releases = []
    for i, p in enumerate(pulses):
        end = pulses[i+1]["first"] if i+1 < len(pulses) else math.inf
        if any(p["release"] <= tick < end and not host and not local and step not in bursts
               for step, (_, tick, _, _, host, local) in corrected.items()):
            releases.append(p["mask"])
    return dict(camera=camera, viewport=viewport, peak_units=peak,
                brakes=brakes, brake_pairs=len(brake_pairs), bursts=len(bursts),
                air=air,
                replayed=replayed, rebased=rebased, changed_receipts=receipts,
                max_replay_error=max_error,
                before_ack_camera=sorted(before_camera), before_ack_viewport=sorted(before_viewport),
                same_step_before_ack=sorted(presented), neutral_restored=releases)


def require_preview(data):
    for seat, report in data["seats"].items():
        proof = report["preview"]
        if proof["replayed"]:
            check(proof["rebased"] > 0, f"No continuous reconciliation on P{seat}")
        check(set(proof["same_step_before_ack"]) & set(proof["neutral_restored"]),
              f"Missing pre-acknowledgement camera, viewport or release on P{seat}")


def audit_jitter(logs, proxies, jump=False):
    if __package__:
        from .flag_sync import samples
        from .input_samples import check_correction, check_history, timelines
    else:
        from flag_sync import samples
        from input_samples import check_correction, check_history, timelines
    world, = logs.glob("*.world.log")
    host = samples(world, host=True, channel=b"SAMPLES")
    keys = samples(world, host=True, channel=b"KEYS")
    history = check_history(world, logs, 2, require_controls=True)
    corrections = check_correction(world, logs, 2, require_controls=True)
    results = {}
    for row in timelines(host, keys, logs, 2, require_controls=True):
        proxy = proxies[row.client-1]
        check(len(proxy.links) == 1, "Connection changed during jitter exercise")
        link = proxy.links[0]
        check(link.get("timed") and link.get("seat") == row.seat, "Missing timed client or wrong seat")
        for direction in ("host_to_client", "client_to_host"):
            stats = link["delays"][direction]
            check(stats["lines"] >= 8 and stats["min_ms"] == 30 and stats["max_ms"] == 65
                  and stats["max_observed_ms"] >= 30, "Missing bidirectional jitter")
        generation, receipts = audit_link(link, host, keys)
        check(generation == row.generation, "Mismatched input generation")
        if jump:
            from view.air_preview import audit_air
            check(all(receipts.get(t, (None,))[0] == seq for t, seq in row.readbacks.items()),
                  "Missing forwarded jump receipt")
            results[row.seat] = dict(client=row.client, generation=generation, timing=row.metrics,
                                     preview=audit_air(world, logs, row, keys))
            continue
        pulses = jitter_pulses(row, receipts, keys)
        results[row.seat] = dict(client=row.client, generation=generation, timing=row.metrics,
                                 pulses=pulses, preview=audit_preview(logs, row, pulses,
                                                                    world=world, keys=keys))
        remote=logs / f"client-{row.client}.remote.log"
        if remote.is_file():
            if __package__:
                from .remote_motion import replay
            else:
                from remote_motion import replay
            results[row.seat]["remote"] = replay(world,remote,3-row.seat)
    return dict(delays_ms=DelayedReader.DELAYS_MS, seats=results,
                history=history, corrections=corrections)


def launch(folder, port, env, samples=False, jitter_logs=None, jump=False):
    folder.mkdir()
    script = (ROOT / "menu/join.txt").read_text().split("# Type")[0] + "680 685 DOWN\n"
    for index, digit in enumerate(str(port)):
        t = 720 + index * 10
        script += f"{t} {t+2} 0x{'1234567890'.index(digit)+2:02x}\n"
    keys = folder / "keys.txt"
    script += "800 805 DOWN\n850 855 ENTER\n"
    cfg = dict(env, R2_REGRESS_ADVSET="1", OSO_PACE="1", OSO_PROFILE=str(folder / "profile"),
               OSO_COMMIT_LOG=str(folder / "commit"), OSO_VIEW_LOG=str(folder / "view"))
    if jitter_logs:
        logs, client = jitter_logs
        if jump:
            script += "1420 1438 A\n"
        for start, (direction, _) in zip((1600, 1780) if jump else (1600, 1740), PULSES[client-1]):
            script += f"{start} {start+23} {direction}\n"
            if jump:
                script += f"{start} {start+18} A\n"
        if jump:
            script += "1960 1978 A\n"
        cfg["OSO_INPUT_SAMPLES"] = "1"
        for kind in ("sample", "prediction", "history", "correction", "preview", "remote"):
            cfg[f"OSO_{kind.upper()}_LOG"] = str(logs / f"client-{client}.{kind}.log")
    elif samples:
        cfg.update(OSO_INPUT_SAMPLES="1", OSO_SAMPLE_LOG=str(folder / "samples"))
    keys.write_text(script)
    return sp.Popen([sys.executable, "-B", "runtime.py", "patched", "patched/build/Release/Rayman2.exe",
                     str(folder / "frames"), "--dx6", "--level", "-", "--input", str(keys),
                     "--frames", "2350", "--timeout", "75", "--ini", "LanguageChosen=0"],
                    cwd=ROOT, env=cfg, creationflags=sp.CREATE_NO_WINDOW)


async def main(folder, transfer=False, impairment=False, startup=False, samples=False, jitter=False,
               require_prediction=False, jump=False, require_descent=False):
    evidence = ROOT / "buildlogs/evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    if jump:
        jitter = True
    if jitter:
        samples = impairment = True
    mode = "jump" if jump else "jitter" if jitter else "rejoin"
    report = Path(tempfile.mkdtemp(prefix=mode+"-", dir=str(evidence))) / (mode+".json")
    print(mode.capitalize()+" evidence:", report, flush=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    target = "Water_10" if transfer else "Morb_00"
    host_env = dict(env, OSO_TEST_LEVEL_NEXT=target) if transfer else env
    save, stop, log = folder / "progress.json", folder / "stop", folder / "host.log"
    clients, proxies, servers = [], [], []
    logs = report.parent if jitter else folder / "capture"
    capture = ["--record-world", "--trace-dir", str(logs)] if samples else []
    with log.open("wb") as stream:
        host = sp.Popen([sys.executable, "-B", "net/host.py", "--campaign", str(save),
                         "--frames", "2900", "--port", "0", "--players", "2", *capture,
                         "--stop-file", str(stop)], cwd=ROOT, env=host_env, stdout=stream,
                        stderr=sp.STDOUT, creationflags=sp.CREATE_NO_WINDOW)
    try:
        async def exercise():
            while True:
                ready = re.search(r"^READY (\d+)\s*$", read(log), re.M)
                if ready:
                    break
                check(host.poll() is None, "Host exited before READY")
                await asyncio.sleep(.1)
            for i in range(2):
                proxy = Proxy(int(ready[1]), log if transfer and i == 0 else None, impairment, i * 2,
                              startup=startup and i == 0, samples=samples)
                proxies.append(proxy)
                server = await asyncio.start_server(proxy.accept, LOCAL, 0)
                servers.append(server)
                clients.append(launch(folder / str(i), server.sockets[0].getsockname()[1], env, samples,
                                      (logs, i+1) if jitter else None, jump))
            victim, steady = proxies
            while True:
                check(host.poll() is None and all(p.poll() is None for p in clients),
                      "A process exited before the initial paired commits")
                a, b = commits(folder / "0"), commits(folder / "1")
                if startup:
                    if (victim.links and victim.links[0].get("held", 0) >= 3 and
                            steady.links and steady.links[0].get("token")):
                        break
                elif len(a) >= 4 and len(b) >= 4 and (not transfer or a[-1][0] >= 75):
                    break
                await asyncio.sleep(.1)
            first, peer = victim.links[0], steady.links[0]
            if startup:
                check(not a and not b and first["tick"] == peer["tick"] == 0,
                      "Startup disconnect occurred after first host frame")
            else:
                check(a[-1][2] == b[-1][2] == "Morb_00", "Missed initial map")
            check(first.get("token") and {first["seat"], peer["seat"]} == {1, 2}, "Missing lease")
            cut = first["tick"]
            uninterrupted = peer["tick"]
            if not jitter:
                victim.event(first, "forced disconnect")
                first["socket"].transport.abort()
            while any(p.poll() is None for p in clients):
                check(host.poll() is None, "Host stopped during recovery")
                await asyncio.sleep(.2)
            check(all(p.returncode == 0 for p in clients), "Client process failed")
            if jitter:
                progress = json.loads(save.read_text())
                check(progress["level"] == target and progress["revision"] == 1, "Unexpected campaign change")
                for i, link in enumerate((first, peer)):
                    rows = commits(folder / str(i))
                    check(rows and all(r[1:] == (link["seat"], target, 0) for r in rows),
                          "Changed seat, level or connection during jitter exercise")
                    check(read(folder / str(i) / "frames").count(f" mode=9 lvl={target} ") > 20,
                          "Missing native gameplay during jitter exercise")
                return
            restored = [link for link in victim.links[1:] if link.get("seat")]
            check(len(restored) == 1 and len(steady.links) == 1 and restored[0] is victim.links[-1],
                  f"Unexpected connections: victim attempts={len(victim.links)}, "
                  f"assigned after loss={len(restored)}, steady attempts={len(steady.links)}")
            new = restored[0]
            check(new.get("seat") == first["seat"] and new.get("proof") == first["token"] and
                  new.get("token") and new["token"] != first["token"], "Lease restoration failed")
            if impairment:
                for link in (first, new, peer):
                    for direction, stats in link["delays"].items():
                        if startup and link is first and direction == "host_to_client":
                            # The lobby only emits ID, token, roster and pause.
                            check(stats["lines"] >= 3 and 30 <= stats["min_ms"] <= stats["max_ms"] <= 65,
                                  "Missing startup delay")
                            continue
                        check(stats["lines"] >= 8 and stats["min_ms"] == 30 and stats["max_ms"] == 65,
                              "Incomplete bidirectional delay exercise")
            a, b = commits(folder / "0"), commits(folder / "1")
            recovered = [t for t, seat, level, r in a
                         if r and seat == first["seat"] and level == target and t > cut]
            check(len(recovered) == 1 and a[-1][0] > recovered[0] + 30, "No sustained native recovery")
            check(b and (not startup or a[0][0] == recovered[0]), "Missing initial commits")
            check(a[-1][0] >= b[-1][0] - 240, "Recovered client exhausted its frame budget early")
            victim.event(new, "native resume confirmed")
            check((startup or any(uninterrupted < t < recovered[0] for t, _, _, _ in b)) and
                  b[-1][0] > recovered[0] and not any(row[3] for row in b), "Other client stalled")
            progress = json.loads(save.read_text())
            check(progress["level"] == target and progress["revision"] == (2 if transfer else 1),
                  "Unexpected campaign change")
            for i, rows in enumerate((a, b)):
                frames = read(folder / str(i) / "frames")
                check(rows[-1][2] == target and frames.count(f" mode=9 lvl={target} ") > 20,
                      f"Client {i} did not play on {target}")
            return first["seat"], cut, recovered[0], b[-1][0]

        result = await asyncio.wait_for(exercise(), 95)
    finally:
        stop.touch()
        for server in servers:
            server.close()
            await server.wait_closed()
        for proxy in proxies:
            await proxy.close()
        report.write_text(json.dumps({
            "target": target,
            "startup": startup,
            "impairment": impairment,
            "proxies": [proxy.report() for proxy in proxies],
            "commits": [commits(folder / str(i)) for i in range(len(clients))],
            "playing_frames": [{name: read(folder / str(i) / "frames").count(f" mode=9 lvl={name} ")
                                for name in ("Morb_00", "Water_10")} for i in range(len(clients))],
            "clients": [p.poll() for p in clients]
        }, indent=2))
        for _ in range(140):
            if all(p.poll() is not None for p in [host] + clients):
                break
            await asyncio.sleep(.1)
        for process in [host] + clients:
            if process.poll() is None:
                sp.run(["taskkill.exe", "/PID", str(process.pid), "/T", "/F"],
                       timeout=5, check=False, creationflags=sp.CREATE_NO_WINDOW)
                process.wait(timeout=3)
    check(host.returncode == 0, "Host did not stop cleanly")
    if jitter:
        data = json.loads(report.read_text())
        data[mode] = audit_jitter(logs, proxies, jump)
        if jump:
            data["native_sha256"] = sha256((ROOT / "patched/build/Release/Rayman2.exe").read_bytes()).hexdigest()
        report.write_text(json.dumps(data, indent=2))
        if require_descent:
            for seat, result in data["jump"]["seats"].items():
                check(result["preview"]["fall_pairs"] >= 1,
                      f"No descending camera and viewport pair on P{seat}")
        if require_prediction:
            require_preview(data["jitter"])
        print("PASS delayed native", "jumps" if jump else "controls", data[mode], flush=True)
        return
    if samples:
        data = json.loads(report.read_text())
        data["samples"] = audit_samples(folder, proxies, result[1], startup)
        report.write_text(json.dumps(data, indent=2))
        print("Input readbacks", data["samples"], flush=True)
    print("PASS rejoin seat=%d cut=%d resumed=%d other=%d" % result, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    when = parser.add_mutually_exclusive_group()
    when.add_argument("--transfer", action="store_true", help="Disconnect across a forced map change")
    when.add_argument("--startup", action="store_true", help="Drop the claimed seat before the first host frame")
    when.add_argument("--jitter-controls", action="store_true",
                      help="Measure two guests' steering through 30-65 ms delays without disconnecting")
    when.add_argument("--jump-preview", action="store_true",
                      help="Check rising camera and viewport offsets during two guests' delayed jumps")
    parser.add_argument("--require-descent", action="store_true",
                        help="Also require both guests to smooth a burst during an ordinary fall")
    parser.add_argument("--require-prediction", action="store_true",
                        help="Require a pre-ACK camera and viewport lead and restoration per guest")
    parser.add_argument("--impairment", action="store_true",
                        help="Apply deterministic 30-65 ms one-way delay and jitter to both peers")
    parser.add_argument("--samples", action="store_true",
                        help="Verify native input acknowledgements on each side of the disconnect")
    args = parser.parse_args()
    if args.require_prediction and not args.jitter_controls:
        parser.error("--require-prediction needs --jitter-controls")
    if args.require_descent and not args.jump_preview:
        parser.error("--require-descent needs --jump-preview")
    check(os.name == "nt", "Windows native build required")
    with tempfile.TemporaryDirectory(prefix="oso-rejoin-") as directory:
        asyncio.run(main(Path(directory), args.transfer, args.impairment, args.startup, args.samples,
                         args.jitter_controls, args.require_prediction, args.jump_preview,
                         args.require_descent))
