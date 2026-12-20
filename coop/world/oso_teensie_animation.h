/* PC cast, included in GameEng.c after the WORLD actor helpers.
 * Learn_10 #56 is a platform. Its I2 consumes maximum-HP messages for a
 * single step, clears them, and selects an action for the entire council.
 * The other ten actors run ARG_Ptizetre. Guest pickup authority suppresses
 * both brains. Sample the displayed pose, including native transitions,
 * without sending a script command or starting a local escort. */
#ifndef OSO_TEENSIE_ANIMATION_H
#define OSO_TEENSIE_ANIMATION_H

typedef struct {
    const char *level;
    int id,family,model,first;
} OsoTeensieCast;
static const OsoTeensieCast oso_teensie_cast[]={
    {"Learn_10",56,25,34,407},
    {"Learn_60",46,17,23,367},
    {"Ski_60",35,19,25,323},
    {"Chase_22",85,25,35,404},
    {"GLob_20",56,31,41,443},
    {"Whale_10",37,21,27,346},
    {"Cask_30",99,32,47,412},
    {"Nave_20",161,28,37,400},
    {"Seat_11",30,23,26,339},
    {"Earth_30",78,27,40,349},
    {"Morb_20",36,24,26,383}
};

static const OsoTeensieCast *oso_teensie_cast_site(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    if (!st || !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld ||
        st->h_SuperObject!=so || (st->ucMiscFlags&(7|GAM_C_Always))!=6 ||
        !so->hGlobalMatrix || !so->hLocalMatrix || HIE_fn_SO_bIsSuperimposed(so)) return NULL;
    for (unsigned i=0;i<sizeof oso_teensie_cast/sizeof *oso_teensie_cast;i++) {
        const OsoTeensieCast *p=oso_teensie_cast+i;
        if (st->otObjectPersonalType==p->id-1 && st->otObjectFamilyType==p->family &&
            st->otObjectModelType==p->model && st->ucPlatFormType==(i==0) &&
            !_stricmp(g_stEngineStructure.szLevelName,p->level)) return p;
    }
    return NULL;
}

static unsigned oso_teensie_frames(const OsoTeensieCast *p,unsigned id)
{
    static const unsigned short council[]={30,60,155,287,120,205,359,31,30,200,
                                            125,100,231,158,180,61,90,44,53,36};
    static const unsigned char escort[]={1,17,16,34,94,34,100,1,7,9,11,10,98,13,4};
    unsigned n=id-(unsigned)p->first;
    if (p==oso_teensie_cast) return n<20 ? council[n] : 0;
    return n<15 ? escort[n] : 0;
}

/* PC state list order. Duplicate clips share the same frame and channel
 * layout. No wire value can be used as an address or global asset index. */
static tdstAnim3d *oso_teensie_clip(const OsoTeensieCast *p,MS_tdxHandleTo3dData d,
                                    unsigned id,unsigned frame)
{
    static const unsigned char sizes[]={45,12,45,23,45,45,45,12,45,45,
                                         12,17,17,33,13,12,12,12,12,12};
    int cine=p==oso_teensie_cast;
    unsigned n=id-(unsigned)p->first,steps,frames=oso_teensie_frames(p,id),elements;
    tdxHandleToState state;
    tdstAnim3d *anim;
    if (frame>=frames || !d || !(state=d->h_InitialState) ||
        !d->h_CurrentState || !d->stFrame3d.p_stArrayOfElts3d ||
        d->ulNumberOfChannels!=(cine ? 55u : 13u) ||
        d->wSizeOfArrayOfElts3d!=(cine ? 45 : 12) ||
        !d->h_CurrentObjectsTable || d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
        !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=(cine ? 40 : 16)) return NULL;
    elements=cine ? sizes[n] : (n==7 ? 1 : 12);
    /* A repeated 422 precedes 426. A repeated first+13 precedes first+14. */
    steps=n+(n==(cine ? 19u : 14u));
    while (steps--) if (!(state=LST2_M_StaticGetNextElement(state))) return NULL;
    anim=state->p_stAnim;
    return anim && anim->uwNumOfA3dGENERAL==id && anim->uwNumberOfFrames==frames &&
        anim->ucFrameRate==30 && anim->ucMaxNumberOfElements==elements &&
        !anim->d_stMorphDataArray ? anim : NULL;
}

/* As for player animations: high half clip, low half one-based frame.
 * The distinct hidden sample has no frame. Before the cage opens, I1
 * sets both the hidden flag and NoAnimPlayer. No pose may exist yet. */
