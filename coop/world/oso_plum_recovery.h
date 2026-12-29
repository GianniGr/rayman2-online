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
    unsigned main_return; /* Only a proved gap can issue this one-shot receipt. */
    AI_tdstDsgMem *held_mem;
    const char *held_init;
    unsigned char held_position[12];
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

/* Each failed apply authorizes at most one guarded hierarchy walk.
 * The original loss expires normally. Retain no failed clone. */
typedef struct {
    OsoPlumLoss loss;
    unsigned long frame,owners[4];
    uint64_t reserved[4],serial;
    unsigned joining;
    AI_tdstMind *hero_mind;
    AI_tdstDsgMem *hero_mem,*ball_mem;
    char *hero_storage;
    unsigned index,visits,rolled_back;
    unsigned previous,initial_mask,return_hp;
#ifdef OSO_PLUM_NATIVE_OFFER
    unsigned failures,offer,ended,partial,verified,saved_hp;
    unsigned long asked_frame,first_ms;
    uint64_t asked_tick;
#endif
#ifdef OSO_PLUM_NATIVE_WALK
    enum { OSO_FREEZE_OFF, OSO_FREEZE_ARMED, OSO_FREEZE_SEEN } freeze;
#endif
    enum { OSO_GAP_NONE, OSO_GAP_APPLY, OSO_GAP_SYNC, OSO_GAP_WALK,
           OSO_GAP_RETRY, OSO_GAP_RESYNC, OSO_GAP_READY } stage;
} OsoPlumGap;
static OsoPlumGap oso_plum_gap;
#ifdef OSO_PLUM_RECOVERY_FIXTURE
/* test_plum_recovery.c owns its OsoSeats and serial in this TU. */
static unsigned joined;
static unsigned oso_new_guests(void) { return joined & oso_fresh_clones(); }
static uint64_t oso_plum_allocation(unsigned *pending)
{
    *pending=oso_native.joining;
    return serial;
}
#endif

static void oso_plum_gap_clear(void)
{
    oso_plum_gap=(OsoPlumGap){0};
    oso_plum_watch=(OsoPlumWatch){0};
}

static void oso_plum_recovery_clear(void)
{
    oso_plum_gap_clear();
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
/* Only the two fixed Plum receivers. Count personal IDs before filtering
 * malformed copies. Never infer absence or credit from visibility. */
static int oso_plum_fixed_pair(unsigned i)
{
    const OsoPlumKeyProfile *p=oso_plum_key_profiles+i;
    return !_stricmp(g_stEngineStructure.szLevelName,"Plum_10") &&
        ((p->ball==46 && p->socket==73) || (p->ball==74 && p->socket==35));
}

static HIE_tdstSuperObject *oso_plum_fixed_socket(unsigned i)
{
    const OsoPlumKeyProfile *p=oso_plum_key_profiles+i;
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    HIE_tdstSuperObject *so,*found=NULL;
    unsigned r,balls=0;
    int socket;
    if (!roots[0] || !roots[1] || roots[0]==roots[1]) return NULL;
    for (r=0;r<2;++r) {
        for (so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            AI_tdstMind *m;
            if (!st) continue;
            /* An unlinked walk can have zero balls. Never ignore an
             * additional personal ID just because its model is invalid. */
            if (st->otObjectPersonalType==p->ball-1 &&
                (r || balls++ || so->hFatherDyn!=roots[r] ||
                 oso_key_index(so,&socket)!=(int)i || socket)) return NULL;
            if (st->otObjectPersonalType!=p->socket-1) continue;
            if (found || so->hFatherDyn!=roots[r] ||
                oso_key_index(so,&socket)!=(int)i || !socket ||
                (st->ulCustomBits&GAM_C_CustBitAIUser1) ||
                (st->ucMiscFlags&7u)!=(r ? 2u : 6u)) return NULL;
            if (r && ((st->ucMiscFlags&0x40u) || st->ucPlatFormType ||
                (so->ulFlags&(HIE_C_Flag_ulHidden|HIE_C_Flag_Superimposed)) ||
                (int)st->eInitFlagWhenDeadOrTaken!=p->socket_reset)) return NULL;
            m=oso_key_mind(so);
            if (!oso_key_mode(m,p,1) || oso_key_byte(m,3,0)!=p->colour) return NULL;
            found=so;
        }
    }
    return found;
}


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
    if (old->seat==1 && (oso_plum_fixed_pair(index) ?
        !oso_plum_fixed_socket(index) : main_sockets!=1)) return NULL;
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
    out->held_mem=m->p_stDsgMem;
    out->held_init=out->held_mem->p_cDsgMemBufferInit;
    memcpy(out->held_position,out->storage+8,sizeof out->held_position);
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

static int oso_plum_main_arrival(const OsoPlumLoss *p);

/* Called after the full ball check, which requires exactly one receiver. */
static HIE_tdstSuperObject *oso_plum_gap_socket(unsigned i)
{
    HIE_tdstSuperObject *so;
    int socket;
    if (oso_plum_fixed_pair(i)) return oso_plum_fixed_socket(i);
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn)
        if (oso_key_index(so,&socket)==(int)i && socket) return so;
    return NULL;
}

