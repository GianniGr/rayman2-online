/* Standalone host/PC interpreter fixture. No driver files, process or game. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       OSO_ENCOUNTER_DEFEATED=5 };
typedef struct { const char *level; long actor,family,model,reflex,from,to; } OsoRule;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBufferInit,*p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    union { long lValue; struct Object *p_stEngObjValue; char *szString; void *pComport; } uParam;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct Object { Brain *h_Brain; } tdstEngineObject;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucSaveHitPoints,ucMiscFlags;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    void *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
};
#define HIE_fn_hGetSuperObjectObject(p) (&(p)->obj)
static Std *oso_std(HIE_tdstSuperObject *p) { return p ? &p->st : NULL; }
static HIE_tdstSuperObject root,inactive,global,camera,heroes[4],shell,ctrl,proxy,other;
static HIE_tdstSuperObject *gp_stDynamicWorld=&root,*gp_stInactiveDynamicWorld=&inactive;
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    void *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    unsigned ucPreviousLevel,ucExitIdToQuitPrevLevel,xDemoMode;
} g_stEngineStructure;
#define engine g_stEngineStructure
#define frame_no engine.stEngineTimer.ulTrameNumber
static struct {
    unsigned pilot,crash,boarding,vacant,profile;
    unsigned long owner[4],generation[4];
    uint64_t session,revision,lease[4];
    HIE_tdstSuperObject *hero;
} oso_ride;
static struct { int active; } oso_world_preview;
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned oso_stage,oso_visit_started=1,g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned seat,live,dead,word,guest,rodeo,mounted,pad,registered,paused,session_lost;
static const char *expected,*names[64];
static unsigned long connection,owner;
static uint64_t lease;
static const char *env(const char *k) { return strcmp(k,"OSO_CAMPAIGN") ? expected : "1"; }
#define getenv env
static int oso_director_map_equal(const char *a,const char *b)
{ return !strcmp(a,b) || (!strcmp(a,"Raycap") && !strcmp(b,"raycap")); }
static int oso_director_host(void) { return !guest; }
static int oso_seat(void) { return guest; }
static int oso_life_wiped(void) { return !live; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return session_lost; }
static int oso_scene_active(void) { return 0; }
static int oso_control_sequence(void) { return 0; }
static unsigned oso_campaign_survivors(void)
{ return live & ~dead & (heroes[seat-1].st.ucHitPoints ? 15u : ~(1u<<(seat-1))); }
static void *oso_player_actor(unsigned s) { assert(s && s<=4); return heroes+s-1; }
static unsigned long oso_owner_id(unsigned i) { return i==seat-1 ? owner : 0; }
static unsigned long oso_direct_connection(unsigned s) { return s==seat ? connection : 0; }
static uint64_t oso_actor_generation(unsigned s) { return s==seat ? lease : 0; }
static int oso_world_required(void) { return 1; }
static HIE_tdstSuperObject *oso_credit_world(void) { return &global; }
static int oso_world_cell_value(unsigned index,unsigned *value)
{ assert(index==31); *value=word; return registered; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id>=0 && id<64 ? names[id] : NULL; }
static void *oso_shell_vehicle(void) { return &shell; }
static unsigned oso_shell_behavior(void *actor,unsigned profile,int riding)
{ assert(actor==&shell && profile==rodeo && riding); return mounted; }
static unsigned oso_shell_exit_mounted(void **v)
{
    *v=&shell;
    return mounted && pad && (shell.st.ucMiscFlags&GAM_C_Active) ? oso_ride.pilot : 0;
}

#include "oso_mounted_finish.h"

/* This fixture exercises the underlying transport in isolation. The linked
 * rodeo_movie_fixture uses the real director callbacks instead. */
static int oso_rodeo_control(const OsoFinish *s)
{ return s->map==62 && !oso_scene_active() && !oso_control_sequence(); }
static int mock_approval;
static int oso_rodeo_approved(void) { return mock_approval; }

