"""Replay native guest door, fan and P2 clone observations without launching a game.

python -B -m world.guest_passage PASSAGE_DIR
python -B -m world.guest_passage LATE_DIR --late
python -B -m world.guest_passage LATE_DIR --late-consumers
python -B -m world.guest_passage PASSAGE_DIR --paired-consumers
"""
import argparse
import json
import math
from pathlib import Path

from qa.puzzle_capture import evidence
from qa.puzzle_lifecycle import late, paired
from qa.switch_live import rows
from world.door_passage import DOOR
from world.profiles import require


def on_trail(positions, tick, point):
    """Remote presentation can lag eight ticks and interpolate over four-tick gaps."""
    for end in range(tick, tick-9, -1):
        if end not in positions:
            continue
        b = positions[end]
        if math.dist(b, point) < .02:
            return True
        for start in range(max(tick-8, end-4), end):
            if start not in positions:
                continue
            a = positions[start]
            diff = [y-x for x,y in zip(a,b)]
            norm = sum(d*d for d in diff)
            if not norm or norm > 64:
                continue
            fraction = sum((p-x)*d for x,p,d in zip(a,point,diff))/norm
            if 0 < fraction < 1 and math.dist(point,[x+fraction*d for x,d in zip(a,diff)]) < .02:
                return True
    return False


def guest(logs, name, hit, positions, passage, sectors=False):
    applied = {}
    for r in rows(logs/f"{name}.log"):
        if r[:2] == ["SWITCH_APPLY","Morb_20"] and r[4:6] == ["28","6"]:
            applied[int(r[2])] = (int(r[3]), int(r[8]))
    seat = epoch = waiting = opened = fan = crossing = clear = None
    previous = local = 0
    active, split, unknown = set(), set(), set()
    path = []
    for r in rows(logs/f"{name}.rules.log"):
        require(len(r) == 15 and r[:2] == ["SWITCH_RULE","Morb_20"], "Malformed guest observation")
        t, step, who, visit, signal, door, df, rotor, rf, relation = map(int,r[2:12])
        if seat is None:
            seat, epoch = who, visit
        require(who == seat and who in (3,4) and epoch == visit > 0 and t >= previous and step > local
                and relation in (-1,0,1), f"Guest visit or clock changed at {t}")
        local, previous = step, t
        if not signal:
            # Missing bindings cannot prove progress. A late guest may have
            # loaded the hierarchy before receiving its first complete frame.
            require(t not in active and (not active or clear is not None), f"Lost active binding at {t}")
            require(door != 4, "Door already changed without a confirmed switch")
        else:
            require(signal == 1 and t >= hit and applied.get(t) == (seat,1),
                    f"Unpaired active guest switch at {t}")
            active.add(t)
            if relation == 1:
                split.add(t)
            elif relation == -1:
                unknown.add(t)
        if door == 3 and df & 7 == 6:
            require(opened is None, "Door returned to waiting")
            waiting = step
        if signal and door == 4 and df & 7 == 6 and opened is None:
            require(waiting and waiting < step, "Missing guest door wait")
            opened = t
        if signal and rotor == 2 and rf & 7 == 6 and fan is None:
            fan = t
        if not passage or clear or not passage["crossing"]-14 <= t <= passage["beyond"]+14:
            continue
        pose = tuple(map(float,r[12:]))
        require(signal and opened and door == 4 and df & 7 == 6 and t in positions
                and math.dist(positions[t],pose) <= 4.02 and on_trail(positions,t,pose),
                f"Unconfirmed guest doorway placement at {t}")
        require(not sectors or relation == 1, f"No separate guest sector at {t}")
        dy = pose[1]-DOOR[1]
        if abs(dy) <= 1.75:
            require(abs(pose[0]-DOOR[0]) <= 2.75 and abs(pose[2]-DOOR[2]) <= 1.5,
                    f"Guest P2 missed the doorway at {t}")
        if path:
            prev, prev_y, prev_pos = path[-1]
            require(t-prev <= 6 and math.dist(prev_pos,pose) <= 1.5, "Gap in guest doorway motion")
            if prev_y < 0 <= dy:
                require(not crossing and passage["crossing"] <= t <= passage["crossing"]+14,
                        "Unexpected clone crossing")
                crossing = t
        if crossing and dy >= 4:
            require(t >= passage["beyond"], "Guest clone cleared before the host")
            clear = t
        path.append((t,dy,pose))
    require(len(active) >= 10 and opened and fan, "Missing sustained switch, door or fan readback")
    require(not sectors or len(split) >= 10, "Insufficient separate-sector samples")
    result = dict(seat=seat, epoch=epoch, door=opened, fan=fan, active_ticks=len(active),
                  distinct_sector_ticks=len(split), unknown_sector_ticks=len(unknown))
    if passage:
        require(crossing and clear and path[0][1] <= -1 and len({t for t,_,_ in path}) >= 8,
                "Incomplete guest P2 clone path")
        result.update(clone_crossing=crossing, clone_clear=clear)
    return result


