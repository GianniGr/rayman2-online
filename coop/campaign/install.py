"""Install after copying the kit's oso.h. No code enabled outside regression runs."""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def sub(file, old, new):
        path = src / file
        raw = edits.get(path, path.read_bytes().replace(b'\r\n', b'\n'))
        if raw.count(old) != 1:
            raise ValueError(f'Expected unique campaign hook in {file}: {old[:48]!r}')
        edits[path] = raw.replace(old, new)

    sub('oso.h', b'#include "oso_net.h"',
        b'#include "oso_net.h"')
    anchor = b'static void oso_keyboard(unsigned char *keys)'
    sub('oso.h', anchor, b'#include "oso_campaign.h"\n' + anchor)
    # GameEng skips director_flush on wipe. Reconcile before publishing
    # any part of the frame, even when the optional observers are gone.
    anchor = b'        /* The relay selects a single clock for each recipient'
    sub('oso.h', anchor, b'        { extern void oso_razor_movie_check(void); oso_razor_movie_check(); }\n' + anchor)
    # Full-map cinematics honor native Enter even when seat one is empty.
    # Never release the scene token or fabricate an exit from the vote.
    anchor = b'    oso_primary_held=0;\n'
    sub('oso.h', anchor, anchor +
        b'    if (oso_scene_active()) {\n'
        b'        extern unsigned long oso_shared_prompt(void);\n'
        b'        oso_primary_input.sampled = 0;\n'
        b'        if (!oso_tutorial_scene() && !oso_shared_prompt() && oso_campaign_skip()) keys[oso_credits_group ? 0x01 : 0x1C] = INO_C_ucKeyDown;\n'
        b'        return;\n    }\n')
    sub('oso.h', b'            FILE *signal = oso_open("/wipe.txt","wt");\n'
        b'            if (signal) { fprintf(signal,"%lu\\n",tick); fclose(signal); gs_lFrames = 0; }',
        b'            oso_campaign_wipe(tick);')
    world = b'void oso_world(double x, double y, double z)\n'
    sub('oso.h', world, br"""/* Never wait on the relay. The ordinary poll remains authoritative. */
static void oso_opening_published(void)
{
#if defined(_WIN32) && defined(_MSC_VER)
    static unsigned remaining=6;
    static HANDLE hint;
    if (!remaining) return;
    if (remaining==6) {
        const char *name=getenv("OSO_OPENING_EVENT");
        const char prefix[]="Local\\RayTogether-World-";
        if (name && !strncmp(name,prefix,sizeof prefix-1) && strlen(name)==sizeof prefix-1+32 &&
            strspn(name+sizeof prefix-1,"0123456789abcdef")==32)
            hint=OpenEventA(EVENT_MODIFY_STATE,FALSE,name);
        if (!hint) { remaining=0; return; }
    }
    if (!SetEvent(hint) || !--remaining) {
        CloseHandle(hint);
        hint=NULL;
        remaining=0;
    }
#endif
}

""" + world)
    anchor = b'    fflush(out);\n    oso_pace();'
    sub('oso.h', anchor,
        b'    if (fflush(out) == 0 && !ferror(out)) { oso_opening_published(); oso_campaign_step(tick); }\n'
        b'    else { oso_last_campaign_tick = 0; oso_cancel_finale(); }\n    oso_pace();')
    anchor = b'    strcpy(p_stEng->szNextLevelName, gs_szLevel);'
    sub('app/regress.c', anchor, anchor + b'\n    oso_campaign_entry(p_stEng->szNextLevelName);')
    anchor = b'        gs_lLevelStart = (long)gs_ulFrame;\n    } else if (gs_lLevelStart < 0 && gs_iNbLevel > 1'
    sub('app/regress.c', anchor, b'        oso_campaign_entry(NULL);\n' + anchor)

    # Record the last frame using the same hash routine as a timed finish.
    anchor = b'void __cdecl REGRESS_fn_vBeforeFrame(void)\n{'
    raw = edits[src / 'app/regress.c']
    start = raw.index(b'    if (gs_ulFrame > 0) {', raw.index(anchor))
    end = raw.index(b'    if (gs_lLevelStart >= 0', start)
    final_frame = raw[start:end]
    sub('app/regress.c', final_frame, b'    oso_record_last_frame();\n')
    # Keep one diagnostic per second for long-running dedicated hosts.
    # Client and regression runs still log every frame.
    final_frame = (b'    if (getenv("OSO_LONG_SESSION") && getenv("OSO_DIR") && '
                   b'(gs_ulFrame % 60u)) return;\n' + final_frame)
    sub('app/regress.c', anchor, b'static void oso_record_last_frame(void)\n{\n' + final_frame +
        b'}\n\nvoid oso_campaign_change(void)\n{\n'
        b'    if (oso_campaign_publish()) {\n'
        b'        oso_record_last_frame();\n        fn_vFinish();\n    }\n}\n\n' + anchor)
    # Use the harness's normal exit path. A Win32 quit message on the
    # simulation thread does not reliably reach the window thread.
    sub('app/regress.c', b'    oso_record_last_frame();\n    if (gs_lLevelStart >= 0',
        b'    oso_record_last_frame();\n'
        b'    if (getenv("OSO_DIR") && getenv("OSO_STOP")) {\n'
        b'        FILE *stop = fopen(getenv("OSO_STOP"),"rb");\n'
        b'        if (stop) { fclose(stop); fn_vFinish(); }\n'
        b'    }\n    if (gs_lLevelStart >= 0')
    anchor = b'    case E_EM_ModeChangeLevel:\n'
    sub('GAM/Engine.c', anchor, anchor + b'#ifdef RAYMAN2_REGRESS\n'
        b'        { extern void oso_campaign_change(void); oso_campaign_change(); }\n#endif\n')
    # Evaluate each button condition once. Host dialogue and the vacant-P1
    # results controller own separate, actor-scoped input policies.
    anchor = b'case eCond_JustPressedBut:  *p_lValue = (long)IPT_fn_bIsJustValidated(hHandle);   return p_stTree;'
    sub('AI/Cond.c', anchor, b'''case eCond_JustPressedBut: {
        extern long oso_tutorial_button(void *, long);
        extern long oso_shared_button(void *,void *,void *,long);
        extern long oso_hub_button(void *,void *,long);
        extern long oso_jail_button(void *,void *,void *,long);
        extern long oso_ski_movie_button(void *,void *,void *,long);
        extern long oso_razor_movie_button(void *,void *,void *,long);
        extern long oso_mine_movie_button(void *,void *,void *,int,long);
        extern long oso_bonus_button(void *,void *,int,long);
        long pressed=oso_tutorial_button(p_SuperObjPerso,(long)IPT_fn_bIsJustValidated(hHandle));
        pressed=oso_shared_button(p_SuperObjPerso,hHandle,p_stTree,pressed);
        pressed=oso_hub_button(p_SuperObjPerso,hHandle,pressed);
        pressed=oso_mine_movie_button(p_SuperObjPerso,hHandle,p_stTree,1,pressed);
        pressed=oso_jail_button(p_SuperObjPerso,hHandle,p_stTree,pressed);
        pressed=oso_ski_movie_button(p_SuperObjPerso,hHandle,p_stTree,pressed);
        pressed=oso_razor_movie_button(p_SuperObjPerso,hHandle,p_stTree,pressed);
        *p_lValue = oso_bonus_button(p_SuperObjPerso,hHandle,1,pressed);
        return p_stTree;
    }''')
    anchor = b'case eCond_PressedBut:      *p_lValue = (long)IPT_fn_bIsValidated(hHandle);       return p_stTree;'
    sub('AI/Cond.c', anchor, b"""case eCond_PressedBut: {
        extern long oso_rescue_button(void *, long);
        extern long oso_poloc_button(void *,void *,void *,long);
        extern long oso_mine_movie_button(void *,void *,void *,int,long);
        extern long oso_recap_button(void *,void *,long);
        extern long oso_bonus_button(void *,void *,int,long);
        long pressed = oso_rescue_button(p_SuperObjPerso,(long)IPT_fn_bIsValidated(hHandle));
        pressed=oso_poloc_button(p_SuperObjPerso,hHandle,p_stTree,pressed);
        pressed=oso_recap_button(p_SuperObjPerso,hHandle,pressed);
        pressed=oso_mine_movie_button(p_SuperObjPerso,hHandle,p_stTree,0,pressed);
        *p_lValue = oso_bonus_button(p_SuperObjPerso,hHandle,0,pressed);
        return p_stTree;
    }""")
    install_director(sub)
    install_ski_dock(sub)
    install_ski_rescue(sub)
    install_text_streams(sub)
    file = 'AI/Procedur.c'
    kill = b'fn_vKillEngineObjectOrAlwaysByPointer(hKilledObject);'
    raw = edits[src / file]
    start = raw.index(b'    case eProc_KillPerso:')
    anchor = raw[start:raw.index(kill, start)+len(kill)]
    sub(file,anchor,anchor+b'''
            { extern void oso_temple_fight_killed(void *,void *,void *);
              oso_temple_fight_killed(p_SuperObjPerso,p_stTree,hKilledObject); }
            { extern void oso_mine_movie_killed(void *,void *,void *);
              oso_mine_movie_killed(p_SuperObjPerso,p_stTree,hKilledObject); }''')
    return edits


