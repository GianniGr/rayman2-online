"""Offline x86 check. python -B -m campaign.vulca_movie_fixture [p04-jano-_nbq3nfh]"""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from campaign.compile_events import compile_events, parse_trace
from campaign.jano_choice_profiles import DIGEST, NAME, fixed
from campaign.temple_movie_fixture import SOURCE, types
from campaign.vulca_movie_install import overlay
from qa.first_cage import cage_readers
from qa.grapple_script import KNOWN, read_level, require
from qa.mask_profiles import destination, levels, nodes
from world.lum_inventory import actors, Script

HERE = Path(__file__).resolve().parent


def installed():
    root = levels()
    fix = read_level(root, "Fix.sna")
    data = read_level(root, NAME, {NAME: DIGEST})
    print("PC Fix", KNOWN["Fix.sna"], "Vulca_20", DIGEST)
    ray = fixed(fix)
    fw, fp = cage_readers(fix)
    w, p = cage_readers(data)
    roster, labels = actors(data)
    by_id = {a.uid:a for a in roster}
    handles = {uid:w(a.std+12) for uid,a in by_id.items()}
    header = (HERE/"oso_vulca_movie.h").read_text(encoding="ascii")

    def script(uid):
        a = by_id[uid]
        # #71 only has the initial buffer on disk.
        return Script(data, a, p(p(a.std+12)+4) if uid==71 else None)

    def events(idx):
        start = fp(0x7514c8+4*(idx-20000) if idx>=20000 else 0x74a8b8+4*idx)
        return [int(x) for x in re.findall(rb"/e(\d+):",fix[start:fix.index(0,start)].lower())]

    for uid, family, model, name in (
            (61,19,24,"MOM_OLD_THX"), (62,20,25,"MOM_Ray_Vulca12"),
            (63,21,26,"MOM_JanoC_Vulca12"), (66,19,27,"MOM_THX_BlaBla"),
            (70,19,24,"DS1_OLD_THX_fin_glisse"), (71,20,25,"DS1_fin_glisse_rm"),
            (72,22,29,"OLD_CamAnim_THX_Glisse")):
        a = by_id[uid]
        require((a.family,a.model,a.name)==(family,model,name) and f'"{name}"' in header, name)
    require(labels[24]=="OLD_THX" and script(61).table==script(65).table==script(70).table==0xdd5a3,
            "shared THX model")
    require(script(62).table==script(71).table==0xe73b3, "shared proxy model")
    require(struct.unpack_from("<3I",data,script(66).buf)==(14,40,129) and 5 not in events(129),
            "timed speaker")
    for uid, wp, radius, key, first, count, signal in (
            (61,0xfaea3,15,1119,20188,4,99), (70,0xfaa3b,20,1118,20855,3,6)):
        s=script(uid)
        require((s.size,len(s.fields))==(4147,120), "movie layout")
        for i,at,kind,value in ((3,96,9,ray),(4,100,9,handles[uid+1]),(5,104,9,handles[66] if uid==61 else 0),
                                (6,108,7,radius),(11,4144,0,1),(12,4143,0,1),(14,4141,2,count),
                                (47,4139,2,0),(49,2384,5,key),(115,4113,0,0),(119,4112,0,0)):
            require(s.fields[i]==(at,kind,0) and
                    struct.unpack_from("<"+{0:"B",2:"B",7:"f"}.get(kind,"I"),data,s.buf+at)[0]==value,
                    f"#{uid} d{i}")
        cast=[handles[62],handles[63]] if uid==61 else [0,0,handles[72]]
        require(struct.unpack_from("<22I",data,s.buf)==(9,20,*cast,*([0]*(20-len(cast)))), "cast")
        require(s.fields[1]==(88,8,0) and p(s.buf+88)==wp and
                ",".join(hex(x) for x in struct.unpack_from("<4I",data,wp)) in header, "waypoint")
        require(struct.unpack_from(f"<{count+2}I",data,s.buf+120)==(14,40,*range(first,first+count))
                and struct.unpack_from("<7I",data,s.buf+2356)==(14,5,first+count,0,0,0,0), "plans")
        normal=[e for i in range(first,first+count) for e in events(i)]
        skip=events(first+count)
        for path in (normal,skip):
            require([e for e in path if e in (signal,97,102,104)]==[signal,104], "movie signal")
        require(events(first+count-1)[-2:]==[signal,104] and
                (skip[-2:]==[99,104] if uid==61 else skip==[6,2100,104]), "final plans")
        print(f"#{uid} I3 @{wp:x} <{radius} key {key}: {first}..{first+count-1} / {first+count}",
              f"-> #{uid+1} E{signal}, E104")

    # Verify both path selectors and feed the same scalar nodes and depths
    # into the isolated C harness. References are relocated there.
    s=script(61)
    require([data[s.table+12*i+8] for i in range(9)]==[4,6,1,6,2,1,0,5,1],"rule counts")
    table=w(p(s.model))
    samples=[]

    def span(base, at, *pairs):
        nodes(data, base+8*at, *pairs)
        names={s.rule(3):"gate",s.rule(4,2):"poll",s.rule(4,3):"normal",s.rule(8,2):"skip"}
        for j,(k,x) in enumerate(pairs,at):
            if base in names and k in (0,1,2,3,4,11,12,13,37):
                samples.append(f"scalar({names[base]}+{j},{data[base+8*j+6]},{k},{x});")

    span(s.rule(1,4),6,(3,248),(2,12),(23,0x1b5ad8),(11,42),(11,49),(11,115),
         (0,8),(4,88),(12,1),(4,69),(28,table+96),(0,9),(4,69),(28,table+24))
    span(s.rule(3),0,(0,3),(1,6),(2,24),(11,3),(3,17),(11,1),(11,6))
    span(s.rule(3),8,(0,0),(2,24),(23,0x1a22d8),(1,78),(37,1),(0,8))
    for at in (17,23):
        span(s.rule(3),at,(23,0x1a22d8),(11,16))
    span(s.rule(3),28,(1,6),(3,43),(23,0x1a22d8),(13,0x3f800000),(0,8),(4,85),(0,11),(0,9))
    require([data[s.rule(3)+j*8+6] for j in (8,13,28,30,35,46)]==[2,2,5,7,2,3],
            "C78 true arm contains F43; false arm enters the d12 split")
    span(s.rule(3),46,(0,0),(1,0),(1,2),(11,12),(2,24),(11,3),(1,27))
    span(s.rule(3),140,(4,69),(28,table+48),(0,9),(0,0),(11,12))
    span(s.rule(3),165,(4,84),(11,4),(4,200),(11,4),(3,18),(11,1))
    span(s.rule(3),180,(23,0x1a22d8))
    span(s.rule(3),182,(0,1),(1,56),(23,0x1a22d8),(0,8),(5,0),(12,1))
    span(s.rule(3),209,(4,174),(12,14),(12,1),(2,24),(11,3),(4,174),(12,17),(12,1))
    span(s.rule(3),264,(2,12),(23,0x1b5ad8),(11,21),(12,0))
    span(s.rule(3),283,(4,69),(28,table+36))
    poll=s.rule(4,2)
    span(poll,0,(0,1),(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1188))
    span(poll,13,(3,248),(2,12),(23,0x1b5ad8),(11,42),(11,49),(11,11))
    span(poll,100,(0,9),(0,1),(11,119),(0,8),(0,0),(1,0))
    span(poll,108,(1,48),(11,93),(12,1000))
    for at,jump in ((8,98),(106,263)):
        span(poll,at,(1,45),(14,0x19920c))
        span(poll,jump,(4,69),(28,table+84))
    for via,rule,bias,end in ((4,3,0,938),(8,2,28,913)):
        n=s.rule(via,rule)
        for at in ([25,38] if via==4 else [10]):
            span(n,at,(3,158),(11,97))
            span(n,at+6,(2,26),(11,15 if via==4 else 48),(11,83),(11,95))
        span(n,795-bias,(0,0),(1,0),(1,7),(11,96),(13,0),(1,6),(11,96),(13,0x42c80000),
             (0,8),(0,1),(1,76),(11,4),(0,8),(4,84),(11,4),(4,6),(11,4),(11,96))
        span(n,158-bias,(1,4),(11,96),(12,104))
        span(n,172-bias,(2,11),(11,110),(12,1))
        span(n,201-bias,(2,11),(2,12),(23,0x1a22d8),(11,8),(12,0))
        span(n,217-bias,(4,84),(11,3),(4,67),(23,0x1a22d8),(28,0x2280c4c),
             (4,68),(23,0x1a22d8),(28,0x229023c))
        span(n,227-bias,(4,174),(12,14),(12,0),(2,24),(11,3),(4,174),(12,17),(12,0))
        span(n,end,(4,69),(28,table+12))
    span(s.rule(2),15,(4,351),(2,12),(23,0x1b5ad8),(11,42),(11,49),(12,1))
    hero=Script(fix,SimpleNamespace(std=0x2e4),fp(fp(0x2e4+12)+4))
    intel,reflex=fw(fp(hero.model)),fw(fp(hero.model+4))
    require((intel+9*12,reflex+13*12)==(0x2280c4c,0x229023c) and
            fw(fp(hero.model+4)+4)==16, "I10/R14")
    nodes(fix,hero.rule(10)+75*8,(1,4),(11,8),(12,0))
    nodes(fix,hero.rule(10)+90*8,(4,72),(24,0x1a2510),(39,0x22915a0))
    macro=fp(fp(fp(hero.rule(10)+92*8)))
    nodes(fix,macro+21*8,(0,0),(1,65),(3,197),(12,1),(17,1),(0,8))
    nodes(fix,macro+42*8,(0,9),(2,11),(11,9),(12,0),(39,0x2291598))
    for at,i,r in ((39,39,15),(47,2,4)):
        nodes(fix,macro+at*8,(4,71),(28,intel+(i-1)*12),(28,reflex+(r-1)*12))
    receiver=script(71).rule(2)
    require(receiver==0xe741f,"#71 rule")
    span(receiver,0,(2,11),(11,0),(3,46),(0,11))
    landing=by_id[50]
    require(landing.name=="DS1_teleport_I1" and w(p(landing.std+12)+4)==0x7e5fca0, "E6 landing")
    span(receiver,88,(1,4),(11,0),(12,6),(0,8),(4,200),(0,11),(2,24),(23,0x7e5fca0),
         (3,0),(2,11),(2,12),(23,0x1b5ad8),(11,59),(12,1),(2,11),(2,12),(23,0x1a22d8),(11,87))
    span(receiver,138,(1,4),(11,0),(12,97),(0,8))
    span(receiver,148,(4,351),(2,12),(23,0x1b5ad8),(11,42),(12,1120),(12,1))
    destination(data,p,receiver+170*8,"Ski_10")
    span(receiver,173,(1,4),(11,0),(12,99),(0,8),(2,24),(11,5),(4,174),(12,14),(12,1),
         (4,139),(0,11),(4,200),(0,12),(3,0))
    print("I3 C78/F43, d12=1 -> P84/P200; Fix I10 d8=0 -> I2/R4 or I39/R15;"
          " #71 E6 != E97/1120/ski_10")
    return "\n".join(samples)+"\n"


