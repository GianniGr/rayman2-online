"""Read the installed PC Learn_10 exit scripts and optional native traversal.

python -B -m campaign.check_learn_hub [CAPTURE]
The script identifies possible outcomes. Report the native EXIT and next
visit separately, without treating a scene or collected item as a transfer.
"""
import argparse
import json
from pathlib import Path
import struct

from campaign.check_guide import KNOWN, NAME
from campaign.compile_events import LEARN_MOVIES, parse_trace, require
from qa.grapple_script import ROOT, matches, read_level


def verify_navigation(data):
    def word(at):
        require(0<=at<len(data)-3, "unexpected script pointer")
        return struct.unpack_from("<I",data,at)[0]

    def script(at):
        return word(at)-0x7922550+0x104f1b

    def intelligence(slot,standard,family,model,expected):
        require(struct.unpack_from("<III",data,standard)==(family,model,slot-1),
                "unexpected controller identity")
        brain=word(standard-0x14c)-0x7e5cf54+0xd035
        current=script(brain)
        require(word(current)==expected, "unexpected controller behavior table")
        return current

    def buffers(ai):
        descriptor=script(ai+12)
        return script(descriptor+4),script(descriptor+8)

    # The portal only stays enabled on a previous successful completion.
    gate=intelligence(73,0x117cd,26,39,0x793b2fc)
    cage=intelligence(64,0xfb1d,27,36,0x792f230)
    require(data.startswith(b"JCP_ARG_CageLums_I1\0",0xfb1d+80) and
            word(script(script(cage))+4)==8 and word(script(script(gate))+4)==5,
            "unexpected rescue cage or ending selector behavior count")
    intelligence(83,0x13d25,30,43,0x79400fc)
    intelligence(55,0xd1dd,24,33,0x7926c84)
    world=(2,12),(23,0x1b5ad8),(11,42)
    matches(data,0x11de2f,(0,0),(3,248),*world,(12,1133),(0,8))
    for at,disabled in ((0x11debf,0),(0x11df4b,1)):
        matches(data,at,(23,0x7e63aec),(4,174),(12,17),(12,disabled))
    # With cage 64 previously broken, wait for the hero within ten units.
    # Otherwise the current rescue itself starts the movie selection.
    matches(data,0x11df9f,(0,0),(3,248),*world,(12,841),(0,8),(4,69),(28,0x793b410))
    matches(data,0x11dff3,(4,69),(28,0x793b41c))
    matches(data,0x11e31b,(0,0),(1,6),(3,3),(23,0x1a22d8),(13,0x41200000),
            (0,8),(4,69),(28,0x793b404))
    matches(data,0x11e36f,(0,0),(3,248),*world,(12,841),(0,8),(4,69),(28,0x793b404))
    matches(data,0x11e01b,(0,1),(1,1),(3,248),*world,(12,1130),(3,248),*world,(12,1133))
    # All four choices share actor 55, the stage and the same movie script.
    for design in buffers(gate):
        require(struct.unpack_from("<4I",data,design)==(0x7aff178,0x7b0214c,0x7b02208,0x7b022c4),
                "unexpected ending selection")
    for slot,standard in zip(LEARN_MOVIES,(0xed0d,0x10c29,0x10e21,0x11015)):
        for design in buffers(intelligence(slot,standard,20,29,0x7911c0c)):
            require(word(design+8)==0x7aff088 and word(design+92)==0x7b025b4 and
                    word(design+100)==0x7afcc6c, "unexpected ending cast")
            suffix,speech={57:(b"",0x7aff220),67:(b"_1_pas_assez",0x7b02380),
                           68:(b"_n_assez",0x7b024f8),69:(b"_n_pas_assez",0x7b0243c)}[slot]
            require(data.startswith(b"SDZ_THX"+suffix+b"\0",standard+80)
                    and word(design+104)==speech, "unexpected ending scene or dialogue")
    # The shared actor's nested signal tests run deeper than matches() allows.
    # Check every exact native depth. Signal 98 clears completion. Signal 99
    # sets it and invokes the native map request.
    def branch(at,depths,*nodes):
        require(len(depths)==len(nodes),"incomplete ending proof")
        for index,(depth,(kind,value)) in enumerate(zip(depths,nodes)):
            offset=at+index*8
            arg,_,d,t=struct.unpack_from("<IHBB",data,offset)
            require((arg,d,t)==(value,depth,kind),f"unexpected ending node at {offset:#x}")

    # Both branches test World[43] == 0. Only the matching native
    # controller's own transitions establish which movie actually played.
    for at,slot in ((0x11e083,0),(0x11e18b,2)):
        branch(at,[2,3,4,5,5,4,2,3,4,5,3,4,5,5,4,5,5,6,6],
               (0,0),(1,4),(2,12),(23,0x1b5ad8),(11,43),(12,0),(0,8),
               (0,0),(1,49),(11,slot),(0,8),(2,11),(11,4),(11,slot),
               (2,24),(11,slot),(4,174),(12,17),(12,0))
    # Follow the separate speech actor to behavior 3, rule 1. Its held
    # input clears the waiting flag, then retires the optional helper.
    prompt=intelligence(70,0x1120d,20,28,0x790f8a0)
    repeat=intelligence(71,0x113f9,20,28,0x790f8a0)
    table=script(script(prompt))
    for slot,standard,name in ((58,0xeef9,b"SDZ_BlaBla"),(72,0x115e5,b"SDZ_BlaBla_n_assez")):
        speech=intelligence(slot,standard,20,28,0x790f8a0)
        require(data.startswith(name+b"\0",standard+80) and script(script(speech))==table,
                "unexpected successful ending dialogue")
    require(data.startswith(b"SDZ_BlaBla_n_pas_assez\0",0x113f9+80) and
            script(script(repeat))==table,"unexpected revisit dialogue")
    third=script(table)+2*12
    require(data.startswith(b"SDZ_BlaBla_1_pas_assez\0",0x1120d+80) and
            table==0xf2bab and word(table+4)==3 and third==0xf2bd7 and
            word(third+8)==2 and script(script(third))==0xf2fab,
            "unexpected ending dialogue or behavior table")
    branch(0xf2fab,[1,2,1],(0,1),(11,9),(0,8))
    action=(14,0x199224)
    branch(0xf30c3,[1,2,3,4,2,3,4,4,3,4,5,3,4,5,4,5,5],
           (0,9),(0,0),(1,44),action,(0,8),(2,11),(11,9),(12,0),
           (0,0),(1,49),(11,10),(0,8),(4,139),(11,10),(2,11),(11,10),(0,13))
    # Guides use this same action in their held and edge checks. The
    # movie's skip request has its own entry and further conditions.
    branch(0x1070c7,[2,3],(1,44),action)
    branch(0x108393,[2,3],(1,45),action)
    branch(0xf85f7,[3,4],(1,45),(14,0x19920c))
    branch(0xf8907,[5,6],(1,45),(14,0x19920c))

    branch(0x10a0a3,[18,19,20,20,18]+[19,20,21,21,20,20]*2,
           (0,0),(1,4),(11,0),(12,98),(0,8),(4,351),*world,(12,1130),(12,1),
           (4,351),*world,(12,1133),(12,0))
    branch(0x10a1db,[19,20,21,21,19,20,21,22,22,21,21,20,21,21,22,20,21,21,20,21],
           (0,0),(1,4),(11,0),(12,99),(0,8),(4,351),*world,(12,1133),(12,1),
           (4,1),(23,0x1a22d8),(3,43),(23,0x1a22d8),(4,343),(12,3),(12,1),
           (4,86),(20,0x79278bc))
    matches(data,0x1240df,(1,4),(11,5),(12,0),(0,8),(4,86),(20,0x7941928))
    require(all(data.startswith(b"mapmonde\0",script(at)) for at in (0x10a273,0x124107)),
            "unexpected hub destination")


