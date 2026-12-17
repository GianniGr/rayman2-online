/* Isolated C11 fixture. No engine, filesystem, victory code or receipt sink. */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../combat/combat_policy.h"

typedef struct { int op; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    void *p_stCurrentComport;
} AI_tdstIntelligence;
typedef struct {
    unsigned ucNbDsgVar,ulSize;
    struct { unsigned type,offset; } field[120];
} AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct Object HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,eInitFlagWhenDeadOrTaken,ucHitPoints,ucHitPointsMax;
    unsigned long ulCustomBits;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { Brain *h_Brain; Standard *st; } tdstEngineObject;
struct Object {
    struct Object *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    tdstEngineObject *obj;
};
typedef struct {
    long id,model;
    HIE_tdstSuperObject *so;
    OsoCombatVictim victim;
} OsoCombatEntry;
typedef struct { long actor; int reflex; unsigned long from,to; } OsoRule;
enum { GAM_C_Always=16,C_AlwaysObjectType=65536,eDsgVarType_Boolean=0,
       eDsgVarType_0To255=2,eDsgVarType_Integer=5,eDsgVarType_Perso=9 };
static HIE_tdstSuperObject active,inactive,*gp_stDynamicWorld=&active,
    *gp_stInactiveDynamicWorld=&inactive,*oso_combat_root=&active;
static OsoCombatEntry oso_combat_entries[2];
static unsigned long oso_combat_last_frame=1;
static char oso_combat_level[]="Rhop_10";
static long oso_movie_actor;
static int oso_visit_started=1,guest,ucIsInSchedule,g_ucIsInMacro;
static unsigned g_ucNRule;
static AI_tdstIntelligence *g_p_stIntelligence;
static struct {
    char szLevelName[16];
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure={"Rhop_10",{1}};
static int oso_seat(void) { return guest; }
static int oso_director_host(void) { return !guest; }
static unsigned long oso_scene_id(void) { return 0; }
static HIE_tdstSuperObject *poison;
static Standard *oso_std(HIE_tdstSuperObject *so)
{
    assert(!poison || so!=poison);
    return so && so->obj ? so->obj->st : NULL;
}
static tdstEngineObject *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *so)
{
    assert(so && so!=poison);
    return so->obj;
}
static int oso_comport_id(AI_tdstScriptAI *table,void *value,unsigned long *id)
{
    unsigned long i;
    AI_tdstComport *base=table->p_stComport;
    for (i=0;i<table->ulNbComport;++i)
        if (value==base+i) { *id=i+1; return 1; }
    return 0;
}
static const char *oso_poloc_field(AI_tdstMind *m,unsigned i,unsigned type,size_t width)
{
    AI_tdstDsgMem *mem=m->p_stDsgMem;
    AI_tdstDsgVar *vars=*mem->p_p_stDsgVar;
    if (i>=vars->ucNbDsgVar || vars->field[i].type!=type ||
        vars->field[i].offset+width>vars->ulSize) return NULL;
    return mem->p_cDsgMemBuffer+vars->field[i].offset;
}

static char output[32768];
static size_t used;
static int enabled,opens,closed,fail;
static const char *env(const char *key)
{
    assert(!strcmp(key,"OSO_RAZOR_INTERMISSION_LOG"));
    return enabled ? "memory" : NULL;
}
static char *sink(const char *path,const char *mode)
{
    assert(!strcmp(path,"memory") && !strcmp(mode,"wbx"));
    ++opens;
    used=0;
    output[0]=0;
    return output;
}
static int record(char *f,const char *fmt,...)
{
    va_list ap;
    int n;
    assert(f==output && opens==closed+1);
    va_start(ap,fmt);
    n=vsnprintf(f+used,sizeof output-used,fmt,ap);
    va_end(ap);
    assert(n>0 && (size_t)n<sizeof output-used);
    used+=(size_t)n;
    return n;
}
#define FILE char
#define getenv env
#define fopen sink
#define fprintf record
#define fflush(f) (fail)
#define ferror(f) 0
#define fclose(f) (++closed)
#include "oso_razor_intermission.h"
#undef FILE
#undef getenv
#undef fopen
#undef fprintf
#undef fflush
#undef ferror
#undef fclose

