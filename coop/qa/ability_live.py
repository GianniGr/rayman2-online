"""Private four-peer native movement probe. Default compares one and two A presses."""
import argparse
import asyncio
import json
import math
import os
from pathlib import Path
import re
import tempfile
from itertools import groupby

if __package__:
    from .controls_live import Client, Frame, IDLE, Peer, ROOT, check, motion
    from .intro_live import Intro, run_private
    from .water_hazard import audit as audit_hazard
else:
    from controls_live import Client, Frame, IDLE, Peer, ROOT, check, motion
    from intro_live import Intro, run_private
    from water_hazard import audit as audit_hazard


JUMP = 16
# All three paths run off the same Learn_40 ledge at slightly different
# times. The fourth player repeats it with left Ctrl held.
FALL = [(80,9,9,9),(12,25,9,73),(14,9,25,89),(10,41,9,73),(13,9,41,105),(120,9,9,73)]
SWIM = [(140,1,4,8),(40,17,20,24),(80,2,8,4)]
# P1 copies P4, P2 enters the same pool on a different bearing, P3 stays dry.
HAZARD = [(230,9,0,9),(90,9,0,8),(150,9,0,8),(150,0,0,0)]

# Surveyed personal ID, family and model. This isolated diagnostic permits
# a single placement near the object. No native attachment is injected.
CONTACTS = {
    "Plum_10": "119:prune:BNT_ThePrune",
    "Cask_10": "41:tonneau_boum:BNT_TonneauFuse",
    "Cask_30": "23:tonneau_boum:BNT_TonneauFuse",
    "Earth_20": "22:plate_forme:IVP_plateforme",
    "Helic_30": "16:PF_Stalac:STN_pied_jack_o",
    "Nave_15": "93:planches:STN_planches",
    "Rodeo_10": "19:obus:MIC_Obus_Comple",
    "Vulca_10": "31:matos_volcan:OLD_pf_volcan",
    "Whale_00": "72:poisson_rigol:STN_kisscoule",
}


def route_inputs(masks,pair_p1=None):
    return (masks[pair_p1-2] if pair_p1 else 0,*masks)


class Ability(Intro):
    async def play(self, address, report):
        self.tasks.append(asyncio.create_task(self.send()))
        level = report["level"]
        for slot,target in enumerate((0,*report["join_ticks"]),1):
            if slot > 1:
                await self.wait(lambda: min(self.ticks()) >= target, "Missing entry", 20+target/30)
            client = await Client.connect(address, claim=True)
            peer = Peer(client,level)
            self.peers.append(peer)
            check(client.slot == slot, "Unexpected seat")
            client.writer.write(b"ACTIVE\nEXTRA\nKEYS\n")
            await client.writer.drain()
            self.tasks.append(asyncio.create_task(peer.receive()))
        await self.wait(lambda: min(self.ticks()) >= report["handoff"], "Missing handoff", 20+report["handoff"]/30)
        await self.hold(IDLE, 24)
        if report["route"]:
            begin = max(self.ticks())+1
            for duration, *masks in report["route"]:
                self.inputs = route_inputs(masks,report.get("pair_p1"))
                first = max(self.ticks())+1
                await self.wait(lambda: min(self.ticks()) >= first+duration-1,
                                f"Route stalled at {first}", 8+duration/30)
                report["trials"].append(dict(start=first,end=min(self.ticks()),masks=masks))
            rest = await self.hold(IDLE,24)
            if report["natural_return"]:
                await self.wait(lambda: min(self.ticks())>=1110, "Return stalled", 32)
                report["returned"] = []
                for i,mask in enumerate((2,4,8),1):
                    moving = await self.hold(tuple(mask if s==i else 0 for s in range(4)),18)
                    report["returned"].append(motion(moving,i))
                    rest = await self.hold(IDLE,24)
            for tick in range(begin,rest[-1].tick+1):
                samples = [p.frames.get(tick) for p in self.peers]
                check(None not in samples and len(set(samples))==1, f"Peer mismatch at {tick}")
            return
        if report["safe_return"]:
            # The regression build notifies P2's death at tick 120. Separate
            # P1 from P2 so a successful return must actually move the actor.
            lead = motion(await self.hold((1,0,0,0), 16), 0)
            report["lead"] = lead
            check(lead["moved"], "P1 did not separate from P2")
            await self.hold(IDLE,18)
            # Give the separated P1 a head start. A simultaneous hold can
            # select a guest standing at the corpse, testing no relocation.
            await self.wait(lambda: min(self.ticks()) >= 670, "Missing jump window", 24)
            jump = await self.hold((JUMP,0,0,0),14)
            report["takeoff"] = jump[0].tick
            await self.hold((0,0,JUMP,JUMP),14)
            rest = await self.hold(IDLE,130,10)
            for tick in range(670,rest[-1].tick+1):
                samples = [p.frames.get(tick) for p in self.peers]
                check(None not in samples and len(set(samples)) == 1, f"Peer mismatch at {tick}")
            returned = motion(await self.hold((0,2,0,0),16),1)
            report["returned"] = returned
            await self.hold(IDLE,18)
            check(returned["moved"], "P2 cannot move independently after return")
            return
        # A first tap produces a grounded jump. The second tap is near
        # the apex, matching the observed P2 Morb_20 movement trace.
        for repeat in ((2,4), (3,)):
            baseline = await self.hold(IDLE, 12)
            first = await self.hold((0,JUMP,JUMP,JUMP), 14)
            await self.hold(IDLE, 17)
            second = await self.hold(tuple(JUMP if i in repeat else 0 for i in range(1,5)), 10)
            end = await self.hold(IDLE, 145, 12)
            a,b = baseline[-1].tick, end[-1].tick
            trial = dict(start=a, end=b, rise=first[0].tick, press=second[0].tick, repeat=repeat)
            report["trials"].append(trial)
            print("Trial",trial,flush=True)
            for tick in range(a,b+1):
                samples = [p.frames.get(tick) for p in self.peers]
                check(None not in samples and len(set(samples)) == 1, f"Peer mismatch at {tick}")


