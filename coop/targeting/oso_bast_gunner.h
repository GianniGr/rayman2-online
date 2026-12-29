/* GameEng.c, after oso_bast_barrel.h. PC Bast_20 #27/#81 and Water_10 #24.
 * See bast_gunner_profiles.py and qa/p274_combat.py for the PC node sites. */
#ifndef OSO_BAST_GUNNER_H
#define OSO_BAST_GUNNER_H

/* Preserve the native I15 -> I16 (alert) and I8 -> KillPerso (defeat)
 * distinction. Only #81 feeds #80. Never infer defeat from HP zero alone. */
static int oso_gunner_packet(const OsoEntity *e,int partial)
{
    if (!oso_bast_guard(g_stEngineStructure.szLevelName,e->id-1,e->family,e->model)) return 0;
    if (partial || oso_reconnecting() || e->maximum!=3 || e->hp<0 || e->hp>3 ||
        (e->flags&GAM_C_Always)) return -1;
    if ((e->flags&7)==3) return (!e->hp || e->id==27) && !e->interaction ? 1 : -1;
    if ((e->flags&7)!=6 || (e->interaction &&
        (e->id!=81 || (e->interaction!=1 && e->interaction!=3)))) return -1;
    return 1;
}

static void oso_gunner_signal(MS_tdxHandleToStandardGame s,const OsoEntity *e)
{
    if (e->id!=81 || s->otObjectPersonalType!=80 ||
        s->otObjectFamilyType!=18 || s->otObjectModelType!=25) return;
    if (e->flags&GAM_C_DesactivateAtAll) s->ulCustomBits|=GAM_C_CustBitAIUser2;
    else if (e->interaction==3) s->ulCustomBits|=GAM_C_CustBitAIUser1;
    else if (e->interaction==1) s->ulCustomBits&=~GAM_C_CustBitAIUser1;
}

/* A fresh or unbound clone must neither win by proximity nor disqualify
 * another guest. Use the same seat checks for selection and flight. */
static int oso_gunner_guest(int seat,OsoChargePilot *pilot)
{
    HIE_tdstSuperObject *hero;
    unsigned bit;
    if (seat<2 || seat>4) return 0;
    bit=1u<<(seat-1);
    if (!(oso_active_roster()&bit) || (oso_fresh_clones()&bit) ||
        !oso_attack_allowed(seat) || !oso_charge_binding(seat,pilot)) return 0;
    hero=pilot->hero;
    return hero!=g_stEngineStructure.g_hMainActor && hero->hGlobalMatrix &&
        !HIE_fn_SO_bIsSuperimposed(hero) && !oso_shell_staged(hero) && !oso_mine_staged(hero) &&
        !oso_ski_staged(hero) && !oso_razor_recovery_staged(hero);
}

static int oso_gunner_candidate(int seat)
{
    OsoChargePilot pilot;
    return oso_gunner_guest(seat,&pilot);
}

static int oso_gunner_survivors(void)
{
    /* The retained clone template is not itself proof of a live P1. */
    if (oso_seat() || !oso_impact_online() || !gp_stDynamicWorld ||
        !g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        g_stEngineStructure.xDemoMode || oso_scene_active() || oso_encounter_kind()!=OSO_FREE_PLAY ||
        oso_party_paused() || oso_life_wiped() || oso_reconnecting() ||
        oso_living_hero(oso_player_actor(1),1u)) return 0;
    for (int seat=2;seat<=4;seat++) if (oso_gunner_candidate(seat)) return 1;
    return 0;
}

/* Ordinary FRH_sbire_gnak already has nearest-hero range queries. Only
 * bind its cached Ray reads and SUN_basic when the party has lost P1. */
static int oso_water_gunner(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    return s && s->otObjectPersonalType==23 && s->otObjectFamilyType==16 &&
        s->otObjectModelType==22 && !strcmp(g_stEngineStructure.szLevelName,"Water_10") &&
        s->h_SuperObject==so && s->ucHitPoints && s->ucHitPoints<=s->ucHitPointsMax &&
        oso_gunner_survivors();
}

