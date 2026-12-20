#ifndef OSO_PLUM_RECOVERY_H
#define OSO_PLUM_RECOVERY_H

/* GameEng.c, immediately after oso_plum_keys.h. See p50-recovery.md.
 * Capture only at a positive loss edge, while the OLD slot still exists.
 * Never run object initialization in the interpreter or the pool destructor. */
#ifdef RAYMAN2_REGRESS
#ifndef OSO_PLUM_RECOVERY_FIXTURE
#include "AI/AI_Struc.h"
#include "oso_plum_presence.h"
#endif

/* Indexed by guest seat minus two; committed together after host apply. */
typedef struct {
    HIE_tdstSuperObject *actor[3];
    uint64_t lease[3];
} OsoPlumBatch;

typedef struct {
    OsoPlumKey old;
    tdstEngineObject *object;
    AI_tdstMind *mind;
    char *storage;
    uint64_t session;
    unsigned long next_owner;
    enum { OSO_PLUM_DEPARTED, OSO_PLUM_DIED, OSO_PLUM_RETURNED } edge;
    uint64_t replacement; /* Witnessed replacement lease, never a key owner. */
    uint64_t main_tick; /* Only the immediate P1 reservation, one seat update. */
    unsigned peer_mask,continuing;
    unsigned long peer_owner[3];
    OsoPlumBatch batch;
    uint64_t retry_lease; /* Sole guest: require the pre-existing reservation. */
} OsoPlumLoss;
static OsoPlumLoss oso_plum_losses[OSO_KEY_COUNT];

/* Only a reserved return already attempted while P1 was still playing.
 * This is a guest history, never a deferred departure or a live actor. */
typedef struct {
    OsoPlumKey held;
    tdstEngineObject *object;
    AI_tdstMind *mind;
    char *storage;
    uint64_t session,tick,lease;
    unsigned long frame,owners[4];
    unsigned seat;
    enum { OSO_RETRY_NONE, OSO_RETRY_APPLY, OSO_RETRY_SYNC, OSO_RETRY_NEXT } stage;
} OsoPlumRetry;
static OsoPlumRetry oso_plum_retry;

static void oso_plum_recovery_clear(void)
{
    oso_plum_retry=(OsoPlumRetry){0};
    oso_plum_retry_binding=NULL;
    memset(oso_plum_losses,0,sizeof oso_plum_losses);
}

/* The native reset walks ALL fields, including a variable-length list.
 * Reject other layouts (including widened buffers) before calling it. */
static const unsigned char oso_plum_recovery_fields[29][2]={
    {157,0},{156,2},{0,9},{4,5},{8,11},{155,0},{154,0},{153,0},
    {152,0},{151,0},{150,0},{149,0},{20,7},{24,11},{36,11},{48,5},
    {52,10},{96,9},{100,5},{104,9},{108,7},{112,7},{116,9},{120,11},
    {132,7},{136,7},{148,0},{140,8},{144,8}
};

static int oso_plum_recovery_storage(AI_tdstMind *m,const OsoPlumKeyProfile *p)
{
    AI_tdstDsgMem *mem=m->p_stDsgMem;
    AI_tdstDsgVar *v;
    const unsigned char *cur,*init;
    unsigned j;
    float position[3];
    if (!m->p_stAIModel || !mem || mem->p_p_stDsgVar!=&m->p_stAIModel->p_stDsgVar ||
        !(v=*mem->p_p_stDsgVar) || v->ucNbDsgVar!=29 || v->ulSize!=158 ||
        !v->p_stDsgVarInfo || !(cur=(const unsigned char *)mem->p_cDsgMemBuffer) ||
        mem->p_cDsgMemBuffer==v->p_cDsgMemDefaultInit) return 0;
    /* Water #94 inherits its model's initial bytes (AI_Proto.c). */
    init=(const unsigned char *)mem->p_cDsgMemBufferInit;
    if (!init && p->ball==94) init=(const unsigned char *)v->p_cDsgMemDefaultInit;
    if (!init || init==cur) return 0;
    for (j=0;j<29;++j) {
        AI_tdstDsgVarInfo *f=v->p_stDsgVarInfo+j;
        if (f->ulOffsetInDsgMem!=oso_plum_recovery_fields[j][0] ||
            (unsigned)f->eDsgVarTypeId!=oso_plum_recovery_fields[j][1] || f->eSaveType ||
            (int)f->eInitType!=((j==4 || j==22) ? OTI_ReinitTheMap : OTI_PlayerDead)) return 0;
    }
    /* OTI_PlayerDead preserves d4 AND d22. A valid d22 lets I1 invoke
     * M3 directly. Even an unknown non-null pointer is a hard veto. */
    memcpy(position,cur+8,sizeof position);
    for (j=0;j<3;++j) if (!isfinite(position[j]) || fabs(position[j])>OSO_COORD_LIMIT) return 0;
    return cur[156]==p->colour && init[156]==p->colour && init[157]==p->enabled &&
        cur[157]==p->enabled && !init[148] &&
        !memcmp(cur,init,4) && (!!memcmp(init,"\0\0\0\0",4)==!p->enabled) &&
        !init[52] && init[53]==10 && cur[53]==10 && cur[52]<=10 &&
        !memcmp(cur+116,"\0\0\0\0",4) && !memcmp(init+116,"\0\0\0\0",4);
}

