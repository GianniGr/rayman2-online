"""Resume an earned Learn_10 rescue with two or four local WGL guests.

Use --record --players 4 --reserve-only for a fresh restart without either
ordinary checkpoint generation. Repeat with --verify FOLDER to recheck the
same mode offline. Both commands require SOURCE and --entry-from ARRIVAL.
Guest ownership and retirement are measured after a simultaneous host start.
"""
import argparse
import asyncio
import hashlib
import json
from pathlib import Path
import tempfile

from abilities.early_route import reward_receipt
from net.checkpoints import HEADER, ENTRY, SCALAR, ENEMY, BINDING, registered_awards
from net.progress import Progress
from qa import cage_persistence, guest_rescue, wgl_checkpoint as wgl
from qa.checkpoint_live import require, lines, world_fields
from qa.flag_sync import check_flags, samples
from qa.peer_check import fingerprint
from qa.progress_events import FLAGS, WORDS
from qa.story_receipt import guest_hp

LEVEL="Learn_10"
START="cage-start.json"


def inputs(original,players,reserve_only):
    require(players in (2,4),"Expected two or four guests")
    revision,slot,_=cage_persistence.visit(original)
    paths=[original/"campaign.json",slot.entry,slot.entry_reserve,slot.earned]
    if not reserve_only:
        paths.extend((slot.path,slot.backup))
    paths=[path for path in paths if path.is_file()]
    record=slot._earned_record(LEVEL) if reserve_only else slot.candidate(LEVEL,0xffffffff)
    require(record and 840 in (registered_awards(record[2]) or ()) and
            (reserve_only or slot.path.read_bytes()==record[3]),
            "Missing selected cage checkpoint")
    manifest=dict(players=players,reserve_only=reserve_only,revision=revision,tick=record[0],
                  files={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in paths})
    return paths,record,manifest


def stage(original,folder,players=2,reserve_only=False):
    """Record the exact prelaunch inventory. A successful resume may repair the primary."""
    require(not any(folder.iterdir()),"Expected an empty private restart folder")
    paths,record,manifest=inputs(original,players,reserve_only)
    for path in paths:
        with (folder/path.name).open("xb") as target:
            target.write(path.read_bytes())
    staged=Progress.for_campaign(folder/"campaign.json",manifest["revision"])
    require((not reserve_only or not (staged.path.exists() or staged.backup.exists())) and
            staged.candidate(LEVEL,0xffffffff)==record and
            {p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in folder.iterdir()}
            ==manifest["files"],"Unexpected staged slot or fallback")
    with (folder/START).open("x") as out:
        json.dump(manifest,out,sort_keys=True)


def evidence(original,folder,players,reserve_only):
    _,record,manifest=inputs(original,players,reserve_only)
    if (folder/START).exists():
        require(json.loads((folder/START).read_bytes())==manifest,"Wrong initial cage slot or party")
    else:
        require(not reserve_only and players==2,"Missing prelaunch inventory")
    _,slot,_=cage_persistence.visit(folder,original)
    require(slot.earned.read_bytes()==(original/slot.earned.name).read_bytes(),
            "Restart changed the earned reserve")
    return record


def native_receipt(state,rows):
    """Match the typed checkpoint, all collectible IDs and its exact native checksum."""
    magic,_,tick,lums,cages,yellow,count=HEADER.unpack_from(state)
    pos=HEADER.size+count*ENTRY.size
    items=[item[0] for item in ENTRY.iter_unpack(state[HEADER.size:pos])]
    counts=[]
    for layout in (SCALAR,ENEMY,BINDING):
        n=int.from_bytes(state[pos:pos+4],"little")
        counts.append(n)
        pos+=4+n*layout.size
    counts.append(int.from_bytes(state[pos:pos+4],"little"))
    layout=" ".join(map(str,counts))
    expected=[f"RESTORE {LEVEL} {tick} {count} {lums} {cages} {yellow}",
              f"APPLIED {LEVEL} {tick} {magic.decode()} {layout} {state[-4:][::-1].hex()}"]
    expected.extend(f"ITEM {LEVEL} {tick} {actor}" for actor in items)
    require([r for r in rows if r.startswith(("RESTORE ","APPLIED ","ITEM "))]==expected,
            "Native cage state mismatch")