static int oso_gunner_aim(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    if (!s || s->h_SuperObject!=so || !s->ucHitPoints || s->ucHitPoints>3 || s->ucHitPointsMax!=3 ||
        (s->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active) return 0;
    switch (oso_grapple_phase(so)) {
    case 2: case 3: case 4: case 9: case 10: case 15:
#ifdef OSO_FRH_TARGETING
        if (oso_guard_mixed(so)) return 1;
#endif
        return oso_gunner_survivors();
    default: return 0;
    }
}

/* Snapshot the actual winner of oso_react_enemy, before AI or allocation
 * can nest. Never re-elect a target at F66, or on a later flight tick. */
static const OsoChargePilot *oso_gunner_selected;
static HIE_tdstSuperObject *oso_gunner_actor;

static void oso_gunner_react(HIE_tdstSuperObject *so,int seat)
{
    OsoChargePilot pilot;
    const OsoChargePilot *previous=oso_gunner_selected;
    HIE_tdstSuperObject *caller=oso_gunner_actor;
    if (!oso_gunner_guest(seat,&pilot) || pilot.hero!=oso_enemy.target) return;
    oso_gunner_selected=&pilot;
    oso_gunner_actor=so;
    fn_vMakeCharacterReact(so);
    oso_gunner_actor=caller;
    oso_gunner_selected=previous;
}

/* No pointer into a clone is written into either actor's DSG memory.
 * SUN_basic uses its own d1 for both the range test and the three
 * recipient expressions. Bind that flight to one allocation and connection. */
typedef struct {
    HIE_tdstSuperObject *shot,*guard,*root;
    uint64_t serial;
    unsigned long frame;
    OsoChargePilot pilot;
} OsoGunnerShot;
static OsoGunnerShot oso_gunner_shots[1024],*oso_gunner_current;

enum { OSO_GUNNER_NONE, OSO_GUNNER_BAST, OSO_GUNNER_SHOT, OSO_GUNNER_WATER };
static AI_tdstNodeInterpret *oso_gunner_tree(HIE_tdstSuperObject *so,int phase,int kind)
{
    int water=kind==OSO_GUNNER_WATER, child=kind==OSO_GUNNER_SHOT;
    unsigned field=water || child ? 1 : 2;
    AI_tdstMind *m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(so));
    AI_tdstDsgVarInfo *v=child ? oso_bast_fields(m,130,18) :
        water ? oso_bast_fields(m,267,60) : oso_bast_fields(m,231,48);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    if (!v || v[field].eDsgVarTypeId!=9 || v[field].ulOffsetInDsgMem!=4*field ||
        (g_ucNRule!=1 && !(water && g_ucNRule==2)) || ucIsInSchedule || g_ucIsInMacro ||
        !(ai=m->p_stIntelligence) || ai!=g_p_stIntelligence ||
        ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=(child ? 6u : water ? 17u : 16u) ||
        !(c=table->p_stComport) || phase<1 || (unsigned)phase>table->ulNbComport) return NULL;
    c+=phase-1;
    if (ai->p_stCurrentComport!=c || c->p_stSchedule || c->ucNbRules<g_ucNRule || !c->p_stRules) return NULL;
    return c->p_stRules[g_ucNRule-1].p_stNodeInterpret;
}

#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && defined(OSO_FRH_TARGETING)
/* Host GameEng.c, inside oso_bast_gunner.h after oso_gunner_tree.
 * The native interpreter owns the action timer, lead, F66 and all hit writes. */
#ifndef OSO_FRH_H
#define OSO_FRH_H
#if defined(OSO_CONTACT_GUEST) || defined(OSO_FIRE_GUEST)
#error Host only
#endif
typedef struct {
    const char *map;
    int id,family,model,sun;
} OsoFrhSite;
static const OsoFrhSite oso_frh_sites[]={
    {"Bast_20",53,18,38,11},{"Bast_20",59,18,38,11},
    {"GLob_20",47,21,38,17},{"Learn_31",33,20,26,15},
    {"Learn_40",60,20,36,16},{"Learn_40",61,20,36,16},{"Learn_40",63,20,36,16},
    {"Plum_00",37,22,28,12},{"Plum_00",38,22,28,12},{"Plum_00",77,22,28,12},
    {"Water_10",24,16,22,12},{"Whale_00",37,18,26,12}
};
#define OSO_FRH_COUNT (sizeof oso_frh_sites/sizeof *oso_frh_sites)
typedef struct {
    HIE_tdstSuperObject *actor,*main,*world;
    AI_tdstIntelligence *ai;
    const OsoFrhSite *site;
    long submap;
    OsoChargePilot target;
    int ready;
} OsoFrhBurst;
typedef struct {
    OsoFrhBurst burst;
    AI_tdstNodeInterpret *tree;
    uint64_t before;
    int used;
} OsoFrhLaunch;
typedef struct {
    OsoGunnerShot shot;
    HIE_tdstSuperObject *main;
    const OsoFrhSite *site;
    void *model;
    long submap;
    int phase;
} OsoFrhFlight;
static OsoFrhBurst oso_frh_bursts[OSO_FRH_COUNT];
static OsoFrhLaunch *oso_frh_launch;
static OsoFrhFlight oso_frh_flights[1024];

