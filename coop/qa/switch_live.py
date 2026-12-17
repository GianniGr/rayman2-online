"""Observe the Morb_20 switch route without treating proximity as activation."""
import math

if __package__:
    from .projectile_heading import bearing, facing, error, trajectories
else:
    from projectile_heading import bearing, facing, error, trajectories

ACTOR = ["28", "interrupteur", "OLD_interrupteu"]


def active_switch(world):
    """Check a WORLD payload (without kind and tick) for the published Boolean."""
    if len(world) < 4 or world[3] != "0" or world[2] != str(len(world) - 4):
        return False
    for item in world[4:]:
        fields = item.split(",")
        if fields[:3] == ACTOR and len(fields) == 10:
            return int(fields[9]) & 3 == 3
    return False


def rows(path):
    with path.open(encoding="ascii") as stream:
        for line in stream:
            if line.strip():
                yield line.split()


def observe(logs, world, feedback=False):
    """Align the P2 input, native AI and complete WORLD records by LEVEL."""
    # A wipe can open a second host visit with native ticks starting at 1.
    # Trace stems are chronological. Scope all observations to the initial run.
    trace = min(logs.glob("*.trace"))
    interactions = trace.with_suffix(".interaction.log")
    movement = trace.with_suffix(".movement.log")
    wire = {int(r[2]): int(r[1]) for r in rows(interactions)
            if r[0] == "LEVEL" and r[3] == "Morb_20"}
    keys, hero, actor = {}, {}, {}
    buttons, doors, fans = {}, set(), set()
    for r in rows(world):
        tick = int(r[1])
        if r[0] == "KEYS":
            keys[tick] = int(r[3])
        elif r[0] == "STATE":
            hero[tick] = list(map(float, r[6:9]))
        elif r[0] == "WORLD" and r[5] == "0":
            for entry in r[6:]:
                fields = entry.split(",")
                if fields[:3] == ACTOR:
                    actor[tick] = list(map(float, fields[6:9]))
                    if len(fields)==10 and int(fields[9]) & 1:
                        buttons[tick] = (int(fields[9]) >> 1) & 1
                elif fields[:3] == ["19","porte","OLD_porte"]:
                    doors.add(tick)
                elif fields[:3] == ["15","helice","OLD_helice"]:
                    fans.add(tick)
    inputs, leases = {}, {}
    for r in rows(movement):
        if r[0] == "MOVE1" and r[2] == "2" and r[4] == "Morb_20":
            tick = int(r[1])
            requested, bound, active = map(int, r[5:8])
            if requested == active == keys.get(wire.get(tick)) and not active & ~bound:
                leases[tick] = int(r[3])
                inputs[tick] = active

    def pressed(bit, after):
        return [t for t, mask in inputs.items() if t >= after and mask & bit
                and t-1 in inputs and leases[t] == leases[t-1] != 0 and not inputs[t-1] & bit]

    turns = pressed(8, 1)
    # The jump begins ten client frames before the diagonal turn.
    start = 530 if feedback else turns[0]-24 if turns else None
    jumps = pressed(16, start) if start is not None else []
    fire = pressed(32, max(530 if feedback else turns[0], jumps[0])) if jumps else []
    distances = []
    for t, w in wire.items():
        if w in actor and w in hero and (feedback or not turns or t >= turns[0]):
            delta = [a-b for a, b in zip(actor[w], hero[w])]
            distances.append((round(math.hypot(*delta), 3), t, [round(v, 3) for v in delta]))
    shots = logs/"shot.log"
    launches, closest = [], []
    tracks = trajectories(logs) if feedback and len(list(logs.glob("*.pool.log")))==1 else {}
    if fire and shots.exists():
        started = False
        for r in rows(shots):
            if r[1] == "Menu" and started:
                break  # New host process appends to the same diagnostic file.
            if r[1] != "Morb_20":
                continue
            started = True
            t = int(r[2])
            if (t >= fire[0] and r[3] == "ALLOC" and r[7] == "2" and r[9] == "1"
                    and int(r[8]) == leases.get(t) and wire.get(t) in actor):
                launches.append(t)
                points = tracks.get((int(r[4]), wire[t]), [])
                gaps = [(round(math.dist(point, actor[w]), 3), w) for w, point in points if w in actor]
                if gaps:
                    closest.append(min(gaps))

    # Startup edges (1->5->2), culling flags and launch traces alone do not
    # establish a switch hit. Keep even a correlated edge for manual review.
    def relevant(r):
        return fire and int(r[1]) >= fire[0] and wire.get(int(r[1])) in actor

    edges = [r for r in rows(trace) if r[0] == "EDGE" and
             r[2:6] == ["Morb_20", "28", "20", "22"] and relevant(r)]
    door_edges = [int(r[1]) for r in rows(trace) if r[0]=="EDGE" and
                  r[2:]==["Morb_20","19","16","18","0","3","4"] and wire.get(int(r[1])) in doors]
    fan_edges = [int(r[1]) for r in rows(trace) if r[0]=="EDGE" and
                 r[2:]==["Morb_20","15","12","14","0","1","2"] and wire.get(int(r[1])) in fans]
    typed = [r for r in rows(interactions) if r[0] == "BOOL" and
             r[2] == ":".join(["Morb_20"]+ACTOR) and relevant(r)]
    watch = trace.with_suffix(".trace.ai")
    hits, blocked, passed, changed = [], [], [], []
    if watch.exists() and launches:
        calls = list(rows(watch))
        for i, r in enumerate(calls):
            t = int(r[1])
            if (r[0] != "Morb_20" or r[2] != "28" or t < launches[0] or wire.get(t) not in actor
                    or r[4:] != ["eCond_HitByCollider","1"]):
                continue
            hits.append(t)
            # Only call the condition blocked when the exact same actor, rule
            # and tick produced the complete negated custom-bit sequence.
            gate = [["eCond_IsCustomBitSet","1"],["eCond_Not","0"],["eCond_Et","0"]]
            if calls[i+1:i+4] == [r[:4]+event for event in gate]:
                blocked.append(t)
            accepted = [["eCond_IsCustomBitSet","0"],["eCond_Not","1"],["eCond_Et","1"]]
            if calls[i+1:i+4] == [r[:4]+event for event in accepted]:
                passed.append(t)
                if (r[:4]+["eProc_ForceDesactivationZDE","-1"] in calls[i+4:i+16] and
                        r[:4]+["eProc_ChangeAction","-1"] in calls[i+4:i+16]):
                    changed.append(t)
    bit_log = logs/"switch-bits.log"
    bits = []
    # The diagnostic side file appends across launches, so reject ambiguous
    # native tick numbers after a wipe. Routine runs work without the hook.
    if bit_log.exists() and len(list(logs.glob("*.trace"))) == 1:
        for r in rows(bit_log):
            if r[:2] != ["SWBIT","Morb_20"] or r[3] != "28" or int(r[2]) not in hits:
                continue
            target,family,model,bit,mask,flags,value = map(int,r[4:])
            if not (1 <= bit <= 32 and mask == 1 << (bit-1) and value == bool(flags & mask)):
                raise ValueError(f"Inconsistent bit result at {r[2]}")
            bits.append(dict(tick=int(r[2]),target=target,family=family,model=model,
                             bit=bit,mask=mask,flags=flags,result=value))
    impacts = []
    # engine_trace rotates the impact channel with each native visit. Accept
    # the original session-wide filename only for unrotated recordings.
    audit = trace.with_suffix(".impact.log") if any(logs.glob("*.impact.log")) else logs/"impact.log"
    if audit.exists() and len(list(logs.glob("*.trace"))) == 1:
        for r in rows(audit):
            if (r[:2] == ["IMPACT","Morb_20"] and r[3:6] == ["28","20","22"]
                    and r[6] in ("SWRITE","SREAD","SIGHT")):
                impacts.append(dict(tick=int(r[2]),event=r[6],priority=int(r[7]),
                                    owner=int(r[8]),verified=int(r[9])))
    activations = []
    for t in changed:
        # The switch does not read MainActor. Attribute its Boolean to the
        # actual verified collider owner, never to the nearest avatar.
        if not any(int(r[1])==t and r[3:6]==["6","0","1"] for r in typed):
            continue
        if bits and not any(b["tick"]==t and b["target"]==28 and b["mask"]==2048 for b in bits):
            continue
        writes = [r for r in impacts if r["event"]=="SWRITE" and 0<=t-r["tick"]<=4]
        if not writes:
            continue
        last = writes[-1]
        if (last["owner"]!=2 or last["verified"]!=1 or not last["priority"] or
                not any(shot<=last["tick"] and leases.get(shot)==leases.get(t) for shot in launches)):
            continue
        if [r["event"] for r in impacts if r["tick"]==t and r["owner"]==2 and
                r["verified"]==1 and r["priority"]==last["priority"] and
                r["event"]!="SWRITE"] != ["SREAD","SIGHT"]:
            continue
        w = wire[t]
        activations.append(dict(tick=t, wire_tick=w, before=buttons.get(w-1), after=buttons.get(w)))
    status = "candidate" if edges or typed else "unconfirmed"
    if hits and not edges and not typed:
        status = "blocked" if blocked == hits else "collision_only"
    return dict(status=status, collider_ticks=hits, blocked_ticks=blocked, switch_bits=bits,
                activations=activations, door_edges=door_edges, fan_edges=fan_edges,
                passed_ticks=passed, switch_impacts=impacts, projectile_distance_tick=closest,
                p2_right=turns, p2_jump=jumps, p2_space=fire, p2_alloc=launches,
                nearest_distance_tick_delta=min(distances, default=None),
                actor_edges=edges, typed_edges=typed)


