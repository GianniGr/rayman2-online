"""Offline x86 checks with installed PC data; no game, relay socket or saves."""
import os
from pathlib import Path
import runpy
import struct
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
KIT = HERE.parent
BASE = Path(os.environ.get("OSO_TEST_BASE", KIT)).resolve()
sys.path.insert(0, str(BASE))
import net
net.__path__ = [str(KIT/"net"), *net.__path__]
from net import protocol, server
from campaign.learn_movie_fixture import DIGEST
from campaign.teensie_escort_profiles import IMAGES
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes
from world.lum_inventory import actors, Script


def pc():
    rows = []
    root = levels()
    for level, (digest, _, std, *_) in {"Learn_10": (DIGEST, None, 0xdef5), **IMAGES}.items():
        name = f"{level}/{level}.sna"
        data = read_level(root, name, {name: digest})
        w, p = cage_readers(data)
        roster, labels = actors(data)
        a = next(a for a in roster if a.std == std)
        script = Script(data, a)
        cine = level == "Learn_10"
        model = "SDZ_Pitizetre_Cine" if cine else "ARG_Ptizetre"
        family = "ptizetre_cine" if cine else "ptizetre"
        require(labels[a.model] == model and data[std+40] == cine, level)
        d = p(p(p(std+12)+4))
        require(w(d) == w(p(d+20)+16) and w(d+12) == w(d+16), "state/table origin")
        link, clips, animations = d, {}, {}
        while w(link):
            ref, link = w(link), p(link)
            anim = p(link+4)
            require(ref not in clips and not w(anim+20), "state cycle or morph")
            clip = w(anim+24) & 65535
            require(animations.setdefault(clip,anim)==anim, "duplicate clip has different storage")
            frames, rate, size = struct.unpack_from("<HBB", data, anim)
            clips[ref] = (clip, frames, rate, size)
            for f in (1, frames, frames+1):
                row = f"{a.uid},{family},{model[:15]},14,0,0,1,2,3,{clip*65536+f}"
                ok = protocol.valid_world([b"3",b"3",b"1",b"0",row.encode()])
                require(ok == (f<=frames), row)
        require(len(clips)==(21 if cine else 20) and len(animations)==(20 if cine else 15), level)
        rows.append((level, a.uid, a.family, a.model, data[std+40], w(d+128)>>16, w(d+148),
                     w(p(d+12)+12), len(clips)))
        rows.extend(clips.values())
        if cine:
            for uid in (57,67,68,69):
                s = Script(data, next(b for b in roster if b.uid == uid))
                require(w(s.buf+8) == w(std+12), f"#{uid} cast")
            nodes(data, script.rule(1), (0,0),(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,841),(0,8))
            nodes(data, script.rule(1)+30*8, (4,312),(12,1),(12,1),(4,174),(12,14),(12,1))
            r = script.rule(2)
            nodes(data, r, (2,11),(11,0),(3,46),(0,11),(0,0),(1,5),(11,0),
                  (12,0),(0,8),(4,6),(0,11),(12,0))
            nodes(data, r+22*8, (4,174),(12,14),(12,0),(4,312),(12,1),(12,0))
            actions = {}
            for i in range(298):
                off = r+8*i
                if data[off+7] == 12 and data[off-1] == 11 and w(off-8) == 0:
                    cue = w(off)
                if data[off+7] == 24:
                    actions[cue] = clips[w(off)][0]
            require(actions == {1:409,2:410,4:411,6:412,8:413,9:414,10:415,11:408,
                                21:424,12:416,13:417,15:425,35:426,16:418,17:419,18:420,
                                19:421,24:426,25:422,27:423,98:407}, "cue -> clip")
        else:
            first = next(iter(clips.values()))[0]
            nodes(data, script.rule(9)+54*8, (4,174),(12,1),(12,0),(4,72))
            require(w(script.rule(9)+43*8) == 0x1aa0cc and
                    clips[w(script.rule(9)+58*8)] == (first+6,100,30,12), level+" I9 dance")
    print("PASS signed PC council: #57/#67/#68/#69 -> #56, 21 cue sites; ten I9 dances")
    return "".join(" ".join(map(str,row))+"\n" for row in rows)


