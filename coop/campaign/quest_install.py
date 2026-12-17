"""Install the PC quest adapters after targeting, sector and campaign hooks."""
from pathlib import Path


def travel(sub):
    """After Clark targeting. Keep the native F17 fallback for the movie observers."""
    fn = "AI/Function.c"
    decl = "extern int oso_clark_movie_waypoint(void *,void *,void *,void *,float *);"
    sub(fn, decl, decl + """
extern int oso_jano_travel_wp(void *,void *,void *,void *,float *);
extern void *oso_jano_travel_xy(void *,void *,void *,void *);""")
    wp = "                    p_stValue->uParam.p_stEngObjValue,p_stTree,&xReal))"
    sub(fn, wp, wp[:-1] + """ &&
                !oso_jano_travel_wp(p_SuperObjPerso,hNewSuperObjPerso,
                    p_stValue->uParam.p_stEngObjValue,p_stTree,&xReal))""")
    xy = "            xReal = fn_xExtendedDistanceBetweenPerso(hNewSuperObjPerso, p_SuperObjTarget, ucFlags);"
    sub(fn, xy, """            if (eFuncId==eFunc_DistanceXYToPerso)
                p_SuperObjTarget=oso_jano_travel_xy(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);
""" + xy)
    director = '#include "../oso_director.h"'
    sub("GAM/GameEng.c", director, director + '\n#include "../oso_jano_travel.h"')


