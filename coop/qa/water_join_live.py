"""Join Water_10 while P1 is caught. Use the normal host unless testing --low-hp.

The optional low-health variant requires the disposable water_low_hp.py setup.
The only input used to move P1 into the hazard is the ordinary network pad.
Use --replace for an explicit departure or --resume for a lost connection
and ticket-based return during the spectator countdown.
"""
import argparse
import asyncio
import json
import math
from pathlib import Path
import tempfile

if __package__:
    from .intro_live import Client, IDLE, Intro, Peer, ROOT, check, run_private
    from .sparse_live import Observer, RosterExercise
    from .water_hazard import read_frames, records
else:
    from intro_live import Client, IDLE, Intro, Peer, ROOT, check, run_private
    from sparse_live import Observer, RosterExercise
    from water_hazard import read_frames, records


class LateArrival(Intro):
    async def play(self, address, report):
        self.tasks.append(asyncio.create_task(self.send()))
        for seat, tick in enumerate((0, 18, 36, 570), 1):
            if seat == 4:
                await self.wait(lambda: min(self.ticks()) >= 264, "Missing control window", 24)
                self.inputs = (9, 0, 0, 0)
                await self.wait(lambda: min(self.ticks()) >= 494, "Missing approach", 18)
                self.inputs = (8, 0, 0, 0)
            if tick:
                await self.wait(lambda: min(self.ticks()) >= tick, "Missing join window", 12)
            client = await Client.connect(address, claim=True)
            peer = Peer(client, "Water_10")
            self.peers.append(peer)
            check(client.slot == seat, "Unexpected slot")
            client.writer.write(b"ACTIVE\nEXTRA\nKEYS\n")
            await client.writer.drain()
            self.tasks.append(asyncio.create_task(peer.receive()))
        await self.hold(IDLE, 42)
        await self.wait(lambda: min(self.ticks()) >= 840, "P1 reaction did not finish", 20)
        press = await self.hold((0, 0, 0, 16), 14)
        report["jump"] = press[0].tick
        rest = await self.hold(IDLE, 140, 10)
        report["end"] = rest[-1].tick
        for tick in range(press[0].tick, rest[-1].tick + 1):
            samples = [p.frames.get(tick) for p in self.peers]
            check(None not in samples and len(set(samples)) == 1, f"Peer mismatch at {tick}")


def audit(folder, report):
    life = list(records(folder, "*.life.log"))
    events = [(int(r[1]), int(r[2]), r[3]) for r in life if r[0] == "SCHOOL"]
    check([(seat, tag) for _,seat,tag in events] == [(1,"HIT"),(1,"CAMERA"),(1,"CLEAR")],
          f"Expected one P1 reaction, got {events}")
    check([r[2] for r in life if r[0] == "DEATH"] == ["1"], "Unexpected death")
    setup = [r[1:] for r in life if r[0] == "HP_SETUP"]
    check(setup == ([["420","1","1"]] if report["low_hp"] else []), "Wrong diagnostic host")
    joined = next((int(r[1]) for r in records(folder,"*.world.log")
                   if r[0] == "OWNERS" and int(r[5])), None)
    check(joined and events[1][0] < joined < events[2][0], "P4 missed P1's death animation")
    end, jump = report["end"], report["jump"]
    frames = read_frames(folder, joined, end, True)
    markers = [(int(r[1]), int(r[2]), r[3], int(r[4])) for r in life if r[0]=="WATER_JOIN"]
    check([(s,op,hp) for _,s,op,hp in markers] == [(4,"WAIT",30),(4,"READY",30)],
          f"Missing placement for P4, got {markers}")
    wait, ready = (r[0] for r in markers)
    check(joined-1<=wait<=ready<=joined+10, "Delayed placement despite dry survivors")
    check(frames[joined]["hp"][0] == (0 if report["low_hp"] else 10),
          "P1 was not in the expected damage branch")
    check(all(f["hp"][1:3]==[12,12] and not f["dead"] & 6 for f in frames.values()),
          "Dry survivors changed")
    check(all((f["dead"] & 8 and f["hp"][3]==0) if t<ready else
              (not f["dead"] & 8 and f["hp"][3]==int(f["EXTRA"][10])==30)
              for t,f in frames.items()), "P4 inherited injury, died or was never released")
    check(all(min(math.dist(frames[t]["xyz"][3], frames[t]["xyz"][i]) for i in (1,2))<.5
              for t in range(ready, jump)), "P4 did not settle with a dry teammate")
    check(all(frames[t]["dead"]==1 for t in range(events[2][0],end+1)),
          "Only P1 should spectate after the fall")
    check(all(list(map(int,frames[t]["KEYS"][:4]))==[0,0,0,16] for t in range(jump,jump+14)),
          "P4 jump not applied independently")
    z = [frames[t]["xyz"][3][2] for t in range(jump-1,end+1)]
    check(max(z)-z[0]>2 and abs(z[-1]-z[0])<.25, "P4 failed to jump and land")
    return dict(joined=joined, ready=ready, death=events[2][0], jump_height=max(z)-z[0])


