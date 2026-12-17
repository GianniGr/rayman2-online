"""Verify the retail Ly rescue and projectile gates for the local PC data.

python -B qa/grapple_script.py

Read-only checks on two recognized level files. Nodes use the 32-bit engine
layout. Offsets point into these exact files, so do not guess on other builds.
The assertions cover script predicates, not runtime reachability.
"""
import hashlib
import json
import math
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parents[1]
KNOWN = {
    "Fix.sna":"0a1a9a86d20cb69f978e7c897a511cdb77c2c948149669e5a34ec1c74da21147",
    "Bast_22/Bast_22.sna":"d7752936614a2ea7f84f52bef6defb6822fb272c0ae916b6002c702be59de3e5",
}


def require(ok,reason):
    if not ok:
        raise ValueError(reason)


def read_level(base,name,known=KNOWN):
    data=bytearray((base/name).read_bytes())
    require(hashlib.sha256(data).hexdigest()==known[name],"Unrecognized retail data for "+name)
    # MMG/SNA.c stream reader. Only inspect the in-memory level.
    state=struct.unpack_from("<I",data)[0]
    for i in range(4,len(data)):
        data[i]^=(state>>8)&255
        state^=0x075BD924
        state=(state*16807-(state//127773)*0x7fffffff)&0xffffffff
    return data


def matches(data,start,*tokens):
    # AI_tdstNodeInterpret (AI_types.h) and PC enums from AI/Def*.h.
    # Token format is (type, argument). Check the enclosing depth separately.
    for i,(kind,operand) in enumerate(tokens):
        offset=start+8*i
        value,skip,depth,node=struct.unpack_from("<IHBB",data,offset)
        require(node==kind and value==operand and 1<=depth<=16,
                f"Unexpected retail AI node at {offset:#x}")


def corridor(data):
    """Midpoints of paired floor vertices in the known Bast_22 geometry."""
    def vertex(start,i):
        return struct.unpack_from("<fff",data,start+12*i)

    hall,ramp,lower,bend=0x452f8,0x64ee4,0x46260,0x484a0
    require(all(math.dist(vertex(hall,8+i),vertex(ramp,i))<.0001 for i in range(4)) and
            all(math.dist(vertex(lower,11+i),vertex(bend,i))<.0001 for i in range(5)),
            "Missing corridor boundary vertices")
    for label,start,i,j in (
            ("Upper entrance",ramp,1,3),("Upper turn",ramp,6,7),
            ("Upper slope",ramp,10,11),("Upper exit",ramp,14,15),
            ("Lower entrance",lower,2,5),("Lower turn",lower,8,10),
            ("Lower tunnel",bend,2,4),("Barrel room turn",bend,10,14),
            ("Barrel room entrance",bend,9,13)):
        middle=tuple(round((x+y)/2,2) for x,y in zip(vertex(start,i),vertex(start,j)))
        print("Bast_22",label,"floor midpoint",middle)


def rescue(data):
    # Read the existing memory block descriptors as SNA_reloc.c does.
    blocks=[]
    cursor=4
    while cursor+23<=len(data):
        base,_,_,_,length=struct.unpack_from("<5I",data,cursor+3)
        if base==0xffffffff:
            cursor+=7
            continue
        cursor+=23
        if length:
            blocks.append((base,cursor,length))
        cursor+=length

    def word(offset):
        return struct.unpack_from("<I",data,offset)[0]

    def pointer(offset):
        address=word(offset)
        return next(pos+address-base for base,pos,n in blocks if base<=address<base+n)

    def verify_actor(obj,uid,name):
        standard=pointer(obj+4)
        require(word(standard+8)+1==uid and data[standard+80:].startswith(name+b"\0"),
                f"Unexpected actor for {uid}")
        # StandardGame -> hierarchy wrapper -> global matrix on PC x86.
        wrapper=pointer(standard+12)
        require(pointer(wrapper+4)==obj,"Unmatched actor wrapper")
        matrix=pointer(wrapper+36)
        require(word(matrix) in (2,3,4),"Missing placement matrix")
        xyz=struct.unpack_from("<fff",data,matrix+4)
        print("Bast_22",uid,name.decode("ascii"),"initial xyz",tuple(round(x,2) for x in xyz))

    def behavior(obj,ordinal,reflex=False):
        model=pointer(pointer(pointer(obj+12)))
        table=pointer(pointer(model+(4 if reflex else 0)))
        return pointer(table+12*(ordinal-1))

    def check_sphere(obj,radius):
        # Objects.h -> CollSet.h hZdeList -> ZdxStuff.h hGeoObj.
        zones=pointer(pointer(obj+20)+4)
        shape=pointer(pointer(zones)+4)
        # One point, one element of type 7 and one indexed sphere at
        # point zero (GEO_types.h). Check the actual collision primitive.
        spheres=pointer(pointer(shape+20))
        sphere=pointer(spheres)
        require(word(zones+8)==1 and word(shape+44)==0x10001 and
                struct.unpack_from("<H",data,pointer(shape+16))[0]==7 and
                struct.unpack_from("<H",data,spheres+4)[0]==1 and
                struct.unpack_from("<H",data,sphere+8)[0]==0 and
                struct.unpack_from("<fff",data,pointer(shape))==(0.,0.,0.) and
                struct.unpack_from("<f",data,sphere)[0]==radius,
                f"Unexpected retail ZDE sphere for actor at {obj:#x}")

    # Local landmarks for comparing the first corridor with route captures.
    # A flame's center indicates a hazard, not a waypoint to aim at.
    for obj,uid,name in ((0x939d,36,b"OLP_flamme_11"),
                         (0xde81,51,b"OLP_DebutDeMap"),
                         (0xf479,60,b"DS1_Checkpoint_debutDeMap"),
                         (0x71a1,28,b"OLP_BoiteDisco_Couloir_2"),
                         (0x76a5,29,b"OLP_BoiteDisco_Couloir_3"),
                         (0x7dad,31,b"OLP_Flamme_Tunnel_Machine_1"),
                         (0xf909,62,b"OLP_Stelle_Aide_Tonneau2")):
        verify_actor(obj,uid,name)

    # Barrel 21, reflex 3, rule 1 generates a pooled explosion. Its own
    # priority-10 message to the hero is distinct from the area effect.
    barrel=0x4d65
    verify_actor(barrel,21,b"OLP_Tonneau_Machine")
    # The throw can choose a target from the barrel's sight direction.
    # CibleLaPlusProche returns DSG 7. A valid target within 30 units of
    # the linked hero can replace the original vector with JumpImpulsion.
    launch=0xa5c0f
    matches(data,launch+32*8,(2,11),(11,7),(3,112),(12,32),(12,20),(12,2),
            (12,1),(3,163),(0,0),(1,0),(1,0),(1,5),(2,12),(23,0x1a22d8),
            (11,9),(12,28),(1,49),(11,7),(1,6),(2,24),(23,0x1a22d8),
            (3,3),(11,7),(13,0x41f00000),(0,8),(2,11),(11,5),(2,12),
            (11,7),(9,0),(2,11),(11,5),(3,52),(3,238),(9,0),(11,5),(13,0x40400000))
    spawn=pointer(behavior(barrel,3,reflex=True))+60*8
    matches(data,spawn,(2,11),(11,7),(3,66),(23,word(spawn+24)),(9,0))
    explosion=pointer(spawn+24)
    standard=pointer(explosion+4)
    require(data[standard+80:].startswith(b"alw_explosion\0"),"Unexpected generated object")
    check_sphere(explosion,4.)
    # The same target (DSG 5) receives type, vector and real fields.
    five=struct.unpack("<I",struct.pack("<f",5.0))[0]
    matches(data,pointer(behavior(explosion,4))+105*8,
            (2,24),(11,5),(4,232),(12,100),(12,5),
            (2,24),(11,5),(4,233),(12,100),(12,0),(11,6),
            (2,24),(11,5),(4,234),(12,100),(12,0),(13,five))

    scene=0xbcd1
    verify_actor(scene,45,b"SDZ_OLD_THX_Ly2")
    mind=pointer(pointer(scene+12))
    storage=pointer(mind+12)
    fields=pointer(pointer(pointer(storage))+4)
    reference=word(fields+2*16)
    flag=word(fields+49*16)
    require(flag==2384 and all(word(pointer(storage+slot)+flag)==1095 for slot in (4,8)),
            "Cinematic DSG 49 differs between current and initial buffers")
    controller=pointer(pointer(pointer(storage+8)+reference)+4)
    verify_actor(controller,48,b"SDZ_FX_Bast20")
    machine=behavior(controller,2)
    # Off-camera activation must only start the native validity loop.
    # The first rule goes straight to behavior 2 without a panel write.
    opening=pointer(behavior(controller,1))
    matches(data,opening,(4,69),(28,word(opening+8)))
    require(pointer(pointer(opening+8))==machine and data[opening+16+6]==0,
            "Machine initialization no longer just enters the polling behavior")
    matches(data,pointer(machine),(2,11),(11,0),(12,0))  # reset missing count
    for i,(uid,name) in enumerate(((19,b"OLP_Sparadrap_Machine_1"),(22,b"OLP_Sparadrap_machine_2"),
                                   (23,b"OLP_Sparadrap_Machine_3"))):
        rule=pointer(machine+i*4)+(24 if i==0 else 0)
        ref=rule+16
        panel=pointer(ref)
        verify_actor(panel,uid,name)
        check_sphere(panel,1.)
        # HitByCollider and real[0] >= 5 and collider type == 5.
        hit=pointer(behavior(panel,2))
        matches(data,hit,(0,3),(1,66),(0,8),(0,0),(1,0),(1,9),(3,207),
                (12,0),(13,five),(1,4),(3,205),(12,5),(0,8))
        matches(data,hit+27*8,(4,69),(28,word(hit+28*8)))
        require(pointer(pointer(hit+28*8))==behavior(panel,3),"Unexpected panel hit response")
        # IfNot IsValidObject, increment controller DSG 0.
        matches(data,rule,(0,1),(1,49),(23,word(ref)),(0,8),(2,9),(11,0))
    threshold=pointer(machine+12)
    matches(data,threshold,(0,0),(1,4),(11,0),(12,3),(0,8))
    target=threshold+35*8
    matches(data,threshold+31*8,(4,174),(12,28),(12,1),(4,69),(28,word(target)))
    require(pointer(pointer(target))==behavior(controller,3),
            "Machine controller did not enter behavior 3 after setting bit 28")
    matches(data,pointer(behavior(scene,6)),(0,0),(2,24),(11,2),(1,75),(12,28))
    # Behavior 2 rule 1 sets the persistent bit from scene DSG 49.
    matches(data,pointer(behavior(scene,2))+15*8,(4,351),(2,12),(23,1792728),
            (11,42),(11,49),(12,1))
    print("Barrel 21 generates an explosion with type 5 and real[0] = 5, matching all three panels.")
    print("Bast_22 local ZDE sphere radii are 4 for the explosion and 1 for each panel.")
    print("A targeted throw requires a valid target less than 30 units from the linked hero.")
    print("Bast_22 machine actors 19, 22 and 23 -> controller 48 bit 28 -> Ly scene 45")
    print("Scene behavior 2 sets World field 42 Boolean 1095 (zero-based cell 34, bit 6)")


def projectiles(data):
    for offset in (0x6b4059,0x6baaf9,0x6bba41,0x6bbe49,0x6c38ad,
                   0x6c4485,0x6c530d,0x6c5e45,0x6c63e5,0x6c7479):
        matches(data,offset-8,(2,11),(11,99),(3,248),(2,12),(23,1792720),(11,42),(12,1095))
    matches(data,0x701121,(0,0),(2,12),(23,1712848),(11,99),(0,8),
            (4,22),(11,19),(12,1),(17,8),
            # First mask-8 result in DSG 21 receives SetColliderType(10,0).
            (0,1),(1,41),(11,19),(0,8),(2,11),(11,21),(3,50),(11,19),(12,0),
            (2,24),(11,21),(4,232),(12,10),(12,0))
    matches(data,0x701209,(4,22),(11,19),(12,1),(17,1))
    # Priority alone cannot identify a grapple. The normal probe writes
    # the same priority and type to a different result (DSG 18).
    matches(data,0x7012c1,(2,24),(11,18),(4,232),(12,10),(12,0))
    matches(data,0x702801,(2,11),(2,12),(23,1712848),(11,99),(12,0))
    print("Ten hero reads populate temporary DSG 99. A linked hero read gates the mask 8 probe.")
    print("Both collision branches write priority 10, type 0 to their respective targets.")
    print("The mask 1 probe remains separate. The projectile can also clear hero DSG 99.")


if __name__=="__main__":
    config=json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    levels=Path(config["gog"]).parent/"Data/World/Levels"
    bast=read_level(levels,"Bast_22/Bast_22.sna")
    corridor(bast)
    rescue(bast)
    projectiles(read_level(levels,"Fix.sna"))
    print("PASS static grapple predicates")
