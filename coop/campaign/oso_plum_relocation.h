/* Plum_10 PC. The two XAP actors share both rules AND #251's latch.
 * The DS1 actors neither test that latch nor disable themselves. These
 * immediate trees have no continuations. See campaign.plum_relocation_profiles. */
#ifndef OSO_PLUM_RELOCATION_H
#define OSO_PLUM_RELOCATION_H

enum { PR_RAY=-1, PR_I10=-2, PR_R14=-3 };
static const OsoFadeNode oso_pr_back[]={
    {1,0,0},{2,1,0},{3,1,6},{4,3,3},{5,23,PR_RAY},{4,13,0x40400000},
    {3,2,12},{4,23,251},{4,11,0},{1,0,8},
    {2,4,200},{3,23,PR_RAY},{3,2,12},{4,23,248},{4,9,0},
    {2,4,174},{3,12,17},{3,12,1},{0,8,0}
};
static const OsoFadeNode oso_pr_out[]={
    {1,0,0},{2,1,0},{3,1,6},{4,3,3},{5,23,PR_RAY},{4,13,0x40400000},
    {3,1,2},{4,2,12},{5,23,251},{5,11,0},{1,0,8},
    {2,2,11},{3,2,12},{4,23,251},{4,11,0},{3,12,1},
    {2,4,200},{3,23,PR_RAY},{3,2,12},{4,23,247},{4,9,0},
    {2,2,24},{3,23,PR_RAY},{3,4,433},{4,16,0},{5,13,0x3f800000},{5,13,0},{5,13,0},
    {2,4,174},{3,12,17},{3,12,1},{0,8,0}
};
static const OsoFadeNode oso_pr_upper[]={
    {1,0,0},{2,1,6},{3,3,3},{4,23,PR_RAY},{3,13,0x40800000},{1,0,8},
    {2,4,200},{3,23,PR_RAY},{3,2,12},{4,23,69},{4,9,0},{0,8,0}
};
static const OsoFadeNode oso_pr_lower[]={
    {1,0,0},{2,1,6},{3,3,3},{4,23,PR_RAY},{3,13,0x40800000},{1,0,8},
    {2,2,24},{3,23,PR_RAY},{3,4,161},{4,2,20},{5,2,12},{6,23,214},{6,9,1},
    {2,4,200},{3,23,PR_RAY},{3,2,12},{4,23,247},{4,9,0},{0,8,0}
};
static const OsoFadeNode oso_pr_appear[]={
    {1,0,0},{2,1,6},{3,3,3},{4,23,PR_RAY},{3,13,0x41200000},{1,0,8},
    {2,2,11},{3,2,12},{4,23,PR_RAY},{4,11,8},{3,12,2},
    {2,4,67},{3,23,PR_RAY},{3,28,PR_I10},{2,4,68},{3,23,PR_RAY},{3,28,PR_R14},
    {2,4,139},{3,0,11},{0,8,0}
};
static const OsoFadeNode oso_pr_switch[]={
    {1,0,4},{2,1,10},{3,0,11},{3,12,1},{3,11,0},{1,0,8},
    {2,4,174},{3,12,28},{3,12,1},{1,0,9},{2,0,1},{3,11,1},{2,0,8},
    {3,4,174},{4,12,28},{4,12,0},{0,8,0}
};
typedef struct { int uid,family,model; const char *name; } OsoPrActor;
static const OsoPrActor oso_pr_actors[]={
    {69,24,29,"YAL_CHR_inter_I1"},{214,30,39,"ALG_CHR_CheckP_I2"},
    {247,38,60,"XAP_Apparition_I1"},{248,38,60,"XAP_Apparition_I3"},
    {249,38,60,"XAP_Apparition_I2"},{250,38,61,"XAP_Plum_teleport_I2"},
    {251,38,61,"XAP_Plum_teleport_I1"},{253,38,62,"DS1_Plum_Teleport2_I1"},
    {254,38,63,"DS1_Plum_Teleport3_I1"}
};

typedef struct {
    OsoFade who;
    DNM_tdstDynamics *dyn;
    AI_tdstMind *mind;
} OsoPrSeat;
typedef struct {
    OsoPrSeat members[4];
    unsigned seat,others;
    unsigned long start;
    int from,to;
    HIE_tdstSuperObject *anchor;
    MTH3D_tdstVector position,last;
} OsoPrArrival;
typedef struct OsoPrRun {
    OsoPrArrival trip;
    AI_tdstNodeInterpret *copy;
    const OsoFadeNode *spec;
    unsigned long frame;
    unsigned rule;
    int next,sampled,moving,arrived,failed;
} OsoPrRun;
static OsoPrArrival oso_pr;
OsoPrRun *oso_pr_run;

/* #223 -> $02 drops the party above #143. Native P1 waits in I1/I46
 * with R14 while the fruit is disabled. A gathered clone retains its old
 * movement state and otherwise falls straight through the absent platform. */
