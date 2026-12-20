#ifndef OSO_RESCUE_REPLAY_H
#define OSO_RESCUE_REPLAY_H
#ifndef OSO_CAGE_LUMS_H
#include "../world/oso_cage_lums.h"
#endif

/* Include before oso_first_world_entry. Nothing here runs an AI rule, touches
 * the allocator or writes gameplay state. Only the restore's final fixed
 * kill may be omitted. I1, not the receipt list, decides what to generate. */
static inline const OsoCageLumProfile *oso_replay_profile(const char *level,unsigned id)
{
    const OsoCageProfile *fixed=oso_cage_profile(level,id);
    unsigned i;
    if (!fixed) return NULL;
    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++) {
        const OsoCageLumProfile *p=oso_cage_lum_profiles+i;
        if (p->id==id && p->rescue==fixed->key && p->family==fixed->family &&
            p->model==fixed->model && p->reset==fixed->reset &&
            oso_cage_lum_level(level,p->level)) return p;
    }
    return NULL;
}

/* I1 checks only the first bit of each drop. In particular a five with a
 * clear head and an owned tail would pay for the tail a second time. Check
 * every group, even after finding a clear one, including across words. */
static inline int oso_replay_outstanding(const OsoCageLumProfile *p,const uint32_t *words)
{
    unsigned start,step;
    int missing=0;
    if (!p || !words || !oso_owned_key(words,p->rescue,1)) return 0;
    step=p->count>=5 ? 5u : 1u;
    for (start=p->first;start<p->first+p->count;start+=step) {
        unsigned j;
        if (oso_owned_key(words,start,step)) continue;
        for (j=0;j<step;j++) if (oso_owned_key(words,start+j,1)) return -1;
        missing=1;
    }
    return missing;
}

/* The first hierarchy pass precedes the authoritative restore. Letting I1
 * see defaults (or a provisional preview) consumes its one ownership test.
 * The caller gates this on a staged host arrival and !oso_cp_read_restore. */
static int oso_replay_pending;
#ifdef OSO_CREDIT_H
static int oso_replay_fixed_ready;
#endif

#ifdef OSO_CAGE_LUM_NATIVE_H
static inline const OsoCageLumProfile *oso_replay_actor(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    const OsoCageLumProfile *p;
    if (!st || oso_seat() || !so->hFatherDyn ||
        (so->hFatherDyn!=gp_stDynamicWorld && so->hFatherDyn!=gp_stInactiveDynamicWorld) ||
        !oso_fixed_world_id(st->otObjectPersonalType,C_AlwaysObjectType,
                            st->ucMiscFlags&GAM_C_Always) ||
        (st->ucMiscFlags&GAM_C_DesactivateAtAll)) return NULL;
    p=oso_replay_profile(g_stEngineStructure.szLevelName,(unsigned)st->otObjectPersonalType+1u);
    return p && oso_cage_lum_parent(so,p,oso_cage_lum_mem(so)) ? p : NULL;
}

static inline int oso_replay_fresh(HIE_tdstSuperObject *so)
{
    const OsoCageLumProfile *p=oso_replay_actor(so);
    AI_tdstDsgMem *m;
    if (!p || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !(oso_std(so)->ucMiscFlags&GAM_C_Activable) || oso_learn_rule(so)!=1) return 0;
    m=oso_cage_lum_mem(so);
    return m && oso_cage_lum_field(m,4,12,eDsgVarType_Integer,0,4) &&
           oso_cage_lum_field(m,8,28,eDsgVarType_Integer,0,4) &&
           oso_cage_lum_integer(m,12)==p->count && !oso_cage_lum_integer(m,28);
}

/* Ski_10 #56 reads World[852] before the full checkpoint can be
 * committed. On the unrescued branch it hides the tow serpent until the
 * movie's final action; that action will not run for a retired cage.
 * Defer only the initial poll. The native script still owns both branches,
 * including the unrescued fallback when the primary is rejected. */
static inline int oso_replay_dock(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    AI_tdstDsgMem *m;
    if (!st || st->otObjectPersonalType!=55 || st->otObjectFamilyType!=24 ||
        st->otObjectModelType!=32 || !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || oso_seat() ||
        !oso_cage_lum_level(g_stEngineStructure.szLevelName,"Ski_10") ||
        oso_learn_rule(so)!=1 || !(m=oso_cage_lum_mem(so))) return 0;
    return (*m->p_p_stDsgVar)->ucNbDsgVar==7 && (*m->p_p_stDsgVar)->ulSize==28 &&
           oso_cage_lum_field(m,2,8,eDsgVarType_Perso,0,4) && oso_cage_lum_integer(m,8) &&
           oso_cage_lum_field(m,3,12,eDsgVarType_Perso,0,4) && !oso_cage_lum_integer(m,12) &&
           oso_cage_lum_field(m,5,20,eDsgVarType_Integer,0,4) && oso_cage_lum_integer(m,20)==852;
}

