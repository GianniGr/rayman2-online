"""Play the start of a new campaign with four private input peers.

The regular --story host runs with its normal bounded snapshots. Only SKIP
votes may accelerate the two movies. No map, location or event is injected.
"""
import asyncio
import json
from pathlib import Path
import tempfile

if __package__:
    from .controls_live import Client, Exercise, IDLE, Peer, ROOT, check, decode, motion
else:
    from controls_live import Client, Exercise, IDLE, Peer, ROOT, check, decode, motion
from net import host


class StoryPeer(Peer):
    async def receive(self):
        parts, current = {}, None
        self.samples, self.votes = {}, []
        while True:
            row=(await self.client.receive()).split()
            kind, tick = row[0],int(row[1])
            if kind=="PAUSE":
                continue
            if current!=tick:
                parts,current={},tick
            if kind!="WORLD":
                parts[kind]=row[2:]
                continue
            frame=decode(tick,parts)
            check(frame and "SCENE" in parts, f"Incomplete roster or missing scene at {tick}")
            if hasattr(self,"inventory"):
                check(("FLAGS" in parts)==("CELLS" in parts), f"Partial inventory at {tick}")
                self.inventory[tick]=([list(map(int,parts[k])) for k in ("FLAGS","CELLS")]
                                      if "FLAGS" in parts else None)
            if hasattr(self,"rewards") and "FLAGS" in parts and "CELLS" in parts:
                # Registered World[46] and the ownership word containing
                # the two Learn_10 cages. Bind them to this exact WORLD.
                self.rewards[tick]=(int(parts["FLAGS"][3]),int(parts["CELLS"][26]))
                if hasattr(self,"lum_receipts"):
                    self.lum_receipts[tick]=(int(parts["FLAGS"][2]),int(parts["CELLS"][43]),
                                             int(parts["CELLS"][36]))
            level=self.client.level.lower()
            scene=int(parts["SCENE"][0])
            # A scene token identifies an occurrence. It need not encode
            # the frame number (guide pages carry an ordinal too).
            if not self.samples or self.samples.get(tick-1,(None,None))[1]!=scene:
                scene_start=tick
            self.samples[tick]=(level,scene,frame)
            if not scene and level=="jail_20":
                self.frames[tick]=frame
            if scene and tick>=scene_start+90+self.client.slot*7 and scene not in self.votes:
                self.client.writer.write(f"SKIP {tick} {scene}\n".encode("ascii"))
                await self.client.writer.drain()
                self.votes.append(scene)


def opening(samples):
    """Prove the level change and both scene releases on every joined socket."""
    check(len(samples)==4 and all(samples),"Missing party observations")
    first=samples[0]
    last=min(max(peer) for peer in samples)
    check(last>1 and all(first.get(t) and all(peer.get(t)==first[t] for peer in samples[1:])
                         for t in range(1,last+1)), "Opening stream diverged or skipped ticks")
    levels, scenes = [], []
    for t in range(1,last+1):
        name,token,_=first[t]
        if not levels or levels[-1][1]!=name:
            levels.append((t,name))
        if token and (not scenes or scenes[-1][2]!=token):
            scenes.append((t,name,token))
    expected=["jail_10","jail_20"]
    check([n for _,n in levels]==expected and [n for _,n,_ in scenes]==expected,
          f"Expected both opening movies, got {levels} and {scenes}")
    check(scenes[0][2]!=scenes[1][2] and not first[last][1] and last>scenes[1][0]+60,
          "Stale opening token or missing handoff")
    return dict(levels=levels,scenes=scenes,shared_ticks=last)


class Party(Exercise):
    def alive(self):
        if self.host.done():
            self.host.result()
            raise RuntimeError("Host stopped before the story handoff")
        for task in self.tasks:
            if task.done():
                task.result()
                raise RuntimeError("Peer stopped during play")

    async def play(self,args):
        await self.wait(lambda:args.port,"No listener",20)
        for slot in range(1,5):
            client=await Client.connect("127.0.0.1:"+str(args.port),claim=True)
            peer=StoryPeer(client,None)
            self.peers.append(peer)
            check(client.slot==slot,"Wrong slot")
            client.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\n")
            await client.writer.drain()
            self.tasks.append(asyncio.create_task(peer.receive()))
        self.tasks.append(asyncio.create_task(self.send()))
        def control():
            for peer in self.peers:
                if not peer.frames or len(peer.frames)<35:
                    return False
                t=max(peer.frames)
                if not any(row[:2][0]=="jail_20" and row[1] for row in peer.samples.values()):
                    return False
                if any(step not in peer.frames for step in range(t-29,t+1)):
                    return False
            return True
        await self.wait(control,"Second movie did not hand control back",320)
        moves=[]
        for index in (1,3,0,2):
            for mask in (1,2,4,8):
                await self.hold(IDLE,18)
                command=tuple(mask if i==index else 0 for i in range(4))
                move=motion(await self.hold(command,16),index)
                if move["moved"]:
                    moves.append(move)
                    break
            else:
                raise RuntimeError(f"No independent movement on P{index+1}")
        await self.hold(IDLE,20)
        summary=opening([p.samples for p in self.peers])
        summary.update(moves=moves,votes=[p.votes for p in self.peers])
        return summary


async def exercise(folder):
    with tempfile.TemporaryDirectory(prefix="story-party-") as work:
        save=Path(work)/"party.json"
        stop=Path(work)/"stop"
        args=host.parse_args(["--story","--players","4","--port","0","--campaign",str(save),
                              "--trace-dir",str(folder),"--stop-file",str(stop)])
        engine=asyncio.create_task(host.run(args))
        party=Party(engine,[])
        try:
            summary=await party.play(args)
        finally:
            stop.touch()
            for task in party.tasks:
                task.cancel()
            await asyncio.gather(*party.tasks,return_exceptions=True)
            await asyncio.gather(*(p.client.close() for p in party.peers),return_exceptions=True)
            await engine
        traces=sorted(folder.glob("*.trace"))
        boundary=summary["levels"][1][0]-1
        check(len(traces)==2 and any(line.lower().split()[:4]==
              ["boundary",str(boundary),"exit","jail_20"] for line in traces[0].read_text().splitlines()),
              "Missing native exit from Jail_10")
        check(save.is_file(),"No campaign persisted")
        with host.campaign_writer(save):
            resumed=host.Campaign(save,["Jail_10","Jail_20"],host.STORY_OPENING)
            check(resumed.revision==2 and resumed.level=="Jail_20" and resumed.previous=="Jail_10",
                  "Stale or incorrect campaign after shutdown")
        summary.update(saved_level=resumed.level,revision=resumed.revision)
        (folder/"opening.json").write_text(json.dumps(summary,indent=2,allow_nan=False))
        print("PASS online campaign opening",summary["levels"],summary["shared_ticks"],
              "shared ticks, four independent moves, saved",resumed.level)


if __name__=="__main__":
    root=ROOT/"buildlogs"/"evidence"
    root.mkdir(exist_ok=True,parents=True)
    evidence=Path(tempfile.mkdtemp(prefix="story-",dir=root))
    print("Story evidence",evidence,flush=True)
    asyncio.run(exercise(evidence))
