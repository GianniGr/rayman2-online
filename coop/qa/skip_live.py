"""Verify unanimous votes and a native cinematic exit on a private host."""
import argparse
import asyncio
from contextlib import suppress
import json
import os
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from campaign.compile_events import parse_trace
from net import host
from net.client import Client


def require(ok, detail):
    if not ok:
        raise RuntimeError(detail)


async def heartbeat(client):
    while True:
        await client.send(0)
        await asyncio.sleep(.05)


async def receive(client, frames, votes, dismiss):
    credits_start=None
    scene=state=None
    try:
        while True:
            row=(await client.receive()).split()
            tick=int(row[1])
            if row[0]=="SCENE":
                scene=tick,int(row[2])
            elif row[0]=="STATE":
                state=tick,row[5]
            elif row[0]=="WORLD":
                require(scene and scene[0]==tick and state==(tick,"1"),"incomplete paired tick")
                token=scene[1]
                level=client.level.lower()
                frames[tick]=(level,token)
                if level=="staff_10" and credits_start is None:
                    credits_start=tick
                if not token:
                    continue
                if dismiss and level=="staff_10":
                    # Send the former scene token for P2 before its actual vote.
                    # P1, P3 and P4 alone must not release the second movie.
                    delta=tick-credits_start-dismiss+1
                    if delta==0 and client.slot==2:
                        vote=frames[120][1]
                    elif delta==(30 if client.slot==2 else client.slot):
                        vote=token
                    else:
                        continue
                elif level!="end_10":
                    continue
                elif client.slot==1 and tick in (120,135):
                    vote=token  # repeated votes from one peer count once
                elif (client.slot,tick) in ((3,160),(4,170)):
                    vote=token  # three of four votes must leave the scene running
                elif client.slot==2 and tick==145:
                    vote=token+1  # stale scene identity cannot provide the second vote
                elif client.slot==2 and tick==210:
                    vote=token
                else:
                    continue
                client.writer.write(f"SKIP {tick} {vote}\n".encode("ascii"))
                await client.writer.drain()
                votes.append([tick,client.slot,vote])
    except EOFError:
        return