def history(folder):
    log,=folder.glob("*.world.log")
    scenes={}
    keys={}
    with log.open("rb") as stream:
        for line in stream:
            if line.startswith(b"SCENE "):
                _,t,scene=line.split()
                scenes[int(t)]=int(scene)
            if line.startswith(b"CELLS "):
                _,t,*cells=line.split()
                keys[int(t)]=bool(int(cells[34]) & (1<<30))
    for suffix,start,end in (("_wquuhrl",409,917),("o70o2h88",398,906)):
        trace,=folder.glob("*"+suffix+".trace")
        offset=int(trace.with_suffix(".offset").read_text())
        raw=trace.read_bytes()
        ai=trace.with_suffix(".trace.ai").read_text().splitlines()
        require(f"Vulca_20 {start-1} 61 1 eCond_Lesser 1" in ai and
                f"Vulca_20 {end-1} 61 3 eProc_SetHitPointsMax -1" in ai and
                f"Vulca_20 {end} 61 3 eProc_ChangeMyComport -1" in ai,"historical AI")
        require(all(scenes[t+offset]==0 for t in range(start,end+1)) and
                b"AUTO " not in raw and keys[offset+end]==bool(offset) and keys[offset+end+1] and
                keys[offset+start]==bool(offset),"historical boundary")
        rows=raw.decode("ascii").splitlines()
        opening=rows.index(f"EDGE {start} Vulca_20 61 19 24 0 3 4")
        final=rows.index(f"EDGE {end} Vulca_20 1 0 0 1 14 4")
        require(opening<final and rows[final-1]==f"EDGE {end} Vulca_20 1 0 0 0 10 2","historical hero")
        # Parser probe on a private in-memory prefix only. The archive had no token.
        probe=rows[:final+1]+[f"AUTO {end} END_SCENE 61 57"]
        probe.insert(opening+1,f"AUTO {start} SCENE 61 57")
        parse_trace(("\n".join(probe)+"\n").encode())
        print(f"History {suffix} #61 {start}..{end}, SCENE 0, 1119",
              "already set" if offset else f"rises at wire {end+1}")


