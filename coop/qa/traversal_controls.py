"""Audit one clone's native input and water/ground state over a map-local window."""
import argparse
import collections
import itertools
import json
import math
from pathlib import Path

from qa.controls_live import check


def hanging(poses,states,pressed):
    """Keep transient contact distinct from a sustained grounded exit."""
    spans=[]
    for attached,ticks in itertools.groupby(states,key=lambda t:bool(states[t][0]&4)):
        if not attached: continue
        run=list(ticks)
        first,last=run[0],run[-1]
        after=last+1
        while states.get(after,(None,))[0]==1:
            after+=1
        spans.append(dict(first=first,last=last,steps=len(run),
                          rise=round(poses[last][0][2]-poses[first][0][2],3),
                          grounded_after=after-last-1,
                          exit_xyz=[round(v,3) for v in poses[last+1][0]] if last+1 in poses else None,
                          jump_edges=[t for t in pressed if first<=t<=last],
                          clips=sorted({states[t][1] for t in run})))
    return spans


def airborne(poses, states, pressed):
    """Describe unsupported runs without assuming that A activated hover.

    The position and mechanical state are sampled before the current
    input. A grounded tap and a later airborne tap are separate edges.
    """
    spans=[]
    first=None
    def finish(last,exit_tick):
        begin=first-1 if states.get(first-1,(None,))[0]==1 else first
        top=max(range(first,last+1),key=lambda t:poses[t][0][2])
        xyz=lambda t:[round(v,3) for v in poses[t][0]]
        state=states[exit_tick][0] if exit_tick is not None else None
        spans.append(dict(takeoff=begin if begin!=first else None,first_air=first,
                          last_air=last,exit_tick=exit_tick,exit_flags=state,
                          launch_xyz=xyz(begin),exit_xyz=xyz(exit_tick or last),
                          apex=top,rise=round(poses[top][0][2]-poses[begin][0][2],3),
                          jump_edges=[t for t in pressed if begin<=t<=last],
                          clips=sorted({states[t][1] for t in range(first,last+1)})))
    for t,(mode,_) in states.items():
        if not mode and first is None:
            first=t
        elif mode and first is not None:
            finish(t-1,t)
            first=None
    if first is not None: finish(max(states),None)
    return spans


def audit(movement, headings, life, level, seat, start, end):
    check(2<=seat<=4 and 0<start<=end,"Invalid clone or native interval")
    def selected(lines, tag):
        for r in lines:
            if r and r[0]==tag and int(r[2])==seat and start<=int(r[1])<=end:
                yield int(r[1]),r

    poses={}
    keys=collections.Counter()
    generation=None
    flags=collections.Counter()
    states={}
    pressed=[]
    prev=None
    for t,r in selected(movement,"MOVE1"):
        check(t==start+len(poses) and r[4].lower()==level.lower(),"Missing or mixed movement steps")
        check(int(r[3])>0 and (generation is None or generation==r[3]),"Changed actor")
        generation=r[3]
        wanted,bound,active,_,mode=map(int,r[5:10])
        check(wanted==active and not wanted & ~bound,f"Native input mismatch at {t}")
        pos=tuple(map(float,r[11:]))
        check(len(pos)==3 and all(math.isfinite(x) for x in pos),"Bad position")
        poses[t]=pos,wanted
        states[t]=mode,int(r[10])>>16
        flags[mode]+=1
        keys[wanted]+=1
        if prev is not None and not prev&16 and wanted&16: pressed.append(t)
        prev=wanted
    check(len(poses)==end-start+1,"Truncated interval")
    axes={}
    for t,r in selected(headings,"HEADING1"):
        check(r[3]==generation and r[4].lower()==level.lower() and int(r[5])==poses[t][1],
              f"Unmatched joystick read at {t}")
        h=int(r[8])
        axis=tuple(map(float,r[9:11]))
        check(0<=h<=65536 and abs(math.hypot(*axis)-1)<.001,"Bad camera axis")
        if h:
            theta=(h-1)*math.tau/65536
            check(int(r[6]) and int(r[7]) and math.dist(axis,(math.cos(theta),math.sin(theta)))<.0005,
                  "Viewport heading mismatch")
        check(axes.setdefault(t,axis)==axis,"Contradictory axes in one frame")
    water=collections.Counter()
    for _,r in selected(life,"SWIM"):
        reaction,mode,contact=map(int,r[3:])
        if reaction or mode: water["controller_or_swim_mode"]+=1
        elif contact: water["contact_only"]+=1
    distance=math.dist(poses[start][0],poses[end][0])
    travel=sum(math.dist(poses[t-1][0],poses[t][0]) for t in range(start+1,end+1))
    return dict(level=level,seat=seat,interval=[start,end],masks=dict(keys),flags=dict(flags),
                water_samples=dict(water),jump_edges=pressed,joystick_steps=len(axes),
                airborne=airborne(poses,states,pressed),
                hanging=hanging(poses,states,pressed),
                distinct_axes=len(set(axes.values())),displacement=round(distance,3),
                path_length=round(travel,3))


def verify(folder,level,seat,start,end):
    logs=folder/"logs" if (folder/"logs").is_dir() else folder
    trace,=(p for p in logs.glob("*.trace") if p.read_text().lower().startswith(
        "visit 1 "+level.lower()+"\n"))
    def read(kind):
        return map(str.split,trace.with_suffix("."+kind+".log").read_text().splitlines())
    return audit(read("movement"),read("heading"),read("life"),level,seat,start,end)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    cli.add_argument("start",type=int)
    cli.add_argument("end",type=int)
    cli.add_argument("--level",default="Learn_10")
    cli.add_argument("--seat",type=int,default=2)
    args=cli.parse_args()
    print(json.dumps(verify(args.folder,args.level,args.seat,args.start,args.end),indent=2))
