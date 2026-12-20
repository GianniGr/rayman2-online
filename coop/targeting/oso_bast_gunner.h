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
                     (phase==7 && node==t+10) ||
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
    if (!oso_gunner_guest(r->pilot.seat,&current) || current.hero!=r->pilot.hero ||
        current.lease!=r->pilot.lease || current.owner!=r->pilot.owner ||
        current.generation!=r->pilot.generation || current.session!=r->pilot.session ||
        current.revision!=r->pilot.revision || current.tick<r->pilot.tick) {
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
