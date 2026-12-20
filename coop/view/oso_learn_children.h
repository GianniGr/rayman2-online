/* GameEng.c after oso_director.h. Learn_10 #51's first cast slot is a
 * single 29-channel actor for the three children. A signal in its maximum
 * HP is cleared by I2r1 before WORLD publication; sample the displayed
 * native pose instead. See learn_children_profiles.py for the PC checks. */
#ifndef OSO_LEARN_CHILDREN_H
#define OSO_LEARN_CHILDREN_H

static const struct {
    unsigned char frames, elements, events;
} oso_learn_clips[] = {
    {56,9,1}, {5,15,8}, {29,9,9}, {12,15,1}, {60,15,5}, {78,1,0}, {150,15,3}
};

static int oso_learn_clip_valid(unsigned sample)
{
    unsigned i=(sample>>16)-328u;
    return i<sizeof oso_learn_clips/sizeof oso_learn_clips[0] &&
           (sample&65535u)-1u<oso_learn_clips[i].frames;
}

/* Resolve both identities afresh, including the duplicate check across
 * roots. The guest need not have crossed the fixed hero's 4.5-unit gate.
 * The last signal disables the child's AI while clip 334 keeps playing. */
static HIE_tdstSuperObject *oso_learn_children_actor(void)
{
    HIE_tdstSuperObject *child,*movie;
    AI_tdstMind *mind;
    const tdstArray *cast;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleTo3dData data;
    if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") ||
        !(movie=oso_ly_find(51,20,29,"SUN_THX_3B_Globox")) ||
        !(child=oso_ly_find(50,21,30,"SUN_3B_Gbx_THX01")) ||
        child->hFatherDyn!=gp_stDynamicWorld || !child->hGlobalMatrix || !child->hLocalMatrix ||
        !gp_stDynamicWorld->hGlobalMatrix ||
        !(st=oso_std(child)) || (st->ucMiscFlags&7)!=6 ||
        !(mind=oso_mine_movie_mind(movie,9,0,0,120,4147)) ||
        !oso_ly_value(mind,49,2384,eDsgVarType_Integer,1092) ||
        !(cast=(const tdstArray *)oso_poloc_field(mind,0,eDsgVarType_PersoArray,
            offsetof(tdstArray,d_ArrayElement)+20*sizeof(C_TypeOfArrayElement))) ||
        (const char *)cast!=mind->p_stDsgMem->p_cDsgMemBuffer ||
        cast->eType!=eDsgVarType_Perso || cast->ucMaxSize!=20 ||
        cast->d_ArrayElement[0].hSuperObject!=child ||
        !(data=M_GetMSHandle(child,3dData)) || data->ulNumberOfChannels!=29 ||
        !data->h_CurrentObjectsTable || data->h_CurrentObjectsTable!=data->h_InitialObjectsTable ||
        data->h_CurrentObjectsTable->wNumberOfElement!=27 ||
        !data->h_CurrentObjectsTable->d_stObjectsTable || !data->h_CurrentState ||
        !data->stFrame3d.p_stArrayOfElts3d) return NULL;
    return child;
}

/* Use the PC family list, never a pointer from the wire. Signal 4 plays
 * 332 then 329, whose native successor uses clip 331 with a different
 * exit from the first 331 in the list. */
static tdxHandleToState oso_learn_children_state(MS_tdxHandleTo3dData data,unsigned sample)
{
    tdxHandleToState state=data->h_InitialState;
    unsigned index=(sample>>16)-328u;
    tdstAnim3d *a;
    if (!oso_learn_clip_valid(sample)) return NULL;
    unsigned steps=index==3 ? 1 : index;
    while (state && steps--)
        state=LST2_M_StaticGetNextElement(state);
    if (state && index==3) state=state->h_NextState;
    if (!state || !(a=state->p_stAnim) || a->uwNumOfA3dGENERAL!=328+index ||
        a->uwNumberOfFrames!=oso_learn_clips[index].frames ||
        a->ucMaxNumberOfElements!=oso_learn_clips[index].elements ||
        a->ucNumberOfEvents!=oso_learn_clips[index].events ||
        state->scSpeedAnim!=30 || a->ucFrameRate!=30) return NULL;
    return state;
}

/* Host only, sampled after PLA. uwCurrentFrame already names the NEXT
 * step and can equal the length at a loop or at a terminal hold. */
static unsigned oso_learn_children_pose(void)
{
    HIE_tdstSuperObject *child;
    MS_tdxHandleTo3dData data;
    tdstAnim3d *anim;
    tdxHandleToState state;
    unsigned sample;
    if (oso_seat() || !oso_learn_movie_prompt() ||
        !(child=oso_learn_children_actor()) || child!=oso_lm.babies) return 0;
    data=M_GetMSHandle(child,3dData);
    if (!(anim=data->stFrame3d.p_stAnim) || anim!=data->h_CurrentState->p_stAnim)
        return 0;
    sample=oso_pack_anim(anim->uwNumOfA3dGENERAL,data->stFrame3d.uwFrameNumber,
                         anim->uwNumberOfFrames);
    state=oso_learn_children_state(data,sample);
    return state && state->p_stAnim==anim ? sample : 0;
}

/* Call after oso_view_apply with the sample from THIS accepted movie tick.
 * A fresh complete pose also works after joining in the middle of a clip. */
static int oso_learn_children_apply(unsigned long tick,unsigned sample)
{
    HIE_tdstSuperObject *child;
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    tdstAnim3d *anim;
    unsigned short frame;
    unsigned long first;
    if (!oso_learn_clip_valid(sample) || oso_seat()<1 || oso_seat()>4 ||
        !tick || tick!=oso_snapshot_tick() || !oso_snapshot_epoch() ||
        !oso_scene_id() || !oso_movie_snapshot(51,&first) || !first || first>tick ||
        !oso_level() || !oso_director_map_equal(oso_level(),"Learn_10") ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() ||
        oso_reconnecting() || oso_link_stalled() || !(child=oso_learn_children_actor())) return 0;
    data=M_GetMSHandle(child,3dData);
    if (!(state=oso_learn_children_state(data,sample)) || !data->h_WantedState ||
        !data->h_CurrentState->p_stAnim || !data->hMorphChannelList ||
        data->wSizeOfArrayOfElts3d<data->h_CurrentState->p_stAnim->ucMaxNumberOfElements ||
        data->ucFlagModifState || data->uwForcedFrame) return 0;
    anim=state->p_stAnim;
    frame=(unsigned short)((sample&65535u)-1u);
    if (data->h_CurrentState->p_stAnim!=anim) {
        /* Use the native transition once: it sizes the element array
         * (9 -> 15), retires morphs and establishes the new event table.
         * The forced-frame path expects the caller to supply its clock. */
        if (frame) {
            fn_v3dDataSetStartTime(data,GAM_g_ulAccumulatedTime-(frame*1000u+29u)/30u);
            fn_v3dDataSetForcedFrame(data,frame);
            fn_v3dDataSetLastFrame(data,frame);
        }
        if (!PLA_fn_bSetNewState(child,state,TRUE,TRUE,TRUE)) return 0;
    }
    /* A correction within a clip must never restart it, replay sound
     * events, or dispatch another ExecuteAction. PLA has already stepped. */
    if (data->stFrame3d.p_stAnim!=anim || data->stFrame3d.uwFrameNumber!=frame) {
        if (data->wSizeOfArrayOfElts3d<anim->ucMaxNumberOfElements) return 0;
        PLA_fn_vInitAllChildInHeapNewAnim(child,anim,frame);
        PLA_fn_vDoFrame(anim,frame,child);
    }
    return 1;
}
#endif
