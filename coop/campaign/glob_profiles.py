"""python -B -m campaign.glob_profiles. --emit writes only signatures beside this script."""
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes, destination
from qa.ski_profiles import Script, node
from qa.unlock_profiles import fixed_script, glob_script, DIGESTS
from campaign import staged_profiles as staged

NAME = "GLob_10/GLob_10.sna"
# StandardGame, family, model, name, I count, DSG count and bytes.
CAST = {
    23: (0x5335,16,22,"ZOR_InterrupteurLibereGolmon",7,8,23),
    25: (0x5edd,17,24,"ZOR_Mat",4,11,35),
    27: (0x6765,19,26,"CCC_PlantePlatfVersMat",4,5,17),
    28: (0x70bd,20,27,"CCC_FlammeGlobboxEteind",4,4,16),
    29: (0x76e5,18,28,"CCC_PeurPontEnFlammes",3,4,16),
    30: (0x7901,18,29,"CCC_FightingableInterrupteurDebut",8,8,29),
    31: (0x7b21,21,30,"ARG_SimpleSbire_Debut",6,6,29),
    32: (0xa515,21,30,"ARG_SimpleSbire_Feu",6,6,29),
    35: (0xb3b5,24,33,"CCC_Globbox",17,27,130),
    36: (0xcdf9,25,34,"ZOR_CageAGolmon",5,8,45),
    38: (0xdb9d,26,36,"GRP_JEZ_PorteLaser_I1",7,6,21),
    46: (0xf079,27,39,"GRP_Fin_Glob_10_I1",3,3,12),
    73: (0x12eb1,31,46,"SDZ_BlaBla",3,15,1026),
    74: (0x13151,31,47,"SDZ_THX",9,120,4147),
    75: (0x13361,32,48,"SDZ_Glob_Cine",2,2,5),
    79: (0x15471,34,50,"SDZ_LumsCine",0,0,0),
    82: (0x15ec9,35,51,"DS1_STH_teleport_I1",6,13,166),
}
# Native rule starts, signed behavior (negative = reflex), one-based rule.
# No replacement of damaging collider sites (28,38), P139 cleanup or enemy AI.
SITES = {
    27: [(2,1,0xe3fd3)],
    28: [(2,1,0xe45fb)],
    29: [(2,1,0xe4d3b)],
    30: [(2,1,0xe52ef)],
    35: [(1,1,0xe9913),(2,1,0xe9a97),(2,4,0xe9c33),(2,5,0xea087),
         (3,2,0xeac07),(3,3,0xeacc3),(4,2,0xeb06f),(4,5,0xeb28b),
         (12,1,0xed82b),(14,1,0xee14b),(16,1,0xee2db),(17,2,0xee643)],
    38: [(2,1,0xeff1b),(3,1,0xeff93),(-2,1,0xf0bdf)],
    46: [(2,1,0xf433b),(3,1,0xf4417)],
    74: [(6,1,0x105d9f),(4,3,0x1027f3)],
    75: [(2,1,0x10a60b)],
}
# Separate from fixed-actor dispatch: a template's personal type is not
# the generated actor's identity. Only the I4 rain path is in scope.
FLOWER = (0xe40eb, 0xd76ef)
# Shared #31/#32 attack predicates, outside the puzzle dispatch table.
ATTACK = ((2,2,0xe5d0b),(6,1,0xe6c17))