class PrimaryClient(Client):
    """Keep the per-recipient LIFE rows, never the ticket, as test evidence."""
    def __init__(self, *args):
        super().__init__(*args)
        self.life = []

    async def _line(self):
        # Roster announcements are not ticked snapshots. Let Client validate
        # every frame, including LIFE, even immediately after a LEVEL record.
        while True:
            line = await super()._line()
            if not line.startswith((b"ROSTER ", b"NAME ")):
                return line

    async def receive(self):
        row = await super().receive()
        if row.startswith("LIFE "):
            self.life.append(list(map(int, row.split()[1:])))
        return row


class EmptyPrimary(RosterExercise):
    """Keep playing while P1 is away during the spectator countdown."""
    def __init__(self, host, peers):
        super().__init__(host,None,None)

    async def close(self):
        await asyncio.gather(*(peer.stop() for peer in self.peers), return_exceptions=True)

    async def connect_primary(self, ticket=None):
        client = await PrimaryClient.connect(self.address, claim=ticket is None, resume=ticket)
        # The relay sends per-seat LIFE only to ROSTER subscribers on this socket.
        client.writer.write(b"ROSTER\nACTIVE\nEXTRA\nKEYS\n")
        peer = Observer(client)
        self.peers.append(peer)
        self.tasks.extend(peer.tasks)
        check(client.slot == 1 and client.token and client.token != ticket,
              "Missing P1 claim or rotated resume ticket")
        return client

    async def play(self,address,report):
        self.address,self.report=address,report
        report["windows"]=[]
        resume = report.get("resume", False)
        for seat in range(1,5):
            if resume and seat == 1:
                await self.connect_primary()
            else:
                await self.join(seat)
            await self.window(f"join {seat}",seconds=25)
        for target,mask in ((264,0),(494,9),(570,8),(680,0)):
            self.peers[0].mask=mask
            await self.wait(lambda: min(self.ticks())>=target,"P1 approach stalled",20)
        ticket = await self.leave(1, reserve=resume)
        await self.window("P1 absent",count=24)
        survivor = await self.window("P2 jump",(0,16,0,0),14)
        await self.window("P2 lands",count=140,seconds=12)
        if resume:
            primary = await self.connect_primary(ticket)
            resumed = await self.window("P1 resumed", count=36)
            await self.wait(lambda: min(self.ticks()) >= resumed[0].tick+600,
                            "Missing post-resume countdown", 30)
            report["resume_life"] = [row for row in primary.life if row[0]>=resumed[0].tick]
        else:
            await self.join(1)
            await self.window("P1 replaced",count=36)
        new = await self.window("P1 jump",(16,0,0,0),14)
        end = await self.window("P1 lands",count=140,seconds=12)
        report.update(jumps=[survivor[0].tick,new[0].tick],end=end[-1].tick)


