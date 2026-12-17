"""Offline PC opening audio check. Run python -B -m view.scene_audio_profiles.

Append --audit FILE --seat N --epoch E --token T for one strict guest receipt.
The expected identity must come from the separate lake/viewport audit.
Use --fixture EXE to exercise the isolated C adapter against the retail nodes.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import re
import struct


def install(checkout, *, guest):
    """Keep installed sources identical for peer_check. Compile taps only in guests."""
    src = Path(checkout)/"Rayman2.exe/src"
    edits = {}

    def splice(file, anchor, before="", after=""):
        path = src/file
        data = edits[path] if path in edits else path.read_bytes()
        if path not in edits and b"oso_scene_audio" in data:
            raise ValueError(f"Duplicate scene audio install: {file}")
        if data.count(anchor.encode()) != 1:
            raise ValueError(f"Ambiguous or missing scene audio anchor: {file} {anchor}")
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        edits[path] = data.replace(anchor.encode(), (before+anchor+after).encode().replace(b"\n", nl))

    splice("GAM/GameEng.c", '#include "../oso_bast_playback.h"', after="""
#ifdef OSO_SCENE_AUDIO_GUEST
#include "SND/sndres.h"
#include "SND/sndevent.h"
#include "SND/sndldbin.h"
typedef char OsoExpectedPcCinematicBytecode[
              (eFunc_TextAffiche==158 && eProc_SetHitPointsMax==6 &&
               eFunc_GetHitPointsMax==46 && eProc_ChangeAction==72 &&
               eProc_SendMusicRequest==117 && E_ti_SoundEventRef==30) ? 1 : -1];