typedef struct {
    Tree rules[6][8];
    AI_tdstComport c[6];
    AI_tdstScriptAI script,*table;
    AI_tdstIntelligence ai;
    AI_tdstMind mind;
    Brain brain;
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*desc;
    AI_tdstDsgVarInfo fields[50];
    char initial[1549],buf[1549];
} Records;
static Records thx,prop;
static AI_tdstNodeInterpret n[MF_COUNT][594];
static uint32_t wp[4];
static char astro[]="astro_10",raycap[]="raycap";
static AI_tdstMind world_mind;
static Brain world_brain={&world_mind};

static void actor(HIE_tdstSuperObject *so,long uid,long family,long model,const char *name)
{
    *so=(HIE_tdstSuperObject){0};
    so->st=(Std){uid-1,family,model,7,10,3,GAM_C_Active,so};
    so->hGlobalMatrix=so;
    so->hFatherDyn=&root;
    so->hNextBrotherDyn=root.hFirstElementDyn;
    root.hFirstElementDyn=so;
    names[uid-1]=name;
}

static void records(Records *r,HIE_tdstSuperObject *so,unsigned count,unsigned vars,unsigned size,
                    const unsigned (*fields)[3],unsigned len)
{
    memset(r,0,sizeof *r);
    for (unsigned i=0;i<len;i++)
        r->fields[fields[i][0]]=(AI_tdstDsgVarInfo){fields[i][1],fields[i][2],0};
    r->vars=(AI_tdstDsgVar){r->fields,size,vars};
    r->desc=&r->vars;
    r->mem=(AI_tdstDsgMem){&r->desc,r->initial,r->buf};
    r->script=(AI_tdstScriptAI){r->c,count};
    r->table=&r->script;
    r->ai=(AI_tdstIntelligence){&r->table,r->c,r->c+1};
    r->mind=(AI_tdstMind){&r->ai,&r->mem};
    r->brain.p_stMind=&r->mind;
    so->obj.h_Brain=&r->brain;
}

static void edge(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={engine.szLevelName,rodeo ? 62 : 19,rodeo ? 22 : 13,rodeo ? 29 : 16,0,from,to};
    g_ucNRule=rule;
    g_p_stIntelligence=&thx.ai;
    thx.ai.p_stPrevComport=thx.c+from-1;
    thx.ai.p_stCurrentComport=thx.c+to-1;
    oso_finish_edge(&ctrl,&r);
}

static void put(char *at,uint32_t v) { memcpy(at,&v,4); }
static void link_at(char *at,void *v) { memcpy(at,&v,sizeof v); }

