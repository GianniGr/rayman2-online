#ifndef OSO_PLUM_MIRROR_H
#define OSO_PLUM_MIRROR_H

/* GameEng.c after oso_plum_keys.h (P40). The low nibble is a pair of
 * present Booleans ONLY for these profiled, unbound actors. The high nibble
 * remains the original module/release/script action, including on rejoin.
 * The socket and ball are independent observations, never a puzzle vote. */
#ifdef RAYMAN2_REGRESS
enum {
    OSO_PLUM_EMPTY=5, OSO_PLUM_START=7, OSO_PLUM_FINISH=13, OSO_PLUM_LIT=15,
    OSO_PLUM_WAIT=1, OSO_PLUM_REST=5, OSO_PLUM_FLIGHT=7, OSO_PLUM_HELD=13, OSO_PLUM_DOCK=15
};

static int oso_plum_mirror_index(HIE_tdstSuperObject *so,int *socket)
{
    MS_tdxHandleToStandardGame st;
    char name[16];
    int i;
    if (!oso_key_level() || !so || !gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || !(st=oso_std(so)) ||
        (st->ucMiscFlags&7u)!=6u || st->ucPlatFormType || st->ucHitPoints || st->ucHitPointsMax ||
        st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
        (i=oso_key_index(so,socket))<0 ||
        (int)st->eInitFlagWhenDeadOrTaken!=(*socket ? oso_plum_key_profiles[i].socket_reset :
                                                     oso_plum_key_profiles[i].ball_reset))
        return -1;
    oso_type_label(name,st->otObjectFamilyType,0);
    return strcmp(name,*socket ? "magie" : "boule_magique") ? -1 : i;
}

/* Door motion is independent of the two socket samples. Water's I4
 * timer is still closed. I5 accumulates d8 and latches d3; I6 restores
 * the open pose. Vulca actually plays a 49-frame opening action. */
static int oso_key_gate_detail(int gate,AI_tdstMind *m,unsigned long bits,unsigned clip,unsigned frame)
{
    int rule=oso_barrel_rule(m->p_stIntelligence);
    if (gate==OSO_KEY_LIFT) return clip==335 && rule==2 ? OSO_PLUM_LIT : 0;
    if (gate==OSO_KEY_WATER && clip==367) {
        int opened=oso_key_bool(m,10,3);
        const unsigned char *f=oso_key_field(m,10,8,eDsgVarType_Float,sizeof(float));
        float distance;
        if (opened==1 && (rule==5 || rule==6)) return OSO_PLUM_LIT;
        if (opened!=0) return 0;
        if (rule>=2 && rule<=4) return OSO_PLUM_EMPTY;
        if (!f || rule!=5 || !(bits&GAM_C_CustBitAIUser1)) return 0;
        memcpy(&distance,f,sizeof distance);
        if (!isfinite(distance) || distance<0 || distance>7) return 0;
        return distance<3 ? OSO_PLUM_START : OSO_PLUM_FINISH;
    }
    if (gate==OSO_KEY_VULCA && rule==3) {
        if (clip==350) return OSO_PLUM_EMPTY;
        if (clip==352 && frame<=49) return frame<24 ? OSO_PLUM_START : OSO_PLUM_FINISH;
        if (clip==351) return OSO_PLUM_LIT;
    }
    return 0;
}

/* Called after oso_world_interaction, only with DETAILS enabled. P40's
 * successful module copy is the sole source of a seat. R2 can wait for
 * its collider with I4 still current: bit 8 and the flight action matter. */
