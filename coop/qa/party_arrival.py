"""Verify independent inputs and safe group placement in an earned opening.

python -B -m qa.party_arrival PATH_TO_FOLLOW_CAPTURE
A resumed Learn_10 run can test landing with --entry-only, but it never
counts as a full traversal. All players must send held movement before
the landing and recover without a death or a forced position event.
"""
import argparse
import json
import math
from pathlib import Path

from abilities import early_route, jail_route
from qa.controls_live import check


def landing(frames, life, regroup, released):
    """Use host wire ticks and native-local LIFE records independently."""
    base=frames[0][0]
    start=regroup-base
    end=released-base
    check(0<start<end<len(frames)-1,"Missing arrival window")
    check(any(not r[2] and all(x & 15 for x in r[5]) for r in frames[max(0,start-24):start]),
          "No concurrent held inputs before placement")
    check(not any(r[0] in ("DEATH","WIPE") or r[0]=="LIFE" and int(r[2])
                  for r in life if r),"Player death during the tutorial")
    ticks=[int(r[1]) for r in life if r and r[0]=="LIFE"]
    check(ticks and min(ticks)<=start and max(ticks)>=end and
          all(a<b and b-a<=60 for a,b in zip(ticks,ticks[1:])),
          "Missing life coverage through the tutorial")
    points=frames[start][3]
    moved=[]
    for seat in range(4):
        active=[r[0] for r in frames[start:start+90] if not r[2] and r[4][seat]&15
                and math.dist(points[seat],r[3][seat])>.5]
        check(active,"No independent movement after regroup on P%d"%(seat+1))
        moved.append(active[0])
    # The original failure left three peers falling far below the floor
    # while guide input was locked. A later respawn cannot mask it.
    drop=max(points[i][2]-r[3][i][2] for r in frames[start:end+1] for i in range(4))
    check(drop<15,"Party fell below the opening path")
    return dict(first_movement=moved,largest_vertical_drop=round(drop,3))


def verify(folder, entry_only):
    summary=json.loads((folder/"traversal.json").read_text())
    check(summary.get("learn_entry",False)==entry_only and summary["follow"],
          "Expected a matching four-player follow capture")
    report={"scope":"entry" if entry_only else "full opening"}
    if not entry_only:
        report["opening"]=early_route.verify(folder)
        jail_route.observe(folder,require_exit=True,require_party=True)
    guide=early_route.verify_tutorial(folder)
    report["guide"]=guide
    frames=[row for row in map(json.loads,(folder/"frames.jsonl").read_text().splitlines())
            if row[1]=="learn_10"]
    trace,=(p for p in folder.glob("*.trace") if p.read_text().startswith("VISIT 1 Learn_10\n"))
    life=[line.split() for line in trace.with_suffix(".life.log").read_text().splitlines()]
    report["landing"]=landing(frames,life,guide["regroup"],guide["release"])
    return report


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--entry-only",action="store_true")
    args=cli.parse_args()
    print(json.dumps(verify(args.folder,args.entry_only),indent=2))
