/* Generated Alw_Lums_Model. Only the first World key of a verified drop
 * identifies a contact within a level. The generator is evidence, not an
 * item; a single generator can produce several independent contacts. */
#ifndef OSO_CAGE_LUMS_H
#define OSO_CAGE_LUMS_H
#include "oso_credit_ledger.h"

typedef struct {
    const char *level;
    unsigned id, family, model, reset, rescue, child_model, first, count;
} OsoCageLumProfile;

/* Checked against the R20 retail manifest by world.cage_lum_profiles. */
static const OsoCageLumProfile oso_cage_lum_profiles[]={
    {"Bast_20",28,17,26,2,845,12,13,5},
    {"Bast_20",84,17,26,2,846,12,18,5},
    {"Cask_10",33,17,23,2,888,12,430,3},
    {"Chase_10",38,22,30,2,854,15,122,2},
    {"Chase_10",55,22,30,2,855,15,118,2},
    {"Chase_10",63,22,30,2,857,15,132,3},
    {"Chase_10",88,22,30,2,858,15,112,2},
    {"Chase_22",53,14,28,3,859,14,136,1},
    {"Earth_10",28,17,21,2,901,12,556,5},
    {"Earth_20",61,19,30,3,902,13,575,3},
    {"Earth_20",62,19,30,3,903,13,578,3},
    {"Earth_30",55,22,29,2,905,15,596,3},
    {"Earth_30",56,22,29,2,904,15,593,3},
    {"GLob_20",37,26,33,2,874,12,297,2},
    {"GLob_20",55,26,33,2,873,12,299,2},
    {"GLob_30",17,12,16,2,871,10,267,2},
    {"GLob_30",40,12,16,2,872,10,269,2},
    {"Helic_10",46,20,28,3,907,10,610,3},
    {"Helic_10",54,20,28,3,908,10,607,3},
    {"Helic_20",41,20,23,3,909,12,613,5},
    {"Helic_20",42,20,23,3,910,12,618,5},
    {"Ile_10",45,24,30,2,919,11,721,5},
    {"Learn_30",24,17,22,2,843,10,12,1},
    {"Learn_30",52,17,22,2,842,10,1,5},
    {"Learn_31",53,25,34,2,844,10,9,2},
    {"Learn_40",57,15,34,2,917,11,701,3},
    {"Learn_40",58,15,34,2,918,11,704,3},
    {"Learn_60",19,14,18,2,847,13,48,3},
    {"Morb_00",53,25,32,2,911,10,697,4},
    {"Morb_10",78,26,38,2,913,16,671,10},
    {"Morb_10",106,26,38,2,912,16,681,10},
    {"Morb_10",161,26,38,2,915,16,661,10},
    {"Nave_10",138,24,30,3,892,14,454,2},
    {"Nave_10",139,24,30,3,893,14,456,2},
    {"Nave_10",140,24,30,3,894,14,458,2},
    {"Nave_15",48,19,25,3,895,15,473,2},
    {"Nave_15",100,19,25,3,896,15,470,3},
    {"Plum_00",43,24,31,2,883,15,359,5},
    {"Plum_00",54,24,31,2,885,15,364,5},
    {"Plum_00",78,24,31,2,884,15,369,5},
    {"Plum_10",51,25,30,3,886,10,375,5},
    {"Plum_20",36,24,29,2,881,15,394,3},
    {"Plum_20",38,24,29,2,880,15,392,2},
    {"Plum_20",56,24,29,2,879,15,391,1},
    {"Plum_20",60,24,29,2,882,15,397,4},
    {"Rodeo_10",17,11,16,3,865,11,201,5},
    {"Rodeo_10",31,11,16,2,864,11,206,5},
    {"Rodeo_10",44,11,16,2,863,11,211,5},
    {"Rodeo_40",22,15,20,2,867,12,236,3},
    {"Rodeo_40",32,15,20,2,868,12,219,3},
    {"Rodeo_40",66,15,20,2,866,12,216,3},
    {"Rodeo_60",37,15,20,3,870,12,241,2},
    {"Rodeo_60",39,15,20,3,869,12,239,2},
    {"Seat_11",34,19,30,2,898,13,514,3},
    {"Seat_11",43,19,30,2,899,13,511,3},
    {"Ski_10",34,18,22,2,849,11,81,5},
    {"Ski_10",35,18,22,2,850,11,86,5},
    {"Ski_10",36,18,22,2,851,11,91,5},
    {"Water_10",37,23,32,3,861,10,151,3},
    {"Water_10",74,23,32,3,862,10,156,3},
    {"Whale_00",39,19,28,2,875,13,315,5},
    {"Whale_05",42,25,34,2,876,14,328,10},
    {"Whale_10",64,14,18,2,877,13,310,5},
};
#define OSO_CAGE_LUM_PROFILES (sizeof oso_cage_lum_profiles / sizeof *oso_cage_lum_profiles)

