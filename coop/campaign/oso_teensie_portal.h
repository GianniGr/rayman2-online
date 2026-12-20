#ifndef OSO_TEENSIE_PORTAL_H
#define OSO_TEENSIE_PORTAL_H
/* Host GameEng.c, after oso_eco_exit.h and oso_teensie_escort.h.
 * I1 (including Wait) and arrival I4/I5 stay native.
 * Reuse the fade adapters' physical body, roster and socket-generation checks. */
typedef struct {
    const char *level,*name;
    int uid,family,model,previous,delay;
    float inner,outer;
} OsoTPProfile;
static const OsoTPProfile oso_tp_profiles[]={
    {"Learn_60","OLP_Pastille",47,18,24,220,0,1.5,8},
    {"Ski_60","DOT_PastilleVersLaMapMonde",33,17,23,30,300,3,8},
    {"Chase_22","FRG_PastilleVersLaMapMonde",58,20,29,18,0,3,8},
    {"GLob_20","GRP_YAM_PastilleVersLaMapMonde_I2",35,24,31,205,0,2,8},
    {"Whale_10","XAP_YAM_PastilleVersLaMapMonde_I1",38,22,28,50,0,2,8},
    {"Cask_30","PorteMapMonde",69,30,43,75,0,5,8},
    {"Nave_20","STH_YAM_PastilleVersLaMapMonde_I1",153,27,35,85,0,2.5,7},
    {"Seat_11","VIM_YAM_PastilleVersLaMapMonde",41,26,33,41,1000,3,8},
    {"Earth_30","SpiraleMapMonde",41,20,26,103,0,3,8},
    {"Morb_20","DS1_YAM_PastilleVersLaMapMonde_I1",30,21,23,215,0,4,8},
};

/* PC rule order, including terminator. Fingerprint depth/type and scalar
 * arguments, not relocated addresses or the interpreter's skip cache.
 * teensie_portal_profiles.py checks every tree against every signed image. */
enum { TP_RANGE, TP_NEAR, TP_CENTER, TP_TURN, TP_SHRINK, TP_CAMERA, TP_EXIT };
static const struct { int phase,rule,count; uint32_t hash; } oso_tp_rules[]={
    {7,1,15,0x0b9302b2},
    {2,1,31,0xccf68d60},
    {2,2,73,0x5188da2e},
    {3,1,58,0x4434e6ec},
    {3,2,83,0xf7709ef3},
    {6,1,44,0x2616de80},
    {6,2,84,0x49cf37dd},
};
typedef struct {
    OsoFade who;
    const OsoTPProfile *profile;
    AI_tdstMind *mind,*brain;
    AI_tdstNodeInterpret *trees[7];
    char *vars;
    DNM_tdstDynamics *dyn;
    void *coll,*action,*before_action;
    POS_tdstCompletePosition pose;
    MTH3D_tdstVector scale;
    unsigned long flags,bits,frame;
    int site,from,locked,moved,hidden,pair,old_previous,old_exit,old_zone,old_hp,saved;
} OsoTP;
typedef struct {
    AI_tdstNodeInterpret *copy;
    int at,transition,sampled,failed,read,saving,consumed,motion;
    float distance;
} OsoTPRun;
static OsoTP oso_tp;
static OsoTPRun *oso_tp_run;
int oso_tp_running;

/* Only I7 may elect. A first-clear handoff supplies an operand, never a
 * distance result. A pending NPC or a failed bind cannot choose a rival. */
static int oso_tp_choose(OsoFade *s)
{
    unsigned long owner,connection;
    uint64_t lease;
    int seat=oso_teensie_handoff(s->actor,&owner,&lease,&connection);
    /* A revoked/recycled body can still be locked at the portal center.
     * Don't write it or let it block a survivor's fresh approach. */
    if (!seat) {
        if (!oso_fade_choose_except(s,GAM_C_CustBitNoAI)) return 0;
        /* No escort pin survived. Bind before I7 measures this hero: a
         * replacement socket must run its own DistanceToPerso comparison. */
        s->connection=oso_direct_connection(s->seat);
        return s->connection!=0;
    }
    if (seat<1 || seat>4 || !owner || !lease || !connection ||
        !oso_fade_body(s,(unsigned)seat,oso_campaign_live(1)&~oso_fresh_clones(),1) ||
        s->owner!=owner || s->lease!=lease) return 0;
    s->connection=connection;
    return oso_fade_connected(s);
}