static AI_tdstComport *oso_plum_recovery_table(AI_tdstIntelligence *ai,
                                               AI_tdstScriptAI **slot,unsigned count,unsigned start)
{
    AI_tdstComport *base=oso_mushroom_table(ai,count);
    AI_tdstActionTable *a;
    if (!base || ai->p_p_stScriptAI!=slot || (*slot)->ulNbComport!=count ||
        (uintptr_t)base!=(*slot)->ulNoComportInitDefault ||
        (uintptr_t)(base+start-1)!=ai->ulNoComportInit || ai->p_stCurrentSchedule ||
        !(a=ai->p_stActionTable) || !a->p_stEntry || a->ucNbEntries!=3 ||
        (*slot)->ucActionTableNbEntry!=3 || a->ucNbEntriesUsed>1) return NULL;
    return base;
}

static int oso_plum_recovery_length(AI_tdstNodeInterpret *n,unsigned count)
{
    unsigned j;
    for (j=0;j<count;++j) if (!n[j].ucDepth || n[j].eType==8) return 0;
    return !n[count].ucDepth && n[count].eType==8;
}

static int oso_plum_recovery_cursor(AI_tdstMind *m,unsigned phase,unsigned initial_reflex)
{
    AI_tdstIntelligence *i=m->p_stIntelligence,*r=m->p_stReflex;
    AI_tdstComport *it=oso_plum_recovery_table(i,&m->p_stAIModel->p_stScriptAIIntell,5,1);
    AI_tdstComport *rt=oso_plum_recovery_table(r,&m->p_stAIModel->p_stScriptAIReflex,3,initial_reflex);
    AI_tdstNodeInterpret *init,*carry,*release;
    unsigned j,used=0;
    if (!it || !rt || it==rt || i->p_stActionTable->p_stEntry==r->p_stActionTable->p_stEntry ||
        i->p_stActionTable->ucNbEntriesUsed || it->p_stSchedule || it->ucNbRules!=1 ||
        !it->p_stRules || !(init=it->p_stRules->p_stNodeInterpret) ||
        rt[2].p_stRules || rt[2].ucNbRules || rt[2].p_stSchedule ||
        it[3].ucNbRules!=1 || !it[3].p_stRules || !(carry=it[3].p_stRules->p_stNodeInterpret) ||
        rt[1].ucNbRules!=1 || !rt[1].p_stRules || !(release=rt[1].p_stRules->p_stNodeInterpret) ||
        !oso_plum_recovery_length(init,82) || !oso_plum_recovery_length(carry,5) ||
        !oso_plum_recovery_length(release,145))
        return 0;
#define OSO_PR(n,d,t,v) ((n)->ucDepth==(d) && (n)->eType==(t) && (n)->uParam.lValue==(v))
    if (!OSO_PR(init,1,2,11) || !OSO_PR(init+1,2,11,6) || !OSO_PR(init+2,2,12,1) ||
        !OSO_PR(init+3,1,4,174) || !OSO_PR(init+4,2,12,4) || !OSO_PR(init+5,2,12,1) ||
        !OSO_PR(init+26,4,4,200) || !OSO_PR(init+27,5,0,11) || !OSO_PR(init+28,5,11,4) ||
        !OSO_PR(init+38,4,0,0) || !OSO_PR(init+39,5,1,49) || !OSO_PR(init+40,6,11,22) ||
        !OSO_PR(init+41,4,0,8) || init[42].eType!=39 || !OSO_PR(init+43,4,0,9) ||
        !OSO_PR(init+56,5,4,71) || init[57].eType!=28 || init[57].uParam.pComport!=it+4 ||
        init[58].eType!=28 || init[58].uParam.pComport!=rt ||
        !OSO_PR(init+68,2,4,71) || init[69].eType!=28 || init[69].uParam.pComport!=it+2 ||
        init[70].eType!=28 || init[70].uParam.pComport!=rt ||
        !OSO_PR(carry,1,4,158) || carry[1].eType!=23 || carry[1].ucDepth!=2 ||
        carry[1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
        !OSO_PR(carry+2,2,18,14) || !OSO_PR(carry+3,1,4,163) ||
        carry[4].eType!=13 || carry[4].uParam.xValue!=-90 || !OSO_PR(carry+5,0,8,0) ||
        !OSO_PR(release,1,0,0) || !OSO_PR(release+1,2,1,75) ||
        !OSO_PR(release+2,3,12,8) || !OSO_PR(release+3,1,0,8)) return 0;
    for (j=0;j<3;++j) {
        AI_tdstActionTableEntry *e=r->p_stActionTable->p_stEntry+j;
        if (i->p_stActionTable->p_stEntry[j].bUsed) return 0;
        if (!e->bUsed) continue;
        if (phase!=OSO_KEY_RELEASE || e->ucNumRule!=1 || e->p_stNode!=release+22 ||
            !OSO_PR(release+22,2,5,0) || !OSO_PR(release+23,3,12,1)) return 0;
        ++used;
    }
#undef OSO_PR
    if (used!=r->p_stActionTable->ucNbEntriesUsed) return 0;
    /* I29 cleared collectability but R1 hasn't seen it yet. */
    if (r->p_stCurrentComport==rt)
        return phase==OSO_KEY_HELD && !m->p_stDsgMem->p_cDsgMemBuffer[153] &&
            (i->p_stCurrentComport==it+2 || i->p_stCurrentComport==it+4);
    return i->p_stCurrentComport==it+3 && r->p_stCurrentComport==rt+1 &&
        m->p_stDsgMem->p_cDsgMemBuffer[153]==1; /* R1 set d7 */
}

/* Resolve by traversal before touching a cached fixed handle. No lookup
 * through the old clone, which may already be a new Always allocation. */
static tdstEngineObject *oso_plum_recovery_ball(unsigned index,const OsoPlumKey *old)
{
    HIE_tdstSuperObject *so,*ball=NULL,*others[OSO_KEY_COUNT]={0},*trigger=NULL;
    const OsoPlumKeyProfile *p=oso_plum_key_profiles+index;
    tdstEngineObject *obj;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    int socket;
    unsigned j,i,main_sockets=0;
    unsigned long bits;
    if (old->world!=gp_stDynamicWorld || !old->ball ||
        (old->phase!=OSO_KEY_HELD && old->phase!=OSO_KEY_RELEASE)) return NULL;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        int id=oso_key_index(so,&socket);
        if (!p->enabled && oso_key_gate(so)==OSO_KEY_TRIGGER) trigger=so;
        if (id<0) continue;
        if (id!=(int)index) {
            if (!socket) {
                if (others[id]) return NULL;
                others[id]=so;
            }
            continue;
        }
        if (socket) {
            if (oso_std(so)->ulCustomBits&GAM_C_CustBitAIUser1) return NULL;
            if (old->seat==1) {
                AI_tdstMind *receiver=oso_key_mind(so);
                if (main_sockets++ || so->hFatherDyn!=gp_stDynamicWorld ||
                    (oso_std(so)->ucMiscFlags&7u)!=6u || !oso_key_mode(receiver,p,1) ||
                    oso_key_byte(receiver,3,0)!=p->colour) return NULL;
            }
        } else {
            if (ball || so!=old->ball) return NULL;
            ball=so;
        }
    }
    if (old->seat==1 && main_sockets!=1) return NULL;
    if (!ball || ball->hFatherDyn!=gp_stDynamicWorld || ball==g_stEngineStructure.g_hMainActor ||
        (ball->ulFlags&(HIE_C_Flag_ulHidden|HIE_C_Flag_Superimposed)) ||
        !(st=oso_std(ball)) || (st->ucMiscFlags&7)!=6 || st->ucPlatFormType ||
        st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
        (int)st->eInitFlagWhenDeadOrTaken!=p->ball_reset || st->ulSaveCustomBits!=p->saved)
        return NULL;
    bits=st->ulCustomBits&~GAM_C_CustBitOutOfVisibility;
    if (old->phase==OSO_KEY_RELEASE) bits^=GAM_C_CustBitCollectable;
    /* #24's disabled I1 clears projectile. #22 sets bit 29 on BOTH
     * itself and the ball. After a native reset d4 can take I1 directly. */
    if (p->enabled) {
        if (bits!=(GAM_C_CustBitProjectile|GAM_C_CustBitNeedModuleMatrices)) return NULL;
    } else if (!trigger || !(oso_std(trigger)->ulCustomBits&(1ul<<28)) ||
        (bits!=(GAM_C_CustBitNeedModuleMatrices|(1ul<<28)) &&
         bits!=(GAM_C_CustBitNeedModuleMatrices|GAM_C_CustBitProjectile))) return NULL;
    obj=HIE_fn_hGetSuperObjectObject(ball);
    /* Match Objinit's dispatch set. Reject unexpected extra mini-structures. */
    for (j=0;j<sizeof(*obj)/sizeof(void *);++j)
        if (j!=0 && j!=1 && j!=2 && j!=3 && j!=5 && j!=8 &&
            M_VoidMiniStructurePointer(obj,j)) return NULL;
    if (!obj->h_3dData || !obj->h_3dData->h_Family || !obj->h_3dData->h_InitialState ||
        ball->hLocalMatrix!=&obj->h_3dData->stGLIObjectMatrix || !ball->hGlobalMatrix ||
        ball->hGlobalMatrix!=obj->h_3dData->p_stGLIObjectAbsoluteMatrix ||
        !obj->h_Dynam || !obj->h_Dynam->p_stDynamics || !obj->h_Dynam->p_stParsingDatas ||
        !obj->h_CollSet || !obj->h_SectInfo || !obj->h_SectInfo->hNodeInSector ||
        SECT_GetCharacterInList(obj->h_SectInfo->hNodeInSector)!=ball ||
        !obj->h_SectInfo->hCurrentSector || !(m=oso_key_mind(ball)) ||
        !oso_plum_recovery_storage(m,p) ||
        (!p->enabled && memcmp(m->p_stDsgMem->p_cDsgMemBuffer,&trigger,4)) ||
        !oso_plum_recovery_cursor(m,old->phase,p->reflex)) return NULL;
    for (i=0;i<OSO_KEY_COUNT;++i) if (others[i]) {
        AI_tdstMind *peer=oso_key_mind(others[i]);
        AI_tdstIntelligence *a,*b;
        if (!peer || !peer->p_stDsgMem ||
            m->p_stDsgMem->p_cDsgMemBuffer==peer->p_stDsgMem->p_cDsgMemBuffer ||
            m->p_stDsgMem->p_cDsgMemBuffer==peer->p_stDsgMem->p_cDsgMemBufferInit) return NULL;
        for (j=0;j<2;++j) {
            a=j ? m->p_stReflex : m->p_stIntelligence;
            b=j ? peer->p_stReflex : peer->p_stIntelligence;
            if (!b || !b->p_stActionTable || a->p_stActionTable->p_stEntry==b->p_stActionTable->p_stEntry)
                return NULL;
        }
    }
    return obj;
}