def traces():
    for uid in (61,70):
        for via in (4,8):
            for i,r in ((2,4),(39,15)):
                begin=(f"VISIT 1 Vulca_20\nEDGE 1 Vulca_20 {uid} 19 24 0 1 3\n"
                       f"EDGE 7 Vulca_20 {uid} 19 24 0 3 4\nAUTO 7 SCENE {uid} 57\n")
                skip=f"EDGE 8 Vulca_20 {uid} 19 24 0 4 8\n" if via==8 else ""
                hand=(f"EDGE 10 Vulca_20 1 0 0 0 2 10\nEDGE 10 Vulca_20 1 0 0 1 4 14\n"
                      f"EDGE 10 Vulca_20 {uid} 19 24 0 {via} 2\n")
                end=f"AUTO 10 END_SCENE {uid} 57\n"
                raw=begin+skip+hand+f"EDGE 10 Vulca_20 1 0 0 0 10 {i}\nEDGE 10 Vulca_20 1 0 0 1 14 {r}\n"+end
                require(compile_events([raw.encode()])[1]["visits"][0]["automatic"]==2,"AUTO pair")
                for bad in (begin+skip+hand+end,raw.replace("19 24","19 23"),raw.replace("0 1 3","0 1 6"),
                            raw.replace("0 3 4","0 6 4"),raw.replace("1 4 14","1 4 13"),
                            raw.replace(f"1 14 {r}", "1 14 3"),raw.replace(end,end.replace("57","58")),
                            raw.replace(f"0 {via} 2",f"0 {12-via} 2"),raw.replace(str(uid)+" 19 24","65 19 24")):
                    try:
                        parse_trace(bad.encode())
                    except ValueError:
                        continue
                    raise AssertionError(bad)
    print("PASS exact AUTO paths and rejected malformed handbacks")


