/* GameEng.c after oso_eco_exit.h. Morb_20 only. The interpreter owns all
 * timers, the AND, beam contacts, Clark's HP, the movie and its kills.
 * No player, timer, pool index or pending hit is stored on the wire. */
#ifndef OSO_CLARK_SWITCH_H
#define OSO_CLARK_SWITCH_H
#ifdef RAYMAN2_REGRESS

enum { CS_A, CS_B, CS_C, CS_AND, CS_BEAM, CS_CLARK, CS_COUNT };
static const struct {
    int id,family,model,behaviors,fields,bytes,reset;
    const char *name,*wire_family,*wire_model;
} oso_cs_specs[CS_COUNT]={
    {25,20,22,6,7,22,3,"DS1_OLD_interrupteur_I2","interrupteur","OLD_interrupteu"},
    {26,20,22,6,7,22,3,"DS1_OLD_interrupteur_I3","interrupteur","OLD_interrupteu"},
    {27,20,22,6,7,22,3,"DS1_OLD_interrupteur_I4","interrupteur","OLD_interrupteu"},
    {42,28,31,3,6,21,0,"XAP_Check_Inter_I1","Gen_Xap","XAP_Check_Inter"},
    {18,15,17,3,15,97,2,"XAP_BoiteLaserdelamortquitueleclarkquandilseprendlespiedsdedans",
     "boite_laser","MIC_BoiteDisco"},
    {16,13,15,9,13,81,2,"SUN_ThetaClark","Clark","SUN_Clarky"}
};

typedef struct {
    HIE_tdstSuperObject *so[CS_COUNT];
    AI_tdstMind *mind[CS_COUNT];
    int phase[CS_COUNT];
} OsoCSGraph;

static int oso_cs_index(long id)
{
    return id>=25 && id<=27 ? (int)id-25 :
           id==42 ? CS_AND : id==18 ? CS_BEAM : id==16 ? CS_CLARK : -1;
}

/* Only the fixed puzzle and Clark use these WORLD details. Keep ordinary
 * enemy HP and motion handling on #16, but never decode tags as DSGs. */
static int oso_cs_role(MS_tdxHandleToStandardGame st)
{
    int i;
    if (!st || (i=oso_cs_index(st->otObjectPersonalType+1))<0 ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20") || (st->ucMiscFlags&GAM_C_Always) ||
        st->otObjectFamilyType!=oso_cs_specs[i].family ||
        st->otObjectModelType!=oso_cs_specs[i].model) return -1;
    return i;
}

static int oso_cs_reserved(MS_tdxHandleToStandardGame st)
{
    int role=oso_cs_role(st);
    return role>=0 && role!=CS_CLARK;
}

static int oso_cs_active(HIE_tdstSuperObject *so)
{
    return so->hFatherDyn==gp_stDynamicWorld && (oso_std(so)->ucMiscFlags&7u)==6;
}

static int oso_cs_graph(OsoCSGraph *g)
{
    if (strcmp(g_stEngineStructure.szLevelName,"Morb_20") || !oso_impact_online()) return 0;
    for (int i=0;i<CS_COUNT;i++) {
        HIE_tdstSuperObject *so=oso_ly_find(oso_cs_specs[i].id,oso_cs_specs[i].family,
                                          oso_cs_specs[i].model,oso_cs_specs[i].name);
        AI_tdstMind *m;
        AI_tdstIntelligence *ai;
        AI_tdstDsgMem *mem;
        AI_tdstDsgVar *vars;
        MS_tdxHandleToStandardGame st;
        if (!so || !(st=oso_std(so)) || st->eInitFlagWhenDeadOrTaken!=oso_cs_specs[i].reset ||
            st->eInitFlagWhenOutOfZone!=(i==CS_AND ? 0 : 5) ||
            !oso_world_actor(so,oso_actor2()) ||
            !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(so))) || !(ai=m->p_stIntelligence) ||
            !ai->p_p_stScriptAI || !*ai->p_p_stScriptAI || !(*ai->p_p_stScriptAI)->p_stComport ||
            (*ai->p_p_stScriptAI)->ulNbComport!=(unsigned)oso_cs_specs[i].behaviors ||
            !(mem=m->p_stDsgMem) || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
            vars->ucNbDsgVar!=oso_cs_specs[i].fields || vars->ulSize!=(unsigned)oso_cs_specs[i].bytes ||
            !mem->p_cDsgMemBuffer || !vars->p_stDsgVarInfo) return 0;
        if (i<CS_AND) {
            const char *radius=oso_poloc_field(m,3,eDsgVarType_Float,sizeof(float));
            const float three=3.f;
            const uint32_t empty[2]={0};
            if (!oso_ly_value(m,0,0,eDsgVarType_Integer,0) ||
                !oso_ly_value(m,1,4,eDsgVarType_Integer,20000) ||
                !oso_ly_value(m,6,20,eDsgVarType_Boolean,0) || vars->p_stDsgVarInfo[6].eSaveType ||
                !radius || radius!=mem->p_cDsgMemBuffer+8 || memcmp(radius,&three,sizeof three) ||
                !oso_poloc_field(m,4,eDsgVarType_Perso,4) || !oso_poloc_field(m,5,eDsgVarType_Perso,4) ||
                vars->p_stDsgVarInfo[4].ulOffsetInDsgMem!=12 || vars->p_stDsgVarInfo[5].ulOffsetInDsgMem!=16 ||
                memcmp(mem->p_cDsgMemBuffer+12,empty,sizeof empty)) return 0;
        }
        g->so[i]=so;
        g->mind[i]=m;
        g->phase[i]=oso_barrel_rule(ai);
    }
    return (oso_ly_value(g->mind[CS_AND],3,20,eDsgVarType_Boolean,0) ||
            oso_ly_value(g->mind[CS_AND],3,20,eDsgVarType_Boolean,1)) &&
           oso_ly_value(g->mind[CS_BEAM],4,96,eDsgVarType_Boolean,0) &&
           oso_ly_link(g->mind[CS_AND],0,0,g->so[CS_B]) &&
           oso_ly_link(g->mind[CS_AND],1,4,g->so[CS_C]) &&
           oso_ly_link(g->mind[CS_AND],2,8,g->so[CS_A]) &&
           oso_ly_link(g->mind[CS_BEAM],2,8,g->so[CS_AND]) &&
           oso_ly_link(g->mind[CS_BEAM],3,12,g->so[CS_CLARK]);
}

