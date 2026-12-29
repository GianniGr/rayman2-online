/* GameEng.c after the r21 Clark, whale and collapse helpers. PC only.
 * The host runs the original linked tests, movement, waits and collisions.
 * The station codes on Chase_10 are not player switches. */
#ifndef OSO_CHASE_H
#define OSO_CHASE_H
#ifdef RAYMAN2_REGRESS

typedef struct {
    int map,id,family,model,behaviors;
    const char *name;
} OsoChaseSite;

static const OsoChaseSite oso_chase_sites[]={
    {10,131,36,49,6,"FRG_Interrupteur_Passerelle"},
    {10,103,30,41,6,"STN_MIC_PasserelleMarais_I1"},
    {10,111,32,43,3,"FRG_OLD_ponton_I4"},
    {10,112,32,43,3,"FRG_OLD_ponton_I5"},
    {10,31,21,29,6,"FRG_OLD_tonneau_reseau_I2"},
    {10,33,21,29,6,"FRG_OLD_tonneau_reseau_I3"},
    {10,53,21,29,6,"FRG_OLD_tonneau_reseau_I4"},
    {10,136,21,29,6,"FRG_tonneau_reseau_I5"},
    {22,98,26,36,6,"FRG_Interrupteur_Pont_Sbire"},
    {22,99,26,36,6,"FRG_Interrupteur_Pont_Gorille"},
    {22,26,15,20,5,"FRG_pontlevis_1"},
    {22,32,15,20,5,"FRG_Pontlevis_2"},
    {22,86,26,36,6,"FRG_Interrupteur_Porte_Damocles"},
    {22,87,6,37,3,"FRG_Barriere_Laser"},
    {22,31,16,21,2,"FRG_Damocles_1"},
    {22,63,21,30,2,"FRG_EnferDeDante_Arbre"},
};

static int oso_chase_map(void)
{
    const char *s=g_stEngineStructure.szLevelName;
    return !_stricmp(s,"Chase_10") ? 10 : !_stricmp(s,"Chase_22") ? 22 : 0;
}

/* Use a distinct internal key for Damocles: #31 on the first map is
 * a fixed network barrel, not a member of the generated rolling pool. */
enum { CH_DAM=231, CH_OFF=5, CH_ON=7, CH_RETURN=13, CH_OPEN=15 };

static const OsoChaseSite *oso_chase_site(int map,int id)
{
    unsigned i;
    for (i=0;i<sizeof oso_chase_sites/sizeof *oso_chase_sites;i++) {
        const OsoChaseSite *s=oso_chase_sites+i;
        if (s->map==map && s->id==id) return s;
    }
    return NULL;
}

static int oso_chase_id(MS_tdxHandleToStandardGame st)
{
    int map;
    const OsoChaseSite *s;
    if (!st || st->otObjectPersonalType<0 || st->otObjectPersonalType>=136 ||
        (st->ucMiscFlags&GAM_C_Always) || !(map=oso_chase_map()) ||
        !(s=oso_chase_site(map,st->otObjectPersonalType+1)) ||
        s->family!=st->otObjectFamilyType || s->model!=st->otObjectModelType) return 0;
    return map==22 && s->id==31 ? CH_DAM : s->id;
}

static HIE_tdstSuperObject *oso_chase_find(int id)
{
    const OsoChaseSite *s=oso_chase_site(oso_chase_map(),id);
    return s ? oso_ly_find(id,s->family,s->model,s->name) : NULL;
}

static AI_tdstMind *oso_chase_mind(HIE_tdstSuperObject *so,int id)
{
    const OsoChaseSite *s;
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    if (!id || !so || !gp_stDynamicWorld || !oso_std(so) || !oso_cs_active(so) ||
        !(s=oso_chase_site(oso_chase_map(),id==CH_DAM ? 31 : id)) ||
        so!=oso_chase_find(s->id) || !(m=oso_key_mind(so)) || !(ai=m->p_stIntelligence) ||
        !oso_mushroom_table(ai,s->behaviors) ||
        (*ai->p_p_stScriptAI)->ulNbComport!=(unsigned)s->behaviors) return NULL;
    return m;
}

static AI_tdstNodeInterpret *oso_chase_root(AI_tdstMind *m,unsigned phase,unsigned rules,unsigned r)
{
    AI_tdstComport *t=oso_mushroom_table(m->p_stIntelligence,phase);
    return t ? oso_whale_root(t+phase-1,rules,r-1) : NULL;
}

static int oso_chase_button(int id)
{
    return id==86 || id==98 || id==99 || id==131;
}

static int oso_chase_input(AI_tdstMind *m,int id)
{
    const unsigned char *radius=oso_key_field(m,7,3,eDsgVarType_Float,4);
    float r=id==86 ? 15.f : 3.f;
    return radius && !memcmp(radius,&r,4) &&
        oso_ly_value(m,1,4,eDsgVarType_Integer,id==86 ? 11000 : 0) &&
        oso_key_bool(m,7,6)>=0 && oso_key_bool(m,7,6)<=1 &&
        oso_whale_tree(oso_chase_root(m,5,1,1),39,0x4d6b999eu) &&
        oso_whale_tree(oso_chase_root(m,2,1,1),149,0x89ea9349u) &&
        (id!=86 || (oso_ly_link(m,5,16,oso_chase_find(31)) &&
                    oso_whale_tree(oso_chase_root(m,4,3,1),27,0x0b7405e6u) &&
                    oso_whale_tree(oso_chase_root(m,6,2,2),149,0x89ea9349u)));
}