/* ids: validated atomic host presence, BEFORE oso_host_presence removes
 * any slot. dying: first authoritative life mark BEFORE drop_interactions.
 * A generic forget, expired module, low HP or invalid binding isn't loss. */
static void oso_plum_recovery_capture(unsigned ready,const unsigned long *ids,void *dying)
{
    unsigned i;
    if (!oso_key_host() || (!!ids==!!dying)) return;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumKey *k=oso_plum_keys+i;
        unsigned s=k->seat,j=s-1;
        OsoPlumPresence slot;
        tdstEngineObject *obj;
        AI_tdstMind *hero,*m;
        if (s<2 || s>4 || !k->hero || !k->object || !k->owner || !k->lease ||
            (ids ? ((ready&(1u<<j)) && ids[j]==k->owner) : dying!=k->hero) ||
            !oso_plum_presence_read(s,&slot) || k->hero!=slot.actor || k->lease!=slot.lease ||
            k->owner!=oso_owner_id(j) || k->lease!=oso_actor_generation(s) ||
            (k->request!=1 && k->request!=2)) continue;
        if (!(hero=oso_plum_private_mind(s,k->hero,k->object)) ||
            !oso_mushroom_private(k->object,HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor)) ||
            !oso_key_field(hero,115,59,eDsgVarType_Perso,sizeof k->ball) ||
            oso_key_byte(hero,115,80)!=0 ||
            (oso_key_item(hero)!=k->ball && (k->phase!=OSO_KEY_RELEASE || oso_key_item(hero))) ||
            !(obj=oso_plum_recovery_ball(i,k)) || (ids && !oso_key_bound(k))) continue;
        m=oso_key_mind(k->ball);
        oso_plum_losses[i]=(OsoPlumLoss){*k,obj,m,m->p_stDsgMem->p_cDsgMemBuffer,
            slot.session,ids ? ids[j] : k->owner,dying ? OSO_PLUM_DIED : OSO_PLUM_DEPARTED,0,0};
    }
}