def install(root):
    src = root / "Rayman2.exe/src"
    edits = {}

    def sub(name, old, new):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
        data = edits[path]
        old, new = old.encode("ascii"), new.encode("ascii")
        if data.count(old) != 1 or new in data:
            raise ValueError(f"{name}: missing, ambiguous or installed quest hook: {old!r}")
        edits[path] = data.replace(old, new)

    def after(name, anchor, extra):
        sub(name, anchor, anchor + extra)

    # Keep one original IPT evaluation. Only the exact native caller and
    # instruction cursor can supply a page or a menu edge.
    for just in (0, 1):
        call = '        pressed=oso_mine_movie_button(p_SuperObjPerso,hHandle,p_stTree,%d,pressed);'
        extra = '''
        extern long oso_clark_movie_button(void *,void *,void *,int,long);
        pressed=oso_clark_movie_button(p_SuperObjPerso,hHandle,p_stTree,%d,pressed);''' % just
        if just:
            extra += '''
        extern long oso_jano_button(void *,void *,void *,long);
        pressed=oso_jano_button(p_SuperObjPerso,hHandle,p_stTree,pressed);'''
        after("AI/Cond.c", call % just, extra)

    fn = "AI/Function.c"
    after(fn, 'extern int oso_morb_fade_running;', '''
extern int oso_clark_movie_waypoint(void *,void *,void *,void *,float *);
extern void *oso_clark_movie_target(void *,void *,void *,void *);''')
    anchor = '''            M_Full_GetSetParam_Float(p_stValue,distance);
            return p_stTree;
        }
    }
    p_SuperObjTarget = oso_aim_at(p_SuperObjPerso, p_SuperObjTarget);'''
    sub(fn, anchor, anchor.replace('    p_SuperObjTarget = oso_aim_at', '''    extern int oso_clark_wall_reject(void *,void *,void *,void *);
    if (oso_clark_wall_reject(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree)) {
        M_Full_GetSetParam_Float(p_stValue,MTH_C_InfinitPlus);
        return p_stTree;
    }
    p_SuperObjTarget=oso_clark_movie_target(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);
    p_SuperObjTarget = oso_aim_at'''))
    after(fn, '            hAimedPerso = M_GetSetParam_p_stSupObjValue(p_stValue);', '''
            hAimedPerso=oso_clark_movie_target(p_SuperObjPerso,hNewSuperObjPerso,hAimedPerso,p_stTree);''')
    wp = '            xReal = fn_xDistanceBetweenPersoAndWP(hNewSuperObjPerso, p_stValue->uParam.p_stEngObjValue);'
    sub(fn, wp, '''            if (!oso_clark_movie_waypoint(p_SuperObjPerso,hNewSuperObjPerso,
                    p_stValue->uParam.p_stEngObjValue,p_stTree,&xReal))
    ''' + wp)

    react = "GAM/ia_dnm.c"
    after(react, 'extern int oso_mushroom_due(void *);', '''
extern int oso_clark_movie_due(void *);
extern int oso_jano_choice_due(void *);''')
    after(react, 'oso_mushroom_due(p_stSuperObj)', ''' || oso_clark_movie_due(p_stSuperObj) ||
        oso_jano_choice_due(p_stSuperObj)''')
    after("GAM/GameEng.c", "        oso_hub_delegate_tick();", "\n        oso_jano_tick();")
    # Keep only active actors through the native hierarchy rebuild and
    # moving-sector test. Neither hook inserts an actor into a sector.
    game = "GAM/GameEng.c"
    after(game, 'void fn_vClearDynamicHierarchy(HIE_tdstSuperObject *_hSOCurrentSector)\n{', '''
    HIE_tdstSuperObject *oso_keep[3]={0};
    if (_hSOCurrentSector) oso_clark_retain(oso_keep);''')
    after(game, '            if (oso_keep_occupied_platform(hCharacter)) continue;', '''
            extern int oso_keep_bast_guide(void *);
            if (_hSOCurrentSector && oso_keep_bast_guide(hCharacter)) continue;
            if (hCharacter==oso_keep[0] || hCharacter==oso_keep[1] || hCharacter==oso_keep[2]) continue;''')
    anim = '            if (oso_plum_mirror_owns_animation(hCharacter)) bSkip=TRUE;'
    sub(game, anim, '''            extern int oso_clark_unseen(void *,int);
            if (bNoDisplay && p_stCurrentAnim && oso_clark_unseen(hCharacter,1)) bNoDisplay=FALSE;
''' + anim)
    sector = "GAM/Actions/SectInfo.c"
    after(sector, 'extern int oso_keep_occupied_platform(void *);', '''
extern int oso_clark_keep(void *);
extern int oso_keep_bast_guide(void *);''')
    after(sector, '&& !oso_keep_occupied_platform(_hCharacter)',
          ' && !oso_clark_keep(_hCharacter) && !oso_keep_bast_guide(_hCharacter)')
    after("AI/Intell.c", "            int oso_routed = 0;", '''
            extern int oso_clark_defer(void *,void *);
            extern void *oso_clark_wall_tree(void *,void *);
            if (!cNRule && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries) {
                if (oso_clark_defer(p_SuperObjPerso,p_stTree)) return C_ACTION_ENGINE_STOP;
                p_stTree=oso_clark_wall_tree(p_SuperObjPerso,p_stTree);
                if (!p_stTree) return C_ACTION_ENGINE_STOP;
            }''')
    # Jano reads field 13 at two menu sites. Procedure observers are passive.
    field = '''        M_AIFatalError(E_uwAIFatalNotValidField);
    }
    return ++p_stTree;'''
    sub("AI/Intell.c", field, '''        M_AIFatalError(E_uwAIFatalNotValidField);
    }
    else if (M_eFieldIdInterpret(p_stTree)==13) {
        extern long oso_jano_axis(void *,void *,long);
        long native=M_GetSetParam_lValue(p_stValue);
        M_GetSetParam_lValue(p_stValue)=oso_jano_axis(p_SuperObjPerso,p_stTree,native);
    }
    return ++p_stTree;''')
    after("AI/Intell.c", "    OSO_OBSERVE(oso_functions,eFuncId,-1);", '''
    if (eFuncId==158) {
        extern void oso_jano_plan(void *,void *);
        oso_jano_plan(p_SuperObjPerso,p_stTree-1);
    }''')
    proc = "AI/Procedur.c"
    after(proc, "            fn_vSetHitPointsMax(oso_object,ucValue);", '''
            if (ucValue==97 && oso_object && oso_object->h_StandardGame) {
                extern void oso_jano_signal(void *,void *,void *,unsigned);
                oso_jano_signal(p_SuperObjPerso,M_GetSuperObject(oso_object),p_stTree,ucValue);
            }''')
    after(proc, "            oso_temple_fight_before(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);",
          "\n            unsigned oso_jano_array_id=ucArrayId;")
    after(proc, "                oso_temple_fight_written(p_SuperObjPerso,p_stTree,ucArrayId==C_VALID_SET);", '''
                if ((ulIndex==1170 || ulIndex==1171) && ucArrayId==C_VALID_SET) {
                    extern void oso_clark_written(void *,void *,void *,unsigned,unsigned long,int);
                    oso_clark_written(p_SuperObjPerso,p_stTree,p_stMind,oso_jano_array_id,ulIndex,bState);
                }
                if (ulIndex==1119 && ucArrayId==C_VALID_SET) {
                    extern void oso_jano_written(void *,void *,void *,unsigned,unsigned long,int);
                    oso_jano_written(p_SuperObjPerso,p_stTree,p_stMind,oso_jano_array_id,ulIndex,bState);
                }''')
    anchor = "        GAM_fn_vAskToChangeLevel(fn_szGetStringFromTextOrStringParam(&stValue), ( ACP_tdxBool ) ( eProcedureId == eProc_ChangeMap ) );"
    sub(proc, anchor, '''        if (eProcedureId==eProc_ChangeMap && stValue.eType==E_vt_String) {
            extern void oso_jano_request(void *,void *,const char *);
            oso_jano_request(p_SuperObjPerso,p_stTree,stValue.uParam.szString);
        }
''' + anchor)
    travel(sub)
    for name in ("oso_clark_movie.h", "oso_jano_choice.h", "oso_jano_travel.h"):
        edits[src / name] = Path(__file__).with_name(name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
