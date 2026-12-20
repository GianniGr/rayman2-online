"""Install Morb_20 engine hooks after the guide and quest splices."""
from pathlib import Path


def patch(src):
    edits = {}

    def after(name, anchor, text, before=False):
        path = src / name
        data = edits[path] if path in edits else path.read_bytes()
        if path not in edits and (b"oso_cs_" in data or b"oso_clark_switch.h" in data):
            raise ValueError(f"{name}: already spliced")
        if data.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {anchor!r}")
        pos = data.index(anchor) + len(anchor)
        nl = b"\r\n" if data[pos:pos+2] == b"\r\n" else b"\n"
        block = b"\n#ifdef RAYMAN2_REGRESS\n" + text + b"\n#endif"
        block = block.replace(b"\n", nl)
        edits[path] = data.replace(anchor, block[len(nl):]+nl+anchor if before else anchor+block)

    after("GAM/GameEng.c", b'#include "../oso_eco_exit.h"', b'#include "../oso_clark_switch.h"')
    after("AI/Intell.c", b'            int oso_routed = 0;', b"""            extern int oso_cs_skip(HIE_tdstSuperObject *,AI_tdstIntelligence *,unsigned);
            if (oso_cs_skip(p_SuperObjPerso,p_stIntelligence,g_ucNRule)) continue;""")
    after("AI/Intell.c", b'    if (oso_glob_running && oso_glob_running==p_SuperObjPerso) {',
          b"""    extern void *oso_cs_running;
    if (oso_cs_running && oso_cs_running==p_SuperObjPerso) {
        extern void *oso_cs_operand(AI_tdstNodeInterpret *);
        void *object=oso_cs_operand(p_stTree);
        if (object) {
            M_GetSetParam_p_stEngineObjValue(p_stValue)=object;
            M_GetSetParam_Type(p_stValue)=E_vt_Perso;
            return p_stTree+1;
        }
    }""", before=True)
    after("AI/Intell.c", b'            if (oso_routed<0) {',
          b"""            if (!oso_routed && !cNRule && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries) {
                extern int oso_cs_movie_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                             AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
                oso_routed=oso_cs_movie_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue);
            }""", before=True)
    after("AI/Cond.c", b'            if (*p_lValue && oso_guest_switch_stale(p_SuperObjPerso,hNewSuperObjPerso,ulMask)) *p_lValue = 0;',
          b"""            { extern int oso_cs_signal(void *,void *,unsigned long,int);
              *p_lValue=oso_cs_signal(p_SuperObjPerso,hNewSuperObjPerso,ulMask,(int)*p_lValue); }""")
    after("AI/Cond.c", b'                        hCharacter2,ucChannelNumber,p_stTree);',
          b"""                if (*p_lValue && ucChannelNumber==2) {
                    extern int oso_cs_stale_grab(HIE_tdstSuperObject *,HIE_tdstSuperObject *,
                                                 HIE_tdstSuperObject *,AI_tdstNodeInterpret *);
                    if (oso_cs_stale_grab(p_SuperObjPerso,hCharacter1,hCharacter2,p_stTree)) *p_lValue=0;
                }""")
    after("AI/Operator.c", b'                hSuperObjPerso=oso_jano_position(p_SuperObjPerso,hSuperObjPerso);',
          b"""                { extern void *oso_cs_face(void *,void *,AI_tdstNodeInterpret *);
                  hSuperObjPerso=oso_cs_face(p_SuperObjPerso,hSuperObjPerso,p_stTree); }""")
    header = src / "oso_clark_switch.h"
    if header.exists():
        raise ValueError("Existing Clark switch header")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    return edits


def install(root):
    for path, data in patch(root / "Rayman2.exe/src").items():
        path.write_bytes(data)