/* Fix I29 reads d59 to test bit 8 at action end and exits to I2/R4.
 * The existing stale-command guard suppresses writes after cancellation.
 * Never clear that operand or change P1's behavior or animation here. */
static uint64_t oso_plum_main_hold(const OsoPlumKey *k,uint64_t *tick)
{
    AI_tdstMind *m;
    AI_tdstComport *it,*rt;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    uint64_t session;
    if (k->seat!=1 || k->phase!=OSO_KEY_HELD || !k->ball || !k->object ||
        (k->request!=1 && k->request!=2) || k->world!=gp_stDynamicWorld ||
        _stricmp(g_stEngineStructure.szLevelName,"Plum_10") ||
        !(session=oso_plum_main_session(k->hero,k->lease,tick)) ||
        k->owner!=oso_owner_id(0) || ((oso_dead_mask()|oso_new_deaths|oso_fresh_clones())&1u) ||
        HIE_fn_hGetSuperObjectObject(k->hero)!=k->object || !(st=oso_std(k->hero)) ||
        st->otObjectPersonalType || st->otObjectFamilyType || st->otObjectModelType ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        fn_h_StandardGameGetSuperObject(st)!=k->hero || !(m=oso_key_mind(k->hero)) ||
        oso_key_byte(m,115,9)!=7 || oso_key_byte(m,115,80)!=0 || oso_key_item(m)!=k->ball ||
        !(it=oso_mushroom_table(m->p_stIntelligence,46)) ||
        !(rt=oso_mushroom_table(m->p_stReflex,16)) ||
        m->p_stIntelligence->p_stCurrentComport!=it+28 || m->p_stReflex->p_stCurrentComport!=rt+12 ||
        !(n=oso_key_root(m->p_stIntelligence)) || !oso_plum_recovery_length(n,260)) return 0;
#define OSO_MAIN_NODE(i,d,t,v) (n[i].ucDepth==(d) && n[i].eType==(t) && n[i].uParam.lValue==(v))
    if (!OSO_MAIN_NODE(9,1,0,0) || !OSO_MAIN_NODE(10,2,1,77) || !OSO_MAIN_NODE(11,1,0,8) ||
        !OSO_MAIN_NODE(12,2,0,0) || !OSO_MAIN_NODE(13,3,2,24) || !OSO_MAIN_NODE(14,4,11,59) ||
        !OSO_MAIN_NODE(15,4,1,75) || !OSO_MAIN_NODE(16,5,12,8) || !OSO_MAIN_NODE(17,2,0,8) ||
        !OSO_MAIN_NODE(27,3,4,71) || n[28].eType!=28 || n[28].uParam.pComport!=it+1 ||
        n[29].eType!=28 || n[29].uParam.pComport!=rt+3) return 0;
#undef OSO_MAIN_NODE
    return session;
}

static int oso_plum_main_live_peer(unsigned eligible)
{
    unsigned s;
    for (s=2;s<=4;++s) if (eligible&(1u<<(s-1))) {
        HIE_tdstSuperObject *peer=oso_player_actor(s);
        if (oso_mushroom_live(s,peer)) return 1;
    }
    return 0;
}

/* The ordinary P383 test of a currently published hold. Never use a
 * previously observed carry as the source for the loss receipt. */
