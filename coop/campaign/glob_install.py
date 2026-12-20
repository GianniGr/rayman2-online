"""Install after Ly. patch(src) only prepares engine edits in memory."""
from pathlib import Path
import sys


def patch(src):
    edits={}

    def add(name,anchor,code,before=False):
        path=src/name
        if path not in edits:
            edits[path]=path.read_bytes()
            if b"oso_glob_" in edits[path]:
                raise ValueError(f"Existing Globox edits in {name}")
        data=edits[path]
        if data.count(anchor)!=1:
            raise ValueError(f"Missing or ambiguous Globox hook in {name}: {anchor!r}")
        nl=b"\r\n" if b"\r\n" in data else b"\n"
        code=code.replace(b"\n",nl)
        edits[path]=data.replace(anchor,code+nl+anchor if before else anchor+nl+code)

    # Only the unseen term. Earth subsequently extends this same expression.
    add("GAM/GameEng.c",b"extern int oso_morb_deck_near(void *);",
        b"""#ifdef RAYMAN2_REGRESS
struct tdstAnim3d_;
static int oso_glob_guard_animation(void *,const struct tdstAnim3d_ *);
#endif""")
    add("GAM/GameEng.c",b"                    && !oso_morb_deck_near(hCharacter))",
        b"""#ifdef RAYMAN2_REGRESS
                    && !oso_glob_guard_animation(hCharacter,p_stCurrentAnim)
#endif""",True)
    add("GAM/GameEng.c",b'#include "../oso_staged_teleport.h"',
        b'#include "../oso_glob_rescue.h"',True)
    add("GAM/GameEng.c",b'        oso_staged_tick();',b'        oso_glob_flower_tick();')
    add("AI/Operator.c",b'            int oso_id=(int)M_ucVarIdInterpret(p_stTree);',
        b'''            if (oso_id==78) {
                extern void *oso_glob_attack_target(void *,void *,AI_tdstNodeInterpret *);
                hSuperObjPerso=oso_glob_attack_target(p_SuperObjPerso,hSuperObjPerso,p_stTree);
            }''')
    add("AI/Function.c",b'p_SuperObjPersoGenerated = fn_p_stAllocateAlways(otObjectModelType, gp_stDynamicWorld, p_SuperObjPerso, 0, &stMatrix);',
        b'''                    { extern void oso_glob_flower_spawn(void *,void *,void *,void *);
                      oso_glob_flower_spawn(p_SuperObjPerso,p_stEngineObject,p_SuperObjPersoGenerated,p_stTree); }''')
    add("GAM/ia_dnm.c",b'extern int oso_sector_controller_due(void *);',
        b'extern int oso_glob_due(void *);')
    add("GAM/ia_dnm.c",b'oso_visible || oso_grapple_due(p_stSuperObj) ||',
        b'        oso_glob_due(p_stSuperObj) ||')
    add("AI/Intell.c",b'#include "../oso_ai_watch.h"',b'''extern void *oso_glob_running;
extern void *oso_glob_operand(void *,AI_tdstNodeInterpret *);
extern int oso_glob_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                         AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);''')
    add("AI/Intell.c",b'    return a_stTypeTable[M_GetTypeInterpret(p_stTree)].p_fn_p_stEvalTypePtr(',
        b'''    if (oso_glob_running && oso_glob_running==p_SuperObjPerso) {
        void *object=oso_glob_operand(p_SuperObjPerso,p_stTree);
        if (object) {
            M_GetSetParam_p_stEngineObjValue(p_stValue)=object;
            M_GetSetParam_Type(p_stValue)=E_vt_Perso;
            return p_stTree+1;
        }
    }''',True)
    add("AI/Intell.c",b'            if (oso_routed<0) {',
        b'''            if (!oso_routed)
                oso_routed=oso_glob_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                         ucIndTabAction>=ucTableNbEntries);''',True)
    add("AI/Cond.c",b'    hFather  = (HIE_tdstSuperObject *)AI_M_GetSetParam_p_stSupObjValue(&stParam);',
        b'''    if (hFather==p_SuperObjPerso && hNewSuperObjPerso==g_stEngineStructure.g_hMainActor) {
        extern int oso_glob_flower_ignore_main(void *,void *,void *);
        if (oso_glob_flower_ignore_main(p_SuperObjPerso,hNewSuperObjPerso,p_stTree))
            return p_stTree; /* C104 initialized its result to FALSE */
    }''')
    for just in (0,1):
        add("AI/Cond.c",b'pressed=oso_ly_button(p_SuperObjPerso,hHandle,p_stTree,%d,pressed); }'%just,
            b'''        { extern long oso_glob_button(void *,void *,void *,int,long);
          pressed=oso_glob_button(p_SuperObjPerso,hHandle,p_stTree,%d,pressed); }'''%just)
    add("AI/Procedur.c",b'            fn_vSetHitPointsMax(oso_object,ucValue);',
        b'''            { extern void oso_glob_signal(void *,void *,void *,unsigned);
              oso_glob_signal(p_SuperObjPerso,p_stTree,oso_object,ucValue); }''')
    add("AI/Procedur.c",b'              oso_mine_movie_killed(p_SuperObjPerso,p_stTree,hKilledObject); }',
        b'''            { extern void oso_glob_retired(void *,void *,void *);
              oso_glob_retired(p_SuperObjPerso,p_stTree,hKilledObject); }''')
    add("AI/Procedur.c",b'          extern void oso_ly_bit(void *,void *,void *,unsigned long,unsigned long);',
        b'''          extern void oso_glob_bit(void *,void *,void *,unsigned long,unsigned long);
          oso_glob_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                       fn_ulStandardGameGetCustomBits(hStdGame));''')
    add("AI/Procedur.c",b'                        fn_vSetHitPointsInit(hPerso,(unsigned char)M_GetSetParam_lValue(&stParam));',
        b'''                        { extern void oso_glob_saved(void *,void *,void *,unsigned);
                          oso_glob_saved(p_SuperObjPerso,p_stTree,hPerso,
                                         (unsigned char)M_GetSetParam_lValue(&stParam)); }''')
    add("AI/Procedur.c",b'        GAM_fn_vAskToChangeLevel(fn_szGetStringFromTextOrStringParam(&stValue), ( ACP_tdxBool ) ( eProcedureId == eProc_ChangeMap ) );',
        b'''        if (eProcedureId==eProc_ChangeMap && stValue.eType==E_vt_String) {
            extern void oso_glob_request(void *,void *,const char *);
            oso_glob_request(p_SuperObjPerso,p_stTree,stValue.uParam.szString);
        }''',True)
    return edits


def install(checkout):
    src=Path(checkout)/"Rayman2.exe/src"
    if b"oso_glob_edge" not in (src/"oso_director.h").read_bytes() or \
       b"oso_glob_replay" not in (src/"oso_staged_teleport.h").read_bytes():
        raise ValueError("Missing Globox kit integration")
    edits=patch(src)
    for name in ("oso_glob_rescue.h","oso_glob_sites.h"):
        if (src/name).exists():
            raise ValueError(f"Existing {name}")
        edits[src/name]=Path(__file__).with_name(name).read_bytes()
    for path,data in edits.items():
        path.write_bytes(data)


if __name__=="__main__":
    install(sys.argv[1])
