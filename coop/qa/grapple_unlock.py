"""Check for a Bast_22 machine rescue and a new native grapple unlock.

python -B qa/grapple_unlock.py --seat 1 --route 120:1 12:33 120:0 --observe
python -B qa/grapple_unlock.py --resupply --observe --watch-barrel
python -B qa/grapple_unlock.py --all-panels --observe --watch-barrel
python -B qa/grapple_unlock.py --all-panels --observe --watch-barrel --late-entry --after 4200
python -B qa/grapple_unlock.py --all-panels --rescuer-departure --after 4200
The departure trial releases P2 after the final throw, observes the original
three sockets through the native rescue and save, then tests a fresh P2.
It requires the optional native grapple material trace.
Use --exit-route TICKS:MASK ... instead of --late-entry to attempt the next
map by P2 input. Verify the resulting directory with grapple_transfer.py.
Add --test-checkpoint 9100 to request an explicit diagnostic save at or after
that local tick. This changes capture timing only. A successful restore of
this save does not establish that the map saves automatically on rescue.
python -B qa/grapple_unlock.py --offline buildlogs/evidence/rescue-NEW --observe
python -B qa/grapple_unlock.py --offline buildlogs/evidence/rescue-NEW

The short example explores movement only. Verification needs a route through
the whole rescue, with at least 30 ticks after the award. Use grapple_script.py
to check the retail rule identities. Transfer and guest persistence are separate.

--resupply starts the measured route toward panel 23, then steers P2 back
to the dispenser and toward panel 22. Check each outcome separately with
python -B -m world.barrel_panels DIRECTORY --panel 23 (or --panel 22).
--all-panels adds another return for panel 19. Inspect the panel sequence
with python -B -m world.barrel_panels DIRECTORY --panels 23 22 19.
"""
import argparse
import asyncio
from functools import partial
import json
import math
from pathlib import Path
import tempfile

if __package__:
    from . import grapple_live as g
    from .projectile_heading import facing
else:
    import grapple_live as g
    from projectile_heading import facing


# The opening from rescue-fgrfz4i7. Its barrel reached panel 23 at tick
# 2636. A route is an input recipe, not evidence that a later run hit it.
FIRST_PANEL = [(375,1),(60,9),(227,8),(110,0),(114,5),(76,4),(25,0),
               (45,6),(68,4),(157,1),(121,4),(24,5),(110,0),(305,4),
               (116,5),(160,4),(55,5),(137,4),(40,5),(6,4),(45,0),
               (8,32),(120,0)]
COMBINED_WATCH="21,45,48"