def route(visits):
    indices=[i for i,v in enumerate(visits) if v["level"].lower()=="learn_10"]
    require(len(indices)==1,"expected one Learn_10 visit")
    index,=indices
    visit=visits[index]
    edges=[(line,t,key[1:]) for line,t,key in visit["rows"] if not key[4]]
    gate=[(t,k[4]) for _,t,k in edges if k[:4]==(73,26,39,0) and k[4:] in ((3,2),(4,2))]
    playback=[]
    shared={(t,visit["automatic"][line][1]) for line,t,_ in visit["rows"]
            if line in visit["automatic"] and visit["automatic"][line][0]=="SCENE"}
    for line,t,key in edges:
        if key[0] in LEARN_MOVIES and key[1:]==(20,29,0,6,4):
            playback.append(dict(tick=t,actor=key[0],shared=(t,key[0]) in shared))
    portals=[t for _,t,k in edges if k==(83,30,43,0,3,6)]
    exit_event=visit["boundary"] or {}
    exit_tick=exit_event.get("tick") if exit_event.get("event")=="EXIT" and \
        exit_event["target"].lower()=="mapmonde" else None
    next_level=visits[index+1]["level"] if index+1<len(visits) else None
    return dict(gate=gate,playback=playback,portal=portals,exit_tick=exit_tick,
                next_level=next_level,hub_visit=bool(exit_tick and (next_level or "").lower()=="mapmonde"
                and visits[index+1]["rows"]))


