"""Offline x86 check. From an integrated kit in a VS x86 shell:
python -B -m targeting.bast_gunner_profiles <original-kit> <bast20-cave-qmcr07e7>
"""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from qa.first_cage import cage_readers
from net.protocol import valid_world
from qa.grapple_script import matches, read_level, require
from targeting.bast_barrel_profiles import NAME, KNOWN

ROOT = Path(__file__).resolve().parents[1]


def retail(levels):
    data = read_level(levels, NAME, KNOWN)
    fix = read_level(levels, "Fix.sna")
    fw, fp = cage_readers(fix)
    w, p = cage_readers(data)
    ray = fw(0x2e4+12)
    literal = fw(fp(0x2e4+12)+4)+8
    require(data.startswith(b"pirate_sbire\0", 0x6d75) and
            data.startswith(b"OLD_SBIRE_shoot_sol\0", 0x6da1), "guard model")

    def actor(st, identity, field, target):
        require(struct.unpack_from("<3I", data, st) == identity, "actor identity")
        obj = p(p(st+12)+4)
        require(p(obj+4) == st, "wrapper")
        mind = p(p(obj+12))
        model, mem = p(mind), p(mind+12)
        layout = p(p(model+8)+4)
        require(struct.unpack_from("<3I", data, layout+16*field) == (4*field, 9, 0)
                and w(p(mem+4)+4*field) == w(p(mem+8)+4*field) == target, "linked actor")
        return model, p(mem+4)

    def rule(model, phase, r=1):
        table = p(model)
        c = p(table)+(phase-1)*12
        require(phase <= w(table+4) and r <= data[c+8] and not w(c+4), "rule")
        return p(p(c)+4*(r-1))

    for st, uid, radius in ((0x6cf1, 27, 7.5), (0x16ab9, 81, 10)):
        model, mem = actor(st, (18, 25, uid-1), 2, ray)
        require(model == 0x10040b and w(p(model)+4) == 16 and
                (w(p(model+8)+8), data[p(model+8)+12]) == (231,48) and
                data[st+33:st+36] == b"\x0f\0\0" and w(st+36) == 0xc020 and
                w(mem) == 0 and w(mem+12) == 4 and
                struct.unpack_from("<f", data, mem+220)[0] == radius, "guard setup")
    matches(data, rule(model, 1)+10*8, (0,1), (11,0), (0,8), (4,94),
            (31,w(rule(model, 1)+14*8)), (4,0), (0,11), (12,3))
    matches(data, rule(model, 1, 2), (4,6), (0,11), (3,43), (0,11))
    matches(data, rule(model, 1, 2)+66*8, (4,174), (12,1), (12,1), (4,174), (12,24), (12,1))
    matches(data, rule(model, 15), (0,0), (1,0), (1,6), (3,3), (0,12), (11,47),
            (1,2), (1,1), (1,1), (1,4), (2,12), (0,12), (11,9), (12,1))
    matches(data, rule(model, 15, 2)+6*8, (3,3), (11,2), (13,0x3fe00000), (1,6), (3,3), (11,2))
    matches(data, rule(model, 15, 2)+90*8, (4,174), (12,1), (12,0), (4,174), (12,28), (12,1))
    reflex = p(p(p(p(model+4)))+4)
    matches(data, reflex, (0,0), (1,66), (0,8))
    matches(data, reflex+28*8, (1,48), (11,43), (12,2500), (0,8),
            (4,5), (0,11), (3,19), (3,207), (12,0))
    matches(data, rule(model, 8)+352*8, (4,174), (12,29), (12,1), (4,139), (0,11))
    for phase, index, field in ((3,8,0), (4,4,0), (9,15,2), (9,28,0)):
        matches(data, rule(model, phase)+(index-1)*8, (2,12), (11,2), (9,field))
    matches(data, rule(model,3)+34*8, (0,1), (2,12), (23,literal), (11,78))
    matches(data, rule(model,10)+8*8, (1,38), (11,36), (11,2))
    for i, j in ((58,91), (98,138)):
        template = rule(model,9)+i*8
        matches(data, template-8, (3,66), (23,w(template)), (11,31))
        matches(data, rule(model,9)+(j-1)*8, (11,1), (11,2))
        obj = p(template)
        require(p(obj+4)==0xb09 and struct.unpack_from("<3I",data,0xb09)==(6,11,11),
                "SUN_basic template")
    child = p(p(p(obj+12)))
    require(w(p(child)+4)==6 and (w(p(child+8)+8),data[p(child+8)+12])==(130,18)
            and struct.unpack_from("<2I",data,p(p(child+8)+4)+16)==(4,9), "child layout")
    for phase, shift in ((2,3), (3,0)):
        tree = rule(child,phase)+8*shift
        matches(data, tree+10*8, (3,10), (11,1), (11,11))
        for i, cmd in ((18,232), (23,234), (29,233)):
            matches(data, tree+(i-1)*8, (2,24), (11,1), (4,cmd), (12,10))
    relay, _ = actor(0x16819, (32,46,79), 0, w(0x16ab9+12))
    panel, _ = actor(0x164f9, (31,45,78), 0, w(0x16819+12))
    matches(data, rule(relay,2)+4*8, (2,24), (11,0), (1,75), (12,29), (0,8), (4,174),
            (12,28), (12,1), (5,0), (12,500), (4,174), (12,17), (12,1), (0,9), (0,0),
            (2,24), (11,0), (1,75), (12,28), (0,8), (4,174), (12,28), (12,0))
    matches(data, rule(panel,5), (0,0), (2,24), (11,0), (1,75), (12,28), (0,8))
    cleanup, _ = actor(0x1d215,(32,60,117),0,w(0x6cf1+12))
    require(data.startswith(b"DS1_Detruit_Sbire\0",0x1d215+80),"cleanup")
    matches(data, rule(cleanup,2), (0,0), (1,6), (3,3), (23,literal), (11,1), (0,8), (4,139), (11,0))
    name = "GLob_30/GLob_30.sna"
    glob = read_level(levels,name,{name:"752e2bad0aae0071d27311e28fa8c7b8fbf6f8999ea6f18547b9f5747e81520b"})
    require(struct.unpack_from("<3I",glob,0x542d)==(9,17,31) and
            glob.startswith(b"ARG_LJ_214\0",0x542d+80), "GLob_30 #32")
    print("PC: #27/#81 3 HP, I15 wake, I3/4/9/10, SUN_basic, #81 -> #80 -> #79; GLob_30 #32 Lum")
    # Feed the actual node prefixes to the x86 callbacks. No script execution.
    prefixes = bytearray(32 * 150 * 8)
    for who, phase, count in ((model,3,38),(model,4,5),(model,9,139),(model,10,42),
                              (child,2,34),(child,3,31)):
        start = rule(who,phase)
        dest = (phase + (16 if who==child else 0))*150*8
        prefixes[dest:dest+count*8] = data[start:start+count*8]
    return prefixes


