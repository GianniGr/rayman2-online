"""Verify a four-peer Learn_10 run resumed from an earned first cage.

python -B -m abilities.early_route_resume SOURCE REPLAY --require-five --require-repeat

Both parameters are existing evidence directories. No save files are
created or changed. Native reaction ticks restart when the level reloads.
The host's paired LEVEL clocks give the mapping to the four network peers.
"""
import argparse
import json
from pathlib import Path

from abilities.early_route import LEARN_LUM_KEYS, Pilot, fixed_lum_contacts, read_receipts, reward_receipt
from net.checkpoints import registered_awards, weighted_items
from qa.cage_persistence import visit
from qa.cage_restart import inputs, native_receipt
from qa.checkpoint_live import require, world_fields
from qa.first_cage import verify_capture
from qa.flag_sync import samples


def level_clocks(rows, start, end):
    """Translate only ticks explicitly paired by the host for this level."""
    clocks={}
    for row in rows:
        if not row.startswith("LEVEL "):
            continue
        _,wire,native,level=row.split()
        wire,native=int(wire),int(native)
        if start<=wire<=end:
            require(level=="Learn_10" and native not in clocks and wire==start+len(clocks),
                    "Unexpected level clock")
            clocks[native]=wire
    require(len(clocks)==end-start+1 and len({t-n for n,t in clocks.items()})==1,
            "Incomplete clock mapping")
    return clocks


def align(clocks, events):
    result=[]
    for event in events:
        if event.startswith(("YELLOW ","CONTACT ")):
            fields=event.split()
            require(int(fields[2]) in clocks,"No shared frame for native contact")
            fields[2]=str(clocks[int(fields[2])])
            event=" ".join(fields)
        result.append(event)
    return result


def cage_fields(state):
    fields=world_fields(state)
    return [int.from_bytes(fields[k][-1],"little") for k in (46,"42[26]")]


def first_cage(source):
    """Validate the selected generation before staging anything for the game."""
    require(not source.name.startswith("diagnostic-") and not (source/"DIAGNOSTIC-SYNTHETIC.txt").exists(),
            "Expected an earned first cage")
    _,initial,manifest=inputs(source,4,False)
    grant=verify_capture(source)
    with (source/"rewards.jsonl").open(encoding="ascii") as rows:
        shared=reward_receipt(rows)
    require(manifest["revision"]==3 and initial[1].startswith(b"CP2 Learn_10 ") and
            grant["seat"]==2 and grant["grant"]==shared["grant"]<=initial[0]<=shared["confirmed_until"] and
            grant["count"]==shared["after"]==1 and cage_fields(initial[2])==[1,128] and
            registered_awards(initial[2])=={840} and not weighted_items(initial[2]),
            "Expected an earned first cage before any yellow Lums")
    return initial,manifest


def cage_contacts(rows,clocks,rewards,require_repeat):
    """Pair the native reactions with the actual four-peer counter and key edges."""
    reactions={}
    repeat=second=None
    for line in rows:
        if not line.startswith(("CAGE_RULE ","CAGE_REPEAT ","CAGE_GRANT ")):
            continue
        kind,level,native,actor,*data=line.split()
        tick=clocks.get(int(native))
        require(level=="Learn_10" and actor in ("78","64"),"Unexpected cage identity")
        if kind=="CAGE_RULE":
            # Setup before the CP2 restore has no matching wire tick.
            if tick is not None and data[1]=="4" and data[0] in ("2","5"):
                require(actor not in reactions and data[2]=="2","Repeated or non-P2 rescue")
                reactions[actor]=tick
        elif kind=="CAGE_REPEAT":
            require(tick is not None and repeat is None and actor=="78" and data==["840","1"],
                    "Unexpected duplicate rollback")
            repeat=tick
        else:
            require(tick is not None and second is None and actor=="64" and
                    data==["841","128","384","1","2"],"Unexpected new cage grant")
            second=tick
    require(reactions.get("78")==repeat and reactions.get("64")==second,
            "Unmatched native cage reaction")
    require(not require_repeat or (repeat and second and repeat<second),
            "Missing actual repeat followed by second rescue")
    require(not repeat or min(rewards)<repeat<(second or max(rewards)),"Invalid repeat boundary")
    require(not second or min(rewards)<second<=max(rewards)-30,"Insufficient second grant readback")
    for tick,value in rewards.items():
        expected=[2,384] if second and tick>=second else [1,128]
        require(value==expected,f"Incorrect cage count or key word at {tick}")
    return repeat,second


