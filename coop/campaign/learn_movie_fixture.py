"""Read installed Learn/Fix and run isolated callbacks. MSVC x86, python -B -m campaign.learn_movie_fixture."""
from pathlib import Path
import re
import struct
import subprocess
import tempfile
from types import SimpleNamespace

from campaign.compile_events import compile_events, parse_trace
from campaign.jano_choice_profiles import fixed
from campaign.temple_movie_fixture import SOURCE, types
from campaign.vulca_movie_install import overlay
from net.server import SceneVotes, NO_SKIP
from qa.first_cage import cage_readers
from qa.grapple_script import KNOWN, read_level, require
from qa.mask_profiles import levels, nodes
from world.lum_inventory import actors, Script

HERE = Path(__file__).resolve().parent
NAME = "Learn_10/Learn_10.sna"
DIGEST = "be385731b944918920719a1cf2df43db1e62904419e321408cedd057a7ea6b16"


def installed():
    root = levels()
    fix = read_level(root, "Fix.sna")
    data = read_level(root, NAME, {NAME: DIGEST})
    print("PC Fix", KNOWN["Fix.sna"], "Learn_10", DIGEST)
    ray = fixed(fix)
    fw, fp = cage_readers(fix)
    w, p = cage_readers(data)
    roster, labels = actors(data)
    by_id = {a.uid:a for a in roster}
    handles = {uid:w(a.std+12) for uid,a in by_id.items()}
    header = (HERE/"oso_learn_movie.h").read_text(encoding="ascii")
    for uid, family, model, name in (
            (48,20,28,"SUN_THX_BlaBla_BB_GBX"), (50,21,30,"SUN_3B_Gbx_THX01"),
            (51,20,29,"SUN_THX_3B_Globox"), (53,22,31,"SUN_RayDummy_Gbx")):
        a = by_id[uid]
        require((a.family,a.model,a.name)==(family,model,name) and f'"{name}"' in header, name)
    s, proxy, speaker = (Script(data, by_id[i]) for i in (51,53,48))
    require(labels[29]=="OLD_THX" and s.table==0xf6e1b and all(
        Script(data,by_id[i]).table==s.table for i in (49,57,67,68,69)), "shared table")
    require([(len(x.fields),x.size) for x in (s,proxy,speaker)]==
            [(120,4147),(16,88),(15,1026)], "layout")
    require([data[s.table+12*i+8] for i in range(9)]==[4,6,1,6,2,1,0,5,1],"rule counts")
    wp = p(s.buf+88)
    bits = struct.unpack_from("<4I",data,wp)
    require(wp==0x1296af and ",".join(hex(x) for x in bits) in header and
            p(proxy.buf+4)==wp and p(proxy.buf+8)==p(s.buf+2616)==0x12958f and
            w(proxy.buf+20)==handles[51], "proxy waypoints")
    require(struct.unpack_from("<22I",data,s.buf)==(9,20,handles[50],*([0]*19)) and
            struct.unpack_from("<3I",data,s.buf+96)==(ray,handles[53],handles[48]), "cast")
    exit_bits = ",".join(hex(x) for x in struct.unpack_from("<4I",data,0x12958f))
    require(exit_bits in header,"E97 waypoint")
    samples = ["static const uint32_t point[]={"+",".join(hex(x) for x in bits)+"};",
               "static uint32_t end[]={"+exit_bits+"};"]
    for i,at,kind,value in ((6,108,7,4.5),(7,4146,0,1),(11,4144,0,1),(12,4143,0,0),
                            (14,4141,2,10),(47,4139,2,0),(49,2384,5,1092),
                            (83,4128,2,0),(92,4119,0,1),(93,2512,5,0),(96,2520,5,0),
                            (110,2608,5,0),(115,4113,0,0),(119,4112,0,0)):
        require(s.fields[i]==(at,kind,0) and
                struct.unpack_from("<"+{0:"B",2:"B",7:"f"}.get(kind,"I"),data,s.buf+at)[0]==value,
                f"d{i}")
        samples.append(f"field({i},{at},{kind},{w(s.buf+at) if kind in (5,7) else value});")
    require(struct.unpack_from("<12I",data,s.buf+120)==(14,40,*range(20113,20123)) and
            struct.unpack_from("<7I",data,s.buf+2356)==(14,5,20112,0,0,0,0) and
            struct.unpack_from("<18I",data,speaker.buf)==(14,40,*range(34,50)), "plans")

    def events(idx):
        x = fp(0x7514c8+4*(idx-20000) if idx>=20000 else 0x74a8b8+4*idx)
        return [int(v) for v in re.findall(rb"/e(\d+):",fix[x:fix.index(0,x)].lower())]

    normal = [e for i in range(20113,20123) for e in events(i)]
    require(not any(5 in events(i) for i in range(34,50)) and 102 not in normal and
            [e for e in normal if e in (97,98,99,104)]==[97,98,99,104] and
            events(20122)[-2:]==[99,104] and
            events(20112)==[1301,1406,97,100,206,700,852,803,103,104], "timed tracks")
    print("#51 20/29 @1296af <4.5 ground -> #53, #50, #48; 20113..20122 E99/E104; 20112 E97/E104")
    startup = Script(data,by_id[17]).rule(1)
    nodes(data,startup+12*8,(0,0),(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1133),(0,8))
    nodes(data,startup+53*8,(0,0),(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1095),(0,8),
          (4,139),(23,w(p(by_id[51].std+12)+4)),(0,9))
    babies = Script(data,by_id[50],p(p(by_id[50].std+12)+4))
    nodes(data,babies.rule(1)+14*8,(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1092))
    print("#17 I1r1 1133 && 1095 -> P139 #51; #50 reads 1092")
    table = w(p(s.model))
    names = {s.rule(3):"gate",s.rule(5):"turn",s.rule(4,2):"poll",s.rule(4,3):"normal",s.rule(8,2):"skip"}

    def span(base, at, *pairs):
        nodes(data,base+8*at,*pairs)
        for j,(k,x) in enumerate(pairs,at):
            if base in names and k in (0,1,2,3,4,11,12):
                samples.append(f"scalar({names[base]}+{j},{data[base+8*j+6]},{k},{x});")

    span(s.rule(1,4),18,(4,69),(28,table+24))
    span(s.rule(3),1,(1,6),(2,24),(11,3),(3,17),(11,1),(11,6))
    span(s.rule(3),46,(0,0),(1,0),(1,2),(11,12),(2,24),(11,3),(1,27))
    span(s.rule(3),63,(4,84),(11,4))
    span(s.rule(3),79,(23,0x1a22d8))
    span(s.rule(3),93,(4,174),(12,14),(12,1),(2,24),(11,3),(4,174),(12,17),(12,1))
    span(s.rule(3),131,(4,6),(11,4),(12,3))
    span(s.rule(3),140,(4,69),(28,table+48))
    span(s.rule(5),67,(4,6),(11,4),(12,1),(2,11),(11,92),(12,0))
    span(s.rule(5),84,(4,200),(11,4),(3,18),(11,1))
    span(s.rule(5),114,(2,12),(23,0x1b5ad8),(11,21),(12,0))
    span(s.rule(5),128,(4,69),(28,table+36))
    poll = s.rule(4,2)
    span(poll,0,(0,1),(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1188))
    span(poll,13,(3,248),(2,12),(23,0x1b5ad8),(11,42),(11,49),(11,11))
    span(poll,100,(0,9),(0,1),(11,119),(0,8),(0,0),(1,0))
    span(poll,108,(1,48),(11,93),(12,1000))
    for at,jump in ((8,98),(106,263)):
        span(poll,at,(1,45),(14,0x19920c))
        span(poll,jump,(4,69),(28,table+84))
    for via,rule,bias,end in ((4,3,0,938),(8,2,28,913)):
        n = s.rule(via,rule)
        for at in ([25,38] if via==4 else [10]):
            span(n,at,(3,158),(11,97))
            span(n,at+6,(2,26),(11,15 if via==4 else 48),(11,83),(11,95))
        span(n,810-bias,(4,6),(11,4),(11,96))
        span(n,158-bias,(1,4),(11,96),(12,104))
        span(n,172-bias,(2,11),(11,110),(12,1))
        span(n,201-bias,(2,11),(2,12),(23,0x1a22d8),(11,8),(12,0))
        span(n,217-bias,(4,84),(11,3),(4,67),(23,0x1a22d8),(28,0x2280c4c),
             (4,68),(23,0x1a22d8),(28,0x229023c))
        span(n,227-bias,(4,174),(12,14),(12,0),(2,24),(11,3),(4,174),(12,17),(12,0))
        span(n,end,(4,69),(28,table+12))
    span(s.rule(2),15,(4,351),(2,12),(23,0x1b5ad8),(11,42),(11,49),(12,1))
    span(proxy.rule(2),549,(1,4),(11,0),(12,97),(0,8))
    span(proxy.rule(2),557,(4,200),(0,11),(3,18),(11,2))
    span(proxy.rule(2),584,(1,4),(11,0),(12,99),(0,8),(4,139),(0,11))
    hero = Script(fix,SimpleNamespace(std=0x2e4),fp(fp(0x2e4+12)+4))
    intel,reflex = fw(fp(hero.model)),fw(fp(hero.model+4))
    require((intel+9*12,reflex+13*12)==(0x2280c4c,0x229023c),"I10/R14")
    nodes(fix,hero.rule(10)+75*8,(1,4),(11,8),(12,0))
    macro = fp(fp(fp(hero.rule(10)+92*8)))
    for at,i,r in ((39,39,15),(47,2,4)):
        nodes(fix,macro+at*8,(4,71),(28,intel+(i-1)*12),(28,reflex+(r-1)*12))
    print("I3r1 -> I5r1 -> I4; Enter 1092 or 1188 + 1000ms -> I8; I4r3/I8r2 -> I2, Fix I10/R14 -> I2/R4 or I39/R15")
    return "\n".join(samples)+"\n"