typedef struct {
    HIE_tdstSuperObject so;
    Standard st;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstComport intel[25],reflex[4];
    AI_tdstScriptAI ti,tr,*pi,*pr;
    AI_tdstIntelligence ai,rx;
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*desc;
    char buf[4147];
} Actor;
static Actor shell,reader,thx,gate,other;
static AI_tdstNodeInterpret disable[1094],enable[7];
static Rule play[3],end[3];

static void actor(Actor *a,long id,long family,long model,unsigned ni,unsigned nr,
                  unsigned fields,unsigned bytes)
{
    memset(a,0,sizeof *a);
    a->so.obj=&a->obj;
    a->obj.st=&a->st;
    a->obj.h_Brain=&a->brain;
    a->st.h_SuperObject=&a->so;
    a->st.otObjectPersonalType=id-1;
    a->st.otObjectFamilyType=family;
    a->st.otObjectModelType=model;
    a->st.ucMiscFlags=110;
    a->st.eInitFlagWhenDeadOrTaken=2;
    a->brain.p_stMind=&a->mind;
    a->ti.p_stComport=a->intel;
    a->tr.p_stComport=a->reflex;
    a->ti.ulNbComport=ni;
    a->tr.ulNbComport=nr;
    a->pi=&a->ti;
    a->pr=&a->tr;
    a->ai.p_p_stScriptAI=&a->pi;
    a->rx.p_p_stScriptAI=&a->pr;
    a->ai.p_stCurrentComport=a->intel;
    a->rx.p_stCurrentComport=a->reflex;
    if (ni) a->mind.p_stIntelligence=&a->ai;
    if (nr) a->mind.p_stReflex=&a->rx;
    a->mind.p_stDsgMem=&a->mem;
    a->desc=&a->vars;
    a->mem.p_p_stDsgVar=&a->desc;
    a->mem.p_cDsgMemBuffer=a->buf;
    a->vars.ucNbDsgVar=fields;
    a->vars.ulSize=bytes;
}
static void put(Actor *a,unsigned i,unsigned type,unsigned off,uintptr_t v)
{
    int32_t n=(int32_t)v;
    a->vars.field[i].type=type;
    a->vars.field[i].offset=off;
    if (type==9) memcpy(a->buf+off,&v,sizeof v);
    else if (type==5) memcpy(a->buf+off,&n,sizeof n);
    else a->buf[off]=(char)v;
}
static void init(void)
{
    actor(&shell,20,16,19,25,4,71,359);
    actor(&other,20,16,19,25,4,71,359);
    actor(&thx,51,15,39,9,0,120,4147);
    actor(&reader,49,15,38,3,1,15,1026);
    actor(&gate,18,15,17,0,3,2,5);
    active.hFirstElementDyn=&thx.so;
    thx.so.hNextBrotherDyn=&reader.so;
    reader.so.hNextBrotherDyn=&gate.so;
    gate.so.hNextBrotherDyn=&shell.so;
    gate.so.hFatherDyn=reader.so.hFatherDyn=thx.so.hFatherDyn=shell.so.hFatherDyn=&active;
    inactive.hFirstElementDyn=NULL;
    thx.ai.p_stCurrentComport=thx.intel+3;
    thx.intel[3].p_stRules=play;
    thx.intel[1].p_stRules=end;
    thx.intel[3].ucNbRules=thx.intel[1].ucNbRules=3;
    play[2].p_stNodeInterpret=disable;
    end[2].p_stNodeInterpret=enable;
    g_p_stIntelligence=&thx.ai;
    g_ucNRule=3;
    put(&thx,44,9,2344,(uintptr_t)&shell.so);
    put(&thx,5,9,104,(uintptr_t)&reader.so);
    put(&thx,83,2,4128,0);
    put(&thx,96,5,2520,1501);
    put(&thx,110,5,2608,0);
    put(&reader,8,2,1025,2);
    put(&reader,9,0,1024,0);
    put(&reader,6,5,688,120);
    put(&gate,0,0,4,0);
    put(&shell,34,2,350,3);
    shell.ai.p_stCurrentComport=shell.intel+23;
    shell.rx.p_stCurrentComport=shell.reflex+2;
    shell.st.ucHitPoints=54;
    shell.st.ucHitPointsMax=60;
    oso_combat_entries[0]=(OsoCombatEntry){20,19,&shell.so,{1,54}};
    g_stEngineStructure.stEngineTimer.ulTrameNumber=1;
    poison=NULL;
}
static const char *pair(unsigned long t)
{
    size_t off=used;
    assert(t==g_stEngineStructure.stEngineTimer.ulTrameNumber);
    oso_ri_pair(t+100,0);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return output+off;
}
static void cinema(void)
{
    OsoRule edge={20,0,19,24};
    const char *rows;
    Standard prior;
    init();
    oso_ri_begin();
    oso_ri_edge(&shell.so,&edge,25);
    assert(strstr(output,"OSRI1 1 1 EDGE 20 0 19 24 25 1\n"));
    assert(strstr(pair(1),"OSRI1 2 1 FRAME 101 0 0 0 1\n"));
    shell.st.ucMiscFlags=104;
    prior=shell.st;
    oso_ri_event("DEACTIVATE",&thx.so,&shell.so,disable+891,110,0);
    assert(strstr(output,"OSRI1 7 2 EVENT DEACTIVATE 51 20 3 110 104 54 60 1 1 4 0 891 1501 0\n"));
    rows=pair(2);
    assert(strstr(rows,"BODY 20 1 1 1 0 1 16 19 104 0 2 54 60 24 25 3 4 1 54\n"));
    assert(strstr(rows,"BODY 49 1 1 1 0 1 15 38 "));
    assert(strstr(rows,"BODY 51 1 1 1 0 1 15 39 "));
    assert(strstr(rows,"C2 0 3 2 0 120 0 1501 0 1 1\n"));
    gate.so.hNextBrotherDyn=NULL;
    inactive.hFirstElementDyn=&shell.so;
    shell.so.hFatherDyn=&inactive;
    rows=pair(3);
    assert(strstr(rows,"BODY 20 1 2 1 0 1 16 19 104 0 2 54 60 24 25 3 4 1 54\n"));
    assert(!memcmp(&prior,&shell.st,sizeof prior));
    /* A real HP mutation in the gap must be visible even when the last
       COMBAT sample still says 54. No synthesized LOSS or attribution. */
    shell.st.ucHitPoints=52;
    rows=pair(4);
    assert(strstr(rows," 52 60 24 25 3 4 1 54\n"));
    assert(oso_combat_entries[0].victim.hp==54);
    shell.st.ucHitPoints=54;
    inactive.hFirstElementDyn=NULL;
    gate.so.hNextBrotherDyn=&shell.so;
    shell.so.hFatherDyn=&active;
    shell.st.ucMiscFlags=110;
    thx.ai.p_stCurrentComport=thx.intel+1;
    put(&thx,96,5,2520,104);
    oso_ri_event("ACTIVATE",&thx.so,&shell.so,enable+6,104,1);
    assert(strstr(output,"EVENT ACTIVATE 51 20 3 104 110 54 60 1 1 2 0 6 104 1\n"));
    assert(strstr(pair(5),"BODY 20 1 1 1 0 1 16 19 110 0 2 54 60 24 25 3 4 1 54\n"));
    assert(!strstr(output," LOSS ") && !strstr(output," KILLED "));
    oso_ri_reset();
}
static void ambiguity(void)
{
    const char *rows;
    init();
    oso_ri_begin();
    gate.so.hNextBrotherDyn=NULL;
    poison=&shell.so;
    rows=pair(1);
    assert(strstr(rows,"BODY 20 0 0 0 0 0 -1 -1 -1 0 -1 -1 -1 0 0 0 0 0 -1\n"));
    assert(strstr(rows,"C2 0 -1 2 0 120 0 1501 0 1 -1\n"));
    other.so.hFatherDyn=&active;
    gate.so.hNextBrotherDyn=&other.so;
    assert(strstr(pair(2),"BODY 20 1 1 1 0 0 16 19 "));
    poison=NULL;
    inactive.hFirstElementDyn=&shell.so;
    shell.so.hFatherDyn=&inactive;
    assert(strstr(pair(3),"BODY 20 2 0 0 0 0 -1 -1 -1 "));
    gate.so.hNextBrotherDyn=NULL;
    inactive.hFirstElementDyn=NULL;
    gate.so.hFirstElementDyn=&shell.so;
    shell.so.hFatherDyn=&gate.so;
    thx.vars.field[44].type=5;
    reader.vars.field[9].offset=1023;
    shell.ai.p_stCurrentComport=other.intel+23;
    rows=pair(4);
    assert(strstr(rows,"BODY 20 1 1 2 18 1 16 19 110 0 2 54 60 0 25 3 4 1 54\n"));
    assert(strstr(rows,"C2 0 3 2 -1 120 0 1501 0 1 -1\n"));
    shell.st.ucMiscFlags|=GAM_C_Always;
    assert(strstr(pair(5),"BODY 20 1 1 2 18 0 "));
    shell.st.ucMiscFlags=110;
    shell.obj.h_Brain=&other.brain;
    assert(strstr(pair(6),"BODY 20 1 1 2 18 0 "));
    shell.obj.h_Brain=&shell.brain;
    shell.so.hFatherDyn=&active;
    assert(strstr(pair(7),"FRAME 107 0 0 0 0\n"));
    shell.so.hFatherDyn=&gate.so;
    shell.so.hNextBrotherDyn=&shell.so;
    assert(strstr(pair(8),"FRAME 108 0 0 0 0\n"));
    oso_ri_reset();
}
static void demise(void)
{
    OsoCombatEvent hit={1,2,0,2,1,0};
    init();
    oso_ri_begin();
    shell.st.ucMiscFlags=107; /* positive HP, DesactivateAtAll + Activable */
    oso_ri_event("KILLED",NULL,&shell.so,NULL,110,2);
    assert(strstr(output,"EVENT KILLED 0 20 0 110 107 54 60 0 1 0 0 -1 -1 2\n"));
    assert(!strstr(output,"LOSS") && !strstr(output,"RETIRED"));
    oso_ri_reset();
    init();
    oso_ri_begin();
    shell.st.ucHitPoints=0;
    shell.ai.p_stCurrentComport=shell.intel+8;
    oso_ri_loss(&shell.so,&hit,OSO_CAUSE_UNKNOWN);
    assert(strstr(output,"LOSS 1 2 0 2 1 0 0 1\n"));
    assert(!strstr(output,"KILLED"));
    oso_ri_reset();
}
int main(void)
{
    init();
    oso_ri_begin();
    enabled=guest=1;
    oso_ri_begin();
    guest=0;
    strcpy(g_stEngineStructure.szLevelName,"End_10");
    oso_ri_begin();
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
    assert(!opens);
    cinema();
    ambiguity();
    demise();
    init();
    oso_ri_begin();
    gp_stInactiveDynamicWorld=&active;
    poison=&shell.so;
    oso_ri_pair(101,0);
    assert(!used && !oso_ri.out);
    gp_stInactiveDynamicWorld=&inactive;
    init();
    oso_ri_begin();
    pair(1);
    oso_ri_pair(103,0);
    assert(!oso_ri.out && !strstr(output,"FRAME 103"));
    init();
    oso_ri_begin();
    fail=1;
    pair(1);
    assert(!oso_ri.out && opens==closed);
    return 0;
}