void oso_frh_reset(void)
{
    memset(oso_frh_bursts,0,sizeof oso_frh_bursts);
    memset(oso_frh_flights,0,sizeof oso_frh_flights);
    oso_frh_launch=NULL;
}

static int oso_frh_play(void)
{
    return !oso_seat() && getenv("OSO_PLAYERS") && oso_impact_online() && gp_stDynamicWorld &&
        g_stEngineStructure.g_hMainActor && !g_stEngineStructure.g_hNextMainActor &&
        !g_stEngineStructure.xDemoMode && !oso_scene_active() && !oso_encounter_waiting() &&
        oso_encounter_kind()==OSO_FREE_PLAY && !oso_party_paused() && !oso_life_wiped() && !oso_reconnecting();
}

/* PC DSG Perso stores the superobject. The evaluator exposes its engine
 * object. Never replace a level link, a deliberately changed d1 or a setter. */
static AI_tdstMind *oso_frh_ray(HIE_tdstSuperObject *so,int child)
{
    AI_tdstMind *m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(so));
    AI_tdstDsgVarInfo *v=child ? oso_bast_fields(m,130,18) : oso_bast_fields(m,267,60);
    HIE_tdstSuperObject *d1;
    if (!v || v[1].ulOffsetInDsgMem!=4 || v[1].eDsgVarTypeId!=9 || v[1].eSaveType) return NULL;
    memcpy(&d1,m->p_stDsgMem->p_cDsgMemBuffer+4,sizeof d1);
    return d1 && d1==g_stEngineStructure.g_hMainActor ? m : NULL;
}

