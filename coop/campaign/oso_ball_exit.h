/* GameEng.c, after the director. PC Ball #16 only. The MIC controller is
 * not an STH teleport; reuse just the direct exit's contact and node helpers.
 * The interpreter owns d5, the comparison, camera, HP, entry, bit and request. */
#ifndef OSO_BALL_EXIT_H
#define OSO_BALL_EXIT_H

static const OsoDirectProfile oso_ball_profile={
    "Ball","MIC_FinDeMap","ile_10",16,10,15,6,12,225,5
};
/* Negative operands are relocated Ray, camera, World, selector and string,
 * respectively. See ball_profiles.py for the independent retail checks. */
static const OsoDirectNode oso_ball_init[]={
    {4,1,174},{12,2,14},{12,2,1},{4,1,174},{12,2,16},{12,2,1},
    {4,1,312},{12,2,0},{12,2,1},{4,1,312},{12,2,1},{12,2,1},
    {4,1,312},{12,2,2},{12,2,1},{4,1,312},{12,2,3},{12,2,1},
    {4,1,88},{12,2,1},{4,1,69},{28,2,3},{8,0,0}
};
static const OsoDirectNode oso_ball_range[]={
    {2,1,11},{11,2,5},{3,2,3},{11,3,0},
    {0,1,0},{1,2,6},{11,3,5},{11,3,1},{0,1,8},
    {2,2,24},{23,3,-2},{4,3,174},{12,4,17},{12,4,1},
    {4,2,69},{28,3,2},{0,1,9},
    {0,2,0},{1,3,75},{12,4,22},{0,2,8},
    {2,3,24},{11,4,0},{4,4,11},{12,5,1},
    {2,3,24},{11,4,0},{4,4,12},{3,5,32},{2,6,2},{2,7,1},
    {11,8,5},{11,8,1},{12,7,16},{12,6,0},{12,6,255},{8,0,0}
};
static const OsoDirectNode oso_ball_save[]={
    {4,1,1},{23,2,-1},{3,2,43},{23,3,-1},{4,1,343},{11,2,3},{11,2,4}
};
static const OsoDirectNode oso_ball_select[]={
    {0,1,0},{1,2,4},{11,3,2},{12,3,-4},{0,1,8},
    {4,2,351},{2,3,12},{23,4,-3},{11,4,42},{12,3,1001},{12,3,1},
    {4,2,86},{20,3,-5},{8,0,0}
};
static const unsigned oso_ball_selectors[]={30,145,12,125,225,235,240,185};

enum { BALL_CELL=1000/32, BALL_MASK=1u<<(1000%32) };
typedef struct {
    OsoDirectPin who;
    AI_tdstNodeInterpret *rules[8];
    HIE_tdstSuperObject *camera;
    char *vars,*initial;
    unsigned rule,read;
    int at,targeted,sampled,saving,entry,failed,consumed;
    float distance;
} OsoBall;
static OsoBall oso_ball;
int oso_ball_running;

void oso_ball_reset(void)
{
    oso_ball_running=0;
    memset(&oso_ball,0,sizeof oso_ball);
}

static int oso_ball_scope(void)
{
    const char *campaign,*dir;
    if (!oso_director_map_equal(g_stEngineStructure.szLevelName,"Ball") || oso_seat()) return 0;
    campaign=getenv("OSO_CAMPAIGN");
    dir=getenv("OSO_DIR");
    return campaign && !strcmp(campaign,"1") && dir && *dir;
}

static int oso_ball_actor(void *actor)
{
    MS_tdxHandleToStandardGame st=actor ? oso_std(actor) : NULL;
    return st && (st->otObjectPersonalType==15 || actor==oso_ball.who.controller);
}