static const OsoTPProfile *oso_tp_profile(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st;
    unsigned i;
    if (oso_seat() || !(st=oso_std(actor))) return NULL;
    for (i=0;i<sizeof oso_tp_profiles/sizeof *oso_tp_profiles;i++) {
        const OsoTPProfile *p=oso_tp_profiles+i;
        if (st->otObjectPersonalType==p->uid-1 &&
            oso_director_map_equal(g_stEngineStructure.szLevelName,p->level)) {
            const char *dir=getenv("OSO_DIR"),*opt=getenv("OSO_CAMPAIGN");
            return dir && *dir && opt && !strcmp(opt,"1") ? p : NULL;
        }
    }
    return NULL;
}

static int oso_tp_fields(OsoTP *g)
{
    static const unsigned offsets[]={57,0,4,8,12,16,20,32,36,40,44,56};
    static const unsigned kinds[]={0,7,7,5,5,5,11,9,5,7,11,0};
    AI_tdstDsgMem *m=g->mind->p_stDsgMem;
    AI_tdstDsgVar *desc;
    AI_tdstDsgVarInfo *v;
    const OsoTPProfile *p=g->profile;
    int i;
    if (!m || !m->p_p_stDsgVar || !(desc=*m->p_p_stDsgVar) || desc->ulSize!=58 ||
        desc->ucNbDsgVar!=12 || !(v=desc->p_stDsgVarInfo) ||
        !g->vars || g->vars!=m->p_cDsgMemBuffer) return 0;
    for (i=0;i<12;i++) if (v[i].ulOffsetInDsgMem!=offsets[i] ||
        v[i].eDsgVarTypeId!=kinds[i] || v[i].eSaveType) return 0;
    for (i=0;i<2;i++) {
        const char *b=i ? g->vars : m->p_cDsgMemBufferInit;
        int fields[3];
        float radius[2];
        if (!b || b[57] || b[56]) return 0;
        memcpy(radius,b,8);
        memcpy(fields,b+8,12);
        /* I1 node 11: d2 += d1. Never replace the live comparison by 8. */
        if (radius[0]!=p->inner || radius[1]!=p->outer+(i ? p->inner : 0) ||
            fields[0]!=p->delay || fields[1]!=p->previous || fields[2]!=1) return 0;
    }
    return 1;
}

static int oso_tp_shape(OsoTP *g,int site,AI_tdstNodeInterpret *n)
{
    OsoFade *s=&g->who;
    uint32_t hash=2166136261u;
    int i;
    if (!n) return 0;
    for (i=0;i<oso_tp_rules[site].count;i++,n++) {
        uint32_t arg=(uint32_t)n->uParam.lValue;
        if (!n->ucDepth && i!=oso_tp_rules[site].count-1) return 0;
        switch (n->eType) {
        case 20:
            if (!n->uParam.szString || strcmp(n->uParam.szString,i==82 ? "raycap" : "mapmonde")) return 0;
            arg=0; break;
        case 23:
            if (site==TP_TURN || site==TP_CAMERA) {
                if (!oso_std_camera_operand(n)) return 0;
            } else if (n->uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->main)) return 0;
            arg=0; break;
        case 24:
            if (!g->action || n->uParam.tdxstHandleToState!=g->action) return 0;
            arg=0; break;
        case 28: {
            AI_tdstComport *to=s->table+(site==TP_RANGE ? 1 : site==TP_NEAR ? 6 :
                                        site==TP_SHRINK ? 5 : 2);
            if (site==TP_CENTER && i==51) {
                AI_tdstMind *base=oso_staged_mind(HIE_fn_hGetSuperObjectObject(s->main));
                if (!base || !(to=oso_staged_table(base->p_stIntelligence,46))) return 0;
                to+=10;
            }
            if (n->uParam.pComport!=to) return 0;
            arg=0; break;
        }
        case 30: case 32: arg=0; break; /* sound and particle handles */
        }
        hash=(hash^((uint32_t)n->ucDepth*256+n->eType))*16777619u;
        hash=(hash^arg)*16777619u;
    }
    return hash==oso_tp_rules[site].hash;
}

