"""Measure the rescuer's and a replacement P4's air shots in Bast_22.

python -B qa/grapple_entry.py buildlogs/evidence/rescue-NEW --require-party
python -B qa/grapple_entry.py buildlogs/evidence/rescue-LOCKED --locked

The optional movement diagnostic needs qa/install_grapple_trace.py on the
disposable host. A locked comparison must still show an ordinary shot.
"""
import argparse
import asyncio
import json
from pathlib import Path
from unittest.mock import patch

if __package__:
    from . import ability_live
    from .controls_live import Client, Peer, check
    from .grapple_resupply import AllPanels, g
else:
    import ability_live
    from controls_live import Client, Peer, check
    from grapple_resupply import AllPanels, g


class RecordingClient(Client):
    @classmethod
    async def connect(cls,*args,**kwargs):
        client=await super().connect(*args,**kwargs)
        client.cells=[]
        client.writer.write(b"CELLS\n")
        await client.writer.drain()
        return client

    async def receive(self):
        line=await super().receive()
        if line.startswith("CELLS "):
            self.cells.append(line)
        return line

    def save_cells(self,folder,name):
        (folder/f"{name}.cells.log").write_bytes(("\n".join(self.cells)+"\n").encode("ascii"))


class Departure(AllPanels):
    """Keep the original sockets while P2 attempts a real exit with keys."""
    def __init__(self,host,peers,*,folder,rest,route):
        super().__init__(host,peers,rest=rest)
        self.folder=folder
        self.route=route

    async def play(self,address,report):
        with patch.object(ability_live,"Client",RecordingClient):
            await super().play(address,report)
        # The four-seat pose decoder deliberately rejects a map change.
        # After the approach, continue using the same validated wire readers
        # and socket identities without assuming the destination's geometry.
        check(len(self.peers)==4 and len(self.tasks)==5,"Missing departure party")
        for task in self.tasks[1:]:
            task.cancel()
        await asyncio.gather(*self.tasks[1:],return_exceptions=True)
        async def watch(client):
            while True:
                await client.receive()
        self.tasks[1:]=[asyncio.create_task(watch(peer.client)) for peer in self.peers]
        def crossing():
            return any(p.client.level.lower()!="bast_22" for p in self.peers)
        report["exit_inputs"]=[]
        for duration,mask in self.route:
            if crossing():
                break
            start=max(self.ticks())
            self.inputs=(0,mask,0,0)
            await self.peers[1].client.send_extended(mask)
            await self.wait(lambda: crossing() or min(self.ticks())>=start+duration,
                            "Departure approach stalled",30+duration/30)
            report["exit_inputs"].append((start,min(self.ticks()),mask))
        self.inputs=(0,0,0,0)
        await self.peers[1].client.send_extended(0)
        end=max(self.ticks())+90
        await self.wait(lambda: min(self.ticks())>=end,"Missing departure readbacks",45)
        for peer in self.peers:
            peer.client.save_cells(self.folder,f"travel-p{peer.client.slot}")
        report["exit_levels"]=[p.client.level for p in self.peers]