static const OsoFrhSite *oso_frh_site(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    char f[16],m[16];
    if (!s || s->h_SuperObject!=so || (s->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active)
        return NULL;
    for (unsigned i=0;i<OSO_FRH_COUNT;i++) {
        const OsoFrhSite *p=oso_frh_sites+i;
        if (s->otObjectPersonalType==p->id-1 && s->otObjectFamilyType==p->family &&
            s->otObjectModelType==p->model && !strcmp(g_stEngineStructure.szLevelName,p->map) &&
            oso_fixed_combat_identity(so,f,m) && !strcmp(f,"pirate_sbire") && !strcmp(m,"FRH_sbire_gnak"))
            return p;
    }
    return NULL;
}

static int oso_frh_filter(HIE_tdstSuperObject *so)
{
    /* No change to eligibility for the separate barrel, waypoint,
     * running or defeat reactions. A same-frame entry to I6 still
     * validates the actual winner at the point of commitment. */
    return oso_frh_site(so) && oso_grapple_phase(so)==6 && oso_frh_play() && oso_frh_ray(so,0);
}

/* Same applied connection test for P1 and guests. Never elect at F66. */
static int oso_frh_pilot(int seat,OsoChargePilot *out)
{
    HIE_tdstSuperObject *hero;
    MS_tdxHandleToStandardGame s;
    if (seat<1 || seat>4 || !(oso_active_roster()&(1u<<(seat-1))) ||
        !oso_attack_allowed(seat) || !(seat==1 ? oso_charge_binding(1,out) : oso_gunner_guest(seat,out)))
        return 0;
    hero=out->hero;
    if (!(s=oso_std(hero)) || s->h_SuperObject!=hero || !hero->hGlobalMatrix ||
        s->otObjectFamilyType || s->otObjectModelType || s->ucHitPoints>s->ucHitPointsMax ||
        HIE_fn_SO_bIsSuperimposed(hero) || oso_shell_staged(hero) || oso_ski_staged(hero) ||
        oso_mine_staged(hero) || oso_razor_recovery_staged(hero)) return 0;
    return seat==1 ? hero==g_stEngineStructure.g_hMainActor :
        (s->ucMiscFlags&GAM_C_Always) && s->otObjectPersonalType>=C_AlwaysObjectType;
}

static int oso_frh_candidate(int seat)
{
    OsoChargePilot p;
    return oso_frh_pilot(seat,&p);
}

static int oso_frh_same(const OsoChargePilot *p)
{
    OsoChargePilot now;
    return oso_frh_play() && oso_frh_pilot(p->seat,&now) && now.hero==p->hero &&
        now.owner==p->owner && now.generation==p->generation && now.lease==p->lease &&
        now.session==p->session && now.revision==p->revision && now.tick>=p->tick;
}

/* PC rule layout, ignoring cached skips and relocated operands. Check
 * relevant pointer operands separately. Stop at an early terminator. */
static int oso_frh_shape(AI_tdstNodeInterpret *t,unsigned count,uint32_t expected)
{
    uint32_t h=0;
    if (!t) return 0;
    for (unsigned i=0;i<count;i++) {
        if (!t[i].ucDepth || t[i].eType==8) return 0;
        h=(h*16777619u)^((uint32_t)t[i].ucDepth<<24)^((uint32_t)t[i].eType<<16)^
            (t[i].eType<23 ? (uint32_t)t[i].uParam.lValue : 0u);
    }
    return !t[count].ucDepth && t[count].eType==8 && h==expected;
}

/* I7.1: IsPersoInList(d46,d1) gates the MainActor collider report.
 * Snapshot only the current reaction's elected guest. Do not borrow the
 * I10 launch or publish a gunner binding to other reads during this rule. */
typedef struct {
    HIE_tdstSuperObject *actor,*main,*world;
    const OsoFrhSite *site;
    AI_tdstNodeInterpret *tree;
    long submap;
    OsoChargePilot target;
} OsoFrhContact;
static const OsoFrhContact *oso_frh_contact;

static void *oso_frh_melee(const OsoFrhContact *p,void *object)
{
    HIE_tdstSuperObject *actor=p->actor;
    MS_tdxHandleToStandardGame s;
    if (!object || actor!=oso_enemy.actor || !oso_enemy.pirate || oso_enemy.spatial_only ||
        oso_enemy.target!=p->target.hero || p->main!=g_stEngineStructure.g_hMainActor ||
        p->world!=gp_stDynamicWorld || p->submap!=g_stEngineStructure.lSubMapNumber ||
        g_ucNRule!=1 || !oso_frh_same(&p->target) || oso_frh_site(actor)!=p->site ||
        object!=HIE_fn_hGetSuperObjectObject(p->main) || !oso_frh_ray(actor,0) ||
        !(s=oso_std(actor)) || !s->ucHitPoints || s->ucHitPoints>s->ucHitPointsMax ||
        oso_grapple_phase(actor)!=7 || oso_gunner_tree(actor,7,OSO_GUNNER_WATER)!=p->tree ||
        ((AI_tdstComport *)g_p_stIntelligence->p_stCurrentComport)->ucNbRules!=2 ||
        !oso_frh_shape(p->tree,45,0xd3856bd9u)) return object;
    return HIE_fn_hGetSuperObjectObject(oso_aim_at(actor,p->main));
}

static int oso_frh_sun(const OsoFrhSite *site,AI_tdstNodeInterpret *tree)
{
    tdstEngineObject *model=tree[64].uParam.p_stEngObjValue;
    MS_tdxHandleToStandardGame s;
    AI_tdstMind *m;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    char f[16],name[16];
    if (!model || model!=tree[104].uParam.p_stEngObjValue ||
        !(s=model->h_StandardGame) || !(s->ucMiscFlags&GAM_C_Always) ||
        s->otObjectFamilyType!=6 || s->otObjectModelType!=site->sun ||
        s->otObjectPersonalType!=site->sun || !(m=oso_bast_mind(model)) || !m->p_stAIModel ||
        !(table=m->p_stAIModel->p_stScriptAIIntell) || table->ulNbComport!=6 ||
        !(c=table->p_stComport)) return 0;
    for (unsigned j=0;j<145;j++)
        if (tree[j].eType==35 && tree[j].uParam.p_stModel!=m->p_stAIModel) return 0;
    oso_type_label(f,6,0);
    oso_type_label(name,site->sun,1);
    return !strcmp(f,"faisceau") && !strcmp(name,"SUN_basic") &&
        !c[1].p_stSchedule && c[1].ucNbRules==1 && c[1].p_stRules &&
        !c[2].p_stSchedule && c[2].ucNbRules==1 && c[2].p_stRules &&
        oso_frh_shape(c[1].p_stRules->p_stNodeInterpret,158,0xb58592a2u) &&
        oso_frh_shape(c[2].p_stRules->p_stNodeInterpret,155,0x6d1b95f9u);
}

extern AI_tdstNodeInterpret *oso_collapse_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
    AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);