typedef struct {
    OsoPrSeat members[4];
    unsigned long link,frame;
    long submap;
    unsigned mask,riders,delivered;
    HIE_tdstSuperObject *fruit,*sector;
    int pending,entered,template_only;
} OsoPrDescent;
static OsoPrDescent oso_pr_drop;

void oso_pr_reset(void)
{
    if (oso_pr_run) oso_pr_run->failed=1;
    oso_pr=(OsoPrArrival){0};
    oso_pr_drop=(OsoPrDescent){0};
}

/* Referenced positions remain legitimate even if the one-shot apparition
 * has retired. Only the executing controller must be active. */
static HIE_tdstSuperObject *oso_pr_actor(int uid)
{
    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*so,*found=NULL;
    static const OsoPrActor fruit={119,14,15,"YAL_BNT_ThePrune_I3"};
    const OsoPrActor *p=uid==fruit.uid ? &fruit : NULL;
    const char *name;
    unsigned i;
    for (i=0;i<sizeof oso_pr_actors/sizeof *oso_pr_actors;i++)
        if (oso_pr_actors[i].uid==uid) p=oso_pr_actors+i;
    if (!p || !(name=fn_szFindPersonalTypeNameOfPersonalType(uid-1)) || strcmp(name,p->name)) return NULL;
    for (i=0;i<2;i++) if (roots[i])
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType!=uid-1) continue;
            if (found || st->h_SuperObject!=so || so->hFatherDyn!=roots[i] ||
                st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
                (st->ucMiscFlags&GAM_C_Always) || !so->hGlobalMatrix) return NULL;
            found=so;
        }
    return found;
}

static int oso_pr_ready(void)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st=oso_std(main);
    return oso_col_ready() && oso_fr_permitted() && gp_stDynamicWorld &&
        st && st->h_SuperObject==main && !st->otObjectPersonalType && !st->otObjectFamilyType &&
        !st->otObjectModelType && !(st->ucMiscFlags&GAM_C_Always);
}

