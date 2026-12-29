#ifndef OSO_WIPE_SOURCE_H
#define OSO_WIPE_SOURCE_H

/* Sample on the final host step, including an exit superseded by a wipe.
 * Only the real campaign wipe may publish it. */
#include "oso_wipe.h"
#ifdef OSO_WIPE_RUNTIME_H
static int oso_retry_wipe(OsoHealthRow [4],unsigned *);
#endif


static int oso_wipe_sample(uint8_t out[OSO_WIPE_BYTES],const OsoWipeTrace *trace,
                           const char *run,uint32_t tick)
{
    OsoHealthRow rows[4];
    unsigned zero,word;
    uint64_t listener;
    if (!trace || !trace->valid || !(listener=oso_health_context(1)) ||
        _stricmp(g_stEngineStructure.szLevelName,(const char *)trace->base.level) ||
        (!oso_death_wipe(rows,&zero)
#ifdef OSO_WIPE_RUNTIME_H
            && !oso_retry_wipe(rows,&zero)
#endif
        ) || !oso_world_cell_value(30,&word)) return 0;
    return oso_wipe_export(out,trace,run,listener,tick,oso_active_roster(),word,rows,zero);
}
#endif