class LateEntry(AllPanels):
    def __init__(self,host,peers,*,folder,rest):
        super().__init__(host,peers,rest=rest)
        self.folder=folder

    async def air_shot(self,seat):
        self.seat=seat
        client=self.peers[seat-1].client
        baseline=await self.hold((0,0,0,0),60,10)
        begin=baseline[0].tick
        # AI25 reads the shared bit into the hero's own temporary field.
        # Fire during the ensuing ascent, before the next landing.
        for duration,mask in ((12,16),(10,0),(12,32),(120,0)):
            self.inputs=(0,mask,0,0)
            await client.send_extended(mask)
            first=max(self.ticks())+1
            await self.wait(lambda: min(self.ticks())>=first+duration-1,f"P{seat} air shot stalled",8)
        end=min(self.ticks())
        for t in range(begin,end+1):
            frames=[p.frames.get(t) for p in self.peers]
            check(None not in frames and len(set(frames))==1,f"P{seat} peer mismatch at {t}")
        return dict(begin=begin,end=end)

    async def play(self,address,report):
        # Subscribe on the original sockets before the first barrel. The
        # initial grant and the late-join snapshot are separate observations.
        with patch.object(ability_live,"Client",RecordingClient):
            await super().play(address,report)
        # Exercise the original hero before any roster change can refresh
        # character state. A new clone alone cannot prove this path.
        report["rescuer"]=await self.air_shot(2)
        # Ability.play starts one sender and then one reader per slot.
        # Remove P4 from heartbeat recipients before retiring its reader.
        check(len(self.peers)==4 and len(self.tasks)==5 and self.peers[3].client.slot==4,
              "Unexpected late-entry peer layout")
        original=min(self.ticks())
        old=self.peers.pop()
        reader=self.tasks.pop()
        reader.cancel()
        await asyncio.gather(reader,return_exceptions=True)
        await old.client.leave()
        released=max(self.ticks())
        await self.wait(lambda: min(self.ticks())>=released+30,"P4 departure stalled",6)
        # No resume token or injected hero. The usual allocator must issue
        # a new lease and spawn a new actor in the existing game.
        fresh=await RecordingClient.connect(address,claim=True)
        replacement=Peer(fresh,report["level"])
        self.peers.append(replacement)
        check(fresh.slot==4,"Late guest was not assigned P4")
        fresh.writer.write(b"ACTIVE\nEXTRA\nKEYS\n")
        await fresh.writer.drain()
        self.tasks.append(asyncio.create_task(replacement.receive()))
        window=await self.air_shot(4)
        for peer in (*self.peers[:3],old):
            peer.client.save_cells(self.folder,f"original-p{peer.client.slot}")
        fresh.save_cells(self.folder,"fresh-p4")
        report["party_cells"]=True
        report["late_entry"]=dict(original=original,released=released,active=min(replacement.frames),**window)
        print("P4 voluntary release, new session and air shot",report["late_entry"],flush=True)


class RescuerDeparture(LateEntry):
    """Release P2 during the final panel's native destruction animation."""
    def __init__(self,host,peers,*,folder,rest):
        # rescue-85gh_pr1's final hit and retirement occurred 110 and
        # 303 ticks after release. Audit the actual chronology separately.
        super().__init__(host,peers,folder=folder,rest=180)
        self.absent_ticks=rest

    async def play(self,address,report):
        with patch.object(ability_live,"Client",RecordingClient):
            await AllPanels.play(self,address,report)
        check(len(self.peers)==4 and len(self.tasks)==5 and self.peers[1].client.slot==2,
              "Unexpected rescuer layout")
        check(len(report.get("returns",[]))==2 and report["returns"][-1]["reason"]==
              "Completed the third throw input","Missing final P2 throw")
        original=min(self.ticks())
        old=self.peers.pop(1)
        reader=self.tasks.pop(2)
        reader.cancel()
        await asyncio.gather(reader,return_exceptions=True)
        await old.client.leave()
        old.client.save_cells(self.folder,"original-p2")
        released=max(self.ticks())
        # Four-seat pose decoding is suspended while a seat is empty.
        # Track the remaining sockets' validated WORLD cursors instead.
        await self.wait(lambda: min(self.ticks())>=released+self.absent_ticks,
                        "Remaining party stalled",10+self.absent_ticks/30)
        fresh=await RecordingClient.connect(address,claim=True)
        replacement=Peer(fresh,report["level"])
        self.peers.insert(1,replacement)
        check(fresh.slot==2,"A fresh peer did not receive P2")
        fresh.writer.write(b"ACTIVE\nEXTRA\nKEYS\n")
        await fresh.writer.drain()
        self.tasks.insert(2,asyncio.create_task(replacement.receive()))
        window=await self.air_shot(2)
        for peer in self.peers:
            peer.client.save_cells(self.folder,"fresh-p2" if peer is replacement else
                                   f"original-p{peer.client.slot}")
        report["rescuer_departure"]=dict(original=original,released=released,
                                         active=min(replacement.frames),**window)


