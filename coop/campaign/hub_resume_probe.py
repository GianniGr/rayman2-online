"""Replay a private Mapmonde campaign entry with four protocol clients.

--roundtrip records selection, then starts another host from the resulting
save and audits both captures against the supplied earned checkpoint.
"""
import argparse
import asyncio
import hashlib
import json
import shutil
import tempfile
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import CompassGuest
from campaign.compile_events import parse_trace
from net import host
from net.campaign import Campaign
from qa.controls_live import motion
from qa.hub_destination import OPPOSITE, PULSE, RELEASE, SETTLE, guests_idle, opening_release, reversal
from qa.story_live import Client, IDLE, Party, ROOT, StoryPeer, check


class HubHeading(CompassGuest):
    async def send_extended(self,mask):
        if not self.fixed:
            return await super().send_extended(mask)
        tick=self.last[b"WORLD"]
        self.seq+=1
        self.writer.write(f"INPUTT {self.seq} {mask} {tick} 49155\n".encode("ascii"))
        await self.writer.drain()


def controls(mode,tick):
    if mode in ("select","replay"):
        if (450<=tick<870 or 1100<=tick<1590) and (tick-450)%70<9:
            return (32,0,0,0)
        # The party arrives at marker 14 (Learn_30). UP moves back to
        # marker 13 (Learn_10); keep that route as a distinct replay probe.
        if mode=="replay" and 900<=tick<990:
            return (1,0,0,0)
        if 1660<=tick<1672:
            return (16,0,0,0)
        return IDLE
    if mode=="dialogue":
        if 450<=tick<2200 and (tick-450)%70<9:
            return (32,0,0,0)
        if 2250<=tick<2340:
            return (1,0,0,0)
        return IDLE
    if mode=="directions":
        for i,(seat,key) in enumerate(((0,1),(0,2),(0,4),(0,8),(2,1),(3,1),(1,1))):
            if 350+i*270<=tick<435+i*270:
                return tuple(key if j==seat else 0 for j in range(4))
    else:
        steps=((365,90,1),(675,90,2),(1000,90,1)) if mode=="heading" else (
            (300,12,16),(365,90,1),(610,12,32),(675,90,1),(935,12,64),(1000,90,1))
        for start,count,key in steps:
            if start<=tick<start+count:
                return (key,0,0,0)
    return IDLE


def published_release(folder,level,arrival):
    """Read the flushed QA trace without assuming the engine and peers are in lockstep."""
    paths=sorted(folder.glob("*.trace"))
    if not paths:
        return None
    path=paths[-1]
    try:
        visit,=parse_trace(path.read_bytes())
        if visit["level"].lower()!=level:
            return None
        native=opening_release(visit)
        with path.with_suffix(".interaction.log").open() as stream:
            for line in stream:
                if line.startswith("LEVEL ") and line.endswith("\n"):
                    _,wire,local,name=line.split()
                    if name.lower()==level and int(wire)>=arrival and int(local)>=native:
                        return int(wire)
    except (FileNotFoundError,PermissionError,ValueError):
        # A partial append or an opening still in progress keeps everyone neutral.
        return None


class DestinationControls:
    """Settle after the native landing; prove both P1 directions before the clones."""
    def __init__(self, *, primary_pulse=PULSE):
        self.primary_pulse=primary_pulse
        self.release=None
        self.moves=[]
        self.samples=[]
        self.idle=0
        self.direction=0
        self.sending=0
        self.anchor=None

    def step(self,scene,frame):
        if scene or self.release is None or frame.tick<=self.release:
            self.idle=self.sending=0
            self.samples.clear()
            if len(self.moves)==1:
                self.moves.clear()
            self.anchor=None
            return IDLE
        seat=max(0,len(self.moves)-1)
        if not seat and self.anchor and not guests_idle(self.anchor,frame):
            self.moves.clear()
            self.samples.clear()
            self.anchor=None
            self.idle=self.sending=0
            return IDLE
        if not self.sending and (seat==4 or self.idle<SETTLE):
            self.idle=0 if any(frame.held) else self.idle+1
            return IDLE
        if not seat and self.anchor is None:
            self.anchor=frame
        reverse=len(self.moves)==1
        mask=OPPOSITE[self.moves[0]["mask"]] if reverse else (1,2,4,8)[self.direction]
        command=tuple(mask if i==seat else 0 for i in range(4))
        self.sending+=1
        if frame.held==command:
            self.samples.append(frame)
        else:
            self.samples.clear()
        pulse=PULSE if seat else self.primary_pulse
        if len(self.samples)==pulse or self.sending>=60:
            result=motion(self.samples,seat) if len(self.samples)==pulse else None
            valid=result and result["moved"]
            if valid and not seat:
                valid=result["distance_xy"]>=.25
            if valid and (not reverse or reversal(self.moves[0],result)):
                self.moves.append(result)
                print("Independent movement",result,flush=True)
                if len(self.moves)>1:
                    self.direction=0
            else:
                if reverse:
                    self.moves.clear()
                self.anchor=None
                self.direction=(self.direction+1)%4
            self.idle=self.sending=0
            self.samples.clear()
            return IDLE
        return command


