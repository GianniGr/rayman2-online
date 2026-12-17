#ifndef OSO_HEALTH_ACTORS_H
#define OSO_HEALTH_ACTORS_H

/* GameEng.c, after the actor and life adapters. One host process per visit.
 * The codec owns the file layout. Only the synchronous prepare/commit pair
 * borrows destination actors and SAI addresses. */
#include <stdlib.h>
#include "oso_health_transfer.h"

typedef struct {
    OsoHealthRow row;
    uint64_t lease;             /* zero until first verified allocation */
    unsigned long bound;
    int observed;               /* post-step sample, never an old entry heal */
} OsoHealthGuest;

typedef struct {
    uint64_t epoch;
    HIE_tdstSuperObject *world;  /* identity only; never dereferenced */
    OsoHealthGuest guest[4];
} OsoHealthVisit;

typedef struct {
    OsoHealthVisit next;
    MS_tdxHandleToStandardGame target[4];
    unsigned char *table[3];
    OsoHealth fixed;
    unsigned unmatched;
    int seated;
} OsoHealthPlan;

static OsoHealthPlan oso_health_plan;
static OsoHealthVisit oso_health_visit;

static uint64_t oso_health_epoch(const char *text)
{
    uint64_t value=0;
    if (!text || !*text) return 0;
    for (;*text;++text) {
        unsigned digit=(unsigned)(*text-'0');
        if (digit>9 || value>(UINT64_MAX-digit)/10) return 0;
        value=value*10+digit;
    }
    return value;
}

static int oso_health_hub(void)
{
    return !_stricmp(g_stEngineStructure.szLevelName,"Mapmonde");
}

static int oso_health_bonus(void)
{
    return !_stricmp(g_stEngineStructure.szLevelName,"Bonux");
}

/* The authenticated presence poll supplies both active and held owners.
 * Never infer an owner from the older bitmask-only roster. Require the
 * life adapter to have consumed the same poll before touching its cache. */
static uint64_t oso_health_context(int departure)
{
    const char *level=g_stEngineStructure.szLevelName,*expected=getenv("OSO_EXPECT_MAP");
    const char *campaign=getenv("OSO_CAMPAIGN"),*enabled=getenv("OSO_HEALTH_TRANSFER");
    uint64_t epoch=oso_health_epoch(getenv("OSO_HEALTH_EPOCH"));
    unsigned active=oso_active_roster(),i,j;
    if (!epoch || oso_seat() || !enabled || strcmp(enabled,"1") ||
        !campaign || strcmp(campaign,"1") || !expected || !*level ||
        _stricmp(level,expected) || !_stricmp(level,"Menu") || !gp_stDynamicWorld ||
        (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying &&
         !(departure && g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel)) ||
        (active & ~15u) || active!=oso_life.roster ||
        (oso_health_visit.epoch && (epoch!=oso_health_visit.epoch ||
                                   gp_stDynamicWorld!=oso_health_visit.world))) return 0;
    for (i=0;i<4;i++) {
        unsigned long owner=oso_owner_id(i);
        void *actor=oso_player_actor(i+1);
        uint64_t lease=oso_actor_generation(i+1);
        if (owner!=(uint32_t)owner || owner!=oso_returns[i].owner ||
            ((active & (1u<<i)) ? !owner : actor!=NULL) || !!lease!=!!actor) return 0;
        for (j=0;j<i;j++)
            if ((owner && owner==oso_owner_id(j)) ||
                (lease && lease==oso_actor_generation(j+1)) ||
                (actor && actor==oso_player_actor(j+1))) return 0;
    }
    return epoch;
}

/* A solo Rhop checkpoint can outlive the fighter's reservation. Its
 * opening flag must be read before #50 runs, even though the listener
 * clock has advanced to the wipe. No health is applied in this pass.
 * The caller separately verifies the CP1 spawn pair and registration. */
static int oso_health_observer_preview(const uint8_t *raw,size_t size,
                                       uint64_t base,uint32_t key)
{
    OsoHealthTransfer saved;
    unsigned i;
    if (!key || base<=key || base>UINT32_MAX || oso_sim ||
        _stricmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        !(oso_active_roster()&14u) || (oso_active_roster()&1u) ||
        oso_owner_id(0) || oso_player_actor(1) || getenv("OSO_WIPE_DELTA") ||
        !oso_health_decode(&saved,raw,size) || saved.epoch!=oso_health_context(0) ||
        saved.presence!=1 || saved.continuation!=1) return 0;
    for (i=1;i<4;i++)
        if (oso_owner_id(i)==saved.row[0].owner) return 0;
    return 1;
}