static int oso_pr_body(OsoPrSeat *b,unsigned seat,int bind)
{
    OsoFade *s=&b->who;
    AI_tdstMind *m,*base;
    AI_tdstDsgVarInfo *v;
    DNM_tdstDynamics *dyn;
    unsigned i;
    if (bind) {
        s->world=gp_stDynamicWorld;
        s->main=g_stEngineStructure.g_hMainActor;
        s->submap=g_stEngineStructure.lSubMapNumber;
        if (!oso_fade_body(s,seat,oso_campaign_live(1)&~oso_fresh_clones(),1)) return 0;
    }
    if (s->seat!=seat || s->submap!=g_stEngineStructure.lSubMapNumber || !oso_eco_live(s) ||
        !(dyn=oso_life_dyn(s->hero)) || !s->hero->hLocalMatrix ||
        HIE_fn_SO_bIsSuperimposed(s->hero) || !(m=oso_fade_mind(s->recipient)) ||
        !(base=oso_fade_mind(HIE_fn_hGetSuperObjectObject(s->main))) ||
        !oso_col_table(m->p_stIntelligence,46) || !oso_col_table(m->p_stReflex,16) ||
        oso_col_table(m->p_stIntelligence,46)!=oso_col_table(base->p_stIntelligence,46) ||
        oso_col_table(m->p_stReflex,16)!=oso_col_table(base->p_stReflex,16) ||
        s->vars==m->p_stDsgMem->p_cDsgMemBufferInit) return 0;
    v=(*m->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo+8;
    if (v->ulOffsetInDsgMem!=28 || v->eDsgVarTypeId!=5 || v->eSaveType) return 0;
    for (i=1;i<=4;i++) if (i!=seat) {
        HIE_tdstSuperObject *other=i==1 ? s->main : oso_player_actor(i);
        AI_tdstMind *peer;
        if (!other || !oso_std(other)) continue;
        peer=oso_fade_mind(HIE_fn_hGetSuperObjectObject(other));
        if (dyn==oso_life_dyn(other) || (peer && (peer->p_stIntelligence==m->p_stIntelligence ||
            peer->p_stReflex==m->p_stReflex || (peer->p_stDsgMem &&
            (s->vars==peer->p_stDsgMem->p_cDsgMemBuffer ||
             s->vars==peer->p_stDsgMem->p_cDsgMemBufferInit))))) return 0;
    }
    if (bind) { b->dyn=dyn; b->mind=m; }
    return b->dyn==dyn && b->mind==m;
}

#ifdef OSO_DIRECTOR_H
/* The airborne exception is for an ordinary passenger on the fixed #119
 * only. Parent-only staging, forced links and other prunes do not qualify. */
static HIE_tdstSuperObject *oso_pr_fruit(OsoPrSeat *b)
{
    HIE_tdstSuperObject *fruit=oso_live_support(b->who.seat),*hero=b->who.hero;
    MS_tdxHandleToStandardGame st;
    DNM_tdstDynamics *dyn=b->dyn;
    if (!fruit || fruit!=oso_pr_actor(119) || fruit->hFatherDyn!=gp_stDynamicWorld ||
        HIE_fn_SO_bIsSuperimposed(fruit) || !(st=oso_std(fruit)) ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !fn_ucStandardGameGetPlatFormType(st) || !GAM_fn_hGetCurrentSector(hero) ||
        oso_has_interaction(hero) || oso_reflex(hero,14) || !MEC_fn_bIsBaseMechanic(dyn) ||
        DNM_M_bDynamicsIsLockPlatform(dyn) || DNM_M_bDynamicsIsPlatformCrash(dyn) ||
        !DNM_M_bDynamicsIsOnGround(dyn) || DNM_M_bDynamicsIsSwim(dyn) ||
        DNM_M_bDynamicsIsHanging(dyn)) return NULL;
    return fruit;
}

/* Basic always reinitializes the fixed Ray, even with no living P1.
 * Bind it only as a read-only reference for the native arrival/wait.
 * A failed live-body check must never demote P1 to this path. */
static int oso_pr_template(OsoPrSeat *b,unsigned long socket,int bind)
{
    OsoFade *s=&b->who;
    HIE_tdstSuperObject *h=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st=oso_std(h);
    AI_tdstMind *m;
    AI_tdstComport *intel;
    DNM_tdstDynamics *dyn;
    if (!st || st->h_SuperObject!=h || h->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        !h->hGlobalMatrix || !h->hLocalMatrix || !st->ucHitPointsMax ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        HIE_fn_SO_bIsSuperimposed(h) || !(dyn=oso_life_dyn(h)) ||
        !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(h))) ||
        !(intel=oso_col_table(m->p_stIntelligence,46)) || !oso_col_table(m->p_stReflex,16) ||
        (m->p_stIntelligence->p_stCurrentComport!=intel &&
         m->p_stIntelligence->p_stCurrentComport!=intel+45) ||
        (oso_fresh_clones()&1)) return 0;
    if (socket) {
        /* The Plum_10 -> plum_10 life restart can clear the committed
         * death bit after this callback. Never follow a revived body. */
        if ((bind && !(oso_dead_mask()&1)) || st->ucHitPoints || oso_player_actor(1)!=h ||
            !oso_owner_id(0) || !oso_actor_generation(1)) return 0;
    } else if ((oso_active_roster()&1) || oso_player_actor(1) || oso_actor_generation(1)) return 0;
    if (bind) {
        s->world=gp_stDynamicWorld;
        s->hero=h;
        s->standard=st;
        s->connection=socket;
        s->owner=oso_owner_id(0);
        s->lease=oso_actor_generation(1);
        b->mind=m;
        b->dyn=dyn;
    }
    return s->world==gp_stDynamicWorld && s->hero==h && s->standard==st &&
        s->connection==socket && s->owner==oso_owner_id(0) && s->lease==oso_actor_generation(1) &&
        b->mind==m && b->dyn==dyn;
}
#endif

/* Inside the accepted Basic.c callback, before the ECO evaluation unwinds.
 * A matching position alone, a map request or an ordinary GATHER cannot arm. */
static void oso_pr_link(void *source)
{
    OsoEcoRun *r=oso_eco_run;
    oso_pr_drop=(OsoPrDescent){0};
    if (!r || !r->consumed || r->failed || r->phase!=4 || r->rule!=3 ||
        !r->pin || !r->pin->profile || r->pin->profile->uid!=223 ||
        r->pin->who.main!=source || source!=g_stEngineStructure.g_hMainActor ||
        !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Plum_10")) return;
    /* Basic.c looks up the $02 matrix even on an unnumbered cold visit.
     * fn_vSetLevelName preserves zero in that case. Use the pre-link pin. */
    oso_pr_drop.submap=r->pin->who.submap ? 0x20000 : 0;
    if (g_stEngineStructure.lSubMapNumber!=oso_pr_drop.submap) return;
    oso_pr_drop.pending=1;
    oso_pr_drop.link=g_stEngineStructure.stEngineTimer.ulTrameNumber;
#ifdef OSO_DIRECTOR_H
    /* Bind while the authorized pin still exists. Do not detach anybody
     * during traversal. The life clock can restart on the map case change. */
    OsoPrDescent *d=&oso_pr_drop;
    OsoFade *s=&r->pin->who;
    unsigned seat=s->seat;
    unsigned long sockets[4];
    if (!seat || seat>4 || !oso_eco_running || r->frame!=d->link || r->pin->route!=3 ||
        !oso_eco_live(s) || !oso_eco_receipt(r->pin) || !oso_fr_snapshot(sockets) ||
        !s->connection || s->connection!=sockets[seat-1] ||
        !(d->sector=GAM_fn_hGetCurrentSector(s->main)) || !(d->fruit=oso_pr_actor(119))) return;
    d->template_only=!sockets[0] || (oso_dead_mask()&1);
    if (d->template_only) {
        if (!oso_pr_template(d->members,sockets[0],1)) return;
    } else if (!oso_pr_body(d->members,1,1)) return;
    d->members->who.connection=sockets[0];
    /* The pin earns the link; each passenger earns its own detachment.
     * Basic already handles P1. Never infer support from the pin or parent. */
    for (unsigned i=1;i<4;i++) {
        OsoPrSeat *b=d->members+i;
        if (!sockets[i] || !oso_pr_body(b,i+1,1) || oso_pr_fruit(b)!=d->fruit) continue;
        b->who.connection=sockets[i];
        d->riders|=1u<<i;
    }
#endif
}

static const MTH3D_tdstVector oso_pr_destination={126.33069f,-133.98584f,-100.25005f};

static int oso_pr_at_link(OsoPrSeat *b)
{
    HIE_tdstSuperObject *h=b->who.hero;
    return h->hFatherDyn==gp_stDynamicWorld && !oso_rider_linked(b->dyn) &&
        !oso_has_interaction(h) && oso_cp_distance(oso_pr_destination,
            *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(h)))<.0001;
}

