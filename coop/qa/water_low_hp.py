"""Disposable low-health setup for Water_10. Never part of the production installer.

Run on a freshly refreshed patched tree, build patched, then use
python -B qa/ability_live.py --level Water_10 --handoff 240 --pair-p1 4 --route 230:9:0:9 90:9:0:8 150:9:0:8 800:0:0:0
Verify the capture with python -B qa/water_low_hp.py verify DIRECTORY.
Refresh and rebuild the normal host when finished.
"""
import argparse
from itertools import groupby
import json
import math
from pathlib import Path

if __package__:
    from .water_hazard import check, read_frames, records, ORIGIN, SCHOOL
else:
    from water_hazard import check, read_frames, records, ORIGIN, SCHOOL


ROOT = Path(__file__).resolve().parents[1]
ANCHOR = b"        oso_scale_enemies();"
SETUP = br"""        /* QA_LOW_WATER_HP. Only initial health is synthetic. */
        if (GAM_g_ulEngineTrameNumber == 420 && !oso_seat() &&
            !strcmp(g_stEngineStructure.szLevelName, "Water_10") &&
            (oso_active_roster() == 15u || oso_active_roster() == 7u) &&
            getenv("OSO_DIR") && oso_life_log) {
            int i;
            for (i = 1; i <= (oso_active_roster() == 15u ? 2 : 1); ++i) {
                MS_tdxHandleToStandardGame st = oso_std(oso_player_actor(i));
                if (!st || st->ucHitPoints != 12) continue;
                fn_vStandardGameSetHitPoints(st, i);
                fprintf(oso_life_log, "HP_SETUP 420 %d %u\n", i, (unsigned)st->ucHitPoints);
            }
        }
"""


def instrument(raw):
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    if raw.count(ANCHOR) != 1 or b"QA_LOW_WATER_HP" in raw:
        raise ValueError("Expected one clean enemy scaling hook")
    return raw.replace(ANCHOR, SETUP.replace(b"\n", nl) + ANCHOR)


def install():
    path = ROOT/"patched/Rayman2.exe/src/GAM/GameEng.c"
    if path.resolve() != path or not path.is_file():
        raise ValueError("Expected the existing disposable host source")
    path.write_bytes(instrument(path.read_bytes()))
    print("HP diagnostic installed in", path)


def check_victim(frames, seat, events, deaths, *, end):
    """Verify hit, actor-specific reaction, death notification and safe return."""
    i, bit = seat-1, 1 << (seat-1)
    low = seat in (1, 2)
    hp = seat if low else 12
    expected = ["HIT", "CAMERA", "CLEAR"]
    check([name for tick,name in events] == expected, f"P{seat} incomplete hazard sequence {events}")
    hit, camera, clear = [tick for tick,name in events]
    check(440<hit<=camera<=hit+4 and camera<clear<end, "Invalid native event order")
    surface = ORIGIN[2]-.5
    crossing = next((t for t in range(hit-8, hit+2)
                     if frames[t-1]["xyz"][i][2] >= surface > frames[t]["xyz"][i][2]), None)
    check(crossing and math.dist(frames[crossing]["xyz"][i][:2], ORIGIN[:2])<12,
          f"P{seat} missing actual water entry")
    check(frames[hit-1]["hp"][i] == hp, f"P{seat} wrong initial health")
    check(all(frames[t]["hp"][i] == max(0,hp-2) for t in range(camera+1,clear-1)),
          f"P{seat} wrong post-contact health")
    # The next actor may have already moved this tick. CAMERA marks the
    # actor's actual reaction, up to four ticks after the school reports HIT.
    clips = (int(frames[t]["KEYS"][8+i]) >> 16 for t in range(camera,clear))
    runs = [(clip, len(list(ticks))) for clip,ticks in groupby(clips) if clip]
    check([clip for clip,count in runs] == ([140,142,141,143] if low else [143]) and
          all(count>=25 for _,count in runs) and runs[-1][1]>=95, f"P{seat} incomplete action {runs}")
    check((clear-1,bit) in deaths and not any(frames[t]["dead"] & bit for t in range(420,clear)),
          f"P{seat} wrong death notification")
    back = next((t for t in range(clear,end+1) if not frames[t]["dead"] & bit),None)
    check(back and clear+600<=back<=clear+610 and back+30<=end, f"P{seat} return outside safe window")
    check(all(frames[t]["hp"][i]==0 for t in range(clear,back)), f"P{seat} HP while spectating")
    check(all(not frames[t]["dead"] & bit and frames[t]["hp"][i]>0 and
              math.dist(frames[t]["xyz"][i], frames[t]["xyz"][2])<.5 for t in range(back,back+31)),
          f"P{seat} did not return to dry teammate")
    return dict(hit=hit, clips=runs, death=clear, returned=back)