/* Called inside the existing sector-controller guards. #42 starts with
 * UnseenFrozen. I1 itself clears it. Do not call the interpreter here. */
static int oso_cs_due(HIE_tdstSuperObject *so)
{
    OsoCSGraph g;
    if (oso_seat() || oso_cs_role(oso_std(so))!=CS_AND || !oso_cs_graph(&g) ||
        so!=g.so[CS_AND] || !oso_cs_active(so) || !g.phase[CS_AND]) return 0;
    for (int i=0;i<CS_COUNT;i++) if (!oso_cs_active(g.so[i])) return 0;
    return !(oso_std(g.so[CS_CLARK])->ulCustomBits&GAM_C_CustBitAIUser1);
}

/* The only MainActor operands in I2 are the hero tests+writes in r5/7.
 * Use the ordinary live pickup scope for one reaction. r6 uses d3, NOT
 * MainActor, so this cannot move the trip test onto a hero. */
static int oso_cs_hazard(HIE_tdstSuperObject *so)
{
    OsoCSGraph g;
    MS_tdxHandleToStandardGame st=oso_std(so);
    return !oso_seat() && st && st->otObjectPersonalType==17 && oso_cs_reserved(st) &&
           !oso_scene_active() && !oso_party_paused() && !oso_team_wipe() &&
           oso_cs_graph(&g) && so==g.so[CS_BEAM] && oso_cs_active(so) &&
           g.phase[CS_BEAM] && oso_cs_active(g.so[CS_CLARK]) &&
           oso_enemy_facing(g.so[CS_CLARK]);
}

/* I1 and I3 can fall straight through to an I2 turn. Bind before the
 * reaction, and never let a missing eligible player fall back to P1. */
static unsigned oso_cs_live(HIE_tdstSuperObject **heroes,unsigned live)
{
    live &= oso_combat_roster();
    for (int i=0;i<4;i++) {
        unsigned bit=1u<<i;
        if ((live&bit) && (!oso_living_hero(heroes[i],bit) ||
            (i && !oso_actor_generation(i+1)))) live&=~bit;
    }
    return live;
}

/* #17 only. The physical visitor is not the fixed actor used by the
 * cinematic. Scope these reads to one fresh evaluation of the real tree:
 * both rules can suspend, so never copy a rule or keep a guest over a wait. */
void *oso_cs_running;
static AI_tdstNodeInterpret *oso_cs_tree;
static tdstEngineObject *oso_cs_visitor;

void *oso_cs_operand(AI_tdstNodeInterpret *node)
{
    AI_tdstNodeInterpret *n=oso_cs_tree;
    if (!n || !oso_cs_running) return NULL;
    if (n->uParam.lValue==2) return node==n+8 ? oso_cs_visitor : NULL;
    return node==n+5 || node==n+7 || node==n+53 || node==n+62 ? oso_cs_visitor : NULL;
}