#ifdef OSO_PLUM_NATIVE_WALK
/* Only after validating the template and resolving the fixed ball. */
static int oso_plum_same_steps(const OsoPlumLoss *p,unsigned long published)
{
    return !GAM_g_bInGameMenu && !GAM_g_bEngineIsInPaused &&
        !g_stEngineStructure.g_hNextMainActor && GAM_g_ulEngineTrameNumber!=published &&
        p->old.hero->hFatherDyn==gp_stDynamicWorld && !oso_std(p->old.hero)->ucPlatFormType &&
        oso_std(p->old.hero)->ulLastTrame==published && oso_std(p->old.ball)->ulLastTrame==published;
}
#endif

/* Only the native host with life records can establish this stronger
 * history. Losing it does not change ordinary absent-P1 recovery. Called
 * after validating the retained main slot, ball and storage identities. */
static unsigned oso_plum_return_health(const OsoPlumGap *g,unsigned long published)
{
#ifdef OSO_LIFE_H
    const OsoPlumLoss *p=&g->loss;
    const OsoReturn *r=oso_returns;
    MS_tdxHandleToStandardGame st=oso_std(p->old.hero);
    unsigned j,mask=p->peer_mask;
    if (GAM_g_bEngineFrozen || GAM_g_bInGameMenu || GAM_g_bEngineIsInPaused ||
        g_stEngineStructure.g_hNextMainActor || oso_main_held(p->old.hero) ||
        p->old.hero->hFatherDyn!=gp_stDynamicWorld || st->ucPlatFormType ||
        GAM_g_ulEngineTrameNumber==published || st->ulLastTrame!=published ||
        oso_std(p->old.ball)->ulLastTrame!=published ||
        oso_life.clock_paused || oso_life.token || oso_life.encounter!=OSO_FREE_PLAY ||
        oso_life.pending!=OSO_CONTINUE || oso_life.recovery.id ||
        r->owner!=p->old.owner || !r->used || !r->hp || r->returning || r->dead ||
        r->ticks || !st->ucHitPoints || st->ucHitPoints>st->ucHitPointsMax) return 0;
    if (g->stage==OSO_GAP_APPLY) {
        /* First presence and failed apply precede life's departure. */
        if (oso_life.roster!=g->previous || !(g->previous&1u) || g->frame-published!=1ul) return 0;
    } else if (g->stage==OSO_GAP_READY) {
        /* The successful batch saw life still private. The roster edge
         * and the completed HP restore must both be visible now. */
        if (oso_life.roster!=(mask|1u) ||
            st->ucHitPoints!=(r->hp<st->ucHitPointsMax ? r->hp : st->ucHitPointsMax)) return 0;
        for (j=1;j<4;++j) if (mask&(1u<<j)) {
            HIE_tdstSuperObject *a=oso_player_actor(j+1);
            MS_tdxHandleToStandardGame guest;
            if (r[j].owner!=g->owners[j] || !r[j].used || r[j].dead || r[j].returning ||
                !a || a!=p->batch.actor[j-1] || !(guest=oso_std(a)) ||
                !guest->ucHitPoints || guest->ucHitPoints>guest->ucHitPointsMax) return 0;
        }
    } else if (oso_life.roster!=mask) return 0;
    return r->hp;
#else
    (void)g; (void)published;
    return 0;
#endif
}

static int oso_plum_public_main(const OsoPlumLoss *p)
{
    return !p->continuing && !p->retry_lease && p->peer_mask &&
        oso_active_roster()==(p->peer_mask|1u) &&
        oso_player_actor(1)==p->old.hero && oso_actor_generation(1)==p->old.lease &&
        oso_owner_id(0)==p->old.owner;
}

/* Host presence runs before owners change. A pending ID can be visible
 * for multiple polls before first readiness. An earlier failed reserved
 * return can also leave its full lease preloaded in an empty ready slot. */