#ifdef OSO_DIRECTOR_H
/* Check the actual Basic destination before normal placement could hide
 * a displaced main. A guest needs the native R14 wait for descent. */
static int oso_pr_air_arrival(const float xyz[3])
{
    OsoPrDescent *d=&oso_pr_drop;
    OsoPrSeat *main=d->members;
    MTH3D_tdstVector *pos;
    if (!d->pending || !d->riders || d->link!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        d->submap!=g_stEngineStructure.lSubMapNumber ||
        !oso_pr_ready() || oso_fade_paused() || !gp_stDynamicWorld->hGlobalMatrix ||
        (d->template_only ? !oso_pr_template(main,main->who.connection,0) : !oso_pr_body(main,1,0)) ||
        !oso_pr_at_link(main) || !oso_reflex(main->who.hero,14) ||
        !SECT_hFatherSector || GAM_fn_hGetCurrentSector(main->who.hero)!=d->sector) return 0;
    pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(main->who.hero));
    return oso_cp_distance(oso_pr_destination,*pos)==0 &&
        pos->xX==xyz[0] && pos->xY==xyz[1] && pos->xZ==xyz[2] &&
        SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,pos)==d->sector;
}

static int oso_pr_air_rider(unsigned seat,HIE_tdstSuperObject *hero,const float xyz[3])
{
    OsoPrDescent *d=&oso_pr_drop;
    unsigned long sockets[4];
    if (seat<2 || seat>4 || !(d->riders&(1u<<(seat-1))) || !oso_pr_air_arrival(xyz)) return 0;
    OsoPrSeat *b=d->members+seat-1;
    d->riders&=~(1u<<(seat-1));
    if (hero!=b->who.hero || !oso_pr_body(b,seat,0) || oso_pr_fruit(b)!=d->fruit ||
        !oso_fr_snapshot(sockets) || sockets[0]!=d->members->who.connection ||
        sockets[seat-1]!=b->who.connection) return 0;
    if (!oso_release_rider(hero,b->dyn) || !oso_view_place(hero,xyz) ||
        GAM_fn_hGetCurrentSector(hero)!=d->sector || !oso_pr_at_link(b)) return 0;
    d->delivered|=1u<<(seat-1);
    return 1;
}
#endif

static void oso_pr_placed(unsigned placed)
{
    OsoPrDescent *d=&oso_pr_drop;
    unsigned long sockets[4];
    if (!d->pending) return;
    d->pending=0;
    if (!(placed&14) || (!(placed&1) && !d->template_only) ||
        d->link!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        g_stEngineStructure.lSubMapNumber!=d->submap || !oso_pr_ready() || !oso_fr_snapshot(sockets)) return;
#ifdef OSO_DIRECTOR_H
    if (d->template_only && ((placed&1) || !(placed&d->delivered) ||
        !oso_pr_template(d->members,sockets[0],0) || !oso_pr_at_link(d->members))) return;
#endif
    for (unsigned i=d->template_only ? 1 : 0;i<4;i++) {
        OsoPrSeat *b=d->members+i;
        int bound=(d->delivered&(1u<<i))!=0;
        if (!(placed&(1u<<i)) || !sockets[i] || (bound && sockets[i]!=b->who.connection) ||
            !oso_pr_body(b,i+1,!bound) || !oso_pr_at_link(b)) {
            if (!i) return;
            continue;
        }
        b->who.connection=sockets[i];
        d->mask|=1u<<i;
    }
}

/* Decide once before hierarchy traversal so guest ordering cannot stagger
 * the release. Stop on the first frame after P1 leaves the native wait.
 * Never write an actor, take platform ownership or choose a landing. */