static OsoHealth oso_health_read(MS_tdxHandleToStandardGame st)
{
    OsoHealth hp={st->ucHitPoints,st->ucHitPointsMax,st->ucHitPointsMaxMax,st->ucSaveHitPoints};
    return hp;
}

static int oso_health_shape(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st)
{
    tdstEngineObject *obj;
    if (!so || !st || st->h_SuperObject!=so || st->otObjectFamilyType ||
        st->otObjectModelType || !(st->ulCustomBits&GAM_C_CustBitRayman) ||
        st->ucSaveHitPointsMax!=30 || HIE_fn_SO_bIsSuperimposed(so) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=st ||
        !obj->h_3dData || !obj->h_Brain || !obj->h_Brain->p_stMind) return 0;
    return 1;
}

static int oso_health_adult(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,
                            const OsoHealth *refresh)
{
    OsoHealth hp;
    if (!oso_health_shape(so,st) || oso_hero_terminal(so)) return 0;
    hp=oso_health_read(st);
    /* A lease refresh can restore the guest H/C onto a new copy of #1
     * whose inherited B exceeds that smaller C. Only the authenticated
     * post-step sample can replace the inherited byte on a fresh target. */
    if (refresh && hp.b>hp.c && hp.c==refresh->c) hp.b=refresh->b;
    return oso_health_valid(&hp);
}

/* Rayman may be in the inactive tree, unseated, or no longer main. The
 * three current-value registrations are identified by address, not order.
 * Neither restart H nor the initial saved max belongs to this triple. */
static MS_tdxHandleToStandardGame oso_health_registered_for(unsigned char *table[3],
                                                           HIE_tdstSuperObject *rider)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*so;
    MS_tdxHandleToStandardGame fixed=NULL;
    SAI_tdxHandleToListEntry e;
    unsigned char *live[3];
    unsigned i,pass,seen=0;
    /* Only the authenticated #42 exit supplies a nested fixed actor. Keep
     * scanning both roots to reject a competing #1. Same SAI triple below. */
    if (rider) {
        fixed=oso_std(rider);
        if (!fixed || fixed->otObjectPersonalType || (fixed->ucMiscFlags&GAM_C_Always) ||
            !oso_health_shape(rider,fixed)) return NULL;
    }
    for (pass=0;pass<2;pass++) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType) continue;
            if (fixed || so->hFatherDyn!=roots[pass] || (st->ucMiscFlags&GAM_C_Always) ||
                !oso_health_shape(so,st)) return NULL;
            fixed=st;
        }
    }
    if (!fixed) return NULL;
    live[0]=&fixed->ucHitPoints;
    live[1]=&fixed->ucHitPointsMax;
    live[2]=&fixed->ucHitPointsMaxMax;
    for (e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
        if (e->p_vDataPointer==&fixed->ucSaveHitPoints ||
            e->p_vDataPointer==&fixed->ucSaveHitPointsMax) return NULL;
        for (i=0;i<3;i++) if (e->p_vDataPointer==live[i]) {
            if ((seen & (1u<<i)) || e->ucMemoryLevel!=1 || e->eFlags!=0x1084) return NULL;
            table[i]=&e->uData.ucCharData;
            seen|=1u<<i;
        }
    }
    return seen==7 ? fixed : NULL;
}

static MS_tdxHandleToStandardGame oso_health_registered(unsigned char *table[3])
{
    return oso_health_registered_for(table,NULL);
}

static MS_tdxHandleToStandardGame oso_health_fixed(unsigned char *table[3])
{
    MS_tdxHandleToStandardGame st=oso_health_registered(table);
    return st && oso_health_adult(st->h_SuperObject,st,NULL) ? st : NULL;
}

/* A live lease and pool slot must both name this clone of fixed #1.
 * No runners, borrowed mounts, hub cursors, or retired Always slots. */