static void oso_plum_gap_begin(unsigned i,const OsoPlumLoss *p,const unsigned long *ids)
{
    OsoPlumGap g={0};
    unsigned j,n,mask=p->peer_mask;
    HIE_tdstSuperObject *socket;
    if (!mask || (mask&~14u) || p->retry_lease || p->main_tick==UINT64_MAX ||
        oso_plum_gap.stage || !(socket=oso_plum_gap_socket(i))) return;
    g.serial=oso_plum_allocation(&g.joining);
    if (g.serial<p->session || g.serial<p->old.lease || (g.joining&~14u)) return;
    for (j=0;j<4;++j) {
        OsoPlumPresence slot;
        unsigned bit=1u<<j;
        g.owners[j]=ids[j];
        for (n=0;n<j;++n) if (ids[j] && ids[n]==ids[j]) return;
        if (!j) continue;
        if (!oso_plum_presence_read(j+1,&slot) || slot.session!=p->session ||
            slot.lease>g.serial || slot.reserved>g.serial || ((mask&bit) && !ids[j])) return;
        if (ids[j]!=oso_owner_id(j)) {
            /* Match oso_host_presence, including inactive owner changes. */
            if (ids[j]) g.joining|=bit;
            else g.joining&=~bit;
        } else if (mask&bit) {
            if (slot.actor) return;
            if (slot.reserved) {
                if ((g.joining&bit) ||
                    slot.lease!=((oso_active_roster()&bit) ? slot.reserved : 0)) return;
                g.reserved[j]=slot.reserved;
            } else if (slot.lease || !(g.joining&bit)) return;
        } else if (ids[j])
            g.reserved[j]=slot.lease ? slot.lease : slot.reserved;
    }
    g.hero_mind=oso_key_mind(p->old.hero);
    if (!g.hero_mind || !(g.hero_mem=g.hero_mind->p_stDsgMem) ||
        !(g.hero_storage=g.hero_mem->p_cDsgMemBuffer)) return;
    g.ball_mem=p->mind->p_stDsgMem;
    g.index=i;
    g.loss=*p;
    g.loss.continuing=0;
    g.frame=GAM_g_ulEngineTrameNumber;
    g.stage=OSO_GAP_APPLY;
    g.previous=oso_active_roster();
    g.initial_mask=mask;
    g.return_hp=oso_plum_return_health(&g,oso_modules[0].tick);
#ifdef OSO_PLUM_NATIVE_OFFER
    g.saved_hp=g.return_hp;
    g.first_ms=GetTickCount();
#endif
#ifdef OSO_PLUM_NATIVE_WALK
    if (g.frame-oso_modules[0].tick==1ul && oso_plum_same_steps(p,oso_modules[0].tick))
        g.freeze=OSO_FREEZE_ARMED;
#endif
    oso_plum_gap=g;
    oso_plum_watch=(OsoPlumWatch){oso_plum_keys+i,p->old,socket,0,0,0,oso_modules[0].tick};
}

static int oso_plum_gap_consistent(const OsoPlumGap *g)
{
    unsigned pending,j,expected=g->joining;
    const OsoPlumLoss *p=&g->loss;
    /* Successful apply consumes joining only after its batch callback. */
    if (g->stage==OSO_GAP_READY) {
        if (oso_new_guests()!=(expected&p->peer_mask)) return 0;
        expected&=~p->peer_mask;
    } else if (oso_new_guests()) return 0;
    if (oso_plum_allocation(&pending)!=g->serial || pending!=expected ||
        oso_key_mind(p->old.hero)!=g->hero_mind || g->hero_mind->p_stDsgMem!=g->hero_mem ||
        g->hero_mem->p_cDsgMemBuffer!=g->hero_storage || p->mind->p_stDsgMem!=g->ball_mem)
        return 0;
    for (j=1;j<4;++j)
        if (oso_modules[j].id==(unsigned long)oso_plum_key_profiles[g->index].ball &&
            GAM_g_ulEngineTrameNumber-oso_modules[j].tick<=1ul) return 0;
    return 1;
}

