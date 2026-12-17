"""Loopback peers. P2 attacks. Both seats move on the guardian pursuit.

Run python -B qa/p2_combat_live.py after a fresh build. The host chooses
collisions and damage normally. No forced positions, HP, rules or combat events.
Use --players 4 --defeat or --players 4 --pirate for one scaled encounter.
An early exit is reported as a failed attempt and never retried.
"""
import argparse
import asyncio
from collections import Counter
from contextlib import suppress
import json
import math
import os
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from net import host
from net.client import Client
from combat.kill_counter import read_counts
from campaign.compile_events import parse_trace, require
from qa.boss_evidence import guardian_controller, guardian_damage_branch, guardian_operands, guardian_reactions

SPACE=32
PIRATE=("24","pirate_sbire","FRH_sbire_gnak")
PORTAL=("42","pastille","YAM_PastilleVer")
CTRL=64
TARGETS={"Water_10":("86","crab","MIC_Krab"),
         "GLob_30":("16","araignee","ARG_Araignee"),
         "Helic_30":("14","garde_tfeu","STN_fayagwod")}


def sample(parts,identity,active=3):
    """Match the exact enemy against both network subscriptions."""
    if not all(k in parts for k in ("STATE","KEYS","WORLD","ACTIVE")):
        return None
    state=parts["STATE"]
    if parts["ACTIVE"]!=[str(active)] or state[3]!="1":
        return None
    entity=next((v.split(",") for v in parts["WORLD"][4:]
                 if tuple(v.split(",",3)[:3])==identity),None)
    if entity is None:
        return None
    second=tuple(map(float,state[4:7]))
    xyz=tuple(map(float,entity[6:9]))
    return (int(parts["KEYS"][0]),int(parts["KEYS"][1]),
            int(entity[4]),int(entity[5]),second,xyz)


def command(tick,row,level,walk):
    if not row:
        return 0
    if level=="GLob_30":
        # The target starts above the entrance. Alternate jumping and
        # standing attacks, with a short walk toward the next room.
        if tick<90:
            return 0
        age=tick-90
        move=1 if walk and age<24 else 0
        jump=16 if age%112<12 else 0
        return move | jump | (SPACE if 15<=age%35<26 else 0) | (CTRL if age%224<112 else 0)
    if level=="Helic_30":
        if tick<735:
            return 0
        movement=1 if tick<810 and walk else 0
        start=735
    else:
        if tick<145:
            return 0
        start=145
        # Left initially moves toward the Water_10 crab. Stop short of
        # contact. Use brief steering pulses to follow the moving actor.
        delta=[b-a for a,b in zip(row[4],row[5])]
        movement=0
        if walk and math.hypot(*delta[:2])>4 and (tick-start)%70<26:
            x,y=delta[:2]
            forward=.9*x-.44*y
            left=.44*x+.9*y
            movement=(1 if forward>0 else 2) if abs(forward)>abs(left) else (4 if left>0 else 8)
    age=tick-start
    return movement | (SPACE if age%32<10 else 0) | (CTRL if age%220>=130 else 0)


