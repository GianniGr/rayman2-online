"""Replay native contact and guest retirement logs. No game launches.

python -B -m world.pickup_continuity DIRECTORY --contacts
python -B -m world.pickup_continuity DIRECTORY --id 44 --guests client-1 client-2
"""
import argparse
import json
from pathlib import Path

from qa.switch_live import rows
from world.profiles import require


MODELS = {"Lums":{"Alw_Lums_Model","CHR_lums_basic"}, "Cage":{"ARG_CageLums"}}


def contacts(logs):
    """Keep local visit numbers separate when one run spans multiple maps."""
    events = []
    for path in sorted(logs.glob("*.pickup.log")):
        stem = path.name[:-len(".pickup.log")]
        trace = list(rows(logs/(stem+".trace")))
        visit, = [r for r in trace if r[0] == "VISIT"]
        level = visit[2]
        stamps = [r for r in rows(logs/(stem+".interaction.log")) if r[0] == "LEVEL"]
        clock = {int(r[2]):int(r[1]) for r in stamps}
        require(len(clock) == len(stamps) and all(r[3] == level for r in stamps), "Mixed pickup clocks")
        boundaries = [r for r in trace if r[0] == "BOUNDARY"]
        require(len(boundaries) <= 1, "Ambiguous visit exit")
        end = None
        if boundaries:
            end = int(boundaries[0][1])
            require(end == max(clock.values()), "Pickup visit does not end on its boundary")
        credit = [r for r in rows(logs/(stem+".credit.log")) if r[0] == "CONTACT"]
        pickups = list(rows(path))
        require(len(credit) == len(pickups), "Unpaired contact")
        taken = set()
        for r,c in zip(pickups,credit):
            require(len(r) == 8 and r[:2] == ["TAKEN_OR_DEAD",level] and r[4] in MODELS
                    and len(c) == 10 and c[1:4] == r[1:4] and c[5] == r[5]
                    and c[4] == ("1" if r[4] == "Lums" else "2"), "Contact identity mismatch")
            t, uid, seat = int(r[2]), int(r[3]), int(r[5])
            require(t in clock and 1 <= seat <= 4 and 1 <= uid <= 65536
                    and c[6] in ("0","1"), "Unbound contact")
            if c[6] == "0":
                continue
            require(uid not in taken, "Duplicate contact credit")
            taken.add(uid)
            events.append(dict(level=level, wire=clock[t], local=t, uid=uid, family=r[4], boundary=end,
                               seat=seat, main_reads=int(r[6]), policy=int(r[7]),
                               counts=tuple(map(int,c[7:]))))
    require(events, "No native pickup contacts")
    return events


def verify(logs, uid, guests=(), late=False):
    """Only credit a matching retirement. A cage contact cannot prove a rescue."""
    event, = [row for row in contacts(logs) if row["uid"] == uid]
    tick, family = event["wire"], event["family"]
    require(event["policy"] in (3,5), "Transient pickup has no persistent retirement proof")
    world, = logs.glob("*.world.log")
    records, owners, totals = {}, {}, {}
    end = event["boundary"]
    arrival = {}
    for r in rows(world):
        t = int(r[1])
        if t < tick-1:
            continue
        if end and t > end:
            # Personal IDs are visit-local. A new map can immediately reuse
            # the same number for an unrelated active actor.
            if t == end+1 and r[0] == "CREDIT":
                arrival["counts"] = tuple(map(int,r[2:]))
            if t == end+1 and r[0] == "WORLD":
                arrival["same_id"] = [a.split(",")[1:4] for a in r[6:] if a.startswith(f"{uid},")]
            continue
        if r[0] == "WORLD":
            require(r[5] == "0" and int(r[4]) == len(r)-6 and t not in records, "Incomplete WORLD")
            actor, = [a.split(",") for a in r[6:] if a.startswith(f"{uid},")]
            require(actor[1] == family and actor[2] in MODELS[family], "Unknown collectible model")
            records[t] = actor[2], int(actor[3])
        elif r[0] == "OWNERS":
            require(t not in owners, "Duplicate leases")
            owners[t] = tuple(map(int,r[2:]))
        elif r[0] == "CREDIT":
            require(t not in totals, "Duplicate credit")
            totals[t] = tuple(map(int,r[2:]))
    model, flags = records[tick]
    state = 3 if event["policy"] == 3 else 1
    require(records[tick-1][0] == model and records[tick-1][1] & 7 == 6 and flags & 7 == state
            and totals[tick] == event["counts"] and owners[tick][event["seat"]-1] > 0,
            "Missing authoritative pickup transition")
    before = totals[tick-1]
    require(totals[tick][:2] == (before[0]+int(family=="Lums"),before[1]+int(family=="Cage")),
            "Unexpected contact count delta")
    require((not end or max(records)==end) and max(records) >= tick+10 and all(records.get(t, (None,))[0] == model
            and records[t][1] & 7 == state for t in range(tick,max(records)+1)), "Retirement did not persist")
    applied = {}
    for name in guests:
        r, = [r for r in rows(logs/f"{name}.retired.log")
              if r[5] == str(uid) and r[1] == event["level"] and tick <= int(r[2]) <= max(records)]
        require(len(r) == 11 and r[:2] == ["RETIRED",event["level"]] and r[6:8] == [family,model],
                "Unrelated guest retirement")
        t,seat,epoch = map(int,r[2:5])
        host, old, new = map(int,r[8:])
        require(1 <= seat <= 4 and seat not in applied and epoch > 0 and t >= tick and
                records.get(t) == (model,host) and old & 7 in (2,6) and new & 7 == state,
                "Seat, epoch or retirement differs")
        lease = owners[t][seat-1]
        require(lease and (not late or (t>tick and not owners[tick][seat-1])), "Missing fresh late lease")
        samples = set()
        for c in rows(logs/f"{name}.counts.log"):
            w = int(c[1])
            if w < t or (end and w>end):
                continue
            require(c[0] == "CREDIT" and totals.get(w) == tuple(map(int,c[2:])), "Guest contact totals differ")
            samples.add(w)
        require(t in samples and len(samples)>=10 and
                all(owners[w][seat-1] == lease for w in range(t,max(samples)+1)), "Guest continuity lost")
        applied[seat] = dict(tick=t, lease=lease, dormant=old & 7 == 2, samples=len(samples))
    require(not late or applied, "Late verification needs a guest log")
    return dict(contact=event, model=model, through=max(records), guests=applied, next_frame=arrival)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("logs",type=Path)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--contacts",action="store_true")
    mode.add_argument("--id",type=int)
    cli.add_argument("--guests",nargs="+",default=[])
    cli.add_argument("--late",action="store_true")
    args = cli.parse_args()
    if args.contacts and (args.guests or args.late):
        cli.error("Guest checks require --id")
    print(json.dumps(contacts(args.logs) if args.contacts else
                     verify(args.logs,args.id,args.guests,args.late),indent=2))