static void setup(unsigned r,unsigned driver)
{
    oso_finish_reset();
    rodeo=r;
    seat=driver;
    live=(1u<<(driver-1))|2u;
    mounted=pad=registered=1;
    dead=guest=paused=session_lost=oso_world_preview.active=g_ucIsInMacro=ucIsInSchedule=0;
    memset(&engine,0,sizeof engine);
    expected=engine.szLevelName=r ? "Rodeo_60" : "Astro_00";
    frame_no=50;
    word=0x80000001u;
    root.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    actor(&camera,2,1,1,"StdCamer");
    actor(&global,3,2,2,"global");
    global.obj.h_Brain=&world_brain;
    actor(&shell,r ? 15 : 14,11,r ? 14 : 13,r ? "OLP_Obus_1" : "MIC_ObusViolent");
    actor(&ctrl,r ? 62 : 19,r ? 22 : 13,r ? 29 : 16,r ? "THX_cine" : "MIC_FinDeLaMap");
    actor(heroes,1,0,0,"Rayman");
    for (unsigned i=0;i<4;i++)
        heroes[i].st=(Std){i ? 65535L+i : 0,0,0,4+i,12,2,i ? GAM_C_Always : 0,heroes+i};
    if (driver!=1) heroes[0].st.ucHitPoints=0;
    engine.g_hMainActor=&shell;
    memset(&oso_ride,0,sizeof oso_ride);
    oso_ride.profile=r;
    oso_ride.hero=heroes;
    oso_ride.pilot=seat;
    oso_ride.session=33;
    oso_ride.revision=7;
    owner=oso_ride.owner[driver-1]=100+driver;
    connection=oso_ride.generation[driver-1]=200+driver;
    lease=oso_ride.lease[driver-1]=UINT64_C(0x100000005)+driver;
    if (r) {
        actor(&proxy,61,21,28,"ObusR60_Cine");
        proxy.st.ucMiscFlags=0;
        records(&prop,&proxy,2,9,36,mf_proxy,1);
        records(&thx,&ctrl,6,50,1549,mf_rodeo,12);
        memcpy(wp,(uint32_t[]){0x43acc97e,0x412f8e5f,0x424c2ef2,0x40a00000},16);
        link_at(thx.buf+MF_D3,wp);
        put(thx.buf+MF_D4,0x40a00000);
        link_at(thx.buf+MF_D6,&shell);
        link_at(thx.buf+MF_D7,&proxy);
        memcpy(thx.buf+368,(uint32_t[]){14,30,20124,20125},16);
        memcpy(thx.buf+508,(uint32_t[]){14,5,20123},12);
        put(thx.buf+536,1132);
        put(thx.buf+540,20574);
        thx.buf[1544]=65;
        thx.buf[1543]=1;
    } else {
        records(&thx,&ctrl,3,6,MF_P+11,mf_astro,6);
        link_at(thx.buf,&shell);
        put(thx.buf+MF_P,0x41a00000);
        thx.buf[MF_P+10]=(char)240;
        thx.buf[MF_P+9]=(char)185;
        thx.buf[MF_P+8]=1;
    }
    memcpy(thx.initial,thx.buf,sizeof thx.buf);
    /* Populate only the typed slices, with relocated fixture pointers. */
    memset(n,0,sizeof n);
    for (unsigned i=0;i<MF_COUNT;i++) {
        const OsoFinishSite *site=oso_finish_sites+i;
        Records *a=site->uid==61 ? &prop : &thx;
        unsigned b=site->behavior-1;
        if ((site->uid==19)==!!r) continue;
        a->c[b]=(AI_tdstComport){a->rules[b],site->rules};
        a->rules[b][site->rule-1].p_stNodeInterpret=n[i];
        for (unsigned j=0;j<7;j++) {
            const OsoFinishSpan *span=site->spans+j;
            for (unsigned k=0;k<span->count;k++) {
                const OsoFinishNode *v=span->nodes+k;
                AI_tdstNodeInterpret *x=n[i]+span->index+k;
                x->eType=v->type;
                x->ucDepth=v->depth;
                if (v->type==23) x->uParam.p_stEngObjValue=
                    v->arg==1 ? &heroes->obj : v->arg==2 ? &camera.obj :
                    v->arg==3 ? &global.obj : &shell.obj;
                else if (v->type==20) x->uParam.szString=r ? raycap : astro;
                else if (v->type==28) x->uParam.pComport=a->c+v->arg-1;
                else x->uParam.lValue=v->arg;
            }
        }
    }
    edge(1,3,r ? 5 : 1);
    g_ucNRule=1;
}