def audit_replacement(folder, report):
    resume = report.get("resume", False)
    events = list(records(folder,"*.life.log"))
    check([(r[2],r[3]) for r in events if r[0]=="SCHOOL"] ==
          [("1","HIT"),("1","CAMERA"),("1","CLEAR")],"Missing isolated P1 fall")
    deaths = [r for r in events if r[0]=="DEATH"]
    check(len(deaths)==1 and deaths[0][2]=="1" and int(deaths[0][1])<680,"Unexpected deaths")
    end = report["end"]
    frames = {t:{} for t in range(670,end+1)}
    for kind,stamp,*fields in records(folder,"*.world.log"):
        t=int(stamp)
        if t in frames and kind in ("LIFE","STATE","WORLD","OWNERS","KEYS","SCENE","EXTRA"):
            check(kind not in frames[t], "Duplicate host record")
            frames[t][kind]=fields
    check(all(len(f)==7 for f in frames.values()), "Missing host data")
    old = frames[670]["OWNERS"]
    away = [t for t,f in frames.items() if f["OWNERS"][0]=="0"]
    check(old[0]!="0" and len(away)>=160 and away[-1]<end and away==list(range(away[0],away[-1]+1)),
          "P1 was not absent through a full P2 jump")
    back = away[-1]+1
    new = frames[back]["OWNERS"]
    # VACANT uses the pre-step clock, while RECOVER and OWNERS describe the
    # completed host step. A replacement must not inherit the departed timer.
    markers = [row for row in events if row[0]=="VACANT" and int(row[1])<end]
    check(len(markers)==2 and markers[0][2]=="HOLD" and markers[1][2]=="RETURN" and
          int(markers[0][1])+1==away[0] and int(markers[1][1])+1==back and
          markers[0][3]==markers[1][3] and int(markers[0][4])>0, "Invalid vacancy markers")
    release = back
    if resume:
        check(new==old and len(set(old))==4 and "0" not in old, "Original P1 owner did not resume")
        death = int(deaths[0][1])+1
        # The host decrements a dead seat after roster sync, including the
        # first step back. Absent steps spend none of the reserved time.
        remaining = death+600-(away[0]-1)
        check(int(markers[0][3])>0 and 1<remaining<600 and
              int(markers[0][4])==int(markers[1][4])==remaining,
              "Reservation lost or reset the remaining countdown")
        release = back+remaining-1
        check(release+120<end, "Missing post-countdown control window")
        recovered = [r for r in events if r[0]=="RECOVER" and r[2]=="1" and int(r[1])<=end]
        check(recovered and all(int(r[1])==release and r[3:]==["22",markers[0][3],markers[0][3]]
                                for r in recovered), "Missing exact AI22 recovery at countdown expiry")
    else:
        check(markers[1][4]=="0", "Death timer crossed between P1 owners")
        check(any(r[0]=="RECOVER" and int(r[1])==back and r[2]=="1" for r in events),
              "No confirmed safe return for replacement P1")
        check(new[0] not in old+["0"] and new[1:]==old[1:], "Expected a new P1 and unchanged peers")
    for t,f in frames.items():
        expected = old if t<away[0] else ["0",*old[1:]] if t<back else new
        check(f["OWNERS"]==expected and f["SCENE"]==["0"], f"Unexpected transition at {t}")
        dead = t<away[0] or back<=t<release
        check(int(f["LIFE"][0])==int(dead), f"Stale or missing death mask at {t}")
        check([f["WORLD"][1],f["EXTRA"][4],f["EXTRA"][9]]==["12"]*3,
              "Another hero was injured")
        if resume:
            ticks = death+600-t if t<away[0] else release-t if back<=t<release else 0
            check(list(map(int,f["LIFE"][1:]))==[(ticks+59)//60,0,0,0],
                  f"Incorrect host countdown at {t}")
            check(f["WORLD"][0]==("0" if t<release else "30"), f"Wrong resumed health at {t}")
        elif t>=back:
            check(f["WORLD"][0]=="30","New P1 inherited damage")
        if away[0]<=t<back:
            check(f["KEYS"][0]=="0","Absent P1 had controls")
    trace = list(records(folder,"*.trace"))
    check(sum(r[0]=="VISIT" for r in trace)==1 and not any(
          (r[3],r[6],r[7],r[8]) in (("1","0","22","44"),("2","0","1","9"))
          for r in trace if r[0]=="EDGE" and away[0]<=int(r[1])<=end),
          "Solo death or camera script ran during P1 vacancy or replacement")
    heights=[]
    check(len(report["jumps"])==2, "Requires P2 and P1 jump windows")
    for seat,jump in zip((2,1),report["jumps"]):
        check((away[0]<jump<back-120 if seat==2 else release<jump<end-120), "Bad jump window")
        z=[float(frames[t]["STATE"][2 if seat==1 else 6]) for t in range(jump-1,jump+125)]
        check(max(z)-z[0]>2 and abs(z[-1]-z[0])<.25, f"P{seat} failed to jump and land")
        heights.append(max(z)-z[0])
    position = tuple(map(float, frames[release]["STATE"][:3]))
    f=frames[release]
    check(any(math.dist(position,tuple(map(float,xyz)))<.5 for xyz in
              (f["STATE"][4:7],f["EXTRA"][1:4],f["EXTRA"][6:9])),
          "P1 did not reappear beside a living player")
    if resume:
        observed = report.get("resume_life", [])
        check(observed and back<=observed[0][0]<=back+15 and release<observed[-1][0]<=end,
              "Missing resumed P1 countdown samples")
        for t,row in enumerate(observed, observed[0][0]):
            check(t<=end and row==[t,*map(int,frames[t]["LIFE"][:2])],
                  f"P1 peer disagrees with host countdown at {t}")
        return dict(vacant=away[0],resumed=back,remaining=remaining,returned=release,jump_heights=heights)
    return dict(vacant=away[0],replaced=back,jump_heights=heights)


async def probe(low_hp, replace, resume=False):
    folder = ROOT/"buildlogs"/"evidence"
    folder.mkdir(parents=True,exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="water-join-",dir=folder))
    print("Water join evidence",folder,flush=True)
    report = dict(level="Water_10",low_hp=low_hp,replace=replace,passed=False)
    if resume:
        report["resume"] = True
    try:
        await run_private(folder,"Water_10",EmptyPrimary if replace or resume else LateArrival,report,2200,90)
        report.update((audit_replacement if replace or resume else audit)(folder,report))
        report["passed"] = True
        print("PASS P1 reserved return" if resume else
              "PASS P1 replacement" if replace else "PASS P4 late join during P1 water death",
              {k:v for k,v in report.items() if k not in ("windows","resume_life")})
    finally:
        (folder/"water-join.json").write_text(json.dumps(report,indent=2,allow_nan=False))


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument("--low-hp",action="store_true")
    mode.add_argument("--replace",action="store_true")
    mode.add_argument("--resume",action="store_true",help="Reconnect P1 using a reserved ticket")
    args=parser.parse_args()
    asyncio.run(probe(args.low_hp,args.replace,args.resume))