def transfer(visits,frames,summary,clock_lines=(),*,players=4):
    """Require the actual level boundary and consecutive full-party wire frames."""
    require(players in (2,3,4),"wrong party size")
    status=route(visits)
    require(status["hub_visit"],"missing native Learn_10 to MapMonde handoff")
    boundary=status["exit_tick"]
    require(frames and frames[-1][0]==summary["shared_ticks"] and
            all(f[0]==frames[0][0]+i for i,f in enumerate(frames)), "discontinuous party frames")
    at=boundary-frames[0][0]
    require(0<=at<len(frames)-1 and frames[at][1].lower()=="learn_10" and
            frames[at+1][1].lower()=="mapmonde", "wrong wire destination or transfer tick")
    for row in frames[at:at+2]:
        require(len(row)==6 and all(len(field)==players for field in row[3:]) and
                all(len(pos)==3 for pos in row[3]), "missing four-seat handoff")
    first=next(row[0] for row in frames if row[1].lower()=="learn_10")
    # A checkpoint restart can run the opening internally before it
    # resumes publication. LEVEL pairs the wire tick with the AI frame.
    clock={}
    for row in clock_lines:
        fields=row.split()
        if fields[:1]!=["LEVEL"] or fields[-1].lower()!="learn_10":
            continue
        require(len(fields)==4,"invalid LEVEL clock")
        wire,native=map(int,fields[1:3])
        require(native>0 and wire>0 and native not in clock,"ambiguous LEVEL clock")
        clock[native]=wire
    def published(frame):
        require(not clock or frame in clock,"missing LEVEL clock pair")
        return clock.get(frame,first+frame-1)
    visit=next(v for v in visits if v["level"].lower()=="learn_10")
    movies=[event for event in status["playback"] if
            any(frame<=event["tick"] for frame,_ in status["gate"])]
    if movies:
        last=movies[-1]
        require(last["shared"] and last["actor"] in (57,68),
                "missing shared success branch before hub exit")
        token=next(visit["automatic"][line][2] for line,t,_ in visit["rows"]
                   if t==last["tick"] and line in visit["automatic"] and
                   visit["automatic"][line][:2]==("SCENE",last["actor"]))
        start=published(last["tick"])
        end=next((published(t) for line,t,_ in visit["rows"]
                  if visit["automatic"].get(line)==("END_SCENE",last["actor"],token)),boundary+1)
        require(first<=start<end<=boundary+1 and all(
                row[1].lower()=="learn_10" and row[2]==token and not any(row[5])
                for row in frames[start-frames[0][0]:end-frames[0][0]]),
                "missing shared ending or controls leaked during playback")
        require(frames[at+1][2]!=token,"ending token persisted on the hub")
        status.update(path="cinematic",scene=token)
    else:
        states=[k[5:] for _,t,k in visit["rows"] if k[1:5]==(83,30,43,0)
                and (not clock or t in clock) and published(t)<=boundary]
        require(states[-3:]==[(7,2),(2,3),(3,6)],"unconfirmed ending or return portal")
        status.update(path="portal")
    status["synthetic"]=bool(summary.get("synthetic"))
    return status


