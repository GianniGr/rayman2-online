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
    parser += '#define OSO_ACTOR_POSE_H\n#define OSO_POSE_CAP 20\nenum { OSO_AP_PROXY, OSO_AP_PLATFORM, OSO_AP_PANEL };\ntypedef struct {\n    unsigned short slot,id,frames,rate,elements,events;\n} OsoPoseClip;\ntypedef struct {\n    const char *level,*family,*model;\n    int uid,fid,mid,kind,platform;\n    unsigned states,initial,channels,capacity,objects,count;\n    const OsoPoseClip *clips;\n} OsoPoseSite;\nstatic const OsoPoseClip oso_pc_clips_1[]={\n    {0,386,1,25,2,0},\n    {1,387,40,25,2,0},\n};\nstatic const OsoPoseClip oso_pc_clips_5[]={\n    {0,397,1,25,2,0},\n    {1,398,22,30,2,1},\n    {2,399,2,30,2,0},\n    {3,400,2,30,2,0},\n    {4,401,8,30,2,1},\n};\nstatic const OsoPoseClip oso_pc_clips_6[]={\n    {0,322,22,30,16,1},\n    {4,323,12,30,16,1},\n    {7,328,24,30,16,0},\n    {8,326,8,30,16,1},\n    {9,329,23,30,16,2},\n    {10,330,2,30,16,0},\n    {11,331,8,30,16,0},\n    {12,332,11,30,16,0},\n    {13,333,8,30,16,1},\n    {15,335,13,30,16,0},\n    {16,336,22,30,16,2},\n    {17,337,22,30,16,1},\n    {18,338,22,30,16,2},\n    {19,339,22,30,16,1},\n    {20,340,22,30,16,1},\n    {22,341,22,30,16,1},\n    {27,346,1,30,1,0},\n    {31,350,17,30,16,2},\n    {42,359,10,30,16,0},\n    {43,360,4,30,16,1},\n    {44,361,11,30,16,0},\n    {45,362,28,30,16,2},\n    {46,363,33,30,16,1},\n    {47,364,1,30,1,0},\n    {56,373,2,30,16,0},\n    {72,324,18,30,16,3},\n};\nstatic const OsoPoseClip oso_pc_clips_8[]={\n    {3,391,1,60,2,0},\n    {4,392,13,60,3,0},\n    {6,393,1,60,2,0},\n    {7,394,1,60,3,0},\n    {10,390,3,60,3,0},\n    {11,395,7,60,3,0},\n    {12,396,8,30,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_9[]={\n    {0,303,1,30,1,0},\n    {1,304,23,30,1,1},\n};\nstatic const OsoPoseClip oso_pc_clips_10[]={\n    {0,301,22,30,16,1},\n    {4,302,12,30,16,1},\n    {7,307,24,30,16,0},\n    {8,305,8,30,16,1},\n    {9,308,23,30,16,2},\n    {16,315,22,30,16,2},\n    {17,316,22,30,16,1},\n    {18,317,22,30,16,2},\n    {19,318,22,30,16,1},\n    {20,319,22,30,16,1},\n    {22,320,22,30,16,1},\n    {42,338,10,30,16,0},\n    {43,339,4,30,16,1},\n    {44,340,11,30,16,0},\n    {45,341,28,30,16,2},\n    {46,342,33,30,16,1},\n    {47,343,1,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_11[]={\n    {0,388,1,25,2,0},\n    {1,389,22,30,2,1},\n    {2,390,2,30,2,0},\n    {3,391,2,30,2,0},\n    {4,392,8,30,2,1},\n};\nstatic const OsoPoseClip oso_pc_clips_12[]={\n    {0,322,95,30,1,1},\n};\nstatic const OsoPoseClip oso_pc_clips_13[]={\n    {0,341,22,30,16,1},\n    {4,342,12,30,16,1},\n    {7,347,24,30,16,0},\n    {8,345,8,30,16,1},\n    {9,348,23,30,16,2},\n    {16,355,22,30,16,2},\n    {17,356,22,30,16,1},\n    {18,357,22,30,16,2},\n    {19,358,22,30,16,1},\n    {20,359,22,30,16,1},\n    {22,360,22,30,16,1},\n    {42,378,10,30,16,0},\n    {43,379,4,30,16,1},\n    {44,380,11,30,16,0},\n    {45,381,28,30,16,2},\n    {46,382,33,30,16,1},\n    {47,383,1,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_14[]={\n    {0,341,22,30,16,1},\n    {4,342,12,30,16,1},\n    {7,347,24,30,16,0},\n    {8,345,8,30,16,1},\n    {9,348,23,30,16,2},\n    {10,349,2,30,16,0},\n    {11,350,8,30,16,0},\n    {12,351,11,30,16,0},\n    {13,352,8,30,16,1},\n    {15,354,13,30,16,0},\n    {16,355,22,30,16,2},\n    {17,356,22,30,16,1},\n    {18,357,22,30,16,2},\n    {19,358,22,30,16,1},\n    {20,359,22,30,16,1},\n    {22,360,22,30,16,1},\n    {27,365,1,30,1,0},\n    {31,369,17,30,16,2},\n    {42,378,10,30,16,0},\n    {43,379,4,30,16,1},\n    {44,380,11,30,16,0},\n    {45,381,28,30,16,2},\n    {46,382,33,30,16,1},\n    {47,383,1,30,1,0},\n    {56,392,2,30,16,0},\n    {72,343,18,30,16,3},\n};\nstatic const OsoPoseClip oso_pc_clips_15[]={\n    {0,289,24,30,13,0},\n    {1,290,15,30,13,0},\n    {2,291,16,30,13,0},\n    {3,292,12,30,13,0},\n    {4,293,12,30,13,0},\n    {5,294,19,30,13,0},\n    {6,295,7,30,13,0},\n    {7,296,23,30,13,0},\n    {8,297,7,30,13,0},\n    {9,298,8,30,13,0},\n    {10,299,13,30,13,0},\n};\nstatic const OsoPoseClip oso_pc_clips_16[]={\n    {0,354,95,30,1,1},\n};\nstatic const OsoPoseClip oso_pc_clips_17[]={\n    {0,363,1,25,2,0},\n    {1,364,22,30,2,1},\n    {2,365,2,30,2,0},\n    {3,366,2,30,2,0},\n    {4,367,8,30,2,1},\n};\nstatic const OsoPoseClip oso_pc_clips_18[]={\n    {0,319,1,25,2,0},\n    {1,320,22,30,2,1},\n    {2,321,2,30,2,0},\n    {3,322,2,30,2,0},\n};\nstatic const OsoPoseClip oso_pc_clips_19[]={\n    {0,330,22,30,16,1},\n    {4,331,12,30,16,1},\n    {7,336,24,30,16,0},\n    {8,334,8,30,16,1},\n    {9,337,23,30,16,2},\n    {10,338,2,30,16,0},\n    {11,339,8,30,16,0},\n    {12,340,11,30,16,0},\n    {13,341,8,30,16,1},\n    {15,343,13,30,16,0},\n    {16,344,22,30,16,2},\n    {17,345,22,30,16,1},\n    {18,346,22,30,16,2},\n    {19,347,22,30,16,1},\n    {20,348,22,30,16,1},\n    {22,349,22,30,16,1},\n    {27,354,1,30,1,0},\n    {31,358,17,30,16,2},\n    {42,367,10,30,16,0},\n    {43,368,4,30,16,1},\n    {44,369,11,30,16,0},\n    {45,370,28,30,16,2},\n    {46,371,33,30,16,1},\n    {47,372,1,30,1,0},\n    {56,381,2,30,16,0},\n    {72,332,18,30,16,3},\n};\nstatic const OsoPoseClip oso_pc_clips_20[]={\n    {0,334,22,30,16,1},\n    {4,335,12,30,16,1},\n    {7,340,24,30,16,0},\n    {8,338,8,30,16,1},\n    {9,341,23,30,16,2},\n    {16,348,22,30,16,2},\n    {17,349,22,30,16,1},\n    {18,350,22,30,16,2},\n    {19,351,22,30,16,1},\n    {20,352,22,30,16,1},\n    {22,353,22,30,16,1},\n    {42,371,10,30,16,0},\n    {43,372,4,30,16,1},\n    {44,373,11,30,16,0},\n    {45,374,28,30,16,2},\n    {46,375,33,30,16,1},\n    {47,376,1,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_22[]={\n    {0,334,22,30,16,1},\n    {4,335,12,30,16,1},\n    {7,340,24,30,16,0},\n    {8,338,8,30,16,1},\n    {9,341,23,30,16,2},\n    {10,342,2,30,16,0},\n    {11,343,8,30,16,0},\n    {12,344,11,30,16,0},\n    {13,345,8,30,16,1},\n    {15,347,13,30,16,0},\n    {16,348,22,30,16,2},\n    {17,349,22,30,16,1},\n    {18,350,22,30,16,2},\n    {19,351,22,30,16,1},\n    {20,352,22,30,16,1},\n    {22,353,22,30,16,1},\n    {27,358,1,30,1,0},\n    {31,362,17,30,16,2},\n    {42,371,10,30,16,0},\n    {43,372,4,30,16,1},\n    {44,373,11,30,16,0},\n    {45,374,28,30,16,2},\n    {46,375,33,30,16,1},\n    {47,376,1,30,1,0},\n    {56,385,2,30,16,0},\n    {72,336,18,30,16,3},\n};\nstatic const OsoPoseClip oso_pc_clips_25[]={\n    {0,308,1,60,3,0},\n    {1,309,91,60,3,3},\n    {2,310,1,60,1,0},\n    {3,311,32,60,3,1},\n    {4,312,1,60,3,0},\n    {5,313,32,60,3,1},\n    {6,314,97,60,3,4},\n    {8,315,1,60,3,0},\n    {9,316,32,60,3,1},\n    {10,317,91,60,3,3},\n    {13,318,91,60,3,3},\n    {14,319,32,60,3,1},\n    {15,320,1,60,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_29[]={\n    {0,348,24,30,13,0},\n    {1,349,15,30,13,0},\n    {2,350,16,30,13,0},\n    {3,351,12,30,13,0},\n    {4,352,12,30,13,0},\n    {5,353,19,30,13,0},\n    {6,354,7,30,13,0},\n    {7,355,23,30,13,0},\n    {8,356,7,30,13,0},\n    {9,357,8,30,13,0},\n    {10,358,13,30,13,0},\n};\nstatic const OsoPoseClip oso_pc_clips_31[]={\n    {0,371,22,30,16,1},\n    {4,372,12,30,16,1},\n    {7,377,24,30,16,0},\n    {8,375,8,30,16,1},\n    {9,378,23,30,16,2},\n    {16,385,22,30,16,2},\n    {17,386,22,30,16,1},\n    {18,387,22,30,16,2},\n    {19,388,22,30,16,1},\n    {20,389,22,30,16,1},\n    {22,390,22,30,16,1},\n    {42,408,10,30,16,0},\n    {43,409,4,30,16,1},\n    {44,410,11,30,16,0},\n    {45,411,28,30,16,2},\n    {46,412,33,30,16,1},\n    {47,413,1,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_33[]={\n    {0,424,1,25,2,0},\n    {1,425,22,30,2,1},\n    {2,426,2,30,2,0},\n    {3,427,2,30,2,0},\n    {4,428,8,30,2,1},\n};\nstatic const OsoPoseClip oso_pc_clips_40[]={\n    {3,342,1,60,2,0},\n    {4,343,13,60,3,0},\n    {6,344,1,60,2,0},\n    {7,345,1,60,3,0},\n    {10,341,3,60,3,0},\n    {11,346,7,60,3,0},\n    {12,347,8,30,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_47[]={\n    {0,313,95,30,1,1},\n};\nstatic const OsoPoseClip oso_pc_clips_48[]={\n    {0,313,95,30,1,1},\n    {1,314,1,25,1,0},\n    {2,315,1,25,1,0},\n    {3,316,95,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_50[]={\n    {0,332,1,60,3,0},\n    {1,333,91,60,3,3},\n    {2,334,1,60,1,0},\n    {3,335,32,60,3,1},\n    {4,336,1,60,3,0},\n    {5,337,32,60,3,1},\n    {6,338,97,60,3,4},\n    {8,339,1,60,3,0},\n    {9,340,32,60,3,1},\n    {10,341,91,60,3,3},\n    {13,342,91,60,3,3},\n    {14,343,32,60,3,1},\n    {15,344,1,60,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_59[]={\n    {0,418,1,30,1,0},\n    {1,419,23,30,1,1},\n};\nstatic const OsoPoseClip oso_pc_clips_60[]={\n    {0,422,24,30,13,0},\n    {1,423,15,30,13,0},\n    {2,424,16,30,13,0},\n    {3,425,12,30,13,0},\n    {4,426,12,30,13,0},\n    {5,427,19,30,13,0},\n    {6,428,7,30,13,0},\n    {7,429,23,30,13,0},\n    {8,430,7,30,13,0},\n    {9,431,8,30,13,0},\n    {10,432,13,30,13,0},\n};\nstatic const OsoPoseClip oso_pc_clips_61[]={\n    {3,339,1,60,2,0},\n    {4,340,13,60,3,0},\n    {6,341,1,60,2,0},\n    {7,342,1,60,3,0},\n    {10,338,3,60,3,0},\n    {11,343,7,60,3,0},\n    {12,344,8,30,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_62[]={\n    {3,402,1,60,2,0},\n    {4,403,13,60,3,0},\n    {6,404,1,60,2,0},\n    {7,405,1,60,3,0},\n    {10,401,3,60,3,0},\n    {11,406,7,60,3,0},\n    {12,407,8,30,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_64[]={\n    {0,369,22,30,16,1},\n    {4,370,12,30,16,1},\n    {7,375,24,30,16,0},\n    {8,373,8,30,16,1},\n    {9,376,23,30,16,2},\n    {10,377,2,30,16,0},\n    {11,378,8,30,16,0},\n    {12,379,11,30,16,0},\n    {13,380,8,30,16,1},\n    {15,382,13,30,16,0},\n    {16,383,22,30,16,2},\n    {17,384,22,30,16,1},\n    {18,385,22,30,16,2},\n    {19,386,22,30,16,1},\n    {20,387,22,30,16,1},\n    {22,388,22,30,16,1},\n    {27,393,1,30,1,0},\n    {31,397,17,30,16,2},\n    {42,406,10,30,16,0},\n    {43,407,4,30,16,1},\n    {44,408,11,30,16,0},\n    {45,409,28,30,16,2},\n    {46,410,33,30,16,1},\n    {47,411,1,30,1,0},\n    {56,420,2,30,16,0},\n    {72,371,18,30,16,3},\n};\nstatic const OsoPoseClip oso_pc_clips_67[]={\n    {0,338,24,30,13,0},\n    {1,339,15,30,13,0},\n    {2,340,16,30,13,0},\n    {3,341,12,30,13,0},\n    {4,342,12,30,13,0},\n    {5,343,19,30,13,0},\n    {6,344,7,30,13,0},\n    {7,345,23,30,13,0},\n    {8,346,7,30,13,0},\n    {9,347,8,30,13,0},\n    {10,348,13,30,13,0},\n};\nstatic const OsoPoseClip oso_pc_clips_70[]={\n    {3,507,1,60,2,0},\n    {4,508,13,60,3,0},\n    {6,509,1,60,2,0},\n    {7,510,1,60,3,0},\n    {10,506,3,60,3,0},\n    {11,511,7,60,3,0},\n    {12,512,8,30,3,0},\n};\nstatic const OsoPoseClip oso_pc_clips_72[]={\n    {0,374,1,25,2,0},\n    {1,375,40,25,2,0},\n};\nstatic const OsoPoseClip oso_pc_clips_73[]={\n    {0,383,22,30,16,1},\n    {4,384,12,30,16,1},\n    {7,389,24,30,16,0},\n    {8,387,8,30,16,1},\n    {9,390,23,30,16,2},\n    {16,397,22,30,16,2},\n    {17,398,22,30,16,1},\n    {18,399,22,30,16,2},\n    {19,400,22,30,16,1},\n    {20,401,22,30,16,1},\n    {22,402,22,30,16,1},\n    {42,420,10,30,16,0},\n    {43,421,4,30,16,1},\n    {44,422,11,30,16,0},\n    {45,423,28,30,16,2},\n    {46,424,33,30,16,1},\n    {47,425,1,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_74[]={\n    {0,342,39,60,2,0},\n    {2,344,1,25,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_81[]={\n    {0,372,1,30,1,0},\n    {1,373,23,30,1,1},\n};\nstatic const OsoPoseClip oso_pc_clips_82[]={\n    {0,312,22,30,16,1},\n    {4,313,12,30,16,1},\n    {7,318,24,30,16,0},\n    {8,316,8,30,16,1},\n    {9,319,23,30,16,2},\n    {16,326,22,30,16,2},\n    {17,327,22,30,16,1},\n    {18,328,22,30,16,2},\n    {19,329,22,30,16,1},\n    {20,330,22,30,16,1},\n    {22,331,22,30,16,1},\n    {42,349,10,30,16,0},\n    {43,350,4,30,16,1},\n    {44,351,11,30,16,0},\n    {45,352,28,30,16,2},\n    {46,353,33,30,16,1},\n    {47,354,1,30,1,0},\n};\nstatic const OsoPoseClip oso_pc_clips_84[]={\n    {3,405,1,60,2,0},\n    {4,406,13,60,3,0},\n    {6,407,1,60,2,0},\n    {7,408,1,60,3,0},\n    {10,404,3,60,3,0},\n    {11,409,7,60,3,0},\n    {12,410,8,30,3,0},\n};\nstatic const OsoPoseSite oso_pose_sites[]={\n    {"Bast_10","plate_helice","JEZ_plateHelice",47,23,32,OSO_AP_PLATFORM,1,2,0,2,2,2,2,oso_pc_clips_1},\n    {"Bast_10","plate_helice","JEZ_plateHelice",48,23,32,OSO_AP_PLATFORM,1,2,0,2,2,2,2,oso_pc_clips_1},\n    {"Bast_10","plate_helice","JEZ_plateHelice",49,23,32,OSO_AP_PLATFORM,1,2,0,2,2,2,2,oso_pc_clips_1},\n    {"Bast_10","plate_helice","JEZ_plateHelice",50,23,32,OSO_AP_PLATFORM,1,2,0,2,2,2,2,oso_pc_clips_1},\n    {"Bast_20","piranha","MIC_PiranhaSaut",45,26,36,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_5},\n    {"Bast_20","pirate_sbire","FRH_sbire_gnak",53,18,38,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_6},\n    {"Bast_20","pirate_sbire","FRH_sbire_gnak",59,18,38,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_6},\n    {"Bast_20","interrupteur","OLD_interrupteu",116,25,35,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_8},\n    {"Cask_10","porte_bois","CEB_porte_bois",30,14,20,OSO_AP_PANEL,0,2,0,3,1,2,2,oso_pc_clips_9},\n    {"Chase_22","pirate_sbire","ARG_SimpleSbire",22,13,18,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_10},\n    {"Chase_22","piranha","MIC_PiranhaSaut",34,18,23,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_11},\n    {"Earth_10","tonneau_vase","OLD_tonneau_res",40,20,25,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_12},\n    {"GLob_20","pirate_sbire","ARG_SimpleSbire",28,21,27,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_13},\n    {"GLob_20","pirate_sbire","FRH_sbire_gnak",47,21,38,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_14},\n    {"GLob_30","araignee","ARG_Araignee",16,11,15,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_15},\n    {"Learn_30","tonneau_vase","OLD_tonneau_res",35,21,27,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_16},\n    {"Learn_30","piranha","MIC_PiranhaSaut",54,25,32,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_17},\n    {"Learn_31","piranha","MIC_PiranhaSaut",31,18,24,OSO_AP_PROXY,0,14,0,13,2,15,4,oso_pc_clips_18},\n    {"Learn_31","pirate_sbire","FRH_sbire_gnak",33,20,26,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_19},\n    {"Learn_40","pirate_sbire","ARG_SimpleSbire",38,20,28,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_20},\n    {"Learn_40","pirate_sbire","ARG_SimpleSbire",43,20,28,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_20},\n    {"Learn_40","pirate_sbire","FRH_sbire_gnak",60,20,36,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_22},\n    {"Learn_40","pirate_sbire","FRH_sbire_gnak",61,20,36,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_22},\n    {"Learn_40","pirate_sbire","FRH_sbire_gnak",63,20,36,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_22},\n    {"Ly_10","ponton","OLD_ponton",38,16,22,OSO_AP_PLATFORM,1,16,0,6,3,7,13,oso_pc_clips_25},\n    {"Ly_10","ponton","OLD_ponton",39,16,22,OSO_AP_PLATFORM,1,16,0,6,3,7,13,oso_pc_clips_25},\n    {"Ly_10","ponton","OLD_ponton",40,16,22,OSO_AP_PLATFORM,1,16,0,6,3,7,13,oso_pc_clips_25},\n    {"Ly_10","ponton","OLD_ponton",41,16,22,OSO_AP_PLATFORM,1,16,0,6,3,7,13,oso_pc_clips_25},\n    {"Morb_00","araignee","ARG_Araignee",25,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_00","araignee","ARG_Araignee",28,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_00","pirate_sbire","ARG_SimpleSbire",31,20,24,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_31},\n    {"Morb_00","pirate_sbire","ARG_SimpleSbire",32,20,24,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_31},\n    {"Morb_00","piranha","MIC_PiranhaSaut",33,21,25,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_33},\n    {"Morb_00","piranha","MIC_PiranhaSaut",34,21,25,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_33},\n    {"Morb_00","piranha","MIC_PiranhaSaut",36,21,25,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_33},\n    {"Morb_00","piranha","MIC_PiranhaSaut",37,21,25,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_33},\n    {"Morb_00","araignee","ARG_Araignee",41,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_00","piranha","MIC_PiranhaSaut",44,21,25,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_33},\n    {"Morb_00","araignee","ARG_Araignee",45,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_00","interrupteur","OLD_interrupteu",50,15,31,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_40},\n    {"Morb_00","piranha","MIC_PiranhaSaut",55,21,25,OSO_AP_PROXY,0,14,0,13,2,15,5,oso_pc_clips_33},\n    {"Morb_00","pirate_sbire","ARG_SimpleSbire",74,20,24,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_31},\n    {"Morb_00","pirate_sbire","ARG_SimpleSbire",75,20,24,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_31},\n    {"Morb_00","araignee","ARG_Araignee",78,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_00","araignee","ARG_Araignee",79,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_00","araignee","ARG_Araignee",80,16,20,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_29},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",20,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","tonneau_vase","OLD_tonneau_vas",21,15,20,OSO_AP_PLATFORM,1,4,0,5,1,5,4,oso_pc_clips_48},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",22,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","ponton","OLD_ponton",26,19,24,OSO_AP_PLATFORM,1,16,0,6,3,7,13,oso_pc_clips_50},\n    {"Morb_10","ponton","OLD_ponton",27,19,24,OSO_AP_PLATFORM,1,16,0,6,3,7,13,oso_pc_clips_50},\n    {"Morb_10","tonneau_vase","OLD_tonneau_vas",28,15,20,OSO_AP_PLATFORM,1,4,0,5,1,5,4,oso_pc_clips_48},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",29,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",36,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",42,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",47,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","tonneau_vase","OLD_tonneau_res",49,15,19,OSO_AP_PLATFORM,1,4,0,5,1,5,1,oso_pc_clips_47},\n    {"Morb_10","tonneau_vase","OLD_tonneau_vas",56,15,20,OSO_AP_PLATFORM,1,4,0,5,1,5,4,oso_pc_clips_48},\n    {"Morb_10","porte_bois","CEB_porte_bois",81,27,39,OSO_AP_PANEL,0,2,0,3,1,2,2,oso_pc_clips_59},\n    {"Morb_10","araignee","ARG_Araignee",104,31,45,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_60},\n    {"Nave_10","interrupteur","OLD_interrupteu",175,29,38,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_61},\n    {"Nave_15","interrupteur","OLD_interrupteu",123,30,41,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_62},\n    {"Nave_15","interrupteur","OLD_interrupteu",124,30,41,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_62},\n    {"Plum_00","pirate_sbire","FRH_sbire_gnak",37,22,28,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_64},\n    {"Plum_00","pirate_sbire","FRH_sbire_gnak",38,22,28,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_64},\n    {"Plum_00","pirate_sbire","FRH_sbire_gnak",77,22,28,OSO_AP_PROXY,0,86,46,33,16,50,26,oso_pc_clips_64},\n    {"Plum_20","araignee","ARG_Araignee",30,21,26,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_67},\n    {"Plum_20","araignee","ARG_Araignee",43,21,26,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_67},\n    {"Plum_20","araignee","ARG_Araignee",50,21,26,OSO_AP_PROXY,0,11,0,13,13,3,11,oso_pc_clips_67},\n    {"Rodeo_40","interrupteur","OLD_interrupteu",117,42,55,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_70},\n    {"Rodeo_40","interrupteur","OLD_interrupteu",119,42,55,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_70},\n    {"Seat_11","plate_helice","JEZ_plateHelice",54,32,42,OSO_AP_PLATFORM,1,2,0,2,2,2,2,oso_pc_clips_72},\n    {"Ski_60","pirate_sbire","ARG_SimpleSbire",51,30,38,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_73},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",27,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",28,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",29,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",30,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",31,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",32,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Vulca_10","matos_volcan","OLD_pf_volcan",89,18,25,OSO_AP_PLATFORM,1,9,0,8,2,6,2,oso_pc_clips_74},\n    {"Water_10","porte_bois","CEB_porte_bois",31,22,28,OSO_AP_PANEL,0,2,0,3,1,2,2,oso_pc_clips_81},\n    {"Water_10","pirate_sbire","ARG_SimpleSbire",34,16,31,OSO_AP_PROXY,0,86,46,33,16,50,17,oso_pc_clips_82},\n    {"Water_10","porte_bois","CEB_porte_bois",35,22,28,OSO_AP_PANEL,0,2,0,3,1,2,2,oso_pc_clips_81},\n    {"Whale_00","interrupteur","OLD_interrupteu",94,33,52,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_84},\n    {"Whale_00","interrupteur","OLD_interrupteu",95,33,52,OSO_AP_PLATFORM,1,13,4,10,3,6,7,oso_pc_clips_84},\n};\n\n#define OSO_POSE_SITES (sizeof oso_pose_sites/sizeof *oso_pose_sites)\n\nstatic int oso_pose_row(const OsoPoseSite *p,const OsoEntity *e)\n{\n    if (e->id!=p->uid || strcmp(e->family,p->family) || strcmp(e->model,p->model) ||\n        (e->flags&(7|GAM_C_Always|GAM_C_TooFar))!=6 || e->cast_pose) return 0;\n    if (p->kind==OSO_AP_PROXY)\n        return !e->interaction && e->hp>0 && e->hp<=e->maximum;\n    if (!e->interaction) return 1;\n    /* A fixed platform can already have an explicit activation tag.\n     * Only the switch model also permits its present/value bits. */\n    return p->kind==OSO_AP_PLATFORM && (e->interaction==OSO_SCRIPT_ACTION ||\n        (!strcmp(p->family,"interrupteur") && (e->interaction==1 || e->interaction==3 ||\n         e->interaction==97 || e->interaction==99)));\n}\n\nstatic const OsoPoseClip *oso_pose_clip(const OsoPoseSite *p,unsigned id,unsigned number)\n{\n    for (unsigned i=0;i<p->count;i++) {\n        const OsoPoseClip *c=p->clips+i;\n        if (c->id==id && number && number<=c->frames && c->elements<=p->capacity) return c;\n    }\n    return NULL;\n}\n\nstatic int oso_pose_uint(const char **at,unsigned *value)\n{\n    const char *start=*at,*s=start;\n    unsigned n=0;\n    if (*s<\'1\' || *s>\'9\') return 0;\n    while (*s>=\'0\' && *s<=\'9\') {\n        if (s-start==5) return 0;\n        n=n*10u+(unsigned)(*s++-\'0\');\n    }\n    if (n>65535u) return 0;\n    *value=n;\n    *at=s;\n    return 1;\n}\n\nstatic int oso_pose_parse(const char **at,OsoEntity *e,const char **level)\n{\n    const char *s=*at;\n    const OsoPoseSite *p;\n    unsigned site,clip,number;\n    if (strncmp(s,",P1:",4)) return 0;\n    s+=4;\n    if (!oso_pose_uint(&s,&site) || site>OSO_POSE_SITES || *s++!=\':\' ||\n        !oso_pose_uint(&s,&clip) || *s++!=\':\' || !oso_pose_uint(&s,&number)) return 0;\n    p=oso_pose_sites+site-1;\n    if ((*level && strcmp(*level,p->level)) || !oso_pose_row(p,e) ||\n        !oso_pose_clip(p,clip,number)) return 0;\n    *level=p->level;\n    e->pose_site=site;\n    e->pose_clip=clip;\n    e->pose_number=number;\n    *at=s;\n    return 1;\n}\n\n'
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