static int oso_ball_fields(OsoBall *b,AI_tdstDsgMem *mem,int bind)
{
    const unsigned p=sizeof b->who.primary;
    const unsigned offsets[]={0,p,p+10,p+9,p+8,p+4};
    static const unsigned types[]={9,7,2,2,2,7};
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    if (!mem || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=6 || model->ulSize!=p+11 || !(v=model->p_stDsgVarInfo) ||
        !mem->p_cDsgMemBuffer || !mem->p_cDsgMemBufferInit ||
        mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit) return 0;
    for (i=0;i<6;i++) if (v[i].eSaveType || v[i].eDsgVarTypeId!=types[i] ||
        v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    if (bind) { b->vars=mem->p_cDsgMemBuffer; b->initial=mem->p_cDsgMemBufferInit; }
    if (b->vars!=mem->p_cDsgMemBuffer || b->initial!=mem->p_cDsgMemBufferInit) return 0;
    for (i=0;i<2;i++) {
        const unsigned char *buf=(const unsigned char *)(i ? b->vars : b->initial);
        float radius;
        memcpy(&radius,buf+p,4);
        if (memcmp(buf,&b->who.primary,p) || radius!=6 || buf[p+8]!=1 ||
            buf[p+9]!=12 || buf[p+10]!=225) return 0;
    }
    return 1;
}

static int oso_ball_script(OsoBall *b,int bind)
{
    OsoDirectPin *s=&b->who;
    HIE_tdstSuperObject *so,*fixed[3]={s->primary,g_stEngineStructure.h_StdCamCaracter,NULL};
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *init,*range,*n;
    const char *name;
    unsigned i,found=0;
    if (!s->root || s->root!=gp_stDynamicWorld || !s->primary ||
        s->primary!=g_stEngineStructure.g_hMainActor || !s->controller ||
        !s->ai || s->ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule) return 0;
    for (so=s->root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        st=oso_std(so);
        if (!st) continue;
        if (st->otObjectPersonalType==1 && so!=fixed[1]) return 0;
        if (st->otObjectPersonalType==2) {
            if (fixed[st->otObjectPersonalType]) return 0;
            fixed[st->otObjectPersonalType]=so;
        }
        if (st->otObjectPersonalType!=15) continue;
        if (found || so!=s->controller || so->hFatherDyn!=s->root || !so->hGlobalMatrix ||
            st->h_SuperObject!=so || st->otObjectFamilyType!=10 || st->otObjectModelType!=15 ||
            !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            (st->ulCustomBits&GAM_C_CustBitNoAI) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(15)) || strcmp(name,s->profile->name)) return 0;
        found=1;
    }
    if (!found || fixed[2]!=oso_credit_world()) return 0;
    for (i=0;i<3;i++) {
        so=fixed[i];
        if (!so || !(st=oso_std(so)) || st->h_SuperObject!=so ||
            st->otObjectPersonalType!=(long)i || st->otObjectFamilyType!=(long)i ||
            st->otObjectModelType!=(long)i || (st->ucMiscFlags&GAM_C_Always) ||
            !(obj=HIE_fn_hGetSuperObjectObject(so))) return 0;
        if (bind) s->fixed[i]=obj;
        if (s->fixed[i]!=obj) return 0;
    }
    if (bind) b->camera=fixed[1];
    if (b->camera!=fixed[1] || !(obj=HIE_fn_hGetSuperObjectObject(s->controller)) ||
        !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || mind->p_stIntelligence!=s->ai ||
        !oso_ball_fields(b,mind->p_stDsgMem,bind) || !s->ai->p_p_stScriptAI ||
        !(script=*s->ai->p_p_stScriptAI) || script->ulNbComport!=3 ||
        !(c=script->p_stComport) || c[0].ucNbRules!=1 || c[1].ucNbRules!=8 ||
        c[2].ucNbRules!=1 || !c[0].p_stRules || !c[1].p_stRules || !c[2].p_stRules ||
        !(init=c[0].p_stRules[0].p_stNodeInterpret) ||
        !(range=c[2].p_stRules[0].p_stNodeInterpret)) return 0;
    if (bind) { s->table=c; s->entry=range; }
#define BALL_MATCH(at,spec) oso_direct_nodes(s,at,spec,sizeof(spec)/sizeof *(spec))
    if (s->table!=c || s->entry!=range || !BALL_MATCH(init,oso_ball_init) ||
        !BALL_MATCH(range,oso_ball_range)) return 0;
    for (i=0;i<8;i++) {
        if (!(n=c[1].p_stRules[i].p_stNodeInterpret)) return 0;
        if (bind) b->rules[i]=n;
        if (n!=b->rules[i]) return 0;
        if (!i) {
            if (!BALL_MATCH(n,oso_ball_save)) return 0;
            n+=7;
        }
        if (!oso_direct_nodes(s,n,oso_ball_select,3) || n[3].eType!=12 ||
            n[3].ucDepth!=3 || n[3].uParam.lValue!=(long)oso_ball_selectors[i] ||
            !oso_direct_nodes(s,n+4,oso_ball_select+4,1)) return 0;
        if (i==4 && !BALL_MATCH(n,oso_ball_select)) return 0;
    }
#undef BALL_MATCH
    return 1;
}