static int oso_plum_current_hold(unsigned i,OsoPlumLoss *out,int *live)
{
    OsoPlumKey *k=oso_plum_keys+i;
    const OsoPlumKeyProfile *profile=oso_plum_key_profiles+i;
    uint64_t tick,session;
    tdstEngineObject *obj;
    AI_tdstMind *m;
    if (k->seat!=1 || oso_plum_losses[i].session ||
        (profile->ball!=46 && profile->ball!=74) ||
        oso_module_item_at(oso_modules,GAM_g_ulEngineTrameNumber,k->lease,1)!=(unsigned long)profile->ball ||
        !(session=oso_plum_main_hold(k,&tick)) || tick==UINT64_MAX) return 0;
    if (live) {
        *live=oso_plum_main_live_peer(14u);
        if (!*live && oso_plum_retry.stage!=OSO_RETRY_NEXT) return 0;
    }
    if (!(obj=oso_plum_recovery_ball(i,k)) || !oso_key_bound(k)) return 0;
    m=oso_key_mind(k->ball);
    if (oso_barrel_rule(m->p_stIntelligence)!=4 || oso_barrel_rule(m->p_stReflex)!=2) return 0;
    *out=(OsoPlumLoss){*k,obj,m,m->p_stDsgMem->p_cDsgMemBuffer,
        session,k->owner,OSO_PLUM_DEPARTED,0,tick+1};
    return 1;
}

static int oso_plum_retry_play(void)
{
    return oso_key_host() && !_stricmp(g_stEngineStructure.szLevelName,"Plum_10") &&
        !oso_key_turn && !oso_plum_key_running && !oso_control_sequence() &&
        !oso_scene_active() && !oso_encounter_waiting() && !oso_party_paused() &&
        !oso_reconnecting() && !oso_team_wipe() && !oso_cp_opening.stage;
}

/* Exactly one empty, previously reserved slot. Before presence its slot
 * lease is zero; after -2 it must still be preloaded from the reservation.
 * Check inactive slots too, including full-width reservation collisions. */
static int oso_plum_retry_empty(const OsoPlumRetry *r,int before)
{
    unsigned j;
    if (r->seat<2 || r->seat>4 || !r->lease || r->lease==r->held.lease ||
        ((oso_dead_mask()|oso_new_deaths)&(1u|(1u<<(r->seat-1)))) ||
        oso_fresh_clones() || !oso_mushroom_live(1,r->held.hero)) return 0;
    for (j=0;j<4;++j) {
        OsoPlumPresence slot;
        if (oso_owner_id(j)!=r->owners[j]) return 0;
        if (j+1!=r->seat && r->owners[j]==r->owners[r->seat-1]) return 0;
        if (!j) continue;
        if (!oso_plum_presence_read(j+1,&slot) || slot.session!=r->session) return 0;
        if (j+1==r->seat) {
            if (slot.actor || slot.reserved!=r->lease || slot.lease!=(before ? 0 : r->lease))
                return 0;
        } else {
            if (slot.reserved==r->lease || slot.lease==r->lease) return 0;
            if (before && (oso_active_roster()&(1u<<j))) {
                HIE_tdstSuperObject *peer=oso_player_actor(j+1);
                tdstEngineObject *obj;
                if (!peer || peer!=slot.actor || !slot.lease || slot.reserved ||
                    !(obj=HIE_fn_hGetSuperObjectObject(peer)) ||
                    !oso_plum_private_mind(j+1,peer,obj) ||
                    !oso_mushroom_private(obj,r->held.object)) return 0;
            } else if (slot.actor || slot.lease) return 0;
        }
    }
    return 1;
}

static int oso_plum_retry_same(const OsoPlumRetry *r,unsigned i,const OsoPlumLoss *now)
{
    const OsoPlumKey *a=&r->held,*b=&now->old;
    return oso_plum_retry_binding==oso_plum_keys+i && r->session==now->session &&
        r->tick==now->main_tick-1 && a->world==b->world && a->ball==b->ball &&
        a->hero==b->hero && a->object==b->object && a->owner==b->owner &&
        a->lease==b->lease && a->request==b->request && r->object==now->object &&
        r->mind==now->mind && r->storage==now->storage;
}

static void oso_plum_retry_begin(unsigned ready,const unsigned long ids[4])
{
    OsoPlumRetry r={0};
    OsoPlumPresence slot;
    unsigned i,j,old=oso_active_roster()&14u,bit=ready&14u;
    if (ready!=(1u|bit) || !bit || (bit&(bit-1u)) || !old || (old&(old-1u)) ||
        (old&bit) || oso_active_roster()!=(old|1u) || !oso_plum_retry_play() ||
        !oso_plum_main_live_peer(old)) return;
    r.seat=bit==2 ? 2 : bit==4 ? 3 : 4;
    if (!ids[r.seat-1] || !oso_plum_presence_read(r.seat,&slot) || !slot.reserved) return;
    for (j=0;j<4;++j) r.owners[j]=ids[j];
    r.frame=GAM_g_ulEngineTrameNumber;
    r.lease=slot.reserved;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumLoss h;
        if (!oso_plum_current_hold(i,&h,NULL)) continue;
        r.held=h.old; r.object=h.object; r.mind=h.mind; r.storage=h.storage;
        r.session=h.session; r.tick=h.main_tick;
        if (r.tick==UINT64_MAX || !oso_plum_retry_empty(&r,1)) return;
        r.stage=OSO_RETRY_APPLY;
        oso_plum_retry=r;
        oso_plum_retry_binding=oso_plum_keys+i;
        return;
    }
}