static int oso_cs_movie_site(AI_tdstNodeInterpret *n,int finish,HIE_tdstSuperObject *primary)
{
    static const unsigned char entry[]={1,2,3,4,4,4,3,4,4,1};
    static const unsigned char victory[]={1,2,3,3,4,1,2,3,4,4,5,2};
    const unsigned char *depth=finish ? victory : entry;
    for (unsigned j=0;j<(finish ? sizeof victory : sizeof entry);j++)
        if (n[j].ucDepth!=depth[j]) return 0;
    for (int j=finish ? 12 : 10;j<=(finish ? 33 : 68);j++) if (!n[j].ucDepth) return 0;
    if (finish)
        return oso_tm_arg(n,0,2) && oso_tm_arg(n+1,2,24) && oso_tm_arg(n+2,11,3) &&
               oso_tm_arg(n+3,1,75) && oso_tm_arg(n+4,12,28) && oso_tm_arg(n+5,0,8) &&
               oso_tm_arg(n+6,0,0) && oso_tm_arg(n+7,2,24) && oso_tm_ref(n+8,primary) &&
               oso_tm_arg(n+9,1,78) && oso_tm_arg(n+10,37,1) && oso_tm_arg(n+11,0,8) &&
               oso_tm_arg(n+12,0,0) && oso_tm_arg(n+13,1,4) && oso_tm_arg(n+14,2,12) &&
               oso_tm_ref(n+15,primary) && oso_tm_arg(n+16,11,16) && oso_tm_arg(n+17,12,1) &&
               oso_tm_arg(n+18,0,8) && oso_tm_arg(n+19,2,11) && oso_tm_arg(n+20,2,12) &&
               oso_tm_ref(n+21,primary) && oso_tm_arg(n+22,11,16) && oso_tm_arg(n+23,12,0) &&
               oso_tm_arg(n+24,0,9) && n[24].ucDepth==3 && oso_tm_arg(n+25,0,0) &&
               oso_tm_arg(n+26,1,6) && oso_tm_arg(n+27,3,43) && oso_tm_ref(n+28,primary) &&
               oso_tm_arg(n+29,13,0x3f800000) && oso_tm_arg(n+30,0,8) && oso_tm_arg(n+31,4,85) &&
               n[31].ucDepth==5 && n[33].ucDepth==2 &&
               oso_tm_arg(n+32,0,11) && oso_tm_arg(n+33,0,9);
    return oso_tm_arg(n,0,0) && oso_tm_arg(n+1,1,0) && oso_tm_arg(n+2,1,10) &&
           oso_tm_arg(n+3,0,11) && oso_tm_arg(n+4,12,1) && oso_tm_arg(n+5,0,12) &&
           oso_tm_arg(n+6,2,24) && oso_tm_arg(n+7,0,12) && oso_tm_arg(n+8,1,27) &&
           oso_tm_arg(n+9,0,8) && oso_tm_arg(n+10,0,1) && oso_tm_arg(n+11,11,0) &&
           oso_tm_arg(n+40,3,122) && n[53].ucDepth==6 && n[62].ucDepth==7 &&
           oso_tm_arg(n+50,4,200) && oso_tm_arg(n+51,11,12) &&
           oso_tm_arg(n+52,2,24) && oso_tm_arg(n+53,11,11) && oso_tm_arg(n+54,3,0) &&
           oso_tm_arg(n+58,2,24) && oso_tm_arg(n+59,11,12) && oso_tm_arg(n+60,4,433) &&
           oso_tm_arg(n+61,2,24) && oso_tm_arg(n+62,11,11) && oso_tm_arg(n+63,3,163) &&
           oso_tm_arg(n+65,1,4) && oso_tm_arg(n+66,11,11) && oso_tm_ref(n+67,primary);
}

/* I2r1: ZDD1 AND ground on one body; initialize the walking double
 * there, not back at the stopped template. I24r1: a capped dead Ray
 * clears d16 and then deactivates #17 instead of releasing the cage.
 * Wait for a live clear state. The original C75 still gates that read. */