def replay(folder,summary,rewards,lums):
    """Replay only the new, versioned restart pilot against the captured inputs."""
    pilot=Pilot(learn_entry=True,dialogue=True,revision=summary["revision"],p2_rescue=True,
                second_cage=True,restored=True)
    last=summary["resume"]
    with (folder/"frames.jsonl").open(encoding="ascii") as frames:
        for tick,level,scene,xyz,held,sent in map(json.loads,frames):
            require(tick==last+1 and level=="learn_10" and len(xyz)==len(held)==len(sent)==4 and
                    tick in rewards and not (held[0] or held[2] or held[3]),"Invalid restart timeline")
            require(list(pilot.controls(level,scene,xyz,reward=rewards[tick],lum=lums[tick]))==sent,
                    f"Altered restored pilot at {tick}")
            last=tick
    require(last==summary["shared_ticks"],"Truncated restored frames")


def verify(source,folder,require_five=False,require_repeat=False):
    initial,manifest=first_cage(source)
    _,saved,_=inputs(folder,4,False)
    visit(folder,source)
    require(json.loads((folder/"cage-start.json").read_bytes())==manifest,"Wrong source files")
    restore="RESTORE "+initial[1].decode("ascii").strip()+" WIPE"
    actions=(folder/"checkpoint.log").read_text().splitlines()
    require(actions[:2]==["OPENING Learn_10 RELEASE",restore] and
            not any(row.startswith(("RESTORE ","REJECT ","ENTRY ")) for row in actions[2:]),
            "Missing or ambiguous CP2 restart")
    summary=json.loads((folder/"traversal.json").read_text())
    start,end=initial[0]+1,summary["shared_ticks"]
    require(summary["resume"]==initial[0] and summary["p2_rescue"] and
            not summary["follow"] and not summary["camera_bypass"],"Unexpected pilot")
    observed=read_receipts(folder/"lum.jsonl")
    rewards=read_receipts(folder/"rewards.jsonl")
    require(start<=end and list(observed)==list(rewards)==list(range(start,end+1)) and
            observed[start][:2]==[255,0],"Missing peer data or pre-owned Lum")
    if summary["revision"]>=20:
        native_receipt(initial[2],(folder/"checkpoint-state.log").read_text().splitlines())
        replay(folder,summary,rewards,observed)
    world,=folder.glob("*.world.log")
    flags=samples(world,host=True,channel=b"FLAGS")
    cells=samples(world,host=True,channel=b"CELLS")
    require(all(t in flags and t in cells and value==[flags[t][2],cells[t][43],cells[t][36]]
                and rewards[t]==[flags[t][3],cells[t][26]]
                for t,value in observed.items()),"Host and peer Lum or cage receipts differ")
    interaction,=folder.glob("*.interaction.log")
    credit,=folder.glob("*.credit.log")
    rows=interaction.read_text().splitlines()
    clocks=level_clocks(rows,start,end)
    repeat,second=cage_contacts(rows,clocks,rewards,require_repeat)
    hits=fixed_lum_contacts(align(clocks,credit.read_text().splitlines()),observed)
    tick,_,state,_=saved
    fields=world_fields(state)
    word=int.from_bytes(fields["42[43]"][-1],"little")
    ordinal=int.from_bytes(fields[45][-1],"little")
    earned={a for a,t in hits.items() if t<=tick}
    require(initial[0]<=tick<=end and cage_fields(state)==rewards.get(tick,[1,128]) and
            word==sum(1<<((LEARN_LUM_KEYS[a]-1)%32) for a in earned) and
            ordinal==(len(earned)-1)%256 and
            weighted_items(state)=={((a,9,13 if a==81 else 19),1) for a in earned},
            "Saved Lum keys, ordinal or weights differ")
    require(not require_five or earned==LEARN_LUM_KEYS.keys(),"Missing saved yellow Lums")
    return dict(resume=initial[0],repeat=repeat,second=second,p2_contacts=hits,
                checkpoint=tick,saved=sorted(earned),saved_cages=cage_fields(state),
                final_cages=rewards[end],shared_ticks=end-start+1)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--require-five",action="store_true")
    cli.add_argument("--require-repeat",action="store_true",
                     help="Require a native cage 78 rollback and then the genuine cage 64 grant")
    args=cli.parse_args()
    print(verify(args.source,args.folder,args.require_five,args.require_repeat))