static void oso_pr_descent_tick(void)
{
    OsoPrDescent *d=&oso_pr_drop;
    unsigned long sockets[4],now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    AI_tdstMind *m;
    AI_tdstComport *intel,*reflex;
    if (!d->mask) return;
    if (now-d->link>180 || !oso_pr_ready() || oso_fade_paused() || !oso_fr_snapshot(sockets)) goto end;
#ifdef OSO_DIRECTOR_H
    if (d->template_only && (!oso_pr_template(d->members,sockets[0],0) ||
        d->submap!=g_stEngineStructure.lSubMapNumber || !oso_pr_at_link(d->members) ||
        GAM_fn_hGetCurrentSector(d->members->who.hero)!=d->sector)) goto end;
#endif
    for (unsigned i=0;i<4;i++) if (d->mask&(1u<<i)) {
        OsoPrSeat *b=d->members+i;
        if (sockets[i]!=b->who.connection || !oso_pr_body(b,i+1,0) || !oso_pr_at_link(b)) {
            if (!i) goto end;
            d->mask&=~(1u<<i);
        }
    }
    if (!(d->mask&14)) goto end;
    m=d->members[0].mind;
    intel=oso_col_table(m->p_stIntelligence,46);
    reflex=oso_col_table(m->p_stReflex,16);
    if (m->p_stReflex->p_stCurrentComport!=reflex+13) goto end;
    if (m->p_stIntelligence->p_stCurrentComport==intel+45) d->entered=1;
    else if (d->entered || m->p_stIntelligence->p_stCurrentComport!=intel || now-d->link>30) goto end;
    d->frame=now;
    return;
end:
    *d=(OsoPrDescent){0};
}

/* Actor-enter/leave still consume the seat's own pad and movement journal.
 * Only the ordinary character simulation is held, never the main actor. */
static int oso_pr_held(HIE_tdstSuperObject *actor)
{
    OsoPrDescent *d=&oso_pr_drop;
    if (!d->mask || d->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber) return 0;
    for (unsigned i=1;i<4;i++) if ((d->mask&(1u<<i)) && actor==d->members[i].who.hero)
        return oso_pr_body(d->members+i,i+1,0) && oso_pr_at_link(d->members+i);
    return 0;
}

static OsoPrSeat *oso_pr_owner(OsoPrArrival *t) { return &t->members[t->seat-1]; }

static int oso_pr_current(OsoPrArrival *t)
{
    return t->seat && !oso_fade_paused() && oso_pr_ready() && oso_pr_body(oso_pr_owner(t),t->seat,0) &&
        oso_fade_connected(&oso_pr_owner(t)->who);
}

/* Compare every operand including relocated literals, table targets and
 * the terminator. Populate only a private immediate copy, never the model. */
static int oso_pr_shape(AI_tdstNodeInterpret *n,const OsoFadeNode *spec,OsoPrSeat *b,
                        AI_tdstNodeInterpret *copy)
{
    unsigned i;
    if (!n) return 0;
    for (i=0;i<32;i++,n++,spec++) {
        if (n->ucDepth!=spec->depth || n->eType!=spec->type) return 0;
        if (copy) { copy[i]=*n; copy[i].uwNodeToSkip=0; }
        if (spec->type==23) {
            HIE_tdstSuperObject *target=spec->arg==PR_RAY ? b->who.main : oso_pr_actor(spec->arg);
            if (!target || n->uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(target)) return 0;
            if (copy && spec->arg==PR_RAY) copy[i].uParam.p_stEngObjValue=b->who.recipient;
        } else if (spec->type==28) {
            AI_tdstComport *expected=spec->arg==PR_I10 ?
                oso_col_table(b->mind->p_stIntelligence,46)+9 : oso_col_table(b->mind->p_stReflex,16)+13;
            if (n->uParam.pComport!=expected) return 0;
        } else if (n->uParam.lValue!=spec->arg) return 0;
        if (!spec->depth) return 1;
    }
    return 0;
}

static char *oso_pr_flag(HIE_tdstSuperObject *so)
{
    AI_tdstMind *m=so ? oso_fade_mind(HIE_fn_hGetSuperObjectObject(so)) : NULL;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    if (!m || !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer || mem->p_cDsgMemBufferInit ||
        !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=1 ||
        model->ulSize!=1 || !(v=model->p_stDsgVarInfo) || v->ulOffsetInDsgMem ||
        v->eDsgVarTypeId || v->eSaveType) return NULL;
    return mem->p_cDsgMemBuffer;
}

