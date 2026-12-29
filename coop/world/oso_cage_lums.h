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
#if defined(RAYMAN2_REGRESS) && defined(_DLL_COMPILATION_MODE) && \
    !defined(OSO_CONTACT_GUEST) && !defined(OSO_SCENE_AUDIO_GUEST)
#define OSO_CAGE_DROP_HOST
/* All keys of the largest reviewed level (Plum_20) fit one frame. */
#define OSO_CAGE_DROP_MAX 10
typedef struct {
    uint64_t epoch;
    unsigned long engine_tick;
    unsigned key, weight;
    float xyz[3];
} OsoCageLumDrop;
unsigned oso_cage_lum_drop_snapshot(const char *,unsigned long,OsoCageLumDrop *,unsigned);

static uint64_t oso_cage_drop_epoch=1;
static struct {
    char level[16];
    unsigned count;
    OsoCageLumDrop rows[OSO_CAGE_DROP_MAX];
} oso_cage_drops;

static inline void oso_cage_drop_clear(void)
{
    memset(&oso_cage_drops,0,sizeof oso_cage_drops);
    if (oso_cage_drop_epoch) ++oso_cage_drop_epoch; /* Wrap disables capture. */
}
#endif

#if defined(RAYMAN2_REGRESS) && defined(_DLL_COMPILATION_MODE) && \
    !defined(OSO_CONTACT_GUEST) && !defined(OSO_SCENE_AUDIO_GUEST)
#define OSO_CAGE_PENDING_HOST
#define oso_pending_epoch oso_cage_drop_epoch
#endif
static inline void oso_cage_lum_reset(void)
{
#ifdef OSO_CAGE_DROP_HOST
    oso_cage_drop_clear();
#endif
    oso_cage_lum_n=0;
}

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
#ifdef OSO_CAGE_DROP_HOST
    oso_cage_drop_clear();
#endif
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
#ifdef OSO_CAGE_DROP_HOST
    void *drop_matrix;
#endif
#ifdef OSO_CAGE_PENDING_HOST
    uint64_t pending_epoch;
#endif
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
#ifdef OSO_CAGE_DROP_HOST
    uint64_t drop_epoch;
    float drop_xyz[3];
    int drop_valid;
#endif
} OsoCageLumContact;
static OsoCageLumContact *oso_cage_lum_watch;

