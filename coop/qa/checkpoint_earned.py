"""Replay a private copy of the earned Learn_10 party marker on loopback."""
import asyncio
import hashlib
import json
import shutil
import tempfile
from pathlib import Path

from net import host
from qa.controls_live import ROOT, Client, check
from qa.story_live import Party, StoryPeer


async def replay(source):
    from qa.marker_receipt import verify as marker
    proof=marker(source)
    check(proof["level"]=="Learn_10" and proof["mask"]==15 and
          proof["trigger"]==dict(actor=65,seat=2,after_restore=False),"Expected earned P2 marker")
    out = Path(tempfile.mkdtemp(dir=ROOT/"buildlogs", prefix="parallel-checkpoint-earned-"))
    print(out, flush=True)
    with tempfile.TemporaryDirectory(prefix="earned-copy-") as work:
        save = Path(work)/"campaign.json"
        files = [source/save.name, source/"campaign.json.recovery",
                 *source.glob("campaign.json.*.osc*")]
        def hashes():
            return {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
        before = hashes()
        for p in files:
            shutil.copyfile(p, save.parent/p.name)
        (out/"original.json").write_text(json.dumps(before, indent=2))
        args = host.parse_args(["--story","--players","4","--port","0","--campaign",str(save),
                                "--trace-dir",str(out),"--record-world"])
        closed = asyncio.Event()
        with host.campaign_writer(save):
            engine = asyncio.create_task(host.session(out,args,closed))
            party = Party(engine,[])
            try:
                await party.wait(lambda:args.port,"No listener",20)
                for slot in range(1,5):
                    c = await Client.connect("127.0.0.1:"+str(args.port),claim=True)
                    p = StoryPeer(c,None)
                    p.rewards, p.lum_receipts = {}, {}
                    party.peers.append(p)
                    check(c.slot==slot,"Changed seat")
                    c.writer.write(b"ACTIVE\nSCENES\nEXTRA\nKEYS\nFLAGS\nCELLS\n")
                    await c.writer.drain()
                    party.tasks.append(asyncio.create_task(p.receive()))
                party.tasks.append(asyncio.create_task(party.send()))
                await party.wait(lambda:min(len(getattr(p,"samples",{})) for p in party.peers)>=1920,
                                 "Missing 1920 frames",145)
                for i in range(4):
                    start=min(party.ticks())
                    party.inputs=tuple(4 if j==i else 0 for j in range(4))
                    await party.wait(lambda:min(party.ticks())>=start+11,"No command",10)
                    party.inputs=(0,0,0,0)
                    await party.wait(lambda:min(party.ticks())>=start+26,"No release",10)
            finally:
                closed.set()
                try:
                    await engine
                finally:
                    for task in party.tasks:
                        task.cancel()
                    await asyncio.gather(*party.tasks,return_exceptions=True)
                    for p in party.peers:
                        with (out/("peer-%d.jsonl"%p.client.slot)).open("w") as stream:
                            for t,frame in getattr(p,"samples",{}).items():
                                print(json.dumps([t,*frame,p.rewards.get(t),p.lum_receipts.get(t)]),file=stream)
                        await p.client.close()
                    check(before==hashes(),"Original save changed")
        print((out/"checkpoint.log").read_text(), flush=True)
        print("Peer samples", [len(p.samples) for p in party.peers],flush=True)
        verify(out,source)


def verify(out,source):
    import math
    row = (source/"checkpoint.txt").read_text().strip()
    tick=int(row.split()[2])
    check(("RESTORE "+row+" WIPE") in (out/"checkpoint.log").read_text().splitlines(),"Wrong restore")
    check((source/"checkpoint-state.bin").read_bytes()==(out/"checkpoint-state.bin").read_bytes(),"State changed")
    peers = [[json.loads(line) for line in p.read_text().splitlines()] for p in sorted(out.glob("peer-*.jsonl"))]
    check(len(peers)==4,"Missing seat")
    common = list(zip(*peers))
    check(len(common)>=1920 and all(a==b==c==d for a,b,c,d in common),"Diverging samples")
    first = common[0][0]
    saved = list(map(float,row.split()[3:]))
    error = max(math.dist(v,saved[i*3:i*3+3]) for i,v in enumerate(first[3][1]))
    check(error<.01 and first[0]==tick+1,"Pose or first tick mismatch")
    sets = []
    for name in ("rewards","lum"):
        with (source/(name+".jsonl")).open() as stream:
            expectations,=[r for r in map(json.loads,stream) if r[0]==tick]
        check(len(expectations[1])==4 and len(set(map(tuple,expectations[1])))==1,"Unmatched source")
        sets.append(expectations[1][0])
    check(all(a[0]==tick+1+i and a[1:3]==["learn_10",0] and a[4:]==sets
              for i,(a,*_) in enumerate(common)),"Lost progress or stream continuity")
    owners = {}
    life = {}
    for line in (out/"world.txt").read_text().splitlines():
        if line.startswith(("OWNERS ","LIFE ")):
            kind,t,*fields=line.split()
            (owners if kind=="OWNERS" else life)[int(t)]=list(map(int,fields))
    check(all(owners[a[0]]==[1,2,3,4] and life[a[0]][0]==0 for a,*_ in common),"Lost owner or death")
    moves=[]
    for i in range(4):
        rows=[a[3] for a,*_ in common if a[3][2][i]==4]
        check(rows and all(sum(s[2])==4 for s in rows),"Missing seat control")
        distances=[math.dist(a[:2],b[:2]) for a,b in zip(rows[0][1],rows[-1][1])]
        check(distances[i]>.05 and max(distances[:i]+distances[i+1:])<.01,"Unexpected control response")
        moves.append(dict(seat=i+1,start=rows[0][0],end=rows[-1][0],held=len(rows),xy=distances))
    result=dict(shared=len(common),first=first[0],last=common[-1][0][0],max_error=error,progress=sets,moves=moves)
    (out/"verified.json").write_text(json.dumps(result,indent=2))
    print(result,flush=True)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source",type=Path,default=ROOT/"buildlogs/evidence/traversal-nrgq795r")
    parser.add_argument("--verify", type=Path)
    options = parser.parse_args()
    if options.verify:
        verify(options.verify,options.source)
    else:
        asyncio.run(replay(options.source))