def observe(folder):
    """Report the actual host input changes and positions in a partial run."""
    meta=json.loads((folder/"route.json").read_text())
    seat=meta["seat"]
    g.check(meta["level"]=="Bast_22" and seat in range(1,5), "Expected a Bast_22 route")
    keys,hero,barrel={},{},{}
    for kind,t,*fields in g.records(folder,"*.world.log"):
        t=int(t)
        if kind=="KEYS":
            keys[t]=(int(fields[seat-1]),int(fields[seat+3]),int(fields[seat+7])>>16)
        elif kind==("STATE" if seat<=2 else "EXTRA"):
            i=(0,4,1,6)[seat-1]
            if seat==1 or (seat==2 and int(fields[3])) or (seat>2 and int(fields[0]) & (1<<(seat-1))):
                hero[t]=tuple(map(float,fields[i:i+3]))
        elif kind=="WORLD":
            for entry in fields[4:]:
                item=entry.split(",")
                if item[:3]==["21","tonneau_boum","BNT_TonneauFuse"]:
                    barrel[t]=tuple(map(float,item[6:9]))
    ticks=sorted(t for t in hero.keys() & keys.keys() if t>=meta["handoff"])
    g.check(ticks,"Missing player positions after handoff")
    print(f"P{seat} tick mask facing clip xyz")
    for t in ticks:
        mask,yaw,clip=keys[t]
        if (t in (ticks[0],ticks[-1]) or t%60==0 or t-1 not in keys or keys[t-1][0]!=mask):
            print(t,mask,round(facing(yaw),1) if yaw else "-",clip,*[round(x,2) for x in hero[t]])
    distances={t:math.dist(hero[t],barrel[t]) for t in ticks if t in barrel}
    if distances:
        t=min(distances,key=distances.get)
        print("Closest recorded barrel 21",round(distances[t],3),"at",t,
              "hero",hero[t],"barrel",barrel[t])
    else:
        print("Barrel 21 absent from matching host samples")
    if meta.get("watch") in ("21",COMBINED_WATCH):
        prefix=sorted(folder.glob("*.trace"))[0].stem if "exit_inputs" in meta else "*"
        calls=[(int(t),name,int(value)) for level,t,uid,rule,name,value in g.records(folder,prefix+".trace.ai")
               if level=="Bast_22" and uid=="21"]
        tested=[(t,v) for t,name,v in calls if name=="eCond_CollidePersoZDENoWithPersoZDENo"]
        overlap=[t for t,v in tested if v==1]
        copies=[t for t,name,v in calls if name=="eProc_SetPersoAtModulePosition"]
        print("Barrel 21 native collision tests",len(tested),"positive",len(overlap),
              "first positive tick",overlap[0] if overlap else "-")
        print("Barrel 21 module copies",len(copies),"first tick",copies[0] if copies else "-")
        for node in ("eProc_ImposeSpeed","eFunc_JumpImpulsion","eProc_DesactivateObject"):
            print("Barrel 21",node,[t for t,name,_ in calls if name==node])
        if any(folder.glob("*.trace")):
            hits=[(int(r[1]),int(r[3])) for r in g.records(folder,prefix+".trace")
                  if r[0]=="EDGE" and r[2]=="Bast_22" and r[3] in ("19","22","23")
                  and r[4:]==["14","18","0","2","3"]]
            print("Native panel transitions (tick, panel)",hits)
    print("Route observation only. No contact, carry or unlock asserted.")


def verify(cells,edges,observations):
    """One visit, with host world and local AI ticks starting together."""
    g.check(cells and set(cells)==set(range(1,len(cells)+1)), "Incomplete host cell history")
    raised=[t for t in range(1,len(cells)+1) if cells[t][g.WORD] & (1<<g.BIT)]
    g.check(raised and raised[0]>1, "Expected World bit 1095 to change from clear to set")
    award=raised[0]
    g.check(raised==list(range(award,len(cells)+1)) and len(raised)>30,
            "Missing sustained grapple award")
    # grapple_script.py checks the exact controller rules. Its first three
    # rules test object validity, and rule four sets bit 28 and enters 3.
    completed=[t for t,uid,a,b in edges if (uid,a,b)==(48,2,3) and t<=award]
    g.check(len(completed)==1, "Expected one machine completion before the unlock")
    done=completed[0]
    for rule,uid in enumerate((19,22,23),1):
        hits=[t for t,actor,a,b in edges if (actor,a,b)==(uid,2,3) and t<=done]
        g.check(len(hits)==1, f"Missing or ambiguous panel hit for machine {uid}")
        readings=[(t,v) for t,r,name,v in observations
                  if r==rule and name=="eCond_IsValidObject" and t<=done]
        g.check(readings and readings[-1]==(done,0) and any(t<=hits[0] and v==1 for t,v in readings),
                f"Missing transition from valid to missing for machine {uid}")
    g.check((done,4,"eCond_Equal",1) in observations and
            (done,4,"eProc_ChangeOneCustomBit",-1) in observations,
            "Controller 48 did not confirm the three-machine threshold and set the scene bit")
    scene=[(t,a,b) for t,uid,a,b in edges if uid==45 and t<=award]
    g.check(scene and scene[0][1:]==(1,6) and scene[0][0]<=done
            and any(t>=done and a==6 for t,a,b in scene)
            and done<=scene[-1][0]<=award and scene[-1][2]==2,
            "Ly scene 45 did not reach its award behavior after the rescue")
    return done,scene[-1][0],award