def install_ski_dock(sub):
    # Keep the dispatch anchor for the later prelude observer. The nested
    # Et at n2 has depth 3 and cannot re-enter this outer-condition hook.
    anchor = b'  p_stTree = p_fn_p_stConditionFunctionPtr(p_SuperObjPerso,p_stTree,&lValue);'
    sub('AI/Intell.c', anchor, b"""#ifdef RAYMAN2_REGRESS
  extern int oso_ski_dock(HIE_tdstSuperObject *,AI_tdstNodeInterpret **,long *);
  if (!(eCondId==eCond_Et && g_ucNRule==2 && p_stTree[-1].ucDepth==2 &&
        oso_ski_dock(p_SuperObjPerso,&p_stTree,&lValue)))
#endif
""" + anchor)


def install_ski_rescue(sub):
    # Reuse the single evaluated button and the post-P174 observation.
    # Leave the Mine calls intact for the later quest installer.
    for just in (0, 1):
        anchor = b'        *p_lValue = oso_bonus_button(p_SuperObjPerso,hHandle,%d,pressed);' % just
        sub('AI/Cond.c', anchor, (
            b'        extern long oso_ski_rescue_button(void *,void *,void *,int,long);\n'
            b'        pressed=oso_ski_rescue_button(p_SuperObjPerso,hHandle,p_stTree,%d,pressed);\n'
            % just) + anchor)
    anchor = b'       if (ulMask==(1ul<<28)) {'
    sub('AI/Procedur.c', anchor, anchor + b'''
           extern void oso_ski_rescue_bit(void *,void *,void *,unsigned long,unsigned long);
           oso_ski_rescue_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                              fn_ulStandardGameGetCustomBits(hStdGame));''')