static MS_tdxHandleToStandardGame oso_health_clone_for(unsigned i,HIE_tdstSuperObject *adult,
                                                      HIE_tdstSuperObject *rider)
{
    HIE_tdstSuperObject *so=oso_player_actor(i+1),*generator;
    MS_tdxHandleToStandardGame st=oso_std(so),source;
    unsigned long rank;
    if (!st || !oso_actor_generation(i+1) || oso_life_slot(so)!=(1u<<i) ||
        so->hFatherDyn!=gp_stDynamicWorld || st->otObjectPersonalType<C_AlwaysObjectType ||
        !(st->ucMiscFlags&GAM_C_Always) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&GAM_C_DesactivateAtAll) || !oso_health_shape(so,st)) return NULL;
    rank=(unsigned long)st->otObjectPersonalType-C_AlwaysObjectType;
    if (rank>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        so!=&g_stAlways.d_stAlwaysSuperObject[rank] || !g_stAlways.d_hAlwaysGenerator ||
        !(generator=g_stAlways.d_hAlwaysGenerator[rank]) || (adult && generator!=adult) ||
        !(source=oso_std(generator)) || source->h_SuperObject!=generator ||
        source->otObjectPersonalType || source->otObjectFamilyType || source->otObjectModelType ||
        (source->ucMiscFlags&GAM_C_Always) ||
        (generator!=rider && generator->hFatherDyn!=gp_stDynamicWorld &&
         generator->hFatherDyn!=gp_stInactiveDynamicWorld))
        return NULL;
    return st;
}

static MS_tdxHandleToStandardGame oso_health_clone_shape(unsigned i,HIE_tdstSuperObject *adult)
{
    return oso_health_clone_for(i,adult,NULL);
}

static MS_tdxHandleToStandardGame oso_health_clone(unsigned i,HIE_tdstSuperObject *adult,
                                                   const OsoHealth *refresh)
{
    MS_tdxHandleToStandardGame st=oso_health_clone_shape(i,adult);
    return st && oso_health_adult(st->h_SuperObject,st,refresh) ? st : NULL;
}

static int oso_health_unavailable(unsigned i)
{
    unsigned bit=1u<<i;
    return ((oso_life.dead | oso_new_deaths) & bit) ||
           (!(oso_active_roster() & bit) && oso_returns[i].dead);
}

static void oso_health_trace(const char *phase,unsigned seat,unsigned long owner,const OsoHealth *hp)
{
    const char *path=getenv("OSO_SAVE_SURVEY");
    FILE *out;
    if (!path || !*path || !getenv("R2_REGRESS_OUT") || !(out=fopen(path,"ab"))) return;
    fprintf(out,"OHP1 %s %s %lu %u %lu %llu %u %u %u %u\n",phase,
            g_stEngineStructure.szLevelName,oso_sim,seat,owner,
            (unsigned long long)(seat ? oso_actor_generation(seat) : 0),
            hp->h,hp->c,hp->l,hp->b);
    fclose(out);
}

static int oso_health_finish_capture(OsoHealthTransfer *out,OsoHealthTransfer *data)
{
    unsigned i;
    data->continuation=data->presence;
    if (!oso_health_transfer_valid(data)) return 0;
    *out=*data;
    oso_health_trace("EXIT",0,0,&data->fixed);
    for (i=0;i<4;i++) if (data->row[i].owner)
        oso_health_trace("EXIT",i+1,data->row[i].owner,&data->row[i].health);
    return 1;
}

static int oso_health_capture_for(OsoHealthTransfer *out,HIE_tdstSuperObject *rider)
{
    OsoHealthTransfer data={0};
    unsigned char *table[3];
    MS_tdxHandleToStandardGame fixed;
    unsigned i,active=oso_active_roster();
    int hub=oso_health_hub(),parked=hub || oso_health_bonus();
    if (!out || !(data.epoch=oso_health_context(1)) || oso_life.pending!=OSO_CONTINUE ||
        oso_new_deaths || oso_life.dead || !(fixed=oso_health_registered_for(table,rider)) ||
        !oso_health_adult(fixed->h_SuperObject,fixed,NULL)) return 0;
    data.fixed=oso_health_read(fixed);
    for (i=0;i<4;i++) {
        unsigned bit=1u<<i;
        unsigned long owner=oso_owner_id(i);
        const OsoHealthGuest *guest=&oso_health_visit.guest[i];
        OsoHealthRow *row=&data.row[i];
        if (!owner || (hub && !i)) continue;
        if (oso_health_unavailable(i)) return 0;
        if (!i) {
            if (!(active & bit)) continue;
            if (oso_player_actor(1)!=fixed->h_SuperObject) return 0;
            row->health=data.fixed;
        } else if (parked || !oso_player_actor(i+1)) {
            /* The Bonux replay pool copies the winner's updated H. A
             * parked clone is never evidence of a separate guest payout. */
            if (guest->row.owner!=owner) {
                if (!parked && (active & bit)) return 0;
                continue;
            }
            if (!parked && guest->lease && !guest->observed) return 0;
            row->health=guest->row.health;
        } else {
            MS_tdxHandleToStandardGame st=oso_health_clone_for(i,fixed->h_SuperObject,rider);
            if (!st || !oso_health_adult(st->h_SuperObject,st,NULL) ||
                (guest->row.owner==owner && guest->lease!=oso_actor_generation(i+1)))
                return 0;
            row->health=oso_health_read(st);
        }
        row->owner=(uint32_t)owner;
        data.presence|=(uint8_t)bit;
    }
    return oso_health_finish_capture(out,&data);
}