static void oso_plum_retry_applied(int result,uint64_t session,uint64_t tick,const uint64_t *lease)
{
    OsoPlumRetry *r=&oso_plum_retry;
    uint64_t committed;
    unsigned j;
    if (r->stage!=OSO_RETRY_APPLY || result!=-2 || !lease ||
        r->session!=session || r->tick!=tick || r->frame!=GAM_g_ulEngineTrameNumber ||
        !oso_plum_retry_binding || !oso_plum_retry_play() ||
        oso_plum_main_session(r->held.hero,r->held.lease,&committed)!=session || committed!=tick ||
        oso_active_roster()!=(1u|(1u<<(r->seat-1))) || !oso_plum_retry_empty(r,0)) goto reject;
    for (j=0;j<4;++j)
        if (lease[j]!=(!j ? r->held.lease : j+1==r->seat ? r->lease : 0)) goto reject;
    r->stage=OSO_RETRY_SYNC;
    return;
reject:
    r->stage=OSO_RETRY_NONE;
    oso_plum_retry_binding=NULL;
}

/* Only the post-life step can authorize a single next observation. */
static void oso_plum_retry_sync(void)
{
    OsoPlumRetry *r=&oso_plum_retry;
    unsigned i;
    if (r->stage==OSO_RETRY_SYNC && r->frame==GAM_g_ulEngineTrameNumber &&
        oso_active_roster()==(1u|(1u<<(r->seat-1))) && oso_plum_retry_play() && !oso_life_wiped() &&
        oso_plum_retry_empty(r,0)) {
        for (i=0;i<OSO_KEY_COUNT;++i) {
            OsoPlumLoss now;
            if (oso_plum_current_hold(i,&now,NULL) && oso_plum_retry_same(r,i,&now)) {
                oso_plum_retry_copied=0;
                r->stage=OSO_RETRY_NEXT;
                return;
            }
        }
    }
    r->stage=OSO_RETRY_NONE;
    oso_plum_retry_binding=NULL;
}

static int oso_plum_retry_matches(unsigned ready,const unsigned long ids[4],
                                  unsigned i,const OsoPlumLoss *now)
{
    const OsoPlumRetry *r=&oso_plum_retry;
    unsigned j;
    if (r->stage!=OSO_RETRY_NEXT || ready!=(1u<<(r->seat-1)) ||
        oso_active_roster()!=(ready|1u) || GAM_g_ulEngineTrameNumber-r->frame!=1ul ||
        !oso_plum_retry_copied || oso_modules[0].tick!=r->frame || !oso_plum_retry_play() ||
        !oso_plum_retry_same(r,i,now) || !oso_plum_retry_empty(r,0)) return 0;
    for (j=0;j<4;++j) if (ids[j]!=r->owners[j]) return 0;
    return 1;
}

static void oso_plum_main_departure(unsigned ready,const unsigned long ids[4])
{
    unsigned i;
    if ((ready&1u) || !(ready&14u) || !(oso_active_roster()&1u) || !ids[0] ||
        _stricmp(g_stEngineStructure.szLevelName,"Plum_10") ||
        ids[0]!=oso_owner_id(0) || oso_key_turn || oso_plum_key_running ||
        oso_control_sequence() || oso_scene_active() || oso_encounter_waiting() ||
        oso_party_paused() || oso_reconnecting() || oso_team_wipe() || oso_cp_opening.stage) return;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumLoss now,*p=oso_plum_losses+i;
        unsigned s;
        int live;
        if (!oso_plum_current_hold(i,&now,&live)) continue;
        if (!live) {
            if (!oso_plum_retry_matches(ready,ids,i,&now)) continue;
            now.retry_lease=oso_plum_retry.lease;
        }
        *p=now;
        p->peer_mask=ready;
        for (s=2;s<=4;++s) if (ready&(1u<<(s-1))) {
            p->peer_owner[s-2]=ids[s-1];
            /* A missing fresh bit cannot turn a new member of a group into
             * a survivor. Preserve the existing single-seat live path. */
            if (p->retry_lease) continue; /* Must be a fresh, complete apply. */
            if (ready==(1u<<(s-1)) ||
                (oso_player_actor(s) && ids[s-1] && ids[s-1]==oso_owner_id(s-1)))
                p->continuing|=1u<<(s-1);
        }
        return;
    }
}

/* Always reports the actual host apply result before life sync. Even -2
 * advances the tick and can leave allocation bits for rolled-back actors. */
void oso_plum_recovery_batch(int applied,uint64_t session,uint64_t tick,const uint64_t lease[4])
{
    unsigned i;
    oso_plum_retry_applied(applied,session,tick,lease);
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumLoss *p=oso_plum_losses+i;
        unsigned s,mask=p->peer_mask;
        OsoPlumBatch next={0};
        if (p->old.seat!=1 || !mask) continue;
        p->batch=next;
        if (mask&(mask-1u)) p->continuing&=~oso_fresh_clones();
        if ((mask&~14u) || applied!=1 || session!=p->session || tick!=p->main_tick ||
            !lease || oso_active_roster()!=mask || oso_fresh_clones()!=mask) continue;
        for (s=2;s<=4;++s) if (mask&(1u<<(s-1))) {
            unsigned j=s-2;
            if (!p->peer_owner[j] || oso_owner_id(s-1)!=p->peer_owner[j] ||
                !lease[s-1] || lease[s-1]!=oso_actor_generation(s) ||
                !(next.actor[j]=oso_player_actor(s))) break;
            if (p->retry_lease && ((mask&(mask-1u)) || lease[0]!=p->old.lease ||
                lease[s-1]!=p->retry_lease)) break;
            next.lease[j]=lease[s-1];
        }
        if (s==5) p->batch=next;
    }
}