def install_text_streams(sub):
    # TextAffiche has already consumed all five arguments before acquiring
    # a stream. Failed glyph creation used to commit a zero cursor to slot
    # zero (often the movie itself), replaying dialogue commands indefinitely.
    file = 'AI/FuncRay2.c'
    anchor = b'#include "GAM/TextFrmt.h"'
    sub(file, anchor, anchor + b'\n#include "GAM/Objinit.h"')
    anchor = b'ucNumberOfCurrentTextAffiche = TFMT_ucNumberOfCurrentTextAffiche( p_SuperObjPersoTreated );'
    sub(file, anchor, anchor + b'''
        if (ucNumberOfCurrentTextAffiche >= MAX_TEXTAFFICHE) {
            M_Full_GetSetParam_Integer(p_stValue, 0);
            return p_stTree;
        }''')
    anchor = b'ucNumberOfCurrentTextAffiche = TFMT_ucSetNumber4CurrentTextAffiche();'
    sub(file, anchor, anchor + b'''
                    if (ucNumberOfCurrentTextAffiche >= MAX_TEXTAFFICHE) {
                        fn_vKillEngineObjectOrAlwaysByPointer(HIE_fn_hGetSuperObjectObject(p_SuperObjPersoGenerated));
                        M_Full_GetSetParam_Integer(p_stValue, 0);
                        return p_stTree;
                    }''')
    anchor = b'    g_stInfoTextAffiche[ucNumberOfCurrentTextAffiche].bFirstInit             = bFirstTime;'
    sub(file, anchor, b'''    if (!p_SuperObjPersoGenerated) {
        M_Full_GetSetParam_Integer(p_stValue, 0);
        return p_stTree;
    }
''' + anchor)


