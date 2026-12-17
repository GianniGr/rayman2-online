"""Read-only PC air inventory: python -B -m world.air_profiles.

verify(src, scratch) additionally stages ephemeral x86 fixture inputs from
the installed PC scripts and that private kit's instrumented engine.
"""
from collections import Counter
import hashlib
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import levels, nodes
from qa.ski_profiles import Script, node
from world.lum_inventory import MANIFEST, actors, images, Script as Template


def fixed(d):
    hero = Script(d,(0x2e4,1,0,0,"Rayman"),46,523,115)
    world = Script(d,(0x13ae4,3,2,2,"global"),2,770,68)
    icon = Script(d,(0x14330,5,4,4,"ARG_IconeGestionnaire_I1"),3,165,58)
    w,p = cage_readers(d)
    ray = w(p(0x2e4+12)+4)
    require(ray==0x1a22d0 and w(p(0x14330+12)+4)==0x1b631c,"Wrong fixed references")
    for model,fields in ((hero,[(91,412,7),(68,324,5)]),
                         (icon,[(14,24,7),(22,52,5),(33,154,0),(42,145,0),(43,144,0)])):
        for i,offset,kind in fields:
            require(struct.unpack_from("<4I",d,model.fields+16*i)==(offset,kind,0,4),"Changed air layout")
    require(w(p(icon.mem+4)+24)==0x3c449ba6 and d[icon.table+20]==19,"Wrong drain rate or rule count")
    nodes(d,icon.rule(1)+9*8,(4,378),(13,0x43960000),(4,379),(13,0x43960000))
    nodes(d,world.rule(2,7)+43*8,(4,379),(13,0x43960000),(4,378),(13,0x43960000),
          (4,6),(23,ray),(12,110),(4,0),(23,ray),(12,110))
    r = icon.rule(2)
    require(r==0x6faf99,"Wrong icon")
    nodes(d,r,(0,0),(1,1),(1,7),(2,12),(23,0x1b5ad0),(11,60),(13,0),(1,68),
          (23,ray),(28,hero.target(44)),(0,8))
    nodes(d,r+118*8,(0,0),(1,9),(2,12),(23,ray),(11,91),(13,0x3f0ccccd),(0,8),
          (0,0),(1,6),(3,106),(2,2),(11,14),(3,62),(13,0x3dcccccd),(0,8),
          (2,24),(23,ray),(4,234),(12,255),(12,0),(13,0x40400000),
          (2,24),(23,ray),(4,232),(12,255),(12,55))
    nodes(d,r+157*8,(1,48),(11,22),(12,1000),(1,9),(3,102),(3,103))
    nodes(d,r+197*8,(4,382),(2,2),(3,62),(13,0x3f000000),(0,0))
    nodes(d,icon.rule(2,5),(0,0),(11,33),(0,8),(0,0),(1,6),(3,102),(13,0x42480000))
    nodes(d,icon.rule(2,10),(0,0),(1,1),(1,5),(3,102),(3,103),(1,7),(11,23),(13,0),
          (0,8),(2,11),(11,51),(2,3),(2,2),(3,102),(12,100),(3,103))
    # R7 calls M16. Native If2 HitByCollider, then IfNot(d78 && type<50).
    reflex=p(hero.model+4)
    swim=p(p(p(reflex)+12*6))
    hit=hero.macro(16,(swim+16,1))
    nodes(d,hit,(0,2),(1,66),(0,8),(0,1),(1,0),(11,78),(1,6),(3,205),(12,50),
          (0,8),(2,11),(11,78),(12,1),(4,71),(28,hero.target(15)),(28,w(reflex)+13*12))
    damage=hero.rule(15)
    nodes(d,damage+16*8,(2,11),(11,68),(3,205),(2,11),(11,69),(3,206),(12,0))
    nodes(d,damage+75*8,(4,5),(0,11),(3,19),(3,207),(12,0))
    nodes(d,0x6b8795,(0,0),(3,43),(0,11),(0,8),(2,11),(11,106),(12,1))
    nodes(d,0x6b99ad,(0,0),(1,4),(11,68),(12,55),(0,8),(4,72))
    nodes(d,damage+695*8,(4,71),(28,hero.target(22)),(28,w(reflex)))
    death=hero.macro(7,(hero.rule(22)+32*8,3))
    nodes(d,death+16*8,(4,79),(0,9),(2,11),(2,12),(23,0x1b5ad0),(11,29),(0,13))
    nodes(d,death+44*8,(4,71),(28,hero.target(44)),(28,w(reflex)),(4,81))
    nodes(d,hero.rule(44)+41*8,(28,hero.target(45)))
    nodes(d,hero.macro(58,(hero.rule(45)+27*8,2))+6*8,(4,92),(0,11),(0,13))
    for rule,ranges,expected in ((1,[(0,11),(14,17),(41,42),(118,201)],0x05bb8837),
                                 (5,[(0,20),(42,46)],0x76f8c61e)):
        sig=2166136261
        for start,end in ranges:
            for i in range(start,end):
                h,t,v=node(d,icon.rule(2,rule)+i*8)
                for k in (h,t,0 if t in (23,28,30) else v):
                    sig=((sig^k)*16777619)&0xffffffff
        require(sig==expected,"Changed icon projection")
    return {"init":(icon.rule(1),13),"first":(r,202),"warning":(icon.rule(2,5),47),
            "hud":(icon.rule(2,10),17),"damage":(damage,81),"world":(world.rule(2,7),47),
            "dying":(hero.rule(45),28)}