#define OSO_TEENSIE_HIDDEN 65536u
static int oso_teensie_wire(const OsoEntity *e,unsigned sample)
{
    unsigned clip=sample>>16,number=sample&65535u;
    if ((e->flags&(7|GAM_C_Always))!=6) return 0;
    for (unsigned i=0;i<sizeof oso_teensie_cast/sizeof *oso_teensie_cast;i++) {
        const OsoTeensieCast *p=oso_teensie_cast+i;
        if (e->id==p->id && !strcmp(e->family,i ? "ptizetre" : "ptizetre_cine") &&
            !strcmp(e->model,i ? "ARG_Ptizetre" : "SDZ_Pitizetre_C"))
            return sample==OSO_TEENSIE_HIDDEN || (number && number<=oso_teensie_frames(p,clip));
    }
    return 0;
}

static unsigned oso_teensie_sample(HIE_tdstSuperObject *so)
{
    const OsoTeensieCast *p=oso_teensie_cast_site(so);
    MS_tdxHandleTo3dData d;
    tdstAnim3d *anim;
    unsigned id,frame;
    if (!p || oso_seat() || !(d=M_GetMSHandle(so,3dData))) return 0;
    if (so->ulFlags&HIE_C_Flag_ulHidden) return OSO_TEENSIE_HIDDEN;
    /* uwCurrentFrame can already be the next frame, including the end
     * sentinel. stFrame3d describes the actual hierarchy on the screen. */
    if (!(anim=d->stFrame3d.p_stAnim)) return 0;
    id=anim->uwNumOfA3dGENERAL;
    frame=d->stFrame3d.uwFrameNumber;
    if (oso_teensie_clip(p,d,id,frame)!=anim) return 0;
    return (id<<16)|(frame+1u);
}

/* There is one fixed Teensie actor per map. Keep only the static profile
 * and its receipt; never hold an engine pointer across turns. */
static const OsoTeensieCast *oso_teensie_owner;
static OsoGuestSwitch oso_teensie_stamp;

static int oso_teensie_owns_animation(HIE_tdstSuperObject *so)
{
    return oso_teensie_owner && oso_teensie_stamp.seat==oso_seat() &&
        oso_teensie_stamp.epoch==oso_snapshot_epoch() &&
        oso_snapshot_tick()>=oso_teensie_stamp.tick && !oso_reconnecting() &&
        !g_stEngineStructure.xDemoMode && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        oso_teensie_cast_site(so)==oso_teensie_owner && oso_level() &&
        !_stricmp(oso_level(),oso_teensie_owner->level);
}

static const OsoTeensieCast *oso_teensie_current(HIE_tdstSuperObject *so,
                            const char *line,unsigned long tick,long partial)
{
    const OsoTeensieCast *p;
    if (!line || line!=oso_world_line() || !tick || tick!=oso_snapshot_tick() ||
        !oso_snapshot_epoch() || partial || oso_seat()<1 || oso_seat()>4 ||
        oso_reconnecting() || oso_party_paused() || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || !oso_level() ||
        !(p=oso_teensie_cast_site(so)) || _stricmp(oso_level(),p->level)) return NULL;
    return p;
}

/* After matching the local WORLD row and placing the root. The two PLA
 * display calls build the native channel hierarchy and matrices only.
 * Never advance AI, play events, change a wanted state or move a hero. */
static int oso_teensie_draw(HIE_tdstSuperObject *so,unsigned sample,
                            const char *line,unsigned long tick,long partial)
{
    const OsoTeensieCast *p;
    MS_tdxHandleTo3dData d;
    tdstAnim3d *anim;
    unsigned frame=(sample&65535u)-1u;
    if (!sample || !(p=oso_teensie_current(so,line,tick,partial)) ||
        !(d=M_GetMSHandle(so,3dData))) return 0;
    if (sample==OSO_TEENSIE_HIDDEN) {
        so->ulFlags|=HIE_C_Flag_ulHidden;
    } else {
        if (!(anim=oso_teensie_clip(p,d,sample>>16,frame))) return 0;
        PLA_fn_vInitAllChildInHeapNewAnim(so,anim,(unsigned short)frame);
        d->stFrame3d.ucMatrixUpdated=0;
        PLA_fn_vDoFrame(anim,(unsigned short)frame,so);
        so->ulFlags&=~HIE_C_Flag_ulHidden;
    }
    oso_teensie_owner=p;
    oso_teensie_stamp=(OsoGuestSwitch){tick,oso_snapshot_epoch(),oso_seat()};
    return 1;
}
#endif
