/* Host only, immediately after roster/encounter reconciliation and before
 * the first native character step. Grounded clones normally start at the
 * correct spot from the template matrix, so leave their dynamics alone. */
#ifndef OSO_JOIN_PLACEMENT_H
#define OSO_JOIN_PLACEMENT_H

#if defined(OSO_LANDING_H) || defined(OSO_JOIN_FLOOR_TEST)
static const OsoStand *oso_join_floor(const OsoStand history[90],unsigned long tick,
                                      void *sector,unsigned hp,MTH3D_tdstVector pos)
{
    unsigned long age;
    if (!sector || !hp || !oso_stand_valid(&pos)) return NULL;
    /* A jump can span roughly a second. Only use the latest takeoff
     * in this sector, with three continuous safe samples and no damage.
     * Never reach past a newer landing or a sector change. */
    for (age=1; age<=60 && tick>age+2; ++age) {
        const OsoStand *last=&history[(tick-age)%90];
        unsigned i;
        if (last->tick!=tick-age) continue;
        if (oso_cp_distance(last->pos,pos)>64.) return NULL;
        for (i=0;i<3;i++) {
            const OsoStand *s=&history[(tick-age-i)%90];
            if (s->tick!=tick-age-i || s->sector!=sector || s->hp!=hp ||
                !oso_stand_valid(&s->pos) || oso_cp_distance(s->pos,last->pos)>1.) return NULL;
        }
        return last;
    }
    return NULL;
}
#endif

#ifndef OSO_JOIN_FLOOR_TEST
#ifdef OSO_LANDING_H
/* A clone allocated during P1's jump inherits the airborne controller.
 * Match the same four native jump phases on the private brain before
 * returning only this new guest to ordinary standing control. */
static int oso_join_jump(HIE_tdstSuperObject *so,OsoRecovery *jump)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai,*reflex;
    AI_tdstScriptAI *scripts,*reactions;
    AI_tdstComport *actions,*responses;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !(reflex=mind->p_stReflex) ||
        !ai->p_p_stScriptAI || !(scripts=*ai->p_p_stScriptAI) ||
        !reflex->p_p_stScriptAI || !(reactions=*reflex->p_p_stScriptAI) ||
        scripts->ulNbComport<27 || reactions->ulNbComport<16 ||
        !(actions=scripts->p_stComport) || !(responses=reactions->p_stComport)) return 0;
    *jump=(OsoRecovery){mind,actions,responses};
    return (ai->p_stCurrentComport==actions+24 && oso_reflex(so,16)) ||
           ((ai->p_stCurrentComport==actions+3 || ai->p_stCurrentComport==actions+26) &&
            oso_reflex(so,5)) ||
           (ai->p_stCurrentComport==actions+2 && oso_reflex(so,3));
}
#endif

static void oso_place_late_joiners(void)
{
#ifdef OSO_LANDING_H
    unsigned guests=oso_new_guests() & 14u, i;
    HIE_tdstSuperObject *host;
    OsoStand now;
    const OsoStand *target;
    int grounded;
    OsoRecovery source;
    extern int oso_control_sequence(void);
    if (!guests || oso_seat() || oso_razor_recovery_active() || !oso_sim || !oso_cp_read_restore ||
        oso_cp_opening.stage || oso_life.token || oso_life.clock_paused ||
        oso_scene_active() || oso_control_sequence() || oso_life_wiped() ||
        ((oso_life.dead|oso_new_deaths)&1u) || !(host=oso_player_actor(1)) ||
        host!=g_stEngineStructure.g_hMainActor || !host->hGlobalMatrix ||
        !oso_cp_mobile(host) || !SECT_hFatherSector) return;
    guests &= ~(oso_life.dead|oso_new_deaths);
    grounded=oso_life_floor(host,&now);
    target=&now;
    if (grounded) {
        if (!oso_reflex(host,4)) return;
    } else {
        DNM_tdstDynamics *dyn=oso_life_dyn(host);
        if (!oso_join_jump(host,&source) || DNM_M_bDynamicsIsOnGround(dyn) ||
            DNM_M_bDynamicsIsSlidingGround(dyn) ||
            DNM_M_bDynamicsIsPlatformCrash(dyn) || oso_support_hazard(dyn)) return;
        target=oso_join_floor(oso_stands[0],oso_sim,GAM_fn_hGetCurrentSector(host),
            oso_std(host)->ucHitPoints,
            *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(host)));
    }
    if (!target) return;
    /* Sector lookup takes a mutable vector. Keep support history immutable. */
    MTH3D_tdstVector check=target->pos;
    if (SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&check)!=target->sector) return;
    for (i=1;i<4;i++) if (guests&(1u<<i)) {
        HIE_tdstSuperObject *guest=oso_player_actor(i+1);
        OsoRecovery jump;
        if (!guest || guest==host || !guest->hGlobalMatrix || !oso_cp_mobile(guest)) continue;
        if (!grounded && (!oso_join_jump(guest,&jump) || source.mind==jump.mind ||
            source.mind->p_stIntelligence==jump.mind->p_stIntelligence ||
            source.mind->p_stReflex==jump.mind->p_stReflex ||
            oso_life_dyn(host)==oso_life_dyn(guest))) continue;
        if (GAM_fn_hGetCurrentSector(guest)!=target->sector || oso_cp_distance(
            *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(guest)),target->pos)!=0) {
            if (!oso_return_to_support(guest,target)) continue;
            oso_discard_old_contacts(guest,oso_life_dyn(guest));
        }
        if (!grounded) {
            DNM_tdstDynamics *dyn=oso_life_dyn(guest);
            DNM_M_vDynamicsSetOnGround(dyn,1);
            fn_ucChangeComportIntell(jump.mind->p_stIntelligence,jump.actions+1);
            fn_ucChangeComportIntell(jump.mind->p_stReflex,jump.responses+3);
        }
        if (oso_life_log)
            fprintf(oso_life_log,"JOINPLACE %lu %u %llu %s %.9g %.9g %.9g\n",oso_sim+1,i+1,
                    (unsigned long long)oso_actor_generation(i+1),grounded?"CURRENT":"FLOOR",
                    target->pos.xX,target->pos.xY,target->pos.xZ);
    }
#endif
}
#endif
#endif