static int range(float d)
{
    int ok=oso_finish_distance(&ctrl,rodeo ? &shell : &ctrl,rodeo ? (void *)wp : &shell,
                               rodeo ? n[MF_WP]+6 : n[MF_RANGE]+4,d,rodeo);
    if (!rodeo) memcpy(thx.buf+MF_P+4,&d,4);
    return ok && oso_finish.phase==MF_NEAR;
}
static int ground(int g) { return oso_finish_ground(&ctrl,&shell,n[MF_WP]+12,g); }
static void movie(void)
{
    assert(range(4.99f) && ground(1));
    proxy.st.ucMiscFlags=GAM_C_Active;
    oso_finish_action(&ctrl,n[MF_WP]+29,&proxy.obj,1);
    shell.st.ucMiscFlags=0;
    oso_finish_action(&ctrl,n[MF_WP]+63,&shell.obj,0);
    pad=0;
    edge(3,4,1);
    assert(oso_finish.phase==MF_MOVIE);
    frame_no+=1000;
    oso_finish_tick();
    assert(oso_finish.phase==MF_MOVIE);
}
static void send99(void)
{
    g_ucNRule=3;
    thx.buf[1536]=1;
    oso_finish_event(&ctrl,n[MF_SEND]+24,99);
    put(thx.buf+604,99);
    proxy.st.ucHitPointsMax=99;
    oso_finish_max(&ctrl,n[MF_SEND]+365,&proxy.obj,99,0);
}
static void receive99(void)
{
    g_p_stIntelligence=&prop.ai;
    g_ucNRule=1;
    oso_finish_max(&proxy,n[MF_RECEIVE]+4,&proxy.obj,99,1);
    put(prop.buf,99);
    proxy.st.ucHitPointsMax=0;
    oso_finish_max(&proxy,n[MF_RECEIVE]+12,&proxy.obj,0,0);
    oso_finish_action(&proxy,n[MF_RECEIVE]+91,&shell.obj,0);
}
static void cleanup104(void)
{
    oso_finish_event(&ctrl,n[MF_SEND]+24,104);
    put(thx.buf+604,104);
    shell.st.ucMiscFlags=GAM_C_DesactivateAtAll;
    oso_finish_killed(&ctrl,n[MF_SEND]+118,&shell.obj);
    link_at(thx.buf+MF_D6,heroes);
    heroes[0].st.ucMiscFlags=GAM_C_Active;
    oso_finish_action(&ctrl,n[MF_SEND]+128,&heroes->obj,1);
    edge(4,2,3);
}
static void skip(void)
{
    mock_approval=1;
    edge(4,6,2);
    mock_approval=0;
    oso_finish_event(&ctrl,n[MF_TEXT]+21,109);
    put(thx.buf+604,109);
}
static int pair(int via_skip)
{
    unsigned p=rodeo ? 65 : 185;
    if (!oso_finish_pair(rodeo && !via_skip ? &proxy : &ctrl,
        !rodeo ? n[MF_SAVE]+7 : via_skip ? n[MF_TEXT]+256 : n[MF_RECEIVE]+99,p,1)) return 0;
    engine.ucPreviousLevel=p;
    engine.ucExitIdToQuitPrevLevel=1;
    return 1;
}
static int save(int via_skip)
{
    AI_tdstNodeInterpret *base=!rodeo ? n[MF_SAVE] : via_skip ? n[MF_TEXT]+249 : n[MF_RECEIVE]+99;
    HIE_tdstSuperObject *a=rodeo && !via_skip ? &proxy : &ctrl,*pilot=heroes+seat-1;
    void *obj=oso_finish_ref(a,base+1,&heroes->obj);
    void *source=oso_finish_ref(a,base+3,&heroes->obj);
    unsigned hp=pilot->st.ucHitPoints;
    if (!oso_finish_hp(a,base+4,obj,hp,0)) return 0;
    assert(obj==&pilot->obj && source==obj);
    pilot->st.ucSaveHitPoints=hp;
    return oso_finish_hp(a,base+4,obj,hp,1);
}
static int unlock(void)
{ return oso_finish_unlock(&ctrl,n[MF_UNLOCK]+11,&world_mind,42,1003,1); }
static void arrived(void)
{
    assert(range(19.99f));
    edge(3,2,1);
    assert(save(0) && pair(0));
    g_ucNRule=7;
}
static void wrote(void)
{
    assert(unlock()==1);
    word|=0x800;
    oso_finish_written(1);
}
static int request(int via_skip)
{
    if (!rodeo) return oso_finish_map(&ctrl,n[MF_UNLOCK]+13,1,astro,-1,astro);
    return via_skip ? oso_finish_map(&ctrl,n[MF_TEXT]+258,1,NULL,20574,"Raycap") :
                      oso_finish_map(&proxy,n[MF_RECEIVE]+105,1,raycap,-1,raycap);
}

