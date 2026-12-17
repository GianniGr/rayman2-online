"""Opt-in native door/fan rule observation on disposable Morb_20 guests."""
import argparse
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))

START = b"void oso_director_change(void *actor, int reflex, void *intel, void *old)"
GUARD = b"    if (!oso_director_host()) return;"
TRACE = br"""#ifdef RAYMAN2_REGRESS
    /* Observe a successful native decision before the host-only director.
       Never dispatch an event, change an AI state or evaluate a rule. */
    if (oso_seat() && !reflex && actor && !strcmp(level,"Morb_20") &&
        g_stEngineStructure.eEngineMode == E_EM_ModePlaying && getenv("R2_REGRESS_OUT")) {
        const char *path = getenv("OSO_SWITCH_EDGE_LOG");
        if (path && *path && ai && ai->p_p_stScriptAI && ai->p_stCurrentComport &&
            (st=oso_std((HIE_tdstSuperObject *)actor)) &&
            ((st->otObjectPersonalType==18 && st->otObjectFamilyType==16 && st->otObjectModelType==18) ||
             (st->otObjectPersonalType==14 && st->otObjectFamilyType==12 && st->otObjectModelType==14)) &&
            oso_comport_id(*ai->p_p_stScriptAI,old,&edge.from) &&
            oso_comport_id(*ai->p_p_stScriptAI,ai->p_stCurrentComport,&edge.to) &&
            edge.from!=edge.to) {
            FILE *out=fopen(path,"ab");
            if (out) {
                fprintf(out,"SWITCH_EDGE Morb_20 %lu %lu %d %ld %ld %ld %lu %lu\n",
                    oso_snapshot_tick(),(unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                    oso_seat(),(long)st->otObjectPersonalType+1,(long)st->otObjectFamilyType,
                    (long)st->otObjectModelType,edge.from,edge.to);
                fclose(out);
            }
        }
    }
#endif
"""


def instrument(data):
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    if data.count(START)!=1 or b"OSO_SWITCH_EDGE_LOG" in data:
        raise ValueError("Unexpected or instrumented director")
    anchor = nl.join((b"    int i;", GUARD, b"    oso_director_visit();"))
    if data.count(anchor)!=1 or data.index(anchor)<data.index(START):
        raise ValueError("Unexpected director change callback")
    return data.replace(anchor,anchor.replace(GUARD,TRACE.replace(b"\n",nl)+GUARD))


def startup_timer(trace, applied, fan, door):
    """Prove that a fresh door waited on its native timer, then read actor 28."""
    events = {}
    for r in trace:
        if len(r) != 13 or r[0] != "DOOR" or r[3] != "3":
            raise ValueError(f"Unexpected late P3 timer trace {r}")
        if r[4] != "19":
            continue
        key = int(r[1]), int(r[2])
        events.setdefault(key, []).append(r[5:11])
    elapsed = ["19", "eFunc_GetElapsedTime", "-1", "0", "0", "0"]
    waiting = [elapsed, ["19", "eCond_Greater", "0", "0", "0", "0"]]
    waits = [t for (t,w), calls in events.items() if fan[0] < t < door[0]
             and fan[1] <= w <= door[1] and w in applied and calls == waiting]
    calls = events.get(door, [])
    if not waits or calls[:2] != [elapsed, ["19", "eCond_Greater", "1", "0", "0", "0"]] or len(calls) < 4:
        raise ValueError("Missing native P3 door wait or successful timer check")
    target, node, value, mask, before, after = calls[2]
    if ((target, node, value) != ("28", "READ", "1") or int(mask) != 1 << 27 or
            before != after or not int(before) & int(mask) or
            calls[3] != ["19", "eCond_IsCustomBitSet", "1", "0", "0", "0"] or
            calls[-1][:2] != ["19", "eProc_ChangeMyComport"]):
        raise ValueError("Door did not read actor 28 AIUser1 on the native rule change")
    return waits


def guest(assigned, applied, edges, late_timer=None):
    """Match the first replicated switch transition to native guest decisions."""
    sequence = []
    setup = []
    for r in edges:
        if len(r)!=10 or r[:2]!=["SWITCH_EDGE","Morb_20"]:
            raise ValueError(f"Unexpected guest edge {r}")
        wire, tick, seat, actor, family, model, old, new = map(int,r[2:])
        if seat!=assigned or (actor,family,model) not in ((19,16,18),(15,12,14)):
            raise ValueError(f"Mismatched edge identity {r}")
        if (actor,old,new)==(19,1,3):
            setup.append((tick,wire,len(sequence)))
        if (actor,old,new) in ((19,3,4),(15,1,2)):
            if wire not in applied or not tick:
                raise ValueError(f"Guest edge without applied switch state {r}")
            sequence.append((actor,tick,wire))
    actors = [r[0] for r in sequence]
    if len(actors)!=2 or sequence[0][1]>=sequence[1][1] or sequence[0][2]>sequence[1][2]:
        raise ValueError(f"Unexpected guest {assigned} switch decisions {sequence}")
    # A fresh level enters door rule 3 before applying its first snapshot.
    # Only the late-join check may prove the fan ran during the door's timer.
    if actors == [15,19] and assigned == 3 and late_timer is not None:
        fan, door = (r[1:] for r in sequence)
        if setup != [(1,min(applied),0)] or fan[0] <= 1:
            raise ValueError(f"Expected fresh P3 door initialization before the fan, saw {setup}")
        waits = startup_timer(late_timer, applied, fan, door)
        return dict(seat=assigned, first_applied=min(applied), door=door, fan=fan, door_wait_ticks=waits)
    if actors != [19,15]:
        raise ValueError(f"Guest {assigned} expected door then fan after switch, saw {sequence}")
    return dict(seat=assigned, first_applied=min(applied), door=sequence[0][1:], fan=sequence[1][1:])


