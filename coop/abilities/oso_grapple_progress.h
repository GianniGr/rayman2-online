#ifndef OSO_GRAPPLE_PROGRESS_H
#define OSO_GRAPPLE_PROGRESS_H

/* Observe one native visit. This code never grants a power or writes World.
 * The attack script still reads its own hero's temporary DSG 99. Only an
 * actual change of registered World[42] bit 1095 can schedule a save. */
#include <string.h>
extern int oso_world_cell_value(unsigned index,unsigned *value);
typedef struct {
    unsigned panels;
    unsigned long ly;
    int machine, complete, waiting, saved, invalid;
    long final_panel;
    unsigned long observed_at;
    int observed;
} OsoGrappleProgress;
static OsoGrappleProgress oso_grapple_progress;

static void oso_grapple_progress_reset(void)
{
    oso_grapple_progress=(OsoGrappleProgress){0};
}

static int oso_grapple_world(void)
{
    unsigned value=0;
    return oso_world_cell_value(34,&value) ? !!(value & (1u<<6)) : -1;
}

/* The director calls this only for authoritative, non-clone script edges.
 * Panel order depends on the native aim test. Count each identity once.
 * Refuse a preloaded power, a different level or a partial rescue. */
static void oso_grapple_progress_edge(const char *level,long actor,long family,long model,
                                      int reflex,unsigned long from,unsigned long to)
{
    OsoGrappleProgress *p=&oso_grapple_progress;
    if (reflex || p->invalid || p->saved || p->waiting || !level || _stricmp(level,"Bast_22")) return;
    if (actor==45 && family==29 && model==35) {
        if (from==1 && to==6 && !p->ly) { p->ly=6; return; }
        if (!p->complete || !p->ly || p->ly!=from) {
            p->invalid=1;
            return;
        }
        p->ly=to;
        /* Behavior 2 executes the permanent bit write. Its entry alone
         * cannot justify a checkpoint, even on a skipped movie. */
        if (to==2) p->waiting=1;
    } else if (actor==48 && family==32 && model==38) {
        if (from==1 && to==2 && !p->machine) p->machine=1;
        else if (from==2 && to==3 && p->machine && !p->complete && p->panels==7u &&
                 p->ly==6 && oso_grapple_world()==0) p->complete=1;
        else if (!p->complete) p->invalid=1;
    } else if (family==14 && model==18 && from==2 && to==3) {
        unsigned bit=actor==19 ? 1u : actor==22 ? 2u : actor==23 ? 4u : 0u;
        if (!bit) return;
        if ((p->panels & bit) || p->complete) p->invalid=1;
        p->panels |= bit;
        if (p->panels==7u) p->final_panel=actor;
    }
}

/* In rescue-85gh_pr1 the last panel spent 193 frames in behavior 3
 * before retirement. Allow it to finish even if the player leaves, and
 * put a hard upper bound on a stalled or interrupted animation. */
static long oso_grapple_finishing_panel(const char *level,unsigned long tick)
{
    OsoGrappleProgress *p=&oso_grapple_progress;
    if (!p->final_panel || p->ly!=6 || p->invalid || p->complete ||
        !level || _stricmp(level,"Bast_22")) return 0;
    if (!p->observed) {
        p->observed_at=tick;
        p->observed=1;
    }
    return tick-p->observed_at<360ul ? p->final_panel : 0;
}

static int oso_grapple_checkpoint_due(void)
{
    OsoGrappleProgress *p=&oso_grapple_progress;
    return p->waiting && !p->invalid && !p->saved && oso_grapple_world()==1;
}

static void oso_grapple_checkpoint_saved(void)
{
    if (oso_grapple_checkpoint_due()) oso_grapple_progress.saved=1;
}
#endif
