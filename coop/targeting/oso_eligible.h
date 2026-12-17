#ifndef OSO_ELIGIBLE_H
#define OSO_ELIGIBLE_H
/* Host targeting and attribution must agree even between the last hit
 * and the native death callback. A terminal clip may still have HP. */
#ifdef OSO_COMBAT_TARGETING
extern unsigned oso_hero_terminal(void *);
#endif

static int oso_living_hero(HIE_tdstSuperObject *hero,unsigned bit)
{
    MS_tdxHandleToStandardGame h;
    if (!hero || (((unsigned)oso_dead_mask() | oso_new_deaths) & bit) ||
        !(h=oso_std(hero)) || !h->ucHitPoints || !(h->ucMiscFlags & GAM_C_Active) ||
        (h->ucMiscFlags & GAM_C_DesactivateAtAll)) return 0;
#ifdef OSO_COMBAT_TARGETING
    if (oso_hero_terminal(hero)) return 0;
#endif
    return 1;
}
#endif
