"""Use ordinary P1/P2 controls to seek a fixed barrel on a fresh native host."""
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from net import host
from net.client import Client
from qa.projectile_heading import bearing, error, facing
from qa.switch_live import DIRECTIONS, rows
from world.profiles import require


ROUTE_TARGETS = {
    "Cask_30": "23:tonneau_boum:BNT_TonneauFuse",
    "Cask_10": "42:tonneau_boum:BNT_TonneauFuse",
    "Bast_22": "21:tonneau_boum:BNT_TonneauFuse",
}

# Reproduce the upper approach and east drop observed in rescue-ry9n4sq0,
# then the lower tunnel in rescue-pxte5vyv. Hold each mask until its send tick.
BAST_ENTRY = ((162,0), (536,1), (594,9), (822,8), (933,0), (1049,5), (1123,4),
              (1150,0), (1195,6), (1262,4), (1419,1), (1498,4))
# Entry coordinates from the map, never used to assert a live actor.
BAST_SPAWN = (185.64,-70.30,-47.19)


class Approach:
    """Estimate the camera direction from the facing reached with a held key."""
    def __init__(self, level):
        self.level = level
        self.direction = 1
        self.changed = 0
        self.held = None
        self.turn = None

    def commands(self, tick, hero, yaw, barrel, carrier):
        opening = self.level == "Cask_30"
        # The opening automatically puts the first barrel on P1's module.
        # Release it normally and wait for its flight and native return.
        primary = 32 if opening and 375 <= tick < 382 else 0
        if carrier == 2:
            if self.held is None:
                self.held = tick
            return primary, 32 if 90 <= tick - self.held < 98 else 0
        if self.level == "Bast_22" and self.held is None:
            for end, mask in BAST_ENTRY:
                if tick < end:
                    # Switching early catches the bridge lip. Preserve the
                    # diagonal until P2 clears the east side of the ledge.
                    if end==1123 and hero[0] < 159.15 and hero[2] > -29 and tick < 1065:
                        mask = 5
                    self.changed, self.direction = 1, mask
                    return primary, mask
        if self.held is not None or not yaw or tick < (10 if opening else 85):
            return primary, 0
        if opening and tick < 600:
            # Door 35 shuts behind the opening run at native step 173.
            # Keep P2 centered in the passage until both players are through.
            target = (-16.45, -28.) if hero[1] > -26.5 else (-15., -35.)
            if hero[1] <= -26.5 and math.dist(hero[:2], target) < 1.8:
                return primary, 0
        elif self.level == "Bast_22" and barrel is None:
            target = BAST_SPAWN[:2]
            if math.dist(hero[:2],target) < 1.5:
                return primary, 0
        else:
            if barrel is None or carrier not in (0, 8):
                return primary, 0
            target = barrel[:2]
            # At ~1.5 units the native collision stops forward progress.
            # Release the direction while the hero is still in contact so
            # the stand-and-take action can run without a held movement key.
            if math.dist(hero[:2], target) < 2.1:
                return primary, 0
            if self.level == "Cask_10":
                # Down steers toward the camera. Jump just before passing
                # it and coast briefly to avoid reversing mid-flight.
                if self.turn is None and hero[0] >= -12.85:
                    self.turn = tick
                if self.turn is not None and tick-self.turn < 55:
                    age = tick-self.turn
                    return primary, 18 if age < 6 else 16 if age < 13 else 0
        aim = bearing(hero, target)
        if aim is None or math.dist(hero[:2], target) < .75:
            return primary, 0
        if not self.changed:
            self.changed = tick
        elif tick - self.changed >= 14:
            heading = facing(yaw)
            offset = (aim - heading + 180) % 360 - 180
            if error(aim, heading) > 22.5:
                self.direction = DIRECTIONS[(DIRECTIONS.index(self.direction) + round(offset/45)) % 8]
            self.changed = tick
        return primary, self.direction


def item(world, identity, live_only=True):
    if len(world) >= 4 and world[3] == "0" and world[2] == str(len(world)-4):
        for token in world[4:]:
            actor = token.split(",")
            if actor[:3] == identity and len(actor) in (9,10):
                if live_only and int(actor[3]) & 5 != 4:
                    return None, None
                return tuple(map(float,actor[6:9])), int(actor[9]) >> 4 if len(actor) == 10 else 0
    return None, None


async def through_world(peer, target):
    """Consume opening snapshots up to and including the target WORLD."""
    while True:
        row = await peer.receive()
        if row.startswith("WORLD ") and int(row.split(maxsplit=2)[1]) >= target:
            return row