static int oso_health_capture(OsoHealthTransfer *out)
{
    return oso_health_capture_for(out,NULL);
}

/* A full checkpoint can be selected only after the opening releases the
 * party. Resolve into caller scratch: rejecting a candidate cannot arm the
 * next one. OSP3 remains strictly first-update only. */
static int oso_health_resolve(const OsoHealthTransfer *data,OsoHealthPlan *result,int checkpoint)
{
    OsoHealthPlan plan={0};
    unsigned i;
    int hub=oso_health_hub();
    if (oso_health_plan.next.epoch || oso_health_visit.epoch || (!checkpoint && oso_sim) ||
        !oso_health_transfer_valid(data) || !(plan.next.epoch=oso_health_context(0)) ||
        oso_life.pending!=OSO_CONTINUE || oso_new_deaths || oso_life.dead ||
        !(plan.target[0]=oso_health_fixed(plan.table))) return 0;
    if (checkpoint && (hub || oso_health_bonus() || !oso_active_roster())) return 0;
    plan.fixed=data->fixed;
    plan.next.world=gp_stDynamicWorld;
    plan.seated=!hub && (oso_active_roster() & 1u);
    if (plan.seated && oso_player_actor(1)!=plan.target[0]->h_SuperObject) return 0;
    for (i=1;i<4;i++) {
        unsigned bit=1u<<i;
        OsoHealthGuest *guest=&plan.next.guest[i];
        MS_tdxHandleToStandardGame clone=NULL;
        if (checkpoint && (oso_active_roster() & bit)) {
            clone=oso_health_clone(i,plan.target[0]->h_SuperObject,NULL);
            if (!clone) return 0;
        }
        if (!(data->presence & bit)) continue;
        if (!(data->continuation & bit) || data->epoch!=plan.next.epoch ||
            data->row[i].owner!=oso_owner_id(i) || oso_health_unavailable(i)) {
            plan.unmatched|=bit;
            continue;
        }
        guest->row=data->row[i];
        if (hub || !oso_player_actor(i+1)) continue;
        plan.target[i]=clone ? clone : oso_health_clone(i,plan.target[0]->h_SuperObject,NULL);
        if (!plan.target[i]) return 0;
        guest->lease=oso_actor_generation(i+1);
        guest->bound=oso_sim;
    }
    *result=plan;
    return 1;
}

static int oso_health_prepare(const OsoHealthTransfer *data)
{
    return oso_health_resolve(data,&oso_health_plan,0);
}

static void oso_health_write(MS_tdxHandleToStandardGame st,const OsoHealth *hp,int slot)
{
    st->ucHitPoints=hp->h;
    st->ucHitPointsMax=hp->c;
    st->ucHitPointsMaxMax=hp->l;
    st->ucSaveHitPoints=hp->b;
    if (slot>=0) {
        oso_returns[slot].hp=hp->h;
        oso_returns[slot].returning=0;
    }
}

/* Called immediately after the validated World writes, with no simulation,
 * allocation, callbacks or failure points between prepare and commit. */
