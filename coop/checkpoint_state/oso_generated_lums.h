#ifndef OSO_GENERATED_LUMS_H
#define OSO_GENERATED_LUMS_H

/* Include after oso_validate_award_bits in oso_checkpoint_state.h.
 * GameEng.c already has P53 through oso_credit.h. The standalone checkpoint
 * fixture instead uses the portable profile/receipt API from the kit. */
#ifndef OSO_CAGE_LUMS_H
#include "../world/oso_cage_lums.h"
#endif

/* OSC7/OSL2 only, canonical suffix of the existing items + weights. Both
 * ID and family are outside their actor domains; old readers fail closed.
 * No Always ID, allocation serial, parent ID or pointer is serialized. */
#define OSO_GENERATED_ID     0x80000000u
#define OSO_GENERATED_FAMILY 0xffffffffu
#define OSO_GENERATED_MODEL  0x4d554c47u /* GLUM, little endian */

typedef struct {
    OsoCageLumAward awards[OSO_CAGE_LUM_MAX];
    unsigned count, fixed, remaining;
} OsoGeneratedPlan;

/* On capture append only after the fixed actor scan. On restore recognize
 * tags only in the two weighted formats and validate before any mutation. */
static int oso_generated_items(OsoSaved *data,int restore,OsoGeneratedPlan *plan)
{
    unsigned i,n=data->h.count;
    if (n>OSO_SAVED_MAX) return 0;
    memset(plan,0,sizeof *plan);
    if (restore) {
        for (i=0;i<n;i++) {
            const OsoSavedItem *item=data->items+i;
            OsoCageLumAward *a;
            if (item->id && item->id<=65536 && item->family<=0x7fffffffu &&
                item->model<=0x7fffffffu && !plan->count) continue;
            if (!oso_saved_awards(data) || item->family!=OSO_GENERATED_FAMILY ||
                item->model!=OSO_GENERATED_MODEL || plan->count>=OSO_CAGE_LUM_MAX) return 0;
            a=plan->awards+plan->count++;
            a->key=item->id^OSO_GENERATED_ID;
            a->weight=data->awards[i];
        }
        plan->fixed=n-plan->count;
        return plan->count<=data->h.lums &&
               oso_cage_lum_validate(data->h.level,plan->awards,plan->count);
    }
    plan->fixed=n;
    plan->count=oso_cage_lum_count();
    if (!plan->count) return 1;
    if (plan->count>OSO_SAVED_MAX-n ||
        !oso_cage_lum_validate(data->h.level,oso_cage_lum_awards(),plan->count)) return 0;
    memcpy(plan->awards,oso_cage_lum_awards(),plan->count*sizeof *plan->awards);
    for (i=0;i<plan->count;i++) {
        OsoSavedItem *item=data->items+n+i;
        item->id=OSO_GENERATED_ID|plan->awards[i].key;
        item->family=OSO_GENERATED_FAMILY;
        item->model=OSO_GENERATED_MODEL;
        data->awards[n+i]=(uint8_t)plan->awards[i].weight;
    }
    data->h.count+=plan->count;
    return 1;
}

/* Generated-only saves have no fixed Lum from which to resolve W43. Check
 * the same retail PC offsets as P53. oso_world_cells also checks World #3,
 * the array extent/type, W45 and all 52 native registrations. */
static unsigned char *oso_generated_counter(int departure)
{
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    HIE_tdstSuperObject *so;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned char *counter;
    if (oso_seat() || !oso_world_cells(cells,departure) || !(so=oso_credit_world())) return NULL;
    mem=((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so))->h_Brain->p_stMind->p_stDsgMem;
    model=*mem->p_p_stDsgVar;
    v=model->p_stDsgVarInfo;
    if (model->ulSize<=756 || v[42].ulOffsetInDsgMem!=144 || v[45].ulOffsetInDsgMem!=754 ||
        v[43].ulOffsetInDsgMem!=756 || v[43].eDsgVarTypeId!=1 /* signed byte */ ||
        v[43].eSaveType) return NULL;
    counter=(unsigned char *)mem->p_cDsgMemBuffer+756;
    return *counter<=50 ? counter : NULL;
#else
    (void)departure;
    return NULL;
#endif
}

/* A generated checkpoint needs the complete registered World. A revisit
 * must ALREADY own the entire mixed mask in the live transfer. Reproduce
 * native I1, including other submaps' progress since the ledger was made. */
