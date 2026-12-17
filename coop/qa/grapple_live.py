"""Learn_40 grapple investigation. Run from the kit root.

python -B qa/grapple_live.py --watch 73
python -B qa/grapple_live.py --watch pool
python -B qa/grapple_live.py --watch 73 --seat 1
python -B qa/grapple_live.py --watch 73 --grapple-unlocked
python -B qa/grapple_live.py --grapple-unlocked --seat 2 --expect swing
python -B qa/grapple_live.py --offline buildlogs/evidence/ability-op3ygc8n
python -B qa/grapple_live.py --offline buildlogs/evidence/grapple-uzyswo4y --expect pass-through
python -B qa/grapple_live.py --offline buildlogs/evidence/grapple-sdtf2dp2 --expect material-mismatch

The control uses the same keys with P1 in place of P2. All other seats
remain idle. The game supplies all movement and projectile behavior.
--expect swing checks the owner, anchor, player motion and controlled release.
The other expectations only check the projectile/anchor interaction.
--grapple-unlocked is a synthetic bit-1095 control in a disposable profile.
It cannot establish that the permanent ability was acquired during play.
"""
import argparse
import asyncio
import json
import math
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

if __package__:
    from . import intro_live
    from .ability_live import Ability, ROOT, check
    from .projectile_heading import records, trajectories
else:
    import intro_live
    from ability_live import Ability, ROOT, check
    from projectile_heading import records, trajectories

from net.campaign import Campaign
from net.checkpoints import HEADER, SCRIPT, checksum, valid_entry
from net.progress import Progress
from net.protocol import frame_key
from qa.flag_sync import samples

# Diagonal run, jump from ledge, airborne Space and second jump attempt.
ROUTE = [(34,9),(13,25),(12,9),(11,41),(94,9),(12,25),(30,9)]
ANCHOR = ["73","Lums","BNT_grappinable"]

# Six fresh Learn_40 traces, including grapple-sdtf2dp2 and grapple-uzyswo4y,
# agree on every value. Reject the control if this host starts differently.
NATIVE_FLAGS = (0, 0, 255, 0, 0, 0, 0)
NATIVE_WORDS = (0,) * 32 + (12, 12) + (0,) * 11
WORD, BIT = divmod(1095 - 1, 32)
CONTROL_WORDS = NATIVE_WORDS[:WORD] + (NATIVE_WORDS[WORD] | (1 << BIT),) + NATIVE_WORDS[WORD + 1:]


def stage_grapple_control(profile):
    """Create one validated World-only OSP2 in run_private's new scratch."""
    check(profile.name == "campaign.json" and profile.parent.name.startswith("oso-intro-")
          and not profile.exists(), "Expected an empty private campaign")
    campaign = Campaign(profile, ["Learn_40"], "Learn_40")
    slot = Progress.for_campaign(profile, campaign.revision)
    records = []
    for index, kind, value in zip((6, 20, 45, 46, 49, 50, 67), (5, 0, 2, 2, 0, 0, 5), NATIVE_FLAGS):
        width = 4 if kind == 5 else 1
        records.append(SCRIPT.pack(3, 0, 0, index, width, kind, 0x5084, 1, 0, value.to_bytes(4, "little")))
    for i, value in enumerate(CONTROL_WORDS, 1):
        records.append(SCRIPT.pack(3, 0, 0, 42, 4, 21, 0x5084, 1, i, value.to_bytes(4, "little")))
    body = (HEADER.pack(b"OSP2", b"Learn_40", 1, 0, 0, 0, 0) + bytes(4)
            + len(records).to_bytes(4, "little") + b"".join(records))
    entry = body + checksum(body).to_bytes(4, "little")
    check(valid_entry(entry, "Learn_40", 1), "Invalid synthetic entry")
    seed = profile.parent / "entry"
    seed.mkdir()
    (seed / "checkpoint-state.entry").write_bytes(entry)
    slot.save(seed, "Learn_40")
    check(slot.entry.read_bytes() == entry and not slot.path.exists(), "Expected only an entry")