async def drive(party,args,folder,mode,initial="mapmonde",base=0):
    await party.wait(lambda:args.port,"No listener",20)
    for seat in range(1,5):
        kind=HubHeading if seat==1 and mode=="heading" else Client
        client=await kind.connect("127.0.0.1:"+str(args.port),claim=True)
        peer=StoryPeer(client,None)
        peer.inventory={}
        party.peers.append(peer)
        check(client.slot==seat,"Changed seat")
        client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\nFLAGS\nCELLS\n")
        await client.writer.drain()
        party.tasks.append(asyncio.create_task(peer.receive()))
    party.tasks.append(asyncio.create_task(party.send()))
    tick=base
    arrival=None
    destination=None
    tester=DestinationControls()
    deadline=base+dict(directions=2330,dialogue=2550,select=3500,replay=3500,restart=3500).get(mode,1520)
    with (folder/"frames.jsonl").open("x") as frames, (folder/"inventory.jsonl").open("x") as inventory:
        while tick<deadline:
            await party.wait(lambda:min(party.ticks())>tick,"Missing common frame",40)
            end=min(party.ticks())
            for current in range(tick+1,end+1):
                group=[p.samples.get(current) for p in party.peers]
                check(group[0] and group.count(group[0])==4,f"Party disagreement at {current}")
                progress=[p.inventory.pop(current) for p in party.peers]
                check(progress.count(progress[0])==4, f"Inventory disagreement at {current}")
                inventory.write(json.dumps([current,progress],separators=(",",":"))+"\n")
                level,scene,frame=group[0]
                if level!="mapmonde" and not arrival:
                    arrival=current
                    deadline=current+3500
                    destination=level
                    print("Arrived",level,current,flush=True)
                if current==base+1:
                    check(level==initial,"Wrong campaign entry")
                    if mode=="heading":
                        party.peers[0].client.fix_axis()
                if arrival:
                    check(level==destination,"Unexpected second map change")
                    if tester.release is None and (current-arrival)%10==0:
                        tester.release=published_release(folder,level,arrival)
                    sent=tester.step(scene,frame)
                else:
                    sent=IDLE if scene else controls(mode,current)
                frames.write(json.dumps([current,level,scene,frame.xyz,frame.held,sent],
                                        allow_nan=False)+"\n")
            tick=end
            if len(tester.moves)==5 and tester.idle>=RELEASE:
                break
            if sent!=party.inputs:
                party.inputs=sent
                await asyncio.gather(*(p.client.send_extended(mask)
                                       for p,mask in zip(party.peers,sent)))
    if mode=="heading":
        check(party.peers[0].client.heading_ack,"Missing heading acknowledgement")
    if mode in ("select","replay","restart"):
        summary=dict(arrival=arrival,destination=destination,intro_release=tester.release,
                     moves=tester.moves,shared_ticks=tick,
                     votes=[p.votes for p in party.peers])
        (folder/"destination.json").write_text(json.dumps(summary,indent=2,allow_nan=False))
        check(arrival and len(tester.moves)==5 and tester.idle>=RELEASE,
              "Missing native landing, P1 reversal or independent guest movement")


