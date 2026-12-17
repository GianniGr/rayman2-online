#ifndef OSO_WIPE_RUNTIME_H
#define OSO_WIPE_RUNTIME_H
#include "oso_wipe_source.h"

/* Per-process host state. The safe generation changes only after both parts
 * of a checkpoint have committed, or after a validated native restore. */
static OsoWipeTrace oso_wipe_trace, oso_wipe_candidate;
static int oso_wipe_attempted, oso_wipe_applied;
static uint8_t oso_wipe_row[512];
static size_t oso_wipe_row_size;
static int oso_cp_path(char *path,const char *name);
static int oso_wipe_charge_bind(OsoWipeTrace *);
static int oso_wipe_charge_ready(OsoWipeTrace *);
static void oso_wipe_charge_reset(void);

static void oso_wipe_commit(void)
{
    oso_wipe_charge_reset();
    oso_wipe_trace=oso_wipe_candidate;
    if (oso_wipe_trace.valid) oso_wipe_charge_bind(&oso_wipe_trace);
}

/* Copy the exact checksum spans from the serializer/reader. Never reopen
 * either scratch file or regenerate a CP line from parsed coordinates. */
static int oso_wipe_anchor(OsoWipeTrace *trace,const OsoSaved *d,uint32_t checksum)
{
    static uint8_t bytes[sizeof(OsoSaved)+4];
    size_t n=0;
    int pair=oso_saved_osc8(d);
    trace->valid=0;
    if (!getenv("OSO_WIPE_RUN") || (!pair && !oso_saved_health(d)) ||
        (pair && !oso_wipe_row_size) || d->h.count>OSO_SAVED_MAX || d->n>OSO_SCALAR_MAX ||
        d->enemies>OSO_SAVED_MAX || d->bindings>OSO_BIND_MAX || d->scripts>OSO_BIND_MAX) return 0;
#define OSO_SPAN(field,length) do { size_t len=(length); \
    if (len>sizeof bytes-n) return 0; \
    memcpy(bytes+n,(const uint8_t *)d+offsetof(OsoSaved,field),len); n+=len; } while (0)
    OSO_SPAN(h,sizeof d->h+d->h.count*sizeof d->items[0]);
    OSO_SPAN(n,4+d->n*sizeof d->scalar[0]);
    if (pair) {
        OSO_SPAN(enemies,4+d->enemies*sizeof d->enemy[0]);
        OSO_SPAN(bindings,4+d->bindings*sizeof d->binding[0]);
    }
    OSO_SPAN(scripts,4+d->scripts*sizeof d->script[0]);
    if (pair) {
        OSO_SPAN(awards,d->h.count);
        OSO_SPAN(yellow_counter,4);
    }
    OSO_SPAN(health,sizeof d->health);
#undef OSO_SPAN
    if (n>sizeof bytes-4) return 0;
    memcpy(bytes+n,&checksum,4);
    return oso_wipe_seed(trace,pair ? oso_wipe_row : NULL,pair ? oso_wipe_row_size : 0,bytes,n+4);
}

static int oso_wipe_record(const char *name,const uint8_t *raw)
{
    char tmp[4096],final[4096];
    int ok;
    FILE *f;
    if (!oso_cp_path(tmp,"wipe-proof.tmp") || !oso_cp_path(final,name) ||
        !(f=fopen(tmp,"wb"))) return 0;
    ok=fwrite(raw,OSO_WIPE_BYTES,1,f)==1;
    if (fclose(f) || !ok || !MoveFileExA(tmp,final,MOVEFILE_WRITE_THROUGH)) {
        remove(tmp);
        return 0;
    }
    return 1;
}

/* No fallback or reuse after attempting a supervisor-authorized recovery. */
static int oso_wipe_resolve(OsoHealthPlan *result,uint32_t *word,int pair)
{
    OsoWipePlan recovery;
    uint32_t owners[4];
    unsigned active=oso_active_roster(),i;
    const char *restart=getenv("OSO_RESTART");
    uint64_t base=oso_health_epoch(getenv("OSO_TICK_BASE"));
    if (!base || base>UINT32_MAX || !restart || strcmp(restart,"1") ||
        !oso_wipe_candidate.valid || oso_health_hub() || oso_health_bonus() ||
        _stricmp((const char *)oso_wipe_candidate.base.level,g_stEngineStructure.szLevelName) ||
        (!!getenv("OSO_HEALTH_ENTRY")==pair)) return 0;
    for (i=0;i<4;i++) owners[i]=oso_owner_id(i);
    if (!oso_wipe_claim(&oso_wipe_attempted,&recovery,&oso_wipe_candidate,
            getenv("OSO_WIPE_DELTA"),getenv("OSO_WIPE_RUN"),oso_health_context(0),
            (uint32_t)base,active,owners) ||
        !oso_health_resolve(&recovery.health,result,pair) || (result->unmatched & active)) return 0;
    for (i=1;i<4;i++) if ((active & (1u<<i)) && !result->target[i]) return 0;
    *word=recovery.word;
    oso_wipe_candidate=recovery.next;
    return 1;
}

static void oso_wipe_confirm(void)
{
    uint8_t raw[OSO_WIPE_BYTES];
    const char *delta=getenv("OSO_WIPE_DELTA");
    if (!delta || oso_wipe_applied) return;
    if (!oso_wipe_attempted || !oso_wipe_trace.valid ||
        !oso_wipe_hex(raw,sizeof raw,delta) || !oso_wipe_record("wipe-applied.bin",raw))
        exit(EXIT_FAILURE);
    oso_wipe_applied=1;
}

static uint8_t oso_wipe_pending[OSO_WIPE_BYTES];
static unsigned long oso_wipe_stamp,oso_wipe_step;
static void oso_wipe_clock(unsigned long tick)
{
    oso_wipe_stamp=0;
    if (tick && oso_life_wiped() && oso_wipe_trace.valid &&
        oso_wipe_charge_ready(&oso_wipe_trace) && oso_wipe_sample(oso_wipe_pending,&oso_wipe_trace,
            getenv("OSO_WIPE_RUN"),tick)) {
        oso_wipe_stamp=tick;
        oso_wipe_step=oso_sim;
    }
}

/* Recheck the final published step. Unsupported visits (e.g. legacy
 * checkpoints and vehicle deaths) retain ordinary whole-save rollback. */
void oso_wipe_publish(unsigned long tick)
{
    uint8_t raw[OSO_WIPE_BYTES];
    if (!tick || oso_wipe_stamp!=tick || oso_wipe_step!=oso_sim) return;
    oso_wipe_stamp=0;
    if (!oso_wipe_charge_ready(&oso_wipe_trace) ||
        !oso_wipe_sample(raw,&oso_wipe_trace,getenv("OSO_WIPE_RUN"),tick) ||
        memcmp(raw,oso_wipe_pending,sizeof raw) ||
        !oso_wipe_record("wipe-evidence.bin",raw)) exit(EXIT_FAILURE);
}
#endif