static int oso_plum_mirror_detail(HIE_tdstSuperObject *so,int ordinary)
{
    int i,socket,rule,reflex,colour,gate;
    const OsoPlumKeyProfile *p;
    unsigned long bits;
    AI_tdstMind *m;
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    unsigned clip;
    if ((ordinary&15) || !oso_key_host()) return ordinary;
    gate=oso_key_gate(so);
    i=oso_plum_mirror_index(so,&socket);
    if ((i<0 && !gate) ||
        !(m=oso_key_mind(so)) || !(data=((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so))->h_3dData) ||
        !(state=data->h_CurrentState) || !state->p_stAnim) return ordinary;
    clip=state->p_stAnim->uwNumOfA3dGENERAL;
    bits=oso_std(so)->ulCustomBits;
    if (gate) return ordinary ? ordinary : oso_key_gate_detail(gate,m,bits,clip,data->uwCurrentFrame);
    p=oso_plum_key_profiles+i;
    if (!oso_key_mode(m,p,socket)) return ordinary;
    colour=p->colour;
    rule=oso_barrel_rule(m->p_stIntelligence);
    if (socket) {
        int c=oso_key_byte(m,3,0);
        if (ordinary || oso_key_byte(m,3,1)!=1 || !(bits&GAM_C_CustBitAIUser4)) return ordinary;
        if (rule==2 && c==colour && !(bits&GAM_C_CustBitAIUser1) && (int)clip==p->lit+1)
            return OSO_PLUM_EMPTY;
        /* I3 writes d0=255 on its next turn. I1 also starts on clip
         * 341; neither this clip alone nor sightability is a receipt. */
        if (rule!=3 || !(bits&GAM_C_CustBitAIUser1) || (c!=colour && c!=255)) return ordinary;
        if ((int)clip==p->lit) return OSO_PLUM_LIT;
        if ((int)clip==p->lit+2 && data->uwCurrentFrame<=60)
            return data->uwCurrentFrame<30 ? OSO_PLUM_START : OSO_PLUM_FINISH;
        return ordinary;
    }
    reflex=oso_barrel_rule(m->p_stReflex);
    if (!p->enabled && rule==2 && reflex==3 && (int)clip==p->clip+1 &&
        !ordinary && !(bits&GAM_C_CustBitCollectable)) return OSO_PLUM_WAIT;
    if ((int)clip!=p->clip) return ordinary;
    if (ordinary>=16 && ordinary<=64)
        return rule==4 && reflex==2 && !(bits&GAM_C_CustBitCollectable)
            ? ordinary|OSO_PLUM_HELD : ordinary;
    if (ordinary && ordinary!=OSO_SCRIPT_ACTION && ordinary!=OSO_RELEASED_FIXED) return ordinary;
    if ((bits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic|GAM_C_CustBitUnseenFrozen))==
              (GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic|GAM_C_CustBitUnseenFrozen)) {
        HIE_tdstSuperObject *dest=NULL;
        const unsigned char *field=oso_key_field(m,29,22,eDsgVarType_Perso,sizeof dest);
        if (field) memcpy(&dest,field,sizeof dest);
        /* Compare, never dereference a script-supplied pointer. */
        for (HIE_tdstSuperObject *at=gp_stDynamicWorld->hFirstElementDyn;at;at=at->hNextBrotherDyn)
            if (at==dest && oso_plum_mirror_index(at,&socket)==i && socket &&
                (oso_std(at)->ulCustomBits&GAM_C_CustBitAIUser1)) return ordinary|OSO_PLUM_DOCK;
        return ordinary;
    }
    if (!(bits&GAM_C_CustBitCollectable)) return ordinary;
    if (rule==5 && reflex==1) return ordinary|OSO_PLUM_REST;
    if ((rule==3 && reflex==1) || (rule==4 && reflex==2 && state==data->h_InitialState))
        return ordinary|OSO_PLUM_FLIGHT;
    return ordinary;
}

/* The two balls start with the same object table. The colour-2 table
 * is the else operand of I1/M2, not the next element of a runtime list.
 * Read the operands without ever evaluating the script. */
static tdxHandleToObjectsTablesList oso_plum_mirror_table(AI_tdstMind *m,int i,
                                                         MS_tdxHandleTo3dData data)
{
    AI_tdstComport *init=oso_mushroom_table(m->p_stIntelligence,5);
    AI_tdstNodeInterpret *n;
    AI_tdstMacro *macro;
    tdxHandleToObjectsTablesList table;
    if (!init || init->ucNbRules!=1 || !init->p_stRules ||
        !(n=AI_M_GetNodeInterpret(init->p_stRules))) return NULL;
    for (int j=0;j<6;++j) if (!n[j].ucDepth) return NULL;
    if (n[6].ucDepth!=1 || n[6].eType!=39 || !(macro=n[6].uParam.p_stMacro) ||
        !AI_M_GetMacroInitTree(macro) || !(n=AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(macro))))
        return NULL;
    for (int j=0;j<18;++j) if (!n[j].ucDepth) return NULL;
    if (n[5].eType!=4 || n[5].uParam.lValue!=94 || n[6].eType!=31 ||
        n[6].uParam.hObjectTable!=data->h_InitialObjectsTable ||
        n[16].eType!=4 || n[16].uParam.lValue!=94 || n[17].eType!=31 ||
        !(table=n[oso_plum_key_profiles[i].colour==2 ? 17 : 6].uParam.hObjectTable) ||
        table->wNumberOfElement!=1 ||
        !table->d_stObjectsTable || table->d_stObjectsTable->wTypeOfTarget!=C_wTdO_PhysicalObject ||
        !table->d_stObjectsTable->h_Target) return NULL;
    return table;
}

