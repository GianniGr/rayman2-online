/* GameEng.c, in the director before oso_cinematic_hold.h. The chair owns
 * one native rider. Stage the other seats until the exit camera lets go. */
#ifndef OSO_CHAIR_ARRIVAL_H
#define OSO_CHAIR_ARRIVAL_H
#include "oso_seats.h"

/* Seat_11 idle trace, restricted to the canonical hero, VIM, support and
 * chair. After frames 1/2 the numbers identify same-step groups, NOT
 * deadlines. In particular 51:2->3 still has a passenger. The successful
 * launch at 184, landing at 243 and control release at 548 are distinct. */
typedef struct {
    unsigned frame;
    long id;
    int reflex;
    unsigned from, to;
} OsoChairEdge;
static const OsoChairEdge oso_chair_path[]={
    {1,1,1,1,14}, {1,44,0,1,4},
    {2,1,0,1,10}, {2,1,0,10,11}, {2,1,1,14,2},
    {75,51,0,1,4}, {75,1,1,2,14}, {75,1,0,11,10}, {75,51,0,4,2},
    {75,1,0,10,26}, {75,1,1,14,12}, {75,50,0,1,2},
    {172,44,0,4,2}, {176,50,0,2,3}, {178,51,0,2,3},
    {184,1,0,26,10}, {184,1,1,12,14}, {184,1,0,10,4},
    {184,1,1,14,5}, {184,1,0,4,27},
    {198,1,0,27,3}, {198,1,1,5,3},
    {243,1,0,3,41}, {243,1,1,3,1}, {243,1,0,41,2}, {243,1,1,1,4},
    {297,44,0,2,5}, {360,44,0,5,6}, {423,44,0,6,7}, {548,44,0,7,3}
};
enum { OSO_CHAIR_END=sizeof oso_chair_path/sizeof *oso_chair_path };

typedef struct {
    HIE_tdstSuperObject *main, *world, *camera, *support, *chair;
    unsigned next, age, stable;
    unsigned long frame;
    OsoStand floor;
} OsoChairArrival;
static OsoChairArrival oso_chair;

static void oso_chair_reset(void)
{
    oso_chair=(OsoChairArrival){0};
}

static int oso_chair_current(void)
{
    HIE_tdstSuperObject *rider=oso_chair.main;
    MS_tdxHandleToStandardGame st;
    if (!rider || rider!=g_stEngineStructure.g_hMainActor ||
        !gp_stDynamicWorld || oso_chair.world!=gp_stDynamicWorld ||
        !oso_visit_started || oso_cut || oso_outer || oso_entry_actor || oso_final_group ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Seat_11") ||
        !oso_director_host() || oso_scene_active() || oso_life_wiped() ||
        (oso_campaign_deaths()&1u)) return 0;
    /* A vacant P1 still owns the native script and template. */
    st=oso_std(rider);
    return st && !st->otObjectPersonalType && !st->otObjectFamilyType && !st->otObjectModelType &&
           st->ucHitPoints && st->ucHitPointsMax && (st->ucMiscFlags&GAM_C_Active) &&
           !(st->ucMiscFlags&(GAM_C_DesactivateAtAll|GAM_C_Always)) && !oso_hero_terminal(rider);
}

/* The shared cinematic bracket checks the borrowed guest, lease, world,
 * active roster, parent and terminal state again after that guest's AI. */
static int oso_chair_active(void)
{
    return oso_chair.chair && oso_chair_current();
}

/* Only pass validated director edges (clones already excluded). Retained
 * controller identities are for comparison only, including after removal. */
static void oso_chair_edge(void *actor,const OsoRule *r)
{
    OsoChairArrival *s=&oso_chair;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    const OsoChairEdge *e;
    if (r->actor!=1 && r->actor!=44 && r->actor!=50 && r->actor!=51) return;
    if (!s->next) {
        if (now!=1 || !actor || actor!=g_stEngineStructure.g_hMainActor ||
            !oso_director_map_equal(r->level,"Seat_11")) return;
        s->world=gp_stDynamicWorld;
        s->main=actor;
    }
    if (!actor || !oso_chair_current() || s->next==OSO_CHAIR_END ||
        !oso_director_map_equal(r->level,"Seat_11")) goto cancel;
    e=oso_chair_path+s->next;
    if (r->actor!=e->id || r->reflex!=e->reflex || r->from!=e->from || r->to!=e->to ||
        (e->frame<=2 && now!=e->frame) ||
        (s->next && ((e[-1].frame==e->frame)!=(s->frame==now)))) goto cancel;
    switch (e->id) {
    case 1:
        if (actor!=s->main || r->family || r->model) goto cancel;
        break;
    case 44:
        if (r->family!=28 || r->model!=35 || (s->camera && s->camera!=actor)) goto cancel;
        s->camera=actor;
        break;
    case 50:
        if (r->family!=30 || r->model!=39 || (s->support && s->support!=actor)) goto cancel;
        s->support=actor;
        break;
    case 51:
        if (r->family!=30 || r->model!=40 || s->chair!=actor) goto cancel;
        break;
    }
    s->frame=now;
    ++s->next;
    return;
cancel:
    oso_chair_reset();
}

/* Test the actual parent and MEC passenger link between traversals, not
 * during nested AI calls. A missing platform packet is not an unlink. */