int oso_cs_movie_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                      AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value)
{
    MS_tdxHandleToStandardGame st;
    HIE_tdstSuperObject *primary,*boss,*proxy;
    AI_tdstMind *m;
    unsigned live;
    int p;
    if (!so || !(st=oso_std(so)) || st->otObjectPersonalType!=16 ||
        st->otObjectFamilyType!=14 || st->otObjectModelType!=16 ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20") || !oso_director_host() ||
        !(primary=oso_clark_ray()) || !(p=oso_barrel_rule(ai)) || (p!=2 && p!=24) ||
        so!=oso_ly_find(17,14,16,"SUN_Cine_Ray_Clark") || !oso_cs_active(so)) return 0;
    /* A movie can temporarily hide a healthy P1. That alone is not loss. */
    if ((oso_campaign_live(0)&1u) && oso_player_actor(1)==primary) return 0;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    m=oso_ly_mind(so,27,28,122,p==2 ? 1 : 18,p);
    if (!m && p==24) m=oso_ly_mind(so,27,28,122,2,24);
    if (!m || m->p_stIntelligence!=ai || !oso_ly_rule(m,1) || !tree ||
        tree!=oso_tm_rule(ai->p_stCurrentComport,1,1) ||
        !oso_cs_movie_site(tree,p==24,primary) || !oso_ly_link(m,11,40,primary) ||
        !(boss=oso_ly_find(16,13,15,"SUN_ThetaClark")) || !oso_ly_link(m,3,8,boss))
        return 0;
    if (p==2 && (!(proxy=oso_ly_find(31,22,24,"SUN_RayDummy_Clark")) ||
        (oso_std(proxy)->ucMiscFlags&GAM_C_DesactivateAtAll) || !oso_ly_link(m,12,44,proxy))) return 0;
    if (oso_cs_running || oso_scene_active() || oso_party_paused() || oso_team_wipe() ||
        g_stEngineStructure.g_hNextMainActor || oso_reconnecting()) return -1;
    for (unsigned seat=2;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
        tdstEngineObject *obj;
        tdxHandleToState state;
        if (!hero || HIE_fn_SO_bIsSuperimposed(hero) ||
            !(obj=HIE_fn_hGetSuperObjectObject(hero))) continue;
        if (p==2) {
            if (!oso_g20_supported(hero) ||
                !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(so,0,1,hero)) continue;
        } else if (!obj->h_3dData || !(state=fn_h3dDataGetCurrentState(obj->h_3dData)) ||
                   (fn_ucGetStateCustomBits(state)&1)) continue;
        oso_cs_running=so;
        oso_cs_tree=tree;
        oso_cs_visitor=obj;
        fn_p_stIntelligenceEvalTreeEngine(so,tree,value);
        oso_cs_running=NULL;
        oso_cs_tree=NULL;
        oso_cs_visitor=NULL;
        return 1;
    }
    return -1;
}

/* I2r3 and I6r1 test literal Ray in zone 2 before the grab. The native
 * geometry test can still see an active dead/reserved main template.
 * I6/I8 also write literal Ray's state, so never substitute a guest.
 * Reject only these two contacts; I6 owns its normal miss -> I2 path. */
int oso_cs_stale_grab(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *body,
                      HIE_tdstSuperObject *hero,AI_tdstNodeInterpret *after)
{
    OsoCSGraph g;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int p,r,k;
    if (!actor || actor!=body || actor!=oso_enemy.actor || !oso_enemy.target ||
        !hero || hero!=g_stEngineStructure.g_hMainActor || oso_seat() ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20") || oso_scene_active() ||
        ((oso_combat_roster()&1u) && oso_player_actor(1)==hero && oso_living_hero(hero,1u)) ||
        !oso_enemy_facing(actor) || !oso_cs_graph(&g) || g.so[CS_CLARK]!=actor ||
        !oso_cs_active(actor) || !oso_cs_active(g.so[CS_BEAM])) return 0;
    p=g.phase[CS_CLARK];
    if (p!=2 && p!=6) return 0;
    m=g.mind[CS_CLARK];
    c=m->p_stIntelligence->p_stCurrentComport;
    r=p==2 ? 3 : 1;
    k=p==2 ? 10 : 14;
    if (!oso_ly_rule(m,r) || !c->p_stRules || c->ucNbRules<r ||
        !(n=AI_M_GetNodeInterpret(c->p_stRules+r-1))) return 0;
    for (int j=0;j<=k;j++) if (!n[j].ucDepth) return 0;
    return n+k==after && n[k-4].eType==1 && n[k-4].uParam.lValue==10 &&
        n[k-3].eType==0 && n[k-3].uParam.lValue==11 &&
        n[k-2].eType==12 && n[k-2].uParam.lValue==2 &&
        n[k-1].eType==23 && n[k-1].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(hero);
}

/* Distance already uses oso_aim_at. Both turn vectors still use literal
 * Ray.Position. Match the precise field node, not Clark's grab/throw. */