def install_portals(sub):
    # Evaluate each AI operand exactly once. Reuse the game's own transformed
    # sphere centres for the contact test, origins for its activation range.
    for center, start, end in (
        (1, b'\thBoundingSphere1 = (GEO_tdxHandleToBoundingSphere)p_SuperObjTarget->hBoundingVolume;',
         b'\tMTH3D_M_vSubVector(&stVect,p_stCenter1,p_stCenter2);'),
        (0, b'    MTH3D_M_vSubVector(&stVect,\n        POS_fn_vGetTranslationVectorReadOnly(p_SuperObjTarget->hGlobalMatrix),',
         b'        POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix));'),
    ):
        prefix = b'    p_SuperObjTarget = oso_aim_at(p_SuperObjPerso, p_SuperObjTarget);\n\n'
        pad = b'\t' if center else b'    '
        result = b'M_Full_GetSetParam_Float(p_stValue, MTH_fn_fSquareRootOpt(MTH3D_M_xSqrVector(&stVect)));'
        morb = b'' if center else b'''
    {
        extern int oso_morb_distance(void *,void *,void *,void *,float *);
        extern int oso_guide_range_closed(void *,void *,void *,void *);
        if (oso_guide_range_closed(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree)) {
            M_Full_GetSetParam_Float(p_stValue,MTH_C_InfinitPlus);
            return p_stTree;
        }
        float distance;
        if (oso_morb_distance(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,&distance)) {
            M_Full_GetSetParam_Float(p_stValue,distance);
            return p_stTree;
        }
    }
'''
        sub('AI/Function.c', prefix + start, morb + prefix + b'''
    {
        extern int oso_portal_choices(void *, void *, void *, void **, int);
        extern void oso_ai_observe(void *, unsigned, const char *, int);
        void *choices[4];
        int scoped = oso_portal_choices(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,choices,%d);
        int i, seat = 0;
        MTH_tdxReal best = MTH_C_InfinitPlus, distance;
        for (i=0; i<(scoped ? 4 : 1); ++i) {
            if (scoped) {
                if (!choices[i]) continue;
                hNewSuperObjPerso = p_SuperObjPerso;
                p_SuperObjTarget = choices[i];
            }
''' % center + start)
        sub('AI/Function.c', end + b'\n\n' + pad + result, end + b'''
            distance = MTH3D_M_xSqrVector(&stVect);
            if (!scoped || (distance >= 0 && distance < best)) {
                best = distance;
                seat = i+1;
            }
        }
        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"%s",seat);
        M_Full_GetSetParam_Float(p_stValue, seat ? MTH_fn_fSquareRootOpt(best) : MTH_C_InfinitPlus);
    }''' % (b'PORTAL_CENTER_SEAT' if center else b'PORTAL_RANGE_SEAT'))