async def record(source,mode):
    root=ROOT/"buildlogs/evidence"
    marker="DIAGNOSTIC-SYNTHETIC.txt"
    synthetic=source.name.startswith("diagnostic-") or (source/marker).exists()
    prefix="diagnostic-synthetic-hub-resume-" if synthetic else "hub-resume-"
    folder=Path(tempfile.mkdtemp(prefix=prefix,dir=root))
    print("Evidence",folder,flush=True)
    files={}
    for path in source.glob("campaign.json*"):
        if path.is_file() and not path.name.endswith(".lock"):
            shutil.copyfile(path,folder/path.name)
            files[path.name]=hashlib.sha256((folder/path.name).read_bytes()).hexdigest()
    if synthetic:
        (folder/marker).write_text("Private synthetic continuation. Exclude from earned progress.\n")
    (folder/"probe.json").write_text(json.dumps(dict(mode=mode,source=source.name,inventory=True,
                                                     synthetic=synthetic,files=files)))
    save=folder/"campaign.json"
    campaign=Campaign(save,None,inspect=True)
    initial=campaign.level.lower()
    base=0
    if mode=="restart":
        check((campaign.previous or "").lower()=="mapmonde" and initial!="mapmonde",
              "Expected a committed departure from the hub")
        base=host.recovery_report(save).get("tick") or 0
    else:
        check(initial=="mapmonde","Expected hub save")
    stop=folder/"stop"
    args=host.parse_args(["--story","--players","4","--port","0","--campaign",str(save),
                          "--record-world","--trace-dir",str(folder),"--stop-file",str(stop)])
    original,original_map,original_session=host.engine_environment,host.next_map,host.session

    def watched(*args,**kwargs):
        env=original(*args,**kwargs)
        env["OSO_AI_WATCH"]="1,2,12,13,14,34,84,96"
        env["OSO_HUB_PAD_LOG"]=str(folder/"hub.pad.log")
        env["OSO_HUB_GUARD_LOG"]=str(folder/"hub.guard.log")
        return env

    def preserve(box):
        for name in ("game.log","transition.txt","transition-entry.txt","transition.tmp",
                     "collectibles.exit","collectibles.entry","checkpoint-state.exit","exit-proof.txt","checkpoint.log",
                     "checkpoint-state.log","checkpoint-state.entry","checkpoint-state.bin",
                     "campaign-rules-error.txt","wipe.txt"):
            if (box/name).is_file() and not (folder/name).exists():
                shutil.copyfile(box/name,folder/name)

    def changing(box,*args,**kwargs):
        preserve(box)
        return original_map(box,*args,**kwargs)

    async def session(box,options,closed):
        try:
            return await original_session(box,options,closed)
        finally:
            preserve(box)
            if (box/"checkpoint.log").is_file():
                shutil.copyfile(box/"checkpoint.log",folder/"checkpoint-final.log")

    with patch.object(host,"engine_environment",watched),patch.object(host,"session",session), \
            patch.object(host,"next_map",changing):
        engine=asyncio.create_task(host.run(args))
        party=Party(engine,[])
        try:
            await drive(party,args,folder,mode,initial,base)
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks,return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers),return_exceptions=True)
            await engine
    from qa.hub_controls import check_inventory
    check_inventory(folder)
    return folder


async def roundtrip(source,checkpoint,origin,replay=False):
    from qa.hub_destination import audit
    from qa.parallel_live import HOST, host_hash
    digest=host_hash(HOST)
    selected=await record(source,"replay" if replay else "select")
    restarted=await record(selected,"restart")
    proof=audit(selected,source,restarted,checkpoint=checkpoint,origin=origin,replay=replay)
    check(host_hash(HOST)==digest,"Host changed between selection and restart")
    proof.update(host_sha256=digest,source=source.name,selection=selected.name,
                 restarted=restarted.name)
    with (restarted/"roundtrip.json").open("x") as stream:
        json.dump(proof,stream,indent=2,allow_nan=False)
    print("PASS earned hub roundtrip",json.dumps(proof),flush=True)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    mode=cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record",choices=("directions","action","heading","dialogue","select","replay","restart"))
    mode.add_argument("--roundtrip",type=Path,metavar="CHECKPOINT",
                      help="Learn_10 checkpoint or the source itself for an uninterrupted New Game")
    cli.add_argument("--first-cage",type=Path,metavar="ORIGIN")
    cli.add_argument("--replay",action="store_true",help="Verify returning to Learn_10 in --roundtrip")
    args=cli.parse_args()
    if args.roundtrip:
        asyncio.run(roundtrip(args.source,args.roundtrip,args.first_cage,args.replay))
    elif args.first_cage or args.replay:
        cli.error("--first-cage and --replay require --roundtrip")
    else:
        asyncio.run(record(args.source,args.record))
