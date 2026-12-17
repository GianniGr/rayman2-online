"""Audit watched native boss starts offline. Never emit campaign rules or a victory.

Run python -B qa/boss_evidence.py <isolated-survey-or-peer-capture> [...]
The first visit must begin at simulation frame one. Subsequent host visits
are excluded by the first native boundary. No game installation is required.
"""
import argparse
import json
from pathlib import Path
import sys

if not __package__:
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from campaign.compile_events import parse_trace, require
from campaign.survey import verify_scene_stream


# Reviewed AI identities and WORLD labels. No frame or behavior numbers
# for the boss are prescribed here. Pooled and cinematic doubles differ.
ACTORS = {
    "Helic_30": (14,11,13,"garde_tfeu","STN_fayagwod"),
    "Rhop_10": (20,16,19,"Rhop","SUN_Rhop_MK1"),
}


def guardian_damage_branch(calls):
    """Confirm the native custom-bit read, HP subtraction and behavior switch."""
    branch=[("1","eCond_IsCustomBitSet","1"),("1","eFunc_GetHitPoints","-1"),
            ("1","eProc_SubHitPoints","-1")]
    return any(calls[i:i+3]==branch and ("1","eProc_ChangeMyComport","-1") in calls[i+3:]
               for i in range(len(calls)))


def guardian_operands(calls):
    """Keep only the observed operands within the watched damage rule."""
    if not guardian_damage_branch(calls):
        return None
    reads=[i for i,row in enumerate(calls) if row==("1","eCond_IsCustomBitSet","1")]
    if len(reads)!=1:
        return None
    start=reads[0]
    if not start or calls[start-1][:2]!=("1","SELF_CUSTOM_MASK"):
        return None
    mask=int(calls[start-1][2]) & 0xffffffff
    if not mask or mask & (mask-1):
        return None
    end=calls.index(("1","eProc_ChangeMyComport","-1"),start+3)
    comparisons=[]
    for i in range(start+3,end-2):
        left,right,test=calls[i:i+3]
        if (left[:2],right[:2],test[:2])!=(("1","INTEGER_EQ_LEFT"),("1","INTEGER_EQ_RIGHT"),
                                           ("1","eCond_Equal")):
            continue
        a,b=int(left[2]),int(right[2])
        if 0<=a<=255 and 0<=b<=255 and test[2]==str(int(a==b)):
            comparisons.append((a,b,a==b))
    return dict(self_custom_bit=mask.bit_length(),mask=mask,integer_equalities=comparisons)


def guardian_controller(visit):
    """Observed World/LevelHelic_30 behavior only. Its meaning is under review."""
    end=(visit["boundary"] or {}).get("tick")
    return [(t,*key[5:]) for _,t,key in visit["rows"]
            if key[:5]==("Helic_30",13,2,12,0) and (end is None or t<=end)]


def guardian_reactions(visit,pools):
    """Match fixed-actor changes to consecutive living HP samples in one visit.

    The HP change is independent of the object, the shooter and any later
    campaign outcome. Keep the next guardian transition for phase review.
    """
    end=(visit["boundary"] or {}).get("tick")
    edges=[(t,key[5:]) for _,t,key in visit["rows"]
           if key[:5]==("Helic_30",14,11,13,0) and (end is None or t<=end)]
    results=[]
    for i,(tick,edge) in enumerate(edges):
        old,new=edge
        if old not in (2,3,4) or new not in (5,7):
            continue
        if tick-1 not in pools or tick not in pools:
            continue
        before,previous_max=pools[tick-1]
        after,maximum=pools[tick]
        if not (0<after<before<=maximum==previous_max and before-after==13):
            continue
        following=None
        if i+1<len(edges):
            t,(source,dest)=edges[i+1]
            if t>tick and source==new and pools.get(t)==(after,maximum):
                following=dict(tick=t,edge=(source,dest))
        results.append(dict(tick=tick,edge=edge,world_ticks=(tick-1,tick),
                            before=before,after=after,maximum=maximum,following=following))
    return results