def traces():
    for via in (4,8):
        for i,r in ((2,4),(39,15)):
            arm = "VISIT 1 Learn_10\nEDGE 3 Learn_10 51 20 29 0 1 3\nEDGE 7 Learn_10 51 20 29 0 3 5\n"
            start = "EDGE 27 Learn_10 51 20 29 0 5 4\nAUTO 27 SCENE 51 97\n"
            skip = "EDGE 30 Learn_10 51 20 29 0 4 8\n" if via==8 else ""
            hand = ("EDGE 40 Learn_10 1 0 0 0 2 10\nEDGE 40 Learn_10 1 0 0 1 4 14\n"
                    f"EDGE 40 Learn_10 51 20 29 0 {via} 2\n")
            back = f"EDGE 41 Learn_10 1 0 0 0 10 {i}\nEDGE 41 Learn_10 1 0 0 1 14 {r}\n"
            end = "AUTO 41 END_SCENE 51 97\n"
            raw = arm+start+skip+hand+back+end
            require(compile_events([raw.encode()])[1]["visits"][0]["automatic"]==2,"AUTO pair")
            for bad in (start+skip+hand+back+end,raw.replace("3 5\n","3 4\n"),
                        raw.replace("20 29","20 28"),raw.replace("0 5 4","0 6 4"),
                        raw.replace(f"0 {via} 2",f"0 {12-via} 2"),raw.replace("1 4 14","1 4 13"),
                        raw.replace(back,"").replace("AUTO 41","AUTO 40"),raw.replace("1 14 ","1 13 "),
                        raw.replace("END_SCENE 51 97","END_SCENE 51 98")):
                try:
                    parse_trace(bad.encode())
                except ValueError:
                    continue
                raise AssertionError(bad)
    print("PASS exact AUTO pairs and malformed handbacks")