static int oso_chase_laser(AI_tdstMind *m)
{
    return oso_ly_link(m,0,0,g_stEngineStructure.g_hMainActor) &&
        oso_ly_value(m,1,4,eDsgVarType_Integer,1) && oso_ly_value(m,3,8,eDsgVarType_Integer,1) &&
        oso_ly_link(m,6,20,oso_chase_find(86)) &&
        oso_whale_tree(oso_chase_root(m,3,3,1),22,0xc56418dcu) &&
        oso_whale_tree(oso_chase_root(m,3,3,2),21,0x0f85c316u);
}

static int oso_chase_ponton(AI_tdstMind *m)
{
    AI_tdstNodeInterpret *n=oso_chase_root(m,2,1,1);
    if (oso_key_byte(m,1,0)!=1) return 0;
    if (oso_whale_tree(n,60,0x7d4017b9u)) return 26;
    if (oso_whale_tree(n,62,0xeab43b60u)) return 28; /* RumbleSites.h */
    return 0;
}

static int oso_chase_bridge(AI_tdstMind *m,int id)
{
    return oso_ly_link(m,0,0,oso_chase_find(id==26 ? 98 : 99)) &&
        oso_whale_tree(oso_chase_root(m,5,1,1),15,0x94558c41u) &&
        oso_whale_tree(oso_chase_root(m,4,1,1),16,0x54db57f0u);
}

/* These are observations, not evaluations of the switch graph. The laser
 * and its switch can disagree on a transition tick. In particular timed
 * d6 stays zero throughout both waits. */
static int oso_chase_detail(HIE_tdstSuperObject *so,int original)
{
    int id=oso_chase_id(oso_std(so)),p,on;
    AI_tdstMind *m;
    if (!id || original || oso_seat() || !(m=oso_chase_mind(so,id))) return original;
    p=oso_barrel_rule(m->p_stIntelligence);
    on=oso_bast10_bit(so);
    if (oso_chase_button(id)) {
        if (!oso_chase_input(m,id)) return 0;
        if (id==86) {
            /* I4r3 rearms in I2, not the initial proximity state I6. */
            if (oso_key_bool(m,7,6) || (on ? p!=4 : (p!=6 && p!=5 && p!=2))) return 0;
        } else if (oso_key_bool(m,7,6)!=on || (p!=2 && p!=5)) return 0;
        return on ? CH_ON : CH_OFF;
    }
    if (id==87) {
        if (p!=3 || !oso_chase_laser(m)) return 0;
        on=oso_key_bool(m,9,2);
        return on==1 ? CH_ON : on==0 ? CH_OFF : 0;
    }
    if (id==CH_DAM || id==63) return on ? CH_ON : CH_OFF;
    if (id==26 || id==32) {
        if (!oso_chase_bridge(m,id)) return 0;
        return p==5 ? CH_OFF : p==2 ? CH_ON : p==4 ? CH_OPEN : p==3 ? CH_RETURN : 0;
    }
    if (id==103) return p==1 ? CH_OFF : p==2 ? CH_ON : p>=3 && p<=6 ? CH_OPEN : 0;
    if ((id==111 || id==112) && p==2 && oso_chase_ponton(m)) {
        /* d0=1 stays in I2. The I3 transition is inside the final Else. */
        unsigned long mask=GAM_C_CustBitNoAI|GAM_C_CustBitDestroyWhenAnimEnded;
        unsigned long bits=fn_ulStandardGameGetCustomBits(oso_std(so))&mask;
        return bits==mask ? CH_ON : !bits ? CH_OFF : 0;
    }
    return original;
}

static int oso_chase_sample(const OsoEntity *rows,long count,HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    char family[16],model[16];
    long i;
    if (!st || !oso_cs_active(so)) return 0;
    for (i=0;i<count;i++) if (rows[i].id==st->otObjectPersonalType+1) {
        const OsoEntity *e=rows+i;
        oso_type_label(family,st->otObjectFamilyType,0);
        oso_type_label(model,st->otObjectModelType,1);
        if ((e->flags&(7|GAM_C_Always))!=6 || strcmp(family,e->family) ||
            strcmp(model,e->model) || e->hp!=st->ucHitPoints || e->maximum!=st->ucHitPointsMax)
            return 0;
        return e->interaction;
    }
    return 0;
}

static int oso_chase_current(unsigned long tick)
{
    return tick && tick==oso_snapshot_tick() && oso_snapshot_epoch() && oso_level() &&
        !_stricmp(oso_level(),g_stEngineStructure.szLevelName) && !oso_reconnecting() &&
        oso_seat()>=1 && oso_seat()<=4 && oso_impact_online();
}

/* No historical edges. The view can run after AI, so a drawbridge poll
 * also checks the actual pair in the current packet before leaving idle.
 * The local linked bit still has to pass the original condition. */