static int oso_plum_main_arrival_slot(const OsoPlumLoss *p,unsigned s)
{
    unsigned j=s-2;
    OsoPlumPresence slot;
    HIE_tdstSuperObject *a=p->batch.actor[j];
    tdstEngineObject *obj;
    MS_tdxHandleToStandardGame st;
    if (!a || a==p->old.hero || !p->peer_owner[j] || !p->batch.lease[j] ||
        oso_owner_id(s-1)!=p->peer_owner[j] ||
        ((oso_dead_mask()|oso_new_deaths)&(1u<<(s-1))) ||
        !oso_plum_presence_read(s,&slot) || slot.session!=p->session ||
        (p->retry_lease && (slot.lease!=p->retry_lease || slot.reserved!=p->retry_lease)) ||
        slot.actor!=a || oso_player_actor(s)!=a || slot.lease!=p->batch.lease[j] ||
        oso_actor_generation(s)!=slot.lease || (slot.reserved && slot.reserved!=slot.lease)) return 0;
    return (obj=HIE_fn_hGetSuperObjectObject(a)) && obj!=p->old.object &&
        oso_plum_fresh_slot(s,a,obj) && oso_mushroom_private(obj,p->old.object) &&
        (st=oso_std(a)) && st->ucHitPoints && fn_h_StandardGameGetSuperObject(st)==a &&
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))==(GAM_C_Always|GAM_C_Active);
}

static int oso_plum_main_arrival(const OsoPlumLoss *p)
{
    unsigned s,n,count=0,mask=p->peer_mask;
    AI_tdstMind *seen[3];
    if (!mask || (mask&~14u) || oso_active_roster()!=mask || oso_fresh_clones()!=mask) return 0;
    for (s=2;s<=4;++s) if (mask&(1u<<(s-1))) {
        AI_tdstMind *m;
        if (!oso_plum_main_arrival_slot(p,s)) return 0;
        m=oso_key_mind(p->batch.actor[s-2]);
        if (!m) return 0;
        /* Private relative to P1 is insufficient if siblings share AI. */
        for (n=0;n<count;++n)
            if (m->p_stIntelligence==seen[n]->p_stIntelligence ||
                m->p_stReflex==seen[n]->p_stReflex ||
                m->p_stIntelligence==seen[n]->p_stReflex ||
                m->p_stReflex==seen[n]->p_stIntelligence) return 0;
        seen[count++]=m;
    }
    return 1;
}

static int oso_plum_main_confirmed(const OsoPlumLoss *p)
{
    uint64_t tick;
    return p->session && p->main_tick && p->edge==OSO_PLUM_DEPARTED && !p->replacement &&
        p->next_owner==p->old.owner && !(oso_active_roster()&1u) &&
        !oso_player_actor(1) && !oso_actor_generation(1) && !oso_modules[0].id &&
        oso_plum_main_hold(&p->old,&tick)==p->session && tick==p->main_tick &&
        (!p->retry_lease || oso_std(p->old.hero)->ucHitPoints) &&
        ((!p->retry_lease && oso_plum_main_live_peer(p->continuing)) ||
         oso_plum_main_arrival(p));
}

static int oso_plum_recovery_confirmed(const OsoPlumLoss *p)
{
    unsigned s=p->old.seat,j=s-1,bit=1u<<j;
    OsoPlumPresence slot;
    if (s==1) return oso_plum_main_confirmed(p);
    if (!oso_plum_presence_read(s,&slot) || p->session!=slot.session ||
        oso_owner_id(j)!=p->next_owner) return 0;
    if (p->edge==OSO_PLUM_DIED)
        return ((oso_dead_mask()|oso_new_deaths)&bit) && !(oso_fresh_clones()&bit) &&
            oso_actor_generation(s)==p->old.lease && oso_player_actor(s)==p->old.hero;
    if (p->replacement) {
        if (!p->next_owner || p->next_owner==p->old.owner || p->replacement==p->old.lease ||
            _stricmp(g_stEngineStructure.szLevelName,"Plum_10")) return 0;
        if (p->edge==OSO_PLUM_DEPARTED)
            return !(oso_active_roster()&bit) && !slot.actor && !slot.lease &&
                slot.reserved==p->replacement;
    }
    if (p->edge==OSO_PLUM_RETURNED) {
        /* Only a witnessed empty reservation can reach this branch. A
         * failed allocation keeps the reservation for the next frame. */
        uint64_t lease=p->replacement ? p->replacement : p->old.lease;
        if (!(oso_active_roster()&bit) || (!p->replacement && p->next_owner!=p->old.owner) ||
            (slot.reserved && slot.reserved!=lease)) return 0;
        if (!slot.actor) return slot.reserved==lease && (!slot.lease || slot.lease==lease);
        return slot.lease==lease && oso_actor_generation(s)==slot.lease;
    }
    if (p->next_owner==p->old.owner)
        return !(oso_active_roster()&bit) && !slot.actor && slot.reserved==p->old.lease;
    if (slot.reserved || slot.lease==p->old.lease) return 0;
    if (oso_active_roster()&bit) return p->next_owner && oso_actor_generation(s);
    return !slot.actor;
}

/* A new ready owner can have no actor after seats_apply rolls back.
 * This proves the old Plum slot was emptied, never that a replacement
 * is live. Wait for normal confirmation before allowing a reset. */