def relay():
    votes = SceneVotes()
    route = SimpleNamespace(first=1,record=b"LEVEL 1 Learn_10")
    seats = SimpleNamespace(identities=(1,2,0,0),snapshot=lambda:SimpleNamespace(ready=3))
    peers = {}
    for i in (1,2):
        peers[i] = SimpleNamespace(peers=peers,seats=seats,slot=i,scenes=True,level_record=route.record,
                                   lease=SimpleNamespace(generation=i),sent_scene_tick=100,
                                   link=SimpleNamespace(is_closing=lambda:False))
    votes.refresh(peers,seats)
    for tick in (97,98):
        votes.observe(b"SCENE",tick,b"SCENE %d 97"%tick,route)
        votes.observe(b"MOVIE",tick,b"MOVIE %d 97 51 97"%tick,route)
        votes.observe(b"STATE",tick,b"",route)
        votes.observe(b"WORLD",tick,b"",route)
        for i in (1,1):
            votes.vote(peers[i],tick,97)
        votes.vote(peers[2],tick,96)
        require(votes.marker(peers,seats,route)==NO_SKIP and not votes.bound_vote(),"missing voter")
        votes.vote(peers[2],tick,97)
        require(votes.marker(peers,seats,route)==f"{tick} 97 Learn_10 3 1 2 0 0" and
                votes.bound_vote()==votes.approved+f" 1 {tick-95} 0 0","fresh proof")
        peers[2].lease.generation += 1
        require(votes.marker(peers,seats,route)==NO_SKIP and not votes.bound_vote(),"reserved resume")
    for actor,token in ((49,99),(57,99),(67,99),(51,98)):
        votes.observe(b"SCENE",99,b"SCENE 99 99",route)
        votes.observe(b"MOVIE",99,b"MOVIE 99 %d %d 99"%(token,actor),route)
        votes.observe(b"STATE",99,b"",route)
        votes.observe(b"WORLD",99,b"",route)
        require(bool(votes.movie)==(actor in (57,67)),"other movie admission")
        for peer in peers.values():
            votes.vote(peer,99,99)
        marker = "99 99 Learn_10 3 1 2 0 0"
        proof = marker + " 1 4 0 0" if actor in (57,67) else None
        require(votes.marker(peers,seats,route)==marker and votes.bound_vote()==proof,
                "only paired rescue dialogue may bind the current audience")
        votes.movie = None
    print("PASS relay: paired #51/#57/#67, duplicate, stale, missing, same-owner rotation, fresh unanimous proof")