static int oso_chase_poll(AI_tdstMind *m,HIE_tdstSuperObject *bridge,int id,int phase)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    unsigned long tick;
    long hp[2],n,partial;
    int tag,signal;
    HIE_tdstSuperObject *button;
    if (!oso_chase_current(oso_snapshot_tick()) || !oso_chase_bridge(m,id) ||
        !oso_world_line() || !oso_decode_world(oso_world_line(),rows,hp,&tick,&n,&partial) ||
        partial || tick!=oso_snapshot_tick()) return 0;
    button=oso_chase_find(id==26 ? 98 : 99);
    tag=oso_chase_sample(rows,n,bridge);
    signal=oso_chase_sample(rows,n,button);
    return phase==5 ? signal==CH_ON && (tag==CH_ON || tag==CH_OPEN) && oso_bast10_bit(button) :
                      signal==CH_OFF && (tag==CH_RETURN || tag==CH_OFF) && !oso_bast10_bit(button);
}

static void oso_chase_apply(const char *line,const OsoEntity *rows,long n,unsigned long tick)
{
    int map=oso_chase_map();
    unsigned i;
    if (!map || !line || line!=oso_world_line() || !oso_chase_current(tick)) return;
    for (i=0;i<sizeof oso_chase_sites/sizeof *oso_chase_sites;i++) {
        const OsoChaseSite *site=oso_chase_sites+i;
        HIE_tdstSuperObject *so;
        AI_tdstMind *m;
        int id,tag,on,k;
        tdxHandleToState action=NULL;
        if (site->map!=map || !(so=oso_chase_find(site->id)) ||
            !(tag=oso_chase_sample(rows,n,so)) || !(id=oso_chase_id(oso_std(so))) ||
            !(m=oso_chase_mind(so,id))) continue;
        if (tag!=CH_OFF && tag!=CH_ON && !(id==103 && tag==CH_OPEN)) continue;
        on=tag==CH_ON;
        if (oso_chase_button(id)) {
            if (!oso_chase_input(m,id)) continue;
            action=id==86 ? (on ? oso_cs_clip(m,6,2,38,72) : oso_cs_clip(m,1,2,10,73)) :
                            oso_cs_clip(m,1,2,on ? 39 : 45,73);
            if (!action) continue;
            oso_sync_aiuser1(so,on);
        } else if (id==CH_DAM || id==63) {
            oso_sync_aiuser1(so,on);
        } else if (id==87 && oso_chase_laser(m)) {
            /* Render the actual consumer action, not the inverse of #86.
             * Never clear a zone, change d2 or run a local damage rule. */
            action=on ? oso_cs_clip(m,3,1,15,72) : oso_cs_clip(m,3,2,14,72);
        } else if (id==103 && tag!=CH_OFF) {
            action=on ? oso_cs_clip(m,1,1,20,72) : oso_cs_clip(m,2,1,16,72);
        } else if ((id==111 || id==112) && (k=oso_chase_ponton(m))) {
            action=on ? oso_cs_clip(m,2,1,k,72) : oso_cs_clip(m,1,1,20,72);
        }
        if (action) oso_cs_display(so,action);
    }
}

static HIE_tdstSuperObject *oso_chase_hero(unsigned seat)
{
    HIE_tdstSuperObject *h=oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones());
    return h && oso_mushroom_live(seat,h) && h->hGlobalMatrix && !HIE_fn_SO_bIsSuperimposed(h) &&
        !oso_shell_staged(h) && !oso_mine_staged(h) && !oso_ski_staged(h) &&
        !oso_razor_recovery_staged(h) ? h : NULL;
}

#ifdef OSO_WHALE_H
/* Pair 34, world/oso_chase.h after oso_chase_root. Both controllers
 * finish in their last intelligence. Neither needs another AI turn. */
static AI_tdstMind *oso_chase_grant_mind(HIE_tdstSuperObject *so,unsigned phases,
                                         unsigned fields,unsigned bytes)
{
    AI_tdstMind *m=oso_key_mind(so);
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    AI_tdstDsgVarInfo *info=oso_bast_fields(m,bytes,fields);
    unsigned i;
    if (!info || m->p_stReflex || m->p_stAIModel->p_stScriptAIReflex ||
        !(ai=m->p_stIntelligence) || ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        !(table=oso_mushroom_table(ai,phases)) || (*ai->p_p_stScriptAI)->ulNbComport!=phases ||
        ai->p_stCurrentComport!=table+phases-1 || ai->p_stCurrentSchedule) return NULL;
    for (i=0;i<fields;i++) if (info[i].eSaveType) return NULL;
    return m;
}

/* Snapshot of the native grant only. The caller owns the host, I5 entry,
 * pre-kill bit and same-turn reset checks. Never follow a Perso value. */