int main(void)
{
    for (unsigned i=1;i<=4;i++) {
        setup(0,i);
        if (i==2) word|=0x800;
        arrived(); wrote();
        assert(request(0) && !request(0) && word==0x80000801u);
        setup(1,i); movie(); send99(); frame_no++; receive99();
        assert(pair(0) && save(0) && request(0) && !request(0));
        if (i!=1) assert(heroes[0].st.ucSaveHitPoints==2);
        setup(1,i); movie(); send99(); cleanup104(); frame_no++; oso_finish_tick(); receive99();
        assert(pair(0) && save(0) && request(0));
        setup(1,i); movie(); skip();
        assert(save(1) && pair(1) && request(1) && !request(1));
    }
    setup(0,4); assert(!range(20) && !range(NAN) && !range(-1));
    setup(1,4); assert(!range(5) && range(3) && !ground(0) && !ground(1));
    setup(1,4); assert(range(3)); frame_no++; assert(!ground(1));
    setup(1,4); assert(range(3)); assert(!oso_finish_ground(&ctrl,heroes,n[MF_WP]+12,1));
    setup(1,4); assert(!oso_finish_distance(&ctrl,&shell,wp+1,n[MF_WP]+6,1,1));
    setup(0,4); assert(!oso_finish_distance(&ctrl,&ctrl,heroes,n[MF_RANGE]+4,1,0));
    setup(1,4); assert(range(3) && ground(1)); edge(3,4,1); send99(); receive99(); assert(!pair(0));
    setup(1,4); movie(); proxy.st.ucHitPointsMax=99; receive99(); assert(!pair(0));
    setup(1,4); movie(); proxy.st.ucMiscFlags=0; oso_finish_tick();
    proxy.st.ucMiscFlags=GAM_C_Active; send99(); receive99();
    assert(pair(0) && save(0) && request(0));
    setup(1,4); movie(); proxy.st.ucMiscFlags=0; send99(); receive99(); assert(!pair(0));
    setup(1,4); movie(); send99(); frame_no+=2; receive99(); assert(!pair(0));
    setup(1,4); movie(); send99(); shell.st.ucMiscFlags=GAM_C_DesactivateAtAll;
    link_at(thx.buf+MF_D6,heroes); edge(4,2,3); receive99(); assert(!pair(0));
    setup(1,4); movie(); send99(); cleanup104(); engine.g_hMainActor=heroes;
    receive99(); assert(!pair(0));
    setup(1,4); movie(); send99(); receive99(); assert(!save(0));
    setup(1,4); movie(); g_ucNRule=3; oso_finish_event(&ctrl,n[MF_SEND]+24,109); assert(!save(1));
    setup(1,4); movie(); edge(4,6,2); put(thx.buf+604,109); assert(!save(1));
    setup(1,4); movie(); skip(); assert(save(1) && pair(1));
    assert(!oso_finish_map(&ctrl,n[MF_TEXT]+258,1,NULL,20573,"Raycap") && !request(1));
    setup(1,4); movie(); skip(); assert(save(1) && pair(1));
    assert(!oso_finish_map(&ctrl,n[MF_TEXT]+258,1,raycap,-1,raycap));
    setup(1,4); movie(); send99(); receive99(); assert(pair(0) && save(0));
    assert(!oso_finish_map(&ctrl,n[MF_RECEIVE]+105,1,raycap,-1,raycap));
    setup(1,4); movie(); live=2; oso_finish_tick(); live=10; send99(); receive99(); assert(!pair(0));
    setup(1,4); movie(); oso_ride.pilot=2; oso_finish_tick(); oso_ride.pilot=4; skip(); assert(!save(1));
    setup(1,4); movie(); connection++; send99(); receive99(); assert(!pair(0));
    setup(1,4); movie(); send99(); receive99(); assert(pair(0) && save(0));
    put(prop.buf,1); assert(!request(0));
#define BAD(r,change) do { setup(r,4); change; assert(!range(3)); } while (0)
    BAD(0,pad=0);
    BAD(0,oso_ride.pilot=0);
    BAD(0,shell.st.ucHitPoints=0);
    BAD(1,shell.st.ucHitPoints=11);
    BAD(0,heroes[3].st.ucHitPoints=0);
    BAD(1,dead=8);
    BAD(1,oso_ride.vacant=8);
    BAD(0,expected="Astro_10");
    BAD(0,expected=NULL);
    BAD(0,names[13]="fhf_ObusKiVole");
    BAD(0,other=shell; root.hFirstElementDyn=&other; other.hNextBrotherDyn=heroes);
    BAD(0,link_at(thx.buf,heroes));
    BAD(0,thx.initial[MF_P+10]=(char)145);
    BAD(0,n[MF_RANGE][15].uParam.pComport=thx.c);
    BAD(0,n[MF_UNLOCK][9].uParam.lValue=1005);
    BAD(1,link_at(thx.initial+MF_D6,heroes));
    BAD(1,link_at(thx.buf+MF_D7,&shell));
    BAD(1,wp[2]++);
    BAD(1,put(thx.buf+MF_D4,0x41200000));
    BAD(1,thx.fields[3].eDsgVarTypeId=9);
    BAD(1,put(thx.buf+516,20125));
    BAD(1,n[MF_WP][11].uParam.lValue=28);
    BAD(1,n[MF_SEND][363].uParam.lValue=8);
    BAD(1,n[MF_RECEIVE][87].uParam.lValue=96);
    BAD(1,n[MF_RECEIVE][100].uParam.p_stEngObjValue=&shell.obj);
    BAD(1,n[MF_TEXT][256].ucDepth--);
    BAD(1,oso_ride.boarding=1);
    BAD(1,engine.g_hNextMainActor=heroes);
    BAD(1,engine.g_hMainActor=heroes);
#undef BAD
#define DENY(change) do { setup(0,4); arrived(); change; assert(unlock()==-1 && !request(0)); } while (0)
    DENY(lease+=UINT64_C(0x100000000));
    DENY(oso_ride.revision++);
    DENY(owner++);
    DENY(connection++);
    DENY(pad=0);
    DENY(g_ucNRule=2);
    DENY(g_ucIsInMacro=1);
    DENY(frame_no++);
    DENY(oso_world_preview.active=1);
    DENY(registered=0);
    DENY(session_lost=1);
    DENY(paused=1);
    DENY(engine.ucPreviousLevel=65);
    DENY(heroes[3].st.ucSaveHitPoints--);
    DENY(put(thx.buf+MF_P+4,0));
    DENY(oso_ride.crash=1);
    DENY(oso_ride.pilot=2);
    DENY(g_p_stIntelligence=&prop.ai);
#undef DENY
    setup(0,4); arrived(); assert(unlock()==1); oso_finish_written(0); assert(!request(0));
    setup(0,4); arrived(); assert(unlock()==1); oso_finish_written(1); assert(!request(0));
    setup(0,4); arrived(); word|=0x800; assert(!request(0));
    setup(0,4); arrived(); assert(oso_finish_unlock(&ctrl,n[MF_UNLOCK]+11,&thx.mind,42,1003,1)==-1);
    setup(0,4); arrived(); wrote(); word^=2; assert(!request(0));
    setup(0,4); arrived(); wrote(); assert(!oso_finish_map(&ctrl,n[MF_UNLOCK]+13,0,astro,-1,astro));
    setup(0,4); arrived(); wrote(); assert(!oso_finish_map(&ctrl,n[MF_UNLOCK]+12,1,astro,-1,astro));
    setup(0,4); arrived(); wrote(); connection++; assert(!request(0));
    setup(0,4); arrived(); wrote(); assert(!oso_finish_map(&ctrl,n[MF_UNLOCK]+13,1,"astro_10",-1,astro));
    setup(0,4); assert(!request(0));
    setup(0,4); assert(!oso_finish_map(&other,NULL,1,astro,-1,astro));
    assert(oso_finish_map(&other,NULL,1,"menu",-1,"menu"));
    assert(!oso_finish_unlock(&shell,NULL,NULL,42,999,1));
    engine.szLevelName="Astro_10";
    assert(oso_finish_map(&ctrl,NULL,1,"mapmonde",-1,"mapmonde"));
    assert(!oso_finish_unlock(&ctrl,NULL,NULL,42,1004,1));
    setup(1,4); guest=1; assert(request(0));
    setup(1,4); movie(); oso_finish_reset(); assert(!request(0));
    puts("P93 standalone mounted finish fixture passed");
    return 0;
}
