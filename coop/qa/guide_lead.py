"""Audit a held four-seat approach to the first Learn_10 guide.

Run python -B -m qa.guide_lead CAPTURE after an early_route --follow run.
This tests the gap before the page vote, then checks each controller recovers.
"""
import argparse
import json
import math
from pathlib import Path

from abilities.early_route import verify_tutorial
from qa.controls_live import check


def audit(frames, events, motion):
    def one(pattern):
        hits=[int(r[1]) for r in events if r[:1]==["EDGE"] and r[2:]==pattern.split()]
        check(len(hits)==1,"Missing or repeated native edge "+pattern)
        return hits[0]

    start=one("Learn_10 54 23 32 0 2 3")
    camera=one("Learn_10 54 23 32 1 4 2")+1
    check(camera==start+1 and ["EDGE",str(camera),"Learn_10","2","1","1","0","1","9"] in events,
          "Guide approach without matched camera takeover")
    def page(kind):
        ticks=[int(r[1]) for r in events if r[:1]==["DIALOGUE"] and r[2:4]==[kind,"54"]]
        check(len(ticks)==1,"Missing first guide "+kind)
        return ticks[0]

    prompt,end=page("BEGIN"),page("END")
    check(2<start<camera<prompt<end<len(frames) and 60<=prompt-start<=240,
          "Incomplete first guide")
    check(all(r[0]==frames[0][0]+i and r[1]=="learn_10" for i,r in enumerate(frames)),
          "Missing destination frames")
    # Native movement is sampled before simulation. Its position matches
    # the previous wire frame, its applied input the current one.
    report=[]
    for seat in (2,3,4):
        i=seat-1
        origin=frames[camera-1][3][i]
        peak=0.
        lease=None
        for t in range(camera,prompt):
            frame=frames[t-1]
            row=motion.get((t,seat))
            check(row and row[3]!="0" and (lease is None or row[3]==lease),
                  f"Missing or replaced P{seat} at {t}")
            lease=row[3]
            check(math.dist(tuple(map(float,row[11:14])),frames[t-2][3][i])<.01 and
                  int(row[5])==frame[4][i] and int(row[6])&15==15,
                  f"Unmatched P{seat} native movement at {t}")
            check(not frame[2] and frame[5][i]&15 and int(row[9])==1,
                  f"Need held movement on a grounded P{seat} at {t}")
            if t==camera:
                check(frame[4][i]&int(row[7])&15,f"No approach by P{seat}")
            else:
                check(not frame[4][i] and not int(row[7]),f"P{seat} still walking at {t}")
            peak=max(peak,math.dist(origin,frame[3][i]))
        check(peak<2,f"P{seat} slid away during camera takeover")
        resume=next((r[0] for r in frames[end:end+150] if not r[2] and r[4][i]&15 and
                     math.dist(frames[end-1][3][i],r[3][i])>1),None)
        check(resume,f"No control recovery on P{seat}")
        report.append(dict(seat=seat,drift=round(peak,3),resumed=resume))
    return dict(approach=start,camera=camera,prompt=prompt,players=report)


def verify(folder):
    verify_tutorial(folder)
    trace,=(p for p in folder.glob("*.trace") if p.read_text().startswith("VISIT 1 Learn_10\n"))
    frames=[r for r in map(json.loads,(folder/"frames.jsonl").read_text().splitlines())
            if r[1]=="learn_10"]
    events=list(map(str.split,trace.read_text().splitlines()))
    motion={}
    with trace.with_suffix(".movement.log").open() as source:
        for row in map(str.split,source):
            if row[:1]!=["MOVE1"] or row[4]!="Learn_10": continue
            key=int(row[1]),int(row[2])
            check(key not in motion,"Repeated motion step")
            motion[key]=row
    return audit(frames,events,motion)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    print(json.dumps(verify(cli.parse_args().folder),indent=2))