static int oso_ball_ready(OsoBall *b)
{
    const char *expected=getenv("OSO_EXPECT_MAP");
    return !b->failed && !b->consumed && oso_ball_scope() && oso_director_host() &&
        expected && oso_director_map_equal(expected,"Ball") && oso_visit_started &&
        !g_stEngineStructure.g_hNextMainActor && !g_stEngineStructure.xDemoMode &&
        oso_stage!=OSO_ENCOUNTER_DEFEATED && !oso_life_wiped() && !oso_reconnecting() &&
        !oso_party_paused() && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu &&
        !oso_scene_active() && !oso_control_sequence() && oso_world_required() &&
        !oso_world_preview.active && b->who.frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        g_ucNRule==b->rule && oso_ball_script(b,0);
}

static int oso_ball_current(OsoBall *b,int connected)
{
    OsoDirectPin *s=&b->who;
    float d;
    if (!oso_ball_ready(b) || s->ai->p_stCurrentComport!=s->table+(s->stage-1) ||
        s->ai->p_stPrevComport!=s->table+(s->stage==3 ? 0 : 2) ||
        !s->seat || !b->sampled || !oso_direct_contact(s,s->seat,NULL) ||
        (connected && s->connection!=oso_direct_connection(s->seat))) return 0;
    memcpy(&d,b->vars+sizeof s->primary+4,4);
    return d==b->distance && d>=0 && d<6 &&
        (!s->saved || s->standard->ucSaveHitPoints==s->hp);
}

/* After the real d0 read, before native XYZ subtraction. On a miss preserve
 * the original range/fade path. A retained in-range template without an
 * eligible occupant cannot pass the comparison guard below. */
void *oso_ball_target(void *actor,void *origin,void *target,void *next)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    unsigned seat;
    if (actor!=s->controller || origin!=actor || target!=s->primary || s->stage!=3 ||
        b->at!=0 || b->targeted || next!=s->entry+4 || !oso_ball_ready(b)) goto fail;
    b->targeted=1;
    for (seat=1;seat<=4;seat++) {
        int contact=oso_direct_contact(s,seat,&b->distance);
        if (contact<0) goto fail;
        if (contact) return s->hero;
    }
    if (s->primary->hGlobalMatrix) return target;
fail:
    b->failed=1;
    return NULL;
}

void oso_ball_sample(void *actor,void *origin,void *target,void *next,float distance)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    if (actor!=s->controller || actor!=origin || b->at!=0 || !b->targeted || b->sampled ||
        next!=s->entry+4 || !(distance>=0 && distance<MTH_C_InfinitPlus) ||
        (s->seat ? target!=s->hero || distance!=b->distance : target!=s->primary || distance<6))
        b->failed=1;
    else { b->sampled=1; b->distance=distance; }
}

static int oso_ball_pair(void)
{
    return g_stEngineStructure.ucPreviousLevel==12 && g_stEngineStructure.ucExitIdToQuitPrevLevel==1;
}

/* Called at top-level command dispatch, not at every parameter. */
int oso_ball_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    AI_tdstNodeInterpret *tree;
    int prev=b->at,at;
    if (actor!=s->controller || b->failed || b->consumed || b->rule!=g_ucNRule) goto fail;
    tree=s->stage==3 ? s->entry : b->rules[b->rule-1];
    for (at=0;at<=(s->stage==3 ? 35 : b->rule==1 ? 20 : 13) && tree+at!=node;at++) {}
    b->at=at;
    if (!at && prev==-1) return 1; /* rule() checked this exact root */
    if (s->stage==3) {
        if (!s->seat) {
            float d;
            memcpy(&d,b->vars+sizeof s->primary+4,4);
            if (b->sampled && d==b->distance && d>=6 &&
                ((at==4 && prev==0) || (at==17 && prev==4) ||
                 (at==21 && prev==17) || (at==25 && prev==21))) return 1;
        } else if (oso_ball_current(b,at==9)) {
            if ((at==4 && prev==0) || (at==9 && prev==4) ||
                (at==14 && prev==9 && (oso_std(b->camera)->ulCustomBits&(1ul<<16)))) return 1;
        }
    } else if (oso_ball_current(b,0) && s->saved) {
        if (b->rule==1 && ((at==4 && prev==0) || (at==7 && prev==4 && b->entry && oso_ball_pair())))
            return 1;
        if (b->rule==5 && b->entry && oso_ball_pair() &&
            ((at==5 && prev==0) || (at==11 && prev==5 && s->written))) return 1;
    }
