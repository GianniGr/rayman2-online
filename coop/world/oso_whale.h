/* PC Whale_05 / Whale_10. See whale_profiles.py. Always.c already tags
 * every allocation, including objects without a combat owner. */
#ifdef OSO_WHALE_POOL
uint64_t oso_whale_serial(unsigned long rank)
{
    const OsoShotOwner *entry;
    if (rank>=sizeof oso_shots/sizeof *oso_shots) return 0;
    entry=&oso_shots[rank];
    return entry->seat || entry->lease || entry->parent ? 0 : entry->serial;
}
#elif !defined(OSO_WHALE_H)
#define OSO_WHALE_H
#ifdef RAYMAN2_REGRESS
extern uint64_t oso_whale_serial(unsigned long);
extern uint64_t oso_bast_barrel_serial(unsigned long,void *,void *);

typedef struct {
    const char *level;
    int whale,model,reset,bubble,child,pace,period;
} OsoWhaleProfile;

static const OsoWhaleProfile oso_whale_profiles[]={
    {"Whale_05",19,18,2,11,10,40,2350},
    {"Whale_10",18,17,3,13,12,45,3000},
};

typedef struct {
    HIE_tdstSuperObject *hero;
    DNM_tdstDynamics *dyn;
    uint64_t lease;
    unsigned long owner;
    float distance2;
} OsoSwimmer;

typedef struct {
    HIE_tdstSuperObject *actor,*world;
    AI_tdstMind *mind;
    const OsoWhaleProfile *profile;
    AI_tdstNodeInterpret *cruise,*stop,*emit,*take,*expire;
    OsoSwimmer swimmers[4];
    unsigned nearest,stream;
    AI_tdstNodeInterpret *body;
    unsigned long frame,rank;
    uint64_t serial;
    int near_guest;
} OsoWhaleTurn;

static OsoWhaleTurn *oso_whale_turn;
void *oso_whale_running;
/* Only serials, never persistent actor pointers. Always.c clears the live
 * entry at retirement/teardown and assigns a new serial even on slot reuse. */
static uint64_t oso_whale_birth[OSO_POOL_LIMIT];

/* PC depth, type and non-relocated operand words. Skip counts are mutable
 * interpreter caches. Check EndTree as we go, including on short rules. */
static int oso_whale_tree(AI_tdstNodeInterpret *tree,unsigned count,uint32_t expected)
{
    uint32_t hash=2166136261u;
    unsigned i;
    if (!tree) return 0;
    for (i=0;i<count;i++) {
        AI_tdstNodeInterpret *n=tree+i;
        if ((n->eType==E_ti_EndTree)!=(i+1==count)) return 0;
        hash=(hash^n->ucDepth)*16777619u;
        hash=(hash^n->eType)*16777619u;
        hash=(hash^(n->eType>=23 ? 0u : (uint32_t)n->uParam.lValue))*16777619u;
    }
    return hash==expected;
}

static int oso_whale_host(void)
{
    const char *dir,*players;
    return !oso_seat() && gp_stDynamicWorld && g_stEngineStructure.g_hMainActor &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying && !g_stEngineStructure.xDemoMode &&
        !g_stEngineStructure.g_hNextMainActor && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu &&
        !oso_party_paused() && !oso_scene_active() && !oso_team_wipe() && !oso_reconnecting() &&
        (dir=getenv("OSO_DIR")) && *dir && (players=getenv("OSO_PLAYERS")) && *players;
}

static DNM_tdstDynamics *oso_whale_swimmer(unsigned seat,HIE_tdstSuperObject *hero)
{
    AI_tdstMind *mind;
    DNM_tdstDynamics *dyn;
    unsigned i;
    if (!hero || !(oso_combat_roster()&(1u<<(seat-1))) || !(mind=oso_key_player(seat,hero)) ||
        oso_std(hero)->otObjectFamilyType || oso_std(hero)->otObjectModelType ||
        oso_key_byte(mind,115,9)!=25 ||
        !oso_living_hero(hero,1u<<(seat-1)) || HIE_fn_SO_bIsSuperimposed(hero) ||
        oso_shell_staged(hero) || oso_ski_staged(hero) || oso_mine_staged(hero) ||
        oso_razor_recovery_staged(hero) || !(dyn=oso_life_dyn(hero)) ||
        !DNM_M_bDynamicsIsSwim(dyn)) return NULL;
    for (i=1;i<=4;i++) {
        HIE_tdstSuperObject *other=i==1 ? g_stEngineStructure.g_hMainActor : oso_player_actor(i);
        if (seat!=i && other && oso_life_dyn(other)==dyn) return NULL;
    }
    return dyn;
}