static inline int oso_cage_lum_level(const char *a,const char *b)
{
    if (!a || !b) return 0;
    while (*a && *b) {
        int x=*a++, y=*b++;
        if (x>='A' && x<='Z') x+='a'-'A';
        if (y>='A' && y<='Z') y+='a'-'A';
        if (x!=y) return 0;
    }
    return !*a && !*b;
}

static inline const OsoCageLumProfile *oso_cage_lum_source(const char *level,unsigned key)
{
    unsigned i;
    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++) {
        const OsoCageLumProfile *p=oso_cage_lum_profiles+i;
        if (key>=p->first && key-p->first<p->count &&
            (p->count<5 || (key-p->first)%5==0) &&
            oso_cage_lum_level(p->level,level)) return p;
    }
    return NULL;
}

static inline unsigned oso_cage_lum_weight(const char *level,unsigned key)
{
    const OsoCageLumProfile *p=oso_cage_lum_source(level,key);
    return p ? (p->count>=5 ? 5u : 1u) : 0;
}

typedef struct { unsigned key, weight; } OsoCageLumAward;
#define OSO_CAGE_LUM_MAX 128
static OsoCageLumAward oso_cage_lum_list[OSO_CAGE_LUM_MAX];
static unsigned oso_cage_lum_n;

static inline unsigned oso_cage_lum_count(void) { return oso_cage_lum_n; }
static inline const OsoCageLumAward *oso_cage_lum_awards(void) { return oso_cage_lum_list; }
static inline void oso_cage_lum_reset(void) { oso_cage_lum_n=0; }

static inline int oso_cage_lum_validate(const char *level,const OsoCageLumAward *a,unsigned count)
{
    unsigned i;
    if (!level || !*level || count>OSO_CAGE_LUM_MAX || (count && !a)) return 0;
    for (i=0;i<count;i++)
        if (!a[i].weight || a[i].weight!=oso_cage_lum_weight(level,a[i].key) ||
            (i && a[i-1].key>=a[i].key)) return 0;
    return 1;
}

static inline int oso_cage_lum_restore(const char *level,const OsoCageLumAward *a,unsigned count)
{
    if (!oso_cage_lum_validate(level,a,count)) return 0;
    if (count) memmove(oso_cage_lum_list,a,count*sizeof *a);
    oso_cage_lum_n=count;
    return 1;
}

typedef struct {
    uint32_t cells[45];
    unsigned remaining, ordinal;
} OsoCageLumWorld;

/* R20: all generating stages have 50 consecutive keys starting at 50n+1.
 * Check even the first baseline against native ownership on this visit. */
static inline int oso_cage_lum_delta(const OsoCageLumProfile *p,unsigned key,unsigned weight,
                                     const OsoCageLumWorld *old,const OsoCageLumWorld *now,
                                     int yellow,unsigned base)
{
    unsigned i, stage, remaining=50;
    uint32_t expected[45];
    if (!p || p!=oso_cage_lum_source(p->level,key) || weight!=(p->count>=5 ? 5u : 1u) ||
        !oso_owned_key(old->cells,p->rescue,1) || old->remaining<weight ||
        now->remaining!=old->remaining-weight || old->ordinal>255 ||
        now->ordinal!=((old->ordinal+weight)&255u) || yellow < -1 || yellow>50 ||
        (yellow<0 ? base!=0 : base>50 || base!=old->remaining+(unsigned)yellow)) return 0;
    stage=(key-1)/50*50;
    for (i=stage+1;i<=stage+50;i++) if (oso_owned_key(old->cells,i,1)) --remaining;
    if (remaining!=old->remaining) return 0;
    memcpy(expected,old->cells,sizeof expected);
    for (i=key;i<key+weight;i++) {
        if (oso_owned_key(expected,i,1)) return 0;
        expected[(i-1)/32]|=oso_lum_mask(i,1);
    }
    return !memcmp(expected,now->cells,sizeof expected);
}
#endif

