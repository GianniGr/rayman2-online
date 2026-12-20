/* Isolated C fixture. All engine objects and the receipt sink are private
 * to this translation unit. Never open a campaign folder or write a marker.
 * cl /std:c11 /W4 /WX /TC campaign\test_razor_victory.c */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../combat/combat_policy.h"

typedef struct { unsigned eType; struct { long lValue; } uParam; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; AI_tdstComport *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned ucNbDsgVar,ulSize; unsigned type[120],offset[120]; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags;
    struct Object *h_SuperObject;
    unsigned eInitFlagWhenDeadOrTaken;
    unsigned long ulCustomBits;
} Data, *MS_tdxHandleToStandardGame;
typedef struct Object {
    Data data;
    struct Object *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstComport intel[25],rx[4];
    AI_tdstScriptAI table[2],*script[2];
    AI_tdstIntelligence ai[2];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar desc,*vars;
    char buffer[4147];
} HIE_tdstSuperObject;
typedef struct {
    char level[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to;
} OsoRule;
enum { GAM_C_Active=4, GAM_C_DesactivateAtAll=1, GAM_C_Always=16,
       E_EM_ModePlaying=1, E_EM_ModeChangeLevel=2, OSO_ENCOUNTER_IDLE=0 };
static HIE_tdstSuperObject root,body,hero,intro,movie,flash,other,*gp_stDynamicWorld;
static HIE_tdstSuperObject gate,speaker,thx,inactive,*gp_stInactiveDynamicWorld;
enum { C_AlwaysObjectType=65536,eDsgVarType_Boolean=0,eDsgVarType_0To255=2,
       eDsgVarType_Integer=5,eDsgVarType_Perso=9 };
typedef struct { long id,model; HIE_tdstSuperObject *so; OsoCombatVictim victim; } OsoCombatEntry;
static OsoCombatEntry oso_combat_entries[]={{20,19,&body,{0}}};
static HIE_tdstSuperObject *oso_combat_root=&root;
static unsigned long oso_combat_last_frame=1;
static char oso_combat_level[]="Rhop_10";
static unsigned g_ucNRule,ucIsInSchedule,g_ucIsInMacro;
static AI_tdstIntelligence *g_p_stIntelligence;
static AI_tdstNodeInterpret nodes[1000];
static Rule rules[6];
static int pause_game,lease_swap;
static struct {
    int eEngineMode;
    char szLevelName[16],szNextLevelName[16];
    struct { unsigned long ulTrameNumber,ulCurrentTimerCount; } stEngineTimer;
    void *g_hMainActor;
} g_stEngineStructure;
static int oso_visit_started,oso_stage,oso_count,guest,wiped,body_phase,reflex;
static unsigned long oso_cut,oso_cut_group,oso_outer,oso_final_group,published;
static unsigned live;
static long oso_movie_actor;
static OsoRule oso_rules[]={{"Rhop_10",20,16,19,0,17,2}};
static const char challenge[]="0123456789abcdef0123456789abcdef";
static const char *process_nonce;
static const char *environment(const char *key)
{
    if (!strcmp(key,"OSO_DIR")) return "memory";
    if (!strcmp(key,"OSO_RAZOR_NONCE")) return process_nonce;
    if (!strcmp(key,"OSO_EXPECT_MAP")) return "Rhop_10";
    return NULL;
}
static int oso_director_map_equal(const char *a,const char *b)
{
    return !strcmp(a,b) || (!strcmp(a,"end_10") && !strcmp(b,"End_10"));
}
static Data *oso_std(HIE_tdstSuperObject *so) { return so ? &so->data : NULL; }
static int oso_seat(void) { return guest; }
static int oso_director_host(void) { return !guest && g_stEngineStructure.eEngineMode==E_EM_ModePlaying; }
static int oso_life_wiped(void) { return wiped; }
static int oso_encounter_waiting(void) { return 0; }
static int oso_reconnecting(void) { return 0; }
static int oso_party_paused(void) { return pause_game; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static unsigned oso_campaign_survivors(void) { return live; }
static unsigned long oso_scene_id(void) { return published; }
static unsigned long oso_owner_id(unsigned i) { return (live&(1u<<i)) ? i+1 : 0; }
static uint64_t oso_actor_generation(int seat) { return oso_owner_id(seat-1)+lease_swap; }
static int oso_reflex(void *p,unsigned id) { return p==&hero ? id==4 : p==&body && id==(unsigned)reflex; }
static int oso_boss_identity(void *p) { return p==&body; }
static int oso_rhop_phase(void *p) { return p==&body ? body_phase : 0; }
static tdstEngineObject *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *so) { return &so->obj; }
static int oso_comport_id(AI_tdstScriptAI *table,void *value,unsigned long *id)
{
    unsigned long i;
    for (i=0;i<table->ulNbComport;i++) if (value==table->p_stComport+i) { *id=i+1; return 1; }
    return 0;
}
static const char *oso_poloc_field(AI_tdstMind *m,unsigned i,unsigned type,size_t width)
{
    AI_tdstDsgMem *mem=m->p_stDsgMem;
    AI_tdstDsgVar *v=*mem->p_p_stDsgVar;
    if (i>=v->ucNbDsgVar || v->type[i]!=type || v->offset[i]+width>v->ulSize) return NULL;
    return mem->p_cDsgMemBuffer+v->offset[i];
}
static void oso_razor_native(const char *,void *,void *,void *,int,long);
#define OSO_RAZOR_NATIVE oso_razor_native
#include "oso_razor_intermission.h"
#undef OSO_RAZOR_NATIVE
#define victim oso_combat_entries[0].victim

/* Exercise formatting, close and promotion failure without filesystem I/O. */
static char staging[512],receipt[512];
static int failure,opens;
static char *sink_open(const char *path,const char *mode)
{
    assert(!strcmp(path,"memory/razor-victory.tmp") && !strcmp(mode,"wbx"));
    ++opens;
    return failure==1 ? NULL : staging;
}
static int sink_write(char *f,const char *format,...)
{
    int n;
    va_list args;
    assert(f==staging);
    va_start(args,format);
    n=vsnprintf(f,sizeof staging,format,args);
    va_end(args);
    assert(n>0 && n<(int)sizeof staging);
    return failure==2 ? -1 : n;
}
static int sink_move(const char *from,const char *to)
{
    assert(!strcmp(from,"memory/razor-victory.tmp") && !strcmp(to,"memory/razor-victory.txt"));
    if (failure==5) return 0;
    memcpy(receipt,staging,sizeof receipt);
    staging[0]=0;
    return 1;
}
#define getenv environment
#define FILE char
#define fopen sink_open
#define fprintf sink_write
#define ferror(f) (failure==3)
#define fclose(f) (failure==4)
#define remove(path) (staging[0]=0)
#define MoveFileExA(a,b,flags) sink_move(a,b)
#define rename(a,b) (!sink_move(a,b))
#define GAM_g_bInGameMenu 0
static unsigned long owned_c2;
#define OSO_RAZOR_MOVIE() (oso_movie_actor==51 && oso_cut==published && oso_cut==owned_c2 ? oso_cut : 0)
#include "oso_razor_victory.h"
#undef OSO_RAZOR_MOVIE
#undef FILE
#undef fopen
#undef fprintf
#undef ferror
#undef fclose
#undef remove
#undef rename
#undef MoveFileExA
#undef getenv

static void cast(HIE_tdstSuperObject *o,int slot,unsigned ni,unsigned nr,unsigned flags)
{
    int j;
    memset(o,0,sizeof *o);
    o->data=(Data){oso_ri_profile[slot].id-1,oso_ri_profile[slot].family,
                   oso_ri_profile[slot].model,0,0,flags,o,slot==OSRI_CONTROLLER ? 3u : 2u};
    o->obj.h_Brain=&o->brain;
    o->brain.p_stMind=&o->mind;
    o->mind.p_stDsgMem=&o->mem;
    o->vars=&o->desc;
    o->mem.p_p_stDsgVar=&o->vars;
    o->mem.p_cDsgMemBuffer=o->buffer;
    o->desc.ucNbDsgVar=oso_ri_profile[slot].fields;
    o->desc.ulSize=oso_ri_profile[slot].bytes;
    for (j=0;j<2;j++) {
        o->script[j]=o->table+j;
        o->table[j].ulNbComport=j ? nr : ni;
        o->ai[j].p_p_stScriptAI=o->script+j;
        o->ai[j].p_stCurrentComport=o->table[j].p_stComport=j ? o->rx : o->intel;
    }
    if (ni) o->mind.p_stIntelligence=o->ai;
    if (nr) o->mind.p_stReflex=o->ai+1;
    o->hFatherDyn=&root;
}
static void put(HIE_tdstSuperObject *o,unsigned index,unsigned kind,unsigned offset,uintptr_t value)
{
    int32_t n=(int32_t)value;
    o->desc.type[index]=kind;
    o->desc.offset[index]=offset;
    if (kind==9) memcpy(o->buffer+offset,&value,sizeof value);
    else if (kind==5) memcpy(o->buffer+offset,&n,4);
    else o->buffer[offset]=(char)value;
}
static void dispatch(const char *op,HIE_tdstSuperObject *src,HIE_tdstSuperObject *dst,
                     int rx,unsigned rule,int cursor,unsigned type,long code,long arg,int before,long link)
{
    AI_tdstComport *b;
    int index=cursor-((type==3 || (type==4 && code<=6)) ? 3 : 2);
    g_p_stIntelligence=src->ai+rx;
    g_ucNRule=rule;
    b=g_p_stIntelligence->p_stCurrentComport;
    b->p_stRules=rules;
    b->ucNbRules=6;
    rules[rule-1].p_stNodeInterpret=nodes;
    nodes[index]=(AI_tdstNodeInterpret){type,{code}};
    nodes[index+1]=(AI_tdstNodeInterpret){11,{link}};
    oso_ri_event(op,src,dst,nodes+cursor,before,arg);
}
static void change(HIE_tdstSuperObject *o,unsigned rule,int cursor)
{
    dispatch("CHANGE_CALL",o,o,0,rule,cursor,4,69,69,-1,-1);
}
static void edge(HIE_tdstSuperObject *so,unsigned a,unsigned b)
{
    OsoRule e={"Rhop_10",so->data.otObjectPersonalType+1,so->data.otObjectFamilyType,
               so->data.otObjectModelType,so==&hero,a,b};
    if (so==&body) body_phase=(int)b;
    if (so==&body || so==&speaker || so==&thx) so->ai[0].p_stCurrentComport=so->intel+b-1;
    oso_razor_edge(so,&e,so==&body ? 25 : so==&flash ? 2 : so==&speaker ? 3 : 9);
}
static void reaction(HIE_tdstSuperObject *so,unsigned a,unsigned b)
{
    OsoRule e={"Rhop_10",so->data.otObjectPersonalType+1,so->data.otObjectFamilyType,
               so->data.otObjectModelType,1,a,b};
    so->ai[1].p_stCurrentComport=so->rx+b-1;
    oso_razor_edge(so,&e,so==&body ? 4 : 3);
}
static void frame(unsigned long n)
{
    g_stEngineStructure.stEngineTimer.ulTrameNumber=n;
    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount=n*50;
}
static void pair(void)
{
    unsigned long n=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_razor_pair(1000+n,0);
    frame(n+1);
}
static void pool(unsigned hp)
{
    body.data.ucHitPoints=hp;
    if (hp==18) {
        dispatch("SET",&body,&body,0,1,36,4,0,18,-1,-1);
        victim.hp=18;
        body.buffer[350]=0;
    }
    oso_razor_set(&body,&body,0,hp);
    body.data.ucHitPointsMax=24;
    if (hp==18) dispatch("MAX",&body,&body,0,1,39,4,6,24,-1,-1);
    oso_razor_set(&body,&body,1,24);
}
static void damage(unsigned n,unsigned owner)
{
    OsoCombatEvent event;
    unsigned cause=owner ? OSO_CAUSE_GENERATOR : OSO_CAUSE_UNKNOWN;
    oso_razor_sub(&body,&body,1,n,(int)owner);
    body.data.ucHitPoints=body.data.ucHitPoints>n ? body.data.ucHitPoints-n : 0;
    if (body_phase==2) {
        dispatch("SUB",&body,&body,0,1,107,4,5,2,-1,-1);
        ++body.buffer[350];
    } else dispatch("SUBGET",&body,&body,owner!=0,1,owner ? 100 : 128,3,45,n,-1,-1);
    assert(oso_combat_observe(&victim,body.data.ucHitPoints,cause,owner,&event));
    oso_razor_hit(&body,&event,cause);
}
static void init(void)
{
    cast(&body,OSRI_SHELL,25,4,110);
    cast(&gate,OSRI_GATE,0,3,110);
    cast(&speaker,OSRI_SPEAKER,3,1,8);
    cast(&thx,OSRI_CONTROLLER,9,0,8);
    body.ai[1].p_stCurrentComport=body.rx+1;
    root.hFirstElementDyn=&thx;
    thx.hNextBrotherDyn=&speaker;
    speaker.hNextBrotherDyn=&gate;
    gate.hNextBrotherDyn=&body;
    inactive.hFirstElementDyn=NULL;
    gp_stInactiveDynamicWorld=&inactive;
    gp_stDynamicWorld=&root;
    body.data.ucHitPoints=10;
    put(&body,34,2,350,0);
    put(&gate,0,0,4,1);
    put(&speaker,8,2,1025,0);
    put(&speaker,9,0,1024,0);
    put(&thx,44,9,2344,(uintptr_t)&body);
    put(&thx,5,9,104,(uintptr_t)&speaker);
    put(&thx,83,2,4128,0);
    put(&thx,96,5,2520,0);
    put(&thx,110,5,2608,0);
    intro.data=(Data){49,15,39,0,0,46};
    cast(&movie,OSRI_OUTRO,9,0,46);
    movie.desc.ucNbDsgVar=120;
    movie.desc.ulSize=4147;
    put(&movie,44,9,2344,(uintptr_t)&body);
    put(&movie,83,2,4128,0);
    put(&movie,96,5,2520,1501);
    flash.data=(Data){60,35,44,0,0,46};
    hero.data=(Data){0,0,0,12,12,6};
    other=body;
    g_stEngineStructure.g_hMainActor=&hero;
    memcpy(g_stEngineStructure.szLevelName,"Rhop_10",8);
    g_stEngineStructure.szNextLevelName[0]=0;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    frame(1);
    process_nonce=challenge;
    oso_visit_started=1;
    guest=wiped=oso_count=oso_stage=body_phase=reflex=pause_game=lease_swap=0;
    published=oso_cut=oso_cut_group=oso_outer=oso_final_group=0;
    oso_movie_actor=0;
    live=3;
    victim=(OsoCombatVictim){0};
    failure=opens=0;
    staging[0]=receipt[0]=0;
    oso_razor_reset();
}

enum Fault {
    GOOD,NO_NONCE,GUEST,LOCK,OTHER_MAP,NO_MOVIE,NO_HERO,NO_RESET,NO_DAMAGE,
    UNOWNED,STALE_LIFE,CHANGED_HP,REPLACED,REWIND,WIPE,NO_TERMINAL,NO_ACTIVATION,
    SUBSTITUTE,NO_PLAYBACK,REUSED_TOKEN,NO_SCENE,NO_WAIT,EARLY,WRONG_CALLER,
    WRONG_LITERAL,NO_AUTOSAVE,DUPLICATE,SKIP,NO_PAIR,FOREIGN_WORLD,RESET,DEAD,
    CHANGED_NONCE,FORCE,WRONG_TARGET,WRONG_TICK,GROUP,NO_OFF,BAD_OFF,BAD_SITE,OFF_HP,
    OFF_TRACKER,OFF_CLONE,OFF_ROOT,OFF_INIT,OFF_LEASE,OFF_PAUSE,OFF_LINK,OFF_TABLE,
    OFF_DSG,OFF_DUP,OFF_COLD,BAD_PLAN,BAD_FINISH,NO_CLEAN,NO_ON,NO_KILL,BAD_SCALE,
    NO_R3,BAD_MAILBOX,NO_WAIT30,BAD_WAIT10,READY_TRACKER,
    UNOWNED_C2,REPLACED_C2,EARLY_RELEASE_C2,OUTRO_REUSES_C2,
    NO_OUTRO_OFF,OUTRO_SIGNAL,OUTRO_LINK,OUTRO_SITE,OUTRO_GAP,OUTRO_SKIP,OUTRO_SWAP,
    REPEAT_SITE,REPEAT_TARGET,REPEAT_FLAGS,REPEAT_DUP,REPEAT_LATE,REPEAT_GAP,
    REPEAT_NO_HOOK,REPEAT_NO_ACTION,LAST_FAULT,RETAIL_OUTRO
};

static void toggle(HIE_tdstSuperObject *src,HIE_tdstSuperObject *dst,int on,
                   int cursor,long link,int forged)
{
    int before=(int)dst->data.ucMiscFlags;
    dst->data.ucMiscFlags^=6;
    oso_ri_event(on ? "FORCED_ON" : "FORCED_OFF",NULL,dst,NULL,before,0);
    dispatch(on ? "ACTIVATE" : "DEACTIVATE",src,dst,src!=&thx,src==&thx && dst==&body ? 3 : 1,
             cursor,4,forged ? 84 : on ? 84 : 85,on,before,link);
}
static void activate_movie(int fault,int repeat)
{
    HIE_tdstSuperObject *target=&movie;
    int before=repeat && fault!=REPEAT_FLAGS ? 14 : 8;
    if (repeat && fault==REPEAT_TARGET) { other=movie; target=&other; }
    target->data.ucMiscFlags=14;
    if (!repeat || fault!=REPEAT_NO_HOOK)
        dispatch("ACTIVATE",&body,target,0,1,repeat && fault==REPEAT_SITE ? 23 : 21,
                 4,84,1,before,-1);
    if (!repeat || fault!=REPEAT_NO_ACTION) oso_razor_activate(&body,target);
}
static void intermission(int fault)
{
    int i;
    reaction(&body,3,2);
    change(&body,1,123);
    edge(&body,2,24);
    gate.buffer[4]=0;
    dispatch("WAIT",&body,&body,0,1,19,5,0,100,-1,-1);
    toggle(&gate,&thx,1,5,-1,0);
    toggle(&gate,&gate,0,7,-1,0);
    change(&thx,4,25); edge(&thx,1,6); pair();
    toggle(&thx,&speaker,1,54,5,0);
    change(&thx,1,159); edge(&thx,6,4);
    oso_movie_actor=51;
    oso_cut=published=9;
    owned_c2=fault==UNOWNED_C2 ? 0 : 9;
    pair();
    put(&thx,96,5,2520,fault==BAD_OFF ? 1502 : 1501);
    if (fault!=NO_OFF) toggle(&thx,&body,0,891,44,fault==BAD_SITE);
    edge(&speaker,1,2);
    put(&thx,96,5,2520,0);
    pair();
    gate.hNextBrotherDyn=NULL;
    inactive.hFirstElementDyn=&body;
    body.hFatherDyn=&inactive;
    oso_ri_event("CLEAR",NULL,&body,NULL,104,0);
    if (fault==OFF_HP) --body.data.ucHitPoints;
    if (fault==OFF_TRACKER) ++victim.life;
    if (fault==OFF_CLONE) body.brain.p_stMind=&other.mind;
    if (fault==OFF_ROOT) gp_stInactiveDynamicWorld=&other;
    if (fault==OFF_INIT) oso_ri_event("INIT",NULL,&body,NULL,-1,2);
    if (fault==OFF_LEASE) lease_swap=1;
    if (fault==OFF_PAUSE) pause_game=1;
    if (fault==OFF_LINK) put(&thx,44,9,2344,(uintptr_t)&other);
    if (fault==OFF_TABLE) body.table[0].p_stComport=other.intel;
    if (fault==OFF_DSG) body.mem.p_cDsgMemBuffer=other.buffer;
    if (fault==OFF_DUP) gate.hNextBrotherDyn=&other;
    if (fault==OFF_COLD) oso_razor_reset();
    if (fault==REPLACED_C2) owned_c2=oso_cut=published=10;
    if (fault==EARLY_RELEASE_C2) owned_c2=oso_cut=published=oso_movie_actor=0;
    pair();
    if (fault==OFF_HP) ++body.data.ucHitPoints;
    if (fault==OFF_TRACKER) --victim.life;
    if (fault==OFF_PAUSE) pause_game=0;
    if (fault==OFF_LEASE) lease_swap=0;
    if (fault==OFF_ROOT) gp_stInactiveDynamicWorld=&inactive;
    for (i=0;i<22;i++) {
        if (i==1 || i==4 || i==7 || i==11 || i==18 || i==19) {
            put(&thx,96,5,2520,120);
            speaker.data.ucHitPointsMax=120;
            dispatch("MAX",&thx,&speaker,0,3,396,4,6,120,-1,fault==BAD_MAILBOX ? 44 : 5);
            edge(&speaker,2,3);
            edge(&speaker,3,2);
            speaker.data.ucHitPointsMax=0;
        }
        if (i<11) ++speaker.buffer[1025];
        put(&thx,96,5,2520,110);
        put(&thx,110,5,2608,2);
        pair();
        if (i==19) pair();
        if (!(i==10 && fault==BAD_PLAN)) ++thx.buffer[4128];
        pair();
        put(&thx,96,5,2520,0);
        put(&thx,110,5,2608,0);
        pair();
    }
    put(&thx,96,5,2520,fault==BAD_FINISH ? 110 : 104);
    put(&thx,110,5,2608,1);
    change(&thx,3,940); edge(&thx,4,2);
    speaker.buffer[1025]=0;
    edge(&speaker,2,1);
    if (fault!=NO_CLEAN) toggle(&speaker,&speaker,0,47,-1,0);
    edge(&speaker,1,2);
    pair();
    if (fault!=NO_WAIT30) dispatch("WAIT",&thx,&thx,0,1,46,5,0,30,-1,-1);
    pair();
    dispatch("WAIT",&thx,&thx,0,1,50,5,0,fault==BAD_WAIT10 ? 11 : 10,-1,-1);
    pair();
    inactive.hFirstElementDyn=NULL;
    gate.hNextBrotherDyn=&body;
    body.hFatherDyn=&root;
    if (fault!=NO_ON) toggle(&thx,&body,1,6,44,0);
    dispatch("KILL_CALL",&thx,&thx,0,6,22,4,139,139,-1,-1);
    thx.data.ucMiscFlags=11;
    if (fault!=NO_KILL) oso_ri_event("KILLED",NULL,&thx,NULL,14,3);
    owned_c2=oso_cut=published=oso_movie_actor=0;
    pair();
    change(&body,1,21);
}

static unsigned long run(int fault,int contact,unsigned cap)
{
    OsoCombatEvent ignored;
    unsigned i;
    unsigned long n;
    init();
    if (fault==NO_NONCE) process_nonce=NULL;
    if (fault==GUEST) guest=1;
    if (fault==LOCK) oso_count=1;
    if (fault==OTHER_MAP) memcpy(g_stEngineStructure.szLevelName,"End_10",7);
    oso_razor_begin();
    edge(&body,1,20); edge(&intro,1,6); reaction(&gate,1,2); pair();
    edge(&intro,6,4);
    oso_movie_actor=50;
    oso_cut=published=fault==NO_MOVIE ? 0 : 7;
    pair();
    edge(&intro,4,2);
    if (fault!=NO_HERO) edge(&hero,14,4);
    oso_movie_actor=0;
    oso_cut=published=0;
    pair();
    pool(24); edge(&body,20,17); pair();
    body.data.ucHitPointsMax=body.data.ucHitPoints=cap;
    assert(!oso_combat_observe(&victim,cap,OSO_CAUSE_UNKNOWN,0,&ignored));
    edge(&body,17,2); pair();
    for (i=0;i<3;i++) {
        if (fault==STALE_LIFE && i==1) ++victim.life;
        if (fault==UNOWNED && i==0) live=1;
        if (fault!=NO_DAMAGE) damage(2,2);
        if (i==2 && fault!=NO_R3) reaction(&body,2,3);
        if (fault==REWIND && i==1) frame(5);
        if (fault==CHANGED_HP && i==1) --body.data.ucHitPoints;
        if (fault==REPLACED && i==1) root.hFirstElementDyn=&other;
        pair();
    }
    intermission(fault);
    edge(&body,24,6);
    if (fault!=NO_RESET) pool(18);
    pair();
    body.data.ucHitPointsMax=cap;
    victim.hp=body.data.ucHitPoints=cap*3/4+(fault==BAD_SCALE);
    edge(&body,6,8); reaction(&body,2,1); pair();
    assert(!receipt[0] && !opens && !oso_razor.terminal);
    if (fault==GOOD) assert(!oso_razor.invalid && oso_razor.c2.state==RV_READY);
    for (;;) {
        if (fault==READY_TRACKER) ++victim.life;
        edge(&body,8,9); pair();
        if (fault==READY_TRACKER) --victim.life;
        if (fault==WIPE) wiped=1;
        damage(2,0);
        if (!victim.hp) {
            if (fault!=NO_TERMINAL) edge(&body,9,12);
            break;
        }
        edge(&body,9,15); reflex=4; body.ai[1].p_stCurrentComport=body.rx+3; pair();
        if (contact && victim.hp<=2) {
            while (victim.hp) {
                damage(1,1);
                if (victim.hp) pair();
            }
            edge(&body,15,12);
            break;
        }
        edge(&body,15,10); reflex=2; pair();
        edge(&body,10,8); pair();
    }
    pair();
    if (fault!=NO_ACTIVATION) activate_movie(fault,0);
    if (fault>=REPEAT_SITE) {
        edge(&movie,1,6); pair();
        if (fault==REPEAT_GAP) pair();
        activate_movie(fault,1);
        if (fault==REPEAT_DUP) activate_movie(fault,1);
        edge(&movie,6,4);
        oso_movie_actor=55; published=oso_cut=8;
        pair();
        activate_movie(fault,1);
    } else {
    pair();
    if (fault==SUBSTITUTE) movie.data.otObjectPersonalType=49;
    edge(&movie,1,6); pair();
    if (fault!=NO_PLAYBACK) edge(&movie,6,4);
    oso_movie_actor=55;
    oso_cut=fault==REUSED_TOKEN ? 7 : fault==OUTRO_REUSES_C2 ? 9 : 8;
    published=fault==NO_SCENE ? 0 : oso_cut;
    }
    if (fault!=NO_OUTRO_OFF) {
        int before=(int)body.data.ucMiscFlags;
        movie.ai[0].p_stCurrentComport=movie.intel+3;
        if (fault==OUTRO_SIGNAL) put(&movie,96,5,2520,1502);
        if (fault==OUTRO_LINK) put(&movie,44,9,2344,(uintptr_t)&other);
        body.data.ucMiscFlags^=6;
        oso_ri_event("FORCED_OFF",NULL,&body,NULL,before,0);
        dispatch("DEACTIVATE",&movie,&body,0,3,fault==OUTRO_SITE ? 903 : 891,4,85,0,before,44);
    }
    pair();
    if (fault==REPEAT_LATE) activate_movie(fault,1);
    if (fault==OUTRO_SKIP) edge(&movie,4,8);
    if (fault==OUTRO_GAP) published=oso_cut=0;
    edge(&flash,1,2); pair();
    if (fault==OUTRO_GAP) published=oso_cut=8;
    if (fault!=NO_WAIT) oso_razor_wait(&flash,500);
    for (i=0;i<(fault==EARLY ? 1u : 10u);i++) pair();
    n=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    memcpy(g_stEngineStructure.szNextLevelName,"end_10",7);
    oso_razor_request(fault==WRONG_CALLER ? &movie : &flash,fault!=NO_AUTOSAVE,
                      fault==WRONG_LITERAL ? "staff_10" : "end_10");
    if (fault==DUPLICATE) oso_razor_request(&flash,1,"end_10");
    if (fault!=NO_PAIR) oso_razor_pair(1000+n,fault==SKIP);
    if (fault==OUTRO_SWAP) published=oso_cut=9;
    if (fault==FOREIGN_WORLD) gp_stDynamicWorld=&other;
    if (fault==RESET) oso_razor_reset();
    if (fault==DEAD) live=0;
    if (fault==CHANGED_NONCE) process_nonce="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    assert(!opens);
    return 1000+n;
}

int main(void)
{
    unsigned long tick;
    int i;
    for (i=NO_NONCE;i<LAST_FAULT;i++) {
        tick=run(i,0,24);
        assert(!oso_razor_exit(tick+(i==WRONG_TICK),i==WRONG_TARGET ? "Menu" : "end_10",
                              i==FORCE,i==GROUP,0));
        assert(!oso_razor_exit(tick,"end_10",0,0,0) && !opens && !receipt[0]);
    }
    for (i=1;i<=5;i++) {
        tick=run(GOOD,0,24);
        failure=i;
        assert(!oso_razor_exit(tick,"end_10",0,0,0) && opens==1 && !receipt[0] && !staging[0]);
        failure=0;
        assert(!oso_razor_exit(tick,"end_10",0,0,0));
    }
    tick=run(GOOD,0,24);
    assert(oso_razor_exit(tick,"End_10",0,0,0));
    assert(!strcmp(receipt,"OSRV1 0123456789abcdef0123456789abcdef Rhop_10 End_10 "
                           "1001 1134 4 8 84 24 1 9 0 9 2 119 120 121 122 8 123 124 134\n"));
    assert(!oso_razor_exit(tick,"end_10",0,0,0) && opens==1);
    tick=run(GOOD,1,36);
    assert(oso_razor_exit(tick,"end_10",0,0,0));
    assert(strstr(receipt," 36 1 13 1 15 1 "));
    tick=run(GOOD,0,60);
    assert(oso_razor_exit(tick,"end_10",0,0,0));
    assert(strstr(receipt," 60 1 23 0 9 1 "));
    tick=run(RETAIL_OUTRO,0,60);
    assert(oso_razor_exit(tick,"end_10",0,0,0));
    assert(oso_razor.control==oso_razor.activate && oso_razor.play==oso_razor.activate+1 &&
           oso_razor.outro_off==oso_razor.activate+2 && oso_razor.outro_seen==oso_razor.outro_off);
    puts("Rhop_10 receipt fixture passed (in-memory observations only)");
    return 0;
}