static int oso_tp_controller(OsoTP *g,int bind)
{
    OsoFade *s=&g->who;
    HIE_tdstSuperObject *so;
    const OsoTPProfile *p=g->profile;
    const char *name;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *init;
    char label[16];
    int found=0,i;
    if (!p || !s->world || gp_stDynamicWorld!=s->world ||
        s->submap!=g_stEngineStructure.lSubMapNumber ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,p->level) ||
        s->main!=g_stEngineStructure.g_hMainActor || !(st=oso_std(s->main)) ||
        st->h_SuperObject!=s->main || st->otObjectPersonalType || st->otObjectFamilyType ||
        st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always)) return 0;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        if (!(st=oso_std(so)) || st->otObjectPersonalType!=p->uid-1) continue;
        if (found || so!=s->actor || so->hFatherDyn!=s->world || !so->hGlobalMatrix ||
            st->h_SuperObject!=so || st->otObjectFamilyType!=p->family ||
            st->otObjectModelType!=p->model || (st->ucMiscFlags&GAM_C_Always) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(p->uid-1)) || strcmp(name,p->name)) return 0;
        found=1;
    }
    if (!found || !(m=oso_staged_mind(HIE_fn_hGetSuperObjectObject(s->actor))) ||
        !m->p_stDsgMem || m->p_stReflex || m->p_stIntelligence!=s->ai ||
        !(c=oso_staged_table(s->ai,7)) || s->ai->p_stCurrentSchedule) return 0;
    oso_type_label(label,p->family,0);
    if (strcmp(label,"pastille")) return 0;
    oso_type_label(label,p->model,1);
    if (strcmp(label,"YAM_PastilleVer")) return 0;
    for (i=0;i<7;i++) if (c[i].p_stSchedule || !c[i].p_stRules ||
        c[i].ucNbRules!=((i==1 || i==2 || i==5) ? 2 : 1)) return 0;
    /* I1's arrival branch uses the very same relocated state as I2. */
    if (!(init=c[0].p_stRules->p_stNodeInterpret)) return 0;
    for (i=0;i<73;i++) if (!init[i].ucDepth) return 0;
    if (init[73].ucDepth!=4 || init[73].eType!=24 || !init[73].uParam.tdxstHandleToState) return 0;
    if (bind) {
        g->mind=m;
        g->vars=m->p_stDsgMem->p_cDsgMemBuffer;
        g->action=init[73].uParam.tdxstHandleToState;
        s->table=c;
    }
    if (s->table!=c || g->mind!=m || init[73].uParam.tdxstHandleToState!=g->action ||
        !oso_tp_fields(g)) return 0;
    for (i=0;i<7;i++) {
        AI_tdstNodeInterpret *tree=c[oso_tp_rules[i].phase-1].p_stRules[oso_tp_rules[i].rule-1].p_stNodeInterpret;
        if (bind) g->trees[i]=tree;
        if (g->trees[i]!=tree || !oso_tp_shape(g,i,tree)) return 0;
    }
    return 1;
}

/* Physical identity is deliberately separate from authorization. A departing
 * seat may be unlocked before presence changes, but may never finish. */