static int oso_plum_gap_state(OsoPlumGap *g,int arrived)
{
    const OsoPlumLoss *p=&g->loss;
    const OsoPlumKey *k=oso_plum_keys+g->index;
    uint64_t tick;
    unsigned j,mask=p->peer_mask;
    if (oso_plum_watch.key!=k || !oso_plum_retry_play() || oso_life_wiped() ||
        ((oso_dead_mask()|oso_new_deaths)&(mask|1u)) ||
        (p->main_return ? (!arrived || !oso_plum_public_main(p)) :
         (oso_active_roster()!=mask || oso_player_actor(1) || oso_actor_generation(1))) ||
        oso_plum_main_hold(&p->old,&tick)!=p->session || tick!=p->main_tick ||
        !oso_std(p->old.hero)->ucHitPoints ||
        oso_plum_recovery_ball(g->index,&p->old)!=p->object ||
        oso_plum_gap_socket(g->index)!=oso_plum_watch.socket ||
        oso_key_mind(p->old.ball)!=p->mind || !oso_plum_gap_consistent(g) ||
        g->ball_mem->p_cDsgMemBuffer!=p->storage ||
        oso_barrel_rule(p->mind->p_stIntelligence)!=4 || oso_barrel_rule(p->mind->p_stReflex)!=2 ||
        !gp_stDynamicWorld->hGlobalMatrix ||
        !SAI_fn_p_vGetTableValuePointerOf(&p->object->h_3dData->stGLIObjectMatrix,M_3dData_SAIFlags))
        return 0;
#ifdef OSO_PLUM_NATIVE_WALK
    /* The original I4 copy must have come from the preceding native
     * step, with the same P1 and ball both treated in that step. Keep
     * their stamps unchanged through the failed batch and every retry.
     * Losing this extra proof before a frozen visit leaves the ordinary
     * two-dispatch path intact. After such a visit it is mandatory. */
    if (g->freeze!=OSO_FREEZE_OFF) {
        if (!oso_plum_same_steps(p,oso_plum_watch.published)) {
            if (g->freeze==OSO_FREEZE_SEEN) return 0;
            g->freeze=OSO_FREEZE_OFF;
        }
        /* Thaw by the next presence, and through apply and life sync.
         * Never use an engine freeze as permission to reset. */
        if (g->freeze==OSO_FREEZE_SEEN && GAM_g_bEngineFrozen &&
            (g->stage!=OSO_GAP_WALK || GAM_g_ulEngineTrameNumber!=g->frame)) return 0;
    }
#endif
    if (g->return_hp && g->return_hp!=oso_plum_return_health(g,oso_plum_watch.published))
        g->return_hp=0;
    if (p->main_return && (!g->return_hp || oso_plum_watch.allow_cancel ||
        oso_key_player(1,p->old.hero)!=g->hero_mind)) return 0;
    if (g->stage!=OSO_GAP_APPLY &&
        (!oso_plum_watch.canceled || oso_plum_watch.dropping || k->world!=p->old.world || k->ball!=p->old.ball ||
         k->hero || k->object || k->owner || k->lease || k->seat || k->phase || k->request ||
         oso_modules[0].id || oso_modules[0].lease || oso_modules[0].tick)) return 0;
    for (j=1;j<4;++j) {
        OsoPlumPresence slot;
        if (oso_owner_id(j)!=g->owners[j] || !oso_plum_presence_read(j+1,&slot) ||
            slot.session!=p->session || slot.reserved!=g->reserved[j]) return 0;
        if (arrived && (mask&(1u<<j))) continue; /* P383 checks the fresh actor. */
        if (slot.actor || slot.lease!=((mask&(1u<<j)) ? g->reserved[j] : 0) ||
            oso_player_actor(j+1) || oso_actor_generation(j+1)) return 0;
    }
    return 1;
}

#ifdef OSO_PLUM_NATIVE_OFFER
/* Only a failed, life-cancelled host update can request a local restart.
 * The request belongs to this watch. No file, wipe, or seat authority. */
enum { OSO_PLUM_LIMIT=1024, OSO_PLUM_MISSED=1, OSO_PLUM_TIMEOUT=2 };

/* HOLD_SECONDS is eight seconds. A realtime 60 Hz run would lose its
 * owner evidence before 1024 attempts. Neither a stalled clock nor a
 * single long frame should request a restart. Unsigned Win32 ms wrap. */
static int oso_plum_due(const OsoPlumGap *g)
{
    unsigned long elapsed=GetTickCount()-g->first_ms;
    return g->failures==OSO_PLUM_LIMIT ||
        (g->failures>=60 && g->failures<OSO_PLUM_LIMIT && elapsed>=2000ul && elapsed<0x80000000ul);
}

/* A traversal can temporarily omit a direct child. Do not follow a cached
 * ball pointer while unlinked. Only keep an independently identified P1
 * or receiver quiet for the rest of this one failed walk. This cannot
 * record either required visit or authorize a reset. */
