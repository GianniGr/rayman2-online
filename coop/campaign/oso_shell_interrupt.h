/* GameEng.c, after oso_shell_exit.h. Astro_10 #35 has no I2 -> I3 retry.
 * Don't spend the sole approach edge during a neutral flight frame. Skip
 * the whole fresh rule (including its camera command); a future traversal
 * must measure the shell again and pass the ordinary same-frame guards. */
#ifndef OSO_SHELL_INTERRUPT_H
#define OSO_SHELL_INTERRUPT_H
int oso_shell_interrupt(void *actor,void *tree)
{
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    tdstEngineObject *obj;
    void *shell=NULL;
    if (!actor || actor!=oso_shell_exit.controller || oso_shell_exit.seat ||
        !gp_stDynamicWorld || gp_stDynamicWorld!=oso_shell_exit.world ||
        !oso_shell_exit_scope() || !oso_director_host() || !oso_visit_started ||
        g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        !(ai=g_p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=3 ||
        !(c=table->p_stComport) || ai->p_stCurrentComport!=c+2 ||
        ai->p_stPrevComport!=c || !oso_shell_exit_approach(c) ||
        tree!=c[2].p_stRules[0].p_stNodeInterpret) return 0;
    if (oso_shell_exit_mounted(&shell) && !oso_party_paused() && !oso_reconnecting() &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu) return 0;
    if (!shell || shell!=g_stEngineStructure.g_hMainActor ||
        g_stEngineStructure.g_hNextMainActor || !oso_shell_exit_actors(actor,shell)) return 0;
    obj=HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)actor);
    return obj && obj->h_Brain && obj->h_Brain->p_stMind &&
           obj->h_Brain->p_stMind->p_stIntelligence==ai;
}
#endif