def audit_departure_cells(folder,world,owners,entry,first,last,done,award):
    """Require a vacant rescuer slot throughout controller completion and grant."""
    original,released,active,a,b=(entry[k] for k in ("original","released","active","begin","end"))
    check(0<first<last<=original<=released<done<=award<active<=a<b,
          "Rescuer must leave after the final hit and before the machine threshold")
    prior,current=owners.get(original),owners.get(active)
    check(prior and current and len(prior)==len(current)==4 and 0 not in prior+current and
          len(set(prior))==4 and current[1] not in prior and prior[:1]+prior[2:]==current[:1]+current[2:],
          "Expected one new P2 lease")
    vacant=prior[:1]+(0,)+prior[2:]
    transitions=[]
    for t in range(first,b+1):
        row=owners.get(t)
        if not transitions or row!=transitions[-1]:
            transitions.append(row)
        check(t in world and bool(world[t][g.WORD] & (1<<g.BIT))==(t>=award),
              f"Missing or incorrect award at {t}")
        if done<=t<=award:
            check(row==vacant,"P2 still occupied during rescue")
    check(transitions==[prior,vacant,current],"Interrupted or incomplete seat handoff")
    for seat in range(1,5):
        peer=g.samples(folder/f"original-p{seat}.cells.log",channel=b"CELLS")
        for t in range(first,(original if seat==2 else b)+1):
            check(peer.get(t)==world[t],f"Original P{seat} power cells diverged at {t}")
    fresh=g.samples(folder/"fresh-p2.cells.log",channel=b"CELLS")
    check(all(fresh.get(t)==world[t] for t in range(active,b+1)),"Fresh P2 power cells diverged")
    return current[1]


def audit_departure(folder):
    from world.barrel_panels import verify_rescue
    from qa.grapple_persistence import natural_save
    meta=json.loads((folder/"route.json").read_text())
    entry=meta["rescuer_departure"]
    proof=verify_rescue(folder)
    done=proof["rescue"]["controller_completed"]
    award=proof["rescue"]["world_bit_1095"]
    path,=folder.glob("*.world.log")
    lease=audit_departure_cells(folder,g.samples(path,host=True,channel=b"CELLS"),
              g.samples(path,host=True,channel=b"OWNERS"),entry,proof["hits"][0]["contact"],
              proof["hits"][-1]["activation"],done,award)
    saved=natural_save(folder,meta,award,entry["active"]-1)
    shot=audit_air_shot(folder,entry["begin"],entry["end"],2,lease)
    return dict(award=award,save=saved,fresh_p2=shot)


def audit_party_cells(folder,world,owners,prior,entry,award,rescuer):
    """Compare every original socket with the host across the roster change."""
    original,end=entry["original"],entry["end"]
    start=award-30 if award else rescuer["begin"]
    check(0<start<=rescuer["begin"]<original<end,"Missing pre-award party window")
    check(len(set(prior))==4 and all(owners.get(t)==prior for t in range(start,original+1)),
          "Original party changed before P4 departure")
    for seat in range(1,5):
        stop=original if seat==4 else end
        peer=g.samples(folder/f"original-p{seat}.cells.log",channel=b"CELLS")
        for t in range(start,stop+1):
            check(t in world and peer.get(t)==world[t] and
                  bool(world[t][g.WORD] & (1<<g.BIT))==bool(award and t>=award),
                  f"Original P{seat} power cells diverged at {t}")
            check(t in owners and owners[t][seat-1]==prior[seat-1],
                  f"Original P{seat} identity changed at {t}")
    return dict(begin=start,original_end=original,continuing_end=end,award=award)


def audit_fresh_cells(world,guest,owners,current,entry,expected):
    """Include the first complete, playable frame, even before idle settles."""
    first=entry.get("active",entry["begin"])
    check(entry["released"]<first<=entry["begin"],"Invalid fresh P4 activation")
    for t in range(first,entry["end"]+1):
        check(owners.get(t)==current,"Fresh P4 identity changed during activation")
        check(t in world and guest.get(t)==world[t] and world[t][g.WORD]&(1<<g.BIT)==expected,
              f"Guest power cells disagree with expected host state at {t}")


