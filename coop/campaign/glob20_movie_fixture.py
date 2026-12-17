"""GLob_20 PC. --profile is read-only. Default also runs isolated MSVC x86 callbacks."""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from campaign.compile_events import compile_events, parse_trace
from campaign.glob20_movie_install import overlay
from campaign.temple_movie_fixture import SOURCE, types
from net.server import SceneVotes
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes
from world.lum_inventory import actors, Script

HERE = Path(__file__).resolve().parent
NAME = "GLob_20/GLob_20.sna"
DIGEST = "ac22319e55fd5ed48f78fb94a28782be11c3dc8996703937aed1d1b50f1ce4f7"


def installed():
    root = levels()
    fix = read_level(root, "Fix.sna")
    data = read_level(root, NAME, {NAME: DIGEST})
    w, p = cage_readers(data)
    fw, fp = cage_readers(fix)
    roster, labels = actors(data)
    by_id = {a.uid:a for a in roster}
    header = (HERE / "oso_glob20_movie.h").read_text(encoding="ascii")
    samples = []
    for uid, family, model, name in (
            (27,20,26,"ARG_Peur_Sbire_Gauche"), (31,23,29,"GRP_Fast_Globox_Sous_Map"),
            (45,27,36,"GRP_STN_batokipass_I1"), (62,34,46,"NIK_Globox_Cinema_Glob20"),
            (63,35,47,"NIK_THX_Glob20"), (64,36,48,"NIK_Nef_THX_Glob20"),
            (65,37,49,"NIK_CamAnim_Glob20"), (66,38,50,"NIK_Ray_Glob20"), (67,35,51,"NIK_THX_BlaBla")):
        a = by_id[uid]
        require((a.family,a.model,a.name)==(family,model,name) and f'"{name}"' in header, name)
        samples.append(f'actor({uid},{family},{model},"{name}",1,1,1);')
    s, proxy, speaker = (Script(data, by_id[i]) for i in (63,66,67))
    require(labels[47]=="THX_Spielberg" and (s.table,len(s.fields),s.size)==(0xfb7eb,50,1549) and
            [data[s.table+12*i+8] for i in range(6)]==[5,7,1,6,1,5], "Spielberg table")
    handles = {uid:w(a.std+12) for uid,a in by_id.items()}
    handles.update({1:fw(0x2e4+12),3:fw(0x13ae4+12)})
    require(struct.unpack_from("<22I",data,s.buf)==(9,20,handles[62],handles[64],handles[65],*([0]*17)),
            "d0 cast")
    for i,offset,uid in ((5,352,3),(6,356,1),(7,360,66),(8,364,67),(14,496,45),(15,500,31),(16,504,1)):
        require(s.fields[i]==(offset,9,0) and w(s.buf+offset)==handles[uid], f"d{i} link")
    require((proxy.size,len(proxy.fields),proxy.fields[6],w(proxy.buf+20))==(25,7,(20,9,0),handles[27]),
            "proxy guard")
    require((speaker.size,len(speaker.fields))==(1026,15) and
            struct.unpack_from("<4I",data,speaker.buf)==(14,40,297,298), "speaker")
    require(s.fields[3]==(344,8,0) and p(s.buf+344)==0x11418f and not w(0x11418f+16) and
            ",".join(hex(x) for x in struct.unpack_from("<4I",data,0x11418f)) in header and
            s.fields[4]==(348,7,0) and struct.unpack_from("<f",data,s.buf+348)==(5.,), "fixed waypoint")
    for i,offset,kind,value in ((9,1548,0,1),(10,1547,0,0),(11,1546,0,1),(12,1545,2,6),
                                (18,536,5,1109),(41,1536,2,0),(44,596,5,0),(46,604,5,0),
                                (48,1533,0,0),(49,1532,0,0)):
        require(s.fields[i]==(offset,kind,0) and
                (w(s.buf+offset) if kind==5 else data[s.buf+offset])==value, f"d{i}")
    require(struct.unpack_from("<32I",data,s.buf+368)==(14,30,*range(20418,20424),*([0]*24))
            and struct.unpack_from("<7I",data,s.buf+508)==(14,5,20417,0,0,0,0), "plans")

    def events(idx):
        x = fp(0x7514c8+4*(idx-20000) if idx>=20000 else 0x74a8b8+4*idx)
        return [int(e) for e in re.findall(rb"/e(\d+):",fix[x:fix.index(0,x)].lower())]

    normal = [e for idx in range(20418,20424) for e in events(idx)]
    require([e for e in normal if e in (99,102,104,109,120,1501,1502,1503)]==
            [1501,1502,1503,120,120,99,104] and events(20423)[-2:]==[99,104] and
            events(20417)==[1301,1499,1302,1499,1303,1499,99,104] and
            events(297)==events(298)==[1], "held/skip/normal timeline")
    table = w(p(s.model))
    init, gate, poll = s.rule(1,5), s.rule(3), s.rule(4,2)
    play, fast, tail = s.rule(4,3), s.rule(6,2), s.rule(2,6)
    names = {init:"init",gate:"gate",poll:"poll",play:"play",fast:"fast",tail:"tail"}

    def span(base, at, *pairs):
        nodes(data, base+8*at, *pairs)
        for j,(k,x) in enumerate(pairs,at):
            if base in names and k in (0,1,2,3,4,11,12):
                samples.append(f"scalar({names[base]}+{j},{data[base+8*j+6]},{k},{x});")

    ray, world = 0x1a22d8, 0x1b5ad8
    require((gate,poll,play,fast)==(0xfc1af,0xfc72b,0xfcae7,0xfe8cf),"rule locations")
    span(init,1,(1,50),(11,3),(0,8),(4,69),(28,table+24))
    span(gate,0,(0,3),(1,6),(2,24),(11,6),(3,17),(11,3),(11,4),(0,8),(0,0),(2,24),(11,6),(1,27))
    span(gate,21,(4,84),(11,8))
    span(gate,27,(4,84),(11,7),(4,200),(11,7),(2,24),(11,6),(3,0))
    span(gate,42,(23,ray),(11,16),(12,0))
    span(gate,46,(1,4),(11,6),(23,ray))
    span(gate,80,(4,174),(12,14),(12,1),(2,24),(11,6),(4,174),(12,17),(12,1))
    span(gate,95,(2,12),(23,world),(11,21),(12,0))
    span(gate,130,(2,11),(11,44),(3,60))
    span(gate,140,(4,69),(28,table+36))
    span(poll,0,(0,1),(3,248),(2,12),(23,world),(11,42),(12,1188))
    span(poll,17,(11,10),(3,248),(2,12),(23,world),(11,42),(11,18))
    span(poll,65,(0,9),(0,1),(11,49))
    for at,jump in ((9,63),(71,116)):
        span(poll,at,(1,45),(14,0x19920c),(1,48),(11,44),(12,500))
        span(poll,jump,(4,69),(28,table+60))
    for n,bias,end in ((play,0,483),(fast,3,481)):
        span(n,13-bias,(3,158),(11,47))
        span(n,20-bias,(2,26),(11,17 if bias else 13),(11,41),(11,45))
        span(n,93-bias,(1,4),(11,46),(12,104),(0,8),(2,11),(11,48),(12,1))
        span(n,121-bias,(2,11),(2,12),(23,ray),(11,8),(12,0),(4,84),(11,6),
             (4,67),(23,ray),(28,0x2280c4c))
        span(n,133-bias,(4,174),(12,14),(12,0),(2,24),(11,6),(4,174),(12,17),(12,0))
        span(n,152-bias,(23,ray),(11,16),(12,1))
        span(n,362-bias,(4,6),(11,7),(11,46))
        span(n,end,(4,69),(28,table+12))
    span(proxy.rule(2),91,(1,4),(11,0),(12,99),(0,8),(4,139),(0,11))
    span(s.rule(2,2),25,(4,351),(2,12),(23,world),(11,42),(11,18),(12,1))
    span(s.rule(2,2),46,(4,85),(11,7))
    for i in (4,5,6):
        span(s.rule(2,i),4,(4,84),(11,i+10))
    hero = Script(fix,SimpleNamespace(std=0x2e4),fp(fp(0x2e4+12)+4))
    require(hero.fields[8]==(28,5,0) and hero.fields[16]==(515,0,0), "Ray lock")
    intel,reflex = fw(fp(hero.model)),fw(fp(hero.model+4))
    require(intel+9*12==0x2280c4c and fw(fp(hero.model+4)+4)==16, "I10")
    nodes(fix,hero.rule(10)+75*8,(1,4),(11,8),(12,0))
    macro = fp(fp(fp(hero.rule(10)+92*8)))
    for at,i,r in ((39,39,15),(47,2,4)):
        nodes(fix,macro+at*8,(4,71),(28,intel+(i-1)*12),(28,reflex+(r-1)*12))
    print("PASS installed GLob_20 #63 I3 F17/C27, cast, 20418..23 / 20417, E99/E104, I2 and Fix control")
    return "\n".join(samples)+"\n"


