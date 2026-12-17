"""Replay a private copy of an earned upper Learn_10 checkpoint with four peers.

python -B -m campaign.upper_scene_probe buildlogs/evidence/traversal-m3i25vrg --record
python -B -m campaign.check_learn_hub CAPTURE --require-transfer

The recording is diagnostic. Only the independent transfer check can certify
the handoff. No map request, actor state, scene or movement is injected.
"""
import argparse
import asyncio
import json
import math
from pathlib import Path
import shutil
import tempfile
from unittest.mock import patch

from abilities.early_route import CHECKPOINT, DOWN, UP, CompassGuest, Pilot
from net import host
from net.checkpoints import registered_awards
from qa.cage_restart import inputs, stage
from qa.story_live import Client, IDLE, Party, ROOT, StoryPeer, check


SELECTOR=(26.3617,107.702,25.9398)


def approach(route,pilot,pos,reward,receipts):
    """Correct a missed attack lane with a short real strafe, then aim again."""
    # Repeat shots from x=30.49 in upper-scene-fgbcugmj produced one
    # hit then a reset. Successful P2 launches were around x=31.0–31.2.
    # Between jumps, reorient using the fixed compass. Leave an already
    # successful line alone and never infer a grant from position.
    mask=route.step(pilot,pos,reward,receipts)
    return route.cage_alignment(pos) or mask


async def drive(party, args, folder, tick, limit, saved, revisit):
    await party.wait(lambda:args.port, "No listener", 20)
    for slot in range(1,5):
        kind=CompassGuest if slot==2 else Client
        client=await kind.connect("127.0.0.1:"+str(args.port),claim=True)
        peer=StoryPeer(client,None)
        peer.rewards,peer.lum_receipts={},{}
        party.peers.append(peer)
        check(client.slot==slot,"Changed seat")
        client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\nFLAGS\nCELLS\n")
        await client.writer.drain()
        party.tasks.append(asyncio.create_task(peer.receive()))
    party.tasks.append(asyncio.create_task(party.send()))
    pilot=Pilot(learn_entry=True,dialogue=True,revision=18,p2_rescue=True,second_cage=True)
    route=pilot.lum.downstream
    route.index=len(route.path)-1
    base=tick
    rescue=arrival=last_without_flags=None
    playback=released=outside=returned=ready_for_walk=None
    with (folder/"frames.jsonl").open("x") as frames,(folder/"rewards.jsonl").open("x") as rewards:
        while not pilot.stop:
            await party.wait(lambda:min(party.ticks())>tick,"Missing common frame",40)
            end=min(party.ticks())
            for current in range(tick+1,end+1):
                group=[p.samples.get(current) for p in party.peers]
                check(group[0] and group.count(group[0])==4,f"Party disagreement at {current}")
                level,scene,frame=group[0]
                controls=IDLE
                if last_without_flags:
                    check(level=="mapmonde","Missing progress before a non-transfer frame")
                if level=="learn_10":
                    values=[p.rewards.pop(current,None) for p in party.peers]
                    receipts=[p.lum_receipts.pop(current,None) for p in party.peers]
                    if rescue and values==receipts==[None]*4:
                        # The last ModeChangeLevel snapshot can omit both World
                        # arrays. Accept only if the next frame is MapMonde.
                        last_without_flags=current
                        frames.write(json.dumps([current,level,scene,frame.xyz,frame.held,controls],
                                                allow_nan=False,separators=(",",":"))+"\n")
                        continue
                    check(values[0] and receipts[0] and values.count(values[0])==4 and
                          receipts.count(receipts[0])==4,"Missing shared rescue progress")
                    rewards.write(json.dumps([current,values])+"\n")
                    distance=math.dist(frame.xyz[1],SELECTOR)
                    if current==base+1:
                        if saved:
                            check(distance<10 and values[0]==(2,384),"Expected saved rescue in range")
                            ready_for_walk=current
                        else:
                            check(math.dist(frame.xyz[1],CHECKPOINT)<2 and values[0]==(1,128),
                                  "Missing upper checkpoint and first grant")
                        party.peers[1].client.fix_axis()
                    if values[0][1]&256:
                        if not rescue:
                            rescue=current
                            print("Shared rescue",current,flush=True)
                        if scene:
                            playback=playback or current
                        elif playback and not released:
                            released=current
                            ready_for_walk=ready_for_walk or current
                            print("Released",current,flush=True)
                        if revisit and ready_for_walk and current-ready_for_walk>=500 and not scene:
                            if distance>11 and not outside:
                                outside=current
                            if outside and distance<10 and not returned:
                                returned=current
                                print("Re-approach",outside,returned,flush=True)
                            if not returned:
                                controls=(0,UP if outside else DOWN,0,0)
                            elif current-returned>=900 and playback and released and playback>returned:
                                pilot.stop="re-approach observed"
                        if current-rescue>limit:
                            pilot.stop="post rescue limit"
                    elif not scene and current-base>=45:
                        mask=approach(route,pilot,frame.xyz[1],values[0],receipts[0])
                        controls=(0,mask,0,0)
                else:
                    check(level=="mapmonde" and rescue,"Unexpected transfer")
                    arrival=arrival or current
                    if current-arrival>=30:
                        pilot.stop="transfer"
                frames.write(json.dumps([current,level,scene,frame.xyz,frame.held,controls],
                                        allow_nan=False,separators=(",",":"))+"\n")
                if current-base>limit+2000:
                    pilot.stop="observation limit"
            tick=end
            if controls!=party.inputs:
                party.inputs=controls
                await asyncio.gather(*(p.client.send_extended(mask)
                                       for p,mask in zip(party.peers,controls)))
    return dict(stop=pilot.stop,shared_ticks=tick,rescue=rescue,arrival=arrival,
                last_without_flags=last_without_flags,
                playback=playback,released=released,outside=outside,returned=returned,
                votes=[p.votes for p in party.peers])