void *oso_cs_face(void *actor,void *origin,AI_tdstNodeInterpret *field)
{
    OsoCSGraph g;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int phase,r,k;
    if (!actor || actor!=oso_enemy.actor || !oso_enemy.pirate || !oso_enemy.target ||
        !origin || origin!=g_stEngineStructure.g_hMainActor || oso_seat() ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20") || !oso_enemy_facing(actor) ||
        !oso_cs_graph(&g) || g.so[CS_CLARK]!=actor || !oso_cs_active(g.so[CS_BEAM])) return origin;
    phase=g.phase[CS_CLARK];
    if (phase!=2 && phase!=7) return origin;
    m=g.mind[CS_CLARK];
    c=m->p_stIntelligence->p_stCurrentComport;
    r=phase==2 ? 5 : 1;
    k=phase==2 ? 7 : 13;
    if (!oso_ly_rule(m,r) || !c->p_stRules || c->ucNbRules<r ||
        !(n=AI_M_GetNodeInterpret(c->p_stRules+r-1))) return origin;
    for (int j=0;j<=k;j++) if (!n[j].ucDepth) return origin;
    if (n+k!=field || n[k].eType!=9 || n[k].uParam.lValue || n[k-2].eType!=2 ||
        n[k-2].uParam.lValue!=12 || n[k-1].eType!=23 ||
        n[k-1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)origin))
        return origin;
    ++oso_enemy.reads;
    return oso_enemy.target;
}

/* Two present Boolean pairs, within the existing WORLD low nibble. A
 * signal can lead or trail its consumer. Never recompute it on a guest. */
enum { CS_OFF=5, CS_ON=7, CS_RETIRED=13, CS_REPEAT=15 };

/* Actions are read from this installation's own rules. A #16 action is
 * a visual observation, not an instruction to enter I4, I5 or I9. */
enum { CS_FALL=5, CS_LAND=7, CS_DOWN=13, CS_RETURN=12, CS_TERMINAL=15 };
static tdxHandleToState oso_cs_clip(AI_tdstMind *m,int phase,int rule,int k,int proc)
{
    AI_tdstComport *table=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    AI_tdstComport *c=table+phase-1;
    AI_tdstNodeInterpret *n;
    if (!c->p_stRules || c->ucNbRules<rule ||
        !(n=AI_M_GetNodeInterpret(c->p_stRules+rule-1))) return NULL;
    for (int j=0;j<=k;j++) if (!n[j].ucDepth) return NULL;
    if (n[k-1].eType!=4 || n[k-1].uParam.lValue!=proc || n[k].eType!=24) return NULL;
    return M_ActionInterpret(n+k);
}

static tdxHandleToState oso_cs_reaction(AI_tdstMind *m,int tag)
{
    switch (tag) {
    case CS_FALL: return oso_cs_clip(m,2,1,15,72);
    case CS_LAND: return oso_cs_clip(m,4,1,12,72);
    case CS_DOWN: return oso_cs_clip(m,4,2,4,72);
    case CS_RETURN: return oso_cs_clip(m,9,3,10,72);
    case CS_TERMINAL: return oso_cs_clip(m,9,1,74,73);
    default: return NULL;
    }
}

static int oso_cs_pool(int hp,int max)
{
    return hp>=0 && hp<=max && (max==30 || max==45 || max==60 || max==75);
}

static int oso_cs_pose(const OsoCSGraph *g)
{
    HIE_tdstSuperObject *so=g->so[CS_CLARK];
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *m=g->mind[CS_CLARK];
    int p=g->phase[CS_CLARK],tag;
    tdxHandleToState action;
    if (!oso_cs_pool(st->ucHitPoints,st->ucHitPointsMax)) return 0;
    if (!st->ucHitPoints)
        return p==9 && (st->ulCustomBits&GAM_C_CustBitAIUser1) ? CS_TERMINAL : 0;
    if (!obj->h_3dData || !(action=fn_h3dDataGetFirstStateOfAction(obj->h_3dData))) return 0;
    if (p==4) tag=action==oso_cs_reaction(m,CS_FALL) ? CS_FALL : CS_LAND;
    else if (p==5 || p==9) tag=CS_DOWN;
    else if (p==2 || p==7) tag=CS_RETURN;
    else return 0;
    return action==oso_cs_reaction(m,tag) ? tag : 0;
}