static int oso_tp_body(OsoTP *g,int bind)
{
    OsoFade *s=&g->who;
    tdstEngineObject *o=s->recipient;
    AI_tdstMind *m;
    AI_tdstDsgVarInfo *v;
    DNM_tdstDynamics *dyn;
    unsigned i;
    if (!s->seat || s->seat>4 || !s->hero || s->world!=gp_stDynamicWorld ||
        (oso_fresh_clones()&(1u<<(s->seat-1))) ||
        s->submap!=g_stEngineStructure.lSubMapNumber || !oso_director_map_equal(
            g_stEngineStructure.szLevelName,g->profile->level) ||
        s->main!=g_stEngineStructure.g_hMainActor ||
        oso_player_actor(s->seat)!=s->hero || oso_actor_generation(s->seat)!=s->lease ||
        oso_owner_id(s->seat-1)!=s->owner || !s->lease || !s->owner ||
        HIE_fn_hGetSuperObjectObject(s->hero)!=o || !o || o->h_StandardGame!=s->standard ||
        s->standard->h_SuperObject!=s->hero || o->h_3dData!=s->draw ||
        !(m=oso_staged_mind(o)) || !m->p_stDsgMem || m->p_stDsgMem->p_cDsgMemBuffer!=s->vars ||
        !m->p_stDsgMem->p_p_stDsgVar || !*m->p_stDsgMem->p_p_stDsgVar ||
        (*m->p_stDsgMem->p_p_stDsgVar)->ucNbDsgVar!=115 ||
        !(v=(*m->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo) ||
        v[9].ulOffsetInDsgMem!=519 || v[9].eDsgVarTypeId!=2 ||
        !o->h_CollSet || !o->h_Dynam || !(dyn=fn_p_stDynamGetDynamics(o->h_Dynam))) return 0;
    for (i=1;i<=4;i++) if (i!=s->seat) {
        HIE_tdstSuperObject *other=i==1 ? s->main : oso_player_actor(i);
        tdstEngineObject *peer=other ? HIE_fn_hGetSuperObjectObject(other) : NULL;
        AI_tdstMind *brain=oso_staged_mind(peer);
        if (peer && (peer==o || peer->h_Dynam==o->h_Dynam ||
            (peer->h_Dynam && fn_p_stDynamGetDynamics(peer->h_Dynam)==dyn) ||
            peer->h_CollSet==o->h_CollSet ||
            peer->h_3dData==s->draw || peer->h_StandardGame==s->standard ||
            (brain && (brain==m || brain->p_stIntelligence==m->p_stIntelligence ||
             (brain->p_stDsgMem && brain->p_stDsgMem->p_cDsgMemBuffer==s->vars))))) return 0;
    }
    if (bind) { g->brain=m; g->dyn=dyn; g->coll=o->h_CollSet; }
    return g->brain==m && g->dyn==dyn && g->coll==o->h_CollSet;
}

static int oso_tp_live(OsoTP *g)
{
    OsoFade *s=&g->who;
    MS_tdxHandleToStandardGame st;
    const char *expected=getenv("OSO_EXPECT_MAP");
    return oso_director_host() && expected && oso_director_map_equal(expected,g->profile->level) &&
        oso_visit_started && oso_world_required() && !oso_world_preview.active &&
        oso_stage!=OSO_ENCOUNTER_DEFEATED && !oso_life_wiped() && !oso_reconnecting() &&
        !oso_scene_active() && !oso_control_sequence() && !g_stEngineStructure.xDemoMode &&
        !g_stEngineStructure.g_hNextMainActor && oso_eco_live(s) && oso_tp_body(g,0) &&
        (st=oso_std(s->actor)) && (st->ucMiscFlags&GAM_C_Active) &&
        !(st->ucMiscFlags&GAM_C_DesactivateAtAll) && !(st->ulCustomBits&GAM_C_CustBitNoAI) &&
        (g->site<TP_TURN || g->site==TP_EXIT || (s->standard->ulCustomBits&GAM_C_CustBitNoAI)) &&
        s->ai->p_stCurrentComport==s->table+oso_tp_rules[g->site].phase-1 &&
        s->ai->p_stPrevComport==s->table+g->from-1 && oso_tp_fields(g);
}

static int oso_tp_pair(OsoTP *g)
{
    return g->pair && g_stEngineStructure.ucPreviousLevel==g->profile->previous &&
        g_stEngineStructure.ucExitIdToQuitPrevLevel==1;
}

static void oso_tp_drop(int rearm)
{
    OsoTP *g=&oso_tp;
    OsoFade *s=&g->who;
    int same=s->world && gp_stDynamicWorld==s->world && s->submap==g_stEngineStructure.lSubMapNumber &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,g->profile->level) &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying;
    if (oso_tp_run) oso_tp_run->failed=1;
    if (same && oso_tp_pair(g)) {
        g_stEngineStructure.ucPreviousLevel=(unsigned char)g->old_previous;
        g_stEngineStructure.ucExitIdToQuitPrevLevel=(unsigned char)g->old_exit;
    }
    if (same && g->locked && oso_tp_body(g,0)) {
        unsigned long mask=GAM_C_CustBitNoAI|GAM_C_CustBitActorHasShadow;
        fn_vStandardGameSetCustomBits(s->standard,(s->standard->ulCustomBits&~mask)|(g->bits&mask));
        if (g->hidden) s->hero->ulFlags=(s->hero->ulFlags&~2ul)|(g->flags&2);
        if (CS_fn_eGetPrivilegedActivationZone(1,g->coll,0)==2)
            CS_fn_vSetPrivilegedActivationZone(1,g->coll,0,(unsigned char)g->old_zone);
        if (g->saved && s->standard->ucSaveHitPoints==g->saved)
            fn_vStandardGameSetHitPointsInit(s->standard,(unsigned char)g->old_hp);
        if (g->moved) {
            DNM_M_vDynamicsSetScale(g->dyn,g->scale.xX,g->scale.xY,g->scale.xZ);
            DNM_M_vDynamicsSetChangeScale(g->dyn,1);
        }
        /* Do not displace a respawn, a death animation or a newer action. */
        if (oso_eco_live(s) && !g_stEngineStructure.g_hNextMainActor) {
            if (g->before_action && fn_h3dDataGetCurrentState(s->draw)==g->action &&
                PLA_fn_bSetNewState(s->hero,g->before_action,1,0,0)) {
                void *card=fn_hGetStateMechanicsIdCard(g->before_action);
                if (card!=DNM_M_pDynamicsGetCurrentIdCard(g->dyn)) DNM_fn_vChangeIdCard(g->dyn,card);
            }
            if (g->moved && s->hero->hFatherDyn==s->world) {
                MEC_vImposeRotationMatrix(g->dyn,&g->pose);
                MEC_vInitTranslation(g->dyn,s->hero,POS_fn_p_stGetTranslationVector(&g->pose));
            }
        }
    }
    /* Abort to idle only for our own already-enabled outbound controller.
     * I1 would add d1 to d2 twice. I7 must execute a new native approach. */
    if (same && rearm && g->site!=TP_RANGE && oso_tp_controller(g,0) &&
        s->ai->p_stCurrentComport==s->table+oso_tp_rules[g->site].phase-1 &&
        s->ai->p_stPrevComport==s->table+g->from-1 && M_GetMSHandle(s->actor,3dData)) {
        if (g->hidden) s->actor->ulFlags&=~2ul;
        fn_v3dDataSetBrainComputationFrequency(M_GetMSHandle(s->actor,3dData),3);
        fn_ucChangeComportIntell(s->ai,s->table+6);
    }
    *g=(OsoTP){0};
}

