/* QA only. One trace per native process. The host's identity is the
 * launch, visit and allocation serial together. A local slot is diagnostic
 * metadata, never a cross-machine object address. */
#ifndef OSO_POOL_TRACE_H
#define OSO_POOL_TRACE_H
#include <limits.h>
#define OSO_POOL_LIMIT 1024
typedef struct {
    unsigned long serial;
    unsigned carrier;
    MTH3D_tdstVector last;
    int sampled;
} OsoPoolRecord;
static OsoPoolRecord oso_pool[OSO_POOL_LIMIT];
static unsigned long oso_pool_serial, oso_pool_revision = 1, oso_pool_end;
static FILE *oso_pool_log;

static void oso_pool_trace_retired(unsigned long rank)
{
    if (rank >= oso_pool_end || !oso_pool[rank].serial) return;
    if (oso_pool_log)
        fprintf(oso_pool_log,"RETIRE %lu %lu\n",oso_pool_revision,oso_pool[rank].serial);
    memset(&oso_pool[rank],0,sizeof oso_pool[rank]);
    while (oso_pool_end && !oso_pool[oso_pool_end-1].serial) --oso_pool_end;
}

static void oso_view_retire_support(void *parent);

/* Only the allocator's pre-invalidation callback proves retirement. */
void oso_pool_retired(unsigned long rank)
{
    if (g_stAlways.d_stAlwaysSuperObject && rank<g_stAlways.ulMaxNumberOfAlways)
        oso_view_retire_support(&g_stAlways.d_stAlwaysSuperObject[rank]);
    oso_cage_lum_retired(rank);
    oso_pool_trace_retired(rank);
}

static void oso_pool_teardown(void)
{
    oso_view_retire_support(NULL);
    oso_cage_lum_teardown();
    if (oso_pool_log) {
        fprintf(oso_pool_log,"END %lu\n",oso_pool_revision);
        fclose(oso_pool_log);
        oso_pool_log = NULL;
    }
    memset(oso_pool,0,sizeof oso_pool);
    oso_pool_end = 0;
    if (oso_pool_revision != ULONG_MAX) ++oso_pool_revision;
    else oso_pool_serial = ULONG_MAX; /* Never alias an earlier visit. */
}

void oso_pool_created(unsigned long rank)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame s;
    char family[16], model[16];
    const char *path = getenv("OSO_POOL_LOG");
    oso_cage_lum_created(rank);
    if (!path || !*path || rank >= g_stAlways.ulMaxNumberOfAlways ||
        !g_stAlways.d_stAlwaysSuperObject || !g_stAlways.d_hAlwaysGenerator) return;
    if (!oso_pool_log && !(oso_pool_log=fopen(path,"ab"))) return;
    if (rank >= OSO_POOL_LIMIT || oso_pool_serial == ULONG_MAX) {
        fprintf(oso_pool_log,"INCOMPLETE %lu\n",oso_pool_revision);
        return;
    }
    oso_pool_trace_retired(rank);
    so = &g_stAlways.d_stAlwaysSuperObject[rank];
    s = oso_std(so);
    if (!s || s->otObjectPersonalType != (long)(C_AlwaysObjectType+rank) ||
        !g_stAlways.d_hAlwaysGenerator[rank] || s->otObjectFamilyType < 0 ||
        s->otObjectModelType < 0) {
        fprintf(oso_pool_log,"INCOMPLETE %lu\n",oso_pool_revision);
        return;
    }
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    oso_pool[rank].serial = ++oso_pool_serial;
    if (oso_pool_end <= rank) oso_pool_end = rank+1;
    fprintf(oso_pool_log,"SPAWN %lu %lu %lu %s %s\n",
            oso_pool_revision,oso_pool_serial,rank,family,model);
}

/* Read the actual parent after execution, not a script's requested link.
 * Emit a heartbeat for every sample so a lost frame invalidates a baseline. */
static void oso_pool_sample(unsigned long tick)
{
    unsigned long rank;
    if (!oso_pool_log) return;
    for (rank=0;rank<oso_pool_end;++rank) {
        OsoPoolRecord *r = &oso_pool[rank];
        HIE_tdstSuperObject *so;
        MS_tdxHandleToStandardGame s;
        MTH3D_tdstVector *pos;
        unsigned carrier;
        if (!r->serial) continue;
        if (rank >= g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
            !g_stAlways.d_hAlwaysGenerator || !g_stAlways.d_hAlwaysGenerator[rank]) {
            oso_pool_trace_retired(rank);
            continue;
        }
        so = &g_stAlways.d_stAlwaysSuperObject[rank];
        s = oso_std(so);
        if (!s || s->otObjectPersonalType != (long)(C_AlwaysObjectType+rank) ||
            !so->hGlobalMatrix || !(pos=POS_fn_p_stGetTranslationVector(
                HIE_fn_hGetSuperObjectGlobalMatrix(so))) || !oso_coord(pos->xX) ||
            !oso_coord(pos->xY) || !oso_coord(pos->xZ)) {
            fprintf(oso_pool_log,"INCOMPLETE %lu\n",oso_pool_revision);
            continue;
        }
        carrier = oso_interaction_seat(so->hFatherDyn);
        if (r->sampled && r->carrier == carrier && r->last.xX == pos->xX &&
            r->last.xY == pos->xY && r->last.xZ == pos->xZ) continue;
        r->last = *pos;
        r->carrier = carrier;
        r->sampled = 1;
        fprintf(oso_pool_log,"PLACE %lu %lu %u %.9g %.9g %.9g\n",
                oso_pool_revision,r->serial,carrier,(double)pos->xX,
                (double)pos->xY,(double)pos->xZ);
    }
    fprintf(oso_pool_log,"FRAME %lu %lu\n",oso_pool_revision,tick);
    fflush(oso_pool_log);
}
#endif
