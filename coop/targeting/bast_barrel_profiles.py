"""Read-only PC inspection: python -B -m targeting.bast_barrel_profiles [Levels]."""
import argparse
import json
from pathlib import Path
import re
import struct

NAME = "Bast_20/Bast_20.sna"
KNOWN = {NAME: "a476a8818e6d6d049dd4b26df857283f03393ec5d3fcdd32110b24a2fb31a553"}
HEADER = Path(__file__).with_name("oso_bast_barrel.h")


def verify(data, fix):
    from qa.first_cage import cage_readers
    from qa.grapple_script import require
    word, ptr = cage_readers(data)
    fw, fp = cage_readers(fix)

    def nodes(start, *expected):
        for i, (depth, kind, value) in enumerate(expected):
            at = start + i * 8
            require(struct.unpack_from("<IHBB", data, at) == (value, 0, depth, kind),
                    f"Unexpected Bast_20 AI node at {at:#x}")

    def actor(obj, standard, identity, name, count, size, fields):
        require(ptr(obj + 4) == standard and struct.unpack_from("<3I", data, standard) == identity
                and data.startswith(name + b"\0", standard + 80), "Wrong actor or template")
        mind = ptr(ptr(obj + 12))
        model, ai, mem = ptr(mind), ptr(mind + 4), ptr(mind + 12)
        table, schema = ptr(model), ptr(model + 8)
        require(ptr(ai) == model and word(table + 4) == count and ptr(mem) == model + 8
                and word(schema + 8) == size and data[schema + 12] == fields,
                "Unexpected intelligence or DSG layout")
        return model, ptr(table), mem, ptr(schema + 4)

    def rule(table, n, count, index=1):
        c = table + (n - 1) * 12
        require(not word(c + 4) and data[c + 8] == count, "Changed behavior")
        return ptr(ptr(c) + (index - 1) * 4)

    ray = 0x2e4
    require(struct.unpack_from("<3I", fix, ray) == (0, 0, 0) and fix.startswith(b"Rayman\0", ray + 80)
            and fp(fp(fp(ray + 12) + 4) + 4) == ray and fw(ray + 12) == 0x21515a0,
            "Missing Fix.sna Rayman wrapper")
    # The fixed-object literal uses the +8 Fix bias. DSG Perso values are SO handles.
    literal = fw(fp(ray + 12) + 4) + 8
    st = 0x117d5
    _, attacks, mem, fields = actor(ptr(ptr(st + 12) + 4), st, (18, 38, 52),
                                    b"OLP_Sbire_Gnak", 17, 267, 60)
    require(data.startswith(b"pirate_sbire\0", 0x6d75) and data.startswith(b"FRH_sbire_gnak\0", 0x11851)
            and not data[st + 41] & 16, "Wrong fixed pirate")
    for i, off, value in ((1, 4, fw(ray + 12)), (37, 140, 0)):
        require(struct.unpack_from("<3I", data, fields + 16*i) == (off, 9, 0)
                and word(ptr(mem + 4) + off) == word(ptr(mem + 8) + off) == value,
                f"Unexpected #53 d{i}")

    nodes(rule(attacks, 14, 2), (1, 0, 4), (2, 1, 6), (3, 3, 3), (4, 11, 1), (3, 11, 9),
          (1, 0, 8), (2, 4, 88), (3, 12, 1), (2, 4, 69), (3, 28, word(0x11468f)))
    require(ptr(0x11468f) == attacks + 12*12 and rule(attacks, 13, 2) == 0x114533
            and ptr(0x1145f3) == attacks + 11*12, "Changed I14 -> I13 -> I12")
    nodes(0x1145eb, (2, 4, 69), (3, 28, word(0x1145f3)), (0, 8, 0))
    tree = rule(attacks, 12, 1)
    require(tree == 0x1141d3, "Changed I12 rule 1")

    # Check the very same depth/type/value signature used by the runtime.
    signature = HEADER.read_text().split("oso_bast_nodes[]={", 1)[1].split("};", 1)[0]
    tokens = [tuple(int(x, 0) for x in row.split(",")) for row in re.findall(r"\{([^{}]+)\}", signature)]
    require(len(tokens) == 52, "Incomplete C signature")
    for i, ref in ((3, literal), (12, literal), (19, 0x7e57af0), (23, 0x7e51f24),
                   (39, 0x7905164), (48, 0x7905164)):
        depth, kind, _ = tokens[i]
        tokens[i] = depth, kind, ref
    nodes(tree, *tokens)
    nodes(0x114373, (2, 4, 174), (3, 12, 2), (3, 12, 0))

    model, barrel, _, fields = actor(ptr(0x11428b), 0x215d, (11, 14, 14),
                                     b"OLD_alw_tonneau", 2, 21, 4)
    require(not word(0x215d + 12) and data[0x215d + 41] & 16 and
            data.startswith(b"tonneau_boum\0", 0x21d9) and
            data.startswith(b"OLD_alw_tonneau_model\0", 0x2205) and
            ptr(0x11430b) == ptr(0x114353) == model and
            struct.unpack_from("<3I", data, fields) == (0, 11, 0) and
            struct.unpack_from("<3I", data, fields + 16) == (20, 0, 0),
            "Expected Always template, Vector d0 and Boolean d1")
    # Sighting uses a separate fixed literal. JumpImpulsion takes d0 as its
    # destination and both Z terms also use d0. Do not patch the child.
    require(rule(barrel, 1, 1) == 0xf68ab, "Wrong barrel start")
    nodes(0xf68f3, (1, 4, 161), (2, 2, 16), (3, 2, 17), (4, 2, 12), (5, 23, literal),
          (5, 9, 0), (4, 9, 0), (3, 16, 0), (4, 13, 0x3f800000), (4, 13, 0), (4, 13, 0),
          (1, 4, 182), (2, 3, 238), (3, 9, 0), (3, 11, 0), (3, 2, 0), (4, 3, 36),
          (5, 2, 15), (6, 11, 0), (5, 2, 15), (6, 9, 0), (5, 2, 1), (6, 2, 15),
          (7, 9, 0), (6, 2, 15), (7, 11, 0), (5, 12, 0), (4, 12, 4))