def flower(data, plant):
    w,p = cage_readers(data)
    spawn,wait = FLOWER
    require(plant.rule(4)==spawn and data[plant.table+44]==1 and not w(plant.table+40),
            "plant I4r1")
    nodes(data,spawn+10*8,(2,11),(11,4),(3,66),(23,0x7e50b38),(2,16),(3,1))
    template = p(spawn+13*8)
    require(template==0xc19 and p(template+4)==0xd71 and
            struct.unpack_from("<3I",data,0xd71)==(11,11,11) and
            data.startswith(b"ALW_Fleur\0",0xd71+80), "Always template")
    m = p(p(template+12))
    intel = p(p(m))
    table = p(intel)
    schema = p(p(p(m+12)))
    require(w(p(m+4))==w(m) and w(p(m+12))==w(m)+8 and w(intel+4)==8 and
            p(p(table+24))==wait and data[table+32]==1 and
            not w(table+28) and w(schema+8)==60 and data[schema+12]==9, "flower I3r1")
    for i,layout in enumerate(((0,8),(4,8),(8,11),(20,11),(32,11),(44,7),(48,7),(52,7),(56,5))):
        require(struct.unpack_from("<II",data,p(schema+4)+16*i)==layout, f"flower d{i}")
    plant.field(4,12,9)
    for i,wp in enumerate((0x118b87,0x118b9f)):
        plant.field(i+1,4*(i+1),8)
        require(all(p(p(plant.mem+slot)+4*(i+1))==wp for slot in (4,8)), "flower endpoint")
        nodes(data,spawn+(24+7*i)*8,(2,11),(2,12),(2,25),(35,w(m)),(11,4),(11,i),(11,i+1))
    nodes(data,spawn+46*8,(4,69),(28,plant.target(3)))
    nodes(data,wait+23*8,(0,0),(2,24),(23,0x1a22d8),(1,104),(0,11),(0,8))
    nodes(data,wait+31*8,(1,48),(11,8),(12,1500),(1,7),(11,6),(13,0x432a0000))
    nodes(data,wait+56*8,(4,69),(28,w(intel)+12),(0,9),(2,11),(11,8),(3,60))


