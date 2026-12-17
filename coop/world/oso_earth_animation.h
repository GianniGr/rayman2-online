/* GameEng.c, after oso_earth.h. I2/I3 damage and I4 retirement wait on
 * ExecuteAction. Recheck the live passenger before the ordinary PLA pass;
 * AI runs later in this same turn and cannot supply a cached decision. */
#ifndef OSO_EARTH_ANIMATION_H
#define OSO_EARTH_ANIMATION_H
static int oso_earth_wall_animation(void *actor,const struct tdstAnim3d_ *anim)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    /* PC #48 ExecuteAction operands, excluding all three idle poses. */
    if (!anim) return 0;
    switch (anim->uwNumOfA3dGENERAL) {
    case 324: case 322: if (anim->uwNumberOfFrames!=2) return 0; break;
    case 325: case 326: if (anim->uwNumberOfFrames!=8) return 0; break;
    case 323: if (anim->uwNumberOfFrames!=48) return 0; break;
    default: return 0;
    }
    if (!so || !(st=oso_std(so)) || st->otObjectPersonalType!=47 ||
        st->ulCustomBits!=0x9842 || oso_seat() || !oso_impact_online() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() ||
        oso_scene_active() || oso_encounter_kind()!=OSO_FREE_PLAY ||
        oso_team_wipe() || oso_reconnecting() || !gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        HIE_fn_SO_bIsHidden(so) || HIE_fn_SO_bIsSuperimposed(so)) return 0;
    return oso_earth_wall_due(so,st,oso_active_roster() & ~oso_campaign_deaths() & 14u);
#else
    (void)actor;
    (void)anim;
    return 0;
#endif
}
#endif