static int oso_chase_granted(HIE_tdstSuperObject *so)
{
    HIE_tdstSuperObject *code,*action;
    AI_tdstMind *b,*c,*a;
    AI_tdstNodeInterpret *init,*gate,*grant;
    AI_tdstListOfMacro *list;
    const char *lhs,*rhs;
    unsigned mask=GAM_C_SavedMiscFlags|GAM_C_AlwaysActive;
    if (oso_chase_map()!=10 || !(b=oso_chase_mind(so,33)) ||
        !oso_whale_tree(oso_chase_root(b,5,1,1),16,0x32bb5093u)) return 0;

    /* P354 resolves both lists. #143 retires (misc 11), #144 stays
     * AlwaysActive (78). GAM_C_Always is a different, rejected pool bit. */
    code=oso_ly_find(143,16,54,"DS1_GEN_PTC_CodeActif_Tonneau");
    action=oso_ly_find(144,16,52,"DS1_GEN_PTC_Action_Tonneau");
    if (!code || !action ||
        (oso_std(code)->ucMiscFlags&mask)!=(GAM_C_DesactivateAtAll|GAM_C_Activable) ||
        (oso_std(action)->ucMiscFlags&mask)!=(GAM_C_Active|GAM_C_Activable|GAM_C_AlwaysActive) ||
        !(oso_std(action)->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(c=oso_chase_grant_mind(code,2,9,3044)) ||
        !(a=oso_chase_grant_mind(action,1,13,40)) ||
        !oso_ly_link(c,6,1032,action) || !oso_ly_link(a,1,4,so)) return 0;

    /* I2r1 compares live integers. The serialized d4 is not its live value.
     * I1r1 clamps the accumulator; 7 awaiting consumption is not a grant. */
    lhs=oso_poloc_field(c,2,eDsgVarType_Integer,4);
    rhs=oso_poloc_field(c,4,eDsgVarType_Integer,4);
    if (!lhs || !rhs || lhs!=c->p_stDsgMem->p_cDsgMemBuffer+812 ||
        rhs!=c->p_stDsgMem->p_cDsgMemBuffer+1024 || memcmp(lhs,rhs,4) ||
        !oso_ly_value(c,7,1036,eDsgVarType_Integer,7) ||
        !oso_ly_value(a,0,0,eDsgVarType_Integer,3) ||
        !oso_ly_value(a,12,28,eDsgVarType_Integer,3) ||
        !oso_ly_value(a,2,8,eDsgVarType_Integer,16) ||
        !oso_ly_value(a,3,39,eDsgVarType_Boolean,0) ||
        !oso_ly_value(a,4,12,eDsgVarType_Integer,0) ||
        !oso_ly_value(a,6,16,eDsgVarType_Integer,0) ||
        !oso_ly_value(a,8,36,eDsgVarType_Boolean,0)) return 0;

    /* oso_whale_tree omits relocated operands. Bind the I2 destination
     * and both #144 casts separately, including the native grant macro. */
    init=oso_chase_root(c,1,1,1);
    gate=oso_chase_root(c,2,2,1);
    list=c->p_stAIModel->p_stListOfMacro;
    if (!list || list->ucNbMacro!=1 || !list->p_stMacro || !list->p_stMacro->p_stInitTree) return 0;
    grant=list->p_stMacro->p_stInitTree->p_stNodeInterpret;
    return oso_whale_tree(init,11,0x91e08299u) &&
        init[9].uParam.pComport==c->p_stIntelligence->p_stCurrentComport &&
        oso_whale_tree(gate,24,0xdfa10a6cu) && gate[8].uParam.p_stModel==a->p_stAIModel &&
        oso_whale_tree(oso_chase_root(c,2,2,2),3,0xb0904920u) &&
        oso_whale_tree(grant,13,0xc9ea1e16u) && grant[3].uParam.p_stModel==a->p_stAIModel &&
        oso_whale_tree(oso_chase_root(a,1,2,1),54,0x1e9db93fu) &&
        oso_whale_tree(oso_chase_root(a,1,2,2),4,0xb136a808u);
}

/* Chase_10: #144 grants #33 motion once, then sleeps. Its latched grant
 * survives #33's I5 self-kill, but OTI_Always reloads the disabled PC seed.
 * Bind both sides of that one synchronous think. Never change the seed,
 * the reset-frame mechanics decision, or the AI's next placement and rise. */
void *oso_chase_before_reset(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *m;
    if (!st || oso_chase_id(st)!=33 || !oso_whale_host() || !oso_impact_online() ||
        oso_scripted_entry() || !so->hGlobalMatrix || HIE_fn_SO_bIsSuperimposed(so) ||
        fn_h_StandardGameGetSuperObject(st)!=so || fn_ucStandardGameGetPlatFormType(st)!=1 ||
        fn_bStandardGameIsTooFar(st) || fn_ulStandardGameGetLastTrame(st)!=GAM_g_ulEngineTrameNumber ||
        st->ulSaveCustomBits!=0x002c9242ul ||
        (st->ulCustomBits&~GAM_C_CustBitOutOfVisibility)!=0x002c1242ul ||
        !(m=oso_chase_mind(so,33)) || oso_barrel_rule(m->p_stIntelligence)!=5 ||
        !oso_ly_value(m,0,0,eDsgVarType_Integer,4) ||
        !oso_ly_value(m,14,92,eDsgVarType_Integer,20) ||
        oso_key_bool(m,32,15)!=1 || !oso_chase_granted(so)) return NULL;
    return m;
}

void oso_chase_after_reset(void *actor,void *standard,void *before)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *m;
    if (!before || !st || st!=standard || oso_chase_id(st)!=33 ||
        fn_h_StandardGameGetSuperObject(st)!=so || fn_ucStandardGameGetPlatFormType(st)!=1 ||
        st->ulSaveCustomBits!=0x002c9242ul || st->ulCustomBits!=st->ulSaveCustomBits ||
        !oso_whale_host() || !oso_impact_online() || oso_scripted_entry() ||
        !(m=oso_chase_mind(so,33)) || m!=before || oso_barrel_rule(m->p_stIntelligence)!=2 ||
        fn_ulStandardGameGetLastTrame(st)==GAM_g_ulEngineTrameNumber ||
        oso_key_bool(m,32,15)!=0 || !oso_chase_granted(so)) return;
    fn_vStandardGameSetCustomBits(st,st->ulCustomBits&~GAM_C_CustBitNoMechanic);
}
#endif