def audit(visit, calls, stream, first=1, *, include_encounters=False):
    level=visit["level"]
    require(level in ACTORS,"need a reviewed fixed boss identity")
    actor,family,model,name,label=ACTORS[level]
    # campaign.guardian_progress verifies encounter tags independently.
    # The original setup-only checker continues to reject all locked runs.
    require(include_encounters or not any(tag[0] in ("BOSS","PHASE","END_BOSS")
                                          for tag in visit["applied"].values()),
            "encounter rules already active in this capture")
    boundary=visit["boundary"] or {}
    end=boundary.get("tick")
    pools={}
    cinematic=set()
    progress=[]
    prefix=f"{actor},".encode()

    def frames():
        for line in stream:
            if level=="Helic_30" and line.startswith(b"CELLS "):
                _,seq,*words=line.split()
                if int(seq)>=first and len(words)==45:
                    # Index 1159 is one-based. Word 35 also sets mask 64
                    # after the opening, even on misses and fresh visits.
                    progress.append((int(seq)-first+1,bool(int(words[36]) & 64)))
            if line.startswith(b"SCENE "):
                _,seq,token=line.split()
                if int(token):
                    cinematic.add(int(seq)-first+1)
            if line.startswith(b"WORLD "):
                _,tick,_,_,_,truncated,*entities=line.split()
                tick=int(tick)
                if tick>=first:
                    require(truncated==b"0","partial boss snapshot")
                    for entity in entities:
                        if entity.startswith(prefix):
                            _,fam,mdl,flags,hp,maximum,*_=entity.decode("ascii").split(",")
                            require((fam,mdl)==(name,label),"boss identity changed")
                            pools[tick-first+1]=int(flags),int(hp),int(maximum)
            yield line
            if end and line.startswith(b"WORLD ") and tick==end:
                break

    paired=verify_scene_stream(visit,first,frames())["paired"]
    require(not end or first+paired-1==end,"boundary outside recording")
    init=next((t for t,(_,_,maximum) in pools.items() if maximum>0),None)
    require(init and init-1 in pools and pools[init-1][2]==0,"no continuous native pool initialization")
    release=[]
    boss=[]
    hero=set()
    for line,frame,key in visit["rows"]:
        tag=visit["applied"].get(line) or visit["automatic"].get(line)
        if tag and tag[0]=="END_SCENE" and frame<init:
            release.append(frame)
        if key[1:]==(1,0,0,1,14,4):
            hero.add(frame)
        if key[1]==actor:
            require(key[2:4]==(family,model),"AI actor identity changed")
            if not key[4] and frame>=init:
                boss.append((frame,key[5:]))
    require(release and release[-1] in hero,"no confirmed hero handoff before setup")
    require(boss and boss[-1][0]<=paired,"boss behavior missing or outside recording")
    start,edge=boss[0]
    require(not any(release[-1]<=t<=start for t in cinematic),"overlapping cinematic")
    for t in range(init,start+1):
        require(t in pools,"missing pool at setup")
        flags,hp,maximum=pools[t]
        require(flags & 4 and not flags & 1 and hp==maximum>0,"inactive or damaged during setup")
    expected=[(init,"eProc_SetHitPoints"),(init,"eProc_SetHitPointsMax"),
              (start,"eFunc_ReseauWPLePlusProche"),(start,"eProc_ChangeMyComport")]
    reactions=guardian_reactions(visit,{t:(hp,maximum) for t,(flags,hp,maximum) in pools.items()
                                        if flags & 4 and not flags & 1}) if level=="Helic_30" else []
    watched={r["tick"]:[] for r in reactions}
    requests=[]
    checks=hits=0
    for row in calls:
        where,tick,uid,rule,node,result=row.split()
        require(where==level,"mixed AI visits")
        if int(uid)==actor and int(tick) in watched:
            watched[int(tick)].append((rule,node,result))
        if int(uid)==actor and node=="eCond_HitByCollider" and int(tick)>=start:
            require(result in ("0","1"),"invalid collider result")
            checks+=1
            hits+=int(result)
        if result!="-1":
            continue
        if int(uid)==actor and expected and (int(tick),node)==expected[0]:
            expected.pop(0)
        if int(tick)==paired and node in ("eProc_ChangeMap","eProc_ChangeMapNoAutosave"):
            requests.append(int(uid))
    require(not expected,"missing or out-of-order native setup calls")
    for reaction in reactions:
        reaction["damage_branch"]=guardian_damage_branch(watched[reaction["tick"]])
        reaction["operands"]=guardian_operands(watched[reaction["tick"]])
    candidate=None
    if len(progress)==paired and all(t==i for i,(t,_) in enumerate(progress,1)):
        candidate=dict(initial=progress[0][1],final=progress[-1][1],
                       changes=[(t,b) for (_,a),(t,b) in zip(progress,progress[1:]) if a!=b])

    # This combination warrants inspection of the exit and its controller.
    # A retired body can be one phase, and a map transfer can be a retreat.
    retired=[r for r in visit["retired"] if
             (r["actor"],r["family"],r["model"])==(actor,family,model)]
    review=False
    if len(retired)==1 and boundary.get("event")=="EXIT" and len(requests)==1 and 1<=requests[0]<=65536:
        death=retired[0]["frame"]
        previous=pools.get(death-1)
        review=bool(start<death<=paired and previous and previous[0]&4 and
                    not previous[0]&1 and previous[1]>0 and
                    previous[2]==retired[0]["maximum"] and
                    all(hp==0 for t,(_,hp,_) in pools.items() if t>=death))
    return dict(level=level,actor=actor,paired=paired,handoff=release[-1],
                pool=init,maximum=pools[init][2],activation=start,edge=edge,
                guardian_reactions=reactions,reaction_calls=watched,
                guardian_controller=guardian_controller(visit),candidate_bit_1159=candidate,
                collider_checks=checks,collider_hits=hits,final_map_requests=requests,
                damaged_samples=sum(0<hp<maximum for _,hp,maximum in pools.values()),
                retired=retired,boundary=boundary or None,review_retirement_and_exit=review)


def inspect(folder):
    traces=sorted(folder.glob("*.trace"))
    require(traces,"no native trace")
    visits=parse_trace(traces[0].read_bytes())
    require(len(visits)==1,"use an isolated visit")
    worlds=list(folder.glob("*.world.log"))
    first=1
    if not worlds:
        worlds=list(folder.glob("*/world.txt"))
        require(len(worlds)==1,"need a single survey world")
        maps=[row.split() for row in worlds[0].with_name("maps.txt").read_text().splitlines()]
        levels=[(int(t),name) for t,name in maps if name.lower()!="menu"]
        require(len(levels)==1 and levels[0][1]==visits[0]["level"],"mixed survey levels")
        first=levels[0][0]
    require(len(worlds)==1,"ambiguous host world")
    with worlds[0].open("rb") as stream, traces[0].with_suffix(".trace.ai").open() as calls:
        return audit(visits[0],calls,stream,first)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures",nargs="+",type=Path)
    for folder in parser.parse_args().captures:
        try:
            print(json.dumps(dict(capture=str(folder),**inspect(folder))))
        except (OSError,ValueError) as error:
            raise SystemExit(f"{folder}: {error}") from error