def verify(logs):
    from qa.switch_live import observe, rows
    from qa.switch_guests import verify as verify_switch
    world, = logs.glob("*.world.log")
    result = observe(logs,world,True)
    proof = verify_switch(logs,result)
    hit = proof["native_hit"]
    if not any(hit<t<=hit+8 for t in result["fan_edges"]):
        raise ValueError("Missing downstream host fan edge")
    guests = []
    for i in (1,2):
        changes = [r for r in rows(logs/f"guest-{i}.log") if r[:2]==["SWITCH_APPLY","Morb_20"]
                   and r[4:6]==["28","6"] and r[6:]==["1","0","1"]]
        change, = changes
        applied = {int(r[2]) for r in rows(logs/f"guest-{i}.log") if r[:2]==["SWITCH_APPLY","Morb_20"]
                   and r[4:6]==["28","6"] and r[8]=="1" and int(r[2])>=int(change[2])}
        guests.append(guest(int(change[3]),applied,rows(logs/f"guest-{i}.edges")))
    return dict(**proof,guests=guests)


def late_binding(hit, world, commits, readbacks):
    """Prove a new seat obtained an already-active switch without a prior zero."""
    from qa.switch_live import active_switch
    commits = iter(commits)
    first = next(commits, [])
    if len(first)!=5 or first[0]!="COMMIT" or first[2:]!=["3","Morb_20","0"] or int(first[1])<=hit:
        raise ValueError(f"Expected a fresh P3 commit after the host hit, saw {first}")
    joined = int(first[1])
    live, owners, active, pilots = set(), {}, set(), set()
    for r in world:
        t = int(r[1])
        if r[0]=="OWNERS":
            pilots.add((int(r[2]), int(r[3])))
            owners[t] = int(r[4])
        elif r[0]=="EXTRA" and int(r[2]) & 4:
            live.add(t)
        elif r[0]=="WORLD" and active_switch(r[2:]):
            active.add(t)
    lease = owners.get(joined)
    if len(pilots) != 1 or len(set(next(iter(pilots))) - {0, lease}) != 2:
        raise ValueError("P1 and P2 must retain distinct, uninterrupted leases")
    if (not lease or owners.get(hit)!=0 or min(active, default=None)!=hit or joined not in active & live or
            any(t<=hit for t in live) or any(t<=hit and owner for t,owner in owners.items())):
        raise ValueError("Seat present before activation or missing complete late baseline")
    last = joined
    for r in commits:
        if (len(r)!=5 or r[0]!="COMMIT" or r[2:]!=first[2:] or int(r[1])<=last or
                owners.get(int(r[1]))!=lease or int(r[1]) not in live):
            raise ValueError(f"Unexpected later P3 commit {r}")
        last = int(r[1])
    applied = set()
    previous = joined
    for r in readbacks:
        if r[:2]!=["SWITCH_APPLY","Morb_20"] or r[4:6]!=["28","6"]:
            continue
        t = int(r[2])
        if (t<previous or t not in active or t not in live or owners.get(t)!=lease or
                r[3]!="3" or r[6:]!=["1",str(int(bool(applied))),"1"]):
            raise ValueError(f"Guest did not retain the late binding {r}")
        previous = t
        applied.add(t)
    if len(applied)<2:
        raise ValueError("Insufficient independent late guest samples")
    if any(owner != lease for t,owner in owners.items() if joined <= t <= max(last, previous)):
        raise ValueError("P3 lease changed during the late guest check")
    return joined, applied


def late_guest(hit, world, commits, readbacks, edges, timer=None):
    joined, applied = late_binding(hit, world, commits, readbacks)
    return dict(first_commit=joined, samples=len(applied), last_applied=max(applied),
                **guest(3,applied,edges,late_timer=timer))


def verify_late(logs):
    from qa.switch_live import observe, rows, verify_hit
    world, = logs.glob("*.world.log")
    result = observe(logs,world,True)
    hit = verify_hit(result)
    native = result["activations"][0]["tick"]
    if not any(native<t<=native+8 for t in result["fan_edges"]):
        raise ValueError("Missing downstream host fan edge")
    timer = logs/"late.edges.door"
    proof = late_guest(hit,rows(world),rows(logs/"late.commit"),rows(logs/"late.log"),
                       rows(logs/"late.edges"),rows(timer) if timer.is_file() else None)
    return dict(native_hit=native, first_wire=hit, **proof)


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("command",choices=("install","verify","verify-late"))
    cli.add_argument("folder",type=Path)
    args = cli.parse_args()
    if args.command=="install":
        target = args.folder/"Rayman2.exe/src/oso_director.h"
        target.write_bytes(instrument(target.read_bytes()))
        print("Installed guest-only rule trace in",target)
    elif args.command=="verify-late":
        print("PASS late guest switch, door and fan rules",verify_late(args.folder))
    else:
        print("PASS guest switch, door and fan rules",verify(args.folder))