def checks():
    for tree in ("patched","client"):
        src = SOURCE.parent/tree/"Rayman2.exe/src"
        if (src/"oso_glob20_movie.h").exists():
            require((src/"oso_glob20_movie.h").read_bytes()==(HERE/"oso_glob20_movie.h").read_bytes(),tree)
            edits = {x:x.read_bytes() for x in (src/"AI").glob("*.c")}
        else:
            edits = overlay(src)
        for name,unit in (("range","Function"),("ground","Cond"),("compare","Cond"),("button","Cond"),
                          ("active","Procedur"),("event","Intell"),("signal","Procedur")):
            require(edits[src/"AI"/(unit+".c")].count(("oso_g20_"+name+"(").encode())==2, name)
    for track in (4,6):
        for control in (2,39):
            start = ("VISIT 1 GLob_20\nEDGE 2 GLob_20 63 35 47 0 1 3\n"
                     "EDGE 25 GLob_20 63 35 47 0 3 4\nAUTO 25 SCENE 63 25\n")
            jump = "EDGE 80 GLob_20 63 35 47 0 4 6\n" if track==6 else ""
            hand = (f"EDGE 90 GLob_20 1 0 0 0 2 10\nEDGE 90 GLob_20 63 35 47 0 {track} 2\n"
                    f"EDGE 90 GLob_20 1 0 0 0 10 {control}\n")
            receipt = f"G20_RETURN 91 25 {track} {control}\n"
            end = "AUTO 91 END_SCENE 63 25\n"
            raw = start+jump+hand+receipt+end
            require(compile_events([raw.encode()])[1]["visits"][0]["automatic"]==2,"AUTO pair")
            if control == 2:
                landing = raw.replace("0 10 2\n", "0 10 3\nEDGE 90 GLob_20 1 0 0 1 4 3\n"
                                      "EDGE 91 GLob_20 1 0 0 0 3 41\nEDGE 91 GLob_20 1 0 0 1 3 1\n"
                                      "EDGE 91 GLob_20 1 0 0 0 41 2\nEDGE 91 GLob_20 1 0 0 1 1 4\n")
                require(compile_events([landing.encode()])[1]["visits"][0]["automatic"]==2,"landing")
                for bad in (landing.replace("EDGE 91 GLob_20 1 0 0 1 3 1\n", ""),
                            landing.replace("EDGE 91", "EDGE 90"), landing.replace("1 1 4\n", "1 1 3\n"),
                            landing.replace("0 41 2\n", "0 10 2\n")):
                    try:
                        parse_trace(bad.encode())
                    except ValueError:
                        continue
                    raise AssertionError(bad)
            for bad in (raw.replace("35 47","35 48"),raw.replace("0 1 3","0 1 5"),
                        raw.replace("0 3 4","0 5 4"),raw.replace(hand,""),raw.replace(receipt,""),
                        raw.replace(receipt,f"G20_RETURN 91 25 {10-track} {control}\n"),
                        raw.replace("0 2 10","0 2 11"),raw.replace(end,end.replace("25","26")),
                        raw.replace(end,""),raw.replace("GLob_20","GLob_10")):
                try:
                    parse_trace(bad.encode())
                except ValueError:
                    continue
                raise AssertionError(bad)
    for level,actor,token,ok in (("GLob_20",63,25,True),("GLob_10",63,25,False),
                                 ("GLob_20",74,25,False),("GLob_20",63,24,False)):
        votes = SceneVotes()
        route = SimpleNamespace(record=f"LEVEL 10 {level}".encode())
        votes.observe(b"SCENE",25,b"SCENE 25 25",route)
        votes.observe(b"MOVIE",25,f"MOVIE 25 {token} {actor} 25".encode(),route)
        require(bool(votes.movie)==ok,"wrong relay gate")
    votes.audience = ((1,1),(2,12))
    votes.approved = "25 25 GLob_20 3 1 2 0 0"
    require(votes.bound_vote()==votes.approved+" 1 12 0 0","socket proof")
    print("PASS both hook trees, exact AUTO traces, paired MOVIE and socket proof")