def verify(folder,tick,players=2,reserve_only=False,*,original=None):
    original=folder if original is None else original
    at,row,state,_=evidence(original,folder,players,reserve_only)
    require(at==tick,"Wrong checkpoint generation")
    phase=folder/"restore"
    host=lines(phase/"host.txt")
    require(host.count(f"Resuming host checkpoint Learn_10 {tick}")==1 and
            [r for r in host if r.startswith("Checkpoint ")]==["Checkpoint Learn_10 restored"]
            and any(r.startswith(f"Waiting for {players} active player(s) on ") for r in host),
            "Cage checkpoint did not resume")
    actions=lines(phase/"checkpoint.log")
    require(actions[:2]==["OPENING Learn_10 RELEASE",f"RESTORE {row.decode().strip()} WIPE"]
            and not any(r.startswith(("REJECT ","ENTRY ")) for r in actions),
            "Cage checkpoint skipped release or fell back")
    _,_,entry=cage_persistence.visit(original)
    require((phase/"checkpoint-state.bin").read_bytes()==state and
            (phase/"checkpoint-state.entry").read_bytes()==entry,"Changed checkpoint or transfer")
    native_receipt(state,lines(phase/"checkpoint-state.log"))
    guests=[phase/str(i) for i in range(1,5) if (phase/str(i)).is_dir()]
    require(len(guests)==players,"Wrong graphical guest count")
    world,=(phase/"logs").glob("*.world.log")
    shared=wgl.party_hp(world,guests,tick+1)
    if players==2:
        shared.intersection_update(guest_hp(phase,tick+1))
    result=guest_rescue.verify(phase,visual=True)
    report=dict(checkpoint=tick,players=players,reserve_only=reserve_only,
                shared_hp_ticks=len(shared),ownership=result,actors={})
    if 841 in registered_awards(state):
        report["second_ownership"]=guest_rescue.verify(phase,actor=64,visual=True)
    fields=world_fields(state)
    expected=tuple(int.from_bytes(fields[k][-1],"little") for k in FLAGS+WORDS)
    channels={}
    for channel in wgl.CHANNELS:
        paths=[g/channel.decode() for g in guests]
        check_flags(world,paths,channel=channel)
        channels[channel]=samples(world,host=True,channel=channel)
        for path in paths:
            shared.intersection_update(samples(path,channel=channel))
    require(len(shared)>=90,"Insufficient shared progress")
    for t in shared|{tick+1}:
        require(channels[b"FLAGS"][t]+channels[b"CELLS"][t]==expected and
                channels[b"CREDIT"][t]==HEADER.unpack_from(state)[3:6],
                "Lost saved World progress")
    report["shared_progress_ticks"]=len(shared)
    states=wgl.positions(world,tick,players)
    saved=tuple(map(float,row.split()[3:]))
    saved=(saved*2 if len(saved)==6 else saved)[:3*players]
    wgl.continuity(states,saved,tick+1)
    for guest in guests:
        image,=guest.glob("shot-*.bmp")
        require(len(set(image.read_bytes()[54::97]))>=16 and
                any(f"mode=9 lvl={LEVEL} " in r for r in lines(guest/"frames")), "No WGL gameplay")
        commits=[r.split() for r in lines(guest/"commit.log")]
        seat,={int(r[2]) for r in commits}
        require(1<=seat<=players and seat not in report["actors"] and
                all(r[3:]==[LEVEL,"0"] and int(r[1])>tick for r in commits),
                "Unexpected commit or reconnect")
        first,error,ticks=wgl.actor(guest,seat,saved,states)
        report["actors"][seat]=dict(first_readback=first,distance_from_spawn=error)
        shared.intersection_update(ticks)
    require(len(shared)>=20,"Missing simultaneous actor and progression readbacks")
    report["shared_actor_ticks"]=len(shared)
    return report


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    cli.add_argument("--entry-from",type=Path,required=True)
    cli.add_argument("--players",type=int,choices=(2,4),default=2)
    cli.add_argument("--reserve-only",action="store_true")
    mode=cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record",action="store_true")
    mode.add_argument("--verify",type=Path)
    args=cli.parse_args()
    receipt=cage_persistence.verify(args.source,args.entry_from)
    with (args.source/"rewards.jsonl").open(encoding="ascii") as rows:
        party=reward_receipt(rows)
    require(party["grant"]==receipt["grant"],"Wire and native cage grant differ")
    folder=args.verify
    if args.record:
        require(fingerprint("host")==fingerprint("guest"),"Build mismatch")
        parent=wgl.ROOT/"buildlogs/evidence"
        parent.mkdir(parents=True,exist_ok=True)
        folder=Path(tempfile.mkdtemp(prefix="cage-resume-",dir=parent))
        print("Evidence",folder,flush=True)
        stage(args.source,folder,args.players,args.reserve_only)
        asyncio.run(asyncio.wait_for(wgl.phase(folder,True,args.players,LEVEL,story=True),150))
    tick=receipt.get("reserve",receipt["checkpoint"]) if args.reserve_only else receipt["latest"]
    print(json.dumps(verify(folder,tick,args.players,args.reserve_only,original=args.source),indent=2))