/* I3r2 proposes speed after the host camera loses #33. Recheck support
 * after AI, before the ordinary mechanics vetoes. A nearby player or
 * the independent bit-28 start alone must not keep this platform moving. */
int oso_chase_ridden_motion(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *m;
    unsigned seat;
    if (!st || st->otObjectPersonalType!=32 || oso_chase_id(st)!=33 ||
        oso_seat() || !oso_impact_online() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_party_paused() || oso_scene_active() || oso_scripted_entry() ||
        oso_team_wipe() || oso_reconnecting() || g_stEngineStructure.xDemoMode ||
        !g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        !so->hGlobalMatrix || HIE_fn_SO_bIsHidden(so) || HIE_fn_SO_bIsSuperimposed(so) ||
        fn_h_StandardGameGetSuperObject(st)!=so || fn_ucStandardGameGetPlatFormType(st)!=1 ||
        fn_bStandardGameIsTooFar(st) || fn_ulStandardGameGetLastTrame(st)!=GAM_g_ulEngineTrameNumber ||
        !(m=oso_chase_mind(so,33)) || oso_barrel_rule(m->p_stIntelligence)!=3 ||
        !oso_whale_tree(oso_chase_root(m,3,2,1),23,0xb1e4de88u)) return 0;
    for (seat=2;seat<=4;seat++)
        if (oso_chase_hero(seat) && oso_live_support(seat)==so) return 1;
    return 0;
}

/* ia_dnm.c calls this only for frozen, unseen reactions. Never override
 * NoAI, NoAIWhenTooFar, an inactive sector, or the I5 visibility kill. */
int oso_chase_due(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st=oso_std(so);
    int id=oso_chase_id(st),p;
    AI_tdstMind *m;
    unsigned seat;
    if (!id || !oso_impact_online() || !so->hGlobalMatrix || GAM_g_bEngineFrozen ||
        GAM_g_bInGameMenu || oso_party_paused() || oso_scene_active() || oso_team_wipe() ||
        oso_reconnecting() || HIE_fn_SO_bIsSuperimposed(so) ||
        !(m=oso_chase_mind(so,id))) return 0;
    p=oso_barrel_rule(m->p_stIntelligence);
    if (oso_seat()) return (id==26 || id==32) && oso_chase_current(oso_snapshot_tick()) &&
        oso_chase_bridge(m,id);
    if (id==103) {
        if (p==5 || !oso_ly_link(m,0,0,oso_chase_find(131))) return 0;
    } else if (id==26 || id==32) {
        if (!oso_chase_bridge(m,id)) return 0;
    } else if (id!=31 && id!=33 && id!=53 && id!=136) return 0;
    for (seat=2;seat<=4;seat++) {
        HIE_tdstSuperObject *h=oso_chase_hero(seat);
        MTH3D_tdstVector delta;
        if (!h) continue;
        if (oso_live_support(seat)==so) return 1;
        MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(h->hGlobalMatrix),
                                  POS_fn_vGetTranslationVectorReadOnly(so->hGlobalMatrix));
        if (MTH_M_bLess(MTH3D_M_xNorm1Vector(&delta),
                        MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(st)))) return 1;
    }
    return 0;
}

typedef struct {
    OsoCollapseRun pin;
    unsigned long connection;
    int id;
} OsoChaseRun;
static OsoChaseRun *oso_chase_run;
void *oso_chase_running;

/* Reuse P116's identity/private storage test. Only pontons and network
 * barrels require support. No binding survives this non-yielding rule. */
static int oso_chase_pin(OsoChaseRun *r,unsigned seat,int bind)
{
    OsoCollapseRun *p=&r->pin;
    unsigned long socket;
    if (!oso_chase_hero(seat) || !(socket=oso_direct_connection(seat)) ||
        !oso_collapse_rider(p,seat,oso_campaign_live(1)&~oso_fresh_clones(),bind)) return 0;
    if (bind) r->connection=socket;
    return socket==r->connection;
}

AI_tdstNodeInterpret *oso_chase_node(HIE_tdstSuperObject *so,AI_tdstNodeInterpret *n,AI_tdstGetSetParam *v)
{
    OsoChaseRun *r=oso_chase_run;
    OsoCollapseRun *p;
    AI_tdstNodeInterpret *b;
    int target=0;
    if (!r || so!=r->pin.actor || g_p_stIntelligence!=r->pin.ai || g_ucIsInMacro || ucIsInSchedule ||
        g_ucNRule!=(r->id==87 ? 3 : 1))
        return NULL;
    p=&r->pin;
    b=p->root;
    if ((r->id==87 && (n==b+30 || n==b+36 || n==b+41 || n==b+47)) ||
        (r->id==CH_DAM && (n==b+14 || n==b+19 || n==b+32))) {
        if (p->lost || !oso_chase_pin(r,p->seat,0)) {
            p->lost=1;
            M_Full_GetSetParam_ActionReturn(v,C_ACTION_ENGINE_CONTINUE);
            return fn_p_stSkipThisArgument(n);
        }
    }
    if (r->id==87) target=n==b+3 || n==b+11 || n==b+31 || n==b+37 || n==b+42 || n==b+48;
    else if (r->id==CH_DAM) target=n==b+4 || n==b+9 || n==b+15 || n==b+20 || n==b+28 || n==b+33;
    else if (r->id==86) target=n==b+3;
    else if (r->id==111 || r->id==112) target=n==b+2;
    else {
        if (n==b+17 && (!p->seat || !oso_chase_pin(r,p->seat,0))) {
            /* Bit 28 can independently start the barrel without a rider. */
            M_Full_GetSetParam_ActionReturn(v,C_ACTION_ENGINE_CONTINUE);
            return b+22;
        }
        target=n==b+3 || n==b+19;
    }
    if (target) {
        M_GetSetParam_p_stEngineObjValue(v)=p->recipient;
        M_GetSetParam_Type(v)=E_vt_Perso;
        return n+1;
    }
    if (!p->seat && !p->released && n==b+2) {
        M_Full_GetSetParam_Integer(v,0);
        return b+6;
    }
    return NULL;
}