def verify(base, emit=False):
    fix = read_level(base, "Fix.sna")
    fixed_script(fix)
    fw, fp = cage_readers(fix)
    refs = staged.fixed(fix)
    hero = Script(fix,(0x2e4,1,0,0,"Rayman"),46,523,115)
    hero.field(78,502,0)
    nodes(fix,0x6c51ad,(0,2),(1,66),(0,8),(0,1),(1,0),(11,78),(1,6),
          (3,205),(12,50),(0,8),(2,11),(11,78),(12,1))
    r4 = fw(fp(hero.model+4))+36
    require(r4 == 0x22901c4 and refs["ST_HERO"] == 0x1a22d8 and
            fw(0x2e4+12) == 0x21515a0, "Ray wrapper or R4")
    def text(index):
        pos = fp(0x7514c8+4*(index-20000) if index>=20000 else 0x74a8b8+4*index)
        return bytes(fix[pos:fix.index(0,pos)]).lower()
    require([i for i in range(250,260) if b"/e5:" in text(i)] == [257,258] and
            all(text(i).endswith(b"/e5:/e4:/e1:") for i in (257,258)) and
            [text(i).count(b"/e120:") for i in range(20346,20354)] == [1,1,3,1,1,0,2,1] and
            text(20352).count(b"/e102:")==2 and b"/e1301:/e1408:" in text(20353)
            and b"/e1499:" in text(20353), "English plan or holds")
    require(fw(0x6d23d1)+21*24+8==0x199224, "Space input")
    data = read_level(base,NAME,DIGESTS)
    glob_script(data)
    w,p = cage_readers(data)
    s = {}
    out = ["/* glob_profiles.py: actor schema and normalized rule signatures, PC x86. */",
           "static const OsoGlobActor oso_glob_actors[]={"]
    for uid,(st,fam,model,name,count,num,size) in CAST.items():
        require(data.startswith(name.encode()+b"\0",st+80) and
                struct.unpack_from("<3I",data,st)==(fam,model,uid-1), f"actor {uid}")
        if count:
            s[uid]=Script(data,(st,uid,fam,model,name),count,size,num)
        out.append(f'    {{{uid},{fam},{model},"{name}",{count},{num},{size}}},')
    out += ["};","static const OsoGlobSite oso_glob_sites[]={"]
    def at(uid,i,r,k,*expect):
        nodes(data,s[uid].rule(i,r)+8*k,*expect)
    def buf(uid,slot):
        return p(s[uid].mem+slot)
    for uid,index,offset,kind in [(74,65,2444,9),(74,83,4128,2),(74,49,2384,5),(74,96,2520,5),
                                  (73,8,1025,2),(73,9,1024,0),(75,0,4,2)]:
        require(struct.unpack_from("<II",data,s[uid].fields+index*16)==(offset,kind),
                f"field {uid} d{index}")
    for slot in (4,8):
        for uid,index,other in [(36,1,23),(35,2,36),(30,2,23),(30,4,31),(30,6,35),
                                (27,0,35),(28,0,35),(29,0,35),(29,1,32),(38,0,35),
                                (46,0,32),(46,1,74),(46,2,82),(74,2,46),(74,5,73),(75,1,35)]:
            field=s[uid].fields+index*16
            require(w(field+4)==9 and w(buf(uid,slot)+w(field))==w(CAST[other][0]+12),
                    f"link {uid} d{index} -> {other}")
        b=buf(74,slot)
        require(w(b+96)==0x21515a0 and not w(b+100) and
                struct.unpack_from("<4I",data,b)==(9,20,w(0x13361+12),w(0x15471+12))
                and data[b+4141]==8 and list(struct.unpack_from("<8I",data,b+128))==list(range(20346,20354))
                and list(struct.unpack_from("<10I",data,buf(73,slot)+8))==list(range(250,260)),
                "THX cast/timeline or captions")
        require(w(buf(35,slot)) and w(buf(35,slot)+4) and
                w(buf(36,slot))==958 and w(buf(23,slot)+4)==1 and
                w(buf(31,slot))==0x41f00000 and
                struct.unpack_from("<ff",data,buf(30,slot))==(5.5,5.5) and
                data[buf(30,slot)+28]==1 and w(0x15ec9+36)&65536, "switch mode/NoAI")
    # Scheduling only: do not put the mast in the operand dispatch table.
    # I1r2 freezes unseen AI. I4 clears the freeze on a native hit. At
    # the end of I2 it is set again *before* I3 can restore the link.
    s[25].field(6,34,0)
    s[25].field(10,32,0)
    for slot in (4,8):
        b=buf(25,slot)
        require(not data[b+34] and not data[b+32] and
                p(b+20)==p(buf(35,slot))==0x118d4f and
                (p(b+12),p(b+16))==(0x11880f,0x118af7), "mast escort link")
    link=((3,141),(11,5),(11,3),(11,4))
    at(25,1,2,8,(4,174),(12,13),(12,1))
    at(25,1,3,0,(0,1),(11,10),(0,8),(0,1),(11,6),(0,8),(2,11),(11,9),*link,(37,0),(12,1))
    at(25,1,3,21,(4,69),(28,s[25].target(4)))
    at(25,4,1,0,(0,0),(1,1),(1,66),(1,75),(12,28),(0,8))
    at(25,4,1,24,(4,174),(12,13),(12,0))
    at(25,4,1,33,(4,69),(28,s[25].target(2)))
    at(25,2,1,132,(4,174),(12,13),(12,1),(4,88),(12,1),(4,69),(28,s[25].target(3)))
    at(25,3,1,0,(2,11),(11,10),(12,1))
    at(25,3,1,12,(0,1),(11,6),(0,8),(2,11),(11,9),*link,(37,16),(12,1))
    at(30,2,1,0,(0,1),(1,49),(11,4),(0,8),(0,0),(1,6),(3,3),(0,12),(11,0))
    at(30,2,1,19,(2,24),(11,2),(4,174),(12,15),(12,1),(2,24),(11,2),(4,174),(12,6),(12,1))
    at(23,5,1,0,(0,0),(1,66),(0,8))
    at(23,5,1,7,(4,174),(12,28),(12,1))
    at(36,2,1,1,(2,24),(11,1),(1,75),(12,28))
    at(36,2,1,11,(4,69),(28,s[36].target(4)))
    at(36,4,1,8,(4,174),(12,28),(12,1),(4,351),(2,12),(23,0x1b5ad8),(11,42),(11,0),(12,1))
    at(35,1,1,5,(2,24),(11,2),(1,75),(12,28))
    at(35,1,1,42,(4,69),(28,s[35].target(2)))
    nodes(data,s[32].macro(2),(0,0),(1,66),(0,8))
    nodes(data,s[32].macro(2)+37*8,(4,71),(28,s[32].target(5)))
    for uid in (31,32):
        for phase,rule,start in ATTACK:
            require(s[uid].rule(phase,rule)==start and data[s[uid].table+12*(phase-1)+8]==3,
                    "guard attack rule")
            at(uid,phase,rule,5 if phase==2 else 6,
               (1,4),(2,12),(23,0x1a22d8),(11,78),(12,0),(0,8))
        at(uid,2,2,75,(11,1),(0,12))
        at(uid,6,1,12,(4,70),(28,w(p(s[uid].model+4))+12))
        require(s[uid].rule(5,3)==0xe6beb,"guard retirement site")
        at(uid,5,3,0,(4,139),(0,11))
    at(46,1,1,1,(3,248),(2,12),(23,0x1b5ad8),(11,42),(12,1143),(0,8),(4,139),(11,1),
       (4,69),(28,s[46].target(2)),(0,9),(4,69),(28,s[46].target(3)))
    for i in (2,3):
        at(46,i,1,2,(1,6),(3,3),(23,0x1a22d8),(13,0x41a00000),(1,69),(23,0x1a22d8),(28,r4))
        at(46,i,1,10 if i==3 else 13,(0,1),(1,49),(11,0),(0,8),(4,174),(12,28),(12,1))
    at(46,2,1,20,(2,24),(11,2),(4,174),(12,17),(12,0))
    at(74,6,1,0,(0,0),(2,24),(11,2),(1,75),(12,28))
    at(74,6,1,7,(2,24),(23,0x1a22d8),(1,78),(37,1))
    at(74,6,1,104,(2,24),(11,3),(4,174),(12,14),(12,1),(2,24),(11,3),(4,174),(12,17),(12,1))
    at(74,6,1,157,(4,69),(28,s[74].target(4)))
    at(74,4,3,835,(11,65),(2,26),(11,0),(11,84))
    at(74,4,3,864,(2,6),(11,96),(12,1400),(4,6),(11,65),(11,96))
    at(74,4,3,1037,(2,24),(11,3),(4,174),(12,14),(12,0),(2,24),(11,3),(4,174),(12,17),(12,0))
    at(74,2,6,12,(2,24),(11,2),(4,174),(12,28),(12,0))
    at(73,3,1,37,(1,44),(14,0x199224),(0,8),(2,11),(11,9),(12,0))
    at(75,2,1,0,(2,11),(11,0),(3,46),(0,11))
    at(75,2,1,21,(4,139),(11,1))
    at(75,2,1,107,(4,1),(23,0x1a22d8),(3,43),(23,0x1a22d8),(4,86))
    destination(data,p,0x10a60b+112*8,"glob_20")
    flower(data,s[27])
    for uid,sites in [*SITES.items(), (0,[(4,1,FLOWER[0]),(3,1,FLOWER[1])]), (31,ATTACK)]:
        if not uid:
            out += ["};","static const OsoGlobSite oso_glob_flowers[]={"]
        elif sites is ATTACK:
            out += ["};","static const OsoGlobSite oso_glob_attacks[]={"]
        for phase,rule,start in sites:
            count=1
            if uid:
                ai=p(s[uid].model+(4 if phase<0 else 0))
                c=p(ai)+(abs(phase)-1)*12
                count=data[c+8]
                require(rule<=count and p(p(c)+4*(rule-1))==start, "wrong rule start")
                require(bool(w(c+4))==(uid==35 and phase==17),"unexpected parallel schedule")
                if w(c+4):
                    require(p(p(c+4))==0xee3f3,"Globox I17 schedule")
                    nodes(data,0xee3f3,(5,0),(12,1000),(4,341),(12,8))
            sig=2166136261
            length=0
            xy=0
            while True:
                depth,tag,arg=node(data,start+8*length)
                if not depth:
                    require(tag==8,"end of rule")
                    break
                # Normalize pointer operands, retaining exact Ray identity.
                value=arg if tag in (0,1,2,3,4,5,9,11,12,13) else int(tag==23 and arg==0x1a22d8)
                if (tag,arg)==(0,12) and length and node(data,start+8*(length-1))[1:]==(3,7):
                    xy=1
                for v in (depth,tag,value):
                    sig=((sig^v)*16777619)&0xffffffff
                length+=1
            out.append(f"    {{{uid},{phase},{rule},{count},{length},0x{sig:08x}u,{xy}}},")
    out.append("};\n")
    path=HERE/"oso_glob_sites.h"
    if emit:
        path.write_bytes("\n".join(out).encode("ascii"))
    require(path.read_text(encoding="ascii")=="\n".join(out),"runtime signatures drifted")
    row=("GLob_10","DS1_STH_teleport_I1","glob_20",82,35,51,17,20,0,205,26)
    profile=(0x15ec9,0x10f423,DIGESTS[NAME])
    require(staged.PROFILES["GLob_10"]==profile and staged.SITES["GLob_10",82]==profile,
            "conflicting replay profile")
    staged.verify(base,row,staged.shapes((ROOT/"campaign/oso_staged_teleport.h").read_text()),refs)
    print("PASS PC GLob_10",DIGESTS[NAME],sum(map(len,SITES.values())),
          "fixed rules + plant I4/flower I3 + both guard d78 sites; Fix R4, holds and shot")


if __name__=="__main__":
    verify(levels(),"--emit" in sys.argv)