def install_guardian_watch(sub):
    """Report already evaluated numeric operands for the optional actor 14 watch."""
    file='AI/Cond.c'
    anchor=b'#include "AI/AI_globals.h"'
    sub(file,anchor,anchor+b'\nextern long oso_ai_watch;\n'
        b'extern void oso_ai_observe(void *, unsigned, const char *, int);')
    anchor=b'            unsigned long  ulCustomBits = fn_ulStandardGameGetCustomBits(M_GetMSHandle(hNewSuperObjPerso,StandardGame));'
    sub(file,anchor,anchor+b'''
            if (oso_ai_watch==14 && hNewSuperObjPerso==p_SuperObjPerso)
                oso_ai_observe(p_SuperObjPerso,g_ucNRule,"SELF_CUSTOM_MASK",(int)ulMask);''')
    anchor=b'                *p_lValue = (M_GetSetParam_lValue(&stParam1) == M_GetSetParam_lValue(&stParam2));'
    sub(file,anchor,anchor+b'''
                if (oso_ai_watch==14 && lIsFloat==E_vt_Integer) {
                    long left=M_GetSetParam_lValue(&stParam1), right=M_GetSetParam_lValue(&stParam2);
                    if (left>=0 && left<=255 && right>=0 && right<=255) {
                        oso_ai_observe(p_SuperObjPerso,g_ucNRule,"INTEGER_EQ_LEFT",(int)left);
                        oso_ai_observe(p_SuperObjPerso,g_ucNRule,"INTEGER_EQ_RIGHT",(int)right);
                    }
                }''')


def install_director(sub):
    install_guardian_watch(sub)
    anchor = b'            p_stTree = AI_M_GetNodeInterpretN(AI_M_GetRuleN(p_stIntelligence, cNRule), 0);'
    sub('AI/Intell.c', anchor, anchor + b'''
#ifdef RAYMAN2_REGRESS
        if (cNRule<=1 && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries) {
            extern int oso_guardian_defer(void *,void *);
            if (oso_guardian_defer(p_SuperObjPerso,p_stTree)) continue;
        }
#endif''')
    anchor = b'M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);'
    sub('AI/Intell.c', anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
    {
        extern void *oso_guardian_player_ref(void *,void *,void *);
        M_GetSetParam_p_stEngineObjValue(p_stValue) =
            oso_guardian_player_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));
    }