async def record(source,limit,revisit=False):
    _,record,_=inputs(source,4,False)
    keys=registered_awards(record[2])
    check(keys in ({840},{840,841}),"Expected earned upper rescue checkpoint")
    root=ROOT/"buildlogs/evidence"
    root.mkdir(exist_ok=True,parents=True)
    marker="DIAGNOSTIC-SYNTHETIC.txt"
    synthetic=source.name.startswith("diagnostic-") or (source/marker).exists()
    prefix="diagnostic-synthetic-upper-scene-" if synthetic else "upper-scene-"
    folder=Path(tempfile.mkdtemp(prefix=prefix,dir=root))
    print("Evidence",folder,flush=True)
    stage(source,folder,4,False)
    if synthetic:
        (folder/marker).write_text("Synthetic checkpoint from "+source.name+
                                   ". Exclude from earned campaign progress.\n")
    stop=folder/"stop"
    args=host.parse_args(["--story","--players","4","--port","0","--campaign",
                          str(folder/"campaign.json"),"--record-world",
                          "--trace-dir",str(folder),"--stop-file",str(stop)])
    original_env,original_session,original_map=host.engine_environment,host.session,host.next_map

    def watched(*args,**kwargs):
        env=original_env(*args,**kwargs)
        env["OSO_AI_WATCH"]="55,57,58,68,72,73,83" if synthetic else "55,57,58,67,68,69,70,73"
        return env

    def preserve(box):
        for name in ("game.log","skip-applied.txt","checkpoint.log","transition.txt",
                     "transition-entry.txt","transition.tmp","collectibles.exit",
                     "checkpoint-state.exit","exit-proof.txt","campaign-rules-error.txt",
                     "campaign.log","checkpoint-state.bin","checkpoint.txt"):
            if (box/name).is_file() and not (folder/name).exists():
                shutil.copyfile(box/name,folder/name)

    def changing(box,*args,**kwargs):
        preserve(box)  # The host consumes the transition files on arrival.
        return original_map(box,*args,**kwargs)

    async def session(box,options,closed):
        try:
            return await original_session(box,options,closed)
        finally:
            preserve(box)

    with patch.object(host,"engine_environment",watched),patch.object(host,"session",session), \
            patch.object(host,"next_map",changing):
        engine=asyncio.create_task(host.run(args))
        party=Party(engine,[])
        try:
            summary=await drive(party,args,folder,record[0],limit,841 in keys,revisit)
            summary["synthetic"]=synthetic
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks,return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers),return_exceptions=True)
            await engine
    (folder/"traversal.json").write_text(json.dumps(summary,indent=2))
    print("Recorded traversal",summary)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    cli.add_argument("--record",action="store_true",required=True)
    cli.add_argument("--limit",type=int,default=8500)
    cli.add_argument("--revisit",action="store_true",help="After 500 idle frames walk P2 out and back")
    args=cli.parse_args()
    asyncio.run(record(args.source,args.limit,args.revisit))