static void oso_health_commit(void)
{
    OsoHealthPlan *plan=&oso_health_plan;
    unsigned i;
    if (!plan->next.epoch) return;
    oso_health_write(plan->target[0],&plan->fixed,plan->seated ? 0 : -1);
    *plan->table[0]=plan->fixed.h;
    *plan->table[1]=plan->fixed.c;
    *plan->table[2]=plan->fixed.l;
    for (i=1;i<4;i++) if (plan->target[i])
        oso_health_write(plan->target[i],&plan->next.guest[i].row.health,(int)i);
    oso_health_visit=plan->next;
    oso_health_trace("ENTRY",0,0,&plan->fixed);
    for (i=1;i<4;i++) {
        const OsoHealthRow *row=&plan->next.guest[i].row;
        if (row->owner || (plan->unmatched & (1u<<i)))
            oso_health_trace(!row->owner ? "UNMATCHED" : plan->target[i] ? "ENTRY" : "HELD",
                             i+1,oso_owner_id(i),&row->health);
    }
    memset(plan,0,sizeof *plan);
}

/* After every roster/life sync, before AI. Never retry an entry on an
 * already-running actor. A refresh is eligible only after observing the
 * previous actor post-step; disconnect keeps the row only while held. */
static int oso_health_pending(void)
{
    OsoHealthVisit next=oso_health_visit;
    MS_tdxHandleToStandardGame target[4]={NULL},fixed=NULL;
    unsigned char *table[3];
    unsigned i,fresh;
    if (!next.epoch) return 1;
    if (!oso_health_context(0)) return 0;
    fresh=oso_fresh_clones();
    for (i=1;i<4;i++) {
        OsoHealthGuest *guest=&next.guest[i];
        uint64_t lease=oso_actor_generation(i+1);
        if (!guest->row.owner) continue;
        if (guest->row.owner!=oso_owner_id(i) || oso_health_unavailable(i)) {
            memset(guest,0,sizeof *guest);
            continue;
        }
        if (oso_health_hub() || !lease) continue;
        if (!(fresh & (1u<<i)) || (guest->lease && guest->bound==oso_sim)) {
            if (guest->lease!=lease) return 0;
            /* About to run another step. A missed post-step observation
             * must never authorize reuse of an earlier, higher sample. */
            guest->observed=0;
            continue;
        }
        if (guest->lease && !guest->observed && !oso_health_bonus()) return 0;
        if (!fixed) fixed=oso_health_fixed(table);
        if (!fixed || !(target[i]=oso_health_clone(i,fixed->h_SuperObject,
                                                   guest->observed ? &guest->row.health : NULL)))
            return 0;
        guest->lease=lease;
        guest->bound=oso_sim;
        guest->observed=0;
    }
    for (i=1;i<4;i++) if (target[i])
        oso_health_write(target[i],&next.guest[i].row.health,(int)i);
    oso_health_visit=next;
    for (i=1;i<4;i++) if (target[i])
        oso_health_trace("BIND",i+1,next.guest[i].row.owner,&next.guest[i].row.health);
    return 1;
}

#ifdef OSO_DEATH_HEALTH
static HIE_tdstSuperObject *oso_chair_health_rider(void);
#endif

/* After life and checkpoint processing. Cache only the latest verified
 * native sample, including the actual guest restart byte. No actor writes. */
static void oso_health_observe(void)
{
    unsigned i;
    HIE_tdstSuperObject *rider=NULL;
    if (!oso_health_visit.epoch || oso_health_hub() || oso_health_bonus() ||
        !oso_health_context(0)) return;
#ifdef OSO_DEATH_HEALTH
    /* Seat_11: the generator is temporarily below #51. Losing the bound
     * row here would leave the landing clone with the rider's restart HP. */
    rider=oso_chair_health_rider();
#endif
    for (i=1;i<4;i++) {
        OsoHealthGuest *guest=&oso_health_visit.guest[i];
        MS_tdxHandleToStandardGame st;
        if (!guest->row.owner) continue;
        if (guest->row.owner!=oso_owner_id(i) || oso_health_unavailable(i)) {
            memset(guest,0,sizeof *guest);
            continue;
        }
        if (!guest->lease || !oso_player_actor(i+1)) continue;
        st=oso_health_clone_for(i,rider,rider);
        if (!st || !oso_health_adult(st->h_SuperObject,st,NULL) ||
            guest->lease!=oso_actor_generation(i+1)) {
            memset(guest,0,sizeof *guest);
            continue;
        }
        guest->row.health=oso_health_read(st);
        guest->observed=1;
    }
}
#endif