static void oso_cage_lum_teardown(void)
{
    oso_cage_lum_watch=NULL;
#ifdef OSO_CAGE_DROP_HOST
    oso_cage_drop_clear();
#endif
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
#ifdef OSO_CAGE_DROP_HOST
    oso_cage_lum_slots[rank].drop_matrix=so->hGlobalMatrix;
#endif
#ifdef OSO_CAGE_PENDING_HOST
    oso_cage_lum_slots[rank].pending_epoch=oso_pending_epoch;
#endif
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

#ifdef OSO_CAGE_DROP_HOST
/* A native slot owns its global matrix from allocation to retirement.
 * Check the whole range before using the same getter as AI/Fields.c.
 * The engine thread owns the pool and its mappings throughout this call. */
static int oso_cage_drop_readable(const POS_tdstCompletePosition *m)
{
    MEMORY_BASIC_INFORMATION info;
    DWORD error;
    SIZE_T size;
    uintptr_t address=(uintptr_t)m;
    if (!m || (address&3u) || address>UINTPTR_MAX-(sizeof *m-1)) return 0;
    error=GetLastError();
    size=VirtualQuery(m,&info,sizeof info);
    SetLastError(error);
    return size==sizeof info && info.State==MEM_COMMIT &&
           (info.Protect==PAGE_READWRITE || info.Protect==PAGE_READONLY ||
            info.Protect==PAGE_WRITECOPY) &&
           info.RegionSize>=sizeof *m && address>=(uintptr_t)info.BaseAddress &&
           address-(uintptr_t)info.BaseAddress<=info.RegionSize-sizeof *m;
}

/* Called only inside the existing authenticated typed I2 branch. Failure
 * loses optional evidence, never the retirement or its credit. */
static int oso_cage_drop_copy(OsoCageLumContact *c)
{
    const OsoCageLumSlot *live=oso_cage_lum_slots+c->rank;
    POS_tdstCompletePosition *m=c->slot.drop_matrix;
    MS_tdxHandleToStandardGame s;
    const MTH3D_tdstVector *v;
    uint32_t bits[3];
    unsigned i;
    if (!c->drop_epoch || c->drop_epoch!=oso_cage_drop_epoch ||
        live->child!=c->slot.child || live->generator!=c->slot.generator ||
        live->profile!=c->slot.profile || live->key!=c->slot.key ||
        !(s=oso_std(live->child)) || fn_h_StandardGameGetSuperObject(s)!=live->child ||
        live->drop_matrix!=m || c->slot.child->hGlobalMatrix!=m ||
        m==c->slot.child->hLocalMatrix || m==c->slot.generator->hGlobalMatrix ||
        m==c->owner->hGlobalMatrix || m==c->world->hGlobalMatrix ||
        !oso_cage_drop_readable(m) ||
        m->ulType<POS_C_ulIdentityMatrixFlag || m->ulType>POS_C_ulCompleteMatrixFlag)
        return 0;
    v=POS_fn_vGetTranslationVectorReadOnly(m);
    if (!v || sizeof *v!=sizeof bits) return 0;
    memcpy(bits,v,sizeof bits);
    for (i=0;i<3;i++) if ((bits[i]&0x7f800000u)==0x7f800000u) return 0;
    memcpy(c->drop_xyz,bits,sizeof bits);
    return 1;
}

/* No child or matrix accesses here: the allocator has already retired it. */
static void oso_cage_drop_record(const OsoCageLumContact *c,unsigned weight)
{
    const char *level=c->slot.profile->level;
    OsoCageLumDrop *row;
    if (!c->drop_valid || c->drop_epoch!=oso_cage_drop_epoch ||
        strlen(level)>=sizeof oso_cage_drops.level) return;
    if (!oso_cage_drops.count || oso_cage_drops.rows[0].engine_tick!=c->tick ||
        !oso_cage_lum_level(level,oso_cage_drops.level)) {
        oso_cage_drops.count=0;
        memcpy(oso_cage_drops.level,level,strlen(level)+1);
    }
    if (oso_cage_drops.count>=OSO_CAGE_DROP_MAX) return;
    row=oso_cage_drops.rows+oso_cage_drops.count;
    row->epoch=c->drop_epoch;
    row->engine_tick=c->tick;
    row->key=c->slot.key;
    row->weight=weight;
    memcpy(row->xyz,c->drop_xyz,sizeof row->xyz);
    ++oso_cage_drops.count;
}

/* Engine thread only. Non-consuming, all rows or none. This is the native
 * frame clock, independent of the external WORLD publication sequence. */
unsigned oso_cage_lum_drop_snapshot(const char *level,unsigned long engine_tick,
                                    OsoCageLumDrop *out,unsigned capacity)
{
    unsigned n=oso_cage_drops.count;
    if (!out || !n || n>capacity || n>OSO_CAGE_DROP_MAX || oso_seat() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !engine_tick || engine_tick!=(unsigned long)GAM_g_ulEngineTrameNumber ||
        engine_tick!=oso_cage_drops.rows[0].engine_tick ||
        !oso_cage_lum_level(level,oso_cage_drops.level) ||
        !oso_cage_lum_level(g_stEngineStructure.szLevelName,oso_cage_drops.level)) return 0;
    memcpy(out,oso_cage_drops.rows,n*sizeof *out);
    return n;
}

#endif
#ifdef OSO_CAGE_DROP_HOST
/* The same system-wide QPC epoch as net.server.audit_ns. */
static uint64_t oso_drop_ns(void)
{
    LARGE_INTEGER hz,now;
    if (!QueryPerformanceFrequency(&hz) || !QueryPerformanceCounter(&now) ||
        hz.QuadPart<=0 || now.QuadPart<=0) return 0;
    return now.QuadPart/hz.QuadPart*1000000000ull +
           now.QuadPart%hz.QuadPart*1000000000ull/hz.QuadPart;
}

/* Only from the host's completed STATE, immediately before its full WORLD.
 * The native frame validates P556; the other clock labels this publication. */
static void oso_drop_publish(FILE *out,unsigned long tick)
{
    static uint64_t sent_epoch;
    static unsigned long sent_frame;
    const unsigned long frame=(unsigned long)GAM_g_ulEngineTrameNumber;
    const char *level=g_stEngineStructure.szLevelName;
    const char *base;
    uint64_t stamp;
    OsoCageLumDrop rows[OSO_CAGE_DROP_MAX];
    unsigned n,i,j;
    unsigned long first=1;
    char line[401];
    int used;
    if (!out || !tick || !frame ||
        !(n=oso_cage_lum_drop_snapshot(level,frame,rows,OSO_CAGE_DROP_MAX))) return;
    if (!rows[0].epoch || (rows[0].epoch==sent_epoch && frame<=sent_frame)) return;
    sent_epoch=rows[0].epoch;
    sent_frame=frame;
    if (!getenv("OSO_PLAYERS")) return;
    base=getenv("OSO_TICK_BASE");
    if (base) {
        uint64_t value=0;
        if (!*base || strlen(base)>10 || (*base=='0' && base[1])) return;
        while (*base) {
            if (*base<'0' || *base>'9') return;
            value=value*10u+(unsigned)(*base++-'0');
        }
        if (value>=tick) return;
        first+=(unsigned long)value;
    }
    stamp=oso_drop_ns();
    if (!stamp) return;
    used=snprintf(line,sizeof line,"DROPH1 %lu %llu %lu %s %u",
                  tick,(unsigned long long)stamp,first,level,n);
    if (used<0 || (size_t)used>=sizeof line) return;
    for (i=0;i<n;++i) {
        const OsoCageLumDrop *r=rows+i;
        uint32_t bits[3];
        int len;
        if (r->epoch!=sent_epoch || r->engine_tick!=frame || !r->weight ||
            r->weight!=oso_cage_lum_weight(level,r->key)) return;
        for (j=0;j<i;++j) if (rows[j].key==r->key) return;
        memcpy(bits,r->xyz,sizeof bits);
        for (j=0;j<3;++j) if ((bits[j]&0x7fffffffu)>0x49742400u) return;
        len=snprintf(line+used,sizeof line-used," %u,%u,%08x,%08x,%08x",
                     r->key,r->weight,(unsigned)bits[0],(unsigned)bits[1],(unsigned)bits[2]);
        if (len<0 || (size_t)len>=sizeof line-used) return;
        used+=len;
    }
    if (used>=400) return;
    line[used++]='\n';
    fwrite(line,1,(size_t)used,out);
}

#endif
#ifdef OSO_CAGE_PENDING_HOST
/* Active, unclaimed children. No retained transforms, pointers or pool IDs
 * in the result. The host samples current play on the engine thread. */
#define OSO_CAGE_PENDING_MAX 10
typedef struct {
    unsigned key, weight;
    float xyz[3];
} OsoPendingLum;
typedef struct {
    uint64_t epoch;
    unsigned long engine_tick;
    unsigned count;
    OsoPendingLum rows[OSO_CAGE_PENDING_MAX];
} OsoPendingLums;

static int oso_pending_position(const OsoCageLumSlot *slot,HIE_tdstSuperObject *world,
                                OsoPendingLum *row)
{
    POS_tdstCompletePosition *m=slot->drop_matrix;
    const MTH3D_tdstVector *v;
    unsigned i;
    uint32_t bits[3];
    if (slot->child->hFatherDyn!=gp_stDynamicWorld ||
        fn_h_StandardGameGetSuperObject(oso_std(slot->child))!=slot->child ||
        fn_h_StandardGameGetSuperObject(oso_std(slot->generator))!=slot->generator ||
        slot->child->hGlobalMatrix!=m || m==slot->child->hLocalMatrix ||
        m==slot->generator->hGlobalMatrix || m==world->hGlobalMatrix ||
        !oso_cage_drop_readable(m) ||
        m->ulType<POS_C_ulIdentityMatrixFlag || m->ulType>POS_C_ulCompleteMatrixFlag)
        return 0;
    for (i=1;i<=4;i++) {
        HIE_tdstSuperObject *hero=oso_player_actor(i);
        if (hero && hero->hGlobalMatrix==m) return 0;
    }
    v=POS_fn_vGetTranslationVectorReadOnly(m);
    if (!v || sizeof *v!=sizeof bits || sizeof row->xyz!=sizeof bits) return 0;
    memcpy(bits,v,sizeof bits);
    for (i=0;i<3;i++) if ((bits[i]&0x7fffffffu)>0x49742400u) return 0;
    memcpy(row->xyz,bits,sizeof bits);
    return 1;
}

/* Success with count==0 clears an earlier display. Failure leaves out
 * untouched; callers must discard unavailable frames, never reuse them. */
static int oso_cage_lum_pending_snapshot(const char *level,unsigned long engine_tick,
                                         OsoPendingLums *out)
{
    OsoPendingLums result={0};
    OsoCageLumWorld state;
    HIE_tdstSuperObject *world;
    const OsoCageLumProfile *p=NULL;
    const void *matrices[OSO_CAGE_PENDING_MAX];
    unsigned i,j,stage,remaining=50;
    if (!out || oso_seat() || !oso_pending_epoch || oso_cage_lum_watch ||
        !engine_tick || engine_tick!=(unsigned long)GAM_g_ulEngineTrameNumber ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || !gp_stDynamicWorld ||
        !oso_cage_lum_level(level,g_stEngineStructure.szLevelName)) return 0;
    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++)
        if (oso_cage_lum_level(level,oso_cage_lum_profiles[i].level)) {
            p=oso_cage_lum_profiles+i;
            break;
        }
    if (!p || !oso_cage_lum_pool(0) || g_stAlways.ulMaxNumberOfAlways>OSO_CAGE_LUM_SLOTS ||
        !(world=oso_credit_world()) || !oso_cage_lum_snapshot(world,&state) ||
        !oso_cage_lum_validate(level,oso_cage_lum_list,oso_cage_lum_n)) return 0;
    stage=(p->first-1)/50*50;
    for (i=stage+1;i<=stage+50;i++) if (oso_owned_key(state.cells,i,1)) --remaining;
    if (remaining!=state.remaining) return 0;
    for (i=0;i<oso_cage_lum_n;i++) {
        const OsoCageLumAward *a=oso_cage_lum_list+i;
        p=oso_cage_lum_source(level,a->key);
        if (!p || !oso_owned_key(state.cells,p->rescue,1) ||
            !oso_owned_key(state.cells,a->key,a->weight)) return 0;
    }
    result.epoch=oso_pending_epoch;
    result.engine_tick=engine_tick;
    for (i=0;i<OSO_CAGE_LUM_SLOTS;i++) {
        const OsoCageLumSlot *slot=oso_cage_lum_slots+i;
        if (!slot->serial || slot->pending_epoch!=result.epoch) continue;
        p=oso_cage_lum_source(level,slot->key);
        if (!p || slot->profile!=p || slot->serial>oso_cage_lum_serial) return 0;
        /* I3 can allocate before the rescue is earned. I1 requires prior
         * ownership at allocation as well. A rescue alone never adds a row. */
        if (!oso_owned_key(state.cells,p->rescue,1)) continue;
        OsoPendingLum row={0};
        OsoCageLumContact probe={0};
        unsigned owned=0,at;
        row.key=slot->key;
        row.weight=p->count>=5 ? 5u : 1u;
        for (j=0;j<row.weight;j++) owned+=oso_owned_key(state.cells,row.key+j,1);
        if (owned==row.weight) continue;
        if (owned || result.count>=OSO_CAGE_PENDING_MAX) return 0;
        probe.rank=i;
        probe.slot=*slot;
        /* The typed pre-take predicate rechecks live generator and child
         * bindings and subtype/key/bundle/d7. It needs no chosen player. */
        if (!oso_cage_lum_typed(&probe,0) || !oso_pending_position(slot,world,&row)) return 0;
        for (j=0;j<result.count;j++)
            if (matrices[j]==slot->drop_matrix || result.rows[j].key==row.key) return 0;
        matrices[result.count]=slot->drop_matrix;
        at=result.count++;
        while (at && result.rows[at-1].key>row.key) {
            result.rows[at]=result.rows[at-1];
            --at;
        }
        result.rows[at]=row;
    }
    *out=result;
    return 1;
}