static int oso_plum_recovery_allocating(const OsoPlumLoss *p)
{
    unsigned s=p->old.seat;
    OsoPlumPresence slot;
    return !p->replacement && p->edge==OSO_PLUM_DEPARTED && p->next_owner && p->next_owner!=p->old.owner &&
        !_stricmp(g_stEngineStructure.szLevelName,"Plum_10") &&
        oso_plum_presence_read(s,&slot) && p->session==slot.session &&
        oso_owner_id(s-1)==p->next_owner && (oso_active_roster()&(1u<<(s-1))) &&
        !slot.actor && !slot.lease && !slot.reserved;
}

/* Always.c calls before *any* owner, slot or life changes. A
 * canceled binding cannot be captured twice. If a second roster edge
 * would erase its proof, verify the old edge now and require the new
 * postcondition at reset. Never transfer a carry to a returning actor. */
void oso_plum_recovery_presence(unsigned ready,const unsigned long ids[4])
{
    unsigned i;
    if (!ids || !oso_key_host()) {
        oso_plum_retry=(OsoPlumRetry){0};
        oso_plum_retry_binding=NULL;
        return;
    }
    if (!_stricmp(g_stEngineStructure.szLevelName,"Water_10") ||
        !_stricmp(g_stEngineStructure.szLevelName,"Plum_10")) {
        for (i=0;i<OSO_KEY_COUNT;++i) {
            OsoPlumLoss *p=oso_plum_losses+i;
            OsoPlumKey *k=oso_plum_keys+i;
            unsigned j=p->old.seat-1;
            int present;
            if (!p->session || j<1 || j>3 || k->seat || k->phase ||
                k->world!=gp_stDynamicWorld || k->world!=p->old.world || k->ball!=p->old.ball ||
                (!oso_plum_recovery_confirmed(p) && !oso_plum_recovery_allocating(p))) continue;
            present=!!(ready&(1u<<j));
            if (ids[j]==p->old.owner && (p->next_owner!=p->old.owner ||
                (p->edge==OSO_PLUM_DIED && present))) continue;
            /* During a deferred reset the replacement can itself leave.
             * Only its still-allocated, confirmed slot can attest the new
             * reservation. A failed allocation has generation zero. */
            if (ids[j]!=p->next_owner) p->replacement=0;
            else if (!present && !p->replacement && ids[j] && ids[j]!=p->old.owner &&
                     !_stricmp(g_stEngineStructure.szLevelName,"Plum_10"))
                p->replacement=oso_actor_generation(j+1);
            p->edge=present && (ids[j]==p->old.owner || p->replacement) ?
                OSO_PLUM_RETURNED : OSO_PLUM_DEPARTED;
            p->next_owner=ids[j];
        }
    }
    oso_plum_main_departure(ready,ids);
    oso_plum_retry=(OsoPlumRetry){0};
    oso_plum_retry_binding=NULL;
    if (ready&1u) oso_plum_retry_begin(ready,ids);
    oso_plum_recovery_capture(ready,ids,NULL);
}

/* Once per full step after the roster AND P40 cancellation, outside any
 * hierarchy walk. Native initialization owns SAI, animation, physics,
 * sector insertion, custom bits, collider, action tables and I1/R3. */
static void oso_plum_recovery_tick(void)
{
    unsigned i;
    oso_plum_retry_sync();
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumLoss p=oso_plum_losses[i];
        OsoPlumKey *k=oso_plum_keys+i;
        tdstEngineObject *obj;
        if (!p.session) continue;
        /* Pause/reconnect may straddle a confirmed departure. Keep the
         * receipt, revalidating all identities when play resumes. */
        if (p.old.seat!=1 && oso_key_host() && p.old.world==gp_stDynamicWorld &&
            (oso_party_paused() || oso_reconnecting() || oso_scene_active() ||
             oso_control_sequence() || oso_encounter_waiting()) &&
            !oso_team_wipe() && !oso_life_wiped() && !oso_cp_opening.stage) continue;
        oso_plum_losses[i]=(OsoPlumLoss){0};
        if (!oso_key_host() || oso_key_turn || oso_plum_key_running ||
            oso_scene_active() || oso_control_sequence() ||
            oso_team_wipe() || oso_life_wiped() || oso_encounter_waiting() ||
            oso_party_paused() || oso_reconnecting() || oso_cp_opening.stage ||
            k->seat || k->phase || k->world!=p.old.world || k->ball!=p.old.ball) continue;
        if (p.old.world==gp_stDynamicWorld && oso_plum_recovery_allocating(&p)) {
            oso_plum_losses[i]=p;
            continue;
        }
        if (!oso_plum_recovery_confirmed(&p) ||
            !(obj=oso_plum_recovery_ball(i,&p.old)) || obj!=p.object ||
            oso_key_mind(k->ball)!=p.mind || p.mind->p_stDsgMem->p_cDsgMemBuffer!=p.storage ||
            (p.old.seat==1 && (oso_barrel_rule(p.mind->p_stIntelligence)!=4 ||
                               oso_barrel_rule(p.mind->p_stReflex)!=2)) ||
            !gp_stDynamicWorld->hGlobalMatrix ||
            !SAI_fn_p_vGetTableValuePointerOf(&obj->h_3dData->stGLIObjectMatrix,M_3dData_SAIFlags))
            continue;
        fn_vInitOneObject(obj,OTI_PlayerDead);
        MEC_fn_vImposeActorMatrix(p.old.ball);
    }
}
#endif
#endif