static int oso_pr_context(OsoPrRun *r,void *actor)
{
    OsoFade *s=&oso_pr_owner(&r->trip)->who;
    return !r->failed && s->actor==actor && s->ai==g_p_stIntelligence &&
        s->ai->p_stCurrentComport==s->table && r->rule==g_ucNRule && !ucIsInSchedule &&
        !g_ucIsInMacro && r->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

/* F3 result after native argument evaluation. No second expression evaluation. */
void oso_pr_sample(void *actor,void *origin,void *target,void *next,float distance)
{
    OsoPrRun *r=oso_pr_run;
    OsoFade *s=&oso_pr_owner(&r->trip)->who;
    int xap=r->spec==oso_pr_back || r->spec==oso_pr_out;
    float limit=xap ? 3.0f : r->spec==oso_pr_appear ? 10.0f : 4.0f;
    if (r->sampled || !oso_pr_context(r,actor) || origin!=actor || target!=s->hero ||
        next!=r->copy+(xap ? 5 : 4) || !(distance>=0 && distance<limit)) r->failed=1;
    else r->sampled=1;
}

/* Intell.c command boundaries. The native IF (including #251.d0) is
 * authoritative. The next depth-2 command must belong to this same IF. */
int oso_pr_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoPrRun *r=oso_pr_run;
    int i=r->next;
    if (!oso_pr_context(r,actor) || !r->spec[i].depth || node!=r->copy+i ||
        (i && (!r->sampled || !oso_pr_current(&r->trip) || (r->moving && !r->arrived)))) {
        r->failed=1;
        return 0;
    }
    if (!i) i=(r->spec==oso_pr_out ? 11 : r->spec==oso_pr_back ? 10 : 6);
    else do { i++; } while (r->spec[i].depth>2);
    r->next=i;
    return 1;
}

/* Bracket the real P200 dynamics call. The evaluated vector, destination
 * matrix and the moved hero must agree. Merely seeing an IF is insufficient. */
int oso_pr_move(void *actor,void *hero,void *next,void *dyn,void *vector,int after)
{
    OsoPrRun *r=oso_pr_run;
    OsoPrArrival *t=&r->trip;
    OsoPrSeat *b=oso_pr_owner(t);
    MTH3D_tdstVector *pos=vector;
    int end=r->spec==oso_pr_out ? 21 : r->spec==oso_pr_back ? 15 :
            r->spec==oso_pr_upper ? 11 : 18;
    if (!oso_pr_context(r,actor) || !r->sampled || r->moving!=after || r->arrived ||
        r->spec==oso_pr_appear || r->next!=end || next!=r->copy+end || hero!=b->who.hero ||
        dyn!=b->dyn || !oso_pr_current(t) || !oso_stand_valid(pos) ||
        oso_pr_actor(t->to)!=t->anchor || !t->anchor ||
        oso_cp_distance(*pos,*POS_fn_p_stGetTranslationVector(
            HIE_fn_hGetSuperObjectGlobalMatrix(t->anchor)))!=0) goto fail;
    if (!after) {
        r->moving=1;
        t->position=t->last=*pos;
    } else {
        if (oso_cp_distance(t->position,*pos)!=0 || oso_cp_distance(*pos,
            *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(b->who.hero)))!=0)
            goto fail;
        r->arrived=1;
    }
    return 1;
fail:
    r->failed=1;
    return 0;
}

static int oso_pr_select(OsoPrRun *r,HIE_tdstSuperObject *actor)
{
    OsoPrArrival *t=&r->trip;
    unsigned i;
    unsigned long sockets[4];
    float best=MTH_C_InfinitPlus;
    for (i=1;i<=4;i++) {
        OsoPrSeat *b=t->members+i-1;
        float square;
        if (!oso_pr_body(b,i,1)) continue;
        t->others|=1u<<(i-1);
        if (oso_pr.seat && oso_pr.seat!=i) continue;
        square=oso_morb_square(actor,b->who.hero);
        if (square>=0 && square<best) { best=square; t->seat=i; }
    }
    if (!t->seat || best>(t->from<=249 ? 100 : t->from<=251 ? 9 : 16) ||
        !oso_fr_snapshot(sockets)) return 0;
    for (i=0;i<4;i++) t->members[i].who.connection=sockets[i];
    t->others&=~(1u<<(t->seat-1));
    return oso_pr_current(t) && (!oso_pr.seat || oso_pr_current(&oso_pr));
}