void oso_tp_reset(void) { oso_tp_drop(0); }

static void oso_tp_tick(void)
{
    OsoTP *g=&oso_tp;
    if (g->who.seat && (!oso_tp_controller(g,0) || !oso_tp_live(g) ||
        !oso_fade_connected(&g->who) || oso_tp_rules[g->site].rule!=1 ||
        (g->pair && !oso_tp_pair(g)))) oso_tp_drop(1);
}

void oso_tp_presence(unsigned ready,const unsigned long *incoming)
{
    OsoFade *s=&oso_tp.who;
    if (s->seat && (!(ready&(1u<<(s->seat-1))) || incoming[s->seat-1]!=s->owner)) oso_tp_drop(1);
}

/* A late clone must not copy a locked/shrunken P1 as its native template. */
int oso_tp_template_busy(void) { return oso_tp.locked && oso_tp.who.seat==1; }

static int oso_tp_current(void)
{
    OsoTP *g=&oso_tp;
    return oso_tp_run && !oso_tp_run->failed && !oso_tp_run->consumed && !oso_fade_paused() &&
        g_p_stIntelligence==g->who.ai && !g_ucIsInMacro && !ucIsInSchedule &&
        g_ucNRule==oso_tp_rules[g->site].rule && g->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        oso_tp_live(g);
}

/* Function.c, after the actual native distance evaluation. Center uses
 * hero.DistanceToPersoCenter(Me), i.e. the opposite operand order. */