def measurements(rows, seat, trial):
    a,b = trial["start"], trial["end"]
    seq = [rows[t,seat] for t in range(a,b+1)]
    check(len({r[3] for r in seq}) == 1, f"P{seat} generation changed")
    keys, flags, clips, xyz = [], [], [], []
    for r in seq:
        wanted,bound,active,duplicate,state,anim = map(int,r[5:11])
        check(wanted == active and not wanted & ~bound and wanted in (0,JUMP),
              f"P{seat} incorrect native input at {r[1]}")
        keys.append(wanted)
        flags.append(state)
        clips.append(anim >> 16)
        xyz.append(tuple(map(float,r[11:])))
    check(not keys[0] and not keys[-1] and flags[0] == 1 and flags[-1] == 1,
          f"P{seat} missing grounded baseline or return")
    press = [i for i in range(1,len(seq)) if keys[i] and not keys[i-1]]
    paired = seat in trial["repeat"]
    check(len(press) == 1+int(paired), f"P{seat} unexpected key edges {press}")
    check(flags[press[0]] == 1 and (not paired or flags[press[1]] == 0),
          f"P{seat} invalid ground/air press")
    check(all(math.dist(x,y) < 1 for x,y in zip(xyz,xyz[1:])), f"P{seat} teleport")
    z = [v[2] for v in xyz]
    top = max(range(len(z)), key=z.__getitem__)
    height = z[top]-z[0]
    check(height > 2 and abs(z[-1]-z[0]) < .2, f"P{seat} invalid jump height or landing")
    landed = next(i for i in range(top+1,len(z)) if flags[i] == 1)
    check(all(x==0 for x in flags[press[0]+2:landed]), f"P{seat} unexpected attachment")
    return dict(seat=seat, press=[a+i for i in press], paired=paired, origin=xyz[0], height=height,
                descent=landed-top, airborne_clips=sorted(set(clips[press[0]+2:landed])),
                shared_key_bindings=bool(int(seq[press[0]][8]) & JUMP))


def recovery_frames(folder,level,a,b):
    log, = folder.glob("*.world.log")
    frames = {}
    channels = {"STATE","EXTRA","WORLD","MAXHP","LIFE","OWNERS","KEYS","SCENE","EGATE"}
    with log.open() as stream:
        for line in stream:
            kind, tick, *v = line.split()
            t = int(tick)
            if a<=t<=b and kind in channels:
                f = frames.setdefault(t,{})
                check(kind not in f,f"Duplicate {kind} at {t}")
                f[kind] = v
    # MOVE1, LIFE and the wire share a clock in these single-visit probes.
    log, = folder.glob("*.interaction.log")
    clock = [r[1:] for r in map(str.split,log.read_text().splitlines())
             if r[0]=="LEVEL" and a<=int(r[1])<=b]
    check(clock==[[str(t),str(t),level] for t in range(a,b+1)],"Missing or shifted recovery clock")
    owners = frames[a]["OWNERS"]
    check(len(owners)==len(set(owners))==4 and min(map(int,owners))>0,"Expected four distinct owners")
    for t in range(a,b+1):
        f = frames[t]
        check(f.keys()==channels and f["OWNERS"]==owners and f["SCENE"]==f["EGATE"]==["0"]
              and f["STATE"][3]=="1" and f["EXTRA"][0]=="12",f"Lost party or control at {t}")
        state, extra = f["STATE"], f["EXTRA"]
        xyz = tuple(tuple(map(float,p)) for p in (state[:3],state[4:7],extra[1:4],extra[6:9]))
        keys = tuple(map(int,f["KEYS"]))
        f["pose"] = Frame(t,xyz,keys[:4],keys[4:8])
        f["hp"] = tuple(map(int,f["WORLD"][:2]+[extra[4],extra[9]]))
        f["life"] = tuple(map(int,f["LIFE"]))
        check(f["MAXHP"]+[extra[5],extra[10]]==["30"]*4 and f["hp"][0]==12
              and len(f["life"])==5 and not f["life"][0]&~14 and not f["life"][1],
              f"Bad survivor or cap at {t}")
    return frames