static void oso_whale_select(OsoWhaleTurn *t)
{
    unsigned seat;
    for (seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_player_actor(seat);
        DNM_tdstDynamics *dyn=oso_whale_swimmer(seat,hero);
        MTH3D_tdstVector delta;
        float d;
        if (!dyn) continue;
        MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix),
            POS_fn_vGetTranslationVectorReadOnly(t->actor->hGlobalMatrix));
        d=MTH3D_M_xSqrVector(&delta);
        if (!(d>=0 && d<=1.0e14f)) continue;
        t->swimmers[seat-1]=(OsoSwimmer){hero,dyn,oso_actor_generation(seat),oso_owner_id(seat-1),d};
        if (!t->nearest || d<t->swimmers[t->nearest-1].distance2) t->nearest=seat;
        if (seat>1 && MTH_M_bLess(MTH3D_M_xNorm1Vector(&delta),
                MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(oso_std(t->actor)))))
            t->near_guest=1;
    }
}

static HIE_tdstSuperObject *oso_whale_live(OsoWhaleTurn *t,unsigned seat)
{
    OsoSwimmer *s;
    if (!seat || seat>4 || t->world!=gp_stDynamicWorld || t->frame!=GAM_g_ulEngineTrameNumber ||
        (t->serial && t->serial!=oso_whale_serial(t->rank))) return NULL;
    s=t->swimmers+seat-1;
    return s->hero && s->hero==oso_player_actor(seat) && s->lease==oso_actor_generation(seat) &&
        s->owner==oso_owner_id(seat-1) && s->dyn==oso_whale_swimmer(seat,s->hero) ? s->hero : NULL;
}

static int oso_whale_parent(HIE_tdstSuperObject *so,const OsoWhaleProfile *p)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *m;
    const unsigned char *pace,*period;
    float range;
    int ms;
    if (!st || st->otObjectPersonalType!=p->whale-1 || st->otObjectFamilyType!=13 ||
        st->otObjectModelType!=p->model || (int)st->eInitFlagWhenDeadOrTaken!=p->reset ||
        (st->ucMiscFlags&GAM_C_Always) || st->h_SuperObject!=so || so->hFatherDyn!=gp_stDynamicWorld ||
        !(m=oso_key_mind(so)) || !(pace=oso_key_field(m,29,5,eDsgVarType_Float,4)) ||
        !(period=oso_key_field(m,29,7,eDsgVarType_Integer,4)) ||
        !oso_key_field(m,29,14,eDsgVarType_Vector,12)) return 0;
    memcpy(&range,pace,4);
    memcpy(&ms,period,4);
    return range==p->pace && ms==p->period;
}

static AI_tdstNodeInterpret *oso_whale_root(AI_tdstComport *c,unsigned count,unsigned i)
{
    return c->ucNbRules==count && !c->p_stSchedule && c->p_stRules ?
        c->p_stRules[i].p_stNodeInterpret : NULL;
}