#if defined(OSO_CAGE_LUM_NATIVE) && !defined(OSO_CAGE_LUM_NATIVE_H)
#define OSO_CAGE_LUM_NATIVE_H
/* Included from oso_pickups.h after the owner scope declarations. These
 * bindings live only until the native allocator invalidates the slot.
 * The QA trace's serial is optional; this one runs even without a log. */
#define OSO_CAGE_LUM_SLOTS 1024
static int oso_learn_rule(HIE_tdstSuperObject *so);
typedef struct {
    uint64_t serial;
    HIE_tdstSuperObject *generator, *child;
    const OsoCageLumProfile *profile;
    unsigned key;
} OsoCageLumSlot;
static OsoCageLumSlot oso_cage_lum_slots[OSO_CAGE_LUM_SLOTS];
static uint64_t oso_cage_lum_serial;

typedef struct {
    OsoCageLumSlot slot;
    unsigned long rank, tick;
    unsigned seat;
    uint64_t lease;
    HIE_tdstSuperObject *owner, *world;
    OsoCageLumWorld before, grant;
    int retired;
} OsoCageLumContact;
static OsoCageLumContact *oso_cage_lum_watch;

static void oso_cage_lum_teardown(void)
{
    oso_cage_lum_watch=NULL;
    memset(oso_cage_lum_slots,0,sizeof oso_cage_lum_slots);
}

static int oso_cage_lum_pool(unsigned long rank)
{
    return rank<OSO_CAGE_LUM_SLOTS && rank<g_stAlways.ulMaxNumberOfAlways &&
           g_stAlways.d_stAlwaysSuperObject && g_stAlways.d_hAlwaysGenerator;
}

/* Enforce the on-disk scalar types, offsets and full save flags. A zero
 * grant, subtype or Boolean must not pass through a missing-field default. */
static AI_tdstDsgMem *oso_cage_lum_mem(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstDsgMem *m;
    AI_tdstDsgVar *model;
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(m=obj->h_Brain->p_stMind->p_stDsgMem) || !m->p_cDsgMemBuffer ||
        !m->p_p_stDsgVar || !(model=*m->p_p_stDsgVar) ||
        !model->p_stDsgVarInfo || model->ulSize>65536) return NULL;
    return m;
}

static int oso_cage_lum_field(AI_tdstDsgMem *m,unsigned i,unsigned offset,
                              unsigned type,unsigned save,unsigned width)
{
    AI_tdstDsgVar *model=*m->p_p_stDsgVar;
    AI_tdstDsgVarInfo *v;
    if (i>=model->ucNbDsgVar || offset+width>model->ulSize) return 0;
    v=model->p_stDsgVarInfo+i;
    return v->ulOffsetInDsgMem==offset && (unsigned)v->eDsgVarTypeId==type &&
           v->eSaveType==save;
}

static unsigned oso_cage_lum_integer(AI_tdstDsgMem *m,unsigned offset)
{
    uint32_t v;
    memcpy(&v,m->p_cDsgMemBuffer+offset,sizeof v);
    return v;
}

