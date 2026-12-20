/* GameEng.c after oso_morb_fade.h. Plum_10 #71, one immediate rule
 * per behavior. Only a native I1 -> I3 can authorize a later recenter.
 * See python -B -m campaign.colossus_profiles for the installed PC trees. */
#ifndef OSO_COLOSSUS_H
#define OSO_COLOSSUS_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Depth, type, raw operand. Negative values denote relocations. */
typedef struct { unsigned char depth,type; int arg; } OsoColNode;
enum { COL_MAIN=-1, COL_CAMERA=-2, COL_I2=-3, COL_I3=-4, COL_BODY_I6=-5 };
static const OsoColNode oso_col_board[]={
    {1,4,158},{2,11,0},{2,18,0},
    {1,2,11},{2,11,1},{2,2,12},{3,23,COL_CAMERA},{3,9,0},
    {1,0,5},{2,1,0},{3,2,24},{4,0,12},{4,1,104},{5,0,11},
    {3,1,4},{4,2,12},{5,23,COL_MAIN},{5,11,9},{4,12,0},{1,0,8},
    {2,2,24},{3,11,0},{3,4,174},{4,12,28},{4,12,1},
    {2,4,69},{3,28,COL_I3},{0,8,0}
};
static const OsoColNode oso_col_follow[]={
    {1,0,0},{2,1,49},{3,11,0},{1,0,8},{2,4,158},{3,11,0},{3,18,0},
    {1,0,9},{2,4,139},{3,0,11},{0,8,0}
};
static const OsoColNode oso_col_center[]={
    {1,0,0},{2,1,7},{3,3,184},{4,2,17},{5,11,1},{5,2,12},
    {6,23,COL_CAMERA},{6,9,0},{3,13,0x40a00000},{1,0,8},
    {2,2,24},{3,0,12},{3,4,433},{4,3,163},
    {2,2,11},{3,11,1},{3,3,54},{4,2,17},{5,2,24},{6,0,12},{6,3,0},{5,9,0},
    {2,2,11},{3,2,13},{4,11,1},{3,12,0},
    {2,2,11},{3,2,14},{4,11,1},{3,12,0},
    {2,4,200},{3,0,12},{3,2,16},{4,9,0},{4,3,53},{5,11,1},
    {2,4,88},{3,12,1},{2,4,69},{3,28,COL_I2},{0,8,0}
};
/* Identify the receiver as well. Never run or replace this tree. */
static const OsoColNode oso_col_stop[]={
    {1,0,0},{2,1,75},{3,12,28},{1,0,8},{2,2,11},{3,11,2},{3,16,0},
    {4,13,0x3dcccccd},{4,13,0x3dcccccd},{4,13,0},
    {2,2,11},{3,11,6},{3,12,2000},{2,4,341},{3,12,1},
    {2,4,69},{3,28,COL_BODY_I6},{0,8,0}
};
static const char *const oso_col_names[]={"YAL_MIC_GeantVert_I2","YAL_MIC_TeteDuGeantVert_I3"};

typedef struct {
    HIE_tdstSuperObject *world,*head,*body,*main,*camera,*hero;
    AI_tdstIntelligence *ai,*body_ai;
    AI_tdstComport *table,*body_table;
    AI_tdstNodeInterpret *board,*center;
    tdstEngineObject *recipient;
    MS_tdxHandleToStandardGame standard;
    DNM_tdstDynamics *dyn;
    char *vars,*head_vars;
    long submap;
    unsigned seat,lost;
    unsigned long owner,connection;
    uint64_t lease;
    char sample[12];
} OsoColPin;
static OsoColPin oso_col_pin;
typedef struct {
    AI_tdstNodeInterpret *copy;
    unsigned long frame;
    int boarding,previous,failed;
} OsoColRun;
static OsoColRun *oso_col_run;
int oso_colossus_running;

void oso_colossus_reset(void)
{
    if (oso_col_run) oso_col_run->failed=1;
    memset(&oso_col_pin,0,sizeof oso_col_pin);
}