static int oso_whale_controller(OsoWhaleTurn *t)
{
    AI_tdstMind *m=t->mind;
    AI_tdstComport *ai=oso_mushroom_table(m->p_stIntelligence,4);
    AI_tdstComport *reflex=oso_mushroom_table(m->p_stReflex,2);
    if (!ai || !reflex || !oso_whale_parent(t->actor,t->profile) ||
        (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=4 ||
        (*m->p_stReflex->p_p_stScriptAI)->ulNbComport!=2) return 0;
    t->cruise=oso_whale_root(ai+2,2,0);
    t->stop=oso_whale_root(ai+3,1,0);
    t->emit=oso_whale_root(reflex+1,1,0);
    return oso_whale_tree(t->cruise,163,0xe648c1c8u) && oso_whale_tree(t->stop,38,0xb28ec5b9u) &&
        oso_whale_tree(t->emit,109,0x87be12dfu);
}

static int oso_whale_child(HIE_tdstSuperObject *child,const OsoWhaleProfile *p,
                           HIE_tdstSuperObject *parent,unsigned long *rank)
{
    MS_tdxHandleToStandardGame st=oso_std(child);
    if (!st || st->otObjectPersonalType<C_AlwaysObjectType || st->otObjectFamilyType!=9 ||
        st->otObjectModelType!=p->child || st->eInitFlagWhenDeadOrTaken ||
        !(st->ucMiscFlags&GAM_C_Always) || st->h_SuperObject!=child ||
        child->hFatherDyn!=gp_stDynamicWorld || !oso_local_child(child,st)) return 0;
    *rank=(unsigned long)st->otObjectPersonalType-C_AlwaysObjectType;
    return *rank<OSO_POOL_LIMIT && (parent ? g_stAlways.d_hAlwaysGenerator[*rank]==parent :
        oso_whale_parent(g_stAlways.d_hAlwaysGenerator[*rank],p));
}

/* R2 has TWO F66s. Bind only the second's actual return, before any
 * piranha handoff. The cursor is just after its d9 position argument. */
void oso_whale_spawn(void *actor,void *model,void *child,void *cursor)
{
    OsoWhaleTurn *t=oso_whale_turn;
    tdstEngineObject *source=model;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *a,*b;
    unsigned long rank;
    if (!t || t->actor!=actor || !t->emit || cursor!=t->emit+49 || !child || !source ||
        g_p_stIntelligence!=t->mind->p_stReflex || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        source!=t->emit[47].uParam.p_stEngObjValue || !(st=source->h_StandardGame) ||
        st->otObjectPersonalType!=t->profile->bubble-1 || st->otObjectFamilyType!=9 ||
        st->otObjectModelType!=t->profile->child || !(st->ucMiscFlags&GAM_C_Always) ||
        !oso_whale_child(child,t->profile,actor,&rank) || !(a=oso_mushroom_mind(source)) ||
        !(b=oso_key_mind(child)) || a==b || !a->p_stAIModel || a->p_stAIModel!=b->p_stAIModel ||
        a->p_stDsgMem==b->p_stDsgMem) return;
    oso_whale_birth[rank]=oso_bast_barrel_serial(rank,child,actor);
}

static int oso_whale_bubble(OsoWhaleTurn *t)
{
    AI_tdstMind *m=t->mind;
    AI_tdstComport *ai=oso_mushroom_table(m->p_stIntelligence,2);
    if (!ai || (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=2 ||
        !oso_whale_child(t->actor,t->profile,NULL,&t->rank) ||
        !(t->serial=oso_whale_birth[t->rank]) || t->serial!=oso_whale_serial(t->rank) ||
        !oso_key_field(m,3,0,eDsgVarType_Integer,4) || !oso_key_field(m,3,2,eDsgVarType_Perso,4))
        return 0;
    t->take=oso_whale_root(ai+1,3,1);
    t->expire=oso_whale_root(ai+1,3,2);
    return oso_whale_tree(oso_whale_root(ai,2,0),37,0x43548142u) &&
        oso_whale_tree(oso_whale_root(ai,2,1),8,0x71161c25u) &&
        oso_whale_tree(oso_whale_root(ai+1,3,0),34,0x5c4c8a05u) &&
        oso_whale_tree(t->take,28,0x66059005u) && oso_whale_tree(t->expire,23,0x846f1b08u) &&
        t->expire[7].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor);
}

/* I1 sets UnseenFrozen and NoAIWhenTooFar. Admit just the native AI turn
 * for a nearby swimmer; never clear NoAI or force an animation/physics pass. */
int oso_whale_due(void *actor)
{
    OsoWhaleTurn *t=oso_whale_turn;
    return t && t->actor==actor && t->near_guest && oso_whale_live(t,t->nearest)!=NULL;
}

static int oso_whale_intel(OsoWhaleTurn *t,void *actor,unsigned rule)
{
    return t && actor==t->actor && g_p_stIntelligence==t->mind->p_stIntelligence &&
        g_ucNRule==rule && !g_ucIsInMacro && !ucIsInSchedule;
}

/* Only I2r3's fixed Dot(Ray,d9). The native If4, OR, elapsed-time test,
 * linked piranha notification and KillPerso all execute in their own rule. */
int oso_whale_mode(void *actor,void *node,long *mode)
{
    OsoWhaleTurn *t=oso_whale_turn;
    HIE_tdstSuperObject *hero;
    unsigned seat;
    if (!oso_whale_intel(t,actor,3) || !t->expire || node!=t->expire+6) return 0;
    hero=oso_whale_live(t,t->nearest);
    /* A lost contact cannot transfer its award, but another swimmer can
     * still keep this bubble alive. */
    for (seat=1;!hero && seat<=4;seat++) hero=oso_whale_live(t,seat);
    *mode=hero ? oso_key_byte(oso_key_mind(hero),115,9) : -1;
    return 1;
}

void *oso_whale_main(void *actor,void *node)
{
    OsoWhaleTurn *t=oso_whale_turn;
    HIE_tdstSuperObject *hero;
    if (!oso_whale_intel(t,actor,1) || !t->cruise) return NULL;
    if (t->stream) {
        if (node!=t->body+3 && node!=t->body+10 && node!=t->body+14 && node!=t->body+19) return NULL;
    } else if (node!=t->cruise+18 && node!=t->cruise+33 && node!=t->stop+9) return NULL;
    hero=oso_whale_live(t,t->stream ? t->stream : t->nearest);
    return hero ? HIE_fn_hGetSuperObjectObject(hero) : NULL;
}

/* Enter only after the native cadence AND distance branch has fired.
 * Repeat just d14=hero.Speed, d14.Y=..., P277, P276(F53(d14)), P260.
 * Leave the nearest swimmer last so the whale retains its own scratch
 * result. In particular I3's meta-action at +150 stays on the retail tree. */
AI_tdstNodeInterpret *oso_whale_command(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *node,
                                       AI_tdstGetSetParam *value)
{
    OsoWhaleTurn *t=oso_whale_turn;
    static const unsigned offsets[]={0,5,9,13,18,22};
    unsigned i,j;
    float range;
    if (oso_whale_intel(t,actor,2) && node==t->take &&
        (!oso_pickup_owner || oso_pickup_owner!=oso_whale_live(t,t->nearest))) {
        M_Full_GetSetParam_ActionReturn(value,C_TREE_FINISHED);
        return node+27;
    }
    if (!oso_whale_intel(t,actor,1) || !t->cruise ||
        (node!=t->cruise+65 && node!=t->stop+15)) return fn_p_stEvalTree(actor,node,value);
    range=node==t->cruise+65 ? 40.f : 14.f;
    for (i=1;i<=5;i++) {
        unsigned seat=i==5 ? t->nearest : i;
        if (!seat || (i<5 && seat==t->nearest) || !oso_whale_live(t,seat) ||
            !MTH_M_bLess(MTH_fn_fSquareRootOpt(t->swimmers[seat-1].distance2),range)) continue;
        t->body=node;
        t->stream=seat;
        for (j=0;j<5 && oso_whale_live(t,seat);j++) {
            AI_tdstNodeInterpret *next=fn_p_stEvalTree(actor,node+offsets[j],value);
            if (next!=node+offsets[j+1]) break;
        }
        t->stream=0;
        t->body=NULL;
    }
    M_Full_GetSetParam_ActionReturn(value,C_ACTION_ENGINE_CONTINUE);
    return node+22;
}

static void oso_whale_pickup(OsoWhaleTurn *t)
{
    HIE_tdstSuperObject *previous=oso_running_pickup,*owner=oso_pickup_owner;
    unsigned reads=oso_pickup_reads;
    int kind=oso_reaction_kind;
    /* A single real pickup scope for the existing air operation. I1 and
     * I2r1/r3 must still run if there is no eligible contact recipient. */
    oso_running_pickup=t->actor;
    oso_pickup_owner=oso_whale_live(t,t->nearest);
    oso_pickup_reads=0;
    oso_reaction_kind=1;
    fn_vMakeCharacterReact(t->actor);
    oso_running_pickup=previous;
    oso_pickup_owner=owner;
    oso_pickup_reads=reads;
    oso_reaction_kind=kind;
}

static int oso_whale_react(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st=oso_std(actor);
    unsigned i;
    if (!st || (st->otObjectFamilyType!=13 && st->otObjectFamilyType!=9)) return 0;
    OsoWhaleTurn turn={0},*previous=oso_whale_turn;
    for (i=0;i<sizeof oso_whale_profiles/sizeof *oso_whale_profiles;i++)
        if (!_stricmp(g_stEngineStructure.szLevelName,oso_whale_profiles[i].level))
            turn.profile=oso_whale_profiles+i;
    if (!turn.profile || !oso_whale_host() || !actor->hGlobalMatrix ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        HIE_fn_SO_bIsSuperimposed(actor) || !(turn.mind=oso_key_mind(actor))) return 0;
    turn.actor=actor;
    turn.world=gp_stDynamicWorld;
    turn.frame=GAM_g_ulEngineTrameNumber;
    if (st->otObjectFamilyType==13 ? !oso_whale_controller(&turn) : !oso_whale_bubble(&turn))
        return 0;
    if (previous && actor==previous->actor) return 1;
    oso_whale_select(&turn);
    if (turn.near_guest && (st->ucMiscFlags&GAM_C_TooFar)) fn_vStandardGameSetTooFar(st,FALSE);
    oso_whale_turn=&turn;
    oso_whale_running=actor;
    if (turn.take) oso_whale_pickup(&turn);
    else oso_plum_key_react(actor);
    oso_whale_turn=previous;
    oso_whale_running=previous ? previous->actor : NULL;
    return 1;
}
#endif
#endif