def verify(folder):
    meta = json.loads((folder/"ability.json").read_text())
    check(meta["level"]=="Water_10" and meta.get("passed") is True and meta["trials"],
          "Incomplete route")
    check(meta.get("pair_p1") in (None, 0, 4), "Unexpected paired player")
    seats = {1,2,4} if meta.get("pair_p1")==4 else {2}
    end = int(meta["trials"][-1]["end"])
    check(1450<=end<=1800, "Need a long recovery window")
    frames = read_frames(folder,419,end,True)
    check(frames[419]["hp"] == [12]*4 and frames[420]["hp"] == [1,2,12,12],
          "Expected the single synthetic initial HP setup")
    actors = [v for v in frames[420]["WORLD"][4:] if v.split(",")[:3]==SCHOOL]
    check(len(actors)==1 and math.dist(tuple(map(float,actors[0].split(",")[6:9])),ORIGIN)<.01,
          "Missing reviewed school")
    life = list(records(folder,"*.life.log"))
    check([r[1:] for r in life if r[0]=="HP_SETUP"] == [["420","1","1"],["420","2","2"]],
          "Unexpected synthetic setup")
    events, deaths = {}, []
    for row in life:
        if row[0]=="SCHOOL":
            events.setdefault(int(row[2]),[]).append((int(row[1]),row[3]))
        elif row[0]=="DEATH":
            deaths.append(tuple(map(int,row[1:])))
    check(set(events)==seats and len(deaths)==len(seats), "Unexpected victims or duplicate deaths")
    results = {seat:check_victim(frames,seat,events[seat],deaths,end=end) for seat in sorted(seats)}
    check(sorted(tuple(map(int,r[1:])) for r in life if r[0]=="LOW_HP") ==
          sorted((results[seat]["death"],seat,seat) for seat in seats & {1,2}),
          "Missing, duplicate or incorrect low-health terminal event")
    for seat in {1,2,3,4}-seats:
        i = seat-1
        check(all(f["hp"][i]==frames[420]["hp"][i] and not f["dead"] & (1<<i) and
                  math.dist(f["xyz"][i],frames[420]["xyz"][i])<.25
                  for t,f in frames.items() if t>=420), f"P{seat} dry survivor affected")
    check(all(f["CELLS"]==frames[419]["CELLS"] for f in frames.values()),
          "Shared progression changed during the fall")
    trace = list(records(folder,"*.trace"))
    check([r for r in trace if r[0]=="VISIT"]==[["VISIT","1","Water_10"]] and
          not any(len(r)<9 or (r[3]=="1" and r[6]=="0" and r[8] in ("44","45"))
                  for r in trace if r[0]=="EDGE" and 420<=int(r[1])<=end),
          "Solo recovery or level restart detected")
    return results


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    sub = cli.add_subparsers(dest="action",required=True)
    sub.add_parser("install")
    sub.add_parser("verify").add_argument("folder",type=Path)
    args = cli.parse_args()
    if args.action=="install":
        install()
    else:
        print("PASS low-health hazard and safe return",verify(args.folder))