static int oso_col_scope(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st=oso_std(actor);
    const char *opt,*dir;
    if (!st || st->otObjectPersonalType!=70 || oso_seat() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Plum_10")) return 0;
    opt=getenv("OSO_CAMPAIGN");
    dir=getenv("OSO_DIR");
    return opt && !strcmp(opt,"1") && dir && *dir;
}

static int oso_col_shape(OsoColPin *s,AI_tdstNodeInterpret *n,const OsoColNode *spec)
{
    for (;;n++,spec++) {
        if (n->ucDepth!=spec->depth || n->eType!=spec->type) return 0;
        switch (spec->arg) {
        case COL_MAIN: case COL_CAMERA:
            if (n->uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(
                    spec->arg==COL_MAIN ? s->main : s->camera)) return 0;
            break;
        case COL_I2: if (n->uParam.pComport!=s->table+1) return 0; break;
        case COL_I3: if (n->uParam.pComport!=s->table+2) return 0; break;
        case COL_BODY_I6: if (n->uParam.pComport!=s->body_table+5) return 0; break;
        default:
            if (n->uParam.lValue!=spec->arg) return 0;
            if (!spec->depth) return 1;
        }
    }
}

static AI_tdstComport *oso_col_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *script;
    return ai && ai->p_p_stScriptAI && (script=*ai->p_p_stScriptAI) &&
        script->ulNbComport==count ? script->p_stComport : NULL;
}

/* Type-9 DSG stores a SuperObject, unlike a type-23 literal. Both
 * instance buffers must agree, even though only live d1 is scratch. */
static int oso_col_link(OsoColPin *s,AI_tdstDsgMem *mem,int bind)
{
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    HIE_tdstSuperObject *body;
    if (!mem || !mem->p_cDsgMemBufferInit || !mem->p_cDsgMemBuffer ||
        mem->p_cDsgMemBufferInit==mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=2 || model->ulSize!=sizeof body+12 ||
        !(v=model->p_stDsgVarInfo) || v[0].ulOffsetInDsgMem || v[0].eDsgVarTypeId!=9 ||
        v[0].eSaveType || v[1].ulOffsetInDsgMem!=sizeof body || v[1].eDsgVarTypeId!=11 ||
        v[1].eSaveType) return 0;
    memcpy(&body,mem->p_cDsgMemBuffer,sizeof body);
    if (bind) s->head_vars=mem->p_cDsgMemBuffer;
    return body==s->body && s->head_vars==mem->p_cDsgMemBuffer &&
        !memcmp(mem->p_cDsgMemBufferInit,&body,sizeof body);
}

