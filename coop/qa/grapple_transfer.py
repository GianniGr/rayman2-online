"""Verify an uninterrupted Bast_22 rescue and first natural exit offline.

python -B qa/grapple_transfer.py DIRECTORY

The directory must retain route.json, the original private profile, both
native visits and their shared world recording. The same-map air-shot
diagnostic ends before an exit and cannot by itself prove a map transfer.
"""
import argparse
import json
from pathlib import Path
import sys

if not __package__:
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from net.campaign import Campaign
from net.checkpoints import registered_progress, valid_entry
from net.progress import Progress
from qa.checkpoint_live import lines, require, world_fields
from qa.flag_sync import samples
from qa.grapple_live import BIT, WORD
from qa.grapple_unlock import audit
from qa.progress_events import FLAGS, WORDS, only


def verify_transfer(folder):
    traces=sorted(folder.glob("*.trace"))
    require(len(traces)==2,"Expected two consecutive visits")
    outgoing,incoming=([r.split() for r in lines(path) if r.startswith(("VISIT ","BOUNDARY "))]
                       for path in traces)
    require(len(outgoing)==2 and outgoing[0]==["VISIT","1","Bast_22"] and
            len(outgoing[1])==5 and outgoing[1][2]=="EXIT" and outgoing[1][4]=="0",
            "Expected one natural Bast_22 exit")
    require(len(incoming)==1 and len(incoming[0])==3 and incoming[0][:2]==["VISIT","1"],
            "Expected one destination visit")
    destination=incoming[0][2]
    tick=int(outgoing[1][1])
    require(destination.lower()==outgoing[1][3].lower() and destination.lower()!="bast_22",
            "Wrong destination")
    _,_,award=audit(folder,departure=(traces[0].stem,tick))
    profile=folder/"profile"/"campaign.json"
    require(profile.is_file(),"Missing retained campaign")
    campaign=Campaign(profile,["Bast_22",destination],"Bast_22")
    require((campaign.previous,campaign.level,campaign.revision)==("Bast_22",destination,2),
            "Campaign did not commit this exit")
    raw=Progress.for_campaign(profile,2).entry.read_bytes()
    require(valid_entry(raw,destination,tick) and registered_progress(raw) is True,
            "Missing registered grapple in destination entry")
    fields=world_fields(raw)
    require(set(fields)==set(FLAGS+WORDS),"Incomplete transferred World fields")
    saved=tuple(int.from_bytes(fields[k][-1],"little") for k in FLAGS+WORDS)
    path=only(folder,"*.world.log")
    flags=samples(path,host=True,channel=b"FLAGS")
    cells=samples(path,host=True,channel=b"CELLS")
    # Native exits may omit FLAGS and CELLS on the boundary frame.
    # Comparing all fields on both sides is deliberately stricter than
    # checking the power alone. Other changes need separate attribution.
    for t in (tick-1,tick+1):
        require(t in cells and t in flags and flags[t]+cells[t]==saved,
                f"World transfer differs from host at {t}")
    require(all(t in cells and cells[t][WORD]&(1<<BIT) for t in range(tick+1,tick+31)),
            "Destination lost the power or did not record 30 frames")
    meta=json.loads((folder/"route.json").read_text())
    require([level.lower() for level in meta.get("exit_levels",[])]==[destination.lower()]*4,
            "All four clients must reach the destination")
    for seat in range(1,5):
        guest=samples(folder/f"travel-p{seat}.cells.log",channel=b"CELLS")
        for t in range(award-1,tick+31):
            if t==tick and t not in cells:
                continue
            require(t in cells and guest.get(t)==cells[t],f"P{seat} transfer mismatch at {t}")
    return dict(award=award,exit=tick,destination=destination,fields=len(fields),
                first_destination=tick+1,peers=4)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    print("PASS natural grapple transfer",json.dumps(verify_transfer(parser.parse_args().folder)))