def audit_action(folder,locked=False,*,require_party=False):
    """Correlate the replacement's keys, owner, launch and native queries."""
    meta=json.loads((folder/"route.json").read_text())
    if require_party or any(folder.glob("original-p*.cells.log")):
        check(meta.get("party_cells") is True,"Missing original party cell capture")
    check(meta.get("level")=="Bast_22" and "synthetic_grapple_bit" not in meta and
          not (folder/"entry-update.log").exists(),"Expected a natural Bast_22 visit")
    entry=meta["late_entry"]
    departure,a,b=(entry[k] for k in ("released","begin","end"))
    check(0<departure<a<b and b-a>=190,"Missing late action window")
    path,=folder.glob("*.world.log")
    world=g.samples(path,host=True,channel=b"CELLS")
    guest=g.samples(folder/"fresh-p4.cells.log",channel=b"CELLS")
    expected=0 if locked else 1<<g.BIT
    award=0
    if locked:
        check(not any(row[g.WORD]&64 for row in world.values()),"Control already unlocked")
    else:
        if __package__:
            from .grapple_unlock import audit
        else:
            from grapple_unlock import audit
        _,_,award=audit(folder)
        check(award<departure,"P4 left before the earned award")
    owners=g.samples(path,host=True,channel=b"OWNERS")
    original=entry.get("original",departure-12)
    check(0<original<=departure,"Missing original P4 frame")
    prior=owners[original]
    current=owners[a]
    audit_fresh_cells(world,guest,owners,current,entry,expected)
    vacant=prior[:3]+(0,)
    transitions=[]
    for t in range(original,a+1):
        if not transitions or transitions[-1]!=owners.get(t):
            transitions.append(owners.get(t))
    check(prior[:3]==current[:3] and 0 not in prior+current and current[3] not in prior and
          transitions==[prior,vacant,current] and
          all(owners[t]==current for t in range(a,b+1)),"Missing new P4 ownership")
    continuity=None
    if meta.get("party_cells"):
        check("rescuer" in meta and "original" in entry and "active" in entry,
              "Missing original party action or P4 activation")
        continuity=audit_party_cells(folder,world,owners,prior,entry,award,meta["rescuer"])
    if "rescuer" in meta:
        start,end=meta["rescuer"]["begin"],meta["rescuer"]["end"]
        check(award<start<end<=original and end-start>=190 and
              all(owners.get(t)==prior for t in range(start,original+1)),
              "Rescuer window crossed the award or a roster change")
        if not locked:
            check(all(owners.get(t,(0,0))[1]==prior[1] for t in range(award,start)),
                  "P2 was replaced after earning the ability")
        rescuer=audit_air_shot(folder,start,end,2,prior[1],locked=locked)
        print("PASS original P2 air shot",rescuer)
    result=audit_air_shot(folder,a,b,4,current[3],locked=locked)
    if continuity:
        result["original_party_cells"]=continuity
    print("PASS fresh P4 air shot",result)
    return result