def recovery_motion(frames,rows,travel,seat,count):
    i = seat-1
    first,last = travel["ticks"]
    samples = [frames[t]["pose"] for t in range(first,last+1)]
    mask = 1<<i
    check(travel["seat"]==seat and travel["mask"]==mask and travel["moved"]
          and len(samples)==count
          and all(f.held==tuple(mask if j==i else 0 for j in range(4)) for f in samples),
          f"Unconfirmed P{seat} recovery input")
    measured = motion(samples,i)
    check(measured["moved"] and all(list(measured[k])==list(travel[k]) for k in ("start","end","yaw"))
          and (seat==1 or all(int(rows[t,seat][5])==int(rows[t,seat][7])==mask
                              and int(rows[t,seat][6])&mask and int(rows[t,seat][9])==1
                              for t in range(first,last+1))), f"P{seat} missing independent motion")


def recovery_receipts(events,returns,natural):
    # Both samples are live actor readbacks. Never infer B from MAXHP,
    # CELLS, the last published H, or the life-imposed spectator zero.
    raw, support, placed = {}, set(), {}
    for kind,t,*v in events:
        if kind not in ("RETURN_HP","RETURN_SUPPORT"):
            continue
        tick = int(t)
        if kind=="RETURN_SUPPORT":
            check(v==["1",t] and tick not in support, f"Wrong or duplicate P1 support at {t}")
            support.add(tick)
            continue
        phase,s,owner,lease,h,c,l,b = v
        seat = int(s)
        died,back,who,generation = returns[seat]
        hp,cap,limit,restart = map(int,(h,c,l,b))
        check((owner,lease)==(who,generation) and (cap,limit,restart)==(30,110,12),
              f"Wrong native identity, cap or restart HP P{s} at {t}")
        if phase=="RAW":
            check(tick==died and seat not in raw and hp==(10 if natural else 12),
                  f"Wrong pre-zero health P{s} at {t}")
            raw[seat] = hp,restart
        else:
            check(seat in raw and seat not in placed and tick==back and tick in support
                  and phase==("VERIFIED" if natural else "FALLBACK"),
                  f"Unbound placement or wrong death source P{s} at {t}")
            # Fresh I22 here is positive: keep H. The injected notification
            # has no script proof, so only that case must refill to C.
            check(hp==(raw[seat][0] if natural else cap) and restart==raw[seat][1],
                  f"Wrong native current or restart HP P{s} at {t}")
            placed[seat] = hp,restart
    check(placed.keys()==returns.keys() and support=={v[1] for v in returns.values()},
          "Incomplete native return health or support receipts")
    return placed