#endif""")
    install_portals(sub)
    op = 'AI/Operator.c'
    anchor = b'#include "AI/EnumOper.h"'
    sub(op, anchor, anchor + b'\n#include "../oso_mine_docks.h"')
    store = (b'\tfn_vSetFieldOrDsgVarForAffectOperator(hSuperObjPerso,eTypeInterpret,'
             b'ucVarId,ucIndex,eFieldId,p_stValue);')
    sub(op, store, b'''  {
        OsoMineDockSample oso_sample;
        int oso_dock = eOperatorId==eOperator_PlusPlusAffect && !ucXYZflag &&
            eTypeInterpret==E_ti_DsgVarRef && ucVarId==11 && !ucIndex &&
            hSuperObjPerso==p_SuperObjPerso &&
            oso_mine_dock_begin(&oso_sample,p_SuperObjPerso,p_stTree);
    ''' + store + b'''
        if (oso_dock) oso_mine_dock_end(&oso_sample);
      }''')
    # One opt-in diagnostic for the actual interpreter dispatches. Conditions
    # can consume input, so observe their original return exactly once.
    ai = 'AI/Intell.c'
    anchor = b'#include "AI/AI_types.h"'
    sub(ai,anchor,anchor+b'\n#include "../oso_ai_watch.h"\n'
        b'extern int oso_skip_death_display(void *,void *,void *);')
    anchor = b'        fn_p_fn_pGetOperatorFunctionPtr(eOperatorId);'
    sub(ai,anchor,anchor+b'''
    if (eOperatorId==eOperator_Affect && p_stTree->eType==E_ti_Operator &&
        p_stTree->uId.eOperatorId==eOperator_Dot) {
        extern int oso_remote_camera_mode(void *,void *);
        if (oso_remote_camera_mode(p_SuperObjPerso,p_stTree)) {
            M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
            return p_stTree+4;
        }
    }''')
    # Keep the original evaluation statement intact for the later Water_10
    # installer. Its specialized hook still handles every school reaction.
    anchor = b'    p_stTree = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, p_stValue);'
    sub(ai,anchor,b'''    if (ucDepthInit==1 && g_ucNRule==1 && !g_ucIsInMacro && g_p_stIntelligence &&
        oso_skip_death_display(p_SuperObjPerso,g_p_stIntelligence,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_CONTINUE);
        p_stTree=fn_p_stSkipThisArgument(p_stTree);
    } else {
''' + anchor + b'\n    }')
    for anchor,call in (
        (b'  p_stTree = p_fn_p_stConditionFunctionPtr(p_SuperObjPerso,p_stTree,&lValue);',
         b'oso_conditions,eCondId,lValue!=FALSE'),
        (b'        fn_p_fn_pGetFunctionFunctionPtr(eFuncId);',b'oso_functions,eFuncId,-1'),
        (b'    p_fn_p_stProcedureFunctionPtr = fn_p_fn_pGetProcedureFunctionPtr(eProcedureId);',
         b'oso_procedures,eProcedureId,-1'),
        (b'    unsigned long         eMetaActionId;',b'oso_actions,M_eMetaActionIdInterpret(p_stTree),-1')):
        sub(ai,anchor,anchor+b'\n    OSO_OBSERVE('+call+b');')
    # A non-returning actor receives its final native flags before this hook.
    anchor = (b'            M_UnactivateObject(p_stObject);\n    }\n\n'
              b'    SND_fn_vKillObjectSound2')
    sub('GAM/Objinit.c',anchor,
        b'            M_UnactivateObject(p_stObject);\n'
        b'        if (fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) == OI_NeverBackWhenTaken &&\n'
        b'            fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame) && !M_ObjectIsActivable(p_stObject)) {\n'
        b'            extern void oso_director_retired(void *);\n'
        b'            extern void oso_combat_retired(void *);\n'
        b'            oso_director_retired(M_GetSuperObject(p_stObject));\n'
        b'            oso_combat_retired(M_GetSuperObject(p_stObject));\n'
        b'        }\n    }\n\n    SND_fn_vKillObjectSound2')
    # Only an accepted same-map link has a resolved destination. On Morb's
    # signed path keep the loaded map spelling and the key Basic just used
    # for the successful lookup. The general level loader discards the high
    # word when starting from submap zero and copies the lowercase literal.
    anchor = b'                    fn_vSetLevelName(szNewLevelName);'
    sub('GAM/Basic.c', anchor, b'''                    {
                        extern int oso_morb_resolved(void *,const char *,const MTH3D_tdstVector *);
                        extern void oso_submap_arrived(void *);
                        if (oso_morb_resolved(p_stSO,szNewLevelName,&p_stPosition->stTranslationVector))
                            g_stEngineStructure.lSubMapNumber = GAM_M_MakeSubMapNumber(lSubMap,lEntry);
                        else
                            fn_vSetLevelName(szNewLevelName);
                        oso_submap_arrived(p_stSO);
                    }''')
    anchor = b'#include "../oso_view.h"'
    sub('GAM/GameEng.c', anchor, anchor + b'\n#include "../oso_director.h"')
    anchor = b'        oso_view_apply();'
    sub('GAM/GameEng.c', anchor, b'        oso_director_flush();\n' + anchor)
    anchor = b'        { extern void oso_campaign_change(void); oso_campaign_change(); }\n#endif\n'
    sub('GAM/Engine.c', anchor, anchor +
        b'        { extern void oso_director_reset(void); oso_director_reset(); }\n')

    # Thread the actual target through all six calls, including both branches
    # of ChangeMyComportIntelligenceAndReflex. Preserve the engine's return logic.
    file = 'AI/Procedur.c'
    anchor = b'      unsigned long ulMask = (1 << (M_GetSetParam_lValue(&stParam) - 1));'
    sub(file,anchor,anchor+b'\n      unsigned long oso_bits_before=ulCurrentBits;')
    anchor = (b'      fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);\n'
              b'    }\n    break;\n\n  case eProc_ChangeManyCustomBits:')
    sub(file,anchor,anchor.replace(b'\n    }',b'''
      if (ulMask==(1ul<<16) && !(oso_bits_before & ulMask) &&
          p_SuperObjPerso==hNewSuperObjPerso &&
          (fn_ulStandardGameGetCustomBits(hStdGame)&ulMask)) {
          extern void oso_guardian_world_bit(void *);
           oso_guardian_world_bit(hNewSuperObjPerso);
       }
       if (ulMask==(1ul<<27)) {
           extern void oso_mine_movie_bit(void *,void *,void *,unsigned long,unsigned long);
           oso_mine_movie_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                              fn_ulStandardGameGetCustomBits(hStdGame));
       }
       if (ulMask==(1ul<<28)) {
           extern void oso_temple_fight_bit(void *,void *,void *,unsigned long,unsigned long);
           oso_temple_fight_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                                fn_ulStandardGameGetCustomBits(hStdGame));
       }
       if (ulMask==GAM_C_CustBitNoMechanic && p_SuperObjPerso==hNewSuperObjPerso) {
           extern void oso_razor_death_bit(void *,void *,unsigned long);
           oso_razor_death_bit(p_SuperObjPerso,p_stTree,oso_bits_before);
       }
    }'''))
    anchor = b'        AI_g_p_stMainActor = M_GetSetParam_p_stSupObjValue(&stValue);'
    sub(file,anchor,anchor+b'\n        { extern void oso_bonus_swap(void *); extern void oso_ski_swap(void *);\n'
                           b'          extern void oso_ski_loss_swap(void *,void *);\n'
                           b'          extern void oso_ski_movie_swap(void *,void *);\n'
                           b'          extern void oso_mine_swap(void *);\n'
                           b'          extern void oso_mine_loss_swap(void *,void *);\n'
                           b'          oso_mine_swap(p_SuperObjPerso);\n'
                           b'          oso_mine_loss_swap(p_SuperObjPerso,p_stTree);\n'
                           b'          oso_bonus_swap(p_SuperObjPerso); oso_ski_swap(p_SuperObjPerso);\n'
                           b'          oso_ski_movie_swap(p_SuperObjPerso,p_stTree);\n'
                           b'          oso_ski_loss_swap(p_SuperObjPerso,p_stTree); }')
    anchor = b'    case eProc_ChangeMapNoAutosave:\n    case eProc_ChangeMap:'
    # stValue is already evaluated. Never resolve a text handle on a rejected
    # request or move the online save lock past the native call.
    sub(file, anchor, anchor + b'\n        { extern int oso_script_exit_map(void *,void *,int,const char *);\n'
        b'          extern void oso_trace_map_guard(void *, int, int, int, const char *);\n'
        b'          int allowed = oso_script_exit_map(p_SuperObjPerso,p_stTree,\n'
        b'              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL);\n'
        b'          oso_trace_map_guard(p_SuperObjPerso, allowed, oso_online_save_lock,\n'
        b'              eProcedureId == eProc_ChangeMap, stValue.eType == E_vt_String ? stValue.uParam.szString : NULL);\n'
        b'          if (!allowed) return p_stTree; }')
    anchor = b'\tcase eProc_SetBooleanInArray:\n\t\t{'
    sub(file, anchor, anchor + b'''
            extern int oso_shell_exit_before(void *,void *,void *,unsigned,unsigned long,int);
            extern void oso_shell_exit_written(int);
            extern void oso_temple_fight_before(void *,void *,void *,unsigned,unsigned long,int);
            extern void oso_temple_fight_written(void *,void *,int);
            oso_temple_fight_before(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);
            int mounted=oso_shell_exit_before(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);
            if (mounted<0) return p_stTree;''')
    anchor = b'ucArrayId = fn_ucSetDsgVar(ucArrayId , (unsigned char)ulPos , p_stMind , &stParam);'
    sub(file, anchor, anchor + b'''
                oso_temple_fight_written(p_SuperObjPerso,p_stTree,ucArrayId==C_VALID_SET);
                if (mounted) oso_shell_exit_written(ucArrayId==C_VALID_SET);''')
    anchor = b'        GAM_fn_vAskToChangeLevel(fn_szGetStringFromTextOrStringParam(&stValue), ( ACP_tdxBool ) ( eProcedureId == eProc_ChangeMap ) );'
    sub(file,anchor,anchor+b'\n        { extern void oso_note_map_caller(void *, int);\n'
        b'          extern void oso_razor_request(void *,int,const char *);\n'
        b'          oso_razor_request(p_SuperObjPerso,eProcedureId == eProc_ChangeMap,\n'
        b'              stValue.eType == E_vt_String ? stValue.uParam.szString : NULL);\n'
        b'          oso_note_map_caller(p_SuperObjPerso, eProcedureId == eProc_ChangeMap); }')
    anchor = b'    lTimer = fn_lGetActionParamlValue(0, p_SuperObjPerso);'
    sub('AI/ActMain.c',anchor,anchor+b'\n    { extern void oso_razor_wait(void *,long);\n'
        b'      oso_razor_wait(p_SuperObjPerso,lTimer); }\n'
        b'    { extern void oso_mine_loss_wait(void *,void *,long);\n'
        b'      oso_mine_loss_wait(p_SuperObjPerso,p_stTree,lTimer); }\n'
        b'    { extern void oso_razor_recovery_wait(void *,void *,long);\n'
        b'      oso_razor_recovery_wait(p_SuperObjPerso,p_stTree,lTimer); }')
    prefix = b'static void AI_v_InternalChangeComportProcedure('
    for space in (b' ', b'\n    '):
        key = prefix + space + b'AI_tdstIntelligence *p_stIntelOrReflex,'
        sub(file, key, prefix + b'HIE_tdstSuperObject *oso_target, int oso_reflex,' +
            space + b'AI_tdstIntelligence *p_stIntelOrReflex,')
    call = b'AI_v_InternalChangeComportProcedure('
    for channel, field in enumerate((b'Intelligence', b'Reflex')):
        for space, suffix, target in (
                (b'', b'M_GetSetParam_pComport(&stParam)', b'p_stAimedObject'),
                (b'\n        ', b'stParam.uParam.p_stEngObjValue', b'p_SuperObjPerso'),
                (b'', (b'p_stIntellComport', b'      p_stReflexComport')[channel],
                 b'p_SuperObjPerso')):
            tail = space + b'AI_M_p_stGet' + field + b'(p_stMind), ' + suffix
            sub(file, call + tail, call + target + b', ' + str(channel).encode() + b',' + tail)
    before = b'    if (p_stIntelOrReflex->p_stCurrentComport != p_stComport)'
    sub(file, before, b'    void *oso_old = p_stIntelOrReflex->p_stCurrentComport;\n' + before)
    anchor = (b'            fn_vSetProcedureActionReturn(AI_C_ACTION_CHANGE_COMPORT);\n'
              b'        }\n')
    sub(file, anchor, anchor +
        b'        if (p_stComport && p_stIntelOrReflex->p_stCurrentComport == p_stComport) {\n'
        b'            extern void oso_director_change(void *, int, void *, void *);\n'
        b'            oso_director_change(oso_target, oso_reflex, p_stIntelOrReflex, oso_old);\n'
        b'        }\n')