def audit(folder,*,departure=None):
    meta=json.loads((folder/"route.json").read_text())
    g.check(meta.get("level")=="Bast_22" and meta.get("watch") in ("48","21",COMBINED_WATCH) and
            "synthetic_grapple_bit" not in meta and not (folder/"entry-update.log").exists(),
            "Expected a fresh Bast_22 rescue trial with controller 48 watched")
    # A two-visit transfer has a separate native trace per process, but
    # one continuous host stream. Only the outgoing visit can earn this bit.
    prefix,exit_tick=departure if departure else ("*",None)
    ai=[]
    watched=set()
    for level,t,uid,rule,name,value in g.records(folder,prefix+".trace.ai"):
        if level!="Bast_22":
            continue
        if name.startswith(("eCond_","eProc_","eFunc_")):
            watched.add(uid)
        if uid=="48":
            ai.append((int(t),int(rule),name,int(value)))
    if meta["watch"] in ("21",COMBINED_WATCH):
        g.check({"21","45","48"}<=watched,
                "Barrel trace must also contain controller 48 and scene 45 calls")
    trace=list(g.records(folder,prefix+".trace"))
    g.check([r for r in trace if r[0]=="VISIT"]==[["VISIT","1","Bast_22"]],
            "Need one uninterrupted Bast_22 visit")
    actors={19:(14,18),22:(14,18),23:(14,18),45:(29,35),48:(32,38)}
    edges=[tuple(map(int,[r[1],r[3],r[7],r[8]])) for r in trace
           if r[0]=="EDGE" and r[2]=="Bast_22" and r[6]=="0" and
           actors.get(int(r[3]))==(int(r[4]),int(r[5]))]
    path,=folder.glob("*.world.log")
    cells=g.samples(path,host=True,channel=b"CELLS")
    ticks=[(int(r[1]),int(r[2])) for r in g.records(folder,prefix+".interaction.log")
           if r[0]=="LEVEL" and r[3]=="Bast_22" and (not departure or int(r[1])<exit_tick)]
    if departure:
        cells={t:v for t,v in cells.items() if t<exit_tick}
        g.check(len(cells)==exit_tick-1,"Missing pre-departure host ticks")
    g.check(ticks==[(t,t) for t in range(1,len(cells)+1)],
            "Bast_22 native AI and host world ticks do not match")
    print("Bast_22 panel, controller and Ly edges",edges,"watched calls",len(ai),
          "host ticks",len(cells))
    done,scene,award=verify(cells,edges,ai)
    seat=meta["seat"]
    g.check(seat in (1,2,3,4) and any(r[0]=="KEYS" and int(r[1])<done and int(r[seat+1])
            for r in g.records(folder,"*.world.log")), "Missing player input before rescue")
    print("PASS machine threshold",done,"Ly behavior 2",scene,"World bit 1095",award)
    return done,scene,award


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    group=parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--route",nargs="+",type=g.step)
    group.add_argument("--offline",type=Path)
    group.add_argument("--resupply",action="store_true",
                       help="Replay P2's approach to panel 23 and steer back for a second barrel")
    group.add_argument("--all-panels",action="store_true",
                       help="Replay P2's first approach and return twice for panels 22 and 19")
    parser.add_argument("--observe",action="store_true",help="Report movement without checking the rescue")
    parser.add_argument("--after",type=int,help="Neutral ticks after the final --all-panels throw (default 1200)")
    parser.add_argument("--late-entry",action="store_true",
                        help="After --all-panels, record air shots from original P2 and replacement P4")
    parser.add_argument("--rescuer-departure",action="store_true",
                        help="After the last P2 throw, release the rescuer before the native award")
    parser.add_argument("--exit-route",nargs="+",type=g.step,metavar="TICKS:MASK",
                        help="After --all-panels, steer P2 toward the native exit")
    parser.add_argument("--test-checkpoint",type=int,metavar="TICK",
                        help="With --all-panels, request a diagnostic save after TICK")
    parser.add_argument("--watch-barrel",action="store_true",
                        help="With --route and --observe, trace barrel 21's contact and carry calls")
    parser.add_argument("--seat",choices=(1,2,3,4),type=int,default=2)
    args=parser.parse_args()
    options={}
    if args.late_entry and not args.all_panels:
        parser.error("--late-entry requires --all-panels")
    if args.rescuer_departure and (not args.all_panels or args.exit_route or args.late_entry or
                                   args.test_checkpoint is not None):
        parser.error("--rescuer-departure needs --all-panels and an unforced native save")
    if args.exit_route and (not args.all_panels or args.late_entry or args.test_checkpoint is not None):
        parser.error("--exit-route needs --all-panels without --late-entry or --test-checkpoint")
    if args.test_checkpoint is not None and (not args.all_panels or not 5400<=args.test_checkpoint<=21000):
        parser.error("--test-checkpoint needs --all-panels and 5400 to 21000 ticks")
    if args.after is not None and (not args.all_panels or not 150<=args.after<=15000):
        parser.error("--after requires --all-panels and 150 to 15000 ticks")
    if args.resupply or args.all_panels:
        if args.seat!=2:
            parser.error("The dispenser route is measured for seat 2")
        if args.resupply and not args.observe:
            parser.error("--resupply requires --observe")
        if __package__:
            from .grapple_resupply import AllPanels, LIMIT, Resupply
        else:
            from grapple_resupply import AllPanels, LIMIT, Resupply
        args.route=FIRST_PANEL
        scenario=AllPanels if args.all_panels else Resupply
        tail=args.after or scenario.final_rest
        options=dict(scenario=partial(scenario,rest=tail) if args.all_panels else scenario,
                     extra_ticks=len(scenario.targets)*(LIMIT+160)+tail)
    if args.watch_barrel and not (args.observe and args.route):
        parser.error("--watch-barrel needs a new --route recording with --observe")
    folder=args.offline
    if not folder:
        root=g.ROOT/"buildlogs/evidence"
        root.mkdir(exist_ok=True,parents=True)
        folder=Path(tempfile.mkdtemp(prefix="rescue-",dir=root))
        print("Evidence",folder,flush=True)
        args.watch=(COMBINED_WATCH if args.all_panels else "21") if args.watch_barrel else "48"
        args.grapple_unlocked=False
        if args.rescuer_departure:
            from qa.grapple_entry import RescuerDeparture
            args.watch=COMBINED_WATCH
            options["scenario"]=partial(RescuerDeparture,folder=folder,rest=tail)
            options["extra_ticks"]+=600
        if args.late_entry:
            if __package__:
                from .grapple_entry import LateEntry
            else:
                from grapple_entry import LateEntry
            options["scenario"]=partial(LateEntry,folder=folder,rest=tail)
            options["extra_ticks"]+=600
        if args.exit_route:
            if __package__:
                from .grapple_entry import Departure
            else:
                from grapple_entry import Departure
            options["scenario"]=partial(Departure,folder=folder,rest=tail,route=args.exit_route)
            options["extra_ticks"]+=sum(duration for duration,_ in args.exit_route)+1200
        from qa.puzzle_capture import capture
        with capture(folder,"bast"):
            asyncio.run(g.capture(folder,args,level="Bast_22",**options))
    if args.observe:
        observe(folder)
    elif args.rescuer_departure or (args.offline and
            "rescuer_departure" in json.loads((folder/"route.json").read_text())):
        from qa.grapple_entry import audit_departure
        print("PASS natural rescue after P2 departure",audit_departure(folder))
    elif args.exit_route:
        from qa.grapple_transfer import verify_transfer
        print("PASS natural grapple transfer",verify_transfer(folder))
    else:
        audit(folder)