int oso_pr_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int start)
{
    MS_tdxHandleToStandardGame st=oso_std(actor);
    AI_tdstNodeInterpret copy[32];
    AI_tdstMind *m;
    AI_tdstComport *c;
    OsoPrRun run={0};
    OsoPrArrival *t=&run.trip;
    OsoPrSeat *b;
    const char *opt,*dir;
    int uid,pair,appear;
    if (!st || st->otObjectPersonalType<246 || st->otObjectPersonalType>253 ||
        st->otObjectPersonalType==251 || oso_seat() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Plum_10")) return 0;
    opt=getenv("OSO_CAMPAIGN"); dir=getenv("OSO_DIR");
    if (!opt || strcmp(opt,"1") || !dir || !*dir) return 0;
    uid=(int)st->otObjectPersonalType+1;
    t->from=uid;
    appear=uid<=249;
    pair=uid==250 || uid==251;
    /* Standalone apparitions (including normal ECO arrivals) retain native
     * behavior. #249 is NOT a P200 target; after #253 it still needs <10. */
    if (appear && (!oso_pr.seat || oso_collect || (uid!=oso_pr.to &&
        !(uid==249 && oso_pr.to==69)))) return 0;
    if (oso_pr_run) { oso_pr_run->failed=1; return -1; }
    if (!start || oso_fade_paused() || !oso_pr_ready() || !tree || !ai || ai!=g_p_stIntelligence ||
        g_ucIsInMacro || ucIsInSchedule || !g_ucNRule || g_ucNRule>(pair ? 2 : 1) ||
        actor!=oso_pr_actor(uid) || actor->hFatherDyn!=gp_stDynamicWorld ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(actor))) || m->p_stReflex ||
        ai!=m->p_stIntelligence || ai->p_stCurrentSchedule || !(c=oso_col_table(ai,1)) ||
        c!=ai->p_stCurrentComport || c->p_stSchedule || c->ucNbRules!=(pair ? 2 : 1) ||
        !c->p_stRules || tree!=c->p_stRules[g_ucNRule-1].p_stNodeInterpret ||
        !oso_pr_select(&run,actor)) return -1;
    b=oso_pr_owner(t);
    b->who.actor=actor; b->who.ai=ai; b->who.table=c;
    if (pair) {
        char *flag=oso_pr_flag(oso_pr_actor(251)),*own=oso_pr_flag(actor);
        if (!flag || !own || (uid==250 && own==flag) ||
            !oso_pr_shape(c->p_stRules[0].p_stNodeInterpret,oso_pr_back,b,NULL) ||
            !oso_pr_shape(c->p_stRules[1].p_stNodeInterpret,oso_pr_out,b,NULL)) return -1;
    }
    run.rule=g_ucNRule;
    run.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    run.copy=copy;
    run.spec=appear ? oso_pr_appear : pair ? (run.rule==1 ? oso_pr_back : oso_pr_out) :
             uid==253 ? oso_pr_upper : oso_pr_lower;
    if (!oso_pr_shape(tree,run.spec,b,copy)) return -1;
    if (!appear) {
        t->to=run.spec==oso_pr_back ? 248 : uid==253 ? 69 : 247;
        if (!(t->anchor=oso_pr_actor(t->to))) return -1;
    }
    oso_pr_run=&run;
    fn_p_stIntelligenceEvalTreeEngine(actor,copy,value);
    oso_pr_run=NULL;
    if (run.failed) return -1;
    if (run.arrived && !run.spec[run.next].depth && oso_pr_current(t) &&
        (!pair || (st->ulCustomBits&GAM_C_CustBitNoAI))) {
        t->start=oso_sim;
        oso_pr=*t;
        oso_ai_observe(actor,run.rule,"PLUM_POSITION_SEAT",t->seat);
    }
    return 1;
}

/* #253 points at the real CHR_inter, not #249. On its If8 only, let
 * the arrived guest take the SAME native ZDD test after a P1 miss. */
void *oso_pr_zone(void *actor,void *first,void *second,unsigned zone,void *next)
{
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    OsoPrSeat *b;
    HIE_tdstSuperObject *target;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    if (oso_pr.from!=253 || oso_pr.seat<=1 || actor!=oso_pr.anchor || first!=actor || zone!=1 ||
        second!=g_stEngineStructure.g_hMainActor || actor!=oso_pr_actor(69) ||
        !oso_pr_current(&oso_pr) || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule) return NULL;
    b=oso_pr_owner(&oso_pr);
    m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(oso_pr.anchor));
    if (!m || m->p_stIntelligence!=g_p_stIntelligence || !(c=oso_col_table(m->p_stIntelligence,2)) ||
        m->p_stIntelligence->p_stCurrentComport!=c+1 || c[1].ucNbRules!=1 || c[1].p_stSchedule ||
        !c[1].p_stRules || !(n=c[1].p_stRules->p_stNodeInterpret) || next!=n+5 ||
        !oso_pr_shape(n,oso_pr_switch,b,NULL) || !(mem=m->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || !mem->p_cDsgMemBufferInit || !mem->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=2 || model->ulSize!=sizeof target+1 ||
        !(v=model->p_stDsgVarInfo) || v->ulOffsetInDsgMem || v->eDsgVarTypeId!=9 || v->eSaveType ||
        v[1].ulOffsetInDsgMem!=sizeof target || v[1].eDsgVarTypeId || v[1].eSaveType) return NULL;
    memcpy(&target,mem->p_cDsgMemBuffer,sizeof target);
    return target==second && !memcmp(&target,mem->p_cDsgMemBufferInit,sizeof target) ?
        b->who.hero : NULL;
}

/* Authenticate the landing area, not just a later safe point on this map.
 * The #69 drop can enter the adjoining #249 volume; the other two anchors
 * are the apparition controllers themselves. */
static int oso_pr_near(OsoPrArrival *t,MTH3D_tdstVector pos)
{
    HIE_tdstSuperObject *lower;
    if (oso_cp_distance(t->position,pos)<100) return 1;
    return t->to==69 && (lower=oso_pr_actor(249)) && oso_cp_distance(pos,
        *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(lower)))<100;
}

