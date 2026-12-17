"""Leave P1 during the native Cask_30 take, then drive P2 through a throw.

python -B -m world.sparse_carry --live
python -B -m world.sparse_carry --offline DIRECTORY
"""
import argparse
import asyncio
import json
import os
from pathlib import Path
import tempfile
from unittest.mock import patch

from qa.puzzle_capture import capture, evidence
from qa.switch_live import rows
from .barrel_route import ROUTE_TARGETS, drive, verify_route
from .profiles import require
from .puzzle_replay import actors

LEVEL = "Cask_30"
IDENTITY = ROUTE_TARGETS[LEVEL].split(":")


def verify_retake(logs,host,calls,edges,first_reset,route):
    """Verify the same P2 can pick up the returned barrel a second time."""
    release=route["release"]
    reset=next((t for t,*edge in edges if t>release and edge==[0,2,7]),None)
    ready=next((t for t,*edge in edges if reset and t>reset and edge==[0,5,6]),None)
    take=next((t for t,*edge in edges if ready and t>ready and edge==[0,6,4]),None)
    require(take and (reset,1,1,5) in edges and (take,1,6,2) in edges and take+29<=len(host),
            "Missing native post-throw reset and second pickup")
    contacts=[t for t,node,value in calls if ready<=t<take and take-t<=60 and
              (node,value)==("eCond_CollidePersoZDENoWithPersoZDENo","1")]
    copies=[t for t,node,_ in calls if release<=t<take+30 and node=="eProc_SetPersoAtModulePosition"]
    require(contacts and copies==list(range(take,take+30)), "Missing new contact or module calls")
    require(all(host[t].get(23)==(6,128 if t<take else 32) for t in range(reset,take+30)),
            "Stale owner or incomplete second pickup")
    expected=[["RESET",LEVEL,str(first_reset),"23","4"],
              ["RETAKE",LEVEL,str(route["take"]),"23","2"],
              ["RESET",LEVEL,str(reset),"23","2"],
              ["RETAKE",LEVEL,str(take),"23","2"]]
    require(list(rows(logs/"dispenser.log"))==expected,"Unexpected host dispenser decisions")
    return dict(reset=reset,ready=ready,contact=contacts[-1],take=take,held_checked=30)


def verify(logs, *, require_resets=False):
    scenario="sparse-dispenser" if require_resets or (logs/"dispenser.log").exists() else "sparse-carry"
    source = evidence(logs, scenario)
    host, leases = actors(logs, LEVEL)
    event, = rows(logs/"host.puzzle")
    require(len(event)==7 and event[:2]==["PUZZLE",LEVEL] and
            event[3:6]==["23","ABANDON","1"] and not int(event[6]) & 7,
            "Expected one confirmed return from the P1 template")
    drop = int(event[2])
    interaction, = logs.glob("*.interaction.log")
    stamps = [(int(r[1]),int(r[2]),r[3]) for r in rows(interaction) if r[0]=="LEVEL"]
    require(stamps==[(t,t,LEVEL) for t in range(1,len(host)+1)], "Missing native host clocks")
    trace, = logs.glob("*.trace.ai")
    calls = [(int(r[1]),r[4],r[5]) for r in rows(trace) if r[0]==LEVEL and r[2:4]==["23","1"]]
    touches = [t for t,node,value in calls if t<drop and
               (node,value)==("eCond_CollidePersoZDENoWithPersoZDENo","1")]
    copies = [t for t,node,_ in calls if t<=drop and node=="eProc_SetPersoAtModulePosition"]
    require(touches and copies==[drop], "Expected the first module copy after a native contact")
    departure = next((t for t in sorted(leases) if not leases[t][0]), None)
    require(departure and touches[-1]<departure<=drop and drop-touches[-1]<=60,
            "P1 did not leave between contact and attachment")
    first, second = leases[1][:2]
    require(first and second and first!=second and all(leases[t]==(first if t<departure else 0,second,0,0)
            for t in range(1,len(host)+1)), "Unexpected seat assignment or lease change")
    require(all((host[t].get(23,(0,0))[1] >> 4) in (0,2,8)
                for t in range(departure,len(host)+1)), "Absent player gained the barrel")
    require(all(host[t].get(23)==(6,0) for t in range(touches[-1],drop)),
            "Premature carry or release")
    edges = [(int(r[1]), *map(int,r[6:])) for r in rows(trace.with_suffix(""))
             if r[0]=="EDGE" and r[2:6]==[LEVEL,"23","15","20"]]
    reset = next((t for t,*edge in edges if t>drop and edge==[0,4,7]), None)
    ready = next((t for t,*edge in edges if reset and t>reset and edge==[0,5,6]), None)
    require(ready and (drop,0,6,4) in edges and (drop,1,6,2) in edges and (reset,1,2,5) in edges and
            all(host[t].get(23)==(0 if t<reset else 6,128) for t in range(drop,ready+1)),
            "Missing native storage, dispenser reset or release")
    route = verify_route(logs, LEVEL, IDENTITY, allow_clean=True, abandoned=True)
    require(ready<=route["contact"] and all(host[t].get(23)==(6,128)
            for t in range(ready,route["take"])), "Unconfirmed handoff to P2")
    result=dict(source=source,contact=touches[-1],departure=departure,abandoned=drop,
                reset=reset,ready=ready,p2=route)
    if scenario=="sparse-dispenser":
        result["retake"]=verify_retake(logs,host,calls,edges,reset,route)
    return result


def run():
    root = Path(__file__).resolve().parents[1]/"buildlogs"/"evidence"
    root.mkdir(parents=True,exist_ok=True)
    logs = Path(tempfile.mkdtemp(prefix="sparse-carry-",dir=root))
    print("Evidence",logs,flush=True)
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_","R2_REGRESS_"))}
    env.update(OSO_AI_WATCH="23",OSO_PUZZLE_LOG=str(logs/"host.puzzle"),
               OSO_BARREL_RESET_LOG=str(logs/"dispenser.log"))
    with tempfile.TemporaryDirectory(prefix="sparse-carry-") as work, capture(logs,"sparse-dispenser"):
        with patch.dict(os.environ,env,clear=True):
            route = drive(Path(work),logs,LEVEL,IDENTITY,leave_primary=215)
            asyncio.run(asyncio.wait_for(route,110))
    return logs


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--live",action="store_true")
    mode.add_argument("--offline",type=Path)
    args = cli.parse_args()
    print(json.dumps(verify(run() if args.live else args.offline,require_resets=args.live),indent=2))