fail:
    b->failed=1;
    return 0;
}

/* I2r1 saves exactly the entrant's own native GetHitPoints result. */
void *oso_ball_ref(void *actor,void *node,void *value)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    if (s->stage!=2 || b->rule!=1 || b->at!=0) return value;
    if (actor!=s->controller || s->refs>=2 || node!=b->rules[0]+(s->refs ? 3 : 1) ||
        value!=s->fixed[0] || !oso_ball_current(b,0)) {
        b->failed=1;
        return value;
    }
    s->refs++;
    return s->recipient;
}

void oso_ball_read(void *actor,void *next,void *object,long hp)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    if (actor!=s->controller || s->stage!=2 || b->rule!=1 || b->at || b->read ||
        next!=b->rules[0]+4 || s->refs!=2 || object!=s->recipient || !oso_ball_current(b,0) ||
        hp!=(long)s->standard->ucHitPoints) b->failed=1;
    else b->read=(unsigned)hp;
}

int oso_ball_hp(void *actor,void *next,void *object,long hp)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    if (!oso_ball_running) return !oso_ball_scope() || !oso_ball_actor(actor);
    if (actor==s->controller && s->stage==2 && b->rule==1 && !b->at && b->read &&
        !b->saving && !s->saved && next==b->rules[0]+4 && object==s->recipient &&
        hp==(long)b->read && oso_ball_current(b,1) && hp==(long)s->standard->ucHitPoints) {
        b->saving=1;
        return 1;
    }
    b->failed=1;
    return 0;
}

void oso_ball_saved(void *actor,void *next,void *object,unsigned hp)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    if (actor!=s->controller || !b->saving || s->saved || next!=b->rules[0]+4 ||
        object!=s->recipient || !oso_ball_current(b,0) || hp!=b->read ||
        hp!=s->standard->ucHitPoints || hp!=s->standard->ucSaveHitPoints) b->failed=1;
    else { b->saving=0; s->saved=1; s->hp=hp; }
}

void oso_ball_entry(void *actor,void *next)
{
    OsoBall *b=&oso_ball;
    if (actor!=b->who.controller || b->who.stage!=2 || b->rule!=1 || b->at!=4 ||
        next!=b->rules[0]+7 || b->entry || !b->who.saved || !oso_ball_pair() ||
        !oso_ball_current(b,0)) b->failed=1;
    else b->entry=1;
}

static int oso_ball_dispatch(OsoBall *b,void *actor)
{
    return oso_ball_running && actor==b->who.controller && b->who.stage==2 &&
        b->rule==5 && b->who.saved && b->entry && oso_ball_pair() && oso_ball_current(b,1);
}

int oso_ball_unlock(void *actor,void *next,void *target,unsigned array,unsigned long index,int state)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    if (!oso_ball_running) return oso_ball_scope() && (oso_ball_actor(actor) ||
        (array==42 && index==1000)) ? -1 : 0;
    if (oso_ball_dispatch(b,actor) && b->at==5 && next==b->rules[4]+11 &&
        target && s->fixed[2]->h_Brain && target==s->fixed[2]->h_Brain->p_stMind &&
        array==42 && index==1000 && state==1 && !s->writing && !s->written &&
        oso_world_cell_value(BALL_CELL,&s->word)) {
        s->writing=1;
        return 1;
    }
    b->failed=1;
    return -1;
}

static int oso_ball_word(OsoBall *b)
{
    unsigned word;
    return oso_world_cell_value(BALL_CELL,&word) && word==(b->who.word|BALL_MASK);
}