def guest_reads(logs,name,hit,guest_rule):
    """Pair actual switch consumers with their preceding applied host signal."""
    applied={int(r[2]) for r in rows(logs/f"{name}.log")
             if len(r)==9 and r[:2]==["SWITCH_APPLY","Morb_20"] and
             int(r[3])==guest_rule["seat"] and r[4:7]==["28","6","1"] and r[8]=="1"}
    accepted={}
    pending={}
    published=None
    previous=denied=0
    for r in rows(logs/f"{name}.rules.log.reads.log"):
        require(len(r) in (13,14) and r[:2]==["SWITCH_READ","Morb_20"],"Malformed switch read")
        t,step,seat,epoch,actor,rule,target,index,value,current,allowed=map(int,r[2:13])
        placed=int(r[13]) if len(r)==14 else t
        require(step>=previous and seat==guest_rule["seat"] and target==28 and
                (actor,rule) in ((19,1),(19,3),(20,1),(20,4)),
                "Unexpected switch reader")
        previous=step
        require(current in (0,1) and allowed==int(current and index==6 and value==1),
                "Incorrect native switch decision")
        if not allowed:
            denied+=1
            continue
        require(hit<=placed<=t and epoch==guest_rule["epoch"] and placed in applied,
                "No matching guest switch application")
        if placed<t:
            if published is None:
                world,=logs.glob("*.world.log")
                published={}
                for frame in rows(world):
                    if frame[0]!="WORLD":
                        continue
                    stamp=int(frame[1])
                    require(stamp not in published,"Duplicate WORLD tick")
                    published[stamp]=frame
            frame=published.get(t)
            require(frame and frame[5]=="0" and int(frame[4])==len(frame)-6,
                    "Missing complete pending switch frame")
            targets=[x.split(",") for x in frame[6:] if x.startswith("28,")]
            require(len(targets)==1 and len(targets[0])==10 and
                    targets[0][1:3]==["interrupteur","OLD_interrupteu"] and
                    int(targets[0][3]) & 23 in (2,6) and targets[0][-1]=="3",
                    "Unconfirmed pending switch")
            pending[actor]=placed
        require(actor not in accepted,"Repeated positive signal after switch consumption")
        accepted[actor]=t
    require(set(accepted)=={19,20} and accepted[19]<=guest_rule["door"],
            "Missing linked switch consumer")
    result=dict(door_read=accepted[19],activator_read=accepted[20],blocked=denied)
    if pending:
        result["previous_application"]=pending
    return result


def verify(logs, late_join=False, sectors=False, reads=False):
    proof = dict(source=evidence(logs, "late" if late_join else "paired"))
    (late if late_join else paired)(logs, proof)
    world, = logs.glob("*.world.log")
    positions = {int(r[1]): tuple(map(float,r[6:9])) for r in rows(world)
                 if r[0] == "STATE" and r[5] == "1"}
    names = ("late",) if late_join else ("guest-1","guest-2")
    proof["guest_rules"] = [guest(logs,name,proof["trigger"]["hit_wire"],positions,
                                   proof.get("host_passage"),sectors) for name in names]
    require({g["seat"] for g in proof["guest_rules"]} == ({3} if late_join else {3,4}),
            "Missing independent native guests")
    if reads:
        for name,rule in zip(names,proof["guest_rules"]):
            rule.update(guest_reads(logs,name,proof["trigger"]["hit_wire"],rule))
    return proof


def late_consumers(logs):
    """Audit the switch read path across distinct native sectors.

    The standard --late replay separately checks the minimum XY distance.
    This test requires actual sector handles and makes no distance claim.
    """
    from qa.puzzle_lifecycle import trigger
    from qa.switch_guests import late_binding
    source=evidence(logs,"late")
    _,event=trigger(logs)
    hit=event["hit_wire"]
    world,=logs.glob("*.world.log")
    joined,applied=late_binding(hit,rows(world),rows(logs/"late.commit"),rows(logs/"late.log"))
    rule=guest(logs,"late",hit,{},None,True)
    reads=guest_reads(logs,"late",hit,rule)
    previous=reads.get("previous_application",{})
    require(rule["seat"]==3 and {previous.get(19,reads["door_read"]),
                                 previous.get(20,reads["activator_read"])}<=set(applied),
            "Missing late P3 switch readback")
    return dict(source=source,trigger=event,joined=joined,guest=rule,reads=reads)


def paired_consumers(logs):
    """Audit the switch, distance, sectors and reads independently of P2 traversal."""
    from qa.puzzle_lifecycle import trigger
    from qa.switch_guests import verify as verify_switch
    source=evidence(logs,"paired")
    result,event=trigger(logs)
    switch=verify_switch(logs,result)
    hit=event["hit_wire"]
    guests=[]
    for name in ("guest-1","guest-2"):
        rule=guest(logs,name,hit,{},None,True)
        rule.update(guest_reads(logs,name,hit,rule))
        guests.append(rule)
    require({g["seat"] for g in guests}=={3,4},"Missing independent switch consumers")
    return dict(source=source,trigger=event,switch=switch,guests=guests)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("logs",type=Path)
    cli.add_argument("--late",action="store_true")
    cli.add_argument("--sectors",action="store_true",help="Require observed distinct engine sectors")
    cli.add_argument("--reads",action="store_true",help="Verify door 19 and activator 20 read switch 28")
    consumers=cli.add_mutually_exclusive_group()
    consumers.add_argument("--late-consumers",action="store_true",
                           help="Late P3 native sector and switch consumer audit without XY distance")
    consumers.add_argument("--paired-consumers",action="store_true",
                           help="P3/P4 switch, distance and sector audit without P2 traversal")
    args = cli.parse_args()
    if args.late_consumers or args.paired_consumers:
        if args.late or args.sectors or args.reads:
            cli.error("A switch consumer audit must run separately")
        proof=(late_consumers if args.late_consumers else paired_consumers)(args.logs)
    else:
        proof=verify(args.logs,args.late,args.sectors,args.reads)
    print(json.dumps(proof,indent=2))