/* #143 I5/M1 writes literal Ray.d10=0 while riding. Normally d22 then
 * releases that gate on the first non-child step. A party gather can
 * remove the fruit's sector before it ever gets that step. Sample its
 * ownership before detaching, after the socket and body checks above. */
static int oso_pr_prune_gate(OsoPrArrival *t)
{
    OsoPrSeat *b=t->members;
    HIE_tdstSuperObject *fruit;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstComport *table;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    const char *name;
    if (t->from!=250 || t->to!=247 || t->seat<=1 || b->who.hero!=b->who.main ||
        !(fruit=oso_live_support(1)) || fruit!=b->who.hero->hFatherDyn ||
        fruit->hFatherDyn!=gp_stDynamicWorld || !(st=oso_std(fruit)) ||
        st->h_SuperObject!=fruit || st->otObjectPersonalType!=142 ||
        st->otObjectFamilyType!=14 || st->otObjectModelType!=15 ||
        !(name=fn_szFindPersonalTypeNameOfPersonalType(142)) || strcmp(name,"YAL_BNT_ThePrune_I4") ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) || st->ulLastTrame!=GAM_g_ulEngineTrameNumber ||
        !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(fruit))) ||
        !(table=oso_col_table(m->p_stIntelligence,10)) || m->p_stIntelligence->p_stCurrentComport!=table+4 ||
        !(table=oso_col_table(m->p_stReflex,8)) || m->p_stReflex->p_stCurrentComport!=table+4 ||
        !(mem=m->p_stDsgMem) || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=34 || model->ulSize!=143 || !(v=model->p_stDsgVarInfo) ||
        v[22].ulOffsetInDsgMem!=139 || v[22].eDsgVarTypeId || v[22].eSaveType ||
        !mem->p_cDsgMemBuffer || mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit ||
        mem->p_cDsgMemBuffer[139]!=1) return 0;
    v=(*b->mind->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo+10;
    return v->ulOffsetInDsgMem==518 && !v->eDsgVarTypeId && !v->eSaveType && !b->who.vars[518];
}

/* After traversal, life and checkpoint. Never count the warp tick's ground
 * report. Require uninterrupted travel, the current verified floor AND a
 * post-arrival walking/stationary support history in that very sector. */
static void oso_pr_flush(void)
{
    OsoPrArrival *t=&oso_pr;
    OsoPrSeat *b;
    MTH3D_tdstVector pos;
    OsoStand now,*support;
    unsigned long sockets[4];
    unsigned i,placed=0;
    if (!t->seat) return;
    if (!oso_pr_ready() || oso_sim-t->start>300 || !oso_fr_snapshot(sockets)) goto done;
    for (i=0;i<4;i++) {
        OsoPrSeat *member=t->members+i;
        if (!(t->others&(1u<<i)) && t->seat!=i+1) continue;
        if (!sockets[i] || member->who.connection!=sockets[i] || !oso_pr_body(member,i+1,0)) {
            if (t->seat==i+1) goto done;
            t->others&=~(1u<<i);
        }
    }
    b=oso_pr_owner(t);
    pos=*POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(b->who.hero));
    if (!oso_stand_valid(&pos) || oso_cp_distance(t->last,pos)>4 || !oso_pr_near(t,pos)) goto done;
    t->last=pos;
    if (oso_fade_paused() || oso_sim-t->start<=1 || !oso_reflex(b->who.hero,4) ||
        !SECT_hFatherSector || !oso_life_floor(b->who.hero,&now) ||
        !(support=oso_last_support(t->seat-1,&now)) || support->tick<=t->start+1 ||
        SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&pos)!=now.sector) return;
    for (i=0;i<4;i++) if (t->others&(1u<<i)) {
        HIE_tdstSuperObject *hero=t->members[i].who.hero;
        /* Scripted children and carried objects stay with their native owner.
         * Only a real mechanical passenger may be detached here. */
        if (oso_has_interaction(hero) || oso_reflex(hero,14) ||
            ((hero->hFatherDyn!=gp_stDynamicWorld || oso_rider_linked(t->members[i].dyn)) &&
             !oso_live_support(i+1))) continue;
        int release=!i && oso_pr_prune_gate(t);
        if (!oso_return_to_support(hero,&now)) continue;
        placed|=1u<<i;
        if (release && hero->hFatherDyn==gp_stDynamicWorld && !oso_rider_linked(t->members->dyn) &&
            oso_pr_body(t->members,1,0) && !t->members->who.vars[518])
            t->members->who.vars[518]=1;
    }
    if (oso_trace) {
        fprintf(oso_trace,"PLUM_PLACED %lu %d %d %u %u %u\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                t->from,t->to,t->seat,t->others,placed);
        fflush(oso_trace);
    }
done:
    oso_pr_reset();
}
#endif