static int oso_plum_unlinked(OsoPlumGap *g,unsigned bit)
{
    const OsoPlumLoss *p=&g->loss;
    const OsoPlumKeyProfile *profile=oso_plum_key_profiles+g->index;
    HIE_tdstSuperObject *so,*rx=NULL;
    const OsoPlumKey *k=oso_plum_keys+g->index;
    unsigned main=0,i,pending;
    uint64_t tick;
    int socket;
    if ((bit!=1 && bit!=4) || g->offer || g->freeze==OSO_FREEZE_OFF ||
        (g->visits&2u) || !oso_plum_retry_play() || oso_life_wiped() ||
        oso_plum_watch.key!=k || k->world!=p->old.world || k->ball!=p->old.ball ||
        k->seat || k->hero || k->object || k->lease || k->owner || k->phase || k->request ||
        oso_plum_losses[g->index].session || ((oso_dead_mask()|oso_new_deaths)&(p->peer_mask|1u)) ||
        oso_plum_allocation(&pending)!=g->serial || pending!=g->joining || oso_new_guests() ||
        GAM_g_bInGameMenu || GAM_g_bEngineIsInPaused || g_stEngineStructure.g_hNextMainActor ||
        p->old.world!=gp_stDynamicWorld || oso_active_roster()!=p->peer_mask ||
        oso_player_actor(1) || oso_actor_generation(1) ||
        oso_plum_main_hold(&p->old,&tick)!=p->session || tick!=p->main_tick ||
        oso_key_mind(p->old.hero)!=g->hero_mind || g->hero_mind->p_stDsgMem!=g->hero_mem ||
        g->hero_mem->p_cDsgMemBuffer!=g->hero_storage ||
        oso_std(p->old.hero)->ulLastTrame!=oso_plum_watch.published ||
        p->old.hero->hFatherDyn!=gp_stDynamicWorld || !oso_std(p->old.hero)->ucHitPoints ||
        !oso_plum_watch.canceled || oso_plum_watch.allow_cancel || oso_plum_watch.dropping ||
        oso_modules[0].id || oso_modules[0].lease || oso_modules[0].tick) return 0;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        if (so==p->old.ball) return 0;
        if (so==p->old.hero) ++main;
        if (oso_key_index(so,&socket)!=(int)g->index) continue;
        if (!socket || rx) return 0;
        rx=so;
    }
    for (i=1;i<4;++i) {
        OsoPlumPresence slot;
        if (oso_modules[i].id==(unsigned long)profile->ball || oso_owner_id(i)!=g->owners[i] ||
            !oso_plum_presence_read(i+1,&slot) || slot.session!=p->session || slot.actor ||
            slot.reserved!=g->reserved[i] || oso_player_actor(i+1) || oso_actor_generation(i+1) ||
            slot.lease!=((p->peer_mask&(1u<<i)) ? g->reserved[i] : 0)) return 0;
    }
    if (oso_plum_fixed_pair(g->index)) {
        rx=oso_plum_gap_socket(g->index);
        return main==1 && rx && rx==oso_plum_watch.socket;
    }
    return main==1 && rx && rx==oso_plum_watch.socket && rx->hFatherDyn==gp_stDynamicWorld &&
        (oso_std(rx)->ucMiscFlags&7u)==6u && !(oso_std(rx)->ulCustomBits&GAM_C_CustBitAIUser1) &&
        oso_key_mode(oso_key_mind(rx),profile,1) && oso_key_byte(oso_key_mind(rx),3,0)==profile->colour;
}

/* Additional proof for the local restart only. Call after gap_state has
 * resolved the ball, main slot, receiver and private storage. A clone's
 * stale d59 alone is not a claim; its actual mailbox must be idle. */
static int oso_plum_restart_safe(const OsoPlumGap *g,int arrived)
{
    const OsoPlumLoss *p=&g->loss;
    HIE_tdstSuperObject *so;
    unsigned i,main=0;
    if (g->freeze==OSO_FREEZE_OFF || GAM_g_bEngineFrozen || p->main_return ||
        !oso_plum_same_steps(p,oso_plum_watch.published) ||
        oso_plum_watch.allow_cancel || oso_plum_losses[g->index].session ||
        oso_life.roster!=p->peer_mask || oso_life.clock_paused || oso_life.token ||
        oso_life.encounter!=OSO_FREE_PLAY || oso_life.pending!=OSO_CONTINUE ||
        oso_life.recovery.id || oso_main_held(p->old.hero) ||
        oso_returns[0].owner!=p->old.owner || !oso_returns[0].used || !g->saved_hp ||
        oso_returns[0].hp!=g->saved_hp ||
        oso_returns[0].dead || oso_returns[0].returning || oso_returns[0].ticks ||
        oso_std(p->old.hero)->ucHitPoints>oso_std(p->old.hero)->ucHitPointsMax ||
        (arrived && !oso_plum_main_arrival(p))) return 0;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn)
        if (so==p->old.hero) ++main;
    if (main!=1) return 0;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        const OsoPlumKey *k=oso_plum_keys+i;
        if (i!=g->index && (k->ball==p->old.ball || k->hero==p->old.hero || k->seat==1)) return 0;
    }
    for (i=1;i<4;++i) {
        if (oso_modules[i].id==(unsigned long)oso_plum_key_profiles[g->index].ball) return 0;
        if (!(p->peer_mask&(1u<<i))) continue;
        if (oso_returns[i].owner!=g->owners[i] || !oso_returns[i].used || oso_returns[i].dead) return 0;
        if (arrived && (oso_returns[i].returning ||
            oso_key_byte(oso_key_mind(p->batch.actor[i-1]),115,80)!=0)) return 0;
    }
    return 1;
}

/* Last step of an already authorized P1 loss. OTI_PlayerDead keeps
 * d4, so I1 would otherwise place at an old R2 sample and turn gravity
 * off. Restore only the authored empty vector before native callbacks. */
