/* GameEng.c after oso_whale.h. Astro_00 #14 I4r1, PC 0x66bf7.
 * The parked shell measures literal Ray, not MainActor. Only lend that
 * distance operand. Native I4 and the mount macro still operate on Ray. */
#ifdef RAYMAN2_REGRESS
void *oso_astro_board_range(void *actor,void *origin,void *target,void *next)
{
    HIE_tdstSuperObject *ray=target,*shell=actor;
    AI_tdstMind *m,*r,*guest;
    AI_tdstComport *table,*actions;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    unsigned mask,seat;
    float distance;
    int activity;
    if (!shell || actor!=origin || !ray || ray!=g_stEngineStructure.g_hMainActor ||
        ray!=oso_ride.hero || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Astro_00") ||
        !(st=oso_std(shell)) || st->otObjectPersonalType!=13 ||
        !oso_reserved_main_generation(ray)) return target;
    mask=oso_active_roster();
    seat=mask==2 ? 2 : mask==4 ? 3 : mask==8 ? 4 : 0;
    if (!seat || oso_ride.phase!=OSO_SHELL_IDLE || !oso_director_host() || !oso_shell_bound() ||
        oso_shell_behavior(shell,oso_ride.profile,0)!=4 ||
        !(m=oso_finish_mind(shell)) || !oso_ly_rule(m,1) ||
        !(table=oso_mushroom_table(m->p_stIntelligence,21)) ||
        !(n=oso_whale_root(table+3,2,0)) || next!=n+10) return target;

    /* A failed contact here must not fall back to the parked host body.
     * M10 copies Ray's health to the vehicle; a corpse cannot be a rider. */
    if (!oso_whale_host() || !shell->hGlobalMatrix || oso_control_sequence() ||
        oso_life_wiped() || (oso_campaign_deaths()&1u) || oso_hero_terminal(ray) ||
        !(st=oso_std(ray)) || !st->ucHitPoints || st->ucHitPoints>st->ucHitPointsMax ||
        m->p_stDsgMem->p_cDsgMemBuffer[183] ||
        !oso_whale_tree(n,49,0x20d2a7a9u) ||
        !(r=oso_finish_mind(ray)) || !(actions=oso_mushroom_table(r->p_stIntelligence,46)) ||
        n[15].uParam.pComport!=actions+7 || n[47].uParam.pComport!=table+17) return NULL;
    /* A stale d9=100 would execute M14 before the mount. */
    activity=oso_key_byte(r,115,9);
    if (activity<0 || activity==100) return NULL;
    OsoDirectPin contact={0};
    contact.controller=shell;
    contact.primary=ray;
    contact.fixed[0]=oso_finish_object(ray);
    for (unsigned i=0;i<49;i++)
        if (n[i].eType==E_ti_PersoRef && n[i].uParam.p_stEngObjValue!=contact.fixed[0]) return NULL;
    if (oso_direct_measure(&contact,seat,&distance,1.f,1)!=1 ||
        oso_finish_fixed(14,11,13,"MIC_ObusViolent",1)!=shell ||
        !oso_mushroom_private(contact.recipient,contact.fixed[0])) return NULL;
    /* Do not turn the guest's excluded behavior or M14 branch into a mount. */
    guest=oso_finish_mind(contact.hero);
    activity=oso_key_byte(guest,115,9);
    return activity>=0 && activity!=28 && activity!=100 &&
           guest->p_stIntelligence->p_stCurrentComport!=actions+7 ? contact.hero : NULL;
}
#endif
