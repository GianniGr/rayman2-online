"""python -B -m campaign.temple_movie_fixture (MSVC x86 developer shell).

Read-only retail checks plus a standalone synthetic C fixture. No game build.
"""
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from campaign.compile_events import compile_events, parse_trace
from campaign.ski_movie_fixture import fixture, HERE as SOURCE
from campaign.temple_profiles import fixed, verify_script as verify_guardian
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import DIGESTS, levels
from world.lum_inventory import actors, Script

HERE = Path(__file__).resolve().parent
SITES = (
    ("Water_20", 37, 16, 21, "MOM_OLD_THX", 36, 15, 20, "MOM_Ray_Water20",
     13, 42, 1112, 1110, 0xed39f, 10, 20172, 15, 2, 0, 190, "poloc_10"),
    ("Plum_10", 111, 32, 45, "SDZ_THX", 110, 31, 44, "SDZ_RayDum",
     19, 2, 1113, 1111, 0x1e1213, 5, 20318, 5, 2, 0, 108, "poloc_20"),
    ("Helic_20", 66, 23, 28, "SDZ_THX", 68, 25, 30, "SDZ_Raydum",
     16, 46, 1114, 1126, 0xd6be3, 9, 20392, 10, 1, 4, 144, "helic_30"),
)


def verify():
    root = levels()
    samples = []
    fix = read_level(root, "Fix.sna")
    refs = fixed(fix)
    ray, world, _, _ = refs
    ptr = cage_readers(fix)[1]
    header = (HERE / "oso_temple_movie.h").read_text(encoding="utf-8")

    def timeline(plan):
        x = ptr(0x7514c8+4*(plan-20000))
        return [int(i) for i in re.findall(rb"/e(\d+):", fix[x:fix.index(0,x)].lower())]

    require(timeline(20187) == [99,104], "wrong skip plan")
    hashes = dict(DIGESTS, Helic_20="b7248bd37bc17729e1e9986a4cd3f5771bca32b4c0604755ef5bbcf27a8d91e6")
    for (level, uid, family, model, name, proxy, pf, pm, dummy, gate, offset, mask,
         key, wp, radius, first, count, receive, slot, change, target) in SITES:
        path = f"{level}/{level}.sna"
        data = read_level(root, path, {path:hashes[level]})
        if uid==37:
            verify_guardian(data,refs)
        w,p = cage_readers(data)
        roster, labels = actors(data)
        by_id = {a.uid:a for a in roster}
        thx, body = by_id[uid], by_id[proxy]
        require((thx.family,thx.model,thx.name,body.family,body.model,body.name)==
                (family,model,name,pf,pm,dummy) and labels[model].lower()=="old_thx", level)
        s, r = Script(data,thx), Script(data,body)
        for script, counts in ((s,[4,6,1,6,2,1,0,5,1]),(r,[2 if uid==66 else 1,1])):
            require(w(p(script.model)+4)==len(counts) and
                    all(data[script.table+12*i+8]==rules and not w(script.table+12*i+4)
                        for i,rules in enumerate(counts)), "unexpected rule table")
        require((s.size,len(s.fields),r.size,len(r.fields)) ==
                (4147,120,*{37:(16,4),111:(12,3),66:(29,8)}[uid]), "wrong DSG sizes")
        for i, at, kind, expected in ((3,96,9,0x21515a0),(4,100,9,w(body.std+12)),
                                      (5,104,9,0),(6,108,7,radius),(11,4144,0,1),(12,4143,0,1),
                                      (14,4141,2,count),(47,4139,2,0),(49,2384,5,key),
                                      (115,4113,0,uid==111),(119,4112,0,0)):
            value = struct.unpack_from("<"+{0:"B",2:"B",7:"f"}.get(kind,"I"),data,s.buf+at)[0]
            require(s.fields[i]==(at,kind,0) and value==expected, f"{level} d{i}")
        signature = ",".join(hex(x) for x in struct.unpack_from("<4I",data,wp))
        require(p(s.buf+88)==wp and signature in header and s.fields[1]==(88,8,0), "waypoint")
        require(struct.unpack_from(f"<{count+2}I",data,s.buf+120)==(14,40,*range(first,first+count))
                and struct.unpack_from("<3I",data,s.buf+2356)==(14,5,20187), "plans")
        require([v for i in range(first,first+count) for v in timeline(i) if v in (99,104)]==[99,104]
                and timeline(first+count-1)[-2:]==[99,104], "wrong E99/E104")
        bias = 8 if uid==111 else 0
        hero, global_ref = ray-bias, world-bias

        # Feed the verified scalar spans and actual depths into the C fixture.
        # Pointer operands are relocated to the synthetic cast below.
        rules = {s.rule(1,4):"init", s.rule(2):"close_rule", s.rule(3):"gate", s.rule(9):"gate",
                 s.rule(4,2):"poll", s.rule(4,3):"send", s.rule(8,2):"skip", r.rule(receive):"receive"}
        samples.append(f"if (p->id=={uid}) {{")

        def nodes(base, index, *pairs):
            for j, pair in enumerate(pairs,index):
                x,_,depth,k = struct.unpack_from("<IHBB", data, base+8*j)
                require(depth and (k,x)==pair, f"{level} {base:#x} node {j}")
                if base in rules and k in (0,1,2,3,4,11,12,13,37):
                    cond = ""
                    if rules[base]=="gate":
                        cond = "if (via==3) " if base==s.rule(3) else "if (via==9) "
                    samples.append(f"{cond}scalar({rules[base]}+{j},{depth},{k},{x});")

        # Level startup suppresses this cast on the mask-owned branch.
        obj = p(p(by_id[gate].std+12)+4)
        startup_table = p(p(p(p(p(obj+12)))))
        startup = p(p(startup_table))
        nodes(startup,offset,(0,0),(3,248),(2,12),(23,global_ref),(11,42),(12,mask),
              (0,8),(4,139),(23,w(p(thx.std+12)+4)))
        nodes(s.rule(1,4),6,(3,248),(2,12),(23,global_ref),(11,42),(11,49),(11,115))
        nodes(s.rule(2),1,(2,12),(23,global_ref),(11,21),(12,1),(2,11),(2,12),(23,global_ref),(11,59))
        nodes(s.rule(2),15,(4,351),(2,12),(23,global_ref),(11,42),(11,49),(12,1))
        if uid in (37,111,66):
            nodes(s.rule(3),0,(0,3))
            nodes(s.rule(3),9,(2,24),(23,hero),(1,78),(37,1))
            for i in (17,23):
                nodes(s.rule(3),i,(23,hero),(11,16))
            nodes(s.rule(3),28,(1,6),(3,43),(23,hero),(13,0x3f800000),(0,8),(4,85))
        if uid==111:
            nodes(s.rule(9),0,(0,0),(1,0))
            nodes(s.rule(9),12,(2,24),(23,hero),(1,78),(37,1))
            for i in (20,26):
                nodes(s.rule(9),i,(23,hero),(11,16))
            nodes(s.rule(9),31,(1,6),(3,43),(23,hero),(13,0x3f800000),(0,8),(4,85))
            entry=ptr(0x6d23d1)+21*24
            keys=ptr(entry+4)
            require(struct.unpack_from("<I",fix,0x6d23d1)[0]+21*24==0x19921c and
                    struct.unpack_from("<I",fix,keys+16)[0]==0xf006 and
                    struct.unpack_from("<I",fix,keys+24)[0]==0x39, "wrong I9 Space binding")
        if uid==37:
            boss=Script(data,by_id[23])
            require((len(boss.fields),boss.size)==(16,80),"unexpected Axel DSG")
            # PC CollSet.hZdeList -> GEO indexed sphere -> game material ->
            # collide material. #38's single sphere is a normal-shot target;
            # the first of #25's two spheres carries the grapple mask.
            def sphere(uid):
                obj=p(p(by_id[uid].std+12)+4)
                zones=p(p(obj+20)+4)
                geo=p(p(zones)+4)
                require(w(zones+8)==(1 if uid==38 else 2) and w(p(geo+16))==7 and
                        w(p(p(geo+20))+4)&65535==1,"unexpected ZDE")
                return p(p(p(geo+20)))
            ice=sphere(38)
            require(w(ice)==0x40400000 and w(ice+4)==0x217569c and
                    struct.unpack_from("<I",fix,0x64138f)[0]==w(ice+4) and
                    struct.unpack_from("<HH",fix,ptr(ptr(0x64138f)+12))==(2,1) and
                    w(p(p(sphere(25)+4)+12))==0x80002,"unknown ice/grapple material")
            rules[boss.rule(3,2)]="rail"
            rules[boss.rule(9)]="landing"
            nodes(boss.rule(3,2),7,(11,13),(2,0),(2,24),(0,12),(3,6),(0,11),
                  (3,32),(2,3),(2,24),(23,hero),(3,17),(11,7),(12,10),(12,2),(12,15))
            nodes(boss.rule(9),1,(1,1),(1,68),(23,hero),(28,refs[2]+84),
                  (2,24),(23,hero),(1,27),(0,8))
        for b, idx, activate, ref, lock, at, play in ((3,1,165,180,209,265,283),(9,2,68,83,112,168,186)):
            n = s.rule(b)
            nodes(n,idx,(1,6),(2,24),(11,3),(3,17),(11,1),(11,6))
            nodes(n,activate,(4,84),(11,4))
            nodes(n,ref,(23,hero))
            nodes(n,lock,(4,174),(12,14),(12,1),(2,24),(11,3),(4,174),(12,17),(12,1))
            nodes(n,at-1,(2,12),(23,global_ref),(11,21),(12,0))
            nodes(n,play,(4,69),(28,w(p(s.model))+36))
        nodes(s.rule(9),8,(1,45),(14,0x199224-bias))
        poll = s.rule(4,2)
        nodes(poll,0,(0,1),(3,248),(2,12),(23,global_ref),(11,42),(12,1188))
        nodes(poll,13,(3,248),(2,12),(23,global_ref),(11,42),(11,49),(11,11))
        for at in (8,106):
            nodes(poll,at,(1,45),(14,0x19920c-bias))
        nodes(poll,108,(1,48),(11,93),(12,1000))
        for n,start,field in ((s.rule(4,3),25,15),(s.rule(4,3),38,15),(s.rule(8,2),10,48)):
            nodes(n,start,(3,158),(11,97))
            nodes(n,start+6,(2,26),(11,field),(11,83),(11,95))
            nodes(n,810 if field==15 else 782,(4,6),(11,4),(11,96))
        if uid==66:
            # #68: follow the instance intelligence, not the model default.
            # I2's only rule initializes the proxy, then unconditionally enters I1.
            obj = p(p(body.std+12)+4)
            ai = p(p(p(obj+12))+4)
            table = w(p(r.model))
            require(p(ai)==r.model and all(w(ai+i)==table+12 for i in (8,12,20))
                    and receive==1, "wrong Helic proxy entry")
            boot = r.rule(2)
            nodes(boot,0,(4,312),(12,1),(12,1),(4,174),(12,14),(12,1),(4,69),(28,table))
            require(data[boot+6:boot+70:8]==bytes((1,2,2,1,2,2,1,2))
                    and not data[boot+70], "wrong Helic I2 handoff")
            nodes(s.rule(3),143,(0,0),(11,12),(0,8))
            nodes(s.rule(3),158,(23,hero),(11,16),(12,0))
        n = r.rule(receive)
        require(r.fields[slot]==(4*slot,5,0), "wrong proxy signal slot")
        nodes(n,0,(2,11),(11,slot),(3,46),(0,11))
        nodes(n,9,(4,6),(0,11),(12,0))
        nodes(n,{37:186,111:97,66:136}[uid],(1,4),(11,slot),(12,99),(0,8))
        if uid!=37:
            nodes(n,101 if uid==111 else 140,(4,1),(23,hero),(3,43),(23,hero))
        if uid==111:
            nodes(n,105,(4,343),(12,90),(12,1))
        nodes(n,change,(4,86),(20,w(n+8*(change+1))))
        x = p(n+8*(change+1))
        require(data[x:data.index(0,x)]==target.encode(), "wrong P86 destination")
        samples.append("}")
        print(level, uid, "->", proxy, "E99 ->", target)
    return "\n".join(samples)+"\n"