/* Two absolute transition halves bound the cosmetic clock. Missing the
 * entire transition (late baseline) goes directly to the lit loop. */
typedef struct {
    unsigned long epoch,tick,start;
    int seat,pose;
} OsoPlumClock;
static OsoPlumClock oso_plum_clocks[2*OSO_KEY_COUNT+2];

static void oso_plum_mirror_reset(void)
{
    memset(oso_plum_clocks,0,sizeof oso_plum_clocks);
}

/* Once a socket has a host pose, prevent the local I1 loop from
 * repainting it as lit on omitted frames or dispatching its own events.
 * The pose is rebuilt in oso_view_apply, after native character turns. */
static int oso_plum_mirror_owns_animation(HIE_tdstSuperObject *so)
{
    int i,socket;
    OsoPlumClock *c;
    if (!oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    i=oso_key_gate(so);
    if (i==OSO_KEY_WATER || i==OSO_KEY_VULCA) i=OSO_KEY_COUNT+(i==OSO_KEY_VULCA);
    else {
        i=oso_plum_mirror_index(so,&socket);
        if (i<0) return 0;
        if (!socket) i+=OSO_KEY_COUNT+2;
    }
    c=oso_plum_clocks+i;
    return c->tick && c->epoch==oso_snapshot_epoch() && c->seat==oso_seat() &&
        oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) && !oso_scene_active();
}

static unsigned short oso_plum_mirror_frame(int i,int pose,unsigned long tick)
{
    OsoPlumClock *c=oso_plum_clocks+i;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    unsigned long elapsed;
    if (pose!=c->pose || c->epoch!=oso_snapshot_epoch() || c->seat!=oso_seat() || tick<c->tick)
        *c=(OsoPlumClock){oso_snapshot_epoch(),tick,now,oso_seat(),pose};
    c->tick=tick;
    elapsed=now-c->start;
    if (pose==OSO_PLUM_EMPTY) return 0;
    if (pose==OSO_PLUM_LIT) return (unsigned short)((elapsed%2000)*30/1000);
    return (unsigned short)((pose==OSO_PLUM_FINISH ? 30 : 0)+(elapsed>=1000 ? 29 : elapsed*30/1000));
}

/* #23 is not flagged as a generic platform. #25 rides with it. Both
 * have their own absolute WORLD pose; never run the lift's AI locally. */
static void oso_key_place(HIE_tdstSuperObject *so,OsoEntity *e)
{
    if (!so->hGlobalMatrix || !so->hLocalMatrix || !so->hFatherDyn->hGlobalMatrix) return;
    POS_fn_vSetTranslationVector(so->hGlobalMatrix,&e->pos);
    HIE_fn_vValidateGlobalMatrix(so);
    HIE_fn_vComputeNewRelativeMatrix(so);
}