static int oso_cage_lum_parent(HIE_tdstSuperObject *gen,const OsoCageLumProfile *p,
                               AI_tdstDsgMem *m)
{
    MS_tdxHandleToStandardGame s=oso_std(gen);
    char family[16],model[16];
    if (!s || !m || !p || !oso_cage_lum_level(g_stEngineStructure.szLevelName,p->level) ||
        !oso_fixed_world_id(s->otObjectPersonalType,C_AlwaysObjectType,s->ucMiscFlags&GAM_C_Always) ||
        (unsigned)s->otObjectPersonalType+1!=p->id || (unsigned)s->otObjectFamilyType!=p->family ||
        (unsigned)s->otObjectModelType!=p->model || (unsigned)s->eInitFlagWhenDeadOrTaken!=p->reset)
        return 0;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    return !strcmp(family,"Cage") && !strcmp(model,"ARG_CageLums") &&
           oso_cage_lum_field(m,0,0,eDsgVarType_Integer,0,4) &&
           oso_cage_lum_field(m,5,16,eDsgVarType_Integer,0,4) &&
           oso_cage_lum_integer(m,0)==p->rescue && oso_cage_lum_integer(m,16)==p->first;
}

static int oso_cage_lum_child(HIE_tdstSuperObject *so,unsigned long rank,
                              const OsoCageLumProfile *p)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    char family[16],model[16];
    if (!s || s->otObjectPersonalType!=(long)(C_AlwaysObjectType+rank) ||
        (s->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=
            (GAM_C_Always|GAM_C_Active) || s->eInitFlagWhenDeadOrTaken!=0 ||
        s->otObjectFamilyType!=9 || (unsigned)s->otObjectModelType!=p->child_model) return 0;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    return !strcmp(family,"Lums") && !strcmp(model,"Alw_Lums_Model");
}

/* GenerateObject has allocated the child but I3 (or the I1 replay) has NOT assigned its
 * fields yet. Bind the typed parent cursor now. Fives decrement d4 by
 * five on each iteration; singles keep d4 constant and advance only d8. */
static void oso_cage_lum_created(unsigned long rank)
{
    HIE_tdstSuperObject *gen,*so;
    MS_tdxHandleToStandardGame s;
    AI_tdstDsgMem *m;
    unsigned key,count;
    int rule;
    const OsoCageLumProfile *p;
    if (rank>=OSO_CAGE_LUM_SLOTS) return;
    oso_cage_lum_slots[rank]=(OsoCageLumSlot){0};
    if (oso_cage_lum_watch && oso_cage_lum_watch->rank==rank) oso_cage_lum_watch=NULL;
    if (oso_seat() || !oso_cage_lum_pool(rank) || oso_cage_lum_serial==UINT64_MAX) return;
    so=&g_stAlways.d_stAlwaysSuperObject[rank];
    gen=g_stAlways.d_hAlwaysGenerator[rank];
    if (!(s=oso_std(so)) || s->otObjectFamilyType!=9 || !oso_std(gen) ||
        !gp_stDynamicWorld || gen->hFatherDyn!=gp_stDynamicWorld ||
        ((rule=oso_learn_rule(gen))!=3 && rule!=1) ||
        !(m=oso_cage_lum_mem(gen)) || !oso_cage_lum_field(m,4,12,eDsgVarType_Integer,0,4) ||
        !oso_cage_lum_field(m,8,28,eDsgVarType_Integer,0,4)) return;
    key=oso_cage_lum_integer(m,28);
    count=oso_cage_lum_integer(m,12);
    p=oso_cage_lum_source(g_stEngineStructure.szLevelName,key);
    if (!oso_cage_lum_parent(gen,p,m) || !oso_cage_lum_child(so,rank,p) ||
        count!=(p->count>=5 ? p->first+p->count-key : p->count)) return;
    if (!oso_rescue_drop_origin(oso_cage_profile(g_stEngineStructure.szLevelName,p->id),
                                p->family,p->model,p->reset,p->rescue,rule,
                                oso_world_cell_value)) return;
    oso_cage_lum_slots[rank]=(OsoCageLumSlot){++oso_cage_lum_serial,gen,so,p,key};
}