static int oso_generated_world(const OsoSaved *data,const OsoAwardBits *bits,
                               OsoGeneratedPlan *plan,int saved)
{
    uint32_t words[OSO_WORLD_CELLS]={0};
    unsigned i,first;
    const char *level=oso_saved_player(data) ? g_stEngineStructure.szLevelName : data->h.level;
    if (!plan->count) return 1;
    if (saved) {
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
        uint8_t seen[OSO_WORLD_CELLS]={0};
        if (!oso_captured_world(data)) return 0;
        for (i=0;i<data->scripts;i++) {
            const OsoScriptField *s=data->script+i;
            unsigned j=s->element-1u;
            if (!s->element) continue;
            if (s->id!=3 || s->index!=42 || s->type!=eDsgVarType_IntegerArray ||
                s->width!=4 || s->flags!=0x5084 || s->memory!=1 ||
                j>=OSO_WORLD_CELLS || seen[j]) return 0;
            seen[j]=1;
            memcpy(words+j,s->value,4);
        }
#else
        return 0;
#endif
    } else {
        if (!bits) return 0;
        for (i=0;i<OSO_WORLD_CELLS;i++) memcpy(words+i,bits->cell[i]->p_vDataPointer,4);
    }
    for (i=0;i<plan->count;i++) {
        const OsoCageLumAward *a=plan->awards+i;
        const OsoCageLumProfile *p=oso_cage_lum_source(level,a->key);
        if (!p || !oso_owned_key(words,p->rescue,1) || !oso_owned_key(words,a->key,a->weight))
            return 0;
    }
    if (bits) for (i=0;i<OSO_WORLD_CELLS;i++)
        if ((words[i]&bits->mask[i])!=bits->mask[i]) return 0;
    first=1u+50u*((plan->awards[0].key-1u)/50u);
    plan->remaining=50;
    for (i=first;i<first+50;i++) if (oso_owned_key(words,i,1)) --plan->remaining;
    return 1;
}

/* Replace oso_validate_award_bits with this wrapper BEFORE the no-counter
 * guard. Only scratch data is changed until all fixed targets also pass. */
static int oso_generated_prepare(OsoSaved *data,int restore,OsoGeneratedPlan *plan,
    OsoAwardBits *bits,unsigned *lums,unsigned *yellows,unsigned *total,unsigned char **remaining)
{
    unsigned i,weighted=0;
    int revisit=oso_saved_revisit(data);
    unsigned char *counter;
    if (!oso_generated_items(data,restore,plan)) return 0;
    if (!plan->count) return oso_validate_award_bits(bits,data,restore);
    counter=oso_generated_counter(!restore && revisit);
    if (!counter || (*remaining && *remaining!=counter) || (*total && *total!=50) ||
        data->h.yellow<=0 || data->h.yellow>50) return 0;
    *remaining=counter;
    *total=50;
    for (i=0;i<plan->count;i++) {
        const OsoCageLumAward *a=plan->awards+i;
        if (!oso_award_key(bits,a->key,a->weight)) return 0;
        *yellows+=a->weight;
    }
    *lums+=plan->count;
    for (i=0;i<data->h.count;i++) if (data->awards[i]) ++weighted;
    if (weighted>(revisit && !restore ? *lums : data->h.lums) ||
        *yellows!=(unsigned)data->h.yellow || !oso_validate_award_bits(bits,data,restore) ||
        !oso_generated_world(data,bits,plan,restore && !revisit)) return 0;
    bits->merge=0;
    if (!restore) return plan->remaining==*counter;
    /* A later entry can have more stage progress, never less. The existing
     * marker/baseline validation still runs before applying the plan. */
    return revisit ? plan->remaining<=data->yellow_counter[3] && plan->remaining<=*counter :
                     plan->remaining==data->yellow_counter[3];
}

/* Only fixed IDs enter the actor bitmap. The fixed loader resets all awards
 * on success, so publish the already validated P53 list afterwards. */
static int oso_generated_restore_credit(const OsoSavedHeader *h,const OsoGeneratedPlan *plan,
                                        const unsigned long *ids)
{
    if (plan->count>h->lums || plan->fixed+plan->count!=h->count ||
        !oso_cage_lum_validate(h->level,plan->awards,plan->count) ||
        !oso_restore_credit(h->lums-plan->count,h->cages,h->yellow,ids,plan->fixed)) return 0;
    if (!oso_cage_lum_restore(h->level,plan->awards,plan->count)) return 0;
    oso_credit.lums+=plan->count;
    return 1;
}

/* Recheck what was actually serialized after binding capture, including
 * the departure OSP2 (whose header names the destination, not the source). */
static int oso_generated_snapshot(const OsoSaved *data)
{
    OsoGeneratedPlan plan={0};
    plan.count=oso_cage_lum_count();
    if (!plan.count) return 1;
    if (!oso_cage_lum_validate(g_stEngineStructure.szLevelName,oso_cage_lum_awards(),plan.count))
        return 0;
    memcpy(plan.awards,oso_cage_lum_awards(),plan.count*sizeof *plan.awards);
    return oso_generated_world(data,NULL,&plan,1) &&
           (oso_saved_player(data) || plan.remaining==data->yellow_counter[3]);
}
#endif