async def drive(folder, logs, level, identity, on_connected=None, on_held=None, *, leave_primary=None):
    """Reserve P1/P2 first. An optional guest launcher fills P3 and P4."""
    players = 4 if on_connected is not None else 2
    if leave_primary is not None:
        require(level=="Cask_30" and players==2 and on_held is None and 0<leave_primary<231,
                "P1 departure needs the two-player Cask_30 opening")
    expected = [str((1 << players) - 1)]
    # Joining while actor 51 controls the entrance lets the host position
    # P2 at the tunnel handoff. A P2 already running from tick 1 stays behind.
    stagger = level == "Bast_22" and players==2
    args = SimpleNamespace(port=0, bind="127.0.0.1", players=1 if stagger else players, capacity=players,
                           level=level, campaign=folder/"campaign.json", trace_dir=logs,
                           frames={"Cask_30":1100, "Cask_10":900, "Bast_22":1800}[level],
                           persistent=True, pause_budget=0, record_world=True)
    closed = asyncio.Event()
    server = asyncio.create_task(host.session(folder,args,closed))
    peers = []
    pilot = Approach(level)
    heartbeat = None

    async def keepalive():
        while True:
            await asyncio.sleep(.5)
            await asyncio.gather(*(peer.send_extended(0) for peer in peers))

    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before connection")
            await asyncio.sleep(.02)
        for slot in (1,2):
            if stagger and slot==2:
                await through_world(peers[0],15)
            peer = await Client.connect(f"127.0.0.1:{args.port}",
                                        claim=stagger or on_held is not None or leave_primary is not None)
            peers.append(peer)
            require(peer.slot == slot, "Unexpected peer allocation")
            peer.writer.write(b"ACTIVE\nKEYS\nDETAILS\n")
            await peer.send_extended(0)
        if stagger:
            p1,p2 = await asyncio.gather(*(through_world(peer,45) for peer in peers))
            require(p1==p2, "Peers failed to synchronize after tunnel join")
        # A cold native launch can exceed the relay's idle window even
        # when both diagnostic peers are already waiting for frame one.
        heartbeat = asyncio.create_task(keepalive())
        if on_connected is not None:
            await on_connected(args.port)
        tick, parts, previous, sent = 0, {}, None, 0
        try:
            while not server.done():
                frames = await asyncio.gather(*(peer.receive() for peer in peers))
                if heartbeat is not None:
                    heartbeat.cancel()
                    await asyncio.gather(heartbeat,return_exceptions=True)
                    heartbeat = None
                require(frames[0] == frames[-1], "P1 and P2 received different snapshots")
                kind, stamp, *values = frames[-1].split()
                if tick != int(stamp):
                    tick, parts = int(stamp), {}
                parts[kind] = values
                if kind != "WORLD":
                    continue
                if leave_primary is not None and tick>=leave_primary and peers[0].slot==1:
                    await peers.pop(0).leave()
                    expected=["2"]
                masks = (0, 0)
                if parts.get("ACTIVE") == expected and parts["STATE"][3] == "1":
                    hero = tuple(map(float,parts["STATE"][4:7]))
                    point, carrier = item(values,identity)
                    masks = pilot.commands(tick,hero,int(parts["KEYS"][5]),point,carrier)
                    if on_held and carrier == 2 and pilot.held and tick - pilot.held >= 35:
                        await on_held(peers,args.port,tick)
                        break
                if masks != previous or tick-sent >= 3:
                    await asyncio.gather(*(p.send_extended(masks[p.slot-1]) for p in peers))
                    previous, sent = masks,tick
        except (ConnectionError, EOFError):
            pass
        await server
    finally:
        closed.set()
        if heartbeat is not None:
            heartbeat.cancel()
            await asyncio.gather(heartbeat,return_exceptions=True)
        for peer in peers:
            await peer.close()
        if not server.done():
            await server