static int oso_chair_riding(OsoChairArrival *s)
{
    HIE_tdstSuperObject *parent=s->main->hFatherDyn;
    DNM_tdstDynamics *dyn=oso_life_dyn(s->main);
    MS_tdxHandleToStandardGame st;
    if (!parent || parent==s->world || (s->chair && parent!=s->chair) ||
        !dyn || !DNM_M_bDynamicsIsComplexSize(dyn) || DNM_M_hDynamicsGetPlatformSO(dyn)!=parent ||
        !(st=oso_std(parent)) || st->otObjectPersonalType!=50 || st->otObjectFamilyType!=30 ||
        st->otObjectModelType!=40 || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll))) return 0;
    s->chair=parent;
    return 1;
}

#ifdef OSO_DEATH_HEALTH
/* Only for post-step observation of already-bound guest health. On the
 * mount step the next prepare has not pinned #51 yet; verify the link on
 * a copy so observing it cannot advance or repair the arrival. */
static HIE_tdstSuperObject *oso_chair_health_rider(void)
{
    OsoChairArrival check;
    unsigned group;
    if (!oso_chair.next || oso_chair.next>=OSO_CHAIR_END) return NULL;
    group=oso_chair_path[oso_chair.next-1].frame;
    if (group<2 || group>=184 || oso_chair_path[oso_chair.next].frame==group ||
        !oso_chair_current()) return NULL;
    check=oso_chair;
    return oso_chair_riding(&check) ? check.main : NULL;
}
#endif

/* Like the life adapter's stationary fallback, but also sample the native
 * template when P1 is vacant. Reallocation copies the CURRENT matrix, so a
 * historical takeoff point or an earlier safe sector cannot authorize it. */
static int oso_chair_floor(OsoChairArrival *s)
{
    OsoStand now;
    MTH3D_tdstVector check;
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(s->main);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport<2 || !table->p_stComport ||
        ai->p_stCurrentComport!=(AI_tdstComport *)table->p_stComport+1 ||
        !oso_reflex(s->main,4) || !SECT_hFatherSector || !oso_life_floor(s->main,&now) ||
        !now.tick || !now.sector) goto unsafe;
    check=now.pos;
    if (SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&check)!=now.sector) goto unsafe;
    if (!s->stable || s->floor.tick+1!=now.tick || s->floor.sector!=now.sector ||
        s->floor.hp!=now.hp || oso_cp_distance(s->floor.pos,now.pos)>.0025) {
        s->floor=now;
        s->stable=0;
    }
    s->floor.tick=now.tick;
    return ++s->stable>=12;
unsafe:
    s->stable=0;
    return 0;
}

/* DynamCopyClone can copy P1's platform handle into a late joiner even
 * though Always attaches the clone to the world. Only tolerate the exact
 * chair in this case. Never free a hierarchy link or disturb another ride. */
static int oso_chair_guest(HIE_tdstSuperObject *so,const OsoChairArrival *s)
{
    DNM_tdstDynamics *dyn=oso_life_dyn(so);
    return so->hFatherDyn==s->world && !HIE_fn_SO_bIsSuperimposed(so) &&
           dyn && !DNM_M_bDynamicsIsSwim(dyn) && !DNM_M_bDynamicsIsHanging(dyn) &&
           (!oso_rider_linked(dyn) || DNM_M_hDynamicsGetPlatformSO(dyn)==s->chair) &&
           !oso_has_interaction(so);
}

/* Always.c: after oso_actor_frame, before generic handoff and seats_apply.
 * While nonzero, clear/skip generic handoff and mask these ready bits. The
 * next allocation batch restores each refreshed guest's own HP and max. */
unsigned oso_chair_prepare(OsoSeats *native,const OsoSeatFrame *batch)
{
    OsoChairArrival *s=&oso_chair;
    unsigned group,live;
    if (!s->next) return 0;
    group=oso_chair_path[s->next-1].frame;
    if (!oso_chair_current() || native->hero!=s->main || native->local!=1 ||
        batch->session!=native->session || batch->revision!=native->revision ||
        batch->tick!=native->tick+1 || ++s->age>720 ||
        (s->next<OSO_CHAIR_END && oso_chair_path[s->next].frame==group)) goto done;
    if (group==1) return 0;
    if (group<184) {
        if (!oso_chair_riding(s)) goto done;
    } else if (!s->chair || s->main->hFatherDyn!=s->world ||
               oso_rider_linked(oso_life_dyn(s->main))) goto done;
    if (group<243 || !oso_chair_floor(s) || s->next!=OSO_CHAIR_END) return 14u;

    live=oso_campaign_live(1) & batch->ready & ~batch->dead;
    for (unsigned i=1;i<4;i++) {
        HIE_tdstSuperObject *so=native->slot[i].actor;
        MS_tdxHandleToStandardGame st;
        if (!(live&(1u<<i)) || !so || so==s->main || so!=oso_player_actor(i+1) ||
            !batch->lease[i] || batch->lease[i]!=oso_actor_generation(i+1) ||
            !oso_chair_guest(so,s) || !(st=oso_std(so)) || !st->ucHitPointsMax ||
            !(st->ucMiscFlags&GAM_C_Always))
            continue;
        oso_seat_refresh(native,i,st->ucHitPoints,st->ucHitPointsMax);
    }
done:
    oso_chair_reset();
    return 0;
}
#endif