def verify_grapple_control(folder):
    rows = (folder / "entry-update.log").read_bytes().splitlines(keepends=True)
    check(len(rows) == 6 and rows[0].strip() == b"ENTRY Learn_40" and
          rows[3].strip() == b"APPLIED 1", "Missing pre-actor synthetic entry")
    for phase, words in enumerate((NATIVE_WORDS, CONTROL_WORDS), 1):
        flags, cells = rows[3 * phase - 2:3 * phase]
        check(frame_key(flags) == (b"FLAGS", phase) and frame_key(cells) == (b"CELLS", phase)
              and tuple(map(int, flags.split()[2:])) == NATIVE_FLAGS
              and tuple(map(int, cells.split()[2:])) == words,
              "Synthetic control must change only World[42][34] bit 6")
    world, = folder.glob("*.world.log")
    flags = samples(world, host=True)
    cells = samples(world, host=True, channel=b"CELLS")
    check(1 in cells and cells.keys() == flags.keys() and flags[1] == NATIVE_FLAGS
          and cells[1] == CONTROL_WORDS and all(v[WORD] & (1 << BIT) for v in cells.values()),
          "Host did not retain the synthetic flag throughout the route")
    print("Synthetic bit 1095 confirmed before actor logic and on", len(cells),
          "host ticks. No natural unlock asserted.")


class Grapple(Ability):
    async def play(self, address, report):
        self.seat = report["seat"]
        private_trace = report.pop("_private_trace", None)
        await super().play(address, report)
        if private_trace:
            scratch, dest = private_trace
            trace, = scratch.glob("oso-*/entry-update.log")
            dest.write_bytes(trace.read_bytes())

    async def send(self):
        while True:
            mask = self.inputs[1]
            await asyncio.gather(*(peer.client.send_extended(mask if i==self.seat else 0)
                                   for i,peer in enumerate(self.peers,1)))
            await asyncio.sleep(.05)


async def capture(folder, args, level="Learn_40", *, scenario=None, extra_ticks=0):
    check(level=="Learn_40" or (level=="Bast_22" and not args.grapple_unlocked),
          "The synthetic control is restricted to Learn_40")
    route = args.route or ROUTE
    report = dict(level=level,seat=args.seat,watch=args.watch,handoff=134,
                  join_ticks=[15,30,45],trials=[],natural_return=False,
                  route=[(ticks,mask,0,0) for ticks,mask in route])
    # run_private clears inherited diagnostic settings. Add only the requested
    # traces to its sanitized host environment, leaving the test process alone.
    def launch(*params,**kw):
        env = kw["env"]
        if level=="Bast_22" and getattr(args,"all_panels",False):
            # Keep only this run's new private campaign beside the evidence.
            # A native checkpoint may publish its own state after the award.
            command=params[0]
            profile=folder/"profile"/"campaign.json"
            profile.parent.mkdir()
            command[command.index("--campaign")+1]=str(profile)
            report["profile"]="profile/campaign.json"
            if getattr(args,"test_checkpoint",None) is not None:
                report["test_checkpoint"]=args.test_checkpoint
                env["OSO_TEST_CHECKPOINT"]=str(args.test_checkpoint)
        if args.grapple_unlocked:
            command = params[0]
            profile = Path(command[command.index("--campaign") + 1])
            stage_grapple_control(profile)
            # Keep the host scratch in the same disposable workspace. Copy
            # only the fixed diagnostic readback before the host shuts down.
            env.update(OSO_ENTRY_TRACE="1", TEMP=str(profile.parent),
                       TMP=str(profile.parent), TMPDIR=str(profile.parent))
            report["_private_trace"] = (profile.parent, folder / "entry-update.log")
            report["synthetic_grapple_bit"] = 1095
            print("Synthetic Learn_40 control. No natural unlock asserted.", flush=True)
        env["OSO_AI_WATCH"] = args.watch
        for name in ("SHOT","AIM","IMPACT","COMBAT","GRAPPLE"):
            env["OSO_"+name+"_LOG"] = str(folder/(name.lower()+".log"))
        return subprocess.Popen(*params,**kw)
    ticks = sum(t for t,_ in route)+extra_ticks
    process=SimpleNamespace(Popen=launch,run=subprocess.run,CREATE_NO_WINDOW=subprocess.CREATE_NO_WINDOW,
                            DEVNULL=subprocess.DEVNULL,STDOUT=subprocess.STDOUT)
    with patch.object(intro_live,"sp",process):
        await intro_live.run_private(folder,level,scenario or Grapple,report,2400+ticks,105+ticks/30)
    report["route"]=[(n,m) for n,m,_,_ in report["route"]]+report.pop("extra_route",[])
    for trial in report["trials"]:
        mask=trial.pop("masks")[0]
        trial["keys"]=[mask if i==args.seat else 0 for i in range(1,5)]
    (folder/"route.json").write_text(json.dumps(report,indent=2))


def step(value):
    count,mask=map(int,value.split(":"))
    if not (1<=count<=500 and 0<=mask<128):
        raise ValueError("Expected ticks:mask with 1..500 ticks and mask 0..127")
    return count,mask


