#ifndef OSO_MEGASHOOT_H
#define OSO_MEGASHOOT_H

/* GameEng.c, in oso_pickups.h after the scoped MainActor hook. No receipt
 * survives the call: World[42] 962/963 are current charge, not ownership. */
extern unsigned oso_campaign_deaths(void);
extern unsigned oso_fresh_clones(void);

typedef struct OsoMegaProfile {
    const char *level;
    long id,family,model;
    float radius;
} OsoMegaProfile;

/* Checked by python -B -m world.megashoot_profiles. IDs are one-based. */
static const OsoMegaProfile oso_mega_profiles[]={
    {"Astro_00",30,17,21,2.0f},
    {"Earth_10",45,23,30,2.0f},
    {"Learn_40",70,25,38,2.0f},
    {"Morb_10",163,36,58,2.0f},
    {"Nave_15",121,29,40,5.0f},
    {"Plum_00",113,30,40,2.3f},
    {"Plum_20",75,25,36,2.0f},
    {"Seat_11",47,29,37,2.0f},
};

static int oso_mega_labels(const char *family,const char *model)
{
    return !strcmp(family,"megashoot") && !strcmp(model,"ARG_MegaShoot");
}

static const OsoMegaProfile *oso_mega_profile(MS_tdxHandleToStandardGame st)
{
    char family[16],model[16];
    if (!st || !oso_fixed_world_id(st->otObjectPersonalType,C_AlwaysObjectType,
                                    st->ucMiscFlags&GAM_C_Always)) return NULL;
    for (unsigned i=0;i<sizeof oso_mega_profiles/sizeof *oso_mega_profiles;i++) {
        const OsoMegaProfile *p=oso_mega_profiles+i;
        if (st->otObjectPersonalType!=p->id-1 || st->otObjectFamilyType!=p->family ||
            st->otObjectModelType!=p->model || _stricmp(g_stEngineStructure.szLevelName,p->level))
            continue;
        oso_type_label(family,p->family,0);
        oso_type_label(model,p->model,1);
        return oso_mega_labels(family,model) ? p : NULL;
    }
    return NULL;
}

/* Morb #163 has one animation channel. GameEng runs PlayAnim before
 * reaction: on first display the channel becomes a hierarchy child and
 * NoAnimPlayer keeps it attached. It is not a rider or a held object.
 * Accept only that exact channel and its optional native zoom node. */
static int oso_mega_visual(HIE_tdstSuperObject *so,const OsoMegaProfile *p,tdstEngineObject *obj)
{
    HIE_tdstSuperObject *child=so->hFirstElementDyn,*zoom;
    CHN_tdxHandleToChannel channel;
    if (!child) return 1;
    if (p->id!=163 || fn_ul3dDataGetNumberOfChannels(obj->h_3dData)!=1 ||
        !(channel=fn_h3dDataGetChannelSOList(obj->h_3dData)) ||
        channel!=fn_h3dDataGetFirstActiveChannel(obj->h_3dData) ||
        channel->p_stNextActiveChannel || channel->hSupObject!=child ||
        child->hFatherDyn!=so || child->hNextBrotherDyn ||
        (child->ulTypeOfLinkedObject!=HIE_C_ulSuperObject &&
         child->ulTypeOfLinkedObject!=HIE_C_ulPO)) return 0;
    zoom=channel->hZoomSupObject;
    return child->hFirstElementDyn==zoom && (!zoom ||
        (child->ulTypeOfLinkedObject==HIE_C_ulSuperObject && zoom->hFatherDyn==child &&
         zoom->ulTypeOfLinkedObject==HIE_C_ulPO && !zoom->hNextBrotherDyn && !zoom->hFirstElementDyn));
}

/* PC DSG memory +8 is present on all eight actors. The optional +4
 * initialization override is absent on five and is not the live radius. */