static inline int oso_replay_wait(HIE_tdstSuperObject *so,int read_restore)
{
    if (!oso_replay_pending || read_restore) return 0;
#ifdef OSO_CREDIT_H
    /* A delayed OSC or OSL replaces the whole credit bitmap and weights.
     * Let a verified fixed yellow react only after that replacement. I1
     * then sees authoritative ownership, and I2 can earn fresh credit. */
    if (!oso_replay_fixed_ready && so && gp_stDynamicWorld &&
        so->hFatherDyn==gp_stDynamicWorld && !oso_seat() &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (st && st->otObjectFamilyType==9 &&
            (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))==GAM_C_Active &&
            oso_lum_weight(so)) return 1;
    }
#endif
    return oso_replay_fresh(so) || oso_replay_dock(so);
}

/* Until native retirement the fixed receipt is still required by the next
 * checkpoint/departure. The bitmap was loaded from the fixed prefix. It is
 * never populated from ownership here. I1 may also leave a rule-4 shell. */
static inline int oso_replay_carry(HIE_tdstSuperObject *so,unsigned id)
{
    const OsoCageLumProfile *p;
    if (!id || id>65536 || !(oso_credit.taken[(id-1u)/8u] & (1u<<((id-1u)%8u)))) return 0;
    p=oso_replay_actor(so);
    return p && p->id==id;
}
#else
/* The portable codec fixture has no AI, generator DSG or allocator. */
static inline int oso_replay_fresh(HIE_tdstSuperObject *so) { (void)so; return 0; }
static inline int oso_replay_carry(HIE_tdstSuperObject *so,unsigned id)
{
    (void)so; (void)id; return 0;
}
#endif

#if defined(OSO_CHECKPOINT_STATE_H) && defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
/* After target and script resolution, before committing anything. OSC/OSP
 * use the resolved saved tuple. OSL uses the registered live transfer.
 * A NULL keep validates an incoming transfer with no actor ledger yet. */
static inline int oso_replay_check(const OsoSaved *data,unsigned fixed,unsigned char *keep)
{
    uint32_t words[OSO_WORLD_CELLS]={0};
    unsigned i,j;
    if (fixed>data->h.count || fixed>OSO_SAVED_MAX || (fixed && !keep)) return 0;
    /* OSC and OSP can restore ownership with no retirement item. The OSL
     * only needs a second check if it could suppress an actual I1 target. */
    if (keep && (!oso_replay_pending || oso_saved_revisit(data))) {
        for (i=0;i<fixed;i++) if (keep[i]) break;
        if (i==fixed) return 1;
    }
    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++)
        if (oso_cage_lum_level(data->h.level,oso_cage_lum_profiles[i].level)) break;
    if (i==OSO_CAGE_LUM_PROFILES) {
        if (keep) memset(keep,0,fixed);
        return 1;
    }
    if (oso_saved_revisit(data)) {
        SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
        if (oso_seat() || !oso_world_cells(cells,0)) return 0;
        for (i=0;i<OSO_WORLD_CELLS;i++) memcpy(words+i,cells[i]->p_vDataPointer,4);
    } else {
        unsigned char seen[OSO_WORLD_CELLS]={0};
        if (!oso_captured_world(data)) {
            /* Older files without an array are retirement-only. A stripped
             * tuple containing W42 must not fall through as a legacy save. */
            for (i=0;i<data->scripts;i++) if (data->script[i].element) return 0;
            if (keep) memset(keep,0,fixed);
            return 1;
        }
        for (i=0;i<data->scripts;i++) {
            const OsoScriptField *f=data->script+i;
            if (!f->element) continue;
            j=f->element-1u;
            if (j>=OSO_WORLD_CELLS || seen[j] || f->id!=3 || f->index!=42 ||
                f->width!=4 || f->type!=eDsgVarType_IntegerArray ||
                f->flags!=0x5084 || f->memory!=1) return 0;
            seen[j]=1;
            memcpy(words+j,f->value,4);
        }
    }
    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++) {
        const OsoCageLumProfile *p=oso_cage_lum_profiles+i;
        if (oso_cage_lum_level(data->h.level,p->level) &&
            oso_replay_outstanding(p,words)<0) return 0;
    }
    for (i=0;i<fixed;i++) if (keep[i]) {
        const OsoCageLumProfile *p=oso_replay_profile(data->h.level,data->items[i].id);
        keep[i]=(unsigned char)(oso_replay_outstanding(p,words)==1);
    }
    return 1;
}
#endif
#endif