def verify_hit(result):
    """Return the exact wire tick of the P2 switch event, failing closed."""
    if len(result["activations"]) != 1:
        raise ValueError("Expected one owned hit, accepted native rule and switch Boolean transition")
    hit = result["activations"][0]
    if (hit["before"],hit["after"]) != (0,1):
        raise ValueError("Switch Boolean was not published across complete consecutive WORLD snapshots")
    if not any(0 < t-hit["tick"] <= 4 for t in result["door_edges"]):
        raise ValueError("Linked door 19 did not leave its waiting rule")
    return hit["wire_tick"]


# Counterclockwise relative to the camera. The native yaw is the first
# basis axis. facing() converts it to the hero's actual forward direction.
DIRECTIONS = (1, 5, 4, 6, 2, 10, 8, 9)


class Pilot:
    """Only steer through the usual key masks. P1 stops after the approach."""
    def __init__(self):
        self.last = self.fire = -100
        self.jump = 544
        self.move = 1

    def commands(self, t, row, yaw):
        if not row or not yaw or t < 90:
            return 0, 0
        hero, target = row[4:6]
        aim = bearing(hero, target)
        if aim is None:
            return 0, 0
        distance = math.dist(hero[:2], target[:2])
        if t < 565:
            # Follow the entry path and clear the initial ledges.
            jump = any(0 <= t-n < 12 for n in (160,240,320,423,544))
            return (17,17) if jump else (1,1)
        if t-self.fire < 68:
            # Stay facing the switch throughout the jump. Launch latency was
            # six ticks on the recorded approach. The native jump peaks at 30.
            age = t-self.fire
            return 0, 16 if age < 11 else 32 if 11 <= age < 24 else 0
        heading = facing(yaw)
        if distance <= 15 and error(heading, aim) < 14 and t-self.jump >= 70:
            self.fire = self.last = t
            return 0,16
        if t-self.last >= 14:
            # Re-estimate camera orientation from the actual held direction,
            # after allowing time for the native actor to finish turning.
            direction = row[1] & 15
            if direction in DIRECTIONS:
                self.move = direction
            # The direct line from the eastern approach goes over a lip
            # near (-19299,3824). Take the inside line before jumping.
            # Firing above still uses the real switch and native facing.
            steer = aim
            if 15 < distance < 20 and -19304 < hero[0] < -19297 and 3816 < hero[1] < 3825:
                steer = bearing(hero,(-19301.5,3827.3))
            offset = (steer-heading+180)%360-180
            steps = round(offset/45)
            if not steps and distance < 15 and abs(offset) >= 14:
                steps = 1 if offset > 0 else -1
            self.move = DIRECTIONS[(DIRECTIONS.index(self.move)+steps)%8]
            self.last = t
        # A travel jump just outside firing range leaves P2 committed for
        # another 70 ticks, enough to run over the ledge. Keep the final
        # approach on foot so the next aligned frame can start a jump shot.
        if distance > 20 and t-self.jump >= 83 and t-self.fire >= 83:
            self.jump = t
        return 0, self.move | (16 if t-self.jump < 11 else 0)


