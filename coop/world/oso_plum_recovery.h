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

typedef struct {
    OsoPlumKey old;
    tdstEngineObject *object;
    AI_tdstMind *mind;
    char *storage;
    uint64_t session;
    unsigned long next_owner;
    enum { OSO_PLUM_DEPARTED, OSO_PLUM_DIED, OSO_PLUM_RETURNED } edge;
} OsoPlumLoss;
static OsoPlumLoss oso_plum_losses[OSO_KEY_COUNT];

static void oso_plum_recovery_clear(void)
{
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
    unsigned j,i;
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
        } else {
            if (ball || so!=old->ball) return NULL;
            ball=so;
        }
    }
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

static int oso_plum_recovery_confirmed(const OsoPlumLoss *p);

/* ids: validated atomic host presence, BEFORE oso_host_presence removes
 * any slot. dying: first authoritative life mark BEFORE drop_interactions.
 * A generic forget, expired module, low HP or invalid binding isn't loss. */
static void oso_plum_recovery_capture(unsigned ready,const unsigned long *ids,void *dying)
{
    unsigned i;
    if (!oso_key_host() || (!!ids==!!dying)) return;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumKey *k=oso_plum_keys+i;
        OsoPlumLoss *p=oso_plum_losses+i;
        unsigned s=k->seat,j=s-1;
        OsoPlumPresence slot;
        tdstEngineObject *obj;
        AI_tdstMind *hero,*m;
        /* A death already dropped the binding. If this presence update
         * also removes that guest, confirm the death before life sync
         * clears its bit. The safe tick must then prove the departure. */
        if (ids && p->edge==OSO_PLUM_DIED && !s && !k->phase && p->old.world==gp_stDynamicWorld &&
            k->world==p->old.world && k->ball==p->old.ball &&
            !_stricmp(g_stEngineStructure.szLevelName,"Plum_10") &&
            oso_plum_recovery_confirmed(p)) {
            unsigned old=p->old.seat-1;
            if (!(ready&(1u<<old)) || ids[old]!=p->old.owner) {
                p->next_owner=ids[old];
                p->edge=OSO_PLUM_DEPARTED;
            }
        }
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
            slot.session,ids ? ids[j] : k->owner,dying ? OSO_PLUM_DIED : OSO_PLUM_DEPARTED};
    }
}

static int oso_plum_recovery_confirmed(const OsoPlumLoss *p)
{
    unsigned s=p->old.seat,j=s-1,bit=1u<<j;
    OsoPlumPresence slot;
    if (!oso_plum_presence_read(s,&slot) || p->session!=slot.session ||
        oso_owner_id(j)!=p->next_owner) return 0;
    if (p->edge==OSO_PLUM_DIED)
        return ((oso_dead_mask()|oso_new_deaths)&bit) && !(oso_fresh_clones()&bit) &&
            oso_actor_generation(s)==p->old.lease && oso_player_actor(s)==p->old.hero;
    if (p->edge==OSO_PLUM_RETURNED) {
        /* Only a witnessed empty reservation can reach this branch. A
         * failed allocation keeps the reservation for the next frame. */
        if (!(oso_active_roster()&bit) || p->next_owner!=p->old.owner ||
            (slot.reserved && slot.reserved!=p->old.lease)) return 0;
        if (!slot.actor) return slot.reserved==p->old.lease &&
            (!slot.lease || slot.lease==p->old.lease);
        return slot.lease==p->old.lease && oso_actor_generation(s)==slot.lease;
    }
    if (p->next_owner==p->old.owner)
        return !(oso_active_roster()&bit) && !slot.actor && slot.reserved==p->old.lease;
    if (slot.reserved || slot.lease==p->old.lease) return 0;
    if (oso_active_roster()&bit) return p->next_owner && oso_actor_generation(s);
    return !slot.actor;
}

/* Always.c calls before *any* owner, slot or life changes. Water's
 * canceled binding cannot be captured twice. If a second roster edge
 * would erase its proof, verify the old edge now and require the new
 * postcondition at reset. Never transfer a carry to a returning actor. */
void oso_plum_recovery_presence(unsigned ready,const unsigned long ids[4])
{
    unsigned i;
    if (!ids || !oso_key_host()) return;
    if (!_stricmp(g_stEngineStructure.szLevelName,"Water_10")) {
        for (i=0;i<OSO_KEY_COUNT;++i) {
            OsoPlumLoss *p=oso_plum_losses+i;
            OsoPlumKey *k=oso_plum_keys+i;
            unsigned j=p->old.seat-1;
            int present;
            if (!p->session || j<1 || j>3 || k->seat || k->phase ||
                k->world!=gp_stDynamicWorld || k->world!=p->old.world || k->ball!=p->old.ball ||
                !oso_plum_recovery_confirmed(p)) continue;
            present=!!(ready&(1u<<j));
            if (ids[j]==p->old.owner && (p->next_owner!=p->old.owner ||
                (p->edge==OSO_PLUM_DIED && present))) continue;
            p->edge=present && ids[j]==p->old.owner ? OSO_PLUM_RETURNED : OSO_PLUM_DEPARTED;
            p->next_owner=ids[j];
        }
    }
    oso_plum_recovery_capture(ready,ids,NULL);
}

/* Once per full step after the roster AND P40 cancellation, outside any
 * hierarchy walk. Native initialization owns SAI, animation, physics,
 * sector insertion, custom bits, collider, action tables and I1/R3. */
static void oso_plum_recovery_tick(void)
{
    unsigned i;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumLoss p=oso_plum_losses[i];
        OsoPlumKey *k=oso_plum_keys+i;
        tdstEngineObject *obj;
        if (!p.session) continue;
        /* Pause/reconnect may straddle a confirmed departure. Keep the
         * receipt, revalidating all identities when play resumes. */
        if (oso_key_host() && p.old.world==gp_stDynamicWorld &&
            (oso_party_paused() || oso_reconnecting() || oso_scene_active() ||
             oso_control_sequence() || oso_encounter_waiting()) &&
            !oso_team_wipe() && !oso_life_wiped() && !oso_cp_opening.stage) continue;
        oso_plum_losses[i]=(OsoPlumLoss){0};
        if (!oso_key_host() || oso_key_turn || oso_plum_key_running ||
            oso_scene_active() || oso_control_sequence() ||
            oso_team_wipe() || oso_life_wiped() || oso_encounter_waiting() ||
            oso_party_paused() || oso_reconnecting() || oso_cp_opening.stage ||
            k->seat || k->phase || k->world!=p.old.world || k->ball!=p.old.ball ||
            !oso_plum_recovery_confirmed(&p) ||
            !(obj=oso_plum_recovery_ball(i,&p.old)) || obj!=p.object ||
            oso_key_mind(k->ball)!=p.mind || p.mind->p_stDsgMem->p_cDsgMemBuffer!=p.storage ||
            !gp_stDynamicWorld->hGlobalMatrix ||
            !SAI_fn_p_vGetTableValuePointerOf(&obj->h_3dData->stGLIObjectMatrix,M_3dData_SAIFlags))
            continue;
        fn_vInitOneObject(obj,OTI_PlayerDead);
        MEC_fn_vImposeActorMatrix(p.old.ball);
    }
}
#endif
#endif