static void oso_chase_eval(OsoChaseRun *run,AI_tdstGetSetParam *v)
{
    OsoChaseRun *outer=oso_chase_run;
    OsoCollapseRun *p=&run->pin;
    oso_chase_run=run;
    oso_chase_running=p->actor;
    fn_p_stIntelligenceEvalTreeEngine(p->actor,p->root,v);
    oso_chase_run=outer;
    oso_chase_running=outer ? outer->pin.actor : NULL;
}

int oso_chase_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,AI_tdstNodeInterpret *n,
                   AI_tdstGetSetParam *v,int resume)
{
    int id=oso_chase_id(oso_std(so)),phase;
    AI_tdstMind *m;
    OsoChaseRun run={0};
    OsoCollapseRun *p=&run.pin;
    unsigned seat,rule=g_ucNRule;
    if (!id || !oso_impact_online() || !rule || !ai || !n || !so->hGlobalMatrix ||
        !(m=oso_chase_mind(so,id)) || m->p_stIntelligence!=ai || !oso_ly_rule(m,rule) ||
        !(phase=oso_barrel_rule(ai))) return 0;
    if (oso_seat()) {
        if (oso_chase_button(id)) return phase==1 ? 0 : -1;
        if (id==87) return phase==1 ? 0 : -1;
        if (id==103) return -1; /* WORLD + PLATFORM, no second collapse */
        if (id==111 || id==112) return phase==1 ? 0 : -1;
        if ((id==26 || id==32) && (phase==5 || phase==4))
            return oso_chase_poll(m,so,id,phase) ? 0 : -1;
        if (id==CH_DAM && phase==2 && rule<=2) return -1;
        if (oso_chase_map()==10 && phase==3 && rule==1) return -1;
        return 0;
    }
    if (resume || !g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        g_stEngineStructure.xDemoMode || !AI_M_GetRules(ai) ||
        rule>AI_M_GetNbRules(ai) || n!=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,rule-1))) return 0;
    run.id=id;
    p->actor=so;
    p->ai=ai;
    p->main=g_stEngineStructure.g_hMainActor;
    p->root=n;
    p->released=id==86 || id==87 || id==CH_DAM;
    if (id==86) {
        unsigned nearest=0;
        float best=MTH_C_InfinitPlus;
        if (phase!=6 || rule!=1 || !oso_chase_input(m,id) ||
            !oso_whale_tree(n,24,0x59c93754u)) return 0;
        for (seat=1;seat<=4;seat++) {
            HIE_tdstSuperObject *h=oso_chase_hero(seat);
            float d;
            if (h && (d=oso_morb_square(so,h))>=0 && d<best) { best=d; nearest=seat; }
        }
        /* A null Perso yields native positive infinity in DistanceToPerso. */
        if (nearest && !oso_chase_pin(&run,nearest,1)) p->recipient=NULL;
    } else if (id==87 || id==CH_DAM) {
        if (id==87 ? phase!=3 || rule!=3 || !oso_chase_laser(m) ||
                !oso_whale_tree(n,54,0xc7a6080au) :
            phase!=2 || rule!=1 || !oso_ly_link(m,4,60,p->main) ||
                !oso_whale_tree(n,39,0x27bdde18u)) return 0;
        /* Only the ZDE contact rule repeats. Test all bodies, not merely
         * the nearest. The original C24 controls all three collider writes. */
        for (seat=1;seat<=4;seat++) {
            p->lost=0;
            if (oso_chase_pin(&run,seat,1)) oso_chase_eval(&run,v);
        }
        return -1;
    } else {
        if (oso_chase_map()!=10 || rule!=1) return 0;
        if (id==111 || id==112) {
            if (phase!=2 || !oso_chase_ponton(m)) return 0;
        } else if ((id!=31 && id!=33 && id!=53 && id!=136) || phase!=3 ||
                   !oso_whale_tree(n,23,0xb1e4de88u) ||
                   n[19].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(p->main) ||
                   !oso_ly_value(m,2,8,eDsgVarType_Integer,2)) return 0;
        for (seat=1;seat<=4;seat++)
            if (oso_live_support(seat)==so && oso_chase_pin(&run,seat,1)) break;
        if (seat>4 && (id==111 || id==112)) return -1;
    }
    oso_chase_eval(&run,v);
    return 1;
}
#endif
#endif