async def feedback_route(logs, folder, players=2, on_connected=None, on_late=None, after_hit=None):
    """Pilot P2 on snapshots. Native guests can join at startup or after the switch hit."""
    import asyncio
    from types import SimpleNamespace
    from qa.p2_combat_live import Client, host, sample, receive

    if players not in (2,4) or (players==4 and not on_connected):
        raise ValueError("Four-seat route requires a native guest launcher")
    if on_late is not None and (players != 2 or on_connected is not None):
        raise ValueError("Late P3 requires only P1 and P2 at startup")
    active = (1 << players) - 1
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=players,
                           capacity=3 if on_late is not None else players, level="Morb_20",
                           campaign=folder/"campaign.json", trace_dir=logs,
                           frames=2350 if on_late is not None else 1250,
                           persistent=True, pause_budget=0, record_world=True)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(folder,args,closed))
    peers, frames, pilot = [], {}, Pilot()
    first = heartbeat = None

    async def keepalive():
        while True:
            await asyncio.sleep(.1)
            await asyncio.gather(*(peer.send_extended(0) for peer in peers))

    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before connection")
            await asyncio.sleep(.02)
        for i in (1,2):
            peer = await Client.connect(f"127.0.0.1:{args.port}")
            peers.append(peer)
            if peer.slot != i:
                raise RuntimeError("Unexpected peer allocation")
            peer.writer.write(b"ACTIVE\nKEYS\nDETAILS\n")
            await peer.writer.drain()
            await peer.send_extended(0)
        first = asyncio.create_task(receive(peers[0], frames, tuple(ACTOR), active=active))
        # A cold private host can take longer than the input lease to start,
        # even with only two peers. Keep them active until snapshots arrive.
        heartbeat = asyncio.create_task(keepalive())
        if on_connected:
            await on_connected(args.port)
        late_started = False
        tick, parts, previous, sent = 0, {}, None, 0
        try:
            while not server.done():
                kind, stamp, *values = (await peers[1].receive()).split()
                if heartbeat:
                    heartbeat.cancel()
                    await asyncio.gather(heartbeat, return_exceptions=True)
                    heartbeat = None
                if tick != int(stamp):
                    tick, parts = int(stamp), {}
                parts[kind] = values
                if kind != "WORLD":
                    continue
                row = sample(parts, tuple(ACTOR), active) if values[3]=="0" and int(values[1])>0 else None
                if row and tick in frames and frames[tick] != row:
                    raise RuntimeError(f"Peer discrepancy on tick {tick}")
                if on_late is not None and not late_started and row and active_switch(values):
                    await on_late(args.port)
                    late_started = True
                # Keep the original leases alive without another shot or approach.
                yaw = int(parts["KEYS"][5]) if row else 0
                if late_started:
                    masks = (0, 0)
                elif after_hit is not None and active_switch(values):
                    masks = after_hit(tick, row, yaw)
                else:
                    masks = pilot.commands(tick, row, yaw)
                if masks != previous or tick-sent >= 3:
                    await asyncio.gather(*(p.send_extended(m) for p,m in zip(peers,masks)))
                    previous, sent = masks,tick
        except (ConnectionError, EOFError):
            pass
        await server
        if first.done():
            first.result()
    finally:
        closed.set()
        for task in (heartbeat,first):
            if task:
                task.cancel()
                await asyncio.gather(task, return_exceptions=True)
        for p in peers:
            await p.close()
        if not server.done():
            await server
    world, = logs.glob("*.world.log")
    return observe(logs,world,feedback=True)