def observe_route(logs, level, identity):
    world, = logs.glob("*.world.log")
    state, held, release, distances = {}, [], [], []
    life, lease, near = {}, {}, []
    for r in rows(world):
        t = int(r[1])
        if r[0] == "OWNERS":
            lease[t] = int(r[3])
        elif r[0] == "LIFE":
            life[t] = int(r[2])
        elif r[0] == "STATE" and r[5] == "1":
            state[t] = tuple(map(float,r[6:9]))
        elif r[0] == "WORLD" and t in state:
            barrel, owner = item(r[2:],identity)
            if barrel is None:
                continue
            if owner == 2:
                held.append(t)
            if owner == 8 and held and held[-1]+1 == t:
                release.append(t)
            if (owner in (0,8) and (level != "Cask_30" or t >= 600)
                    and lease.get(t) and not life.get(t,2) & 2):
                distance = math.dist(state[t],barrel)
                distances.append((round(distance,3),t,state[t],barrel))
                if distance < 3:
                    if near and near[-1]["last"]==t-1 and lease[t]==lease[t-1]:
                        near[-1]["last"] = t
                    else:
                        near.append(dict(first=t,last=t))
    longest = max(near,key=lambda span: span["last"]-span["first"],default=None)
    survey = None
    if level == "Bast_22":
        survey = min(((round(math.dist(point,BAST_SPAWN),3),t,point)
                      for t,point in state.items() if lease.get(t) and not life.get(t,2) & 2),
                     default=None)
    native = {}
    for path in logs.glob("*.trace.ai"):
        for r in rows(path):
            if (r[0] == level and r[2] == identity[0]
                    and r[4] in ("BARREL_RANGE","BARREL_READY","BARREL_WAIT",
                                 "BARREL_TOUCH","BARREL_MISS","BARREL_COPY")):
                seat = native.setdefault(r[5], {})
                event = seat.setdefault(r[4], dict(first=int(r[1]), count=0))
                event["count"] += 1
    return dict(level=level, actor=identity[0], held=len(held), first_held=held[:1],
                longest_under_three=longest, nearest_survey_position=survey,
                first_release=release[:1], nearest_free=min(distances,default=None), native_by_seat=native)


def clean_cask_carry(trace, *, abandoned=False):
    """Find the first carry after the Cask_30 opening and dispenser return.

    The ordinary AI trace names procedures, not their operands. The caller
    separately checks the host's carrier tag and lease at every held tick.
    """
    records = list(rows(trace.with_suffix("")))
    require([r for r in records if r[0] == "VISIT"] == [["VISIT", "1", "Cask_30"]],
            "Expected one Cask_30 visit")
    edges = [(int(r[1]), *map(int, r[6:])) for r in records if r[:1] == ["EDGE"] and
             r[2:6] == ["Cask_30","23","15","20"]]
    # A native throw enters flight (2,1) before recycling. A verified
    # abandonment goes straight from the holding behaviors (4,2) to reset.
    rule, reflex = (4,2) if abandoned else (2,1)
    returns = [t for t,*edge in edges if edge == [0,rule,7]]
    require(returns, "Missing barrel return after opening")
    phase = [edge for edge in edges if edge[0] >= returns[0]]
    require([e[1:] for e in phase[:9]] == [
        (1,reflex,5), (0,rule,7), (0,7,5), (0,5,6), (1,5,6), (0,6,4), (1,6,2), (0,4,2), (1,2,1)
    ], "Incomplete native dispenser, take or release")
    take, release = phase[5][0], phase[7][0]-1
    require(returns[0] < phase[3][0] <= phase[4][0] < take == phase[6][0] and
            take+30 <= release == phase[8][0]-1, "Ambiguous dispenser timeline")
    events = [(int(r[1]),r[4],r[5]) for r in rows(trace) if r[0] == "Cask_30" and
              r[2:4] == ["23","1"] and phase[4][0] <= int(r[1]) <= release]
    touches = [t for t,node,value in events if t<take and
               (node,value)==("eCond_CollidePersoZDENoWithPersoZDENo","1")]
    calls = [t for t,node,value in events if (node,value)==("eProc_SetPersoAtModulePosition","-1")]
    require(calls == list(range(take,release)), "Missing native module call")
    require([node for t,node,value in events if node in ("eProc_ImposeSpeed","eProc_DesactivateObject")
             or (t==release and (node,value) in (("eCond_HitByCollider","1"),("eFunc_GetColliderVector","-1")))]
            == ["eCond_HitByCollider","eFunc_GetColliderVector","eProc_ImposeSpeed"],
            "Missing unique collider-driven throw")
    return touches, calls