def traces():
    for level, uid, family, model, _, proxy, *rest in SITES:
        target = rest[-1]
        for old in ([3,9] if uid==111 else [3]):
            for skip in (False,True):
                start = f"VISIT 1 {level}\nEDGE 2 {level} {uid} {family} {model} 0 1 {old}\n"
                start += f"EDGE 8 {level} {uid} {family} {model} 0 {old} 4\nAUTO 8 SCENE {uid} 57\n"
                path = f"EDGE 9 {level} {uid} {family} {model} 0 4 8\n" if skip else ""
                plan = 20187 if skip else rest[-6]+rest[-5]-1
                end = f"TEMPLE_EXIT 51 {uid} {proxy} 57 {plan}\nBOUNDARY 51 EXIT {target} 0\n"
                raw = start+path+end
                visit = compile_events([raw.encode()])[1]["visits"][0]
                require(visit["temple_exit"]["track"]==plan and visit["automatic"]==1, "wrong receipt")
                parse_trace((start+path+f"EDGE 10 {level} {uid} {family} {model} 0 {8 if skip else 4} 2\n"+end).encode())
                parse_trace((start+"BOUNDARY 12 WIPE "+level+" 0\n").encode())
                handback = f"EDGE 10 {level} 1 0 0 1 14 4\n"
                parse_trace((start+path+handback+end).encode())
                for bad in (start, start+path+end.split("BOUNDARY")[0], start+f"VISIT 1 {level}\n",
                            start+path+handback+f"AUTO 10 END_SCENE {uid} 57\n"+end,
                            raw.replace(f"{family} {model} 0",f"{family} 0 0"),
                            raw.replace(target,"Other"), raw.replace("57 "+str(plan),"58 "+str(plan)),
                            raw.replace(f"{proxy} 57", "3 57"), raw.replace("EXIT 51", "EXIT 50"),
                            raw.replace(f" {plan}\n"," 20402\n"),raw.replace("EXIT "+target,"TEST_EXIT "+target),
                            start+f"EDGE 9 {level} {uid} {family} {model} 0 4 2\nAUTO 9 END_SCENE {uid} 57\n",
                            raw.replace(f" {model} 0 {old} 4",f" {model} 0 6 4"),
                            start+f"BOUNDARY 9 EXIT {target} 0\n"):
                    try:
                        parse_trace(bad.encode())
                    except ValueError:
                        continue
                    raise AssertionError(bad)