def hooks():
    for tree in ("patched","client"):
        src = SOURCE.parent/tree/"Rayman2.exe/src"
        units = ("Function","Cond","Procedur","Intell")
        current = {name:(src/"AI"/(name+".c")).read_bytes() for name in units}
        if (src/"oso_learn_movie.h").exists():
            require((src/"oso_learn_movie.h").read_bytes()==(HERE/"oso_learn_movie.h").read_bytes(),tree)
        else:
            edits = overlay(src,learn_only=True)
            for name,raw in current.items():
                current[name] = edits[src/"AI"/(name+".c")]
                require(b"".join(line for line in current[name].splitlines(True)
                                 if b"oso_lm_" not in line)==raw,"other hooks changed")
        for unit,hook in (("Cond","button"),("Cond","ground"),("Function","range"),
                          ("Procedur","signal"),("Intell","event")):
            require(current[unit].count(("oso_lm_"+hook+"(").encode())==2,hook)
        print("PASS",tree,"overlay")


def fixture():
    samples = installed()
    traces()
    relay()
    temple = (SOURCE/"oso_temple_movie.h").read_text(encoding="utf-8")
    readers = temple[temple.index("static AI_tdstNodeInterpret *oso_tm_rule("):temple.index("/* A cursor alone")]
    campaign = (SOURCE/"oso_campaign.h").read_text(encoding="utf-8")
    votes = campaign[campaign.index("static unsigned long oso_last_campaign_tick;"):
                     campaign.index("static void oso_campaign_wipe(")]
    votes += campaign[campaign.index("static int oso_same_audience("):campaign.index("/* Submap suffixes")]
    director = (HERE/"oso_director.h").read_text(encoding="utf-8")
    net = (HERE.parent/"oso_net.c").read_text(encoding="utf-8")
    vehicle = (SOURCE.parent/"net/oso_vehicle.h").read_text(encoding="utf-8")
    header = (HERE.parent/"oso_net.h").read_text(encoding="utf-8")
    wire = header[header.index("typedef struct { uint32_t actor,pose;"):header.index("unsigned oso_movie_pose(")]
    wire += director[director.index("void oso_publish_movie("):director.index("static unsigned long oso_token(void)\n{")]
    wire += vehicle[vehicle.index("static inline int oso_vehicle_uint("):vehicle.index("/* One-based personal ID")]
    wire += net[net.index("typedef struct { uint32_t tick,token,actor,start,driver,row;"):
                net.index("static void clear_movies(")]
    wire += net[net.index("static int read_movie("):net.index("static int movie_source(")]
    wire += net[net.index("int oso_write_movie("):net.index("unsigned long oso_upper_movie_candidate(")]
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        hooks()
        (work/"lm_types.h").write_text(types()+readers,encoding="utf-8")
        (work/"lm_votes.h").write_text(votes,encoding="utf-8")
        (work/"lm_wire.h").write_text(wire,encoding="utf-8")
        (work/"lm_nodes.inc").write_text(samples,encoding="ascii")
        subprocess.run(["cl","/nologo","/std:c11","/W3","/WX","/utf-8","/I.","/I",SOURCE,
                        "/I",SOURCE.parent/"actors",HERE/"test_learn_movie.c"],cwd=work,check=True)
        subprocess.run([work/"test_learn_movie.exe"],cwd=work,check=True)


if __name__=="__main__":
    fixture()