static void oso_cs_publish(int *tags)
{
    OsoCSGraph g;
    unsigned word;
    MS_tdxHandleToStandardGame clark,beam,gate;
    if (oso_seat() || !oso_cs_graph(&g)) return;
    clark=oso_std(g.so[CS_CLARK]);
    beam=oso_std(g.so[CS_BEAM]);
    gate=oso_std(g.so[CS_AND]);
    if ((beam->ucMiscFlags&7u)==3) {
        if (!oso_world_cell_value(36,&word) || !(word&128u)) return; /* 1160 */
        if ((gate->ucMiscFlags&7u)==3 && (clark->ucMiscFlags&7u)==3)
            tags[18]=tags[42]=CS_REPEAT;
        else if (oso_cs_active(g.so[CS_CLARK]) && !clark->ucHitPoints &&
                 oso_cs_pool(0,clark->ucHitPointsMax) &&
                 (clark->ulCustomBits&GAM_C_CustBitAIUser1)) tags[18]=CS_RETIRED;
        if (tags[18]!=CS_RETIRED) return;
    } else {
        if (!oso_cs_active(g.so[CS_BEAM]) || !oso_cs_active(g.so[CS_CLARK]) ||
            !g.phase[CS_CLARK] || (g.phase[CS_BEAM]!=2 && g.phase[CS_BEAM]!=3)) return;
    }
    /* I21 kills #18, not the switches. If still running they can expire;
     * I24 can instead freeze them lit. Keep reporting either observation. */
    for (int i=0;i<=CS_AND;i++) if (!oso_cs_active(g.so[i]) || !g.phase[i]) return;
    for (int i=0;i<CS_AND;i++) {
        int on=!!(oso_std(g.so[i])->ulCustomBits&GAM_C_CustBitAIUser1);
        if (g.phase[i]!=(on ? 4 : 2) ||
            !oso_ly_value(g.mind[i],2,21,eDsgVarType_Boolean,0)) return;
    }
    for (int i=0;i<=CS_AND;i++)
        tags[oso_cs_specs[i].id]=(oso_std(g.so[i])->ulCustomBits&GAM_C_CustBitAIUser1) ? CS_ON : CS_OFF;
    if (tags[18]==CS_RETIRED) return;
    tags[18]=g.phase[CS_BEAM]==2 ? CS_ON : CS_OFF;
    tags[16]=oso_cs_pose(&g);
}

/* One complete WORLD, never a union over time. Decode already rejected
 * duplicates. A false AND with three lit inputs, a held AND with fewer,
 * and a lagging I3 are all native possibilities. */
static int oso_cs_sample(const OsoEntity *rows,long count,int *tags)
{
    unsigned seen=0;
    const OsoEntity *e[CS_COUNT];
    for (long j=0;j<count;j++) {
        int i=oso_cs_index(rows[j].id);
        if (i<0) continue;
        e[i]=rows+j;
        if (seen&(1u<<i) || (e[i]->flags&GAM_C_Always) ||
            strcmp(e[i]->family,oso_cs_specs[i].wire_family) ||
            strcmp(e[i]->model,oso_cs_specs[i].wire_model)) return 0;
        if (i!=CS_CLARK && (e[i]->hp!=(i<CS_AND ? 0 : 3) || e[i]->maximum!=e[i]->hp)) return 0;
        tags[i]=e[i]->interaction;
        seen|=1u<<i;
    }
    if (!(seen&(1u<<CS_BEAM))) return 0;
    if ((e[CS_BEAM]->flags&7)==3) {
        if (tags[CS_BEAM]==CS_REPEAT && (seen&(1u<<CS_AND)) && (seen&(1u<<CS_CLARK)) &&
            (e[CS_CLARK]->flags&7)==3 && tags[CS_AND]==CS_REPEAT &&
            (e[CS_AND]->flags&7)==3) return CS_REPEAT;
        if (tags[CS_BEAM]==CS_RETIRED && (seen&(1u<<CS_CLARK)) &&
            (e[CS_CLARK]->flags&7)==6 && !e[CS_CLARK]->hp &&
            oso_cs_pool(0,e[CS_CLARK]->maximum)) {
            for (int i=0;i<=CS_AND;i++) {
                if (!(seen&(1u<<i)) || (e[i]->flags&7)!=6 ||
                    (tags[i]!=CS_OFF && tags[i]!=CS_ON)) tags[i]=0;
            }
            return CS_RETIRED;
        }
        return 0;
    }
    if (seen!=(1u<<CS_COUNT)-1) return 0;
    for (int i=0;i<CS_COUNT;i++) {
        if ((e[i]->flags&7)!=6 || (i!=CS_CLARK && tags[i]!=CS_ON && tags[i]!=CS_OFF)) return 0;
    }
    if (tags[CS_CLARK]) {
        int t=tags[CS_CLARK];
        if ((t!=CS_FALL && t!=CS_LAND && t!=CS_DOWN && t!=CS_RETURN && t!=CS_TERMINAL) ||
            !oso_cs_pool(e[CS_CLARK]->hp,e[CS_CLARK]->maximum) ||
            ((t==CS_TERMINAL)!=(e[CS_CLARK]->hp==0))) return 0;
    }
    return tags[CS_BEAM];
}

static struct {
    OsoGuestSwitch frame;
    HIE_tdstSuperObject *world,*inactive;
    int value,terminal;
} oso_cs_remote;