def install(checkout):
    src = Path(checkout) / 'Rayman2.exe' / 'src'
    header = src / 'oso_campaign.h'
    director = src / 'oso_director.h'
    watch = src / 'oso_ai_watch.h'
    if header.exists() or director.exists() or watch.exists():
        raise ValueError('Campaign already installed')
    edits = patch(src)
    header.write_bytes(Path(__file__).with_name(header.name).read_bytes())
    director.write_bytes(Path(__file__).with_name(director.name).read_bytes())
    watch.write_bytes(Path(__file__).with_name(watch.name).read_bytes())
    for name in ('oso_shared_skip.h', 'oso_shell_exit.h', 'oso_hub_delegate.h', 'oso_guardian_fight.h', 'oso_guardian_outro.h',
                 'oso_razor_victory.h', 'oso_razor_intermission.h', 'oso_morb_change.h',
                 'oso_temple_fight.h', 'oso_poloc_dialogue.h',
                 'oso_jail_movie.h',
                 'oso_ski_movie.h', 'oso_ski_dock.h',
                 'oso_movie_audience.h', 'oso_ski_rescue.h',
                 'oso_razor_movie.h',
                 'oso_mine_movie.h', 'oso_mine_docks.h', 'oso_razor_party.h', 'oso_razor_recovery.h'):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data.replace(b'\n', b'\r\n') if b'\r\n' in path.read_bytes() else data)


if __name__ == '__main__':
    install(sys.argv[1])