static int oso_col_controller(OsoColPin *s,int bind)
{
    static const unsigned rules[]={3,2,1,1,1,1};
    HIE_tdstSuperObject *so,*pair[2]={NULL,NULL};
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *head,*body;
    AI_tdstComport *c,*b;
    const char *name;
    unsigned i;
    if (!s->world || s->world!=gp_stDynamicWorld || s->submap!=g_stEngineStructure.lSubMapNumber ||
        s->main!=g_stEngineStructure.g_hMainActor || !(st=oso_std(s->main)) ||
        st->h_SuperObject!=s->main || st->otObjectPersonalType || st->otObjectFamilyType ||
        st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always) ||
        s->camera!=g_stEngineStructure.h_StdCamCaracter || !(st=oso_std(s->camera)) ||
        st->h_SuperObject!=s->camera || !s->camera->hGlobalMatrix ||
        st->otObjectPersonalType!=1 || st->otObjectFamilyType!=1 || st->otObjectModelType!=1)
        return 0;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        st=oso_std(so);
        if (!st || (st->otObjectPersonalType!=69 && st->otObjectPersonalType!=70)) continue;
        i=(unsigned)(st->otObjectPersonalType-69);
        if (pair[i] || so->hFatherDyn!=s->world || !so->hGlobalMatrix || st->h_SuperObject!=so ||
            st->otObjectFamilyType!=27 || st->otObjectModelType!=(long)(34+i) ||
            fn_ucStandardGameGetPlatFormType(st)!=i || !(st->ucMiscFlags&GAM_C_Active) ||
            (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            (st->ulCustomBits&GAM_C_CustBitNoAI) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(st->otObjectPersonalType)) ||
            strcmp(name,oso_col_names[i])) return 0;
        pair[i]=so;
    }
    if (!pair[0] || !pair[1] || pair[1]!=s->head ||
        !(head=oso_fade_mind(HIE_fn_hGetSuperObjectObject(pair[1]))) ||
        !(body=oso_fade_mind(HIE_fn_hGetSuperObjectObject(pair[0]))) ||
        head->p_stReflex || body->p_stReflex || head->p_stIntelligence!=s->ai ||
        !(c=oso_col_table(s->ai,3)) || s->ai->p_stCurrentSchedule ||
        !(b=oso_col_table(body->p_stIntelligence,6))) return 0;
    for (i=0;i<6;i++) {
        if (b[i].ucNbRules!=rules[i] || b[i].p_stSchedule || !b[i].p_stRules ||
            !b[i].p_stRules->p_stNodeInterpret) return 0;
        if (i<3 && (c[i].ucNbRules!=1 || c[i].p_stSchedule || !c[i].p_stRules ||
                    !c[i].p_stRules->p_stNodeInterpret)) return 0;
    }
    if (bind) {
        s->body=pair[0];
        s->body_ai=body->p_stIntelligence;
        s->body_table=b;
        s->table=c;
        s->board=c[0].p_stRules->p_stNodeInterpret;
        s->center=c[2].p_stRules->p_stNodeInterpret;
    }
    return pair[0]==s->body && body->p_stIntelligence==s->body_ai && b==s->body_table &&
        c==s->table && s->board==c[0].p_stRules->p_stNodeInterpret &&
        s->center==c[2].p_stRules->p_stNodeInterpret && oso_col_link(s,head->p_stDsgMem,bind) &&
        oso_col_shape(s,s->board,oso_col_board) && oso_col_shape(s,s->center,oso_col_center) &&
        oso_col_shape(s,c[1].p_stRules->p_stNodeInterpret,oso_col_follow) &&
        oso_col_shape(s,b[2].p_stRules->p_stNodeInterpret,oso_col_stop);
}

static int oso_col_ready(void)
{
    const char *expected=getenv("OSO_EXPECT_MAP");
    return oso_director_host() && expected && oso_director_map_equal(expected,"Plum_10") &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,"Plum_10") &&
        oso_visit_started && oso_world_required() && !oso_world_preview.active &&
        oso_stage!=OSO_ENCOUNTER_DEFEATED && oso_collect!=2 && !oso_life_wiped() &&
        !oso_reconnecting() && !oso_scene_active() && !oso_control_sequence() &&
        !g_stEngineStructure.xDemoMode && !g_stEngineStructure.g_hNextMainActor;
}

/* The Morb helper rejects duplicate seats, owners and 64-bit leases.
 * A real support requires both the parent and complex dynamics link. */