def check_contact(expect,distances,samples,edges=(),actor=0):
    closest=min(distances,key=distances.get)
    near=distances[closest]
    tests=[(tick,result) for tick,result in samples if abs(tick-closest)<=8]
    print("Anchor 73 HitByCollider near approach",tests or "no samples")
    if not expect:
        return
    check(tests,"Missing anchor hit predicate. Record with --watch 73")
    if expect in ("pass-through","material-mismatch"):
        check(near<.4 and all(t in distances for t in range(closest-6,closest+13)),
              "Need uninterrupted passage through the anchor")
        check(distances[closest-6]>2 and distances[closest+12]>4,
              "Projectile did not continue past the anchor")
        check(min(t for t,_ in tests)<=closest<=max(t for t,_ in tests)
              and all(value==0 for _,value in tests), "Expected negative anchor tests bracketing approach")
    else:
        # PLACE stops one step before flight changes to grapple. A final
        # sample outside three units needs the exact next-step controller
        # change, measured closing speed and the Lum's own hit predicate.
        check(approach(distances,closest,edges,actor) and
              any(value==1 and tick>=closest-2 for tick,value in tests),
              "No anchor hit near projectile approach")


def approach(distances,closest,edges,actor):
    near=distances[closest]
    if near<=3:
        return True
    step=distances.get(closest-1,near)-near
    return (0<step<.7 and near-step<=3 and closest==max(distances) and
            (closest+1,actor,0,2,4) in edges and (closest+1,actor,0,4,3) in edges)


def verify_release(end,seat,edges,key_at,clip_at,height_at):
    # Both P1 and P2 can choose a different jump clip at the apex. Require
    # an independent jump edge, exit from the swing and sustained ascent.
    # The caller binds end to the native RELEASE of this player's shot.
    check(any(key_at(t)&16 and not key_at(t-1)&16 for t in range(end-4,end+2)),
          f"P{seat} missing fresh A press at release")
    post=[clip_at(t) for t in range(end+1,end+11)]
    check(clip_at(end-1) in (65,66) and not set(post)&{65,66}
          and sum(bool(c) for c in post)>=8,f"P{seat} did not exit swing animation")
    if seat==1:
        check(any((t,1,0,8,25) in edges and (t,1,1,8,16) in edges
                  for t in range(end-1,end+4)),"P1 controller did not leave its grapple state")
    rise=height_at(end+10)-height_at(end)
    check(rise>.5 and sum(height_at(t)>height_at(t-1) for t in range(end+1,end+11))>=8,
          f"P{seat} missing continuous post-release ascent")
    print(f"P{seat} release {end} poses",sorted(set(post)),"rise",round(rise,3))


def verify_reset_tail(reset,tests,edges):
    # These routes rule out additional projectiles. Check the full recorded
    # tail because the next native poll may fall outside the ascent window.
    reentry=[t for t,uid,k,a,b in edges if (uid,k,a,b)==(73,1,1,2) and t>=reset]
    late=sorted(t for t,value in tests if value and t>=reset)
    print("Lum 73 post-reset hits",late,"re-entry",reentry)
    check(not reentry,"Lum became occupied again after the last projectile release")
    check(not late,"Lum reported a hit after the last projectile release")