AI_tdstNodeInterpret *oso_frh_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int resume)
{
    const OsoFrhSite *site;
    OsoFrhBurst *b;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *next;
    int phase;
    if (!actor || actor!=oso_enemy.actor || !oso_enemy.pirate || oso_enemy.spatial_only ||
        !oso_enemy.target || oso_seat() || !getenv("OSO_PLAYERS") || ai!=g_p_stIntelligence ||
        ucIsInSchedule || g_ucIsInMacro || !(site=oso_frh_site(actor)))
        goto native;
    b=oso_frh_bursts+(site-oso_frh_sites);
    m=oso_frh_ray(actor,0);
    if (!m || ai!=m->p_stIntelligence) {
        if (!m) *b=(OsoFrhBurst){0};
        goto native;
    }
    phase=oso_grapple_phase(actor);
    if (phase!=9 && phase!=10) *b=(OsoFrhBurst){0};
    /* I9 resumes its ExecuteAction at +0, then can re-enter I10 in
     * this same reaction. No other continuation is a launch site. */
    if ((resume && phase!=9) || !tree || tree!=oso_gunner_tree(actor,phase,OSO_GUNNER_WATER)) goto native;
    c=(*ai->p_p_stScriptAI)->p_stComport;
    if (phase==7 && g_ucNRule==1 && c[6].ucNbRules==2 && oso_frh_play() &&
        oso_enemy.target!=g_stEngineStructure.g_hMainActor && oso_frh_shape(tree,45,0xd3856bd9u)) {
        OsoFrhContact hit={actor,g_stEngineStructure.g_hMainActor,gp_stDynamicWorld,
                           site,tree,g_stEngineStructure.lSubMapNumber,{0}};
        const OsoFrhContact *outer=oso_frh_contact;
        for (int seat=2;seat<=4;seat++) if (oso_player_actor(seat)==oso_enemy.target) {
            if (!oso_frh_pilot(seat,&hit.target)) goto native;
            oso_frh_contact=&hit;
            next=oso_collapse_rule(actor,ai,tree,value,resume);
            oso_frh_contact=outer;
            return next;
        }
    }
    if (phase==6 && g_ucNRule==2 && oso_frh_play() &&
        c[5].ucNbRules==2 && oso_frh_shape(tree,48,0x79b491d4u) && tree[38].uParam.pComport==c+9 &&
        c[9].ucNbRules==2 && !c[9].p_stSchedule && c[9].p_stRules &&
        oso_frh_shape(c[9].p_stRules[1].p_stNodeInterpret,2,0xdc506c9fu) &&
        c[9].p_stRules[1].p_stNodeInterpret[1].uParam.pComport==c+8) {
        OsoFrhBurst pick={actor,g_stEngineStructure.g_hMainActor,gp_stDynamicWorld,ai,site,
                          g_stEngineStructure.lSubMapNumber,{0},1};
        for (int seat=1;seat<=4;seat++) if (oso_player_actor(seat)==oso_enemy.target) {
            if (!oso_frh_pilot(seat,&pick.target)) pick.target=(OsoChargePilot){0};
            break;
        }
        next=oso_collapse_rule(actor,ai,tree,value,resume);
        /* Commit only after the actual transition. Mere range checks,
         * movement, recovery and melee have no authority over a shot. */
        if (ai->p_stPrevComport==c+5 && ai->p_stCurrentComport==c+9) *b=pick;
        return next;
    }
    if (b->actor!=actor || b->ai!=ai || b->site!=site || g_ucNRule!=1) goto native;
    if (phase==9 && c[8].ucNbRules==1 && oso_frh_shape(tree,33,0x69bf167du) &&
        tree[26].uParam.pComport==c+5 && tree[32].uParam.pComport==c+9) {
        if (!oso_frh_same(&b->target)) b->target=(OsoChargePilot){0};
        next=oso_collapse_rule(actor,ai,tree,value,resume);
        if (ai->p_stCurrentComport==c+9 && ai->p_stPrevComport==c+8) b->ready=1;
        else if (ai->p_stCurrentComport!=c+8) *b=(OsoFrhBurst){0};
        return next;
    }
    if (phase==10 && oso_frh_shape(tree,145,0x5e1c44e7u)) {
        OsoFrhLaunch run={*b,tree,oso_bast_barrel_epoch(),0},*outer=oso_frh_launch;
        HIE_tdstSuperObject *old=oso_enemy.target,*caller=oso_gunner_actor;
        const OsoChargePilot *pilot=oso_gunner_selected;
        MS_tdxHandleToStandardGame s=oso_std(actor);
        b->ready=0;
        if (!run.burst.ready || !s->ucHitPoints || s->ucHitPoints>s->ucHitPointsMax ||
            b->world!=gp_stDynamicWorld || b->main!=g_stEngineStructure.g_hMainActor ||
            b->submap!=g_stEngineStructure.lSubMapNumber || !oso_frh_same(&b->target) ||
            !oso_frh_sun(site,tree)) {
            /* A lost commitment must not fire at native Ray. Let I10r2
             * and I9 run normally, without changing counters or waits. */
            b->target=(OsoChargePilot){0};
            M_Full_GetSetParam_ActionReturn(value,C_TREE_FINISHED);
            return tree+145;
        }
        /* Reuse the verified Water I10 d1 sites and the ordinary F3 hook.
         * +97/+144 still copy native Ray. Only this one rule sees the pin. */
        oso_frh_launch=&run;
        oso_gunner_selected=&run.burst.target;
        oso_gunner_actor=actor;
        oso_enemy.target=run.burst.target.hero;
        next=oso_collapse_rule(actor,ai,tree,value,resume);
        oso_enemy.target=old;
        oso_gunner_actor=caller;
        oso_gunner_selected=pilot;
        oso_frh_launch=outer;
        return next;
    }
native:
    return oso_collapse_rule(actor,ai,tree,value,resume);
}

