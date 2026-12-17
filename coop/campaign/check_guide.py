"""Read the installed PC Learn_10 guide script, optionally checking one recorded visit.

python -B -m campaign.check_guide [CAPTURE]
No game launch. The host trace cannot establish a guest's displayed text.
"""
import argparse
import json
import math
from pathlib import Path
import re
import struct

from campaign.compile_events import GUIDES, parse_trace, require
from qa.grapple_script import ROOT, matches, read_level

NAME = "Learn_10/Learn_10.sna"
KNOWN = {NAME: "be385731b944918920719a1cf2df43db1e62904419e321408cedd057a7ea6b16"}
THIRD_GUIDE=(27.175,190.545,-8.693)


def verify_script(d):
    """Fixed PC family/model/actor, behavior table, and input read sites."""
    def word(at):
        require(0<=at<=len(d)-4,"invalid guide pointer")
        return struct.unpack_from("<I",d,at)[0]

    def script(at):
        return word(at)-0x7922550+0x104f1b

    # Follow the brain and both designer arrays independently. The repeated
    # handle in 54's unused tenth slot is outside the actual DSG0 count.
    for actor,standard in ((54,0xcbc1),(79,0x12c51),(63,0xf935)):
        require(struct.unpack_from("<III",d,standard)==(23,32,actor-1),
                "unexpected guide identity")
        brain=word(standard-0x14c)-0x7e5cf54+0xd035
        ai=script(brain)
        require(script(ai)==0x104f1b,"guide does not share the reviewed script")
        designer=script(ai+12)
        _,first,count=GUIDES[actor]
        for field in (4,8):
            data=script(designer+field)
            require(0<=data<len(d)-674 and d[data+674]==count and word(data+4)==10 and
                    struct.unpack_from(f"<{count}I",d,data+8)==tuple(range(first,first+count)),
                    "unexpected guide count or caption sequence")
            if actor==63:
                require(word(data+96)==10 and word(data+336)==1177,"unexpected final guide gate")
                model=script(script(designer))
                info=script(model+4)
                require(word(model+8)==675 and d[model+12]==42 and all(
                    struct.unpack_from("<4I",d,info+16*i)==(372+12*(i-24),11,0,4)
                    for i in (24,25,26)), "unexpected flight vector layout")
    require(tuple(round(v,3) for v in struct.unpack_from("<3f",d,0xc261c))==THIRD_GUIDE,
            "unexpected guide 63 origin")
    # The guide needs both distance and a ground report from the same
    # native hero. It then uses that hero's position for the camera.
    matches(d,0x105b93,(1,6),(3,3),(23,0x1a22d8),(11,3),(2,24),(23,0x1a22d8),(1,27))
    matches(d,0x1069ab,(4,200),(0,11),(11,24),(4,171),(2,17),(2,12),(23,0x1a22d8),(9,0))
    # Guide flight computes velocity from the target and launch vectors,
    # then advances the saved position before placing the actor each tick.
    matches(d,0x106943,(2,11),(11,26),(2,18),(3,151),(2,17),(11,25),(11,24),(11,10))
    matches(d,0x106faf,(2,11),(11,24),(2,16),(11,24),(2,19),(2,18),(11,26),
            (3,62),(12,1000),(4,200),(0,11),(11,24))
    require(struct.unpack_from("<II",d,0x104f1b) == (0x7922d80,0x7925c24) and
            struct.unpack_from("<II",d,0x10574b) == (0x7922d94,11) and
            struct.unpack_from("<III",d,0x1057d7) == (0x79259b0,0,1),
            "unexpected guide behavior table")
    # Guide behavior 4 polls held input. The displayed prompt in behavior 11
    # requires a fresh edge on the same entry. The intro uses another entry.
    matches(d,0xf85ff,(14,0x19920c))
    matches(d,0x1070c7,(1,44),(14,0x199224))
    matches(d,0x10730b,(4,69),(28,0x7922e0c))
    matches(d,0x108393,(1,45),(14,0x199224))
    matches(d,0x1083f3,(2,5),(11,34),(12,1))
    matches(d,0x108413,(1,7),(11,34),(11,0))
    matches(d,0x108523,(4,71),(28,0x7922dc4),(28,0x7925c38))
    matches(d,0x1085d3,(4,69),(28,0x7922db8))
    # The guide itself leaves only in the following behavior.
    matches(d,0x1075c7,(4,139),(0,11))