static void oso_key_draw_gate(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData data,
                              int gate,int pose,unsigned long tick)
{
    int water=gate==OSO_KEY_WATER;
    int steps=water ? 0 : pose==OSO_PLUM_LIT ? 1 : pose==OSO_PLUM_EMPTY ? 3 : 2;
    int moving=!water && steps==2;
    tdxHandleToState state=data->h_InitialState;
    tdstAnim3d *anim;
    unsigned short frame=0;
    unsigned long elapsed;
    OsoPlumClock *clock=oso_plum_clocks+OSO_KEY_COUNT+!water;
    if (data->ulNumberOfChannels!=3 || data->h_CurrentObjectsTable!=data->h_InitialObjectsTable ||
        !data->h_CurrentObjectsTable->d_stObjectsTable ||
        data->h_CurrentObjectsTable->wNumberOfElement!=(water ? 3 : 4)) return;
    while (steps--) if (!(state=LST2_M_StaticGetNextElement(state))) return;
    if (!(anim=state->p_stAnim) || anim->d_stMorphDataArray ||
        anim->uwNumOfA3dGENERAL!=(water ? 367 : moving ? 352 : pose==OSO_PLUM_LIT ? 351 : 350) ||
        anim->uwNumberOfFrames!=(moving ? 49 : 1) || anim->ucMaxNumberOfElements!=(water ? 3 : 2) ||
        anim->ucMaxNumberOfElements>data->wSizeOfArrayOfElts3d) return;
    oso_plum_mirror_frame(OSO_KEY_COUNT+!water,pose,tick);
    elapsed=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount-clock->start;
    if (moving) frame=(unsigned short)((pose==OSO_PLUM_FINISH ? 24 : 0)+
                                        (elapsed>=400 ? 23 : elapsed*60/1000));
    PLA_fn_vInitAllChildInHeapNewAnim(so,anim,frame);
    if (water) data->stFrame3d.ucMatrixUpdated=0; /* rebase each leaf on clip 367 */
    PLA_fn_vDoFrame(anim,frame,so);
    if (water && pose!=OSO_PLUM_EMPTY) {
        CHN_tdxHandleToChannelArray channels=fn_h3dDataGetChannelSOList(data);
        float travel=pose==OSO_PLUM_LIT ? 6.0f :
            (pose==OSO_PLUM_START ? 0.0f : 3.0f)+(elapsed>=1500 ? 3.0f : elapsed/500.0f);
        int j;
        if (!channels) return;
        for (j=0;j<3;++j) {
            HIE_tdstSuperObject *leaf=channels[j].hSupObject;
            if (!leaf || !leaf->hLocalMatrix || !leaf->hGlobalMatrix ||
                channels[j].bControlledChannel || !leaf->hFatherDyn) return;
        }
        for (j=0;j<3;++j) {
            HIE_tdstSuperObject *leaf=channels[j].hSupObject;
            MTH3D_tdstVector delta={0},shift,pos;
            if (!j) delta.xZ=-travel;
            else delta.xX=j==1 ? travel : -travel;
            POS_fn_vMulMatrixVector(&shift,so->hGlobalMatrix,&delta);
            POS_fn_vGetTranslationVector(leaf->hGlobalMatrix,&pos);
            MTH3D_M_vAddVector(&pos,&pos,&shift);
            POS_fn_vSetTranslationVector(leaf->hGlobalMatrix,&pos);
            HIE_fn_vValidateGlobalMatrix(leaf);
            HIE_fn_vComputeNewRelativeMatrix(leaf);
        }
    }
}

/* Return true to consume the entry. On a ball, remove the reserved low
 * bits and allow normal WORLD placement. Never forward a socket to the
 * generic HP, transform, switch, dialogue, kill or script-action paths.
 * Call on already matched local WORLD actors, before generic application. */