static int oso_plum_start_position(unsigned i,const OsoPlumLoss *p)
{
    static const unsigned char empty[12]={0};
    if (p->old.seat!=1) return 1;
    if (!oso_plum_fixed_pair(i) || p->old.phase!=OSO_KEY_HELD ||
        !p->held_mem || p->mind->p_stDsgMem!=p->held_mem ||
        p->held_mem->p_cDsgMemBuffer!=p->storage || !p->held_init ||
        p->held_mem->p_cDsgMemBufferInit!=p->held_init ||
        memcmp(p->held_init+8,empty,sizeof empty) ||
        memcmp(p->storage+8,p->held_position,sizeof empty)) return 0;
    if (memcmp(p->held_position,empty,sizeof empty))
        memcpy(p->storage+8,empty,sizeof empty);
    return 1;
}

static void oso_plum_restart_accept(OsoPlumGap *g,int arrived)
{
    HIE_tdstSuperObject *ball=g->loss.old.ball;
    tdstEngineObject *obj=g->loss.object;
    int ok=g->ended && g->verified && g->frame==GAM_g_ulEngineTrameNumber &&
        g->frame-g->asked_frame==1ul && g->asked_tick && g->asked_tick!=UINT64_MAX &&
        g->loss.main_tick==g->asked_tick+1 && (g->visits&3u)==3u &&
        ((g->offer==OSO_PLUM_MISSED && g->stage==(arrived ? OSO_GAP_READY : OSO_GAP_WALK)) ||
         (g->offer==OSO_PLUM_TIMEOUT && !arrived && g->stage==OSO_GAP_RESYNC &&
          oso_plum_due(g))) &&
        oso_fresh_clones()==(arrived ? g->loss.peer_mask : g->rolled_back) &&
        oso_plum_gap_state(g,arrived) && oso_plum_restart_safe(g,arrived);
    if (ok) ok=oso_plum_start_position(g->index,&g->loss);
    oso_plum_gap_clear();
    if (!ok) return;
    fn_vInitOneObject(obj,OTI_PlayerDead);
    MEC_fn_vImposeActorMatrix(ball);
}

/* GameEng, outside both hierarchy walks. Never synthesize a visit. A
 * missing visit costs a separate, complete new walk on the next apply.
 * A long complete history yields to ordinary settlement on +1. */
static void oso_plum_restart_end(void)
{
    OsoPlumGap *g=&oso_plum_gap;
    int arrived=g->stage==OSO_GAP_READY;
    if (g->stage!=OSO_GAP_WALK && !(arrived && g->offer==OSO_PLUM_MISSED)) return;
    if (g->ended || g->frame!=GAM_g_ulEngineTrameNumber) {
        oso_plum_gap_clear();
        return;
    }
    g->ended=1;
    if (!g->offer && (g->visits&3u)==3u && !oso_plum_due(g)) return;
    if (oso_fresh_clones()!=(arrived ? g->loss.peer_mask : g->rolled_back) ||
        !oso_plum_gap_state(g,arrived)) {
        oso_plum_gap_clear();
        return;
    }
    if (g->offer==OSO_PLUM_MISSED) {
        if ((g->visits&3u)==3u) oso_plum_restart_accept(g,arrived);
        else oso_plum_gap_clear();
        return;
    }
    if (oso_plum_restart_safe(g,0)) {
        g->asked_frame=g->frame;
        g->asked_tick=g->loss.main_tick;
        g->offer=(g->visits&3u)==3u ? OSO_PLUM_TIMEOUT : OSO_PLUM_MISSED;
    }
}
#endif

/* GameEng.c before life/input/AI/physics. Suppress only these exact fixed
 * actors in the failed update. A direct reaction bypass revokes the watch. */
static int oso_plum_gap_guard(HIE_tdstSuperObject *so)
{
    OsoPlumGap *g=&oso_plum_gap;
    unsigned bit=oso_plum_watched_actor(so);
    if (!bit) return 0;
#ifdef OSO_PLUM_NATIVE_OFFER
    if (!g->ended && g->frame==GAM_g_ulEngineTrameNumber && !((g->visits|g->partial)&bit)) {
        if (g->stage==OSO_GAP_READY && g->offer==OSO_PLUM_MISSED &&
            oso_plum_gap_state(g,1) && oso_plum_restart_safe(g,1)) {
            g->visits|=bit;
            return 1;
        }
        if (g->stage==OSO_GAP_WALK && oso_fresh_clones()==g->rolled_back &&
            oso_plum_unlinked(g,bit)) {
            g->partial|=bit;
            return 1;
        }
    }
    if (g->ended || (g->partial&bit)) { oso_plum_gap_clear(); return 0; }
#endif
    if (g->stage!=OSO_GAP_WALK || GAM_g_ulEngineTrameNumber!=g->frame ||
        (g->visits&bit) || oso_fresh_clones()!=g->rolled_back ||
        !oso_plum_gap_state(g,0)) {
        oso_plum_gap_clear();
        return 0;
    }
    g->visits|=bit;
    return 1;
}