static int oso_mega_local(HIE_tdstSuperObject *so,const OsoMegaProfile *p,int dormant)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    float radius;
    HIE_tdstSuperObject *root=dormant ? gp_stInactiveDynamicWorld : gp_stDynamicWorld;
    if (!root || !st || so->hFatherDyn!=root ||
        (st->ucMiscFlags&7u)!=(dormant ? 2u : 6u) ||
        st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
        st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) || oso_has_script_action(st) ||
        fn_h_StandardGameGetSuperObject(st)!=so ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=st || !obj->h_3dData ||
        !oso_mega_visual(so,p,obj) ||
        !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || !(mem=mind->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        !vars->p_stDsgVarInfo || vars->ulSize!=20 || vars->ucNbDsgVar!=5) return 0;
    for (unsigned i=0;i<5;i++) {
        AI_tdstDsgVarInfo *v=vars->p_stDsgVarInfo+i;
        if (v->ulOffsetInDsgMem!=4*i || v->eSaveType || (unsigned)v->eInitType!=4 ||
            v->eDsgVarTypeId!=(i ? eDsgVarType_Float : eDsgVarType_Perso)) return 0;
    }
    memcpy(&radius,mem->p_cDsgMemBuffer+4,sizeof radius);
    return radius==p->radius;
}

static int oso_mega_blocked(void)
{
    return g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || GAM_g_bEngineFrozen ||
        GAM_g_bInGameMenu || oso_party_paused() || oso_scene_active() ||
        oso_team_wipe() || oso_reconnecting();
}

static int oso_mega_live(int seat,HIE_tdstSuperObject *hero)
{
    unsigned bit=1u<<(seat-1);
    MS_tdxHandleToStandardGame st;
    if (!hero || !(oso_active_roster()&bit) || ((oso_campaign_deaths()|oso_fresh_clones())&bit) ||
        !oso_actor_generation(seat) || !(st=oso_std(hero)) || !st->ucHitPoints ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !hero->hGlobalMatrix || fn_h_StandardGameGetSuperObject(st)!=hero ||
        HIE_fn_SO_bIsSuperimposed(hero) || (seat>1 && hero==g_stEngineStructure.g_hMainActor) ||
        oso_shell_staged(hero) || oso_ski_staged(hero) || oso_mine_staged(hero) ||
        oso_razor_recovery_staged(hero)) return 0;
    for (int i=1;i<=4;i++) if (i!=seat && oso_player_actor(i)==hero) return 0;
    return 1;
}

/* The native DistanceToPerso uses translation vectors, not model centers.
 * Offer one eligible hero even on idle ticks: I1 and I2 animate out of
 * range. Only native If4 / Less decides whether to take the item. */
static int oso_mega_select(HIE_tdstSuperObject *so,const OsoMegaProfile *p,int *nearby)
{
    double d[4]={-1,-1,-1,-1};
    int seat;
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *hero=oso_player_actor(i+1);
        MTH3D_tdstVector delta;
        if (!oso_mega_live(i+1,hero)) continue;
        MTH3D_M_vSubVector(&delta,
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero)));
        d[i]=MTH3D_M_xSqrVector(&delta);
    }
    seat=oso_pickup_choice4(15u,d);
    *nearby=seat && d[seat-1]<p->radius*p->radius;
    return seat;
}

enum { OSO_MEGA_KIND=4 };
enum { OSO_MEGA_PASS, OSO_MEGA_HANDLED, OSO_MEGA_CONTACT };

/* Used inside the existing sector controller's guarded AI-only exception.
 * No visibility-bit edit, synthetic distance or forced If4 evaluation. */
static int oso_mega_due(HIE_tdstSuperObject *so)
{
    return so && so==oso_gate_candidate && so==oso_running_pickup &&
        oso_reaction_kind==OSO_MEGA_KIND && !oso_seat() && oso_pickup_owner;
}