def fragments():
    temple = (SOURCE/"oso_temple_movie.h").read_text(encoding="utf-8")
    readers = temple[temple.index("static AI_tdstNodeInterpret *oso_tm_rule("):temple.index("/* A cursor alone")]
    campaign = (SOURCE/"oso_campaign.h").read_text(encoding="utf-8")
    votes = campaign[campaign.index("static unsigned long oso_last_campaign_tick;"):
                     campaign.index("static void oso_campaign_wipe(")]
    votes += campaign[campaign.index("static int oso_same_audience("):campaign.index("/* Submap suffixes")]
    morb = (SOURCE/"oso_morb_change.h").read_text(encoding="utf-8")
    visitor = morb[morb.index("static HIE_tdstSuperObject *oso_morb_hero("):morb.index("static float oso_morb_square(")]
    return types()+readers, votes, visitor


def main():
    samples = installed()
    checks()
    readers, votes, visitor = fragments()
    if sys.argv[1:]==["--profile"]:
        return
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        for name,text in (("types",readers),("votes",votes),("visitor",visitor),("nodes",samples)):
            (work/("g20_"+name+".inc")).write_text(text,encoding="utf-8")
        subprocess.run(["cl","/nologo","/std:c11","/W3","/WX","/utf-8","/I.", "/I"+str(SOURCE),
                        "/I"+str(SOURCE.parent/"actors"),str(HERE/"test_glob20_movie.c")],cwd=work,check=True)
        subprocess.run([str(work/"test_glob20_movie.exe")],cwd=work,check=True)


if __name__=="__main__":
    main()