#include "../oso_scene_audio.h"
#endif""")

    def request(file, anchor, args):
        # Preserve the original expression and its single evaluation in both builds.
        splice(file, anchor, """#ifdef OSO_SCENE_AUDIO_GUEST
        {
            extern int oso_scene_audio_begin(void *,void *,void *,void *);
            extern void oso_scene_audio_end(long);
            int watched="""+args+""";
            long result=
#endif
""", """
#ifdef OSO_SCENE_AUDIO_GUEST
            if (watched) oso_scene_audio_end(result);
        }
#endif""")

    request("AI/Procedur.c",
            "        SND_fn_lSendRequestSound((long) SND_C_OBJET_FANTOME, GAM_g_lSoundObjectTypeMusic, uRefEvt, 0, NULL);",
            "p_stNext==p_stTree+1 && oso_scene_audio_begin(p_SuperObjPerso,p_stTree,NULL,uRefEvt.pstPtr)")
    request("GAM/PlayAnim/playevts.c",
            "\t\tSND_fn_lSendRequestSound((SND_tdxHandle)p_stSuperObject,GAM_g_lSoundObjectTypeAnim,SoundEvt,0,NULL);",
            "ucMode==C_ucNormal && oso_scene_audio_begin(p_stSuperObject,NULL,p_stEvent,SoundEvt.pstPtr)")
    for kind, (anchor, resource) in enumerate((
        ("voice_sxd = SND_fn_lPlaySxd(res, par, prio, fn_callback, par_callback);", "res"),
        ("voice_sxd=SND_fn_lPlayTransitionExSxd(FirstRes,NextRes,transition_callback,param_callback,par);", "FirstRes"),
        ("ret=SND_fn_bSetNextTransitionSxd(((voice_description*)voice)->voice_sxd,new_res);", "new_res"),
        ("ret=SND_fn_bDoTransitionWithFadeSxd(((voice_description*)voice)->voice_sxd,new_res);", "new_res"),
        ("ret=SND_fn_bDoTransitionWithFadeSxd2(((voice_description*)voice)->voice_sxd,new_res,rDuration);", "new_res"),
    ), 1):
        ok = "voice_sxd!=C_PLAY_FAILED && voice_sxd!=0" if kind <= 2 else "ret==TRUE"
        splice("SND/sndplay.c", anchor, after=f"""
#ifdef OSO_SCENE_AUDIO_GUEST
        {{ extern void oso_scene_audio_driver(int,void *,int);
          oso_scene_audio_driver({kind},{resource}.pstPtr,{ok}); }}
#endif""")
    header = src/"oso_scene_audio.h"
    with header.open("xb") as out:
        out.write(Path(__file__).with_name(header.name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)
    if guest:
        with (Path(checkout)/"CMakeLists.txt").open("ab") as out:
            files = " ".join(path.relative_to(checkout).as_posix() for path in edits)
            setting = f"\nset_property(SOURCE {files} APPEND PROPERTY COMPILE_DEFINITIONS OSO_SCENE_AUDIO_GUEST)\n"
            out.write(setting.encode("ascii"))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def verified(base):
    from qa.grapple_script import read_level
    from qa.ski_profiles import Script, cage_readers, node

    def read(name, digest):
        data = (base/name).read_bytes()
        require(sha256(data).hexdigest() == digest, "Unknown PC data: "+name)
        return data

    level = "Bast_20/Bast_20.sna"
    data = read_level(base, level, {level: "a476a8818e6d6d049dd4b26df857283f03393ec5d3fcdd32110b24a2fb31a553"})
    gpt = read("Bast_20/Bast_20.gpt", "070eec2436398f6e549d3b5c99b72ae85724713a583c169b7d4f5fc626d616d9")
    snd = read("Bast_20/Bast_20.snd", "adc86ebff512388a35956ecc53bd81a1cb10db6247c5fbf41c7e6722d6640671")
    fix = read_level(base, "Fix.sna")
    fg = read("Fix.gpt", "87d4713d4615ddfb4793bf567741166a16e55d619d434f3860ec8f8498536975")
    movie = Script(data, (0x19dcd, 102, 35, 50, "SDZ_THX_Sbire"), 9, 4147, 120)
    cast = Script(data, (0x1a091, 103, 36, 51, "SDZ_Sbire_Cine"), 2, 16, 4)
    w, p = movie.word, movie.ptr
    for field in ((0, 0, 18), (14, 4141, 2), (15, 120, 23), (49, 2384, 5), (65, 2444, 9)):
        movie.field(*field)
    cast.field(0, 0, 5)
    for offset in (4, 8):
        buf = p(movie.mem+offset)
        require(struct.unpack_from("<3I", data, buf) == (9, 20, w(0x1a091+12)) and
                data[buf+4141] == 2 and w(buf+2384) == 1094 and
                struct.unpack_from("<4I", data, buf+120) == (14, 40, 20265, 20266),
                "Changed cast or timeline")

    # FON_fn_szGetTextPointerForHandle: common language, offset 20000.
    # These are command streams and pauses, not localized dialogue lines.
    fw, fp = cage_readers(fix)
    address, = struct.unpack_from("<I", fg, 0xcbc)
    # Resolve this external GPT address against the Fix language block's
    # original base (the first word of its 20-byte SNA block descriptor).
    block = 0x7051e8
    common = block+address-fw(block-20)
    require(common == 0x7051ec and
            fw(common) == 0x18f158 and struct.unpack_from("<H", fix, common+6)[0] > 266,
            "Wrong common language table")
    for index, commands in ((265, [2125,3050,105,500,200,1301,1411,103,101,201,501,103,110]),
                            (266, [2100,3200,1412,502,202,100,103,503,203,101,103,1499,104])):
        at = fp(fp(common)+4*index)
        text = fix[at:fix.index(0, at)]
        require(not re.sub(rb"/[Ep]\d+:", b"", text).strip() and
                list(map(int, re.findall(rb"/E(\d+):", text))) == commands,
                "Unexpected caption or command")

    def check(rule, index, *tokens):
        require(all(node(data, rule+8*(index+i))[1:] == pair for i, pair in enumerate(tokens)),
                f"Changed script at node {index}")

    # TEXT_DisplayText(DSG15[DSG83]) -> DSG96; 1301 selects DSG0[0]
    # into DSG65. The 14xx branch sends xx via SetHitPointsMax, read by #103.
    script = movie.rule(4, 3)
    for start in (25, 38):
        check(script, start-2, (2,11), (11,96), (3,158))
        check(script, start+6, (2,26), (11,15), (11,83), (11,95))
    check(script, 823, (2,11), (11,84), (2,1), (11,96), (12,1301))
    check(script, 834, (2,11), (11,65), (2,26), (11,0), (11,84))
    check(script, 864, (2,6), (11,96), (12,1400), (4,6), (11,65), (11,96))
    rule = cast.rule(2)
    check(rule, 0, (2,11), (11,0), (3,46), (0,11))
    check(rule, 67, (1,4), (11,0), (12,11))
    check(rule, 82, (1,4), (11,0), (12,12))
    check(rule, 78, (4,117), (30,w(rule+79*8)))
    check(rule, 174, (1,4), (11,0), (12,51))
    nodes = [node(data, rule+i*8) for i in range(253)]
    require(nodes[-1] == (0,8,0) and [i for i, (_,k,_) in enumerate(nodes) if k == 30] ==
            [79,189,193,197,201], "Changed #103 event sites")
    digest = 2166136261
    for depth, tag, value in nodes:
        for part in (depth, tag, 0 if tag in (24,30) else value):
            digest = ((digest ^ part)*16777619) & 0xffffffff
    header = Path(__file__).with_name("oso_scene_audio.h").read_text(encoding="utf-8")
    require(f"hash==0x{digest:08x}u" in header, "Stale #103 signature")

    # SNA_reloc.c replaces the operand at each listed slot, not the
    # pre-relocation value in that slot. No pointer enters a receipt.
    def bin_at(slot):
        matches = [bin_id for bin_id, at in struct.iter_unpack("<II", snd) if at == slot]
        require(len(matches) == 1, "Missing or ambiguous sound relocation")
        return matches[0]

    base_rule = w(p(cast.table+12))
    require([bin_at(base_rule+8*i) for i in (189,193,197,201)] ==
            [0x4f0000,0x3d0001,0x3d0002,0x3d0004], "Changed excluded message 51")
    sites = [(0,79,0,0,bin_at(base_rule+8*79))]
    # WideLoad.c / WideAni.c: level stacks follow the 12 stack records,
    # individually padded to four bytes; stack 10 starts at the fix reset.
    event_base = struct.unpack_from("<I", fg, 0xda8)[0]
    stacks = list(struct.iter_unpack("<4I", gpt[0xf6c:0x102c]))
    _,end,_,reset = stacks[10]
    at = 0x102c+sum(((s[1]-s[3])*stride+3) & ~3 for s, stride in
                    zip(stacks, (56,12,8,4,6,10,16,2,4,36)))
    require(reset == struct.unpack_from("<I", fg, 0xd6c)[0] and at+(end-reset)*12+16 == len(gpt),
            "Wrong animation stack")
    for index, clip, count in ((75,418,4),(87,419,5)):
        check(rule, index-1, (4,72), (24,w(rule+8*index)))
        anim = p(p(rule+8*index)+4)
        require(struct.unpack_from("<HB", data, anim+24) == (clip,count), "Wrong cast action")
        first, rem = divmod(w(anim+4)-event_base, 12)
        require(not rem and reset <= first <= end-count, "Unbound cast animation")
        for slot in range(count):
            ref, table, frame, channel = struct.unpack_from("<IHHH", gpt, at+12*(first-reset+slot))
            entry = p(data.index(struct.pack("<I", ref)))
            sound = bin_at(ref)
            require(channel == 45 and data[entry+4] == 0 and w(entry+8) == sound, "Wrong table binding")
            sites.append((clip, slot, frame, table, sound))

    # Read bank metadata only (44-byte header, 32-byte events, 92-byte
    # resources). Theme 61:2's first part is streamed sample 382:0.
    def bank(bin_id, resource=False):
        number, index = divmod(bin_id, 65536)
        with (base.parent/"Sound"/f"Bnk_{number}.bnm").open("rb") as file:
            _,a,b,c,e = struct.unpack("<5I", file.read(20))
            require(a == 44 and c == a+32*b and index < (e if resource else b), "Unknown bank layout")
            file.seek(c+index*92 if resource else a+index*32)
            return struct.unpack("<18I", file.read(72)) if resource else struct.unpack("<3I", file.read(12))

    cues = []
    for site in sites:
        key, kind, ref = bank(site[-1])
        if site[-1] == 0x820001:
            target, play, _ = bank(ref)
            require((kind,play) == (2,1), "Wrong stop binding")
        else:
            res = bank(ref, True)
            target = res[0]
            require(kind == 1, "Unexpected non-play")
            if site[0]:
                require((res[1],res[11],res[17]) == (1,0,1), "Expected resident PCM")
            else:
                require((res[1],res[4],res[9]) == (11,32,18), "Wrong theme")
                with (base.parent/"Sound/Bnk_61.bnm").open("rb") as file:
                    file.seek(204+3*92+res[4])
                    first, = struct.unpack("<I", file.read(4))
                part = bank(first, True)
                require((first,part[0],part[1],part[11],part[17]) == (0x17e0000,0x4c0031,1,1,4),
                        "Wrong theme first part")
        cues.append((*site,key,ref,target))
    rows = header.split("oso_audio_cues[]={",1)[1].split("};",1)[0]
    require(cues == [tuple(int(k,0) for k in row.split(",")) for row in re.findall(r"\{([^{}]+)\}", rows)],
            "C cue table does not match PC sites")
    return cues, nodes


def audit(raw, cues, seat, epoch, token):
    """Strict positive evidence: all eight PCM starts, one stop, one theme
    request. EARLY retains SCENE 0 and no movie start; only the immediately
    following locked frame-8 cue can corroborate it. A theme queue, reuse
    or successful request isn't a sample start.
    """
    start = token+242
    require(1 <= seat <= 4 and epoch > 0 and token > 0 and len(cues) == 10 and
            len(raw) <= 4096 and raw.endswith(b"\n"), "Invalid identity or short receipt")
    lines = raw.decode("ascii").split("\n")[:-1]
    require(len(lines) == len(cues), "Missing or duplicate sound requests")
    prev, clock = start, 0
    gap = 20  # lake_scene_view.MAX_GAP
    request = None
    for index, (row, cue) in enumerate(zip(lines, cues)):
        clip,slot,frame,_,bin_id,key,ref,target = cue
        fields = row.split(" ")
        pending = index == 0 and fields[0] == "EARLY"
        if pending:
            require(fields[-2:] == ["LEVEL", str(token)], "Wrong pre-lock visit")
            fields = fields[:-2]
        require(len(fields) == 23 and fields[2].isdecimal() and fields[5].isdecimal(),
                "Malformed audio record")
        tick, native = int(fields[2]), int(fields[5])
        driver, accepted = fields[-2:]
        action = "THEME" if not clip else "STOP" if bin_id == 0x820001 else "PLAY"
        tag, scene = ("EARLY", "0 0") if pending else ("AUDIO", f"{token} {start}")
        prefix = (f"{tag} {epoch} {tick} {seat} Bast_20 {native} {scene} 102 4 103 2 "
                  f"{clip} {slot} {frame} {bin_id:x} {key:x} {ref:x} {target:x} {action} 1")
        require(" ".join(fields[:-2]) == prefix and
                clock < native <= 0xffffffff, "Wrong scene, cue order, clock or request rejection")
        if pending:
            require(action == "THEME" and start-gap <= tick < start, "Outside local opening tolerance")
            request = tick
        else:
            require(prev <= tick < start+369, "Outside ordered movie lock")
            if request is not None and index == 1:
                require((clip,slot,frame) == (418,0,8) and tick-request <= gap and native-clock <= gap,
                        "Missing timely movie corroboration")
            prev = tick
        if action == "THEME":
            require((driver == "NONE" and accepted == "0") or
                    (driver in ("START","QUEUE","FADE","FADE2") and accepted == "1"),
                    "Rejected or unexpected theme transition")
            theme = driver
        elif action == "STOP":
            require((driver,accepted) == ("NONE","0"), "Stop isn't playback")
        else:
            require((driver,accepted) == ("PCM","1"), "Missing PCM driver acceptance")
        clock = native
    return dict(seat=seat, epoch=epoch, token=token, pcm_driver_starts=8, stop_requests=1,
                theme_requests=1, theme_driver=theme, theme_early_ticks=start-request if request is not None else 0,
                audible="unmeasured", captions="unmeasured")


def fixture(exe, cues, nodes):
    import subprocess
    import tempfile
    # Feed only stable operands; the adapter substitutes its own test handles.
    stream = "".join(f"{d} {k} {0 if k in (24,30) else v}\n" for d,k,v in nodes)
    with tempfile.TemporaryDirectory() as tmp:
        log = Path(tmp)/"synthetic.log"
        lead = Path(tmp)/"early.log"
        subprocess.run([str(exe.resolve()),str(log),str(lead)], input=stream.encode("ascii"), check=True)
        raw = log.read_bytes()
        early = lead.read_bytes()
    require(audit(raw,cues,4,3,1)["theme_driver"] == "QUEUE", "Expected a queue receipt")
    reused = raw.replace(b"QUEUE 1", b"NONE 0")
    require(audit(reused,cues,4,3,1)["theme_driver"] == "NONE", "Invented a transition")
    rows = raw.splitlines(keepends=True)
    for bad in (raw[:-1], raw+rows[-1], raw[len(rows[0]):], raw.replace(b"PCM 1",b"NONE 0"),
                raw.replace(b"PCM 1",b"PCM 0"), raw.replace(b"STOP 1 NONE 0",b"STOP 1 PCM 1"),
                raw.replace(b"PLAY 1",b"PLAY 0"), raw.replace(b"QUEUE 1",b"QUEUE 0"),
                raw.replace(b"3d0003",b"3d0001"), raw.replace(b" 4 Bast_20",b" 1 Bast_20"),
                raw.replace(b" 103 2",b" 105 2"), raw.replace(b" 250 ",b" 612 "),
                raw.replace(b"AUDIO 3 250 ",b"AUDIO 3 242 ")):
        try:
            audit(bad,cues,4,3,1)
        except ValueError:
            continue
        raise AssertionError("Invalid synthetic receipt accepted")
    report = audit(early,cues,1,7,3939)
    require(report["theme_driver"] == "FADE" and report["theme_early_ticks"] == 2 and
            early.startswith(b"EARLY 7 4179 1 Bast_20 221 0 0 ") and
            b"THEME 1 FADE 1 LEVEL 3939\nAUDIO 7 4196 1 Bast_20 237 3939 4181 " in early,
            "Lost request or corroboration clock")
    edge = early.replace(b"4179",b"4161").replace(b"4196",b"4181").replace(b"FADE 1",b"NONE 0")
    require(audit(edge,cues,1,7,3939)["theme_early_ticks"] == 20, "Lost inclusive opening bound")
    rows = early.splitlines(keepends=True)
    for bad in (rows[0], rows[0]+early, early.replace(rows[1],b""),
                early.replace(b"EARLY",b"AUDIO"), early.replace(b"LEVEL 3939",b"LEVEL 3940"),
                early.replace(b"221 0 0",b"221 3939 4181"), early.replace(b"4179",b"4181"),
                early.replace(b"4179",b"4160"), early.replace(b"4179 1",b"4179 2"),
                early.replace(b"EARLY 7",b"EARLY 8"), early.replace(b"221 0",b"216 0"),
                early.replace(b"FADE 1",b"FADE 0"), early.replace(b"THEME 1",b"THEME 0"),
                early.replace(b"4196",b"4180"), early.replace(b"4196",b"4200"),
                early.replace(b"237 3939 4181",b"237 3939 4182"),
                early.replace(b"PCM 1",b"PCM 0",1), early.replace(b"AUDIO",b"EARLY",1),
                early.replace(b"AUDIO 7 4452 ",b"AUDIO 7 4550 ")):
        try:
            audit(bad,cues,1,7,3939)
        except ValueError:
            continue
        raise AssertionError("Invalid early theme accepted")
    print("PASS synthetic receipt mutations")


if __name__ == "__main__":
    from qa.mask_profiles import levels

    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--fixture", type=Path)
    for key in ("seat","epoch","token"):
        cli.add_argument("--"+key, type=int)
    args = cli.parse_args()
    if args.audit and None in (args.seat,args.epoch,args.token):
        cli.error("--audit requires --seat, --epoch and --token")
    profile, script_nodes = verified(levels())
    print("PASS installed Bast_20 #102 -> #103: theme, 8 PCM cues, stop; no caption in control streams")
    if args.fixture:
        fixture(args.fixture,profile,script_nodes)
    elif args.audit:
        print(audit(args.audit.read_bytes(),profile,args.seat,args.epoch,args.token))
