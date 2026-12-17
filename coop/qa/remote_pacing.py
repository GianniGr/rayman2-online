"""Replay a recorded remote seat under scheduled burst arrivals at 60 Hz.

Use an x86 VS shell. --paced supplies actual elapsed render times and passes
the same deadlines to an optional earlier header for paired comparison.
"""
import argparse
import math
from pathlib import Path
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def recording(path, seat):
    rows = {}
    with path.open(encoding="ascii") as source:
        for line in source:
            tag, stamp, *fields = line.split()
            tick = int(stamp)
            rows[tag] = fields
            if tag != "WORLD":
                continue
            i = seat-1
            position = rows["STATE"][4*i:4*i+3] if seat<=2 else rows["EXTRA"][1+5*(i-2):4+5*(i-2)]
            keys = list(map(int,rows.get("KEYS",[])))+[0]*12
            riders = 0
            for entry in rows.get("PLATFORM",[])[1:]:
                if ",R" in entry:
                    riders |= int(entry.rsplit(",R",1)[1])
            blocked = (int(rows.get("LIFE",[0])[0]) & (1<<i) or riders & (1<<i) or
                       int(rows.get("SCENE",[0])[0]) or int(rows.get("EGATE",[0])[0]) or
                       keys[8+i] == (105<<16)+1 or not int(rows.get("OWNERS",[1]*4)[i]) or
                       (seat>2 and not int(rows["EXTRA"][0]) & (1<<i)))
            yield tick, tuple(map(float,position)), keys[4+i], int(not blocked)
            rows.clear()


def schedule(frames, batches):
    at = start = cycle = 0
    while start < len(frames):
        size = min(batches[cycle%len(batches)],len(frames)-start)
        # A burst is delivered at the end of its interval. The first
        # packet gets its own frame so the cursor starts on a real pose.
        if not start:
            size = 1
        else:
            for _ in range(size-1):
                at += 1000
                yield at,[]
        at += 1000
        yield at,frames[start:start+size]
        start += size
        cycle += 1
    for _ in range(10):
        at += 1000
        yield at,[]


def run(exe, plan, frames, paced=False):
    states = {n:(p,y,v) for n,p,y,v in frames}
    by_tick, errors, angles = [], [], []
    elapsed, start = [],time.perf_counter()
    previous = None
    stalls = 0
    with subprocess.Popen([str(exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) as child:
        try:
            for nominal, rows in plan:
                now = nominal
                if paced:
                    time.sleep(max(0,start+nominal/60000-time.perf_counter()))
                    now = round((time.perf_counter()-start)*60000)
                elapsed.append((now,rows))
                child.stdin.write(f"{now} {len(rows)}\n")
                for n,p,y,v in rows:
                    child.stdin.write(f"{n} {p[0]} {p[1]} {p[2]} {y} {v}\n")
                child.stdin.flush()
                fields = child.stdout.readline().split()
                n,lag,a,b = map(int,fields[:4])
                pos = tuple(map(float,fields[4:7]))
                facing = int(fields[7])
                target,yaw,eligible = states[n]
                if not 0<=lag<=8000 or math.dist(pos,target)>4.0002 or abs(pos[2]-target[2])>.4502:
                    raise ValueError(f"Unbounded placement at {n}")
                if lag:
                    if not eligible or not a<b<=n or b-a>4:
                        raise ValueError(f"Discontinuity at {n}")
                    weight = ((n-a)*1000-lag)/((b-a)*1000)
                    expected = [x+(y-x)*weight for x,y in zip(states[a][0],states[b][0])]
                    tolerance = max(.0001,max(map(abs,expected))*2e-7)
                    if not 0<=weight<=1 or math.dist(pos,expected)>tolerance:
                        raise ValueError(f"Left recorded path at {n}")
                elif math.dist(pos,target)>.0005 or facing!=yaw:
                    raise ValueError(f"Incorrect snap at {n}")
                if eligible:
                    errors.append(math.dist(pos,target))
                    if yaw and facing:
                        angles.append(abs((yaw-facing+32768)%65536-32768)*360/65536)
                    if previous:
                        if n*1000-lag < previous[0]:
                            raise ValueError("Cursor reversed")
                        if math.dist(pos,previous[1])<.0001 and math.dist(pos,target)>.001:
                            stalls += 1
                    previous = (n*1000-lag,pos)
                else:
                    previous = None
                by_tick.append(lag)
        finally:
            child.stdin.close()
        if child.wait(timeout=5):
            raise RuntimeError("Native replay failed")
    if not errors or by_tick[-1]:
        raise ValueError("No visible frames or unresolved tail")
    return elapsed,dict(renders=len(by_tick),visible=len(errors),moving_holds=stalls,
                        mean_deviation=round(sum(errors)/len(errors),5),max_deviation=round(max(errors),5),
                        peak_yaw_error=round(max(angles,default=0),2),over_30_deg=sum(x>30 for x in angles))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture",type=Path)
    parser.add_argument("--seat",type=int,choices=(1,2,3,4),default=2)
    parser.add_argument("--start",type=int,default=1)
    parser.add_argument("--ticks",type=int,default=360)
    parser.add_argument("--batches",default="1,3,6,2,1,7,4,8")
    parser.add_argument("--baseline",type=Path,help="Directory containing earlier oso_remote.h")
    parser.add_argument("--paced",action="store_true")
    args = parser.parse_args()
    batches = list(map(int,args.batches.split(",")))
    if not batches or min(batches)<1 or max(batches)>60:
        parser.error("Use batch sizes 1 through 60")
    frames = [row for row in recording(args.capture,args.seat) if row[0]>=args.start][:args.ticks]
    with tempfile.TemporaryDirectory(prefix="remote-pacing-") as work:
        plan = list(schedule(frames,batches))
        for label,folder in (("current",ROOT/"view"),("earlier",args.baseline)):
            if folder is None:
                continue
            exe = Path(work)/(label+".exe")
            subprocess.run(["cl","/nologo","/std:c11","/W4","/WX","/D_CRT_SECURE_NO_WARNINGS",
                            "/I"+str(folder.resolve()),str(ROOT/"view/remote_replay.c"),"/Fe"+str(exe)],
                           cwd=work,check=True)
            plan, metrics = run(exe,plan,frames,args.paced and label=="current")
            if label=="current" and metrics["over_30_deg"]:
                raise ValueError("Remote facing exceeded the 30-degree budget")
            print(label,metrics,flush=True)


if __name__=="__main__":
    main()