def relay():
    pose = str((413 << 16)+359).encode()
    row = b"56,ptizetre_cine,SDZ_Pitizetre_C,110,0,0,1,2,3,"
    packet = b"WORLD 10 3 3 2 0 "+row+pose+b" 17,x,y,6,0,0,1,2,3,7\n"
    require(protocol.frame_key(packet) == (b"WORLD",10), "wire")
    for bad in (b"256",b"65535",b"65537",b"027066727",b"99999999",b"27066368",b"-7"):
        require(not protocol.frame_key(packet.replace(pose,bad)), bad)
    for src, dst in ((b"56,",b"55,"),(b"110,",b"111,"),(b"_cine",b"_bad"),(b"SDZ",b"ABC")):
        require(not protocol.frame_key(packet.replace(src,dst)), src)
    for subscribe in (b"",b"DETAILS\n",b"CAST1\n",b"CAST1\nDETAILS\n"):
        out = []
        p = server.Peer({},None)
        p.link = SimpleNamespace(is_closing=lambda:False)
        p.lease = object()
        p.last = p.window = time.monotonic()
        p.received = 0
        p.write = out.append
        p.data_received(subscribe+b"WREF\n")
        for t in (10,11,12):
            p.state_tick = t
            current = packet.replace(b"WORLD 10", b"WORLD %d"%t)
            p.send(b"WORLD", t, current.replace(pose,b"65536") if t==12 else current)
        details = b"DETAILS" in subscribe
        cast = details and b"CAST1" in subscribe
        require((pose in out[0]) == cast and out[0].endswith(b",7\n") == details, "subscription")
        require(out[1].startswith(b"WREF") == details, "reference base")
        require((row+b"65536" in out[2]) == cast, "changed pose must survive WREF")
    print("PASS relay capabilities, WREF, malformed rows and compatibility")


def archived(root):
    """Old captures demonstrate the lost signals; they contain no clip samples."""
    for folder, target, suffix in (
            ("upper-scene-bam5o4pv",57,[15,35,16,17,18,19]),
            ("upper-scene-qbbcxu56",67,[25,27,98]),
            ("teensie-earned-5djt6sqy",46,[])):
        visit = root/folder
        prefix = b"46,ptizetre,ARG_Ptizetre," if target==46 else b"56,ptizetre_cine,SDZ_Pitizetre_C,"
        seen, tested, cues = 0, 0, []
        with next(visit.glob("*.world.log")).open("rb") as stream:
            for record in stream:
                if not record.startswith(b"WORLD ") or prefix not in record:
                    continue
                row = next(r for r in record.split()[6:] if r.startswith(prefix))
                require(row.count(b",")==8, "Unexpected legacy pose")
                seen += 1
                # Inject a valid synthetic pose in memory and prove byte-for-byte
                # restoration of the archived packet for DETAILS subscribers.
                if int(row.split(b",")[3]) & 23 == 6:
                    clip = 373 if target==46 else 413
                    sample = (clip << 16) + (seen % 100) + 1
                    wire = record.replace(b" "+row, b" "+row+b","+str(sample).encode(), 1)
                    require(protocol.frame_key(wire) and server.legacy_world(wire,True)==record,
                            "legacy round trip")
                    tested += 1
                signal = int(row.split(b",")[5])
                if target!=46 and signal:
                    cues.append(signal)
        if target==46:
            trace = "".join(p.read_text() for p in visit.glob("*.trace.ai"))
            require("Learn_60 11015 46 1 TEENSIE_LOCK 2" in trace and
                    "Learn_60 11224 46 1 TEENSIE_RELEASE 2" in trace, "P2 dance")
        else:
            trace = "".join(p.read_text() for p in visit.glob("*.trace"))
            require(f" SCENE {target} " in trace and
                    cues==[1,2,4,6,8,9,10,11,50,51,52,21,12,13]+suffix, "council cue order")
        require(tested>5000, folder)
        print("PASS",folder,seen,"archived rows;",tested,"synthetic pose round trips;",
              f"{len(cues)} one-step cues" if cues else "P2 dance")


