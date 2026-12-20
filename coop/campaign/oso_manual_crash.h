/* GameEng.c after P283. In I20 the PC tests the rider's H, not hull H.
 * Only the F43 read follows the pilot. The returned main, wait, placement
 * arguments, death callback and shared-ride rollback remain native. */
#ifdef OSO_MANUAL_CRASH
static int oso_manual_crash_zero(void *actor)
{
    OsoShellRide *s=&oso_ride;
    OsoDeathProof *d=oso_deaths;
    /* Called within death_bound, after epoch, world, owner and lease.
     * Preserve an existing P81 row until P92 retires it or I19 releases. */
    if (!s->manual_zero || !s->manual_guest || !s->crash || s->handback ||
        (!s->awaiting_loss && !s->loss_release) || !actor || actor!=s->hero ||
        s->owner[0] || !(oso_life.dead&1u) || oso_new_deaths || oso_life.token ||
        !d->captured || d->finale || !d->st || d->st!=oso_std(actor) || !oso_death_unchanged(d) ||
        !oso_manual_shell(s->shell) ||
        oso_shell_behavior(s->shell,s->profile,1)!=(s->loss_release ? 19u : 20u)) return 0;
    if (s->phase==OSO_SHELL_RIDING)
        return oso_shell_vehicle()==s->shell && g_stEngineStructure.g_hNextMainActor==actor;
    return s->phase==OSO_SHELL_LANDING && g_stEngineStructure.g_hMainActor==actor &&
           !g_stEngineStructure.g_hNextMainActor;
}

static AI_tdstNodeInterpret *oso_manual_crash_rule(void *actor)
{
    OsoShellRide *s=&oso_ride;
    AI_tdstMind *m;
    AI_tdstComport *t;
    AI_tdstNodeInterpret *r,*n;
    tdstEngineObject *ray,*world;
    if (!s->loss_seat || actor!=s->shell || !s->awaiting_loss ||
        s->phase!=OSO_SHELL_LANDING || !oso_manual_shell(actor) ||
        !oso_whale_host() || !oso_ly_rule(m=oso_finish_mind(actor),1) ||
        !(t=oso_mushroom_table(m->p_stIntelligence,21)) ||
        m->p_stIntelligence->p_stPrevComport!=t+11 ||
        oso_shell_behavior(actor,s->profile,1)!=20 ||
        !(ray=oso_finish_object(s->hero)) || !(world=oso_finish_object(oso_credit_world())) ||
        !oso_whale_tree(n=oso_whale_root(t+19,1,0),25,0x6405fd6bu) ||
        n[5].uParam.p_stEngObjValue!=ray || n[10].uParam.p_stEngObjValue!=world ||
        n[13].uParam.p_stEngObjValue!=world || n[23].uParam.pComport!=t+18) return NULL;
    /* Optional four-node rumble insertion after I12's Ray commands. */
    r=oso_whale_root(t+11,4,0);
    if ((!oso_whale_tree(r,108,0x96ad7fa5u) && !oso_whale_tree(r,112,0x8920903bu)) ||
        r[44].uParam.p_stEngObjValue!=ray || r[r[59].eType==E_ti_Procedure ? 82 : 78].uParam.pComport!=t+19)
        return NULL;
    return n;
}

void oso_manual_crash_wait(void *actor,void *next,long duration)
{
    OsoShellRide *s=&oso_ride;
    AI_tdstNodeInterpret *n;
    if (!s->loss_seat || actor!=s->shell) return;
    if (s->loss_wait || duration!=500 || !(n=oso_manual_crash_rule(actor)) || next!=n+2) {
        s->loss_seat=0;
        return;
    }
    s->loss_clock=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    s->loss_rule=n;
    s->loss_wait=1;
}

void *oso_manual_crash_target(void *actor,void *next,void *object)
{
    OsoShellRide *s=&oso_ride;
    unsigned i=s->loss_seat-1;
    if (!s->loss_wait || actor!=s->shell || next!=s->loss_rule+6) return object;
    s->loss_wait=0;
    if (!i || i>=4 || g_stEngineStructure.stEngineTimer.ulCurrentTimerCount-s->loss_clock<500 ||
        oso_manual_crash_rule(actor)!=s->loss_rule || object!=oso_finish_object(s->hero) ||
        !oso_death_bound(0,oso_deaths) || !oso_manual_crash_zero(s->hero) ||
        !oso_shell_alive(i) || s->loss_driver!=oso_player_actor(i+1) ||
        ((s->vacant|oso_fresh_clones())&(1u<<i)) || !s->loss_socket ||
        s->generation[i]!=s->loss_socket || oso_direct_connection(i+1)!=s->loss_socket ||
        !oso_health_clone(i,s->hero,NULL)) return object;
    return oso_finish_object(s->loss_driver);
}
#endif