#if defined(RAYMAN2_REGRESS) && (defined(OSO_BAST_FALL_VIEW) || defined(OSO_BAST_FALL_RANGE))
/* GameEng.c after oso_chase.h. Both experiments default off.
 * The fixed wrappers also occur in carry puzzles; d0 selects the DK path. */
#ifndef OSO_BAST_FALL_H
#define OSO_BAST_FALL_H

static int oso_fall_play(void)
{
    return !strcmp(g_stEngineStructure.szLevelName,"Bast_20") && oso_impact_online() &&
        gp_stDynamicWorld && gp_stInactiveDynamicWorld && !g_stEngineStructure.xDemoMode &&
        !g_stEngineStructure.g_hNextMainActor && !oso_party_paused() && !oso_reconnecting() &&
        !oso_life_wiped() && !oso_scene_active() && !oso_encounter_waiting() &&
        oso_encounter_kind()!=OSO_SCRIPTED_PART && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu;
}

static HIE_tdstSuperObject *oso_fall_local(long id)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    const unsigned char *p;
    int fuel;
    if ((id!=50 && id!=55) ||
        !(so=oso_ly_find(id,11,24,id==50 ? "OLP_Tonneau_DK" : "OLP_Tonneau_DK_2")) ||
        !(st=oso_std(so)) || st->ucPlatFormType || st->ucHitPoints || st->ucHitPointsMax ||
        st->ulSaveCustomBits!=0x04200280ul || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        st->eInitFlagWhenOutOfZone!=OI_WhenPlayerGoOutOfActionZone ||
        st->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerGoOutOfActionZone ||
        !oso_world_actor(so,oso_actor2()) || oso_bound_interaction(so) ||
        !(m=oso_key_mind(so)) || !m->p_stAIModel || oso_key_byte(m,9,0)!=1 ||
        !(p=oso_key_field(m,9,1,eDsgVarType_Integer,4)) ||
        !oso_mushroom_table(m->p_stIntelligence,9) || !oso_mushroom_table(m->p_stReflex,6) ||
        (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=9 ||
        (*m->p_stReflex->p_p_stScriptAI)->ulNbComport!=6) return NULL;
    memcpy(&fuel,p,4);
    return fuel==3000 ? so : NULL;
}

#ifdef OSO_BAST_FALL_RANGE
/* Only these two read operands can change. In particular I9 uses Ray
 * as the ORIGIN of a local-axis query. Never change the Me operand. */
static int oso_bast_fall_site(AI_tdstMind *m,void *next,int aim)
{
    AI_tdstIntelligence *ai=m->p_stIntelligence;
    AI_tdstComport *t=oso_mushroom_table(ai,9),*c;
    AI_tdstNodeInterpret *n;
    AI_tdstListOfMacro *mac=m->p_stAIModel->p_stListOfMacro;
    if (!t || !mac || !mac->p_stMacro || mac->ucNbMacro!=7 ||
        ai!=g_p_stIntelligence || g_ucNRule!=(aim ? 1 : 2) ||
        g_ucIsInMacro || ucIsInSchedule || oso_barrel_rule(m->p_stReflex)!=4) return 0;
    c=t+(aim ? 8 : 7);
    if (ai->p_stCurrentComport!=c || c->p_stSchedule ||
        c->ucNbRules!=(aim ? 1 : 2) || !c->p_stRules ||
        !(n=AI_M_GetNodeInterpret(c->p_stRules+!aim))) return 0;
    for (int j=0;j<(aim ? 29 : 7);++j) if (!n[j].ucDepth) return 0;
#define FALL_OP(i,d,k,v) (n[i].ucDepth==(d) && n[i].eType==(k) && n[i].uParam.lValue==(v))
    if (!aim) return next==n+4 && FALL_OP(0,1,0,0) && FALL_OP(1,2,1,6) &&
        FALL_OP(2,3,3,3) && FALL_OP(3,4,0,12) && n[4].ucDepth==3 &&
        n[4].eType==13 && n[4].uParam.xValue==2.f && FALL_OP(5,1,0,8) &&
        n[6].ucDepth==2 && n[6].eType==39 && n[6].uParam.p_stMacro==mac->p_stMacro+6 &&
        n[7].eType==8 && !n[7].ucDepth;
    return next==n+21 && FALL_OP(13,2,4,179) && n[14].eType==13 &&
        n[14].uParam.xValue==-40.f && FALL_OP(15,2,4,177) && FALL_OP(16,3,3,32) &&
        FALL_OP(17,4,2,24) && n[18].eType==23 && n[18].ucDepth==5 &&
        n[18].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) &&
        FALL_OP(19,5,3,4) && FALL_OP(20,6,0,11) && FALL_OP(21,4,12,-2) &&
        FALL_OP(22,4,12,2) && FALL_OP(27,2,4,69) && n[28].eType==28 &&
        n[28].uParam.pComport==t+7 && n[29].eType==8 && !n[29].ucDepth;
#undef FALL_OP
}