/* Only a supervised host explicitly enabling the extension writes it.
 * The private timestamp uses the same QPC clock as net.server.audit_ns. */
static void oso_pending_publish(FILE *out,unsigned long tick)
{
    const char *enabled=getenv("OSO_PENDING_LUMS"),*base;
    const char *level=g_stEngineStructure.szLevelName;
    OsoPendingLums state;
    unsigned long first=1;
    LARGE_INTEGER hz,now;
    uint64_t stamp;
    char line[401];
    int used;
    unsigned i;
    if (!enabled || strcmp(enabled,"1") || !out || !tick || !getenv("OSO_PLAYERS") ||
        !oso_cage_lum_pending_snapshot(level,(unsigned long)GAM_g_ulEngineTrameNumber,&state))
        return;
    base=getenv("OSO_TICK_BASE");
    if (base) {
        uint64_t n=0;
        if (!*base || strlen(base)>10 || (*base=='0' && base[1])) return;
        while (*base) {
            if (*base<'0' || *base>'9') return;
            n=n*10u+(unsigned)(*base++-'0');
        }
        if (n>=tick) return;
        first+=(unsigned long)n;
    }
    if (!QueryPerformanceFrequency(&hz) || !QueryPerformanceCounter(&now) ||
        hz.QuadPart<=0 || now.QuadPart<=0) return;
    stamp=now.QuadPart/hz.QuadPart*1000000000ull +
          now.QuadPart%hz.QuadPart*1000000000ull/hz.QuadPart;
    used=snprintf(line,sizeof line,"PENDH1 %lu %llu %lu %s %u",
                  tick,(unsigned long long)stamp,first,level,state.count);
    if (used<0 || (size_t)used>=sizeof line) return;
    for (i=0;i<state.count;i++) {
        const OsoPendingLum *r=state.rows+i;
        uint32_t bits[3];
        int len;
        memcpy(bits,r->xyz,sizeof bits);
        len=snprintf(line+used,sizeof line-used," %u,%u,%08x,%08x,%08x",
                     r->key,r->weight,(unsigned)bits[0],(unsigned)bits[1],(unsigned)bits[2]);
        if (len<0 || (size_t)len>=sizeof line-used) return;
        used+=len;
    }
    if (used>398) return;
    line[used++]='\n';
    fwrite(line,1,(size_t)used,out);
}

#endif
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
        else {
#ifdef OSO_CAGE_DROP_HOST
            c->drop_valid=oso_cage_drop_copy(c);
#endif
            c->retired=1;
        }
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
#ifdef OSO_CAGE_DROP_HOST
    oso_cage_drop_record(c,weight);
#endif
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
#ifdef OSO_CAGE_DROP_HOST
                c.drop_epoch=oso_cage_drop_epoch;
#endif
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