def verify_shaft_script(d):
    """Audit the next controller after the lesson, including its release path."""
    def word(at):
        return struct.unpack_from("<I",d,at)[0]

    def script(at):
        return word(at)-0x7922550+0x104f1b

    require(struct.unpack_from("<3I",d,0x7fa5)==(19,26,44),"Wrong shaft controller")
    brain=word(0x7fa5-0x14c)-0x7e5cf54+0xd035
    table=script(script(script(brain)+12)+8)
    require(word(table+20)==3 and script(table+8)==0xf1427 and
            script(script(0xf1427)+4)==0xf14bb and script(script(0xf1433)+4)==0xf1667,
            "Unexpected shaft behaviors")
    # MainActor is both the collision peer and the recipient of the
    # between-walls flag. The second behavior clears the same flag.
    matches(d,0xf14bb,(0,0),(1,10),(0,11),(12,1),(0,12),(0,8),
            (2,11),(2,12),(0,12),(11,61),(12,1))
    matches(d,0xf15d3,(4,69),(28,0x790ea68))
    matches(d,0xf1667,(0,0),(1,2),(1,10),(0,11),(12,1),(0,12),(0,8),
            (2,11),(2,12),(0,12),(11,61),(12,0),(4,69),(28,0x790ea5c))
    return dict(controller=45,flag=61,contact="MainActor")


def verify_languages(fix):
    """Audit the hash-pinned PC language block. No text leaves memory."""
    base,offset,length = 0x142e78,0x7051e8,321868
    require(struct.unpack_from("<I",fix,offset-20)[0]==base and
            struct.unpack_from("<I",fix,offset-4)[0]==length,"unexpected language block")

    def pointer(at):
        address, = struct.unpack_from("<I",fix,at)
        require(base<=address<base+length,"language pointer outside block")
        return offset+address-base

    count = 0
    for language in range(5):
        table = 0x717788+8*language
        texts = pointer(table)
        maximum,size = struct.unpack_from("<HH",fix,table+4)
        handles = [h for _,first,pages in GUIDES.values() for h in range(first,first+pages)]
        require(max(handles)<size<=maximum,"guide handles outside language table")
        for handle in handles:
            start = pointer(texts+4*handle)
            end = fix.find(b"\0",start,min(start+128,offset+length))
            require(end>start,"guide text missing or too long")
            rows = re.sub(rb"/(?:o200|o400|E1):",b"",fix[start:end]).split(b"/L:")
            require(len(rows) in (2,3) and all(r.strip() and len(r)<32 and b"/" not in r and
                    all(32<=c<127 or 161<=c<=255 for c in r) for r in rows),
                    f"unsupported guide formatting in language {language}, handle {handle}")
            count += 1
    return count


def conversations(visit,frames):
    """Audit every recorded lesson against the local AI and published scene frames."""
    require(frames and all(row[0]==frames[0][0]+i for i,row in enumerate(frames)),
            "non-contiguous Learn_10 frames")
    edges = [(t, key[1:]) for _,t,key in visit["rows"]]
    guides, entries = [], []
    for event in visit["dialogue"]:
        entries.append(event)
        if event["event"]!="END":
            continue
        actor=event["actor"]
        tag,_,count=GUIDES[actor]
        require([e["event"] for e in entries]==["BEGIN"]+["NEXT"]*(count-1)+["END"] and
                all(e["actor"]==actor for e in entries), "incomplete guide sequence")
        first,end=entries[0]["frame"],event["frame"]
        require(len(frames)>=end and 1<first<end and frames[first-2][2]==0 and frames[end-1][2]==0,
                "missing guide entry or release")
        for page,following in zip(entries,entries[1:]):
            require(page["frame"]<following["frame"] and
                    all(row[2]==page["token"] for row in frames[page["frame"]-1:following["frame"]-1]),
                    "published page does not match script")
        require((end,(actor,23,32,1,3,1)) in edges,"missing guide reflex return")
        resumed=next((t for t,k in edges if t>end and k==(1,0,0,0,2,37)),None)
        guides.append(dict(actor=actor,pages=count,begin=first,end=end,hero_movement_edge=resumed,
                           tokens=[e["token"] for e in entries[:-1]],
                           tagged=entries[0]["token"] & 0xe0000000 == tag))
        entries=[]
    require(guides and not entries,"incomplete guide sequence")
    return guides