def verify_route(logs, level, identity, *, allow_clean=False, abandoned=False):
    """Require native P2 contact, sustained attachment, P2 input, then flight."""
    world, = logs.glob("*.world.log")
    trace, = logs.glob("*.trace.ai")
    movement, = logs.glob("*.movement.log")
    interactions, = logs.glob("*.interaction.log")
    wire = {}
    for r in rows(interactions):
        if r[0] == "LEVEL":
            require(r[3] == level and int(r[2]) not in wire, "Ambiguous visit")
            wire[int(r[2])] = int(r[1])
    contacts, copies, throws, retired = [], [], set(), set()
    instrumented = False
    for r in rows(trace):
        if r[0] != level or r[2] != identity[0]:
            continue
        t = int(r[1])
        instrumented |= r[4].startswith("BARREL_")
        if r[4:] == ["BARREL_TOUCH","2"]:
            contacts.append(t)
        if r[4:] == ["BARREL_COPY","2"]:
            copies.append(t)
        if r[4] == "eProc_ImposeSpeed":
            throws.add(t)
        if r[4] == "eProc_DesactivateObject":
            retired.add(t)
    if allow_clean and not instrumented and level == "Cask_30" and ":".join(identity) == ROUTE_TARGETS[level]:
        contacts, copies = clean_cask_carry(trace,abandoned=abandoned)
    require(copies and copies == sorted(set(copies)), "Missing or out-of-order P2 module copies")
    take = copies[0]
    # The dispenser can return the same fixed item to a stationary player.
    # Bound this check to the first throw following P2's first pickup.
    release = min((t for t in throws if t > take), default=None)
    require(release is not None, "Missing native throw after the first P2 pickup")
    first = [t for t in copies if t <= release+12]
    require(len(first) >= 30 and first == list(range(take,release)),
            "Missing sustained successful P2 module copies")
    hits = [t for t in contacts if 0 <= take-t <= 60]
    require(hits, "Missing native contact")
    contact = hits[-1]
    state, owner, life, buttons, barrel, active = {}, {}, {}, {}, {}, set()
    for r in rows(world):
        t = int(r[1])
        if r[0] == "STATE" and r[5] == "1":
            state[t] = tuple(map(float,r[6:9]))
        elif r[0] == "OWNERS":
            owner[t] = int(r[3])
        elif r[0] == "LIFE":
            life[t] = int(r[2])
        elif r[0] == "KEYS":
            buttons[t] = tuple(map(int,r[2:4]))
        elif r[0] == "WORLD" and int(r[3]) > 0:
            require(t not in barrel, "Duplicate WORLD record")
            barrel[t] = item(r[2:],identity,live_only=False)
            if item(r[2:],identity)[0] is not None:
                active.add(t)
    lease = owner.get(wire.get(contact))
    require(lease, "Missing P2 contact lease")
    press = []
    for r in rows(movement):
        if r[0] == "MOVE1" and r[2] == "2" and r[4] == level and int(r[3]) == lease:
            t = int(r[1])
            if (take < t < release and r[5] == r[7] == "32" and int(r[6]) & 32
                    and buttons.get(wire.get(t)) == (0,32)):
                press.append(t)
    require(press and release-press[-1] <= 60, "Missing acknowledged P2 throw input")
    # Bast_22 stores the inactive barrel 15 units above its impact point.
    # Stop measuring displacement just before the native removal procedure.
    end = min((t-1 for t in retired if release<=t<=release+12),default=release+12)
    require(end>=release+3,"Insufficient active flight samples")
    previous = None
    for t in range(min(contact,take-1),release+13):
        w = wire.get(t)
        require(w in state and w in barrel and owner.get(w) == lease and not life.get(w,2) & 2,
                f"Missing live P2 at native step {t}")
        require(previous is None or w == previous+1, "Discontinuous host frames")
        previous = w
        point, status = barrel[w]
        if t<=end:
            require(w in active, f"Barrel inactive before flight ended at native step {t}")
        elif t==end+1:
            require(w not in active,"Native deactivation did not match WORLD")
        expected = (0,8) if t < take else (2,) if t < release else (8,)
        require(status in expected, f"Wrong carrier at native step {t}")
        if take <= t < release:
            require(math.dist(state[w],point) < 3, f"Detached at native step {t}")
    flight = math.dist(barrel[wire[release]][0],barrel[wire[end]][0])
    require(flight > 1, "No barrel flight after the native throw")
    return dict(level=level,actor=int(identity[0]),carrier=2,contact=contact,take=take,
                verified_p2_post_copies=len(first) if instrumented else None,
                held=len(first),press=press[0],release=release,flight_ticks=end-release,flight=round(flight,3))


def run(level, record):
    evidence = Path(__file__).resolve().parents[1]/"buildlogs"/"evidence"
    evidence.mkdir(parents=True,exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="barrel-p2-",dir=evidence))
    print("Evidence",logs,flush=True)
    identity = record.split(":")
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env["OSO_AI_WATCH"] = identity[0]
    with tempfile.TemporaryDirectory(prefix="barrel-p2-") as work, patch.dict(os.environ,env,clear=True):
        asyncio.run(asyncio.wait_for(drive(Path(work),logs,level,identity),110))
    result = observe_route(logs,level,identity)
    (logs/"observed.json").write_text(json.dumps(result,indent=2))
    print("OBSERVATION ONLY",result,flush=True)