static void oso_cs_reset(void)
{
    memset(&oso_cs_remote,0,sizeof oso_cs_remote);
}

static int oso_cs_current(unsigned long tick)
{
    return tick && tick==oso_snapshot_tick() && oso_snapshot_epoch() &&
        oso_seat()>=1 && oso_seat()<=4 && !oso_reconnecting() &&
        oso_level() && !strcmp(oso_level(),"Morb_20") &&
        !strcmp(g_stEngineStructure.szLevelName,"Morb_20") &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying;
}

static int oso_cs_bound(void)
{
    return oso_cs_remote.world==gp_stDynamicWorld && oso_cs_remote.inactive==gp_stInactiveDynamicWorld &&
           oso_guest_poll_frame(oso_cs_remote.frame,oso_cs_remote.frame.tick,
                                oso_snapshot_epoch(),oso_seat(),oso_level());
}

static int oso_cs_kill_guard(HIE_tdstSuperObject *so)
{
    int role=oso_cs_role(oso_std(so));
    OsoCSGraph g;
    return (role==CS_BEAM || role==CS_AND) && oso_cs_graph(&g) && g.so[role]==so;
}

static void oso_cs_display(HIE_tdstSuperObject *so,tdxHandleToState action)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    if (action && obj->h_3dData && fn_h3dDataGetWantedState(obj->h_3dData) &&
        fn_h3dDataGetFirstStateOfAction(obj->h_3dData)!=action)
        PLA_fn_bSetNewState(so,action,FALSE,FALSE,FALSE);
}

static int oso_cs_buttons(const OsoCSGraph *g,const int *tags)
{
    tdxHandleToState action[CS_AND];
    for (int i=0;i<=CS_AND;i++) {
        if (!tags[i] || !oso_cs_active(g->so[i])) return 0;
        if (i<CS_AND && !(action[i]=tags[i]==CS_ON ? oso_cs_clip(g->mind[i],2,1,38,72) :
                                                    oso_cs_clip(g->mind[i],1,2,10,73))) return 0;
    }
    for (int i=0;i<=CS_AND;i++) {
        if (i<CS_AND) oso_cs_display(g->so[i],action[i]);
        oso_sync_aiuser1(g->so[i],tags[i]==CS_ON);
    }
    return 1;
}

static void oso_cs_apply(const char *line,const OsoEntity *rows,long count,unsigned long tick,long partial)
{
    OsoCSGraph g;
    int tags[CS_COUNT]={0},value;
    if (partial || !line || line!=oso_world_line() || !oso_cs_current(tick) ||
        !(value=oso_cs_sample(rows,count,tags)) || !oso_cs_graph(&g)) return;
    if (value==CS_RETIRED) oso_cs_buttons(&g,tags);
    if (value==CS_ON || value==CS_OFF) {
        if (!oso_cs_active(g.so[CS_BEAM]) || !oso_cs_buttons(&g,tags)) return;
        /* This pass runs AFTER the ordinary enemy HP validator. */
        if (tags[CS_CLARK] && oso_cs_active(g.so[CS_CLARK])) {
            HIE_tdstSuperObject *so=g.so[CS_CLARK];
            int p=g.phase[CS_CLARK];
            int terminal=tags[CS_CLARK]==CS_TERMINAL && oso_confirmed_enemy_death(so);
            oso_cs_remote.terminal=terminal;
            if (!oso_scene_active() && (p==2 || p==4 || p==5 || p==7 || p==9) &&
                (terminal || (tags[CS_CLARK]!=CS_TERMINAL && oso_enemy_facing(so))))
                oso_cs_display(so,oso_cs_reaction(g.mind[CS_CLARK],tags[CS_CLARK]));
        }
    }
    oso_cs_remote.world=gp_stDynamicWorld;
    oso_cs_remote.inactive=gp_stInactiveDynamicWorld;
    oso_cs_remote.frame=(OsoGuestSwitch){tick,oso_snapshot_epoch(),oso_seat()};
    oso_cs_remote.value=value;
}

/* A receive-before-placement poll needs both the same visit and an
 * independently complete new packet. Never combine rows across ticks. */
static int oso_cs_poll(unsigned long tick,int movie)
{
    static OsoEntity pending[OSO_ENTITY_CAP];
    unsigned long stamp;
    long hp[2],count,partial;
    int tags[CS_COUNT]={0},value;
    if (!oso_cs_current(tick) || !oso_cs_bound() || !oso_world_line()) return 0;
    if (tick==oso_cs_remote.frame.tick)
        return movie ? oso_cs_remote.terminal : oso_cs_remote.value==CS_ON;
    if (tick<oso_cs_remote.frame.tick ||
        !oso_decode_world(oso_world_line(),pending,hp,&stamp,&count,&partial) ||
        stamp!=tick || partial) return 0;
    value=oso_cs_sample(pending,count,tags);
    if (movie) return oso_cs_remote.terminal && (value==CS_ON || value==CS_OFF) &&
                      tags[CS_CLARK]==CS_TERMINAL;
    return value==CS_ON;
}

