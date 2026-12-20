"""Read-only PC Learn_10 actor/animation check and x86 playback test.

python -B -m view.learn_children_profiles --pair PATH [--capture DIR]
Only the standalone fixture executable runs. No game or audio device.
"""
import argparse
import collections
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from campaign.check_guide import NAME, KNOWN
from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level, require
from world.lum_inventory import actors, Script
from world.rolling_fixture import extract

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def verify(base):
    d = read_level(base, NAME, KNOWN)
    fix = read_level(base, "Fix.sna")
    _, fp = cage_readers(fix)
    w, p = cage_readers(d)
    roster, labels = actors(d)
    by_id = {a.uid:a for a in roster}
    b = by_id[50]
    require([a.uid for a in roster if a.family == 21] == [50] and
            (b.std,b.name,labels[b.model]) == (0x8cc9,"SUN_3B_Gbx_THX01","SUN_3B_Globox_Cine"),
            "unexpected children actor")
    movie = Script(d,by_id[51])
    require(by_id[51].name=="SUN_THX_3B_Globox" and w(movie.buf+2384)==1092 and
            struct.unpack_from("<22I",d,movie.buf)==(9,20,w(b.std+12),*([0]*19)) and
            struct.unpack_from("<12I",d,movie.buf+120)==(14,40,*range(20113,20123)) and
            w(movie.buf+2364)==20112,"unexpected cast or plans")
    for behavior,rule,bias in ((4,3,0),(8,2,28)):
        at = movie.rule(behavior,rule)-bias*8
        matches(d,at+823*8,(2,11),(11,84),(2,1),(11,96),(12,1301))
        matches(d,at+834*8,(2,11),(11,65),(2,26),(11,0),(11,84))
        matches(d,at+864*8,(2,6),(11,96),(12,1400),(4,6),(11,65),(11,96))
    cues = []
    for plan in range(20112,20123):
        x = fp(0x7514c8+4*(plan-20000))
        events = [int(i) for i in re.findall(rb"/e(\d+):",fix[x:fix.index(0,x)].lower())]
        for i,event in enumerate(events):
            if 1400 < event < 1500:
                require(i and events[i-1]==1301,"other cast slot")
                cues.append((plan,event-1400))
    require(cues==[(20112,6),(20113,3),(20114,3),(20115,4),(20117,1),(20119,5),(20120,6)],
            "unexpected child track")
    obj = p(p(b.std+12)+4)
    child = Script(d,b,obj)
    require(child.fields==[(0,5,0)] and child.size==4 and child.table==0x100b93 and
            w(p(child.model)+4)==2, "child intelligence")
    matches(d,child.rule(1)+14*8,(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1092))
    poll = child.rule(2)
    matches(d,poll,(2,11),(11,0),(3,46),(0,11),(0,0),(1,5),(11,0),(12,0),
            (0,8),(4,6),(0,11),(12,0))
    draw = p(obj)
    family = p(draw+20)
    require(w(draw+148)==w(family+48)==29 and w(p(draw+12)+12)==27 and
            w(draw+12)==w(draw+16) and w(draw)==w(family+16) and w(family+24)==12,
            "display layout")
    states = [p(draw)]
    while w(states[-1]) and len(states)<13:
        states.append(p(states[-1]))
    require(len(states)==12 and len(set(states))==12,"state list")
    clips = []
    for st in states:
        anim = p(st+4)
        frames,rate,count = struct.unpack_from("<HBB",d,anim)
        require(rate==d[st+41]==30 and not any(d[anim+8:anim+20]),"rate or root offset")
        clips.append((w(anim+24)&65535,frames,count,d[anim+26],d[st+40],
                      states.index(p(st+32)) if w(st+32) else -1))
    require([x[0] for x in clips]==[328,329,330,331,332,333,334,329,328,331,328,330] and
            [x[-1] for x in clips[:7]]==[0,9,2,8,-1,-1,-1] and clips[1][4]==31 and
            clips[9][-1]==10 and [bool(w(p(st+4)+20)) for st in states[:7]]==[False]*6+[True],
            "native chain or morph changed")
    for signal,compare,operand,index in ((1,15,18,0),(2,23,26,1),(3,31,34,2),(4,39,42,4),
                                         (5,51,54,5),(6,59,62,6),(7,70,73,0)):
        matches(d,poll+(compare-2)*8,(1,4),(11,0),(12,signal),(0,8),
                (5,1) if signal==4 else (4,72),(24,w(poll+operand*8)))
        require(p(poll+operand*8)==states[index],"action target")
    matches(d,poll+43*8,(4,117),(30,w(poll+44*8)),(4,72),(24,w(poll+26*8)))
    matches(d,poll+63*8,(4,174),(12,17),(12,1))
    require(p(child.rule(1)+27*8)==states[0],"initial action")
    print("Signed PC #51 -> #50 (21/30); plan/signal",cues)
    print("Clips (id/frames/elements/events/repeats/next index):",clips)
    return clips