def unshared_prompts(visit):
    observed={(e["actor"],e["frame"]) for e in visit["dialogue"] if e["event"] in ("BEGIN","NEXT")}
    return [(k[1],t) for _,t,k in visit["rows"] if k[1] in GUIDES and k[2:]==(23,32,0,4,11)
            and (k[1],t) not in observed]


def approach(visit,frames,owners):
    """Observe proximity only. A frame cannot establish a native ground report."""
    require(frames and all(row[1].lower()=="learn_10" and row[0]==frames[0][0]+i
                           for i,row in enumerate(frames)), "discontinuous guide approach")
    edges=[(t,k[5:]) for _,t,k in visit["rows"] if k[1:5]==(63,23,32,0)]
    ready=next((t for t,k in edges if k==(1,2)),None)
    started=next((t for t,k in edges if ready and t>=ready and k==(2,3)),None)
    finish=next((t for t,k in edges if ready and t>=ready and k[0]==2),len(frames))
    require(not ready or ready<=finish<=len(frames),"missing guide range frames")
    first,closest={},{}
    # Native frame numbers are local to the loaded level. Owner rows and
    # positions use continuous session ticks, even on a supervised transfer.
    release=next((e["frame"] for e in visit["dialogue"] if e["actor"]==79 and e["event"]=="END"),1)
    for frame in frames[min(release,ready or release)-1:finish]:
        tick,_,_,points=frame[:4]
        ids=owners.get(tick)
        require(ids and len(ids)==len(points)==4 and
                len(set(filter(None,ids)))==sum(bool(x) for x in ids), "missing or ambiguous owner")
        for seat,(owner,point) in enumerate(zip(ids,points),1):
            if not owner:
                continue
            require(len(point)==3 and all(math.isfinite(v) for v in point),"invalid hero position")
            distance=math.dist(point,THIRD_GUIDE)
            key=(seat,owner)
            closest[key]=min(closest.get(key,math.inf),distance)
            if ready and tick>=frames[0][0]+ready-1 and distance<10:
                first.setdefault(key,tick)
    return dict(wait_frame=ready,start_frame=started,
                seats=[dict(seat=s,owner=o,closest=round(v,3),in_range=first.get((s,o)))
                       for (s,o),v in sorted(closest.items())])


def recorded_approach(folder,visit,frames):
    owners={}
    for path in sorted(folder.glob("*.world.log")):
        with path.open("rb") as stream:
            for line in stream:
                if line.startswith(b"OWNERS "):
                    tick,*ids=map(int,line.split()[1:])
                    require(tick not in owners,"duplicate owner frame")
                    owners[tick]=ids
    return approach(visit,frames,owners)


def recorded(folder,required=(),check_approach=False):
    visits = [v for path in sorted(folder.glob("*.trace"))
              for v in parse_trace(path.read_bytes()) if v["level"].lower()=="learn_10"]
    require(len(visits)==1, "need exactly one Learn_10 visit")
    visit, = visits
    rows = [json.loads(row) for row in (folder/"frames.jsonl").read_text().splitlines()]
    frames = [r for r in rows if r[1].lower()=="learn_10"]
    guides=conversations(visit,frames)
    missing=unshared_prompts(visit)
    for actor in required:
        require(any(g["actor"]==actor and g["tagged"] for g in guides) and
                not any(a==actor for a,_ in missing),f"missing shared guide {actor}")
    cage=[(t,k[5],k[6]) for _,t,k in visit["rows"]
          if t>guides[0]["end"] and k[1:5]==(78,27,36,0)]
    result=dict(**guides[0],guides=guides,cage_edges=cage,unshared_prompts=missing)
    if check_approach:
        result["approach"]=recorded_approach(folder,visit,frames)
    return result


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("capture", type=Path, nargs="?")
    cli.add_argument("--require-guide",type=int,choices=GUIDES,action="append",default=[])
    cli.add_argument("--approach",action="store_true",help="Report owner-bound guide 63 proximity")
    args = cli.parse_args()
    if (args.require_guide or args.approach) and not args.capture:
        cli.error("--require-guide and --approach need a capture")
    settings = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    levels = Path(settings["gog"]).parent/"Data/World/Levels"
    data=read_level(levels, NAME, KNOWN)
    verify_script(data)
    print("Verified wall-jump script",verify_shaft_script(data))
    print("Verified Learn_10 actors 54, 79, 63, native input and",
          verify_languages(read_level(levels,"Fix.sna")), "local caption entries")
    if args.capture:
        print(json.dumps(recorded(args.capture,args.require_guide,args.approach)))