int oso_cs_signal(void *caller,void *target,unsigned long mask,int original)
{
    unsigned long tick;
    OsoCSGraph g;
    MS_tdxHandleToStandardGame st;
    if (mask!=GAM_C_CustBitAIUser1 || !oso_seat() || !(st=oso_std(caller)) ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20")) return original;
    tick=oso_snapshot_tick();
    /* Supply only the two actual movie polls, never set Clark's bit or
     * start a movie. A late tombstone cannot replay the terminal edge. */
    if (st->otObjectPersonalType==16 && st->otObjectFamilyType==14 && st->otObjectModelType==16 &&
        oso_cs_role(oso_std(target))==CS_CLARK) {
        AI_tdstMind *m;
        int p;
        if (!oso_cs_poll(tick,1) || !oso_cs_graph(&g) || target!=g.so[CS_CLARK] ||
            !oso_confirmed_enemy_death(target) ||
            caller!=oso_ly_find(17,14,16,"SUN_Cine_Ray_Clark") || !oso_cs_active(caller) ||
            !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)caller))) ||
            !m->p_stDsgMem || !oso_ly_link(m,3,8,target)) return 0;
        p=oso_barrel_rule(m->p_stIntelligence);
        return (p==3 && oso_ly_rule(m,2)) || (p==24 && oso_ly_rule(m,1));
    }
    if (oso_cs_role(st)!=CS_BEAM) return original;
    if (!oso_cs_graph(&g) || caller!=g.so[CS_BEAM] ||
        target!=g.so[CS_AND] || !oso_cs_active(g.so[CS_BEAM]) ||
        !g.phase[CS_BEAM] ||
        !oso_ly_rule(g.mind[CS_BEAM],g.phase[CS_BEAM]==1 ? 4 : 1)) return 0;
    return oso_cs_poll(tick,0);
}

/* Only retire the fixed laser after the native tombstone AND the already
 * applied same-tick World key. I2 must first deactivate its own effect.
 * A cleared-map startup additionally retires #42; ordinary victory doesn't. */
static void oso_cs_owned(unsigned long tick,const uint32_t *cells)
{
    OsoCSGraph g;
    int v=oso_cs_remote.value;
    if ((v!=CS_RETIRED && v!=CS_REPEAT) || !oso_cs_current(tick) ||
        !oso_cs_bound() || oso_cs_remote.frame.tick!=tick ||
        !oso_owned_key(cells,1160,1) || !oso_cs_graph(&g)) return;
    for (int i=CS_BEAM;i>=(v==CS_REPEAT ? CS_AND : CS_BEAM);--i) {
        HIE_tdstSuperObject *so=g.so[i];
        tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
        if ((oso_std(so)->ucMiscFlags&7)==3) continue;
        if ((i==CS_BEAM && g.phase[i]==2) || !obj->h_3dData || so->hFirstElementDyn ||
            (!oso_cs_active(so) && !(so->hFatherDyn==gp_stInactiveDynamicWorld &&
              (oso_std(so)->ucMiscFlags&7)==2))) return;
        fn_vKillEngineObjectNotAlways(obj);
    }
}

/* Guests keep initialization and the native laser visual only. Never
 * replay the switch count, sound-volume hold, beam hits or I9 damage. */
int oso_cs_skip(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,unsigned rule)
{
    MS_tdxHandleToStandardGame st;
    OsoCSGraph g;
    int i;
    if (strcmp(g_stEngineStructure.szLevelName,"Morb_20") ||
        !(st=oso_std(so)) || (i=oso_cs_role(st))<0) return 0;
    if (!oso_seat()) {
        if (i!=CS_BEAM || (rule!=5 && rule!=7) || (so==oso_running_pickup && oso_pickup_owner))
            return 0;
        return oso_cs_hazard(so) && oso_barrel_rule(ai)==2;
    }
    if (!oso_cs_graph(&g) || g.so[i]!=so || g.mind[i]->p_stIntelligence!=ai) return 0;
    if (i<CS_AND) return g.phase[i]==2 || g.phase[i]==4;
    if (i==CS_AND) return g.phase[i]==2 || g.phase[i]==3;
    if (i==CS_BEAM) return g.phase[i]==2 && rule>=5 && rule<=7;
    return g.phase[i]==9 && rule==1;
}
#endif
#endif