def recording(folder):
    def lines(pattern,digest):
        path=next(folder.glob(pattern))
        require(hashlib.sha256(path.read_bytes()).hexdigest()==digest,pattern)
        return path.read_text().splitlines()
    trace=lines("01797512952378399000*.trace","8a81e4c57d75157eadb36a19e5aa86998fc5c8cc5a6cce136d38f6b5a9141fa9")
    targets=lines("*.target.log","5e41abfb25900498e042aeedba706efdcd697e18eaa245f0bdaf053cd65c9369")
    impacts=lines("*.impact.log","9e9cab75eb236310f56e0f8a8b4cb8ee35a9683a447f8d2d8200ca53299f8f7a")
    world=lines("*.world.log","efe87863435c19aa4364f70a9d3efaa313a2b754eeba9f9cf76e7c49ed1ea258")
    summary=json.loads((folder/"summary.json").read_text())
    require(summary["mode"]=="earned" and summary["seat"]==1 and summary["complete"] and
            summary["telescope"]==dict(defeat=8932,retired=9006,extended_local=4177,run=9225),
            "stopped telescope route")
    require({row.split()[3] for row in targets}=={"53","59"}, "target scope")
    require(not {"27","81"}.intersection(row.split()[3] for row in impacts), "impact scope")
    for tick,uid,flags,hp in ((8616,81,46,2),(8932,81,46,0),(9006,81,43,0),
                              (10666,27,46,2),(10996,27,46,0),(11070,27,43,0)):
        row=next(row for row in world if row.startswith(f"WORLD {tick} "))
        require(row.split()[5]=="0" and f" {uid},pirate_sbire,OLD_SBIRE_shoot,{flags},{hp},3," in row, "WORLD")
        if uid==81 and flags==46:
            fields=row.encode("ascii").split()[2:]
            for tag in (b",1",b",3"):
                require(valid_world([x+tag if x.startswith(b"81,") else x for x in fields]),
                        "relay rejected #81 detail")
    for edge in ("3325 Bast_20 80 32 46 0 1 2","3705 Bast_20 81 18 25 0 15 16","3721 Bast_20 79 31 45 0 4 3",
                 "4022 Bast_20 81 18 25 0 10 8","4109 Bast_20 79 31 45 0 5 2",
                 "4177 Bast_20 79 31 45 0 2 4","6086 Bast_20 27 18 25 0 4 8"):
        require("EDGE "+edge in trace, edge)
    print("Stopped P1 run: both retired; #79 re-extended; TARGET only #53/#59; neither guard in IMPACT")