def audit_recovery(folder,report,rows):
    natural = report["natural_return"]
    travels = report["returned"] if natural else [report["returned"]]
    check(len(travels)==(3 if natural else 1),"Missing recovery trial")
    a = report["trials"][0]["start"] if natural else 119
    b = travels[-1]["ticks"][-1]
    frames = recovery_frames(folder,report["level"],a,b)
    log, = folder.glob("*.life.log")
    events = [line.split() for line in log.read_text().splitlines()]
    state = {}
    for kind,t,*v in events:
        if kind=="LIFE":
            check(int(t) not in state,f"Duplicate LIFE {t}")
            state[int(t)] = list(map(int,v))
            if a<=int(t)<=b:
                mask,*timers = frames[int(t)]["life"]
                remaining = min((n for i,n in enumerate(timers) if mask&(1<<i)),default=0)
                check(len(v)==5 and state[int(t)][:2]==[mask,remaining],f"Native LIFE mismatch at {t}")
    if not natural:
        recovery_motion(frames,rows,report["lead"],1,16)
        check(state[720]==[2,0,0,0,1] and 670<=report["takeoff"]<720
              and all(any(frames[t]["pose"].held[i]==JUMP for t in range(670,720))
                      and frames[720]["pose"].xyz[i][2]-frames[670]["pose"].xyz[i][2]>1
                      for i in (0,2,3)), "Expected all survivors airborne at expiry")
        check(all(f["life"][0] in (0,2) and f["hp"][2:]==(12,12) for f in frames.values()),
              "Unexpected guest death or damage")
    returns = {}
    for seat,travel in enumerate(travels,2):
        i = seat-1
        bit = 1<<i
        fallen = [t for t in range(a,b+1) if frames[t]["life"][0]&bit]
        check(fallen, f"P{seat} missed the fall")
        died,back = fallen[0],fallen[-1]+1
        expiry = died+600
        check(a<died and fallen==list(range(died,back)) and back<travel["ticks"][0]
              and (expiry<=back<=expiry+2 and back<1110 if natural else died==120 and back>expiry),
              f"P{seat} repeated death or wrong countdown {died} -> {back}")
        def pos(t):
            return frames[t]["pose"].xyz[i]
        if natural:
            check(pos(a)[2]-pos(died)[2]>5,f"P{seat} never fell")
            # This fresh ledge run costs two HP, then I22 runs to completion
            # with positive H. An actual zero/restart is a different case.
            views = [(int(r[1]),int(r[3]),int(r[4])) for r in events
                     if r[0]=="DEATH_VIEW" and int(r[2])==seat]
            check(views==[(t,22,k) for t in range(died-104,died+1)
                          for k in ((0,5) if t==died else (0,5,127))], f"P{seat} missing I22 fall")
            recovery = [r[1:] for r in events if r[0]=="RECOVER" and int(r[2])==seat]
            check(len(recovery)==1+int(back%60==0) and all(
                  r[:3]==[str(back),str(seat),"22"] and r[3]==r[4] and int(r[3])>0 for r in recovery),
                  f"P{seat} missing native behavior recovery")
        check(state[died][0]==frames[died]["life"][0] and state[back][0]==frames[back]["life"][0]
              and state[back][2]&state[back][3]&1 and state[back][4]==2
              and math.dist(pos(back-1),pos(back))>.1
              and all(math.dist(pos(t),frames[t]["pose"].xyz[0])<.1
                      for t in range(back,travel["ticks"][0])),
              f"No native relocation beside safe P1 at {back}")
        lease = rows[died,seat][3]
        check(int(lease)>0,f"Missing P{seat} generation")
        restored = 10 if natural else 30
        for t in range(a,b+1):
            pre = 10 if natural and t>=died-105 else 12
            hp = pre if t<died else 0 if t<back else restored
            timer = max(0,(expiry-t+59)//60) if died<=t<back else 0
            check(frames[t]["hp"][i]==hp and frames[t]["life"][seat]==timer
                  and (not died<=t<back or math.dist(pos(t),pos(died))<.1),
                  f"P{seat} wrong current HP or timer at {t}")
            # MOVE1 precedes physics; the first resumed step is back+1.
            row = rows.get((t,seat))
            check(row is None if died<t<=back else row and row[3]==lease,
                  f"P{seat} active during countdown or changed generation at {t}")
        recovery_motion(frames,rows,travel,seat,18 if natural else 16)
        returns[seat] = died,back,frames[a]["OWNERS"][i],lease
    notices = sorted((d-int(natural),1<<(s-1)) for s,(d,*_) in returns.items())
    check(sorted(tuple(map(int,r[1:])) for r in events if r[0]=="DEATH")==notices
          and sorted(t for t,v in state.items() if v[4]==2)==sorted(v[1] for v in returns.values()),
          "Unexpected death or placement attempt")
    placed = recovery_receipts(events,returns,natural)
    for seat,travel in enumerate(travels,2):
        died,back,owner,lease = returns[seat]
        hp,restart = placed[seat]
        check(frames[back]["hp"][seat-1]==hp,f"Native/wire HP mismatch P{seat}")
        travel.update(died=died,back=back,hp=hp,restart_hp=restart,
                      owner=int(owner),lease=int(lease))
    if natural:
        print("PASS natural deaths, verified positive HP and independent control on all three returns",flush=True)
    else:
        report.update(died=died,expiry=died+600,back=back,restored_hp=travel["hp"])
        print("PASS P2 waited",back-died-600,"ticks for landing and returned at full HP",flush=True)


def audit_swim(folder,report,rows):
    log, = folder.glob("*.trace")
    trace = log.read_text().splitlines()
    events = [r.split() for r in trace if r.startswith("ENTRY ")]
    check(len(events)==2 and events[0][2:]==["BEGIN","35"] and events[1][2:]==["END","35"],
          "Missing Whale_10 opening")
    start,end = [int(e[1]) for e in events]
    for edge in ("0 10 6","1 14 7"):
        check(f"EDGE {end-1} Whale_10 1 0 0 {edge}" in trace,"Wrong release state")
    path, = folder.glob("*.world.log")
    keys,owner,p1 = {},{},{}
    a,b = report["trials"][0]["start"],report["trials"][-1]["end"]
    with path.open() as stream:
        for line in stream:
            kind, tick, *v = line.split()
            t = int(tick)
            if kind=="KEYS":
                keys[t] = list(map(int,v))
            elif kind=="STATE":
                p1[t] = tuple(map(float,v[:3]))
            elif kind=="OWNERS":
                owner[t] = v
            elif kind in ("LIFE","EGATE","SCENE") and end<=t<=b:
                check(v[0]=="0",f"Unexpected {kind} at {t}")
    check(start<end-20<a and keys[end][8]>>16==50 and len(set(owner[end]))==4 and
          "0" not in owner[end] and all(owner[t]==owner[end] for t in range(end-20,b+1)),
          "Expected four unchanged owners at a swim handoff")
    check(max(math.dist(p1[t],p1[a]) for t in range(a,b+1))<.2,"Idle P1 moved")
    report["entry"] = [start,end]
    log, = folder.glob("*.life.log")
    water = [list(map(int,r.split()[1:])) for r in log.read_text().splitlines() if r.startswith("SWIM ")]
    if water:
        report["water_samples"] = {}
        for seat in range(1,5):
            samples = [v for tick,slot,*v in water if slot==seat and a<=tick<=b]
            report["water_samples"][seat] = dict(zip(("reflex7","swim","water_contact"),
                (sum(v[k] for v in samples) for k in range(3))))
        print("Water diagnostics",report["water_samples"],flush=True)
    endpoints = []
    for seat in (2,3,4):
        pos = lambda t: tuple(map(float,rows[t,seat][11:]))
        check(all(int(rows[t,seat][10])>>16==105 for t in range(end-20,end+1)) and
              math.dist(pos(end),p1[end])>8 and math.dist(pos(a),p1[a])<.1,
              f"P{seat} missing held clip or placement after release")
        seq = [rows[t,seat] for t in range(a,b+1)]
        check(len({r[3] for r in seq})==1 and all(int(r[5])==int(r[7]) and
              not int(r[5]) & ~int(r[6]) and not int(r[9]) & ~2 for r in seq),
              f"P{seat} lost input, changed lease or attached")
        check(max(math.dist(pos(t),pos(t+1)) for t in range(a,b))<1,
              f"P{seat} abrupt displacement during steering")
        phases = []
        for trial in report["trials"]:
            mask = trial["masks"][seat-2]
            phase = [t for t in range(trial["start"],trial["end"]+1)
                     if int(rows[t,seat][7])==mask and keys[t][seat-1]==mask]
            check(len(phase)>=30,f"P{seat} missing held mask {mask}")
            phases.append(phase)
        first,rise,last = phases
        travel = math.dist(pos(first[0])[:2],pos(first[-1])[:2])
        dz = pos(rise[-1])[2]-pos(rise[0])[2]
        yaw = {keys[t][seat+3] for t in first+rise+last}
        clips = {int(r[10])>>16 for r in seq if int(r[10])}
        check(travel>10 and abs(pos(first[0])[2]-pos(first[-1])[2])<.3 and
              dz>2 and len(yaw)>10 and 0 not in yaw, f"P{seat} steering or ascent missing")
        check(all(math.dist(pos(first[-1]),other)>10 for other in endpoints),
              f"P{seat} shadowed another seat")
        endpoints.append(pos(first[-1]))
        result = dict(seat=seat,horizontal=travel,ascent=dz,yaws=len(yaw),clips=sorted(clips),
                      handoff_swim_ticks=sum(bool(int(rows[t,seat][9])&2) for t in range(end,a)),
                      steering_swim_ticks=sum(bool(int(r[9])&2) for r in seq),
                      animated=50 in clips and 105 not in clips and len({r[10] for r in seq})>4)
        print("Opening",result,flush=True)
        report["results"].append(result)
    check(all(r["animated"] for r in report["results"]), "Swimmer animation did not advance")
    check(all(r["steering_swim_ticks"]==b-a+1 for r in report["results"]),
          "Native swim mode dropped during steering")
    if water:
        check(all(min(v["reflex7"],v["swim"])>=10 for v in report["water_samples"].values()),
              "Missing native swim behavior on one or more seats")
    print("PASS Whale_10 opening, independent steering and A ascent. Water depth unmeasured.",flush=True)


def compare_pair(folder,report,rows):
    """Compare host poses, stopping at first death. MOVE1 precedes physics."""
    seat=report["pair_p1"]
    a,b=report["trials"][0]["start"],report["trials"][-1]["end"]
    wire={}
    path,=folder.glob("*.world.log")
    with path.open() as stream:
        for line in stream:
            kind,t,*fields=line.split()
            t=int(t)
            if a<=t<=b and kind in ("KEYS","OWNERS","LIFE","STATE","EXTRA","WORLD"):
                frame=wire.setdefault(t,{})
                check(kind not in frame,f"Duplicate {kind} at {t}")
                frame[kind]=fields[:12]
    bit=1<<(seat-1)
    needed={"KEYS","OWNERS","LIFE","STATE","EXTRA","WORLD"}
    check(all(needed<=wire.get(t,{}).keys() for t in range(a,b+1)),"Incomplete paired host route")
    owners=wire[a]["OWNERS"]
    check(len(set(owners))==4 and "0" not in owners and all(frame["OWNERS"]==owners
          for frame in wire.values()),"Expected four stable route owners")
    mismatch,aligned,poses=[],[],{}
    dead=None
    for t in range(a,b+1):
        frame=wire[t]
        if int(frame["LIFE"][0]) & (1|bit):
            dead=(t,int(frame["LIFE"][0]))
            break
        state,extra,keys=frame["STATE"],frame["EXTRA"],frame["KEYS"]
        if seat==2:
            check(int(state[3]),f"Missing P2 pose at {t}")
            xyz,hp=state[4:7],frame["WORLD"][1]
        else:
            check(int(extra[0])&bit,f"Missing P{seat} pose at {t}")
            i=1+5*(seat-3)
            xyz,hp=extra[i:i+3],extra[i+3]
        p1,clone=tuple(map(float,state[:3])),tuple(map(float,xyz))
        poses[t]=(p1,clone,int(frame["WORLD"][0]),int(hp))
        if keys[0]!=keys[seat-1]:
            mismatch.append(t)
        elif int(keys[0]):
            row=rows.get((t,seat))
            check(row and row[3]==owners[seat-1] and row[5]==row[7]==keys[0] and
                  not int(row[7]) & ~int(row[6]),f"Unconfirmed paired P{seat} controls at {t}")
            aligned.append(t)
    check(aligned,"No matching nonzero controls for the selected pair")
    apart=next((t for t,(x,y,_,_) in poses.items() if math.dist(x,y)>1),None)
    summary=dict(seat=seat,matched_active_ticks=len(aligned),unequal_input_ticks=mismatch,
                 first_gap_over_one=apart,first_death=dead,lowest_z=[min(v[i][2] for v in poses.values())
                 for i in (0,1)],last_live=(max(poses),poses[max(poses)]))
    report["comparison"]=summary
    print("Paired host positions",summary,flush=True)


def audit_route(folder,report,rows):
    a,b = report["trials"][0]["start"], report["trials"][-1]["end"]
    if report.get("pair_p1"):
        compare_pair(folder,report,rows)
    path, = folder.glob("*.world.log")
    anchors = {}
    with path.open() as stream:
        for line in stream:
            row = line.split()
            if row[0] != "WORLD" or int(row[1]) != a:
                continue
            for item in row[6:]:
                values = item.split(",")
                if len(values)>=9 and (values[2].startswith("BNT_grappin") or
                      values[1] in ("obus","plate_forme","piranhapeti","piranha","poisson_rigol",
                                    "PF_Stalac","serpent_ski","planches","matos_volcan")):
                    anchors[" ".join(values[:3])] = tuple(map(float,values[6:9]))
    report["anchors"] = anchors
    print("Map anchors at",a,list(anchors.items())[:8],flush=True)
    modes = {"swim":2, "hanging":4, "platform":8, "parent":16}
    confirmed = set()
    for seat in (2,3,4):
        samples = [rows[t,seat] for t in range(a,b+1) if (t,seat) in rows]
        check(samples, f"No live samples for P{seat}")
        pos = lambda r: tuple(map(float,r[11:]))
        result = dict(seat=seat, start=pos(samples[0]), end=pos(samples[-1]), samples=len(samples),
                      flags=sorted({int(r[9]) for r in samples}), runs=[])
        report["results"].append(result)
        for label,bit in modes.items():
            good = [r for r in samples if int(r[9]) & bit and int(r[5])==int(r[7])!=0
                    and int(r[6]) & int(r[5]) == int(r[5])]
            # A matching flag is insufficient. Require continuous motion
            # with live input and one native seat generation throughout.
            groups = groupby(enumerate(good),key=lambda p:(int(p[1][1])-p[0],p[1][3]))
            for _,items in groups:
                run = [r for _,r in items]
                if len(run)<6:
                    continue
                distance = math.dist(pos(run[0]),pos(run[-1]))
                peak = max(math.dist(pos(x),pos(y)) for x,y in zip(run,run[1:]))
                if distance>.08 and peak<2 and len({r[10] for r in run})>1:
                    confirmed.add(label)
                    result["runs"].append(dict(flag=label, start=int(run[0][1]), end=int(run[-1][1]),
                        distance=distance, clips=sorted({int(r[10])>>16 for r in run})))
        print("Route",result,flush=True)
    report["moving_flags"] = sorted(confirmed)
    if report.get("hazard"):
        report["crossings"]=audit_hazard(folder,report=report)
    elif report["expect"]:
        check(report["expect"] in confirmed, f"No moving samples with flag {report['expect']}")
        print("PASS native movement flag",report["expect"],flush=True)
    else:
        print("Exploration only. No specific ability asserted.",flush=True)


def audit(folder,report):
    path, = folder.glob("*.movement.log")
    rows = {}
    with path.open() as stream:
        for line in stream:
            row = line.split()
            check(len(row)==14 and row[0]=="MOVE1" and row[4].lower()==report["level"].lower(),
                  "Malformed movement row or unexpected map change")
            k = int(row[1]), int(row[2])
            check(k not in rows, f"Duplicate movement sample {k}")
            rows[k] = row
    if report.get("swim_opening"):
        return audit_swim(folder,report,rows)
    if report.get("natural_return") or report.get("safe_return"):
        return audit_recovery(folder,report,rows)
    if report.get("route"):
        return audit_route(folder,report,rows)
    path, = folder.glob("*.world.log")
    start,end = report["trials"][0]["start"],report["trials"][-1]["end"]
    with path.open() as stream:
        for line in stream:
            kind, tick, *values = line.split()
            if start <= int(tick) <= end and kind in ("LIFE","SCENE","EGATE"):
                check(not int(values[0]), f"Unexpected {kind} during jump at {tick}")
    for seat in (2,3,4):
        normal,extra = sorted((measurements(rows,seat,t) for t in report["trials"]),
                              key=lambda m: m["paired"])
        report["results"].append([normal,extra])
        print("P",seat,"descent ticks",normal["descent"],extra["descent"],flush=True)
        check(math.dist(normal["origin"],extra["origin"]) < .25 and
              abs(normal["height"]-extra["height"]) < 1.0, f"P{seat} unmatched jumps")
        check(extra["descent"] > 1.5*normal["descent"] and
              set(extra["airborne_clips"]) - set(normal["airborne_clips"]),
              f"P{seat} second press did not change animation and slow descent")


async def probe(args):
    root = ROOT / "buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    folder = Path(tempfile.mkdtemp(prefix="ability-",dir=root))
    print("Ability evidence",folder,flush=True)
    report = dict(level=args.level, handoff=args.handoff, join_ticks=args.join_ticks, trials=[], results=[], passed=False,
                  safe_return=args.safe_return,natural_return=args.natural_return,swim_opening=args.swim_opening,
                  route=args.route,expect=args.expect)
    if getattr(args,"pair_p1",None):
        report["pair_p1"]=args.pair_p1
    if getattr(args,"hazard",False):
        report["hazard"]=True
    try:
        extra = sum(step[0] for step in args.route or [])
        await run_private(folder,args.level,Ability,report,args.handoff+2400+extra,105+extra/30,
                          test_death=2 if args.safe_return else None,
                          return_audit=args.safe_return or args.natural_return)
        audit(folder,report)
        if not args.route and not args.safe_return:
            print("PASS independent airborne second presses and slower descent for P2-P4",flush=True)
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        (folder/"ability.json").write_text(json.dumps(report,indent=2,allow_nan=False))


def audit_contact(folder, report):
    level = report["level"]
    target = CONTACTS[level].split(":")
    placement = (folder/"probe.log").read_text().splitlines()
    check(placement == [f"PROBE {level} 20 {target[0]} 0 0"], "Expected one placement at step 20")
    # The diagnostic host also publishes the menu, so wire ticks differ
    # from simulation steps. Use the actual per-frame mapping.
    steps = {}
    with (folder/"interaction.log").open() as stream:
        for line in stream:
            row = line.split()
            if row[0] == "LEVEL" and row[3] == level:
                steps[int(row[1])] = int(row[2])
    states, actors, dead, hp, maximum = {}, {}, {}, {}, {}
    with (folder/"world.txt").open() as stream:
        for line in stream:
            kind, wire, *v = line.split()
            t = steps.get(int(wire))
            if t is None:
                continue
            if kind == "STATE":
                states[t] = tuple(map(float,v[:3])),tuple(map(float,v[4:7]))
            elif kind == "WORLD":
                hp[t] = int(v[1])
                for actor in v[4:]:
                    info = actor.split(",")
                    if info[:3] == target:
                        actors[t] = tuple(map(float,info[6:9]))
            elif kind == "LIFE":
                dead[t] = int(v[0])
            elif kind == "MAXHP":
                maximum[t] = int(v[1])
    logs = (folder/"life.log").read_text().splitlines()
    movement = {}
    with (folder/"movement.log").open() as stream:
        for line in stream:
            row = line.split()
            if row[0] == "MOVE1" and row[2] == "2" and row[4] == level:
                movement[int(row[1])] = row
    died = 120
    check(f"DEATH {died} 2" in logs and dead[died]==2 and dead[died-1]==0,
          "P2 missed the timed death")
    back = next((t for t in sorted(dead) if t>died and dead[t]==0),None)
    # Native rider flags and the matching target must both persist.
    riding = []
    for t in range(died,20,-1):
        if t not in movement or t not in actors or not int(movement[t][9]) & 24:
            break
        if math.dist(states[t][1],actors[t]) > 3:
            break
        riding.append(t)
    report.update(died=died,back=back,flags=sorted({int(r[9]) for r in movement.values()}),
                  attached_ticks=len(riding), end_flags=int(movement[died][9]))
    if riding:
        a,b = riding[-1],died
        report["object_motion"] = math.dist(actors[a],actors[b])
        report["rider_motion"] = math.dist(states[a][1],states[b][1])
    print(level,{k:v for k,v in report.items() if k not in ("passed","error")},flush=True)
    if not report["detach"]:
        print("Exploration only. No rider or return asserted.",flush=True)
        return
    check(len(riding)>=12 and min(report["object_motion"],report["rider_motion"])>1,
          "No sustained moving attachment through death")
    # A detached return alone did not catch dead P2 following the plum
    # through the beginning of the countdown. Observe both trajectories.
    stop=died+12
    drift=max(math.dist(states[died][1],states[t][1]) for t in range(died+1,stop+1))
    after=math.dist(actors[died],actors[stop])
    report.update(spectator_drift=drift,post_death_object_motion=after)
    check(drift<.1 and after>1 and
          [s for s in logs if s.startswith("DETACH ")]==[f"DETACH {died} 2"],
          f"Expected one detach at death, P2 drift {drift:.3f}, mount travel {after:.3f}")
    check(back and back>=died+600 and f"LIFE {back} 0 0 1 1 2" in logs,
          "P2 did not return to a stable P1")
    check(all(dead[t]==2 and hp[t]==0 and t+1 not in movement for t in range(died,back)),
          "Spectating P2 remained active")
    check(math.dist(*states[back])<.1 and hp[back]==maximum[back]>0,
          "P2 did not return beside P1 at full HP")
    for t in range(back+1,back+31):
        row = movement[t]
        check(row[3]==movement[died][3] and not int(row[9]) & (8|16|32) and
              dead[t]==0 and math.dist(*states[t])<.5, f"Stale rider or unstable return at {t}")
    print("PASS native moving attachment, death and detached return beside P1",flush=True)


def contact(args):
    from world.probe_lums import launch
    for level in args.contact:
        record = level+":"+CONTACTS[level]
        folder = launch([level],frames=850,item=record,press=args.pulse)
        report = dict(level=level,record=record,pulse=args.pulse,detach=args.detach,passed=False)
        try:
            audit_contact(folder,report)
            report["passed"] = True
        except Exception as error:
            report["error"] = repr(error)
            raise
        finally:
            (folder/"ability.json").write_text(json.dumps(report,indent=2,allow_nan=False))


def route_step(spec):
    parts = tuple(map(int,spec.split(":")))
    if len(parts)!=4 or not 1<=parts[0]<=1200 or any(not 0<=m<=32767 for m in parts[1:]):
        raise argparse.ArgumentTypeError("Use ticks:P2:P3:P4 with 1..1200 ticks and decimal input masks")
    return parts


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--level",default="Morb_20")
    parser.add_argument("--handoff",type=int,default=134)
    parser.add_argument("--join-ticks",type=int,nargs=3,metavar=("P2","P3","P4"),default=[15,30,45],
                        help="Set the host ticks at which extra players join")
    parser.add_argument("--safe-return",action="store_true",help="P2 countdown expires while every survivor is airborne")
    parser.add_argument("--natural-return",action="store_true",help="Learn_40 native falls and independent P2-P4 returns")
    parser.add_argument("--swim-opening",action="store_true",help="Whale_10 early joins, swimming controls and animation")
    parser.add_argument("--hazard",action="store_true",
                        help="Water_10 piranha deaths for P1, P2 and P4 with P3 staying dry")
    parser.add_argument("--route",nargs="+",type=route_step,help="Explore consecutive steps ticks:P2:P3:P4")
    parser.add_argument("--pair-p1",type=int,choices=(2,3,4),
                        help="Also send the selected route seat's inputs to P1 and compare host positions")
    parser.add_argument("--expect",choices=("swim","hanging","platform","parent"),help="Require native movement with this flag")
    parser.add_argument("--contact",nargs="+",choices=CONTACTS,help="Probe isolated diagnostic placement and death")
    parser.add_argument("--pulse",type=int,default=0,help="Send one input mask during --contact")
    parser.add_argument("--detach",action="store_true",help="Require moving attachment through death and stable return")
    options = parser.parse_args()
    if options.hazard:
        if (options.route or options.pair_p1 or options.safe_return or options.contact or
                options.expect or options.natural_return or options.swim_opening):
            parser.error("Run --hazard as a standalone Water_10 check")
        options.level,options.route,options.handoff,options.pair_p1="Water_10",HAZARD,240,4
    if options.pair_p1 and not options.route:
        parser.error("--pair-p1 requires an explicit --route")
    if options.swim_opening:
        check(not (options.route or options.safe_return or options.contact or options.expect or options.natural_return),
              "Run --swim-opening separately")
        options.level,options.route,options.handoff = "Whale_10",SWIM,475
    if options.natural_return:
        check(not (options.route or options.safe_return or options.contact or options.expect),
              "Run --natural-return as a standalone Learn_40 scenario")
        options.level,options.route = "Learn_40",FALL
    check(re.fullmatch(r"[a-zA-Z0-9_]{1,15}",options.level) and options.level.lower()!="menu",
          "Expected a playable level name")
    check(90 <= options.handoff <= 2400 and os.name=="nt","Expected Windows and handoff 90..2400")
    a,b,c = options.join_ticks
    check(0<a<b<c<options.handoff and (not options.safe_return or a<100),
          "Use 0 < P2 < P3 < P4 < handoff and an early P2 for --safe-return")
    check(not options.safe_return or options.handoff <= 480,"Use a short opening for a timed death trial")
    check(not (options.safe_return and options.route) and (not options.expect or options.route),
          "Use --expect only with a route, and keep --safe-return separate")
    check(0<=options.pulse<=32767 and (options.contact or not (options.detach or options.pulse)),
          "Use --detach and --pulse 0..32767 only with --contact")
    if options.contact:
        check(not (options.route or options.safe_return), "Choose a separate mode for --contact")
        contact(options)
    else:
        asyncio.run(probe(options))