void oso_tp_sample(void *actor,void *origin,void *target,void *next,int center,float d)
{
    OsoTPRun *r=oso_tp_run;
    OsoTP *g=&oso_tp;
    OsoFade *s=&g->who;
    if (!r) return;
    if (!oso_tp_current() || actor!=s->actor || r->sampled || !(d>=0 && d<MTH_C_InfinitPlus) ||
        (center ? g->site!=TP_CENTER || next!=r->copy+30 || origin!=s->hero || target!=actor :
         origin!=actor || target!=s->hero ||
         !((g->site==TP_RANGE && next==r->copy+4) || (g->site==TP_NEAR && next==r->copy+17))))
        r->failed=1;
    else { r->sampled=1; r->distance=d; }
}

/* Check the resolved Ultra recipient before turn/zoom and the evaluated
 * Perso after both arguments to FixePositionPerso. The portal also turns
 * itself (P165), which is not an owner operation. */
int oso_tp_motion(void *actor,void *target,void *cursor,int proc)
{
    OsoTPRun *r=oso_tp_run;
    OsoTP *g=&oso_tp;
    if (!r) return 1;
    if (actor!=g->who.actor || !oso_tp_current()) goto fail;
    if (proc==165 && target==actor && ((g->site==TP_TURN && cursor==r->copy+1) ||
        (g->site==TP_CENTER && cursor==r->copy+10))) return 1;
    if (target!=g->who.hero || !g->locked || !oso_fade_connected(&g->who)) goto fail;
    if (proc==166 && g->site==TP_TURN && r->at==4 && cursor==r->copy+7) {
        g->moved=1;
        r->motion=1;
    } else if (proc==173 && g->site==TP_SHRINK && r->at==23 && cursor==r->copy+26) {
        r->motion=1;
    } else if (proc==200 && ((g->site==TP_SHRINK && r->at==30 && r->motion==1 &&
               cursor==r->copy+38) || (g->site==TP_EXIT && !r->at && cursor==r->copy+3))) {
        r->motion=2;
    } else goto fail;
    return 1;
fail:
    r->failed=1;
    return 0;
}

int oso_tp_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoTPRun *r=oso_tp_run;
    OsoTP *g=&oso_tp;
    OsoFade *s=&g->who;
    int at;
    if (!r) return 1;
    if (actor!=s->actor || !oso_tp_current()) goto fail;
    for (at=0;at<oso_tp_rules[g->site].count && node!=r->copy+at;at++) {}
    if (at>=oso_tp_rules[g->site].count-1 || at<=r->at || (r->at<0 && at)) goto fail;
    r->at=at;
    switch (g->site) {
    case TP_RANGE:
        if (at==6 && (!r->sampled || !(r->distance<g->profile->inner+g->profile->outer) ||
            !oso_fade_connected(s))) goto fail;
        if (at==12) {
            if (!oso_fade_connected(s)) goto fail;
            r->transition=2;
        }
        break;
    case TP_NEAR:
        if (at==28) {
            if (!r->sampled || !(r->distance>g->profile->inner+g->profile->outer)) goto fail;
            r->transition=7;
        }
        break;
    case TP_CENTER:
        if (at==32) {
            if (!r->sampled || !(r->distance<g->profile->inner) || s->vars[519]==19 ||
                !oso_fade_connected(s) || (s->standard->ulCustomBits&GAM_C_CustBitNoAI)) goto fail;
            g->bits=s->standard->ulCustomBits;
            g->flags=s->hero->ulFlags;
            g->pose=*HIE_fn_hGetSuperObjectGlobalMatrix(s->hero);
            g->scale.xX=DNM_M_p_stDynamicsGetScaleX(g->dyn);
            g->scale.xY=DNM_M_p_stDynamicsGetScaleY(g->dyn);
            g->scale.xZ=DNM_M_p_stDynamicsGetScaleZ(g->dyn);
            g->before_action=fn_h3dDataGetCurrentState(s->draw);
            g->old_zone=CS_fn_eGetPrivilegedActivationZone(1,g->coll,0);
            g->locked=1;
        }
        if (at>=38 && !g->locked) goto fail;
        if (at==70) {
            if (!(s->standard->ulCustomBits&GAM_C_CustBitNoAI) ||
                (s->standard->ulCustomBits&GAM_C_CustBitActorHasShadow) ||
                CS_fn_eGetPrivilegedActivationZone(1,g->coll,0)!=2) goto fail;
            r->transition=3;
        }
        break;
    case TP_SHRINK:
        if (at==39) {
            if (!g->moved || g->pair || !oso_fade_connected(s)) goto fail;
            g->old_previous=g_stEngineStructure.ucPreviousLevel;
            g->old_exit=g_stEngineStructure.ucExitIdToQuitPrevLevel;
            g->pair=1;
        }
        if (at>=42 && !oso_tp_pair(g)) goto fail;
        if (at==69) g->hidden=1;
        if (at==80) {
            if (!g->hidden || !(s->hero->ulFlags&2)) goto fail;
            r->transition=6;
        }
        break;
    case TP_CAMERA: case TP_EXIT:
        if (!oso_tp_pair(g) || !g->hidden) goto fail;
        if (g->site==TP_EXIT && at && r->motion!=2) goto fail;
        if (g->site==TP_EXIT && at==13 && (s->standard->ulCustomBits&GAM_C_CustBitNoAI)) goto fail;
        break;
    }
    return 1;