static int oso_mega_react(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    const OsoMegaProfile *p=oso_mega_profile(st);
    HIE_tdstSuperObject *previous=oso_running_pickup,*owner=oso_pickup_owner;
    HIE_tdstSuperObject *gate=oso_gate_candidate,*hero;
    unsigned reads=oso_pickup_reads,before=0,after;
    int kind=oso_reaction_kind,rule,seat,nearby,watch,result=OSO_MEGA_HANDLED;
    unsigned long tick=GAM_g_ulEngineTrameNumber;
    uint64_t lease;
    const char *dir;
    if (!p) return OSO_MEGA_PASS;
    /* A guest must not fall through to P1 while awaiting its first pair,
     * even if its script or sector is not initialized yet. */
    if (oso_seat()) return OSO_MEGA_HANDLED;
    dir=getenv("OSO_DIR");
    if (!dir || !*dir) return OSO_MEGA_PASS;
    if (oso_mega_blocked() || oso_control_sequence() || !so->hGlobalMatrix ||
        !oso_mega_local(so,p,0) || HIE_fn_SO_bIsHidden(so) ||
        (st->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitProtection)) ||
        ((rule=oso_learn_rule(so))!=1 && rule!=2) ||
        !(seat=oso_mega_select(so,p,&nearby))) return OSO_MEGA_HANDLED;
    hero=oso_player_actor(seat);
    lease=oso_actor_generation(seat);
    if (nearby && seat>1 && (st->ucMiscFlags&GAM_C_TooFar) &&
        (st->ulCustomBits&GAM_C_CustBitNoAIWhenTooFar)) fn_vStandardGameSetTooFar(st,FALSE);
    watch=nearby && oso_world_cell_value(30,&before);
    oso_running_pickup=so;
    oso_pickup_owner=hero;
    oso_pickup_reads=0;
    oso_reaction_kind=OSO_MEGA_KIND;
    oso_gate_candidate=nearby && seat>1 ? so : NULL;
    fn_vMakeCharacterReact(so);
    /* Observation only. Even a full pair can be taken; never reapply the
     * observed word, infer retirement from it, or retry a missed reaction. */
    if (watch && tick && tick==GAM_g_ulEngineTrameNumber && !oso_seat() &&
        oso_running_pickup==so && oso_reaction_kind==OSO_MEGA_KIND && oso_pickup_reads &&
        oso_pickup_owner==hero && oso_player_actor(seat)==hero &&
        oso_actor_generation(seat)==lease && oso_mega_live(seat,hero) &&
        oso_std(so)==st && oso_mega_profile(st)==p && (st->ucMiscFlags&7u)==3u &&
        oso_world_cell_value(30,&after) && after==(before|6u)) {
        const char *path=getenv("OSO_MEGASHOOT_LOG");
        FILE *out=path && *path ? fopen(path,"ab") : NULL;
        result=OSO_MEGA_CONTACT;
        if (out) {
            fprintf(out,"POWER_CONTACT %s %lu %ld %d %u %u %u\n",
                    p->level,tick,p->id,seat,oso_pickup_reads,before,after);
            fclose(out);
        }
    }
    oso_gate_candidate=gate;
    oso_reaction_kind=kind;
    oso_pickup_reads=reads;
    oso_pickup_owner=owner;
    oso_running_pickup=previous;
    return result;
}

/* Only an explicit row from a fully decoded current WORLD can retire the
 * visual. Partial frames can contain that row; omission has no meaning. */
static int oso_mega_mirror(const OsoEntity *e,unsigned long tick)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    HIE_tdstSuperObject *found=NULL;
    MS_tdxHandleToStandardGame st;
    unsigned before;
    if (!e || e->interaction || (e->flags&(GAM_C_Always|7))!=3 ||
        !oso_mega_labels(e->family,e->model) || !roots[0] || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        !oso_ownership_frame(oso_seat(),tick,oso_snapshot_tick(),oso_snapshot_epoch(),
                             oso_mega_blocked())) return 0;
    for (int i=0;i<2;i++) {
        if (!roots[i]) continue;
        for (HIE_tdstSuperObject *so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            const OsoMegaProfile *p;
            st=oso_std(so);
            if (!st || st->otObjectPersonalType!=e->id-1) continue;
            if (found || !(p=oso_mega_profile(st)) || !oso_mega_local(so,p,i)) return 0;
            found=so;
        }
    }
    if (!found) return 0;
    st=oso_std(found);
    before=st->ucMiscFlags;
    fn_vKillEngineObjectNotAlways(HIE_fn_hGetSuperObjectObject(found));
    if ((st->ucMiscFlags&7u)!=3u) return 0;
    oso_collectible_log(e,tick,before,st);
    return 1;
}
#endif