void oso_ball_written(int success)
{
    OsoBall *b=&oso_ball;
    if (!b->who.writing || !success || !oso_ball_word(b)) b->failed=1;
    else b->who.written=1;
    b->who.writing=0;
}

int oso_ball_allow(void *actor,void *next,int autosave,const char *literal)
{
    OsoBall *b=&oso_ball;
    int ok;
    if (!oso_ball_running) return !oso_ball_scope() || (!oso_ball_actor(actor) &&
        (!literal || !oso_director_map_equal(literal,"ile_10")));
    if (b->consumed) return 0;
    ok=oso_ball_dispatch(b,actor) && b->at==11 && next==b->rules[4]+13 && autosave==1 &&
        literal==b->rules[4][12].uParam.szString && b->who.written && oso_ball_word(b);
    b->consumed=1;
    oso_ai_observe(actor,g_ucNRule,"BALL_EXIT_SEAT",ok ? (int)b->who.seat : 0);
    return ok;
}

/* Observe the real I1 -> I3 and I3 -> I2 changes around the original
 * evaluator. No inherited resume, cross-tick transfer or reordered rules. */
int oso_ball_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                  AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int fresh)
{
    OsoBall *b=&oso_ball;
    OsoDirectPin *s=&b->who;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    if (!oso_ball_scope() || !oso_ball_actor(actor)) return 0;
    if (oso_ball_running) { b->failed=1; return -1; }
    if (!ai || !ai->p_p_stScriptAI || !(script=*ai->p_p_stScriptAI) ||
        script->ulNbComport!=3 || !(c=script->p_stComport) || ai!=g_p_stIntelligence ||
        !fresh || !tree || !g_ucNRule || g_ucIsInMacro || ucIsInSchedule) goto reject;
    if (ai->p_stCurrentComport==c) {
        oso_ball_reset();
        s->profile=&oso_ball_profile;
        s->root=gp_stDynamicWorld; s->controller=actor; s->ai=ai;
        s->primary=g_stEngineStructure.g_hMainActor;
        if (g_ucNRule!=1 || !oso_ball_script(b,1) || tree!=c->p_stRules[0].p_stNodeInterpret)
            goto reject;
        fn_p_stIntelligenceEvalTreeEngine(actor,tree,value);
        if (ai->p_stPrevComport==c && ai->p_stCurrentComport==c+2) s->stage=3;
        else oso_ball_reset();
        return 1;
    }
    if (s->controller!=actor || s->ai!=ai || s->table!=c) goto reject;
    if (ai->p_stCurrentComport==c+2) {
        if (s->stage!=3 || ai->p_stPrevComport!=c || g_ucNRule!=1 || tree!=s->entry) goto reject;
        b->rule=1; b->sampled=b->targeted=0;
        s->seat=0; s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        if (!oso_ball_ready(b)) return -1; /* native I3 may poll again */
    } else if (s->stage!=2 || b->rule>5 || g_ucNRule!=b->rule ||
               tree!=b->rules[b->rule-1] || !oso_ball_current(b,0)) goto reject;
    b->at=-1;
    oso_ball_running=1;
    fn_p_stIntelligenceEvalTreeEngine(actor,tree,value);
    oso_ball_running=0;
    /* No camera command was reached: a vacant template, lost connection
     * read or transient pause can be reconsidered on the next fresh I3.
     * Never resume a partially executed I2 or reuse a previous sample. */
    if (s->stage==3 && b->failed && b->at<=9 && ai->p_stCurrentComport==c+2) {
        b->failed=0;
        s->seat=0;
        return -1;
    }
    if (b->failed) goto reject;
    if (s->stage==3) {
        if (!s->seat && ai->p_stCurrentComport==c+2) return 1;
        if (b->at!=14) goto reject;
        s->stage=2;
        if (!oso_ball_current(b,1)) goto reject;
        oso_ai_observe(actor,1,"BALL_OWNER_SEAT",(int)s->seat);
    } else if (b->rule==5) {
        if (!b->consumed) goto reject;
        oso_ball_reset();
    } else {
        if (b->at!=(b->rule==1 ? 7 : 0) || !s->saved || !b->entry ||
            !oso_ball_pair() || !oso_ball_current(b,0)) goto reject;
        b->rule++;
    }
    return 1;
reject:
    oso_ball_reset();
    return -1;
}
#endif