def check_swing(folder,key,seat,lease,closest,anchors,owners,controls,tests):
    slot,launch=key
    transitions=[(int(r[1]),int(r[3]),*map(int,r[6:])) for r in records(folder,"*.trace")
                 if r[0]=="EDGE" and r[2]=="Learn_40"]
    starts=[t for t,uid,kind,a,b in transitions if (uid,kind,a,b)==(65537+slot,0,2,4)
            and abs(t-closest)<=2]
    check(len(starts)==1,"Need one projectile grapple transition near the observed hit")
    start=starts[0]
    check((start,65537+slot,0,4,3) in transitions,"Projectile did not enter grapple control")
    check(any((t,73,1,1,2) in transitions and (t,1) in tests for t in range(start,start+8)),
          "Anchor failed to enter its hit response")
    if seat!=1:
        check(not any(uid==1 and b==8 and abs(t-start)<=2 for t,uid,kind,a,b in transitions),
              "Another player's grapple entered P1's controller")
    releases=[int(r[2]) for r in records(folder,"shot.log") if r[1]=="Learn_40"
              and r[3]=="RELEASE" and int(r[4])==slot and int(r[7])==seat and int(r[8])==lease]
    check(len(releases)==1 and 30<=releases[0]-start<=140,"Missing controlled grapple release")
    end=releases[0]
    resets=[t for t,uid,k,a,b in transitions if (uid,k,a,b)==(73,1,2,1) and t>start]
    check(resets and end-2<=min(resets)<end+10,
          "Anchor did not return to its ready state")
    verify_reset_tail(min(resets),tests,transitions)
    state,extra,clips={},{},{}
    for kind,t,*fields in records(folder,"*.world.log"):
        t=int(t)
        if not launch<=t<=end+10:
            continue
        if kind=="STATE":
            state[t]=(tuple(map(float,fields[:3])),tuple(map(float,fields[4:7])))
        elif kind=="EXTRA":
            extra[t]=(tuple(map(float,fields[1:4])),tuple(map(float,fields[6:9])))
        elif kind=="KEYS":
            clips[t]=int(fields[seat+7])>>16
        elif kind in ("LIFE","SCENE","EGATE"):
            check(int(fields[0])==0,f"Death or script interruption at {t}")
    pos={}
    for t in range(launch,end+11):
        check(owners[t][seat-1]==lease,"Grapple owner changed")
        for i,p in enumerate(state[t]+extra[t],1):
            if i==seat:
                pos[t]=p
            else:
                origin=(state[launch]+extra[launch])[i-1]
                check(controls[t][i-1]==0 and math.dist(origin,p)<.25,
                      f"Idle player P{i} moved during P{seat}'s swing")
    swing=range(start+2,end-1)
    # Native P1 has occasional one-step missing pose IDs (ticks 275 and
    # 293 in the control). Require both clips with no prolonged gaps.
    check({clips[t] for t in swing}-{0}=={65,66} and
          sum(not clips[t] for t in swing)<=len(swing)//10 and
          all(clips[t] or clips[t-1] for t in swing),
          "Owner did not maintain the native swing and turn clips")
    low=min(swing,key=lambda t:pos[t][2])
    check(pos[start][2]-pos[low][2]>3 and pos[end][2]-pos[low][2]>5 and
          math.dist(pos[start][:2],pos[end][:2])>8 and
          max(math.dist(pos[t],pos[t-1]) for t in range(start,end+11))<2,
          "Expected a continuous downward then upward arc")
    check(sum((pos[start][k]-anchors[start][k])*(pos[end][k]-anchors[end][k])
              for k in (0,1))<0,"Owner failed to cross beneath the Lum")
    verify_release(end,seat,transitions,lambda t:controls[t][seat-1],lambda t:clips[t],lambda t:pos[t][2])
    if seat>1:
        # MOVE1 samples the cloned actor at input dispatch. The wire
        # position can already include the ensuing physics step.
        applied={}
        for r in records(folder,"*.movement.log"):
            if r[0]!="MOVE1" or int(r[2])!=seat:
                continue
            t=int(r[1])
            if launch<=t<=end+1:
                check(t not in applied and r[4]=="Learn_40" and int(r[3])==lease and
                      int(r[5])==int(r[7])==controls[t][seat-1],"Clone input or owner mismatch")
                applied[t]=int(r[7])
        check(len(applied)==end+2-launch and any(applied[t]&16 for t in range(end-4,end+2)),
              "Missing native clone controls during the swing")
    print(f"Swing P{seat} attached",start,"low point",low,"released",end,"other seats idle")


def check_material(folder,slot,closest):
    # One row per native character query. The same projectile, target and
    # step must also have been tested against each material bit individually.
    by_tick={}
    for kind,t,actor,*fields in records(folder,"grapple.log"):
        t=int(t)
        if int(actor)!=65537+slot or abs(t-closest)>4:
            continue
        group=by_tick.setdefault(t,{})
        check(kind not in group,"Ambiguous repeated collision query")
        group[kind]=list(map(int,fields))
    matches=[]
    for t,group in by_tick.items():
        if group.get("MATERIAL")==[73,1,8]:
            check(group.get("QUERY")==[1,1,1,0] and
                  group.get("CANDIDATE")==[73,1,0,1,0,1,0,1],
                  "Expected an active same-sector Lum with an unmasked overlap only")
            matches.append(t)
    check(len(matches)>=2 and min(matches)<=closest<=max(matches),
          "Material mismatch did not bracket the closest approach")
    print("Mask 1 queried, only bit 8 overlapped on ticks",sorted(matches))