static int oso_cage_lum_scope(const OsoCageLumContact *c)
{
    MS_tdxHandleToStandardGame s;
    unsigned seat=c->seat, i;
    if (oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !oso_cage_lum_level(g_stEngineStructure.szLevelName,c->slot.profile->level) ||
        !c->tick || c->tick!=(unsigned long)GAM_g_ulEngineTrameNumber ||
        oso_running_pickup!=c->slot.child || oso_reaction_kind!=1 ||
        !c->owner || oso_pickup_owner!=c->owner || c->owner!=oso_player_actor(seat) ||
        !c->lease || oso_actor_generation(seat)!=c->lease ||
        !(oso_active_roster() & ~(unsigned)oso_dead_mask() & (1u<<(seat-1))) ||
        !(s=oso_std(c->owner)) || !s->ucHitPoints ||
        (s->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        oso_shell_staged(c->owner) || oso_ski_staged(c->owner) ||
        oso_mine_staged(c->owner) || oso_razor_recovery_staged(c->owner)) return 0;
    for (i=1;i<=4;i++) if (i!=seat && oso_player_actor(i)==c->owner) return 0;
    return 1;
}

static int oso_cage_lum_typed(const OsoCageLumContact *c,int taking)
{
    const OsoCageLumSlot *slot=&c->slot;
    unsigned bundle=slot->profile->count>=5;
    AI_tdstDsgMem *m;
    const unsigned char *b;
    if (!oso_cage_lum_pool(c->rank) || !slot->serial ||
        oso_cage_lum_slots[c->rank].serial!=slot->serial ||
        slot->child!=&g_stAlways.d_stAlwaysSuperObject[c->rank] ||
        slot->generator!=g_stAlways.d_hAlwaysGenerator[c->rank] ||
        !oso_cage_lum_child(slot->child,c->rank,slot->profile) ||
        !oso_cage_lum_parent(slot->generator,slot->profile,oso_cage_lum_mem(slot->generator)) ||
        !(m=oso_cage_lum_mem(slot->child)) ||
        !oso_cage_lum_field(m,0,50,eDsgVarType_0To255,0,1) ||
        !oso_cage_lum_field(m,3,8,eDsgVarType_Integer,0,4) ||
        !oso_cage_lum_field(m,4,49,eDsgVarType_Boolean,0,1) ||
        !oso_cage_lum_field(m,7,48,eDsgVarType_0To255,0,1)) return 0;
    b=(const unsigned char *)m->p_cDsgMemBuffer;
    return b[50]==1 && oso_cage_lum_integer(m,8)==slot->key && b[49]==bundle &&
           b[48]==(taking && bundle ? 5 : 0);
}

/* A single oso_world_cell_value call validates the registration of all
 * 45 words and W45. Copy that exact array, not 45 separate SAI walks. */
static int oso_cage_lum_snapshot(HIE_tdstSuperObject *world,OsoCageLumWorld *out)
{
    MS_tdxHandleToStandardGame s=oso_std(world);
    AI_tdstDsgMem *m;
    const unsigned char *b;
    unsigned first;
    if (!s || world!=oso_credit_world() || s->otObjectPersonalType!=2 ||
        (s->ucMiscFlags&GAM_C_Always) || !(m=oso_cage_lum_mem(world)) ||
        !oso_cage_lum_field(m,42,144,eDsgVarType_IntegerArray,128,8+sizeof out->cells) ||
        !oso_cage_lum_field(m,43,756,eDsgVarType__128To127,0,1) ||
        !oso_cage_lum_field(m,45,754,eDsgVarType_0To255,128,1) ||
        !oso_world_cell_value(0,&first)) return 0;
    b=(const unsigned char *)m->p_cDsgMemBuffer;
    memcpy(out->cells,b+144+8,sizeof out->cells);
    out->remaining=b[756];
    out->ordinal=b[754];
    return out->cells[0]==first && out->remaining<=50;
}

/* This is the last safe read: fn_vKillAlwaysByPersonalType invalidates
 * family/model and the generator link before the reaction returns. */
static void oso_cage_lum_retired(unsigned long rank)
{
    OsoCageLumContact *c=oso_cage_lum_watch;
    if (rank>=OSO_CAGE_LUM_SLOTS) return;
    if (c && c->rank==rank) {
        if (c->retired || !oso_pickup_reads || !oso_cage_lum_scope(c) ||
            !oso_cage_lum_typed(c,1) || oso_learn_rule(c->slot.child)!=2 ||
            !oso_cage_lum_snapshot(c->world,&c->grant)) oso_cage_lum_watch=NULL;
        else c->retired=1;
    }
    oso_cage_lum_slots[rank]=(OsoCageLumSlot){0};
}

static void oso_cage_lum_commit(const OsoCageLumContact *c)
{
    const OsoCageLumProfile *p=c->slot.profile;
    unsigned key=c->slot.key, weight=p->count>=5 ? 5 : 1, i;
    OsoCageLumWorld after;
    if (!c->retired || !oso_pickup_reads || !oso_cage_lum_scope(c) ||
        !oso_cage_lum_pool(c->rank) || g_stAlways.d_hAlwaysGenerator[c->rank] ||
        !oso_cage_lum_snapshot(c->world,&after) || after.remaining!=c->grant.remaining ||
        after.ordinal!=c->grant.ordinal || memcmp(after.cells,c->grant.cells,sizeof after.cells) ||
        !oso_cage_lum_delta(p,key,weight,&c->before,&after,oso_credit.yellow,oso_yellow_total()) ||
        oso_cage_lum_n>=OSO_CAGE_LUM_MAX || oso_credit.lums+oso_credit.cages>=65536) return;
    for (i=0;i<oso_cage_lum_n && oso_cage_lum_list[i].key<key;i++) {}
    if (i<oso_cage_lum_n && oso_cage_lum_list[i].key==key) return;
    memmove(oso_cage_lum_list+i+1,oso_cage_lum_list+i,
            (oso_cage_lum_n-i)*sizeof *oso_cage_lum_list);
    oso_cage_lum_list[i]=(OsoCageLumAward){key,weight};
    ++oso_cage_lum_n;
    ++oso_credit.lums;
    if (!oso_yellow_total()) oso_set_yellow_total(c->before.remaining);
    oso_credit.yellow=(int)(oso_yellow_total()-after.remaining);
    {
        const char *path=getenv("OSO_CREDIT_LOG");
        FILE *log=path && *path ? fopen(path,"ab") : NULL;
        if (log) {
            fprintf(log,"GLUM %s %lu %u %llu %llu %u %u %u %u %u %u %u %u %u %d\n",
                    g_stEngineStructure.szLevelName,c->tick,c->seat,
                    (unsigned long long)c->lease,(unsigned long long)c->slot.serial,
                    p->id,p->rescue,key,weight,c->before.remaining,after.remaining,
                    c->before.ordinal,after.ordinal,oso_credit.lums,oso_credit.yellow);
            fclose(log);
        }
    }
}

static void oso_cage_lum_react(HIE_tdstSuperObject *so,int seat)
{
    OsoCageLumContact c={0};
    MS_tdxHandleToStandardGame s=oso_std(so);
    if (oso_cage_lum_watch) {
        /* Never attribute a nested reaction to its caller. */
        oso_cage_lum_watch=NULL;
    } else if (s && s->otObjectPersonalType>=C_AlwaysObjectType &&
               seat>=1 && seat<=4 && !oso_pickup_reads) {
        c.rank=(unsigned long)s->otObjectPersonalType-C_AlwaysObjectType;
        if (oso_cage_lum_pool(c.rank) && oso_cage_lum_slots[c.rank].child==so) {
            c.slot=oso_cage_lum_slots[c.rank];
            c.tick=(unsigned long)GAM_g_ulEngineTrameNumber;
            c.seat=(unsigned)seat;
            c.owner=oso_pickup_owner;
            c.lease=oso_actor_generation(seat);
            if (oso_cage_lum_scope(&c) && oso_cage_lum_typed(&c,0) &&
                (c.world=oso_credit_world()) && oso_cage_lum_snapshot(c.world,&c.before)) {
                oso_credit_sync_level();
                oso_cage_lum_watch=&c;
            }
        }
    }
    fn_vMakeCharacterReact(so);
    if (oso_cage_lum_watch==&c) {
        oso_cage_lum_watch=NULL;
        oso_cage_lum_commit(&c);
    }
}
#endif