static int oso_col_rider(OsoColPin *s,unsigned seat,unsigned live,int bind)
{
    HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
    tdstEngineObject *obj;
    DNM_tdstDynamics *dyn;
    AI_tdstMind *m,*base;
    AI_tdstDsgMem *mem,*src;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    if (!hero || oso_live_support(seat)!=s->head ||
        !(dyn=oso_life_dyn(hero)) || !(obj=HIE_fn_hGetSuperObjectObject(hero)) ||
        !(m=oso_fade_mind(obj)) || !(base=oso_fade_mind(HIE_fn_hGetSuperObjectObject(s->main))) ||
        !m->p_stAIModel || m->p_stAIModel!=base->p_stAIModel ||
        !(mem=m->p_stDsgMem) || !(src=base->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || !src->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        mem->p_p_stDsgVar!=src->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=115 || model->ulSize!=523 || !(v=model->p_stDsgVarInfo) ||
        v[9].ulOffsetInDsgMem!=519 || v[9].eDsgVarTypeId!=2 || v[9].eSaveType ||
        mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit ||
        (seat!=1 && (dyn==oso_life_dyn(s->main) || mem->p_cDsgMemBuffer==src->p_cDsgMemBuffer ||
                     mem->p_cDsgMemBuffer==src->p_cDsgMemBufferInit))) return 0;
    for (i=2;i<=4;i++) if (i!=seat) {
        HIE_tdstSuperObject *peer=oso_player_actor(i);
        AI_tdstMind *other;
        if (!peer || !oso_std(peer)) continue;
        other=oso_fade_mind(HIE_fn_hGetSuperObjectObject(peer));
        if (dyn==oso_life_dyn(peer) || (other && other->p_stDsgMem &&
            (mem->p_cDsgMemBuffer==other->p_stDsgMem->p_cDsgMemBuffer ||
             mem->p_cDsgMemBuffer==other->p_stDsgMem->p_cDsgMemBufferInit))) return 0;
    }
    if (bind) {
        s->seat=seat;
        s->owner=oso_owner_id(seat-1);
        s->lease=oso_actor_generation(seat);
        s->hero=hero;
        s->recipient=obj;
        s->standard=oso_std(hero);
        s->dyn=dyn;
        s->vars=mem->p_cDsgMemBuffer;
    }
    return hero==s->hero && obj==s->recipient && s->standard==oso_std(hero) &&
        s->dyn==dyn && s->vars==mem->p_cDsgMemBuffer &&
        s->owner==oso_owner_id(seat-1) && s->lease==oso_actor_generation(seat);
}

/* Only at the I1 If16 command, after native module following. Choose
 * among supported riders, nearest then lower seat. DSG9 is tested by AI. */
static int oso_col_choose(OsoColPin *s)
{
    unsigned seat,live=oso_campaign_live(1)&~oso_fresh_clones();
    float best=MTH_C_InfinitPlus;
    for (seat=1;seat<=4;seat++) {
        OsoColPin candidate=*s;
        float square;
        if (!oso_col_rider(&candidate,seat,live,1)) continue;
        square=oso_morb_square(s->head,candidate.hero);
        if (square>=0 && square<best) { best=square; *s=candidate; }
    }
    return s->seat && (s->connection=oso_direct_connection(s->seat))!=0;
}

static int oso_col_owned(OsoColPin *s)
{
    return s->seat && s->connection &&
        oso_col_rider(s,s->seat,oso_campaign_live(1)&~oso_fresh_clones(),0);
}

/* Death detaches the rider. Keep only the head's authority to resume
 * following #70. An early terminal frame must never rearm a rider. */
static int oso_col_pending(OsoColPin *s)
{
    if (!s->lost && oso_col_owned(s)) return 1;
    if (!s->seat || !s->connection || s->hero!=oso_player_actor(s->seat) ||
        s->owner!=oso_owner_id(s->seat-1) || s->lease!=oso_actor_generation(s->seat) ||
        s->standard!=oso_std(s->hero) ||
        !(oso_campaign_live(1)&~oso_fresh_clones()&~(1u<<(s->seat-1))) ||
        (!(oso_campaign_deaths()&(1u<<(s->seat-1))) && s->standard->ucHitPoints &&
         !oso_hero_terminal(s->hero))) return 0;
    s->lost=1;
    return 1;
}

enum { COL_LEFT=2, COL_UNCERTAIN };

/* GameEng polls before actor_tick. The relay publishes drivers first, so
 * the old roster may not match until presence is applied. -1 defers only
 * outside evaluation. Never change recipients inside a running copy. */
static int oso_col_watch(OsoColPin *s,int review)
{
    unsigned long sockets[4],owner;
    unsigned bit;
    if (!s->seat || s->seat>4 || !s->connection || !oso_col_ready() ||
        !oso_col_controller(s,0) || s->ai->p_stCurrentComport!=s->table+2 ||
        s->ai->p_stPrevComport!=s->table || !(oso_std(s->body)->ulCustomBits&(1ul<<27)) ||
        memcmp(s->sample,s->head_vars+sizeof s->body,sizeof s->sample)) return 0;
    if (!oso_fr_snapshot(sockets)) {
        if (!review || oso_party_paused()) return 0;
        /* A support loss during skew must not rearm the old rider. */
        if (!s->lost && !oso_col_pending(s)) s->lost=COL_UNCERTAIN;
        return -1;
    }
    if (sockets[s->seat-1]==s->connection)
        return s->lost<COL_LEFT && oso_col_pending(s);

    /* A held seat keeps its owner. A resume can keep even its actor and
     * lease across a host pause, but the relay generation always advances. */
    bit=1u<<(s->seat-1);
    owner=oso_owner_id(s->seat-1);
    if ((!review && s->lost!=COL_LEFT) ||
        (owner && owner!=s->owner && owner<=s->connection) ||
        ((oso_active_roster()&bit) ? sockets[s->seat-1]<=s->connection :
         oso_player_actor(s->seat)!=NULL || oso_actor_generation(s->seat))) return 0;
    s->lost=COL_LEFT;
    s->hero=NULL;
    s->recipient=NULL;
    s->standard=NULL;
    s->dyn=NULL;
    s->vars=NULL;
    /* The only survivor after an empty-host pause can be the returning seat. */
    if (!(oso_campaign_live(1)&~oso_fresh_clones())) return review ? -1 : 0;
    return 1;
}

static int oso_col_waiting(OsoColPin *s)
{
    return oso_col_watch(s,0)==1;
}

/* Poll even while reconnect suppresses AI. No fallback target on I3. */
static void oso_colossus_tick(void)
{
    if (oso_col_pin.seat && !oso_col_watch(&oso_col_pin,1)) oso_colossus_reset();
}

static void oso_col_subject(AI_tdstNodeInterpret *n,tdstEngineObject *obj)
{
    n->eType=E_ti_PersoRef;
    n->uParam.p_stEngObjValue=obj;
}

/* Guard the actual interpreter path, never replay a condition. I3's
 * final two commands form a pair: SetActionReturn(1), ChangeMyComport. */
int oso_colossus_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoColPin *s=&oso_col_pin;
    OsoColRun *r=oso_col_run;
    int prev,at;
    if (!r || r->failed || actor!=s->head || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        g_p_stIntelligence!=s->ai || r->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        s->world!=gp_stDynamicWorld || s->main!=g_stEngineStructure.g_hMainActor ||
        s->camera!=g_stEngineStructure.h_StdCamCaracter || s->submap!=g_stEngineStructure.lSubMapNumber ||
        s->ai->p_stCurrentComport!=s->table+(r->boarding ? 0 : 2)) goto fail;
    prev=r->previous;
    for (at=0;at<(r->boarding ? 27 : 40);at++) if (node==r->copy+at) break;
    r->previous=at;
    if (r->boarding) {
        if ((at==0 && prev==-1) || (at==3 && prev==0)) return 1;
        if (at==8 && prev==3) {
            if (!oso_col_ready() || !oso_col_choose(s)) return 0; /* prefix only */
            oso_col_subject(r->copy+11,s->recipient);
            oso_col_subject(r->copy+16,s->recipient);
            return 1;
        }
        if (!oso_col_ready() || !oso_col_controller(s,0) || !oso_col_owned(s) ||
            s->vars[519] || s->connection!=oso_direct_connection(s->seat)) goto fail;
        if (at==20 && prev==8 && !(oso_std(s->body)->ulCustomBits&(1ul<<27))) {
            memcpy(s->sample,s->head_vars+sizeof s->body,sizeof s->sample);
            return 1;
        }
        if (at==25 && prev==20 && (oso_std(s->body)->ulCustomBits&(1ul<<27))) return 1;
    } else {
        if (at==0 && prev==-1) return 1;
        if (s->lost) {
            if (at==12 && prev==10) return 1;
            if (at==10 && prev==0 && oso_col_waiting(s) &&
                (s->lost==COL_LEFT || (oso_campaign_deaths()&(1u<<(s->seat-1))))) return 1;
            goto fail;
        }
        if (at==38 && prev==36) return 1;
        if (s->ai->p_stPrevComport!=s->table || !oso_col_owned(s)) goto fail;
        if (at==10 && prev==0 && oso_col_waiting(s)) return 1;
        if ((at==14 && prev==10) || (at==22 && prev==14) || (at==26 && prev==22)) return 1;
        if (at==30 && prev==26 && oso_col_ready() && oso_col_controller(s,0) &&
            (oso_std(s->body)->ulCustomBits&(1ul<<27)) &&
            s->connection==oso_direct_connection(s->seat)) return 1;
        if (at==36 && prev==30) return 1;
    }
fail:
    if (r) r->failed=1;
    return 0;
}