def fixture(src,scratch,chunks):
    script=[]
    for name,rows in chunks.items():
        script.append("static Node %s[]={\n"%name)
        for h,t,v in rows:
            script.append("{{0x%08xu},0,%d,%d},\n"%(v,h,t))
        script.append("{{0},0,0,8}};\n")
    (scratch/"air_nodes.inc").write_text("".join(script))
    hp=(src/"GAM/HitPts.c").read_bytes()
    start=hp.index(b"unsigned char fn_ucSubHitPoints(")
    out=[hp[start:hp.index(b"\n}",start)+2]]
    for file,func in (("Intell","SwapNextParameter"),("Keyword","SkipThenElseParameter"),
                      ("Keyword","IfKeyWord"),("FuncRay2","Code4PointsDair"),
                      ("Procedur","Code4AirPointsProcedures"),("Procedur","CollideCommunicationProc"),
                      ("Procedur","SubHitPoints")):
        text=(src/f"AI/{file}.c").read_bytes()
        start=re.search(rb"AI_tdstNodeInterpret \*__cdecl fn_p_st"+func.encode()+rb"\([^;{]+\)\n{",text).start()
        out.append(text[start:text.index(b"\n}",start)+2])
    (scratch/"air_native.inc").write_bytes(b"\n".join(out)+b"\n")


def verify(src=None,scratch=None):
    census=Counter()
    hashes=[]
    chunks={}
    for name,d,digest in images(levels()):
        hashes.append(f"{name}:{digest}\n")
        if name=="Fix":
            for key,(a,n) in fixed(d).items():
                chunks[key]=[node(d,a+8*i) for i in range(n)]
        if name in ("Whale_05","Whale_10"):
            spawn,uid,model,root=((0xa028f,11,10,0x98593) if name=="Whale_05" else
                                  (0xce4eb,13,12,0xc872b))
            roster,labels=actors(d)
            w,p=cage_readers(d)
            a,=(x for x in roster if x.uid==uid)
            require(node(d,spawn)==(4,3,66) and node(d,spawn+8)[:2]==(5,23) and
                    (a.family,a.model,labels[model])==(9,model,"MIC_LumsBulle"),"Wrong bubble")
            require(Template(d,a,p(spawn+8)).rule(2,2)==root,"Wrong spawned behavior")
            nodes(d,root,(0,0),(1,6),(3,3),(0,12),(13,0x41000000),(0,8),(4,382),(13,0x42480000))
            chunks[name]=[node(d,root+i*8) for i in range(8)]
        # A procedure with a real argument must have a deeper first child.
        # Reject unaligned packed-data coincidences (four P384s in Plum_20).
        for m in re.finditer(rb"(?:[\x66-\x6b]\0\0\0..[\x01-\x40]\x03|"
                             rb"[\x7a-\x81]\x01\0\0..[\x01-\x40]\x04)",d,re.S):
            pos=m.start()
            h,t,op=node(d,pos)
            if t==4 and node(d,pos+8)[0]!=h+1:
                require(name=="Plum_20" and op==384,"Unexpected non-node")
                continue
            if name=="Fix":
                census[op]+=1
            else:
                require((t,op)==(4,382) and node(d,pos+8)==(h+1,13,0x42480000),"Unknown air grant")
                root=pos
                while root>pos-8*250 and node(d,root-8)[0] and node(d,root-8)[1]!=8:
                    root-=8
                offset=(pos-root)//8
                require(node(d,root+24)==(4,0,12),"Missing recipient operand")
                census["Lum+%d"%offset]+=1
                chunks.setdefault("lum%d"%offset,[node(d,root+8*i) for i in range(offset+2)])
    require(hashlib.sha256("".join(hashes).encode()).hexdigest()==MANIFEST,"Unrecognized PC SNA set")
    require(census==Counter({102:5,103:3,106:1,378:2,379:2,382:1,
                             "Lum+6":2,"Lum+131":49,"Lum+163":44,"Lum+196":44}),str(census))
    print("PASS",len(hashes),"retail images",MANIFEST,dict(census))
    if src is not None:
        fixture(src,scratch,chunks)


if __name__=="__main__":
    verify()