void *oso_fall_read(void *actor,void *origin,void *target,void *next,int aim)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor,*so=actor,*pick=main;
    MS_tdxHandleToStandardGame st;
    unsigned long sockets[4];
    float best;
    if (!main || oso_seat() || (aim ? (origin!=main || target!=so) : (origin!=so || target!=main)) ||
        !(st=oso_std(so)) || (st->otObjectPersonalType!=49 && st->otObjectPersonalType!=54) ||
        !oso_fall_play() || so!=oso_fall_local(st->otObjectPersonalType+1) ||
        so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix || !main->hGlobalMatrix ||
        (st->ucMiscFlags&7)!=6 || st->ulLastTrame!=GAM_g_ulEngineTrameNumber ||
        !oso_bast_fall_site(oso_key_mind(so),next,aim)) return aim ? origin : target;
    /* A passing native contact wins. Do no file I/O for distant probes. */
    best=oso_morb_square(so,main);
    if (!(best>=0.f && best<MTH_C_InfinitPlus) || (!aim && best<4.f)) return main;
    if (!aim) best=4.f;
    else if (!oso_chase_hero(1)) best=MTH_C_InfinitPlus;
    int checked=0;
    for (unsigned seat=2;seat<=4;++seat) {
        HIE_tdstSuperObject *h=oso_chase_hero(seat);
        float square;
        if (!h || !((square=oso_morb_square(so,h))>=0.f && square<best)) continue;
        if (!checked && !oso_direct_drivers(sockets)) return main;
        checked=1;
        if (!sockets[seat-1] || h!=oso_chase_hero(seat)) continue;
        best=square;
        pick=h;
    }
    return pick;
}
#endif

#ifdef OSO_BAST_FALL_VIEW
/* A stored object can move to the inactive list. Publish its explicit
 * non-activable row there too; a missing row never means "destroy". */
static int oso_fall_stored(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st)
{
    return (st->otObjectPersonalType==49 || st->otObjectPersonalType==54) &&
        !oso_seat() && !(st->ucMiscFlags&7) && oso_fall_play() &&
        so==oso_fall_local(st->otObjectPersonalType+1);
}

/* Only valid between begin and end of this dynamic traversal. */
static HIE_tdstSuperObject *oso_fall_owned[4];

static int oso_fall_skip(HIE_tdstSuperObject *so)
{
    return so && (so==oso_fall_owned[0] || so==oso_fall_owned[1] ||
                  so==oso_fall_owned[2] || so==oso_fall_owned[3]);
}

static void oso_fall_row(const OsoEntity *e)
{
    HIE_tdstSuperObject *so,*gen,*linked;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    tdxHandleToState action;
    const unsigned char *link;
    int side=e->id==50 ? 0 : 2;
    float xyz[]={e->pos.xX,e->pos.xY,e->pos.xZ};
    if (strcmp(e->family,"tonneau_boum") || strcmp(e->model,"BNT_TonneauFuse") ||
        e->hp || e->maximum || e->interaction || e->cast_pose ||
        (e->flags!=14 && e->flags!=8) ||
        !(xyz[0]>=43 && xyz[0]<=58 && xyz[1]>=-43 && xyz[1]<=-31 &&
          xyz[2]>=-86 && xyz[2]<=6) || !(so=oso_fall_local(e->id)) ||
        !(gen=oso_ly_find(side ? 49 : 51,17,23,side ? "OLP_Generateur_DK_2" : "OLP_Generateur_DK_1")) ||
        !(link=oso_key_field(oso_key_mind(gen),2,0,eDsgVarType_Perso,sizeof linked))) return;
    memcpy(&linked,link,sizeof linked);
    if (linked!=so || !(st=oso_std(so)) || !so->hGlobalMatrix || !so->hLocalMatrix ||
        !gp_stDynamicWorld->hGlobalMatrix || !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
        !obj->h_3dData || !obj->h_SectInfo || !obj->h_Dynam ||
        !fn_p_st3dDataGetCurrentFrame(obj->h_3dData) ||
        !(action=oso_cs_clip(oso_key_mind(so),9,1,10,72)) || !action->p_stAnim) return;
    unsigned state=st->ucMiscFlags&7;
    if (state!=0 && state!=2 && state!=6) return;
    if (state==6 && so->hFatherDyn!=gp_stDynamicWorld) return;
    if (e->flags==8) {
        if (state==6) fn_vDesactiveAnObject(obj);
        else if (state==2) fn_vStandardGameSetIsActivable(st,0);
    } else {
        if (!fn_h3dDataGetWantedState(obj->h_3dData)) return;
        if (state!=6) fn_vForceActiveAnObject(obj);
        if (so->hFatherDyn!=gp_stDynamicWorld || (st->ucMiscFlags&7)!=6 ||
            !oso_view_place(so,xyz)) return;
        oso_cs_display(so,action);
    }
    oso_fall_owned[side]=so;
    oso_fall_owned[side+1]=gen;
}

static void oso_fall_begin(void)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    const char *line;
    long hp[2],n,partial;
    unsigned long tick;
    float position[3];
    int seat=oso_seat();
    memset(oso_fall_owned,0,sizeof oso_fall_owned);
    if (seat<1 || seat>4 || !oso_fall_play() || !oso_snapshot_epoch() ||
        oso_link_stalled() || !oso_position(seat,position) ||
        !oso_level() || strcmp(oso_level(),"Bast_20") || !(line=oso_world_line()) ||
        !oso_decode_world(line,rows,hp,&tick,&n,&partial) || partial ||
        tick!=oso_snapshot_tick()) return;
    for (long i=0;i<n;++i)
        if (rows[i].id==50 || rows[i].id==55) oso_fall_row(rows+i);
}
#endif
#endif
#endif
