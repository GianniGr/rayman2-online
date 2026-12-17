#ifndef OSO_FLAGS_H
#define OSO_FLAGS_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* The wire has no actor ID, offset, type or script index. Both peers
 * independently identify the same seven player-save fields on World. */
#define OSO_FLAG_COUNT 7
#define OSO_WORLD_CELLS 45
typedef struct {
    uint32_t tick;
    uint32_t value[OSO_WORLD_CELLS];
} OsoCellFrame;
typedef struct {
    uint32_t tick;
    uint32_t value[OSO_FLAG_COUNT];
} OsoFlagFrame;

static int oso_flags_valid(const OsoFlagFrame *frame)
{
    return frame->tick && frame->value[1]<=1 && frame->value[2]<=255 &&
           frame->value[3]<=255 && frame->value[4]<=1 && frame->value[5]<=1;
}

static int oso_read_uint_tuple(const char *line, uint32_t *tick, uint32_t *values, unsigned count)
{
    unsigned field;
    for (field=0;field<=count;++field) {
        unsigned digits=0;
        uint32_t value=0;
        while (*line>='0' && *line<='9') {
            unsigned digit=(unsigned)(*line++-'0');
            if (++digits>10 || value>(UINT32_MAX-digit)/10u) return 0;
            value=value*10u+digit;
        }
        if (!digits || (field==count ? *line!=0 : *line++!=' ')) return 0;
        if (!field) *tick=value;
        else values[field-1]=value;
    }
    return *tick!=0;
}

static int oso_flags_decode(OsoFlagFrame *dest, const char *line)
{
    OsoFlagFrame frame={0};
    if (strncmp(line,"FLAGS ",6) ||
        !oso_read_uint_tuple(line+6,&frame.tick,frame.value,OSO_FLAG_COUNT) ||
        !oso_flags_valid(&frame)) return 0;
    *dest=frame;
    return 1;
}
static int oso_cells_decode(OsoCellFrame *dest, const char *line)
{
    OsoCellFrame frame={0};
    if (strncmp(line,"CELLS ",6) ||
        !oso_read_uint_tuple(line+6,&frame.tick,frame.value,OSO_WORLD_CELLS)) return 0;
    *dest=frame;
    return 1;
}

static void oso_cells_write(FILE *out, const OsoCellFrame *frame)
{
    unsigned i;
    fprintf(out,"CELLS %lu",(unsigned long)frame->tick);
    for (i=0;i<OSO_WORLD_CELLS;++i) fprintf(out," %lu",(unsigned long)frame->value[i]);
    fputc('\n',out);
}

static void oso_flags_write(FILE *out, const OsoFlagFrame *frame)
{
    unsigned i;
    fprintf(out,"FLAGS %lu",(unsigned long)frame->tick);
    for (i=0;i<OSO_FLAG_COUNT;++i) fprintf(out," %lu",(unsigned long)frame->value[i]);
    fputc('\n',out);
}
#endif