/* Existing post-F66 callback. The allocator and FIRE1 remain untouched. */
static int oso_frh_spawn(void *actor,void *operand,HIE_tdstSuperObject *so,void *next)
{
    OsoFrhLaunch *r=oso_frh_launch;
    OsoFrhBurst *b;
    MS_tdxHandleToStandardGame s;
    AI_tdstMind *m;
    uint64_t serial;
    unsigned long i;
    if (!r || actor!=r->burst.actor) return 0;
    b=&r->burst;
    if (r->used || !so || !operand || actor!=oso_enemy.actor || b->target.hero!=oso_enemy.target ||
        g_ucNRule!=1 || oso_gunner_tree(actor,10,OSO_GUNNER_WATER)!=r->tree ||
        (next!=r->tree+66 && next!=r->tree+106) || operand!=r->tree[64].uParam.p_stEngObjValue ||
        !(s=oso_std(so)) || s->h_SuperObject!=so || s->otObjectFamilyType!=6 ||
        s->otObjectModelType!=b->site->sun || !(s->ucMiscFlags&GAM_C_Always) ||
        s->otObjectPersonalType<C_AlwaysObjectType) return 1;
    i=s->otObjectPersonalType-C_AlwaysObjectType;
    if (i>=1024 || !(serial=oso_bast_barrel_serial(i,so,actor)) || serial<=r->before) return 1;
    r->used=1;
    m=oso_bast_mind(operand);
    if (!m || !m->p_stAIModel) return 1;
    oso_frh_flights[i]=(OsoFrhFlight){{so,actor,b->world,serial,GAM_g_ulEngineTrameNumber,b->target},
        b->main,b->site,m->p_stAIModel,b->submap,next==r->tree+66 ? 3 : 2};
    return 1;
}

static int oso_frh_flight(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    OsoFrhFlight *f;
    OsoGunnerShot shot,*previous;
    AI_tdstMind *m;
    unsigned long i;
    int phase;
    long mode;
    if (!s || oso_seat() || s->otObjectPersonalType<C_AlwaysObjectType || s->otObjectFamilyType!=6)
        return 0;
    i=s->otObjectPersonalType-C_AlwaysObjectType;
    if (i>=1024) return 0;
    f=oso_frh_flights+i;
    shot=f->shot;
    if (!shot.serial || so!=shot.shot || shot.root!=gp_stDynamicWorld ||
        f->submap!=g_stEngineStructure.lSubMapNumber || strcmp(f->site->map,g_stEngineStructure.szLevelName) ||
        s->h_SuperObject!=so || s->otObjectModelType!=f->site->sun ||
        (s->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=(GAM_C_Active|GAM_C_Always) ||
        shot.serial!=oso_charge_serial(i,so,shot.guard,shot.frame)) return 0;
    phase=oso_grapple_phase(so);
    /* A different SUN mode or a fixed recipient is outside our remit. */
    if (phase!=1 && phase!=f->phase) {
        f->shot.serial=0;
        return 0;
    }
    if (f->main==g_stEngineStructure.g_hMainActor) {
        m=oso_frh_ray(so,1);
        if (!m || m->p_stAIModel!=f->model) {
            f->shot.serial=0;
            return 0;
        }
        /* I1 immediately dispatches to I2 or I3. Reject homing, flash
         * and other uses of the same SUN model before its first rule. */
        memcpy(&mode,m->p_stDsgMem->p_cDsgMemBuffer,sizeof mode);
        if (mode!=(f->phase==2 ? 1 : 3)) {
            f->shot.serial=0;
            return 0;
        }
    }
    if (f->main!=g_stEngineStructure.g_hMainActor || !oso_frh_same(&shot.pilot)) {
        f->shot.serial=0;
        fn_vKillEngineObjectOrAlwaysByPointer(HIE_fn_hGetSuperObjectObject(so));
        return 1;
    }
    previous=oso_gunner_current;
    oso_gunner_current=&shot;
    oso_react_enemy(so);
    oso_gunner_current=previous;
    return 1;
}
#endif
#endif
#if defined(OSO_FRH_TARGETING)
/* Only admit an intact, Ray-linked OLD guard with an applied P1 and
 * at least one other eligible pilot. I15 still owns its range and alert. */
static int oso_guard_mixed(HIE_tdstSuperObject *so)
{
    AI_tdstMind *m;
    AI_tdstDsgVarInfo *v;
    HIE_tdstSuperObject *ray;
    if (!oso_guard_standard(oso_std(so)) || !oso_frh_play() || !oso_frh_candidate(1))
        return 0;
    m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(so));
    v=oso_bast_fields(m,231,48);
    if (!v || v[2].eDsgVarTypeId!=9 || v[2].ulOffsetInDsgMem!=8 || v[2].eSaveType)
        return 0;
    memcpy(&ray,m->p_stDsgMem->p_cDsgMemBuffer+8,sizeof ray);
    if (ray!=g_stEngineStructure.g_hMainActor) return 0;
    for (int seat=2;seat<=4;seat++) if (oso_frh_candidate(seat)) return 1;
    return 0;
}
#endif