def trace(folder):
    ops = collections.defaultdict(list)
    path, = folder.glob("*.trace.ai")
    with path.open() as stream:
        for line in stream:
            level,t,uid,rule,name,value = line.split()
            if level=="Learn_10" and uid=="50" and rule=="1":
                ops[int(t)].append((name,int(value)))
    signals = [(t,row.count(("eCond_Equal",0))+1) for t,row in ops.items()
               if ("eCond_Equal",1) in row]
    require(signals==[(5522,3),(5960,3),(6023,4),(6622,1),(7344,5),(7440,6)] and
            [t for t,row in ops.items() if ("eMetaAction_ExecuteAction",-1) in row]==list(range(6023,6149))
            and ("eProc_ChangeAction",-1) in ops[6148], "unexpected host delivery")
    movie,world = set(),{}
    with (folder/"p2.rx").open() as stream:
        for line in stream:
            if line.startswith("MOVIE ") and line.split()[3]=="51":
                movie.add(int(line.split()[1]))
            if line.startswith("WORLD "):
                row = line.split()
                world[int(row[1])] = [x.split(",") for x in row[6:] if x.startswith("50,")]
    require(movie==set(range(5521,8088)) and all(len(world[t])==1 for t in movie),"movie coverage")
    samples = {tuple(world[t][0]) for t in movie}
    require(len(samples)==2 and all(len(s)==9 and s[1:3]==("3bebe_globox_ci","SUN_3B_Globox_C")
            and s[4:6]==("3","0") for s in samples),"unexpected child WORLD")
    print("Host #50",signals,"ExecuteAction 6023..6148; P2",len(movie),"WORLDs with zero mailbox")


def run(pair, work):
    src = pair/"client/Rayman2.exe/src"
    extract(src,work/"native.inc",(
        ("GAM/PlayAnim/PlayAnim.c","PLA_fn_bDoAnimPlayerForCharacter PLA_fn_vComputeNextFrame PLA_fn_bSetNewState"),
        ("oso_entities.h","oso_replicated_family"),
    ))
    for role in ("client","patched"):
        tree = pair/role
        source = tree/"Rayman2.exe/src"
        lines = (tree/"build/build.ninja").read_text().splitlines()
        start, = [i for i,line in enumerate(lines) if "GameEng.c.obj:" in line]
        flags = [x for line in lines[start+1:start+5] if line.strip().startswith(("DEFINES =","INCLUDES ="))
                 for x in line.split(" = ")[1].split()]
        cmd = ["cl","/nologo","/TC","/std:c11","/MD","/W3","/we4013",*flags,"/I",work,"/I",HERE]
        subprocess.run([*cmd,"/Zs",source/"GAM/GameEng.c"],cwd=work,check=True)
        if role=="client":
            subprocess.run([*cmd,"/WX","/UNDEBUG",HERE/"test_learn_children.c","/Fe:children.exe"],
                           cwd=work,check=True)
            subprocess.run([work/"children.exe"],cwd=work,check=True)
    print("MSVC x86 GameEng /Zs both roles:",pair.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pair",type=Path,default=ROOT)
    parser.add_argument("--capture",type=Path)
    args = parser.parse_args()
    pair = args.pair.resolve()
    game = json.loads((pair/"patched/local.json").read_text(encoding="utf-8-sig"))["gog"]
    clips = verify(Path(game).parent/"Data/World/Levels")
    if args.capture:
        trace(args.capture)
    os.environ.update(SDL_AUDIO_DRIVER="dummy",SDL_AUDIODRIVER="dummy")
    with tempfile.TemporaryDirectory(dir=ROOT) as folder:
        work = Path(folder)
        (work/"clips.inc").write_text("".join("{"+",".join(map(str,row))+"},\n" for row in clips))
        run(pair,work)


if __name__=="__main__":
    main()