def close_spider(tick,row,stop_x=3.4):
    """Use only the last received P2 and actor 16 poses, never a position write.

    In the recorded starting camera, Up walked away (+X). Reverse toward
    the target before turning on focus. Aim the first pulse at jump apex.
    """
    if not row or tick<55 or row[2]<=0:
        return 0
    dx=row[5][0]-row[4][0]
    dy=row[5][1]-row[4][1]
    # Avoid walking through the actor. Leave room for forward momentum
    # after releasing the key and for turns as the camera settles.
    move=(2 if dx<0 else 1) if abs(dx)>stop_x else 0
    if not move and abs(dy)>4:
        move=4 if dy>0 else 8
    if tick<130:
        return move
    phase=(tick-130)%108
    if phase>=80:
        return move
    jump=16 if phase<12 else 0
    fire=SPACE if 17<=phase<30 or 54<=phase<65 else 0
    focus=CTRL if ((tick-130)//108)%2 else 0
    return jump | fire | focus


def spider_hit_tick(tick,row,previous,last_hit):
    """Time dodges using the peer's observed HP change, never the host logs."""
    if not row or row[2]<=0:
        return None
    if previous:
        if row[3]!=previous[3] or row[2]>previous[2]:
            return None
        if row[2]<previous[2] and previous[2]<=row[3]:
            return tick
    return last_hit


def spider_defeat(tick,row,last_hit=None):
    """Keep the first approach, then dodge during the spider's recovery.

    The return portal is at X 16818.4. In the first defeat recording the
    spider knocked P2 from 16811 to 16818.1. Leave a full knockback of
    space and steer back toward the fight if the camera carries P2 east.
    """
    if not row or row[2]<=0:
        return 0
    if tick<280:
        # With feedback on every frame, release after about 29 ticks
        # of approach. Two more ticks of travel placed P2 at X 16808.55.
        # A stray early hit at 160 delayed the spider's descent. Keep
        # the same jumps but wait for the ground fight before firing.
        threshold=2.7 if tick<130 and row[5][0]<row[4][0] else 3.4
        return close_spider(tick,row,stop_x=threshold)&~SPACE
    x,y,z=row[4]
    tx,ty,tz=row[5]
    if x>16809.4:
        return 2  # Down moves away from the portal, including during recovery.
    if tz-z>(1 if last_hit is None else 5):
        return 0
    distance=math.hypot(tx-x,ty-y)
    movement=0
    # Hold the approach line without walking through the spider. Leave
    # room for the momentum observed after the last direction input.
    if distance<4.2 and x<16807.5:
        movement=1 if tx<x else 2
    elif distance>7.5 and x>16805:
        movement=2 if tx<x else 1
    if last_hit is not None:
        age=tick-last_hit
        # The opening hit includes a turn before the first attack. On
        # repeat hits the spider went straight to attacking four ticks
        # sooner. At +132 a delayed second jump (+108 applied at +117)
        # was still too low. Advance both pulses to keep a landing gap.
        first=36 if row[2]==row[3]-1 else 32
        second=first+72
        # A late first takeoff can leave P2 descending at +104. Wait
        # for the floor before pressing again, but sustain a held jump.
        landed=z-tz<.1 or row[1]&16 or age>=108
        if first<=age<first+14 or (second<=age<second+14 and landed):
            return CTRL | 16 | movement
        # The spider discards the queued collider at +188..190. Allow
        # time for the native firing animation and the shot's flight.
        if age<178:
            return CTRL | movement
        phase=(age-178)%36
    else:
        phase=tick%36
    return CTRL | movement | (SPACE if phase<13 else 0)


def water_pirate(tick,row):
    """Walk to a surveyed Water_10 waypoint. Never command a teleport.

    The pirate begins on a ledge at Z -62.9. Both recorded P2 approaches
    led to a native descent to Z -72.8 near (-133.5,-208.16). Only attack
    once the same enemy is on the lower floor and within reach.
    """
    if not row or tick<145 or row[2]<=0:
        return 0
    x,y,z=row[4]
    tx,ty,tz=row[5]
    if tz-z>4:
        # Camera-relative Left gained about 0.13 Y per tick in both
        # recordings. Up traversed the beach approximately along +X.
        # Stopping at X -141.5, Y -203.5 left the pirate 20.04
        # units away and it never descended. Both earlier approaches
        # inside 20 units produced the normal 16→6 transition.
        if y<-203.6 and x<-139.5:
            return 4
        if math.dist((x,y,z),(tx,ty,tz))>18.8 and x<-136.5:
            return 1
        return 0
    dx,dy=tx-x,ty-y
    if math.hypot(dx,dy)>5:
        return (1 if dx>0 else 2) | ((4 if dy>0 else 8) if abs(dy)>2 else 0)
    # Brief final turn without focus before alternating held aim.
    move=0
    if abs(dx)>3.3:
        move=1 if dx>0 else 2
    if abs(dy)>2.7:
        move |= 4 if dy>0 else 8
    if move:
        return move
    return (SPACE if tick%36<12 else 0) | (CTRL if tick%216>=108 else 0)


async def receive(client,frames,identity,arrivals=None,active=3,include_primary=False,party_hp=False,updated=None,stop_at_map=None,wake_from=0):
    tick,parts=0,{}
    while True:
        try:
            fields=(await client.receive()).split()
        except (EOFError,ConnectionError):
            return
        current=int(fields[1])
        if current!=tick:
            tick,parts=current,{}
        parts[fields[0]]=fields[2:]
        if fields[0]=="WORLD":
            # The spider cannot be defeated after leaving GLob_30. Stop
            # this isolated probe on the destination's actual world actor.
            if stop_at_map is not None and any(s.startswith("12,World,LevelMapmonde,") for s in fields[6:]):
                stop_at_map.set()
                return
            row=sample(parts,identity,active)
            if row:
                if include_primary or party_hp:
                    row+=(tuple(map(float,parts["STATE"][:3])),)
                if party_hp:
                    row+=(list(map(int,parts["WORLD"][:2])),)
                if include_primary and party_hp and len(parts["KEYS"])>=10:
                    # The loop subscribes to both animation IDs. A zero
                    # between clips is meaningful only with nearby samples.
                    row+=(tuple(int(v)>>16 for v in parts["KEYS"][8:10]),)
                frames[tick]=row
                if updated is not None and tick>=wake_from:
                    updated.set()
            elif arrivals is not None:
                row=sample(parts,("12","World","LevelMapmonde"),active)
                if row:
                    arrivals[tick]=row


def approach_portal(tick,row):
    """Wait for the intro, approach the return portal and jump into it."""
    if not row or tick<205 or tick>620:
        return 0
    dx,dy=(b-a for a,b in zip(row[4][:2],row[5][:2]))
    move=1 if dx>1.0 else 2 if dx<-.9 else 0
    if abs(dy)>.85:
        move |= 4 if dy>0 else 8
    return move | (16 if tick>=252 and (tick-252)%98<14 else 0)


# Actor 17's stationary ceiling anchor measured in Helic_30 WORLD samples.
ANCHOR=(45.3668,-21.0571)
WEST_ANCHOR=(-56.3124,-47.0286)  # fixed actor 16, across the loop


def guardian_track(tick,row):
    """Run both seats ahead of the pursuer. P2 turns to fire back."""
    if not row or tick<635:
        return 0,0
    # Fireballs crossed P1 at 888 and 976. Dodge both so P1 isn't
    # stunned at the first lip. Press jump again in flight for helicopter.
    x,y,_=row[4]
    if (856<=tick<877 or 932<=tick<952 or
        (y<-88 and (19<x<21.8 or 22.8<x<34)) or
        (y<-65 and 40<x<42.2)):
        # A brief turn toward the outside of the bend gives clearance
        # for the projectile that knocked P1 off the lip at frame 1107.
        move=2 | 16 | (4 if 24<x<26.2 else 0)
        return move,move
    if y<-65 and 43<x<58:
        # The far lip runs from (30.18,-86.42) to (68.61,-67.8).
        # Cross it diagonally, then straighten on the landing strip.
        move=2 | 16 | (8 if y<.485*x-99 else 0)
        return move,move
    gap=math.dist(row[5][:2],ANCHOR)
    # Turn before firing. At a 12.2-unit launch gap the collider fired
    # 15 frames later, and the last fall check missed by 0.1 units.
    # Hold the pulse through the next two units of guardian movement.
    if gap<19:
        return 2,1 | (SPACE if 8.5<gap<10.6 else 0)
    return 2,2


def guardian_takeoff(frames,tick,seat):
    """Time the jump from each peer-observed ground press, never the request."""
    for t in range(tick,tick-140,-1):
        now,prev=frames.get(t),frames.get(t-1)
        if not now or not prev or min(now[7][seat],prev[7][seat])<=0:
            break
        if now[seat]&16 and not prev[seat]&16:
            # An airborne press starts the glide. It cannot reset takeoff.
            if -55.3<prev[6 if seat==0 else 4][2]<-54.9:
                return tick-t
    return None


def guardian_east_loss(frames,tick):
    """Use peer HP and P2 input to arm a second shot. Score hits separately."""
    for t in reversed(frames):
        if t>tick:
            continue
        now,prev=frames[t],frames.get(t-1)
        if now[2]==now[3]:
            return False
        if prev and prev[2]!=now[2]:
            return (prev[2]==prev[3]==now[3] and prev[2]-now[2]==13
                    and math.dist(now[5][:2],ANCHOR)<7
                    and any(frames[k][1]&SPACE and not frames[k][0]&SPACE
                            for k in range(t-90,t) if k in frames))
    return False


def guardian_landing_jump(frames,tick,seat,pose):
    """Return a mask only for a late landing near the first northern gap."""
    x,y,z=pose
    if not (11.5<x<=17.5 and y>-12):
        return None
    now=frames.get(tick)
    if not now or len(now)<9:
        return None
    clip=now[8][seat]
    if clip==124:
        return 2
    # mxijisot took a fireball even at the earliest press. The reaction
    # (127) and descent (8) left Jump held across 23 ticks of solid floor.
    # Release through impact. Earlier crossings show a fresh jump five
    # ticks after landing (215). Request it on the fifth ground sample.
    if clip==127:
        return 2
    if clip in (8,215,1,2,159):
        on_floor=0
        for t in range(tick,tick-24,-1):
            sample=frames.get(t)
            if not sample or len(sample)<9 or sample[7][seat]<=0:
                break
            action=sample[8][seat]
            if action==127:
                return 18 if on_floor>=5 else 2
            if action not in (8,215,1,2,159):
                break
            # Only ground samples contiguous with the current tick count.
            # Keep looking back through the descent to find the reaction.
            if on_floor==tick-t and action!=8 and -55.3<sample[6 if seat==0 else 4][2]<-54.9:
                on_floor+=1
    # ma3gm8_x crossed from clip 124 to a single blank sample at 2222
    # and then running (2). Send on that transition, so the earliest
    # possible application is the following tick. Only use this shortcut
    # when the same living player is still on the observed landing floor.
    if clip in (0,2) and -55.3<z<-54.9:
        # Keep requesting the same press if delivery takes several ticks.
        for t in range(tick-1,tick-13,-1):
            prev=frames.get(t)
            if not prev or len(prev)<9 or prev[7][seat]<=0 or prev[seat]&16:
                break
            if prev[8][seat]==124:
                return 18
            if prev[8][seat] not in (0,2):
                break
    # Do not pulse Jump twice while approaching the old X threshold.
    # The normal release at X 11.5 and the glide at X 10 remain intact.
    if now[seat]&16 and clip in (0,80,81,82):
        return 18
    return None


def northern_jumps(pose,first,age=None):
    """Take off at each northern lip, releasing Jump before each glide."""
    x,y,z=pose
    # P1 landed near X -35. The next pair of fireballs hit that lane
    # at (-41.85,-17.30) on tick 2803, 41 ticks after crossing X -37.
    if first and -39.5<x<-37 and y>-21:
        return 18
    # At X -4 the outside player could be 21 or 29 ticks into the jump.
    # Opening the helicopter at +21 lost nearly a unit of height and
    # missed the landing at X -11. Allow for one or two ticks of delivery.
    if age is not None and -16<x<0 and y>-12:
        return 2 if 15<=age<28 else 18
    # Both seats lost the floor at X -25 on the following bend.
    if -35<x<-22 and y>-21:
        if age is not None:
            return 2 if 20<=age<34 else 18
        return 2 if -26<x<-24.5 else 18
    if -16<x<26 and y>-12:
        # P1 is on the outside lane, in the path of a fireball near X 14.
        if 11.5<x<(16.5 if first else 14.5) or 2<x<10 or -2.8<x<-.5 or x<-4:
            return 18
        return 2
    return 18 if z>-49 else 2


def guardian_loop(tick,row,frames=None):
    """Continue around Helic_30 after the first shot, using only peer poses."""
    # Three runs put two fireballs in P1's lane at (46.5,-23) on
    # 1819..1821. Jump while still on the ground before the spring.
    # The earlier hit left P1 with too little HP to survive the north.
    if row and 1778<=tick<1798 and 48<row[6][0]<53 and -31<row[6][1]<-24:
        return 18,guardian_track(tick,row)[1]
    if row and 1450<=tick<1800 and row[4][0]>50:
        # With P2 at Y -57, P1 can clip the inner corner at (57.2,-63).
        # Briefly steer outward. Jump over the next fireball at 1656..58.
        if -64<row[4][1]<-62:
            return 6,2
        if 1618<=tick<1638:
            return 18,2
    if not row or tick<1800:
        return guardian_track(tick,row)
    x,y,_=row[4]
    east=math.dist(row[5][:2],ANCHOR)
    # On the eastern spring, shooting while facing back is enough. Holding
    # Up through landing carried P2 over the outside edge at (58,-26).
    # Starting the glide at tick 1966 left P2 on the spring again at
    # (29.2,-8.2). At 1963 it cleared the spring. All measured launches
    # were six frames after pressing fire, before the 9-unit mark.
    if x>20 and y>-40 and row[5][0]>20 and east>9 and tick<2000:
        return guardian_track(tick,row)
    if x>-30 and y<-65:
        return guardian_track(tick,row)
    # Use one coherent peer snapshot. A second spring bounce left P2
    # eleven units behind P1, so neither seat can time the other.
    masks=[2,2]
    for seat,pose in enumerate((row[6],row[4])):
        if len(row)>7 and row[7][seat]<=0:
            masks[seat]=0
        elif pose[1]>-30:
            landing=guardian_landing_jump(frames,tick,seat,pose) if frames else None
            if landing is not None:
                masks[seat]=landing
                continue
            age=guardian_takeoff(frames,tick,seat) if frames and pose[0]<0 else None
            masks[seat]=northern_jumps(pose,seat==0,age)
    west=math.dist(row[5][:2],WEST_ANCHOR)
    if masks[1] and x<-30 and y<=-30 and west<19:
        if frames is None or guardian_east_loss(frames,tick):
            masks[1]=1 | (SPACE if 8.5<west<10.6 else 0)
    return tuple(masks)


def guardian_track_evidence(folder,frames,loop=False):
    """Distinguish a watched object contact from a matching guardian HP loss."""
    common=sorted(frames[0].keys() & frames[1].keys())
    # Native frame numbers restart after a wipe. Score only the first visit.
    paths=sorted(folder.glob("*.trace"))
    require(paths,"Missing guardian visit trace")
    raw=paths[0].read_bytes()
    require(raw.splitlines()[:1]==[b"VISIT 1 Helic_30"],"Missing fresh guardian visit")
    visits=parse_trace(raw)
    require(len(visits)==1 and visits[0]["level"]=="Helic_30","Ambiguous guardian visit")
    visit=visits[0]
    require(not any(tag[0] in ("BOSS","PHASE","END_BOSS") for tag in visit["applied"].values()),
            "Diagnostic boss rule active")
    boundary=visit["boundary"]
    if boundary:
        common=[t for t in common if t<=boundary["tick"]]
    if any(frames[0][t]!=frames[1][t] or frames[0][t][0]&SPACE for t in common):
        raise ValueError("Divergent guardian samples or P1 shooting")
    closest=min(((math.dist(frames[0][t][5][:2],ANCHOR),t) for t in common),default=None)
    pools={t:tuple(frames[0][t][2:4]) for t in common}
    reactions=guardian_reactions(visit,pools)
    dispatch={}
    for line in Path(str(paths[0])+".ai").read_text().splitlines():
        f=line.split()
        if len(f)==6 and f[0]=="Helic_30" and f[2] in ("14","16","17"):
            dispatch.setdefault((int(f[2]),int(f[1])),[]).append(tuple(f[3:]))
    combat=[]
    if (folder/"combat.log").is_file():
        combat=[r for r in map(str.split,(folder/"combat.log").read_text().splitlines())
                if len(r)==11 and r[:2]==["COMBAT","Helic_30"] and r[3:5]==["14","garde_tfeu"]]
    events={16:[],17:[]}
    falls={}
    contacts=[]
    hits=[]
    for _,tick,key in visit["rows"]:
        uid=key[1]
        if uid not in (16,17) or key[2:5]!=(13,15,0) or (boundary and tick>boundary["tick"]):
            continue
        edge=key[5:]
        events[uid].append((tick,*map(str,edge)))
        fall=falls.pop(uid,None)
        if edge==(2,3):
            falls[uid]=tick
        if edge!=(3,5) or fall is None or tick<=fall:
            continue
        anchor=ANCHOR if uid==17 else WEST_ANCHOR
        if not (any(fall-120<=t<=fall and frames[0][t][1]&SPACE for t in common) and
                tick in pools and math.dist(frames[0][tick][5][:2],anchor)<6):
            continue
        calls=dispatch.get((uid,tick),[])
        branch=[("2","eFunc_DistanceXYToPerso","-1"),("2","eCond_Lesser","1"),
                ("2","eProc_ChangeOneCustomBit","-1"),("2","eProc_SetActionReturn","-1"),
                ("2","eProc_ChangeMyComport","-1")]
        watched=(("1","eCond_HitByCollider","1") in dispatch.get((uid,fall),[]) and
                 calls[-len(branch):]==branch)
        contact=dict(actor=uid,fall=fall,contact=tick,watched=watched)
        contacts.append(contact)
        # With actor 14 watched, the contact can occur just after its
        # check on an odd frame. Accept +2 only with the intervening
        # unchanged pool and proof that this was its very next AI turn.
        skipped=(loop and ("1","eCond_IsCustomBitSet","0") in dispatch.get((14,tick),[])
                 and (14,tick+1) not in dispatch and pools.get(tick+1)==pools[tick]
                 and guardian_damage_branch(dispatch.get((14,tick+2),[])))
        matches=[r for r in reactions if r["tick"] in (tick,tick+1) or skipped and r["tick"]==tick+2]
        if len(matches)!=1:
            continue
        reaction=matches[0]
        native=[r for r in combat if int(r[2])==reaction["tick"]]
        if (len(native)==1 and native[0][6:10]==[str(reaction["before"]),str(reaction["after"]),"13","0"]):
            ai=dispatch.get((14,reaction["tick"]),[])
            hits.append(dict(**contact,**reaction,damage_branch=guardian_damage_branch(ai),
                             operands=guardian_operands(ai),
                             life=int(native[0][5]),owner=int(native[0][-1])))
    hit=next((c["contact"] for c in contacts if c["actor"]==17 and c["watched"]),None)
    # Watching 14 records the guardian's calls instead of the objects'. The
    # extended run requires two distinct damage ticks on this same visit.
    repeated=any(a["tick"]<b["fall"] and a["life"]==b["life"] and
                 (a["after"],a["maximum"])==(b["before"],b["maximum"])
                 for a,b in zip(hits,hits[1:]))
    passed=repeated if loop else any(h["actor"]==17 and h["watched"] for h in hits)
    return dict(level="Helic_30",actor=TARGETS["Helic_30"],common=len(common),
                closest=closest,edges=events[17],west_edges=events[16],boundary=boundary,object_contact=hit,
                contacts=contacts,guardian_hits=hits,guardian_controller=guardian_controller(visit),passed=passed)


def replay_guardian(folder,loop=False):
    """Recheck a finished two-peer capture without rewriting its results."""
    peers=json.loads((folder/"peers.json").read_text())
    require(len(peers)==2,"Need both guardian peer recordings")
    frames=[{int(t):row for t,row in obs.items()} for obs in peers]
    return guardian_track_evidence(folder,frames,loop)


def guardian_catch_evidence(folder,damage=False,death=False):
    """Compare eight actual AI6 steps to each player's predicted trajectory.

    The guardian imposes (MainActor.Position - Position) * 4 at 60 Hz.
    A targeting query by itself cannot establish which pose drove movement.
    """
    from qa.enemy_sync import target_choice
    traces=sorted(folder.glob("*.trace"))
    worlds=list(folder.glob("*.world.log"))
    require(traces and len(worlds)==1,"Need a guardian trace and one host world")
    raw=traces[0].read_bytes()
    require(raw.splitlines()[:1]==[b"VISIT 1 Helic_30"],"Missing fresh guardian visit")
    visits=parse_trace(raw)
    require(len(visits)==1,"Ambiguous catch visit")
    visit=visits[0]
    require(not any(tag[0] in ("BOSS","PHASE","END_BOSS") for tag in visit["applied"].values()),
            "Diagnostic boss rule active")
    edges=[(t,key[5:]) for _,t,key in visit["rows"] if key[:5]==("Helic_30",14,11,13,0)]
    start=next((t for t,edge in edges if edge==(2,6)),None)
    report=dict(level="Helic_30",actor=TARGETS["Helic_30"],catch=start,passed=False)
    if start is None:
        return dict(report,reason="no native 2 to 6 transition")
    stop=start+8
    end=(visit["boundary"] or {}).get("tick")
    if (end and end<stop-1) or any(start<t<stop for t,_ in edges):
        return dict(report,reason="short or interrupted catch")
    contact=None
    calls={}
    if damage or death:
        # Inspect the first catch only, including its first contact. The
        # motion criterion stays fixed at eight steps even for longer chases.
        until=min([t for t,_ in edges if t>start]+[end or float("inf")])
        for line in Path(str(traces[0])+".ai").read_text().splitlines():
            level,t,uid,depth,op,val=line.split()
            if level=="Helic_30" and uid=="14" and start<=int(t)<until:
                calls.setdefault(int(t),[]).append((op,int(val)))
        contact=next((t for t in sorted(calls) if ("eProc_SetColliderType",-1) in calls[t]),None)
    last=max(stop-1,contact or 0)
    # The observed capture animation takes 103 ticks. LIFE and WORLD
    # publish the resulting death on the frame after the native event.
    final=contact+104 if death and contact else last
    targets={}
    with (folder/"target.log").open() as stream:
        for line in stream:
            where,t,uid,family,seat,gaps,reads=target_choice(line)
            if (where,uid,family)==("Helic_30",14,"garde_tfeu") and start<=t<=final:
                require(t not in targets,"Duplicate catch target")
                targets[t]=(seat,gaps,reads)
    peers=json.loads((folder/"peers.json").read_text())
    require(len(peers)==2,"Need both guardian peer recordings")
    data={}
    with worlds[0].open() as stream:
        for line in stream:
            f=line.split()
            if not f or f[0] not in ("WORLD","STATE","OWNERS","LIFE","SCENE","KEYS"):
                continue
            t=int(f[1])
            if start-1<=t<=final:
                require((t,f[0]) not in data,"Duplicate host catch row")
                data[t,f[0]]=f[2:]
    errors=[[],[]]
    positions=None
    for t in range(start-1,last+1):
        row=peers[0].get(str(t))
        require(row and row==peers[1].get(str(t)),"Missing or divergent peer catch samples")
        state=data.get((t,"STATE"),[])
        world=data.get((t,"WORLD"),[])
        life=data.get((t,"LIFE"),[])
        require(len(state)==7 and state[3]=="1" and len(world)>=5 and world[3]=="0"
                and data.get((t,"OWNERS"))==["1","2","0","0"]
                and data.get((t,"SCENE"))==["0"] and life and not int(life[0])&2
                and int(world[1])>0,"Incomplete host frame or unavailable P2")
        actors=[s.split(",") for s in world[4:] if s.startswith("14,")]
        require(len(actors)==1 and tuple(actors[0][:3])==TARGETS["Helic_30"]
                and int(actors[0][3])&4 and not int(actors[0][3])&1,"Inactive or wrong guardian")
        after=[list(map(float,items)) for items in (state[:3],state[4:],actors[0][6:9])]
        require(row[4:6]==after[1:] and (len(row)==6 or row[6]==after[0])
                and (len(row)<=7 or row[7]==list(map(int,world[:2])))
                and row[:2]==list(map(int,data.get((t,"KEYS"),[])[:2]))
                and row[2:4]==list(map(int,actors[0][4:6])) and 0<row[2]<=row[3],
                "Peer state disagrees with host catch")
        if positions is not None:
            if t not in targets or targets[t][0]!=2 or not targets[t][2]:
                return dict(report,reason="missing P2 target read during catch")
            if t==start:
                report["party_hp"]=list(map(int,world[:2]))
            if targets[t][1][0]<0 and int(world[0])>0 and not int(life[0])&1:
                return dict(report,reason="P1 excluded while alive")
        if positions is not None and t<stop:
            prev=positions[2]
            for i in range(2):
                # The two heroes may update on opposite sides of the AI
                # dispatch. Test only the two observed poses for this tick.
                errors[i].append(min(math.dist(after[2],[a+(b-a)/15 for a,b in zip(prev,pose)])
                                     for pose in (positions[i],after[i])))
        positions=after
    report.update(steps=len(errors[1]),last=stop-1,
                  max_p2_error=max(errors[1]),min_p1_error=min(errors[0]),
                  max_p1_error=max(errors[0]),min_p2_error=min(errors[1]))
    report["passed"]=max(errors[1])<.003 and min(errors[0])>.05
    if not report["passed"]:
        report["reason"]="motion followed P1" if max(errors[0])<.003 and min(errors[1])>.05 else "ambiguous catch motion"
    if damage or death:
        report["motion_passed"]=report["passed"]
        report["passed"]=False
        if not report["motion_passed"]:
            return report
        if not contact:
            return dict(report,reason="no native contact during first catch")
        report["contact"]=contact
        def contact_records(filename,kind):
            path=folder/filename
            grouped={}
            if path.is_file():
                for line in path.read_text().splitlines():
                    r=line.split()
                    if r[:2]==[kind,"Helic_30"] and contact<=int(r[2])<=final:
                        grouped.setdefault(int(r[2]),[]).append(r[3:])
            return grouped
        all_incoming=contact_records("incoming.log","INCOMING")
        all_harm=contact_records("hurt.log","HURT")
        incoming=all_incoming.get(contact,[])
        harm=all_harm.get(contact,[])
        writes=[r for r in incoming if r[2:5]==list(TARGETS["Helic_30"])]
        report.update(recipients=[int(r[0]) for r in writes],hurt=harm)
        expected=["2","255",*TARGETS["Helic_30"],"0","0","1"]
        if writes!=[expected,expected]:
            return dict(report,reason="guardian collider pair did not reach P2 alone")
        sequence=[("eFunc_DistanceToPerso",-1),("eCond_Lesser",1),
                  ("eProc_SetColliderType",-1),("COLLIDER_TYPE",52),
                  ("eProc_SetColliderVector",-1),("COLLIDER_VECTOR",0)]
        def contact_branch(t):
            events=[item for item in calls.get(t,[]) if item[0]!="eProc_LaunchAGO"]
            return (events[-len(sequence):]==sequence and t in targets and targets[t][0]==2
                    and targets[t][2]>0 and 0<=targets[t][1][1]<9)
        if not contact_branch(contact):
            return dict(report,reason="missing type 52, vector or three-unit contact")
        report["collider_type"]=52
        before,after=[peers[0][str(t)] for t in (contact-1,contact)]
        if len(before)!=8 or len(after)!=8:
            return dict(report,reason="missing party HP from peers")
        old,new=before[7],after[7]
        report.update(hp_before=old,hp_after=new)
        if death:
            window=range(contact,final+1)
            def explain_failure(failure):
                # The first broken branch can precede collateral contact.
                # Describe host observations through P2 publication only;
                # none of these substitute for the independent death proof.
                details=[]
                for t in window:
                    target=targets.get(t)
                    if (target and target[0] not in (0,2) and target[2]
                            and "retarget_tick" not in failure):
                        failure.update(retarget_tick=t,retarget_seat=target[0])
                        details.append(f"guardian retargeted P{target[0]} at tick {t}")
                    keys=data.get((t,"KEYS"),[])
                    if (len(keys)>=10 and keys[8].isdigit() and (int(keys[8])>>16)==143
                            and "p1_capture_tick" not in failure):
                        failure["p1_capture_tick"]=t
                        details.append(f"P1 capture clip 143 at tick {t}")
                    world=data.get((t,"WORLD"),[])
                    if (world and world[0].isdigit() and int(world[0])!=old[0]
                            and "p1_hp_tick" not in failure):
                        failure["p1_hp_tick"]=t
                        details.append(f"host P1 HP {old[0]} to {world[0]} at tick {t}")
                if details:
                    failure["reason"]+="; "+"; ".join(details)
                return failure
            for t in window:
                if not contact_branch(t):
                    return explain_failure(dict(report,reason="interrupted P2 catch branch",tick=t))
            self_write=["2","255","65537","rayman","YLT_RaymanModel","2","1","1"]
            for t in window:
                expected_rows=[expected,expected]+([self_write] if t==contact else [])
                if all_incoming.get(t)!=expected_rows or t in all_harm:
                    return explain_failure(dict(report,reason="missing P2 reflex or competing hit",tick=t))
            proof=guardian_capture_death(traces[0],report,data,peers,final)
            return proof if proof["passed"] else explain_failure(proof)
        if (old[0]!=new[0] or not 0<new[1]<old[1]
                or harm!=[["2",str(old[1]),str(new[1]),"65537","rayman","YLT_RaymanModel"]]
                or any(r[0]=="2" and r[2] not in ("14","65537") for r in incoming)):
            return dict(report,reason="unconfirmed P2-only damage on contact")
        report["passed"]=True
    return report


def guardian_capture_death(trace,report,data,peers,final):
    """Verify the native action ending in death separately from HP subtraction."""
    contact=report["contact"]
    life=trace.with_suffix(".life.log")
    if not life.is_file():
        return dict(report,reason="missing native life trace")
    deaths=[r for r in map(str.split,life.read_text().splitlines())
            if r[:1]==["DEATH"] and contact<=int(r[1])<=final]
    if deaths!=[["DEATH",str(final-1),"2"]]:
        return dict(report,reason="missing or conflicting native death")
    old=report["hp_before"]
    if old!=report["hp_after"] or min(old)<=0:
        return dict(report,reason="unexpected HP change during capture")
    previous=0
    for t in range(contact-1,final+1):
        keys=data.get((t,"KEYS"),[])
        state=data.get((t,"STATE"),[])
        row=peers[0].get(str(t))
        world=data.get((t,"WORLD"),[])
        hp=[old[0],0] if t==final else old
        if (not row or row!=peers[1].get(str(t)) or len(row)!=8 or row[7]!=hp
                or len(world)<5 or world[:2]!=list(map(str,hp)) or world[3]!="0"
                or len(state)!=7 or state[3]!="1" or row[4]!=list(map(float,state[4:]))
                or row[6]!=list(map(float,state[:3])) or len(keys)<10 or row[:2]!=list(map(int,keys[:2]))
                or data.get((t,"SCENE"))!=["0"] or data.get((t,"OWNERS"))!=["1","2","0","0"]
                or data.get((t,"LIFE"),[])[:1]!=(["2"] if t==final else ["0"])):
            return dict(report,reason="unconfirmed health, ownership or life during capture",tick=t)
        clip,frame=divmod(int(keys[9]),65536)
        if t<contact:
            if clip==143:
                return dict(report,reason="capture already active")
        elif t<final-1:
            if clip!=143 or not 1<=frame<=49 or frame-previous not in (0,1):
                return dict(report,reason="interrupted P2 capture animation",tick=t)
            previous=frame
        elif (clip,frame)!=(0,0) or previous!=49:
            return dict(report,reason="incomplete P2 capture ending")
    return dict(report,passed=True,clip=143,clip_frames=previous,death=final-1,
                life_tick=final,hp_on_death=hp)


async def controls(peers,frames,level,walk,close=False,pirate=False,defeat=False,portal=False,track=False,loop=False,updated=None,journal=None):
    previous=last_hit=None
    clock=asyncio.get_running_loop().time
    last_controls=None
    heartbeat=0
    try:
        while True:
            if updated is not None:
                updated.clear()
            tick=next(reversed(frames),0)
            row=frames.get(tick)
            primary=0
            if loop:
                primary,mask=guardian_loop(tick,row,frames)
            elif track:
                primary,mask=guardian_track(tick,row)
            elif portal:
                mask=approach_portal(tick,row)
            elif defeat:
                last_hit=spider_hit_tick(tick,row,previous,last_hit)
                previous=row
                mask=spider_defeat(tick,row,last_hit)
            elif pirate:
                mask=water_pirate(tick,row)
            else:
                mask=close_spider(tick,row) if close else command(tick,row,level,walk)
            # Spider defeat and the northern guardian crossing subscribe to frame arrivals.
            # Publish changed controls promptly and refresh held inputs
            # at the same cadence as before even if peer frames pause.
            if updated is None or last_controls!=(primary,mask) or clock()>=heartbeat:
                if journal is None:
                    masks=[primary,mask]+[0]*(len(peers)-2)
                    await asyncio.gather(*(peer.send_extended(keys) for peer,keys in zip(peers,masks)))
                else:
                    await asyncio.gather(journal.send(peers[0],primary,tick),journal.send(peers[1],mask,tick))
                last_controls=(primary,mask)
                heartbeat=clock()+.05
            if updated is None:
                await asyncio.sleep(.05)
            else:
                with suppress(asyncio.TimeoutError):
                    await asyncio.wait_for(updated.wait(),max(0,heartbeat-clock()))
    except ConnectionError:
        pass


def allocation_evidence(path,level):
    """Treat a projectile bit as launch evidence only, never a hit."""
    if not path.is_file():
        return {"available":False}
    allocations,slots={},{}
    owned=[]
    visits=sum(any(line.startswith("VISIT ") for line in trace.read_text().splitlines())
               for trace in path.parent.glob("*.trace"))
    processes=1
    total=0
    for line in path.read_text().splitlines():
        fields=line.split()
        if len(fields)!=12 or fields[0]!="SHOT":
            raise ValueError(f"Bad allocation evidence {line}")
        _,map_name,frame,event,slot,serial,parent,owner,lease,flag,family,model=fields
        slot,serial,parent,owner,lease,flag=map(int,(slot,serial,parent,owner,lease,flag))
        if not (0<=slot<1024 and serial>0 and 0<=owner<=4 and flag in (0,1)):
            raise ValueError(f"Bad allocation identity {line}")
        if event=="ALLOC":
            # The campaign supervisor spawns a fresh native process for
            # Mapmonde after a level exit. Only a separate visit trace AND
            # the observed initial Menu allocation permit a serial reset.
            if (serial==1 and allocations and map_name=="Menu" and frame=="1"
                    and slot==parent==owner==lease==0 and processes<visits
                    and family=="popolopoi_menu" and model=="ARG_CurseurMenu"):
                processes+=1
                allocations.clear()
                slots.clear()
            if slot in slots:
                allocations[slots.pop(slot)]["released"]=True
            if serial in allocations:
                raise ValueError("Duplicate allocation serial")
            if parent and (parent not in allocations or allocations[parent]["owner"]!=owner
                           or parent>=serial or allocations[parent]["released"]):
                raise ValueError("Unmatched allocation parent")
            item=dict(level=map_name,serial=serial,slot=slot,parent=parent,owner=owner,lease=lease,
                      family=family,model=model,spawn=int(frame),projectile=bool(flag),
                      expired=False,released=False)
            total+=int(map_name==level)
            slots[slot]=serial
            allocations[serial]=item
            if owner==2 and map_name==level:
                owned.append(item)
        else:
            item=allocations.get(serial)
            if (not item or item["released"] or item["owner"]!=owner or item["slot"]!=slot
                    or item["parent"]!=parent or lease!=(0 if item["expired"] else item["lease"])):
                raise ValueError("Unmatched allocation event")
            if event=="MARK":
                item["projectile"]=True
            elif event=="EXPIRE":
                item["expired"]=True
            elif event=="RELEASE":
                slots.pop(slot)
                item["released"]=True
            else:
                raise ValueError(f"Unknown allocation event {event}")
    return dict(available=True,allocations=total,processes=processes,
                owned=len(owned),
                p2_projectiles=sum(bool(a["lease"]) and a["projectile"] and not a["parent"]
                                   for a in owned),
                p2_children=sum(bool(a["parent"]) for a in owned),
                p2_models=dict(Counter(a["model"] for a in owned)))


def crab_reactions(impacts,edges,common,frames,active):
    """Match P2 ownership, one-shot consumption and a native reaction cycle.

    No damage or kill is inferred. Water_10's second crab has the same model
    and cannot supply evidence for actor 86.
    """
    if not active:
        return []
    first=int(active[0][1])
    pending=None
    reports={}
    for row in impacts:
        if len(row)!=10 or row[1]!="Water_10" or row[3:6]!=["86","28","39"]:
            continue
        tick=int(row[2])
        if row[6]=="WRITE" and row[9]=="1":
            pending=tick if row[7:9]==["10","2"] and tick>=first else None
        elif row[6]=="READ":
            if pending is not None and row[7:]==["10","2","1"] and pending<=tick:
                reports[tick]=pending
            pending=None
    start=None
    result=[]
    for row in edges:
        if len(row)!=9 or row[0]!="EDGE" or row[2:7]!=["Water_10","86","28","39","0"]:
            continue
        tick=int(row[1])
        if row[7:]==["3","2"] and start is not None and tick>start:
            if start in common and tick in common and frames[start][2]>0 and frames[tick][2]>0:
                result.append(dict(write=reports[start],read=start,return_tick=tick))
        start=tick if row[7:]==["2","3"] and tick in reports else None
    return result


def common_ticks(frames):
    return sorted(set.intersection(*(set(peer) for peer in frames)))


def evidence(folder,frames,level,pirate=False):
    uid,family,model=PIRATE if pirate else TARGETS[level]
    common=common_ticks(frames)
    rows=[frames[0][t] for t in common]
    if any(frames[0][t]!=peer[t] for peer in frames[1:] for t in common):
        raise ValueError("Divergent peer frames")
    if any(r[0] for r in rows):
        raise ValueError("P1 sent non-idle controls")

    def records(pattern):
        for path in sorted(folder.glob(pattern)):
            for line in path.read_text().splitlines():
                yield line.split()

    active=[]
    guests=set()
    for r in records("*.movement.log"):
        if r[:1]!=["MOVE1"] or r[4]!=level:
            continue
        if r[2]=="2" and int(r[5])&SPACE and int(r[7])&SPACE:
            active.append(r)
        if r[2] in ("3","4"):
            if int(r[5]) or int(r[7]):
                raise ValueError("Extra peer sent non-idle controls")
            guests.add(int(r[2]))
    attacks=[r for r in records("combat.log") if len(r)==11 and r[:2]==["COMBAT",level]]
    # The host rotates impacts with the trace on every engine launch.
    # Keep each collider read with its own visit's AI transitions. Older
    # recordings used a single impact.log for the whole session.
    rotated=sorted(folder.glob("*.impact.log"))
    visits=[(p.name,p.name[:-len(".impact.log")]+".trace") for p in rotated]
    impacts,reactions=[],[]
    shared=set(common)
    for log,trace in visits or [("impact.log","*.trace")]:
        rows_for_visit=[r for r in records(log) if r[:2]==["IMPACT",level]]
        impacts.extend(rows_for_visit)
        if not pirate and level=="Water_10":
            reactions.extend(crab_reactions(rows_for_visit,records(trace),shared,frames[0],active))
    shots=Counter(" ".join(r[4:]) for r in records("*.pool.log")
                  if r[:1]==["SPAWN"] and len(r)>5)
    pulses=[t for t,r in zip(common,rows) if r[1]&SPACE]
    matched=[]
    for event in attacks:
        if event[3:5]!=[uid,family] or event[-1]!="2":
            continue
        event_tick=int(event[2])
        before,after,damage,defeated=map(int,event[6:10])
        if not (0<=after<before and before-after==damage and defeated==int(after==0)):
            raise ValueError("Inconsistent combat record")
        for a,b in zip(common,common[1:]):
            x,y=frames[0][a],frames[0][b]
            # New single-map sessions start WORLD and the simulation at
            # tick one. Reject a matching HP pair from another attack.
            if (pulses and active and pulses[0]<=event_tick and int(active[0][1])<=event_tick
                    and a<=event_tick<=b and x[2]==before and y[2]==after
                    and x[3]==y[3] and x[3]>=before):
                matched.append(dict(event=event,world_ticks=[a,b]))
                break
    scaling=None
    players=len(frames)
    if players>2:
        # Both supported enemies have six base HP. Require native scaling,
        # the same initial pool on every peer and an attack on that pool.
        maximum=3*(players+1)
        native=any(r[:2]==["SCALE",level] and r[3:8]==[uid,family,model,str(players),"6"]
                   and r[10:12]==[str(maximum)]*2 for r in records("scaling.log"))
        full=any(r[2]==r[3]==maximum for r in rows)
        verified=(native and full and guests==set(range(3,players+1)) and
                  bool(matched) and int(matched[0]["event"][6])==maximum)
        scaling=dict(maximum=maximum,native=native,full_pool=full,verified=verified)
    return dict(level=level,actor=[uid,family,model],common=len(rows),players=players,scaling=scaling,
                verified_reactions=reactions,
                min_distance=min((math.dist(r[4],r[5]) for r in rows),default=None),
                pressed_ticks=len(pulses),active_space_ticks=len(active),
                health=dict(Counter(f"{r[2]}/{r[3]}" for r in rows)),
                spawns=dict(shots),combat=attacks,impacts=impacts,
                attribution=allocation_evidence(folder/"shot.log",level),
                hurt=list(records("hurt.log")),incoming=list(records("incoming.log")),
                kills=list(records("*.kill.log")),verified_hits=matched,
                passed=bool(active and matched and (not scaling or scaling["verified"])))


def defeat_evidence(folder,frames,result):
    """Require one final P2 hit on a living, matched native life, then one reward."""
    level=result["level"]
    uid,family,_=result["actor"]
    common=common_ticks(frames)
    aligned=[frames[0][t] for t in common]
    attempts=[r for r in result["impacts"] if r[3]==uid and r[8:]==["2","1"]]
    reads=[int(r[2]) for r in attempts if r[6]=="READ"]
    operands=[int(r[2]) for r in attempts if r[6]=="OPERAND"]
    hits=result["verified_hits"]
    final=[hit for hit in hits if hit["event"][7]=="0" and hit["event"][9]=="1"]
    account=dict(players=len(frames),scaling=result.get("scaling"),
                 launches=result["attribution"].get("p2_projectiles",0),
                 contact_ticks=sorted({int(r[2]) for r in attempts if r[6]=="WRITE"}),
                 read_ticks=reads,operand_ticks=operands,
                 reads_without_damage=[t for t in reads if t not in operands],
                 confirmed_damage_ticks=[int(h["event"][2]) for h in hits],
                 openings=sum(r[2]>0 and abs(r[5][2]-r[4][2])<3 and
                              math.dist(r[4],r[5])<10 for r in aligned),
                 last_common=common[-1] if common else None,
                 last_pool=aligned[-1][2:4] if aligned else None,
                 p2_hurt=[r for r in result["hurt"] if r[3]=="2"],
                 reward=None,verified=False)
    def reject(reason):
        account["reason"]=reason
        return account

    visits=[v for p in sorted(folder.glob("*.trace"))
            for v in parse_trace(p.read_bytes()) if v["level"]==level]
    if len(visits)>1 or (not visits and result["attribution"].get("processes",0)>1):
        return reject("ambiguous life across repeated visits")
    if visits and visits[0]["boundary"]:
        boundary=account["boundary"]=visits[0]["boundary"]
        if boundary["event"]=="EXIT" and boundary["target"].lower()=="mapmonde":
            # A portal edge identifies contact, not which player triggered it.
            contacts=[t for _,t,key in visits[0]["rows"] if key[1:]==(42,15,23,0,2,3)]
            account["portal_contact"]=contacts[-1] if contacts else None
            if not final or int(final[0]["event"][2])>boundary["tick"]:
                return reject("left GLob_30 for Mapmonde before a verified P2 defeat")
    if not aligned:
        return reject("no common enemy samples")
    if account["scaling"] and not account["scaling"]["verified"]:
        return reject("missing scaled encounter with idle extra peers")
    if len(final)!=1:
        return reject("need exactly one matched P2 final hit")
    event=final[0]["event"]
    tick=int(event[2])
    life=event[5]
    terminal=[r for r in result["combat"] if r[3:6]==[uid,family,life] and r[9]=="1"]
    if terminal!=[event] or operands.count(tick)!=1 or reads.count(tick)!=1:
        return reject("ambiguous or missing final projectile operand")
    # read_counts checks the native wire ranges. Also inspect raw rows:
    # duplicate rewards, even byte-identical ones, must fail this probe.
    rewards=[r for r in result["kills"] if r[:2]==["KILL",level] and r[3:5]==[uid,life]]
    if len(rewards)!=1:
        return reject("need exactly one raw kill record for the actor life")
    reward=rewards[0]
    account["reward"]=reward
    if len(reward)!=10 or reward[2]!=event[2] or reward[5]!="2" or reward[7]!="2":
        return reject("reward frame, owner or projectile cause does not match")
    lease=int(reward[6])
    if not any(read_counts(p).get((2,lease))==int(reward[9]) for p in folder.glob("*.kill.log")):
        return reject("missing complete native kill counter for P2 lease")
    owners=set()
    living=set()
    for path in folder.glob("*.world.log"):
        with path.open() as stream:
            for line in stream:
                if not line.startswith(("LIFE ","WORLD ")):
                    continue
                f=line.split()
                if int(f[1])==tick:
                    if f[0]=="LIFE":
                        living.add(("LIFE",not(int(f[2])&2)))
                    elif f[0]=="WORLD":
                        living.add(("WORLD",int(f[3])>0))
    for path in folder.glob("*.movement.log"):
        for line in path.read_text().splitlines():
            r=line.split()
            if r[:3]==["MOVE1",str(tick),"2"] and r[4]==level:
                owners.add(int(r[3]))
    if owners!={lease} or living!={("LIFE",True),("WORLD",True)}:
        return reject("P2 not confirmed alive with the rewarded lease at final damage")
    account["verified"]=True
    return account


async def run(folder,logs,level,walk,close=False,pirate=False,defeat=False,portal=False,track=False,loop=False,catch_damage=False,journal=None,players=2):
    watched_exit=portal or (close and os.getenv("OSO_AI_WATCH")=="42")
    # Each extra seat adds three HP, about 195 ticks per successful shot.
    defeat_frames=max(2800,1100+600*players)
    args=SimpleNamespace(port=0,bind="127.0.0.1",players=players,capacity=players,
                         campaign=folder/"campaign.json",level=level,trace_dir=logs,
                         frames=3600 if loop else 2200 if track else defeat_frames if defeat else 1500 if pirate else 1350 if watched_exit else 1260 if level=="Helic_30" else 980,
                         persistent=True,pause_budget=0,record_world=True)
    closed=asyncio.Event()
    server=asyncio.create_task(host.session(folder,args,closed))
    peers,tasks,frames=[],[],[{} for _ in range(players)]
    updated=asyncio.Event() if defeat or loop else None
    arrivals=[{},{}] if portal else [None]*players
    try:
        while not args.port:
            if server.done():
                await server
                raise RuntimeError("Host stopped before connection")
            await asyncio.sleep(.02)
        for i in range(players):
            peer=await Client.connect(f"127.0.0.1:{args.port}")
            peers.append(peer)
            if peer.slot!=i+1:
                raise RuntimeError("Unexpected peer allocation")
            if players>2:
                peer.writer.write(b"EXTRA\n")
            peer.writer.write(b"ACTIVE\nKEYS\nDETAILS\n")
            await peer.writer.drain()
            identity=PORTAL if portal else PIRATE if pirate else TARGETS[level]
            tasks.append(asyncio.create_task(receive(peer,frames[i],identity,arrivals[i],
                                                     active=(1<<players)-1,
                                                     include_primary=loop,party_hp=catch_damage or loop,
                                                     updated=updated if i==1 else None,
                                                     stop_at_map=closed if defeat else None,
                                                     wake_from=2150 if loop else 0)))
        tasks.append(asyncio.create_task(controls(peers,frames[1],level,walk,close,pirate,defeat,portal,
                                                  track,loop,updated,journal)))
        await server
        for task in tasks:
            if task.done():
                task.result()
    finally:
        closed.set()
        if not server.done():
            server.cancel()
            with suppress(asyncio.CancelledError):
                await server
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks,return_exceptions=True)
        for peer in peers:
            with suppress(ConnectionError,asyncio.TimeoutError):
                await asyncio.wait_for(peer.close(),1)
        (logs/"peers.json").write_text(json.dumps(frames))
    if portal:
        from campaign.survey import portal_exit
        (logs/"arrivals.json").write_text(json.dumps(arrivals))
        common=frames[0].keys() & frames[1].keys()
        received=arrivals[0].keys() & arrivals[1].keys()
        if any(frames[0][t]!=frames[1][t] or frames[0][t][0] for t in common):
            raise ValueError("Divergent portal samples or non-idle P1")
        proof=portal_exit(logs)
        return dict(level=level,actor=PORTAL,common=len(common),portal=proof,arrivals=len(received),
                    passed=bool(proof and proof["seat"]==2 and received and
                                all(t>proof["exit"] and arrivals[0][t]==arrivals[1][t] for t in received) and
                                any(t<=proof["contact"] and frames[0][t][1]&16 for t in common)))
    if track:
        return guardian_track_evidence(logs,frames,loop)
    result=evidence(logs,frames,level,pirate)
    if defeat:
        result["defeat"]=defeat_evidence(logs,frames,result)
        result["passed"]=result["defeat"]["verified"]
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--players",type=int,choices=(2,3,4),default=2,
                        help="Use additional idle loopback clients with --pirate or --defeat")
    maps=parser.add_mutually_exclusive_group()
    maps.add_argument("--guardian",action="store_true")
    maps.add_argument("--guardian-catch",action="store_true",
                      help="Compare native Helic_30 guardian motion to P2 during the first catch")
    maps.add_argument("--guardian-catch-damage",action="store_true",
                      help="Also confirm type 52 and matched P2-only damage at guardian contact")
    maps.add_argument("--guardian-catch-death",action="store_true",
                      help="Verify P2's complete native capture animation and ensuing death")
    maps.add_argument("--guardian-track",action="store_true",
                      help="Move both seats on Helic_30 and check actor 17 for a falling hit")
    maps.add_argument("--guardian-loop",action="store_true",
                      help="Continue the Helic_30 pursuit after the first shot and watch guardian 14")
    maps.add_argument("--pirate",action="store_true",
                      help="Approach Water_10 pirate 24 after its observed native descent")
    maps.add_argument("--spider",action="store_true")
    maps.add_argument("--portal",action="store_true",
                      help="Walk and jump P2 through the GLob_30 return portal with P1 idle")
    maps.add_argument("--spider-close",action="store_true",
                      help="Walk toward actor 16 using network positions before jumping and attacking")
    watch=parser.add_mutually_exclusive_group()
    watch.add_argument("--watch-pool",action="store_true",help="Trace AI dispatches for pooled actors only")
    watch.add_argument("--watch",type=int,metavar="ID",
                        help="Override only the native AI trace actor (one-based ID, 1..65536)")
    parser.add_argument("--defeat",action="store_true",
                        help="Extend the GLob_30 close approach and require a verified P2 defeat and reward")
    parser.add_argument("--stationary",action="store_true")
    parser.add_argument("--reaction",action="store_true",
                        help="Require a verified Water_10 P2 collider response instead of HP damage")
    parser.add_argument("--offline",type=Path,metavar="CAPTURE",
                        help="Recheck a guardian pursuit recording without starting the host")
    parser.add_argument("--input-audit",action="store_true",
                        help="Record or recheck send, relay and native input timing for --guardian-loop")
    args=parser.parse_args()
    if args.players>2 and not (args.pirate or args.defeat):
        parser.error("Extra players require --pirate or --defeat")
    if args.input_audit and not args.guardian_loop:
        parser.error("--input-audit requires --guardian-loop")
    catch_contact=args.guardian_catch_damage or args.guardian_catch_death
    if catch_contact:
        args.guardian_catch=True
    if args.guardian_catch:
        if args.stationary or args.watch_pool or args.watch not in (None,14):
            parser.error("--guardian-catch requires movement and actor 14")
        args.guardian=True
    elif args.guardian_loop:
        if args.stationary or args.watch_pool or args.watch not in (None,14,16,17):
            parser.error("--guardian-loop requires movement and actor 14, 16 or 17")
        args.guardian=True
        args.watch=args.watch or 14
    elif args.guardian_track:
        if args.stationary or args.watch_pool or args.watch not in (None,17):
            parser.error("--guardian-track requires movement and actor 17")
        args.guardian=True
        args.watch=17
    if args.portal:
        if args.defeat or args.reaction or args.stationary or args.watch_pool or args.watch not in (None,42):
            parser.error("--portal requires the GLob_30 actor 42 movement probe")
        args.watch=42
    if args.watch is not None and not 1<=args.watch<=65536:
        parser.error("--watch requires a one-based actor ID in 1..65536")
    if args.defeat:
        if args.pirate or args.guardian or args.spider or args.reaction:
            parser.error("--defeat uses the GLob_30 close approach")
        args.spider_close=True
    if (args.spider_close or args.pirate) and args.stationary:
        parser.error("The selected approach requires movement")
    if args.reaction and (args.guardian or args.spider or args.spider_close or args.pirate):
        parser.error("--reaction is verified only for Water_10")
    if args.offline:
        if not (args.guardian_track or args.guardian_loop or args.guardian_catch):
            parser.error("--offline requires a guardian track, catch or loop probe")
        if args.guardian_catch:
            result=guardian_catch_evidence(args.offline,damage=args.guardian_catch_damage,death=args.guardian_catch_death)
        else:
            result=replay_guardian(args.offline,args.guardian_loop)
        if args.input_audit:
            from qa.guardian_input_audit import audit_report
            result["input_audit"]=audit_report(args.offline,result["boundary"])
        print(json.dumps(result))
        return 0 if result["passed"] else 1
    level="Helic_30" if args.guardian else "GLob_30" if args.spider or args.spider_close or args.portal else "Water_10"
    directory=ROOT/"buildlogs"/"evidence"
    directory.mkdir(parents=True,exist_ok=True)
    logs=Path(tempfile.mkdtemp(prefix="p2-combat-",dir=directory))
    print("Evidence",logs,flush=True)
    env={k:v for k,v in os.environ.items() if not k.startswith(("OSO_","R2_REGRESS_"))}
    if args.players>2:
        env["OSO_SCALING_LOG"]=str(logs/"scaling.log")
    for key in ("IMPACT","COMBAT","TARGET","SHOT","HURT","INCOMING","AIM","SOURCE"):
        env["OSO_"+key+"_LOG"]=str(logs/(key.lower()+".log"))
    env["OSO_AI_WATCH"]="pool" if args.watch_pool else str(args.watch or (PIRATE if args.pirate else TARGETS[level])[0])
    journal=None
    if args.input_audit:
        from qa.guardian_input_audit import SendJournal, audit_report
        env["OSO_INPUT_AUDIT"]=str(logs)
        journal=SendJournal()
    portal=args.portal
    with tempfile.TemporaryDirectory(prefix="p2-combat-") as work, patch.dict(os.environ,env,clear=True):
        probe=run(Path(work),logs,level,not args.stationary,close=args.spider_close,
                  pirate=args.pirate,defeat=args.defeat,portal=portal,
                  track=args.guardian_track or args.guardian_loop,loop=args.guardian_loop,
                  catch_damage=catch_contact,journal=journal,players=args.players)
        timeout=140 if args.defeat or portal or args.guardian_loop else 100
        try:
            result=asyncio.run(asyncio.wait_for(probe,timeout))
        finally:
            if journal is not None:
                journal.save(logs)
    if journal is not None:
        result["input_audit"]=audit_report(logs,result["boundary"],record=True)
    result["criterion"]="P2 defeat and reward" if args.defeat else "P2 crab reaction" if args.reaction else "P2 HP damage"
    if args.guardian_catch:
        result=guardian_catch_evidence(logs,damage=args.guardian_catch_damage,death=args.guardian_catch_death)
        result["criterion"]="Guardian catch and P2 damage" if args.guardian_catch_damage else "Guardian catch motion toward P2"
        if args.guardian_catch_death:
            result["criterion"]="Guardian capture and P2 death"
    elif args.guardian_loop:
        result["criterion"]="Repeated guardian damage in one visit"
    elif args.guardian_track:
        result["criterion"]="Watched actor 17 contact and guardian damage"
    elif portal:
        result["criterion"]="P2 return portal transfer"
    elif args.spider_close and args.watch==42:
        from campaign.survey import portal_exit
        result["portal"]=portal_exit(logs)
    if args.reaction:
        result["passed"]=bool(result["verified_reactions"])
    result["watched_actor"]="pool" if args.watch_pool else int(env["OSO_AI_WATCH"])
    (logs/"results.json").write_text(json.dumps(result,indent=2))
    summary=result["defeat"] if args.defeat else result
    print("PASS" if result["passed"] else "NO VERIFIED "+result["criterion"],json.dumps(summary),flush=True)
    return 0 if result["passed"] else 1


if __name__=="__main__":
    raise SystemExit(main())