def audit_air_shot(folder,a,b,seat,lease,*,locked=False,offset=0):
    """Validate a clone's native action on a fresh visit or restored timeline.

    a and b are wire ticks. offset maps native local ticks to host wire
    ticks, measured from LEVEL in the same visit's interaction log.
    """
    check(seat in (2,3,4) and lease>0,"Expected a connected clone")
    keys,heights={},{}
    for kind,t,*fields in g.records(folder,"*.world.log"):
        t=int(t)
        if not a<=t<=b:
            continue
        if kind=="KEYS":
            check(all(int(v)==0 for i,v in enumerate(fields[:4],1) if i!=seat),
                  "Unexpected controls from another seat")
            keys[t]=int(fields[seat-1])
        elif kind=="EXTRA" and seat in (3,4):
            i=3 if seat==3 else 8
            check(int(fields[0])&(1<<(seat-1)) and int(fields[i+1])>0,f"P{seat} absent or dead")
            heights[t]=float(fields[i])
        elif kind=="STATE" and seat==2:
            check(int(fields[3])==1,"P2 absent")
            heights[t]=float(fields[6])
    ticks=set(range(a,b+1))
    check(keys.keys()==heights.keys()==ticks,"Missing late-entry poses")
    jumps=[t for t in sorted(ticks) if keys[t]==16]
    shots=[t for t in sorted(ticks) if keys[t]==32]
    check(set(keys.values())=={0,16,32} and len(jumps)>=8 and len(shots)>=8 and
          jumps==list(range(jumps[0],jumps[-1]+1)) and shots==list(range(shots[0],shots[-1]+1)) and
          a+30<jumps[0]<=jumps[-1]<shots[0]-1 and shots[-1]<b and
          heights[shots[0]]-heights[jumps[0]-1]>.5,f"P{seat} did not jump before firing")
    applied={}
    for r in g.records(folder,"*.movement.log"):
        if r[0]=="MOVE1" and int(r[2])==seat and a<=int(r[1])+offset<=b:
            t=int(r[1])+offset
            check(r[4]=="Bast_22" and t not in applied and int(r[3])==lease and
                  int(r[5])==int(r[7])==keys[t] and int(r[6])&keys[t]==keys[t],
                  f"Wrong P{seat} input or lease")
            applied[t]=int(r[9])
    check(applied.keys()==ticks,f"Missing P{seat} native input samples")
    launches=[r for r in g.records(folder,"shot.log") if r[:2]==["SHOT","Bast_22"] and
              a<=int(r[2])+offset<=b and r[3]=="ALLOC" and r[9:]==["1","projectiles","Alw_Projectile_"]]
    check(len(launches)==1 and launches[0][6:9]==["0",str(seat),str(lease)],
          f"Expected one direct projectile on the P{seat} lease")
    shot=launches[0]
    launch,slot=int(shot[2])+offset,int(shot[4])
    # Height alone also rises on a moving mount. MOVE1 must show free
    # flight from the first fire input through actual allocation.
    check(shots[0]<=launch<=shots[-1]+20 and heights[launch]>heights[jumps[0]-1]+.5
          and all(applied[t]==0 for t in range(shots[0],launch+1)),
          f"P{seat} projectile launch was not airborne")
    # Query records carry only a pool slot. Bound them to its first
    # lifetime so a subsequent user of the same slot cannot supply mask 8.
    events=[r for r in g.records(folder,"shot.log") if r[:2]==["SHOT","Bast_22"]
            and r[4]==shot[4] and launch<=int(r[2])+offset<=b and r[3] in ("ALLOC","RELEASE")]
    check(events[0]==shot and (len(events)==1 or
          (events[1][3]=="RELEASE" and events[1][4:9]==shot[4:9])),
          "Unexpected projectile slot reuse")
    last=b if len(events)==1 else int(events[1][2])+offset
    if len(events)>2 and int(events[2][2])+offset==last:
        last-=1
    check((folder/"grapple.log").is_file(),"Missing optional native material trace")
    masks=[int(r[4]) for r in g.records(folder,"grapple.log")
           if r[0]=="QUERY" and launch<=int(r[1])+offset<=last and int(r[2])==65537+slot
           and r[3]=="1" and r[5]=="1"]
    check(1 in masks and (8 in masks)==(not locked),"Unexpected native grapple material probe")
    return dict(lease=lease,jump=jumps[0],fire=shots[0],launch=launch,
                mask_8=masks.count(8),mask_1=masks.count(1),checked_ticks=len(ticks))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder",type=Path)
    parser.add_argument("--locked",action="store_true",help="Require an ordinary shot and no grapple query")
    parser.add_argument("--require-party",action="store_true",
                        help="Require all four original sockets through the grant and P4 replacement")
    args=parser.parse_args()
    audit_action(args.folder,args.locked,require_party=args.require_party)