def build(root,work,before):
    # Reuse the stock x86 authority fixture, adding the wrapper and demo fields.
    harness=(root/"combat/test_razor_counter.c").read_text().split('#include "test_authority.c"')[0]
    source=(root/"combat/test_authority.c").read_text()
    source=source.replace("GAM_C_DesactivateAtAll 8u", "GAM_C_DesactivateAtAll 1u")
    source=source.replace("GAM_C_Always 1u", "GAM_C_Always 16u")
    # PC bit 1 freezes unseen animation. In the stock fixture it aliases
    # the projectile bit and would incorrectly disqualify an I15 guard.
    source=source.replace("GAM_C_CustBitProjectile 1u", "GAM_C_CustBitProjectile 8u")
    source=source.replace("slot[4]; } oso_native;", "slot[4]; unsigned local,seen,session,revision,tick; } oso_native;")
    source=source.replace("double *hGlobalMatrix;", """double *hGlobalMatrix;
    struct TestObject *h_SuperObject,*h_StandardGame,*hFatherDyn;
    int eInitFlagWhenDeadOrTaken,h_3dData,h_SectInfo;""")
    source=source.replace("int eEngineMode;", "int eEngineMode,xDemoMode; Obj *g_hNextMainActor;")
    (work/"authority.inc").write_text(harness+source+"\n#undef main\n")
    pad=(root/"actors/oso_driver_pad.h").read_text()
    start=pad.index("static void oso_driver_connections(")
    split=pad.index("static unsigned long oso_lesson_split;")
    end=pad.index("int oso_lesson_split_fire(",split)
    (work/"driver.inc").write_text(pad[pad.index("static unsigned long oso_marker786_generation[4];"):][:len("static unsigned long oso_marker786_generation[4];")]+"\n"+pad[split:end]+pad[start:pad.index("\n}",start)+2]+"\n")
    world=(root/"world/oso_entities.h").read_text()
    start=world.index("static int oso_retire_dormant_enemy(")
    end=world.index("\n}",world.index("static int oso_sync_dormant_enemy(",start))+2
    (work/"dormant.inc").write_text(world[start:end]+"\n")
    exe=work/"guard.exe"
    subprocess.run(["cl","/nologo","/std:c11","/W3","/we4013","/D_CRT_SECURE_NO_WARNINGS",
                    "/DBEFORE" if before else "/DOSO_BAST_GUNNER", "/I"+str(work),
                    *["/I"+str(root/p) for p in ("combat","world","scaling","targeting","actors")],
                    str(ROOT/"targeting/test_bast_gunner.c"),"/Fe:"+str(exe)],cwd=work,check=True,
                   env=dict(os.environ,TEMP=str(work),TMP=str(work)))
    subprocess.run([str(exe)],cwd=work,check=True)


if __name__=="__main__":
    original,proof=map(Path,sys.argv[1:])
    require(original.resolve()!=ROOT and (ROOT/"combat/test_authority.c").is_file(),
            "Run in a separate integrated source copy")
    config=json.loads((original/"patched/local.json").read_text(encoding="utf-8-sig"))
    nodes=retail(Path(config["gog"]).parent/"Data/World/Levels")
    recording(proof)
    with tempfile.TemporaryDirectory(dir=ROOT) as folder:
        (Path(folder)/"nodes.bin").write_bytes(nodes)
        build(original.resolve(),Path(folder),True)
        build(ROOT,Path(folder),False)