/* Intell.c, after ordinary rule lookup. The private trees have no macro,
 * schedule, action or continuation; no pointer into the copy escapes.
 * 0 passes through, 1 evaluated, -1 finishes just this rule. */
int oso_colossus_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                      AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int at_start)
{
    OsoColPin *s=&oso_col_pin;
    AI_tdstNodeInterpret copy[41];
    AI_tdstComport *c;
    OsoColRun run={0};
    int i;
    if (!oso_col_scope(actor)) {
        if (!actor || actor!=s->head) return 0;
        goto reject;
    }
    if (oso_col_run || !tree || !at_start || g_p_stIntelligence!=ai || g_ucNRule!=1 ||
        g_ucIsInMacro || ucIsInSchedule || !(c=oso_col_table(ai,3))) goto reject;
    if (ai->p_stCurrentComport==c+1) {
        oso_colossus_reset();
        /* Permit the original invalid-body cleanup even after #70 has
         * disappeared, but never let a substituted I3 run as I2. */
        return c[1].ucNbRules==1 && !c[1].p_stSchedule && !ai->p_stCurrentSchedule &&
            c[1].p_stRules && tree==c[1].p_stRules->p_stNodeInterpret &&
            oso_col_shape(s,tree,oso_col_follow) ? 0 : -1;
    }
    run.boarding=ai->p_stCurrentComport==c;
    if (run.boarding) {
        oso_colossus_reset();
        s->head=actor;
        s->world=gp_stDynamicWorld;
        s->main=g_stEngineStructure.g_hMainActor;
        s->camera=g_stEngineStructure.h_StdCamCaracter;
        s->submap=g_stEngineStructure.lSubMapNumber;
        s->ai=ai;
        if (!oso_col_controller(s,1) || tree!=s->board) goto reject;
    } else {
        if (actor!=s->head || ai!=s->ai || tree!=s->center) goto reject;
        int status=oso_col_watch(s,1);
        if (!status) goto reject;
        if (status<0) return -1;
    }
    if (oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu) {
        if (run.boarding) oso_colossus_reset();
        return -1;
    }
    for (i=0;i<(run.boarding ? 28 : 41);i++) {
        copy[i]=tree[i];
        copy[i].uwNodeToSkip=0;
    }
    if (s->lost) {
        /* Keep the native camera test and P88/P69 pair, omit all hero commands. */
        if (s->lost!=COL_LEFT && !(oso_campaign_deaths()&(1u<<(s->seat-1)))) return -1;
        memcpy(copy+10,copy+36,5*sizeof *copy);
    } else if (!run.boarding) {
        oso_col_subject(copy+11,s->recipient);
        oso_col_subject(copy+19,s->recipient);
        oso_col_subject(copy+31,s->recipient);
    }
    run.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    run.previous=-1;
    run.copy=copy;
    oso_col_run=&run;
    oso_colossus_running=1;
    fn_p_stIntelligenceEvalTreeEngine(actor,copy,value);
    oso_colossus_running=0;
    oso_col_run=NULL;
    if (run.failed) goto reject;
    if (run.boarding) {
        if (run.previous==8 && ai->p_stCurrentComport==c) oso_colossus_reset();
        else if (run.previous==25 && oso_col_waiting(s))
            oso_ai_observe(actor,1,"COLOSSUS_BOARD_SEAT",(int)s->seat);
        else goto reject;
    } else if (run.previous==(s->lost ? 12 : 38) &&
               ai->p_stCurrentComport==c+1 && ai->p_stPrevComport==c+2) {
        if (!s->lost) oso_ai_observe(actor,1,"COLOSSUS_CENTER_SEAT",(int)s->seat);
        oso_colossus_reset();
    } else if (run.previous!=0 || !oso_col_waiting(s)) goto reject;
    return 1;
reject:
    oso_colossus_reset();
    return -1;
}
#endif