static int oso_gunner_kind(HIE_tdstSuperObject *so)
{
    if (!so || so!=oso_gunner_actor || so!=oso_enemy.actor || !oso_enemy.pirate || oso_enemy.spatial_only ||
        !oso_gunner_selected || oso_gunner_selected->hero!=oso_enemy.target) return OSO_GUNNER_NONE;
    return oso_guard_standard(oso_std(so)) ? OSO_GUNNER_BAST : OSO_GUNNER_WATER;
}

void *oso_gunner_state(void *actor,void *node,void *query)
{
    AI_tdstNodeInterpret *t;
    int kind=oso_gunner_kind(actor),water=kind==OSO_GUNNER_WATER,offset=water ? 3 : 37;
    if (kind && query==g_stEngineStructure.g_hMainActor && g_ucNRule==(water ? 2 : 1) &&
        (t=oso_gunner_tree(actor,water ? 6 : 3,kind)) && node==t+offset &&
        t[offset].eType==11 && t[offset].uParam.lValue==78)
        return oso_aim_at(actor,query);
    return query;
}

void *oso_gunner_read(void *actor,void *node,void *object)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor,*hero;
    AI_tdstNodeInterpret *t;
    int phase,child=oso_gunner_current && actor==oso_gunner_current->shot;
    int kind=child ? OSO_GUNNER_SHOT : oso_gunner_kind(actor);
#ifdef OSO_FRH_TARGETING
    if (oso_frh_contact && actor==oso_frh_contact->actor && node==oso_frh_contact->tree+10)
        return oso_frh_melee(oso_frh_contact,object);
#endif
    if (!kind || !object || !main ||
        object!=HIE_fn_hGetSuperObjectObject(main) || !node ||
        ((AI_tdstNodeInterpret *)node)->eType!=11 ||
        ((AI_tdstNodeInterpret *)node)->uParam.lValue!=(kind==OSO_GUNNER_BAST ? 2 : 1)) return object;
    phase=oso_grapple_phase(actor);
    if (!(t=oso_gunner_tree(actor,phase,kind))) return object;
    if (child) {
        if (phase!=2 && phase!=3) return object;
        if (phase==2) t+=3;
        if (node!=t+11 && node!=t+18 && node!=t+23 && node!=t+29) return object;
        hero=oso_gunner_current->pilot.hero;
    } else if (kind==OSO_GUNNER_WATER) {
        /* Sighting, I6 nearest waypoint origin, I7 melee list, I10 lead.
         * +97/+144 still copy native Ray to SUN_basic, never a clone. */
        if (g_ucNRule==2) {
            if (phase!=8 || node!=t+40) return object;
        } else if (!((phase==5 && node==t+22) ||
                     (phase==6 && (node==t+98 || node==t+121 || node==t+137)) ||
#ifndef OSO_FRH_TARGETING
                     (phase==7 && node==t+10) ||
#endif
                     (phase==10 && (node==t+15 || node==t+28 || node==t+44)) ||
                     (phase==16 && node==t+99))) return object;
        hero=oso_aim_at(actor,main);
    } else {
        /* Position/velocity and the melee list test only. In particular
         * leave both child.d1 = d2 assignments at +91/+138 alone. */
        if (!((phase==3 && node==t+8) || (phase==4 && node==t+4) ||
              (phase==9 && (node==t+15 || node==t+28)) ||
              (phase==10 && node==t+10))) return object;
        hero=oso_aim_at(actor,main);
    }
    return HIE_fn_hGetSuperObjectObject(hero);
}