def inspect(folder,expect=None,grapple_unlocked=False):
    route = folder / "route.json"
    metadata = json.loads(route.read_text()) if route.exists() else {}
    synthetic = grapple_unlocked or metadata.get("synthetic_grapple_bit") == 1095
    if synthetic:
        verify_grapple_control(folder)
    anchors = {}
    controls,owners={},{}
    for kind,t,*fields in records(folder,"*.world.log"):
        if kind=="KEYS":
            controls[int(t)]=tuple(map(int,fields[:4]))
        elif kind=="OWNERS":
            owners[int(t)]=tuple(map(int,fields))
        if kind=="WORLD":
            for value in fields[4:]:
                v=value.split(",")
                if v[:3]==ANCHOR:
                    check(int(t) not in anchors,"Repeated anchor tick")
                    anchors[int(t)]=tuple(map(float,v[6:9]))
    check(anchors,"Learn_40 anchor 73 missing")
    shots={}
    if (folder/"shot.log").exists():
        for r in records(folder,"shot.log"):
            if r[1]=="Learn_40" and r[3]=="ALLOC" and r[9:]==["1","projectiles","Alw_Projectile_"]:
                shots[int(r[4]),int(r[2])]=int(r[7]),int(r[8])
    tracks = trajectories(folder)
    check(tracks,"No recorded projectile")
    tests=[]
    if list(folder.glob("*.trace.ai")):
        for r in records(folder,"*.trace.ai"):
            if r[0]=="Learn_40" and r[2:5]==["73","2","eCond_HitByCollider"]:
                tests.append((int(r[1]),int(r[5])))
    if expect or synthetic:
        check(len(shots)==len(tracks)==1 and set(shots)==set(tracks),
              "Need one matched launch and an unambiguous owner")
    for key,path in tracks.items():
        distances={s:math.dist(x,anchors[s]) for s,x in path if s in anchors}
        t=min(distances,key=distances.get)
        near=distances[t]
        seat,lease=shots.get(key,(0,0))
        print("Slot",key[0],"owner",seat or "unknown","launch",key[1],
              "closest tick",t,"distance",round(near,3),"last tick",path[-1][0])
        if synthetic:
            check(seat == metadata.get("seat"), "Synthetic trial shot belongs to a different player")
        if expect or synthetic:
            check(1<=seat<=4 and lease>0 and
                  all(owners[s][seat-1]==lease for s in range(key[1],t+1)),
                  "Missing or changed projectile owner")
            check(any(controls[s][seat-1]&32 for s in range(key[1]-12,key[1]+1)) and
                  all(not k for s in range(key[1]-12,t+1)
                      for i,k in enumerate(controls[s],1) if i!=seat),"Expected one firing player")
        edges=[tuple(map(int,[r[1],r[3],*r[6:]])) for r in records(folder,"*.trace")
               if r[0]=="EDGE" and r[2]=="Learn_40"]
        check_contact(expect,distances,tests,edges,65537+key[0])
        if expect=="swing":
            check_swing(folder,key,seat,lease,t,anchors,owners,controls,tests)
        if expect=="material-mismatch":
            check((folder/"grapple.log").exists(),"Requires qa/install_grapple_trace.py on a disposable host")
            check_material(folder,key[0],t)
        elif (folder/"grapple.log").exists():
            for r in records(folder,"grapple.log"):
                if int(r[2])==65537+key[0] and abs(int(r[1])-t)<=4:
                    print(*r)
    for r in records(folder,"*.trace"):
        if r[0]=="EDGE" and r[2]=="Learn_40" and r[3]=="73" and int(r[1])>134:
            print("Anchor",*r)
    if expect=="swing":
        print("PASS native grapple, swing and jump release")
        return
    if expect:
        print("PASS projectile observation",expect)
    print("No player attachment or swing asserted.")


def main():
    parser=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--offline",type=Path)
    parser.add_argument("--grapple-unlocked", action="store_true",
                        help="Synthetic bit 1095 in an isolated Learn_40 campaign")
    parser.add_argument("--watch",choices=("pool","73","1"),default="73")
    parser.add_argument("--expect",choices=("pass-through","material-mismatch","anchor-hit","swing"))
    parser.add_argument("--seat",type=int,choices=(1,2,3,4),default=2)
    parser.add_argument("--route",nargs="+",type=step,help="Override ticks:mask steps on the active seat")
    args=parser.parse_args()
    folder=args.offline
    if not folder:
        if args.expect and args.watch!="73":
            parser.error("--expect requires --watch 73 for the Lum's own hit predicate")
        root=ROOT/"buildlogs/evidence"
        root.mkdir(exist_ok=True,parents=True)
        folder=Path(tempfile.mkdtemp(prefix="grapple-",dir=root))
        print("Evidence",folder,flush=True)
        asyncio.run(capture(folder,args))
    inspect(folder,args.expect,args.grapple_unlocked)


if __name__=="__main__":
    main()