def section(source, start, end):
    a = source.index(start)
    return source[a:source.index(end,a)]+"\n"


def compiler():
    setup = Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat"
    env = subprocess.check_output(f'call "{setup}" >nul && set',shell=True,text=True,errors="replace")
    for line in env.splitlines():
        if "=" in line and not line.startswith("="):
            key, value = line.split("=", 1)
            os.environ[key] = value
    os.environ.update(SDL_AUDIO_DRIVER="dummy", SDL_AUDIODRIVER="dummy")


def fixture(work, samples):
    src = (HERE/"oso_entities.h").read_text()
    platform = (BASE/"world/oso_platform.h").read_text()
    helpers = section(src,"#define OSO_ENTITY_CAP","#ifdef RAYMAN2_REGRESS")
    helpers += section(src,"static MS_tdxHandleToStandardGame oso_std(","static void oso_type_label(")
    helpers += section(src,"static int oso_coord(","static int oso_shell_proxy_guard(")
    formatter = section(src,"            len = snprintf(item, sizeof(item), \" %ld,%s,%s,",
                        "            if (len <= 0 || len >= (int)sizeof(item)")
    parser = section(platform,"static int oso_read_int(","/* Parse a complete companion")
    parser += section(src,"static int oso_read_label(","static void oso_set_hero_hp(")
    parser += section(src,"static int oso_decode_world(","static void oso_stage_learn_switch(")
    (work/"cast_helpers.inc").write_text(helpers)
    (work/"cast_formatter.inc").write_text(formatter)
    (work/"cast_parser.inc").write_text(parser)
    subprocess.run(["cl","/nologo","/std:c11","/W3","/WX","/D_CRT_SECURE_NO_WARNINGS",
                    "/DRAYMAN2_REGRESS","/DRAYMAN2_STANDALONE","/DNO_STRICT","/Dinline=__inline",
                    "/I",work,"/I",BASE/"world","/I",BASE/"net","/I",BASE/"client/Rayman2.exe/include",
                    HERE/"test_teensie_animation.c","/Fe:cast.exe"],cwd=work,check=True)
    subprocess.run([work/"cast.exe"],input=samples.encode(),cwd=work,check=True)


def compile_units(work):
    hook = runpy.run_path(str(HERE/"install.py"))["hook_teensie_animation"]
    for tree in ("patched","client"):
        src = BASE/tree/"Rayman2.exe/src"
        ninja = (BASE/tree/"build/build.ninja").read_text()
        for unit in ("GAM/GameEng.c","oso_net.c"):
            rule = ninja.split(unit.split("/")[-1]+".obj: ",1)[1].splitlines()
            options = [opt for line in rule[:7] if line.strip().startswith(("DEFINES =", "INCLUDES ="))
                       for opt in line.split(" = ")[1].split()]
            target = src/unit
            if unit == "GAM/GameEng.c":
                body = target.read_bytes()
                require(hook(body)==body and body.count(b"oso_learn_children_apply(")==1, "cast hooks")
            subprocess.run(["cl","/nologo","/c","/O2","/Gy","/MD","/DNDEBUG","/we4013",*options,
                            target],cwd=work,check=True)
        print("PASS MSVC x86",tree,"GameEng.c and oso_net.c")


if __name__=="__main__":
    compiler()
    relay()
    samples = pc()
    if len(sys.argv)>1:
        archived(Path(sys.argv[1]))
    with tempfile.TemporaryDirectory(dir=KIT) as tmp:
        fixture(Path(tmp),samples)
        compile_units(Path(tmp))