void oso_gunner_spawn(void *actor,void *operand,void *child,void *next)
{
    MS_tdxHandleToStandardGame s;
    AI_tdstNodeInterpret *t,*after=next;
    unsigned long index;
    uint64_t serial;
    int kind=oso_gunner_kind(actor),water=kind==OSO_GUNNER_WATER;
    int model=water ? 12 : 11;
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && defined(OSO_FRH_TARGETING)
    if (oso_frh_spawn(actor,operand,child,next)) return;
#endif
    if (!child || !operand || !kind || g_ucNRule!=1 || !(t=oso_gunner_tree(actor,water ? 10 : 9,kind)) ||
        (after!=t+(water ? 66 : 60) && after!=t+(water ? 106 : 100)) ||
        after[-3].eType!=3 || after[-3].uParam.lValue!=66 ||
        after[-2].eType!=23 || after[-2].uParam.p_stEngObjValue!=operand ||
        !(s=((tdstEngineObject *)operand)->h_StandardGame) || s->otObjectFamilyType!=6 ||
        s->otObjectModelType!=model || s->otObjectPersonalType!=model || !(s->ucMiscFlags&GAM_C_Always) ||
        !(s=oso_std((HIE_tdstSuperObject *)child)) || s->otObjectFamilyType!=6 ||
        s->h_SuperObject!=child || s->otObjectModelType!=model ||
        !(s->ucMiscFlags&GAM_C_Always) || s->otObjectPersonalType<C_AlwaysObjectType) return;
    index=s->otObjectPersonalType-C_AlwaysObjectType;
    if (index>=1024 || !(serial=oso_bast_barrel_serial(index,child,actor))) return;
    oso_gunner_shots[index]=(OsoGunnerShot){child,actor,gp_stDynamicWorld,
        serial,GAM_g_ulEngineTrameNumber,*oso_gunner_selected};
}

static int oso_gunner_flight(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    OsoGunnerShot *r,*previous;
    OsoChargePilot current;
    unsigned long index;
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && defined(OSO_FRH_TARGETING)
    if (oso_frh_flight(so)) return 1;
#endif
    if (!s || s->otObjectFamilyType!=6 || s->otObjectPersonalType<C_AlwaysObjectType || oso_seat() ||
        !((s->otObjectModelType==11 && !strcmp(g_stEngineStructure.szLevelName,"Bast_20")) ||
          (s->otObjectModelType==12 && !strcmp(g_stEngineStructure.szLevelName,"Water_10")))) return 0;
    index=s->otObjectPersonalType-C_AlwaysObjectType;
    if (index>=1024) return 0;
    r=oso_gunner_shots+index;
    if (!r->serial || r->root!=gp_stDynamicWorld ||
        r->shot!=so || r->serial!=oso_charge_serial(index,so,r->guard,r->frame) ||
        (s->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=(GAM_C_Active|GAM_C_Always) ||
        !oso_impact_online()) return 0;
    /* OLD binds only guests. Revalidate the clone without requiring
     * a living P1 or running another nearest-player election. */
    if (
#ifdef OSO_FRH_TARGETING
        (s->otObjectModelType==11 ?
            (r->pilot.seat<2 || oso_life_wiped() || !oso_frh_pilot(r->pilot.seat,&current)) :
            !oso_gunner_guest(r->pilot.seat,&current)) ||
#else
        !oso_gunner_guest(r->pilot.seat,&current) ||
#endif
        current.hero!=r->pilot.hero ||
        current.lease!=r->pilot.lease || current.owner!=r->pilot.owner ||
        current.generation!=r->pilot.generation || current.session!=r->pilot.session ||
        current.revision!=r->pilot.revision || current.tick<r->pilot.tick) {
        if (s->otObjectModelType==11) r->serial=0;
        fn_vKillEngineObjectOrAlwaysByPointer(HIE_fn_hGetSuperObjectObject(so));
        return 1;
    }
    previous=oso_gunner_current;
    oso_gunner_current=r;
    oso_react_enemy(so);
    oso_gunner_current=previous;
    return 1;
}
#endif