fail:
    r->failed=1;
    return 0;
}

static int oso_tp_hp_site(void *actor,void *next,void *object,long hp)
{
    OsoFade *s=&oso_tp.who;
    return oso_tp_current() && oso_tp.site==TP_EXIT && oso_tp_run->at==13 &&
        actor==s->actor && next==oso_tp_run->copy+17 && object==s->recipient &&
        hp>0 && hp==s->standard->ucHitPoints && oso_tp_pair(&oso_tp) && oso_fade_connected(s);
}
void oso_tp_read(void *actor,void *next,void *object,long hp)
{
    OsoTPRun *r=oso_tp_run;
    if (!r) return;
    if (r->read || !oso_tp_hp_site(actor,next,object,hp)) r->failed=1;
    else r->read=(int)hp;
}
int oso_tp_hp(void *actor,void *next,void *object,long hp)
{
    OsoTPRun *r=oso_tp_run;
    if (!r) return !oso_tp_profile(actor);
    if (r->saving || r->read!=hp || !oso_tp_hp_site(actor,next,object,hp)) {
        r->failed=1;
        return 0;
    }
    oso_tp.old_hp=oso_tp.who.standard->ucSaveHitPoints;
    r->saving=1;
    return 1;
}
void oso_tp_saved(void *actor,void *next,void *object,unsigned hp)
{
    OsoTPRun *r=oso_tp_run;
    if (!r) return;
    if (r->failed || !r->saving || oso_tp.saved || hp!=(unsigned)r->read ||
        hp!=oso_tp.who.standard->ucSaveHitPoints) r->failed=1;
    else {
        oso_tp.saved=(int)hp;
        if (!oso_tp_hp_site(actor,next,object,hp)) r->failed=1;
    }
}

int oso_tp_allow(void *actor,void *next,int autosave,const char *literal)
{
    OsoTPRun *r=oso_tp_run;
    OsoTP *g=&oso_tp;
    OsoFade *s=&g->who;
    int ok;
    if (!r) return !oso_tp_profile(actor) && (!s->actor || actor!=s->actor);
    ok=actor==s->actor && g->site==TP_EXIT && r->at==81 && next==r->copy+83 &&
        autosave==1 && literal && literal==g->trees[TP_EXIT][82].uParam.szString &&
        oso_tp_controller(g,0) && oso_tp_current() && oso_tp_pair(g) &&
        g->saved && g->saved==s->standard->ucHitPoints && g->saved==s->standard->ucSaveHitPoints &&
        oso_fade_connected(s);
    r->consumed=1;
    if (!ok) r->failed=1;
    return ok;
}

/* All seven outbound rules are immediate. Never retain a stack tree across
 * a Wait, or let the old independent nearest-seat query run on the copy. */