def saved_hub(folder,status):
    """Compare the live departure, committed campaign and surviving inventory."""
    from net.campaign import Campaign
    from net.checkpoints import (ledger_items, read_ledger, registered_awards,
                                 valid_entry, weighted_items)
    from net.progress import Progress
    from qa.checkpoint_live import world_fields
    path=folder/"campaign.json"
    saved=Campaign(path,None,inspect=True)
    tick=status["exit_tick"]
    require(saved.level.lower()=="mapmonde" and (saved.previous or "").lower()=="learn_10",
            "wrong saved hub visit")
    transfer_data=(folder/"checkpoint-state.exit").read_bytes()
    require(valid_entry(transfer_data,saved.level,tick) and
            Progress.for_campaign(path,saved.revision).entry_data(saved.level)==transfer_data,
            "saved hub entry differs from the native departure")
    fields=world_fields(transfer_data)
    def bit(key):
        index,shift=divmod(key-1,32)
        value=fields.get(f"42[{index}]")
        return value and int.from_bytes(value[-1],"little")&(1<<shift)
    require({840,841} <= (registered_awards(transfer_data) or set()) and bit(1133) and
            all(bit(key) for key in range(1396,1401)), "incomplete saved cage, Lum or ending flags")
    ledger=(folder/"collectibles.exit").read_bytes()
    expected={((i,9,19),1) for i in (22,23,24,47)} | {((81,9,13),1)}
    require(ledger_items(ledger,"Learn_10",tick) and weighted_items(ledger)==expected and
            read_ledger(path,saved.campaign_id,"Learn_10")==ledger,
            "missing or changed Learn_10 Lum ledger")
    return dict(revision=saved.revision,cages=[840,841],lums=5,completion=1133)


def synthetic(folder):
    return folder.name.startswith("diagnostic-") or (folder/"DIAGNOSTIC-SYNTHETIC.txt").is_file()


def fresh_checkpoint(upper, record, entry=None):
    """Prove a five-Lum run from the untouched Learn_10 entry, before an upper restore."""
    from abilities.early_route import LEARN_LUM_KEYS, verify_fixed_lums, verify_p2_rescue, verify_second
    from abilities.early_route_resume import cage_fields
    from qa.cage_persistence import visit
    from qa.marker_receipt import verify as marker
    require(not synthetic(upper) and not (entry and synthetic(entry)) and
            not (upper/"cage-start.json").exists(), "Expected a fresh Learn_10 visit")
    revision,_,incoming=visit(upper,entry)
    require(revision==3 and incoming, "Missing first Learn_10 transfer")
    actions=(upper/"checkpoint.log").read_text().splitlines()
    require(actions[:1]==["ENTRY Learn_10 PLAYER"] and
            not any(r.startswith(("RESTORE ","REJECT ","ENTRY ","REVISIT ")) for r in actions[1:]),
            "Ambiguous fresh Learn_10 entry")
    summary=json.loads((upper/"traversal.json").read_bytes())
    require(not summary.get("synthetic") and not summary.get("resume") and
            not summary.get("camera_bypass"), "Not an unassisted entry")
    first=verify_p2_rescue(upper)
    second=verify_second(upper)
    contacts=verify_fixed_lums(upper)
    landing=marker(upper)
    tick,row,state,_=record
    require((upper/"checkpoint.txt").read_bytes()==row and
            (upper/"checkpoint-state.bin").read_bytes()==state and
            landing["level"]=="Learn_10" and landing["mask"]==15 and landing["registered_world"] and
            landing["trigger"]==dict(actor=65,seat=2,after_restore=False) and
            landing["checkpoint"]==contacts["checkpoint"]==tick,
            "Upper save differs from native P2 landing")
    require(first["party"]["before"]==0 and first["party"]["after"]==1 and
            first["party"]["confirmed_until"]==first["tutorial"]["shared_ticks"] and
            second["shared"]==first["party"] and tick<second["second"]["grant"] and
            second["second"]["key"]==841 and second["second"]["count"]==2 and
            first["host"]["grant"]<min(contacts["p2_contacts"].values()) and
            max(contacts["p2_contacts"].values())<=tick and
            set(contacts["saved"])==contacts["p2_contacts"].keys()==LEARN_LUM_KEYS.keys() and
            cage_fields(state)==[1,128], "Incorrect first rescue or incomplete five-Lum save")
    return dict(contacts,first_cage=first["host"]["grant"],entry_revision=revision)