/* Only the nonplatform dynamic walker calls this, on its frozen branch
 * after checking active and not already treated. No visit can be supplied
 * by the next presence poll. Never run or stamp a skipped actor. */
#ifdef OSO_PLUM_NATIVE_WALK
static void oso_plum_gap_frozen(HIE_tdstSuperObject *so,HIE_tdstSuperObject *main)
{
    OsoPlumGap *g=&oso_plum_gap;
    unsigned bit=oso_plum_watched_actor(so);
    if (!(bit&3u)) return;
    if (!GAM_g_bEngineFrozen || main!=g->loss.old.hero ||
        g->freeze==OSO_FREEZE_OFF || g->stage!=OSO_GAP_WALK ||
        GAM_g_ulEngineTrameNumber!=g->frame) {
        oso_plum_gap_clear();
        return;
    }
    g->freeze=OSO_FREEZE_SEEN;
    /* Share cancellation, exact identity, rollback and duplicate checks
     * with sector dispatch. A rejected observation clears the watch. */
    (void)oso_plum_gap_guard(so);
}
#endif
static void oso_plum_gap_presence(unsigned ready,const unsigned long *ids)
{
    OsoPlumGap *g=&oso_plum_gap;
    unsigned j;
    if (!g->stage) return;
    /* Never fold P1 into the allocation mask. A simultaneous return
     * requires the original guest set, even after an earlier contraction. */
    unsigned returning=ready&1u;
    if (returning) {
        if (ready!=(g->initial_mask|1u) || g->initial_mask!=g->loss.peer_mask) {
            oso_plum_gap_clear();
            return;
        }
        ready&=~1u;
    }
    if (g->stage==OSO_GAP_WALK &&
        ((g->visits&3u)==3u
#ifdef OSO_PLUM_NATIVE_OFFER
         || (g->ended && g->offer==OSO_PLUM_MISSED && !returning)
#endif
        ) && ids &&
        GAM_g_ulEngineTrameNumber-g->frame==1ul &&
        (ready==g->loss.peer_mask ||
         (g->loss.peer_mask==12u && (ready==4u || ready==8u))) &&
        !oso_plum_losses[g->index].session && !oso_fresh_clones() &&
        oso_plum_gap_state(g,0)) {
        for (j=0;j<4;++j) if (ids[j]!=g->owners[j]) break;
        if (j==4 && (!returning || g->return_hp)) {
            /* Only after proving the previous roster and all four owners:
             * P3 or P4 may sit out. Keep reservations and pending joins. */
#ifdef OSO_PLUM_NATIVE_OFFER
            if (g->offer==OSO_PLUM_MISSED && (g->verified || !oso_plum_restart_safe(g,0))) {
                oso_plum_gap_clear();
                return;
            }
#endif
            g->loss.peer_mask=ready;
            g->loss.main_return=returning;
            g->stage=OSO_GAP_RETRY;
            return;
        }
    }
    oso_plum_gap_clear();
}

static void oso_plum_gap_batch(int result,uint64_t session,uint64_t tick,const uint64_t *lease)
{
    OsoPlumGap *g=&oso_plum_gap;
    OsoPlumLoss *p=&g->loss;
    unsigned j,n,mask=p->peer_mask,allocated;
    int retry=g->stage==OSO_GAP_RETRY,arrived=result==1;
    if (!g->stage) return;
    allocated=oso_fresh_clones();
    /* A retry needs its own presence, next tick and next engine frame.
     * Only -2 proves rollback. A failed last tick has no safe successor. */
    if ((!retry && g->stage!=OSO_GAP_APPLY) || (!arrived && result!=-2) ||
        (arrived && !retry) || (!arrived && tick==UINT64_MAX) ||
        !lease || session!=p->session || tick!=p->main_tick+retry ||
        GAM_g_ulEngineTrameNumber-g->frame!=(unsigned long)retry ||
        lease[0]!=p->old.lease || oso_active_roster()!=(mask|p->main_return) ||
        (p->main_return && (!retry || !arrived || !g->return_hp)) ||
        (arrived ? allocated!=mask : (allocated&~mask) || allocated==mask))
        goto reject;
    for (j=1;j<4;++j) {
        uint64_t gen=lease[j];
        if (!(mask&(1u<<j))) {
            if (gen) goto reject;
            continue;
        }
        /* Any lower requested seat must precede this rolled-back clone. */
        if ((allocated&(1u<<j)) && (mask&~allocated&((1u<<j)-1u))) goto reject;
        /* oso_actor_frame spends one serial per unreserved seat in seat
         * order, including unattempted seats after the first failed spawn. */
        if (!gen || (g->reserved[j] ? g->reserved[j]!=gen :
            (g->serial==UINT64_MAX || ++g->serial!=gen))) goto reject;
        for (n=0;n<4;++n)
            if (n!=j && (lease[n]==gen || g->reserved[n]==gen)) goto reject;
        if (arrived) {
            if (oso_actor_generation(j+1)!=gen ||
                !(p->batch.actor[j-1]=oso_player_actor(j+1))) goto reject;
            p->batch.lease[j-1]=gen;
        }
    }
    p->main_tick=tick;
    if (!oso_plum_gap_state(g,arrived)) goto reject;
    g->frame=GAM_g_ulEngineTrameNumber;
    if (arrived) g->stage=OSO_GAP_READY;
    else {
        g->rolled_back=allocated;
        /* Never re-arm cancellation. The first roster drop consumed it. */
        if (!retry) oso_plum_watch.allow_cancel=1;
        g->stage=retry ? OSO_GAP_RESYNC : OSO_GAP_SYNC;
    }
    return;
reject:
    oso_plum_gap_clear();
}