static int oso_plum_mirror_apply(HIE_tdstSuperObject *so,OsoEntity *e,const char *line,
                                 unsigned long tick,long partial)
{
    int i=-1,socket=0,gate,pose=e->interaction&15,tag=e->interaction&~15;
    const OsoPlumKeyProfile *p=NULL;
    AI_tdstMind *m;
    MS_tdxHandleTo3dData data;
    tdxHandleToObjectsTablesList table,saved;
    tdxHandleToState state;
    tdstAnim3d *anim;
    unsigned short frame=0;
    if (!oso_key_level() || ((pose&5)!=5 && pose!=OSO_PLUM_WAIT)) return 0;
    gate=oso_key_gate(so);
    if (gate) {
        if (gate==OSO_KEY_TRIGGER || tag || pose==OSO_PLUM_WAIT || gate!=e->id ||
            e->hp!=oso_std(so)->ucHitPoints || e->maximum!=oso_std(so)->ucHitPointsMax) return 1;
    } else {
        socket=!strcmp(e->family,"magie") && !strcmp(e->model,"SUN_magie_simpl");
        if (!socket && (strcmp(e->family,"boule_magique") || strcmp(e->model,"SUN_magic_key"))) return 0;
        i=oso_key_profile_id(e->id,socket);
        if (i<0) return 0;
        p=oso_plum_key_profiles+i;
        if (oso_plum_mirror_index(so,&socket)!=i || e->hp || e->maximum ||
            (pose==OSO_PLUM_WAIT && (socket || p->enabled || tag))) return 1;
    }
    if (!line || line!=oso_world_line() || !tick || tick!=oso_snapshot_tick() ||
        !oso_snapshot_epoch() || oso_seat()<1 || oso_seat()>4 || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) || oso_reconnecting() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        (e->flags&(GAM_C_Always|7))!=6 || !oso_interaction_valid((unsigned)e->interaction) ||
        oso_std(so)->otObjectPersonalType!=e->id-1)
        return 1;
    if (socket || gate) {
        if (tag) return 1;
    } else {
        if ((pose==OSO_PLUM_HELD)!=(tag>=16 && tag<=64)) return 1;
        e->interaction=tag;
    }
    if (partial || oso_scene_active() || !(m=oso_key_mind(so)) ||
        !(data=((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so))->h_3dData) ||
        !(state=data->h_InitialState) || !(saved=data->h_CurrentObjectsTable) ||
        !data->stFrame3d.p_stArrayOfElts3d || !data->h_CurrentState || !so->hGlobalMatrix)
        return socket || gate;
    if (gate) {
        if (gate==OSO_KEY_LIFT) {
            if (pose==OSO_PLUM_LIT && state->p_stAnim && state->p_stAnim->uwNumOfA3dGENERAL==335)
                oso_key_place(so,e);
        } else oso_key_draw_gate(so,data,gate,pose,tick);
        return 1;
    }
    if (!oso_key_mode(m,p,socket)) return 1;
    if (socket) {
        int steps=pose==OSO_PLUM_EMPTY ? 1 : pose==OSO_PLUM_LIT ? 0 : 2;
        if (oso_key_byte(m,3,0)!=p->colour ||
            saved!=data->h_InitialObjectsTable || saved->wNumberOfElement!=3 ||
            !saved->d_stObjectsTable || data->ulNumberOfChannels!=10) return 1;
        while (steps--) if (!(state=LST2_M_StaticGetNextElement(state))) return 1;
        anim=state->p_stAnim;
        if (!anim || anim->uwNumOfA3dGENERAL!=p->lit+(pose==OSO_PLUM_EMPTY ? 1 : pose==OSO_PLUM_LIT ? 0 : 2) ||
            anim->uwNumberOfFrames!=(pose==OSO_PLUM_EMPTY ? 1 : 60) ||
            anim->ucMaxNumberOfElements!=(pose==OSO_PLUM_EMPTY ? 1 : 7)) return 1;
        table=saved;
    } else {
        if (pose==OSO_PLUM_WAIT && !(state=LST2_M_StaticGetNextElement(state))) return 1;
        anim=state->p_stAnim;
        if (!anim || anim->uwNumOfA3dGENERAL!=p->clip+(pose==OSO_PLUM_WAIT) || anim->uwNumberOfFrames!=1 ||
            anim->ucMaxNumberOfElements!=1 || data->ulNumberOfChannels!=1 ||
            oso_key_byte(m,29,1)!=(int)oso_plum_key_profiles[i].colour ||
            !(table=oso_plum_mirror_table(m,i,data))) return 0;
    }
    if (anim->ucMaxNumberOfElements>data->wSizeOfArrayOfElts3d || anim->d_stMorphDataArray)
        return socket;
    if (socket) {
        if (!p->enabled) oso_key_place(so,e);
        frame=oso_plum_mirror_frame(i,pose,tick);
    } else oso_plum_mirror_frame(i+OSO_KEY_COUNT+2,pose,tick);
    /* Just the display pair from PLA_fn_bDoAnimPlayerForCharacter.
     * Do not change the current/wanted state, call the animation player,
     * dispatch events, transfer speed or run a native activation. */
    PLA_fn_vInitAllChildInHeapNewAnim(so,anim,frame);
    data->h_CurrentObjectsTable=table;
    PLA_fn_vDoFrame(anim,frame,so);
    data->h_CurrentObjectsTable=saved;
    return socket;
}
#endif
#endif
