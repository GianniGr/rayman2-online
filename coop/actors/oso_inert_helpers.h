#ifndef OSO_INERT_HELPERS_H
#define OSO_INERT_HELPERS_H
#ifdef RAYMAN2_NO_PROTECTION
/* Always.c, after oso_actors.h. Check membership before following a
 * generator pointer: the pool keeps raw addresses, not lifetime handles. */
static int oso_inert_linked(HIE_tdstSuperObject *child,HIE_tdstSuperObject *generator)
{
    HIE_tdstSuperObject *p;
    long left;
    int found=0;
    if (!gp_stDynamicWorld || !generator || child==generator) return 0;
    left=gp_stDynamicWorld->lNumberOfElementsDyn;
    for (p=gp_stDynamicWorld->hFirstElementDyn; p && left>0; p=p->hNextBrotherDyn,--left) {
        if (p==child) found|=1;
        if (p==generator) found|=2;
        if (found==3) return 1;
    }
    return 0;
}

static int oso_inert_actor(HIE_tdstSuperObject *so,tdstEngineObject *obj,unsigned kind,int family)
{
    MS_tdxHandleToStandardGame st;
    unsigned i;
    const unsigned live=GAM_C_Active|GAM_C_Activable;
    const unsigned mask=live|GAM_C_DesactivateAtAll|GAM_C_Always|GAM_C_AlwaysActive;
    if (so->ulTypeOfLinkedObject!=HIE_C_ulActor || so->hFatherDyn!=gp_stDynamicWorld ||
        HIE_fn_SO_bIsSuperimposed(so) || !obj || HIE_fn_hGetSuperObjectObject(so)!=obj ||
        !(st=obj->h_StandardGame) || st->h_SuperObject!=so || st->otObjectFamilyType!=family ||
        (st->ucMiscFlags & mask)!=(live|kind) || st->ucPlatFormType ||
        !obj->h_Brain || !obj->h_3dData || !obj->h_SectInfo ||
        obj->h_Dynam || obj->h_CollSet || obj->h_Cineinfo || obj->h_MSMagnet ||
        so==g_stEngineStructure.g_hMainActor || so==g_stEngineStructure.g_hNextMainActor ||
        so==oso_native.hero) return 0;
    for (i=0;i<4;i++)
        if (so==oso_native.slot[i].actor || obj->h_Brain==&oso_clones[i].brain) return 0;
    return !oso_has_interaction(so);
}

/* A third eligibility condition in the native pre-AI retirement pass.
 * The retail templates have no mechanics or animation. Visibility may
 * change; CKS's *saved* bits already include protection before its live
 * bit is set. Only the live bit stops fn_vMakeCharacterReact. */
static int oso_inert_helper(HIE_tdstSuperObject *child,tdstEngineObject *obj,
                            HIE_tdstSuperObject **slot)
{
    MS_tdxHandleToStandardGame st,owner;
    tdstEngineObject *init,*source;
    unsigned long rank;
    int family;
    const unsigned long inert=GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitNoMechanic;
    if (!child || !obj || !(st=obj->h_StandardGame) ||
        (st->ulCustomBits & ~GAM_C_CustBitOutOfVisibility)!=(inert|GAM_C_CustBitProtection) ||
        st->otObjectPersonalType<C_AlwaysObjectType ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    /* GLob_10 #83 I1r1 F66 (0x110387): only the inert BigFile
     * template. #85's CKS can run real behaviors; leave it alone. */
    if (st->otObjectModelType==19 && !_stricmp(g_stEngineStructure.szLevelName,"GLob_10"))
        family=15;
    else if ((st->otObjectModelType==14 || st->otObjectModelType==15) &&
             !_stricmp(g_stEngineStructure.szLevelName,"Learn_10"))
        family=12;
    else return 0;

    rank=(unsigned long)(st->otObjectPersonalType-C_AlwaysObjectType);
    if (rank>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator || !g_stAlways.d_stAlwaysEngineObjectInit ||
        child!=&g_stAlways.d_stAlwaysSuperObject[rank] ||
        slot!=&g_stAlways.d_hAlwaysGenerator[rank]) return 0;
    /* Allocation borrows these mini-structures from this exact rank.
     * The live engine object itself is distinct from the backing store. */
    init=&g_stAlways.d_stAlwaysEngineObjectInit[rank];
    if (obj==init || st!=init->h_StandardGame || obj->h_Brain!=init->h_Brain ||
        obj->h_3dData!=init->h_3dData || obj->h_SectInfo!=init->h_SectInfo ||
        !oso_inert_linked(child,*slot) || !oso_inert_actor(child,obj,GAM_C_Always,family)) return 0;

    source=HIE_fn_hGetSuperObjectObject(*slot);
    if (!oso_inert_actor(*slot,source,GAM_C_AlwaysActive,family)) return 0;
    owner=source->h_StandardGame;
    if ((owner->ulCustomBits & ~GAM_C_CustBitOutOfVisibility)!=inert) return 0;
    if (family==15) return owner->otObjectPersonalType==82 && owner->otObjectModelType==52;
    /* Personal IDs are zero based. #90 -> BigFile, #92 -> CKS. */
    return (owner->otObjectPersonalType==89 && owner->otObjectModelType==45 &&
            st->otObjectModelType==14) ||
           (owner->otObjectPersonalType==91 && owner->otObjectModelType==47 &&
            st->otObjectModelType==15);
}
#endif
#endif