def splices(src):
    """Return prospective PC source bytes after Jano integration. No writes."""
    edits = {}

    def require(condition, message):
        if not condition:
            raise ValueError(message)

    def insert(name, anchor, code, before=False):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            require(b"oso_bast_barrel" not in edits[path], f"Already hooked: {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        require(data.count(anchor) == 1, f"Missing or ambiguous {name} anchor: {anchor!r}")
        code = code.replace(b"\n", nl)
        edits[path] = data.replace(anchor, code + nl + anchor if before else anchor + nl + code)

    insert("GAM/Always.c", b'#include "../oso_combat_pool.h"', b"""#define OSO_BAST_BARREL_POOL
#include "../oso_bast_barrel.h"
#undef OSO_BAST_BARREL_POOL""")
    insert("GAM/GameEng.c", b'#include "../oso_jano_contact.h"',
           b'#include "AI/AI_Struc.h"\n#include "../oso_bast_barrel.h"')
    insert("AI/Intell.c", b"extern int oso_jano_contact_running;", b"""extern int oso_bast_barrel_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);""")
    insert("AI/Intell.c", b"            if (oso_routed<0) {", b"""            if (!oso_routed && !cNRule)
                oso_routed=oso_bast_barrel_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                                ucIndTabAction>=ucTableNbEntries);""", before=True)
    insert("AI/Function.c", b"extern int oso_jano_contact_running;", b"""extern int oso_bast_barrel_running;
extern void oso_bast_barrel_spawn(void *,void *,void *,void *);""")
    insert("AI/Function.c", b"      M_Full_GetSetParam_Perso(p_stValue, p_SuperObjPersoGenerated);",
           b"""      if (oso_bast_barrel_running)
          oso_bast_barrel_spawn(p_SuperObjPerso,p_stEngineObject,p_SuperObjPersoGenerated,p_stTree);""",
           before=True)
    insert("AI/Operator.c", b"extern void *oso_aim_position(void *, void *);",
           b"""extern int oso_bast_barrel_running;
extern void *oso_bast_barrel_position(void *,void *,void *);""")
    insert("AI/Operator.c",
           b"    \tfn_vSetFieldOrDsgVarForAffectOperator(hSuperObjPerso,eTypeInterpret,ucVarId,ucIndex,eFieldId,p_stValue);",
           b"""        if (oso_bast_barrel_running && eOperatorId==eOperator_Affect && !ucXYZflag &&
            eTypeInterpret==E_ti_DsgVarRef && !ucVarId && !ucIndex && M_IsVectorType(p_stValue)) {
            HIE_tdstSuperObject *hero=oso_bast_barrel_position(p_SuperObjPerso,hSuperObjPerso,p_stTree);
            if (hero) fn_vOperatorGetField(eField_Position,hero,p_stValue);
        }""", before=True)
    require(not (src / HEADER.name).exists(), "Already installed")
    edits[src / HEADER.name] = HEADER.read_bytes()
    header = HEADER.with_name("oso_bast_gunner.h")
    require(not (src / header.name).exists(), "Existing Bast gunner hooks")
    edits[src / header.name] = header.read_bytes()

    def gunner(name, anchor, code, before=False):
        insert(name, anchor, b"#ifdef RAYMAN2_REGRESS\n" + code + b"\n#endif", before)

    gunner("GAM/GameEng.c", b'#include "../oso_entities.h"',
           b'#define OSO_BAST_GUNNER 1\n#include "../oso_scale_types.h"', True)
    gunner("GAM/GameEng.c", b'#include "../oso_bast_barrel.h"', b'#include "../oso_bast_gunner.h"')
    gunner("AI/Intell.c", b"    (void)fn_ucGetDsgVar(ucId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), p_stValue);",
           b"""    if ((ucId==1 || ucId==2) && M_GetSetParam_Type(p_stValue)==E_vt_Perso) {
        extern void *oso_gunner_read(void *,void *,void *);
        M_GetSetParam_p_stEngineObjValue(p_stValue)=oso_gunner_read(p_SuperObjPerso,p_stTree,
            M_GetSetParam_p_stEngineObjValue(p_stValue));
    }""")
    gunner("AI/Operator.c", b"                hSuperObjPerso=oso_glob_attack_target(p_SuperObjPerso,hSuperObjPerso,p_stTree);",
           b"""                { extern void *oso_gunner_state(void *,void *,void *);
                  hSuperObjPerso=oso_gunner_state(p_SuperObjPerso,p_stTree,hSuperObjPerso); }""")
    gunner("AI/Function.c", b"                    oso_jano_contact_spawn(p_SuperObjPerso,p_SuperObjPersoGenerated,p_stTree);",
           b"""                    { extern void oso_gunner_spawn(void *,void *,void *,void *);
                      oso_gunner_spawn(p_SuperObjPerso,p_stEngineObject,p_SuperObjPersoGenerated,p_stTree); }""")
    return edits


if __name__ == "__main__":
    from qa.grapple_script import ROOT, read_level
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", type=Path, nargs="?")
    levels = parser.parse_args().levels
    if levels is None:
        cfg = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
        levels = Path(cfg["gog"]).parent / "Data/World/Levels"
    verify(read_level(levels, NAME, KNOWN), read_level(levels, "Fix.sna"))
    print("PASS Bast_20 #53 I14 -> I13 -> I12/r1: d37=GenerateObject(#15); "
          "child.d0=d1.Position -> JumpImpulsion")