async def exercise(folder, evidence, count, dismiss):
    campaign=folder/"campaign.json"
    args=SimpleNamespace(port=0,bind="127.0.0.1",players=count,capacity=count,
                         campaign=campaign,level="End_10",rules=None,trace_dir=evidence,
                         pause_budget=0,persistent=True,frames=400+dismiss)
    closed=asyncio.Event()
    peers, tasks, votes = [], [], []
    frames=[{} for _ in range(count)]
    main=asyncio.create_task(host.session(folder,args,closed))
    try:
        while not args.port:
            if main.done():
                await main
                raise RuntimeError("Host stopped before listening")
            await asyncio.sleep(.02)
        for records in frames:
            client=await Client.connect("127.0.0.1:"+str(args.port))
            peers.append(client)
            client.writer.write(b"SCENES\nACTIVE\n")
            await client.writer.drain()
            tasks.extend([asyncio.create_task(heartbeat(client)),
                          asyncio.create_task(receive(client,records,votes,dismiss))])
        require({peer.slot for peer in peers}==set(range(1,count+1)),"missing seat")
        await main
        await asyncio.wait_for(asyncio.gather(*tasks[1::2]),3)
    finally:
        closed.set()
        if not main.done():
            main.cancel()
            with suppress(asyncio.CancelledError):
                await main
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks,return_exceptions=True)
        for client in peers:
            with suppress(ConnectionError,asyncio.TimeoutError):
                await asyncio.wait_for(client.close(),1)

    (evidence/"votes.json").write_text(json.dumps(votes))
    first=frames[0]
    require(first and all(first==other for other in frames[1:]),"peers disagree on map or scene")
    require(list(first)==list(range(1,(max(first) if dismiss else args.frames)+1)),"gap in the campaign snapshot stream")
    token=first[120][1]
    expected=[[120,1,token],[135,1,token],[145,2,token+1],[210,2,token]]
    if count==4:
        expected.extend([[160,3,token],[170,4,token]])
    require(token and sorted(v for v in votes if v[0]<=210)==sorted(expected),
            "expected one vote, duplicate, wrong token, then unanimity")
    require(all(first.get(t)==("end_10",token) for t in range(120,211)),
            "scene ended before unanimous vote")
    applied=(folder/"skip-applied.txt").read_text().splitlines()
    require(len(applied)==1+bool(dismiss),"unexpected number of native skips")
    when,seen,level,mask=applied[0].split()
    when=int(when)
    require(210<=when<=230 and int(seen)==token and level.lower()=="end_10" and int(mask)==(1<<count)-1,
            "native input did not match unanimous vote")
    traces=sorted(evidence.glob("*.trace"))
    require(len(traces)==2,"expected one native transfer")
    visit,=parse_trace(traces[0].read_bytes())
    boundary=visit["boundary"]
    require(boundary and boundary["event"]=="EXIT" and boundary["target"].lower()=="staff_10",
            "missing natural credits exit")
    end=boundary["tick"]
    require(when<=end<=when+8 and first[end]==("end_10",token),"delayed exit after skip")
    credits,=parse_trace(traces[1].read_bytes())
    # Credits have their own native controller. Match its actual lifecycle,
    # including the first inactive frame, without accepting the old token.
    changes={frame: (0 if entry[0]=="END_SCENE" else entry[2])
             for line,frame,_ in credits["rows"] if line in credits["automatic"]
             for entry in [credits["automatic"][line]]}
    current=0
    for offset in range(1,61):
        current=changes.get(offset,current)
        require(current!=token and first.get(end+offset)==("staff_10",current),
                f"missing or stale credits scene on frame {offset}")
    require(any(changes.values()),"missing independent native credits scene")
    if dismiss:
        base=end+dismiss
        second=first[base][1]
        require(second and second!=token and all(first.get(t)==("staff_10",second)
                    for t in range(base,base+31)), "credits closed before final vote")
        expected.append([base,2,token])
        expected.extend([base+(30 if i==2 else i),i,second] for i in range(1,count+1))
        require(sorted(votes)==sorted(expected), "missing or repeated credits vote")
        at,seen,level,mask=applied[1].split()
        require(base+30<=int(at)<=base+50 and int(seen)==second and level.lower()=="staff_10"
                and int(mask)==(1<<count)-1, "wrong credits decision applied")
        final=credits["boundary"]
        require(final and final["event"]=="DISMISS" and not final["group"] and
                final["target"].lower()=="staff_10" and int(at)<=final["tick"]<=int(at)+8 and
                final["tick"]==max(first), "missing synchronized credits dismissal")
        require(not (folder/"campaign-complete.txt").exists(), "diagnostic start awarded victory")
    progress=json.loads(campaign.read_text())
    require(progress["revision"]==2 and progress["level"].lower()=="staff_10" and
            not Path(str(campaign)+".complete.json").exists(),"invalid campaign progress")
    result=dict(players=count,votes=votes,applied=when,exit=end,credits=end+1,dismissal=credits["boundary"],matched_ticks=len(first))
    (evidence/"result.json").write_text(json.dumps(result,indent=2))
    print("PASS unanimous native skip",result,flush=True)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--four",action="store_true",help="Require four votes and reject a three-seat majority")
    cli.add_argument("--dismiss",type=int,default=0,metavar="FRAME",
                     help="Vote again in the credits, using this relative frame as the start")
    options=cli.parse_args()
    if options.dismiss and not 65<=options.dismiss<=12000:
        cli.error("Use --dismiss with a frame between 65 and 12000")
    count=4 if options.four else 2
    clean={k:v for k,v in os.environ.items() if not k.startswith(("OSO_","R2_REGRESS_"))}
    base=ROOT/"buildlogs"/"evidence"
    base.mkdir(parents=True,exist_ok=True)
    evidence=Path(tempfile.mkdtemp(prefix="skip-",dir=base))
    print("Skip evidence",evidence,flush=True)
    with tempfile.TemporaryDirectory(prefix="oso-skip-") as tmp, patch.dict(os.environ,clean,clear=True):
        asyncio.run(asyncio.wait_for(exercise(Path(tmp),evidence,count,options.dismiss),95+options.dismiss//30))