def check_overlay():
    for tree in ("patched","client"):
        src=SOURCE.parent/tree/"Rayman2.exe/src"
        if (src/"oso_vulca_movie.h").exists():
            require((src/"oso_vulca_movie.h").read_bytes()==(HERE/"oso_vulca_movie.h").read_bytes(),tree)
            edits={x:x.read_bytes() for x in (src/"AI").glob("*.c")}
        else:
            edits=overlay(src)
        require(b"xReal=oso_vulca_range(" in edits[src/"AI"/"Function.c"], "F17 result unused")
        for name,unit in (("range","Function"),("ref","Intell"),("active","Procedur"),("event","Intell"),
                          ("signal","Procedur"),("button","Cond")):
            require(edits[src/"AI"/(unit+".c")].count(("oso_vulca_"+name+"(").encode())==2, name)
        print("PASS",tree,"in-memory hook check")


def party():
    def part(file, first, last):
        text=(SOURCE/file).read_text(encoding="utf-8")
        return text[text.index(first):text.index(last,text.index(first))]
    return (part("oso_director.h","static unsigned oso_campaign_live(unsigned require_active)\n{",
                 "static unsigned oso_campaign_survivors(void) {") +
            part("oso_morb_change.h","static HIE_tdstSuperObject *oso_morb_hero(",
                 "static float oso_morb_square(") +
            part("oso_jano_choice.h","static unsigned long oso_jano_connection(unsigned seat)\n{",
                 "static void oso_jano_tick("))


def build(work,samples,before=False):
    temple=(SOURCE/"oso_temple_movie.h").read_text(encoding="utf-8")
    readers=temple[temple.index("static AI_tdstNodeInterpret *oso_tm_rule("):temple.index("/* A cursor alone")]
    campaign=(SOURCE/"oso_campaign.h").read_text(encoding="utf-8")
    votes=campaign[campaign.index("static unsigned long oso_last_campaign_tick;"):
                   campaign.index("static void oso_campaign_wipe(")]
    votes+=campaign[campaign.index("static int oso_same_audience("):campaign.index("/* Submap suffixes")]
    typed=types().replace("*hFirstElementDyn,", "*hGlobalMatrix,*hFirstElementDyn,")
    typed=typed.replace("static unsigned oso_campaign_survivors(void) { return live; }",
                        "static unsigned oso_campaign_survivors(void);")
    (work/"vm_types.h").write_text(typed+readers,encoding="utf-8")
    (work/"vm_party.h").write_text(party(),encoding="utf-8")
    (work/"vm_votes.h").write_text(votes,encoding="utf-8")
    (work/"vm_nodes.inc").write_text(samples,encoding="ascii")
    (work/"test_vulca_movie.c").write_bytes((HERE/"test_vulca_movie.c").read_bytes())
    (work/"oso_vulca_movie.h").write_bytes(((SOURCE if before else HERE)/"oso_vulca_movie.h").read_bytes())
    subprocess.run(["cl","/nologo","/std:c11","/W3","/WX","/utf-8","/I.",f"/I{SOURCE.parent/'actors'}",
                    *(["/DVM_BEFORE"] if before else []),"test_vulca_movie.c"],cwd=work,check=True)
    subprocess.run([str(work/"test_vulca_movie.exe")],cwd=work,check=True)


def fixture():
    samples=installed()
    check_overlay()
    traces()
    if len(sys.argv)>1:
        history(Path(sys.argv[1]))
    with tempfile.TemporaryDirectory() as temp:
        build(Path(temp),samples)


if __name__=="__main__":
    fixture()