def earned_route(origin,upper,folder,status,summary):
    """Bind the final run to both prior visits and actual P2 contacts."""
    from abilities.early_route_resume import verify
    from qa.cage_restart import inputs
    require(not status["synthetic"] and not any(map(synthetic,(origin,upper,folder))),
            "synthetic input cannot establish an earned hub visit")
    _,record,manifest=inputs(upper,4,False)
    proof=(verify(origin,upper,require_five=True) if (upper/"cage-start.json").exists()
           else fresh_checkpoint(upper,record,origin))
    require(json.loads((folder/"cage-start.json").read_bytes())==manifest and
            proof["checkpoint"]==record[0],"unexpected upper checkpoint source")
    restore="RESTORE "+record[1].decode("ascii").strip()+" WIPE"
    require((folder/"checkpoint.log").read_text().splitlines().count(restore)==1,
            "missing upper checkpoint restore")
    require(summary["arrival"]==status["exit_tick"]+1 and summary["stop"]=="transfer" and
            summary["rescue"]>record[0] and summary["playback"]>summary["rescue"],
            "missing rescue and hub arrival after the earned checkpoint")
    return proof


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("capture",type=Path,nargs="?")
    cli.add_argument("--require-transfer",action="store_true")
    cli.add_argument("--require-save",action="store_true",help="Also verify committed hub entry and five Lum awards")
    cli.add_argument("--earned-from",type=Path,nargs=2,metavar=("ORIGIN","UPPER"),
                     help="Verify the first-cage restart or fresh entry, live awards and upper restore")
    args=cli.parse_args()
    if args.earned_from:
        args.require_save=True
    if args.require_save:
        args.require_transfer=True
    if args.require_transfer and not args.capture:
        cli.error("--require-transfer needs a capture")
    settings=json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    levels=Path(settings["gog"]).parent/"Data/World/Levels"
    verify_navigation(read_level(levels,NAME,KNOWN))
    print("Verified Learn_10 ending selection, dialogue input, signals 98 and 99, and portal destination")
    if args.capture:
        visits=[v for p in sorted(args.capture.glob("*.trace")) for v in parse_trace(p.read_bytes())]
        if args.require_transfer:
            frames=[json.loads(line) for line in (args.capture/"frames.jsonl").read_text().splitlines()]
            summary=json.loads((args.capture/"traversal.json").read_text())
            if synthetic(args.capture):
                summary["synthetic"]=True
            clock=(line for p in args.capture.glob("*.interaction.log")
                   for line in p.read_text().splitlines() if line.startswith("LEVEL "))
            result=transfer(visits,frames,summary,clock)
            if args.require_save:
                result["save"]=saved_hub(args.capture,result)
            if args.earned_from:
                result["earned"]=earned_route(*args.earned_from,args.capture,result,summary)
            print(json.dumps(result))
        else:
            print(json.dumps(route(visits)))