int oso_tp_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int start)
{
    const OsoTPProfile *p=oso_tp_profile(actor);
    OsoTP *g=&oso_tp;
    OsoFade *s=&g->who;
    OsoTPRun run={0};
    AI_tdstNodeInterpret copy[84];
    AI_tdstComport *c;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    int i;
    if (!p && (!s->actor || actor!=s->actor)) return 0;
    if (oso_tp_run) { oso_tp_run->failed=1; return -1; }
    if (!p || !(c=oso_staged_table(ai,7))) goto reject;
    if (ai->p_stCurrentComport==c || ai->p_stCurrentComport==c+3 || ai->p_stCurrentComport==c+4) {
        if (s->actor) oso_tp_drop(0);
        return 0;
    }
    if (!start || !tree || !g_ucNRule || g_p_stIntelligence!=ai || ucIsInSchedule || g_ucIsInMacro)
        goto reject;
    if (ai->p_stCurrentComport==c+6) {
        if (s->actor) goto reject;
        g->profile=p;
        s->actor=actor;
        s->world=gp_stDynamicWorld;
        s->main=g_stEngineStructure.g_hMainActor;
        s->submap=g_stEngineStructure.lSubMapNumber;
        s->ai=ai;
        for (i=0;i<7;i++) if (ai->p_stPrevComport==c+i) g->from=i+1;
        if (!g->from || !oso_tp_controller(g,1) || !oso_tp_choose(s) ||
            !oso_tp_body(g,1) || (s->standard->ulCustomBits&GAM_C_CustBitNoAI)) goto reject;
    } else if (s->actor!=actor || g->profile!=p || s->ai!=ai || !oso_tp_controller(g,0) ||
        !oso_fade_connected(s) || (oso_tp_rules[g->site].rule==2 && now!=g->frame)) goto reject;
    if (oso_fade_paused() || g_ucNRule!=oso_tp_rules[g->site].rule ||
        tree!=g->trees[g->site] || !oso_tp_live(g)) goto reject;
    g->frame=now;
    for (i=0;i<oso_tp_rules[g->site].count;i++) {
        copy[i]=tree[i];
        copy[i].uwNodeToSkip=0;
        if ((copy[i].eType==0 && copy[i].uParam.lValue==12) ||
            (copy[i].eType==23 && copy[i].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(s->main))) {
            copy[i].eType=23;
            copy[i].uParam.p_stEngObjValue=s->recipient;
        }
    }
    run.copy=copy;
    run.at=-1;
    oso_tp_run=&run;
    oso_tp_running=1;
    fn_p_stIntelligenceEvalTreeEngine(actor,copy,value);
    oso_tp_running=0;
    oso_tp_run=NULL;
    if (run.failed || run.at<0 || (g->site==TP_TURN && run.motion!=1) ||
        (g->site==TP_SHRINK && !run.transition && run.motion!=2)) goto reject;
    if (run.consumed) {
        if (g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel) goto reject;
        *g=(OsoTP){0};
        return 1;
    }
    if (run.transition) {
        int from=oso_tp_rules[g->site].phase;
        if (ai->p_stPrevComport!=c+from-1 || ai->p_stCurrentComport!=c+run.transition-1) goto reject;
        if (run.transition==7) {
            *g=(OsoTP){0};
            return 1;
        }
        g->from=from;
        g->site++;
        if (!oso_tp_live(g) || !oso_fade_connected(s)) goto reject;
        if (g->site==TP_NEAR || g->site==TP_TURN)
            oso_ai_observe(actor,g_ucNRule,g->site==TP_NEAR ? "PORTAL_RANGE_SEAT" :
                           "PORTAL_CENTER_SEAT",(int)s->seat);
    } else {
        if (!oso_tp_live(g) || (g->site==TP_NEAR && !run.sampled) ||
            (g->site==TP_CENTER && g->locked) || (g->site==TP_SHRINK && g->pair) ||
            (g->site==TP_EXIT && run.at!=3)) goto reject;
        if (g->site==TP_RANGE) *g=(OsoTP){0};
        else g->site+=oso_tp_rules[g->site].rule==1 ? 1 : -1;
    }
    return 1;
reject:
    oso_tp_drop(1);
    return -1;
}
#endif