def types():
    # Reuse the x86 synthetic actors and production typed readers.
    text = fixture().replace("a[51]", "a[112]").replace("*p_cDsgMemBuffer;", "*p_cDsgMemBuffer,*p_cDsgMemBufferInit;")
    text = text.replace("void *p_stEngObjValue,", "const char *szString; void *p_stEngObjValue,")
    text = text.replace("Brain *h_Brain;", "Brain *h_Brain; void *h_StandardGame;")
    text = text.replace("x->obj.h_Brain=&x->brain;", "x->obj.h_Brain=&x->brain; x->obj.h_StandardGame=&x->st;")
    text = text.replace("int eEngineMode;", "const char *szNextLevelName; int xDemoMode,ucPreviousLevel,ucExitIdToQuitPrevLevel,eEngineMode;")
    text = text.replace('"Ski_60",1,a+1', '"Ski_60",NULL,0,0,0,1,a+1')

    def section(name, first, end):
        src = (SOURCE/name).read_text(encoding="utf-8")
        start = src.index(first)
        return src[start:src.index(end,start+len(first))]

    text += section("oso_mine_movie.h","static HIE_tdstSuperObject *oso_mine_movie_find(","static AI_tdstMind *oso_mine_movie_mind(")
    text += section("oso_clark_movie.h","static HIE_tdstSuperObject *oso_clark_ray(","static int oso_clark_visit(")
    text += section("oso_clark_movie.h","static int oso_clark_wp(","static float oso_clark_nearest_wp(")
    text += section("oso_temple_fight.h","static AI_tdstMind *oso_temple_mind(HIE_tdstSuperObject *so)\n{","static int oso_temple_actor(")
    return text


def axel_types():
    # Other movie fixtures import types() and provide their own seat seams.
    morb=(SOURCE/"oso_morb_change.h").read_text(encoding="utf-8")
    return types()+morb[morb.index("static HIE_tdstSuperObject *oso_morb_hero("):
                        morb.index("static float oso_morb_square(")]


def main():
    samples = verify()
    traces()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        (work/"tm_types.h").write_text(axel_types(),encoding="utf-8")
        (work/"tm_nodes.inc").write_text(samples,encoding="ascii")
        subprocess.run(["cl","/nologo","/std:c11","/W3","/WX","/utf-8","/I.",
                        str(HERE/"test_temple_movie.c")],cwd=work,check=True)
        subprocess.run([str(work/"test_temple_movie.exe")],cwd=work,check=True)


if __name__=="__main__":
    main()