/* The first failed sync consumes the ordinary loss in recovery_tick.
 * Every subsequent sync requires it to be absent. Only a complete fresh
 * apply can issue a single new receipt to the existing reset path. */
static void oso_plum_gap_sync(void)
{
    OsoPlumGap *g=&oso_plum_gap;
    if (!g->stage) return;
    if (GAM_g_ulEngineTrameNumber==g->frame) {
        uint64_t prior=oso_plum_losses[g->index].session;
        if (((g->stage==OSO_GAP_SYNC && prior==g->loss.session) ||
             (g->stage==OSO_GAP_RESYNC && !prior)) &&
            oso_fresh_clones()==g->rolled_back && oso_plum_gap_state(g,0)) {
#ifdef OSO_PLUM_NATIVE_OFFER
            if (g->offer==OSO_PLUM_TIMEOUT ||
                (g->failures==OSO_PLUM_LIMIT && g->offer!=OSO_PLUM_MISSED)) {
                if (g->offer==OSO_PLUM_TIMEOUT && g->ended) {
                    g->verified=1;
                    oso_plum_restart_accept(g,0);
                } else oso_plum_gap_clear();
                return;
            }
            if (g->offer==OSO_PLUM_MISSED && (!g->ended || !oso_plum_restart_safe(g,0))) {
                oso_plum_gap_clear();
                return;
            }
            ++g->failures;
            g->verified=g->offer==OSO_PLUM_MISSED;
            g->partial=g->ended=0;
#endif
            g->visits=0;
            g->stage=OSO_GAP_WALK;
            return;
        }
        if (g->stage==OSO_GAP_READY && !prior && oso_plum_gap_state(g,1) &&
            oso_plum_main_arrival(&g->loss)) {
#ifdef OSO_PLUM_NATIVE_OFFER
            if (g->offer==OSO_PLUM_MISSED) {
                if (g->ended && oso_plum_restart_safe(g,1)) {
                    g->verified=1;
                    g->visits=g->partial=g->ended=0;
                    return;
                }
                oso_plum_gap_clear();
                return;
            }
#endif
            oso_plum_losses[g->index]=g->loss;
        }
    }
    oso_plum_gap_clear();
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
        if (live) oso_plum_gap_begin(i,p,ids);
        return;
    }
}

/* Always reports the actual host apply result before life sync. Even -2
 * advances the tick and can leave allocation bits for rolled-back actors. */
void oso_plum_recovery_batch(int applied,uint64_t session,uint64_t tick,const uint64_t lease[4])
{
    unsigned i;
    oso_plum_gap_batch(applied,session,tick,lease);
    oso_plum_retry_applied(applied,session,tick,lease);
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumLoss *p=oso_plum_losses+i;
        unsigned s,mask=p->peer_mask;
        OsoPlumBatch next={0};
        if (p->old.seat!=1 || !mask) continue;
        p->batch=next;
        if (mask&(mask-1u)) p->continuing&=~oso_fresh_clones();
        else if (applied==-2) p->continuing=0; /* The sole spawn failed. */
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
    if (!mask || (mask&~14u) || oso_active_roster()!=(mask|p->main_return) ||
        oso_fresh_clones()!=mask) return 0;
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
        p->next_owner==p->old.owner && !oso_modules[0].id &&
        (p->main_return ? oso_plum_public_main(p) :
         (!(oso_active_roster()&1u) && !oso_player_actor(1) && !oso_actor_generation(1))) &&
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
    oso_plum_gap_presence(ready,ids);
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
    oso_plum_gap_sync();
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
        if (!oso_plum_start_position(i,&p)) continue;
        fn_vInitOneObject(obj,OTI_PlayerDead);
        MEC_fn_vImposeActorMatrix(p.old.ball);
    }
}
#endif
#endif