if __name__ == "__main__":
    import argparse, asyncio, json, os, sys, tempfile
    from pathlib import Path
    from unittest.mock import patch

    root = Path(__file__).resolve().parents[1]
    sys.path.insert(0,str(root))
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--feedback", action="store_true", required=True,
                        help="Use two loopback peers and steer P2 from live snapshots")
    parser.add_argument("--strict", action="store_true", help="Require a verified P2 switch hit, WORLD change and door rule")
    args = parser.parse_args()
    evidence = root/"buildlogs"/"evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="switch-", dir=evidence))
    print("Evidence", logs, flush=True)
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_AI_WATCH="28", OSO_SHOT_LOG=str(logs/"shot.log"),
               OSO_IMPACT_LOG=str(logs/"impact.log"), OSO_SWITCH_BITS_LOG=str(logs/"switch-bits.log"))
    with tempfile.TemporaryDirectory(prefix="switch-") as work, patch.dict(os.environ,env,clear=True):
        result = asyncio.run(asyncio.wait_for(feedback_route(logs,Path(work)),90))
    (logs/"results.json").write_text(json.dumps(result,indent=2))
    if args.strict:
        print("P2 switch and linked door passed at WORLD",verify_hit(result),flush=True)
    else:
        print("OBSERVATION ONLY",json.dumps(result),flush=True)
