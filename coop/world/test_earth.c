/* Standalone x86 C11. No game headers, archives or running game needed.
 * The stub supplies native predicates, commands and Wait resume, including
 * the loss of support inside HierFreeFather. Every routed operand must
 * resolve through the same hook Intell.c uses, never a fallback to MAIN. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=1, GAM_C_Always=2, GAM_C_DesactivateAtAll=4, GAM_C_CustBitNoAI=8,
       GAM_C_Activable=16, GAM_C_AlwaysActive=32, GAM_C_TooFar=64,
       C_ACTION_ENGINE_CONTINUE=0, E_vt_Perso=9, E_EM_ModePlaying=2 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    union { long lValue; struct Engine *p_stEngObjValue; void *pComport,*p_stMacro; } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
_Static_assert(sizeof(AI_tdstNodeInterpret)==8,"Use x86");
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stInitTree,*p_stCurrentTree; } AI_tdstMacro;
typedef struct { AI_tdstMacro *p_stMacro; unsigned ucNbMacro; } AI_tdstListOfMacro;
typedef struct { Tree *p_stRules,*p_stSchedule; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport;
    void *p_stCurrentSchedule;
} AI_tdstIntelligence;
typedef struct { AI_tdstScriptAI *p_stScriptAIIntell; AI_tdstListOfMacro *p_stListOfMacro; } Model;
typedef struct {
    Model *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct Engine {
    AI_tdstMind *mind;
    struct Actor *so;
    int h_CollSet,h_Dynam,h_3dData;
} tdstEngineObject;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType,platform;
    unsigned ucMiscFlags,ulCustomBits;
    struct Actor *h_SuperObject;
    unsigned ulLastTrame,ucTransparencyZoneMin,ucTransparencyZoneMax;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { struct Actor *support; int locked; } DNM_tdstDynamics;
typedef struct Actor {
    struct Actor *hFatherDyn;
    void *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
    AI_tdstMind mind;
    AI_tdstDsgMem mem;
    AI_tdstIntelligence ai,reflex;
    DNM_tdstDynamics dyn;
    char vars[523],initial[523];
    int moves,releases,writes,waits,falls;
    AI_tdstNodeInterpret *cursor;
    float x;
} Actor;
typedef struct { int type,num; tdstEngineObject *obj; } AI_tdstGetSetParam;
#define M_Full_GetSetParam_ActionReturn(v,x) ((v)->type=1,(v)->num=(x))
#define M_Full_GetSetParam_Integer(v,x) ((v)->type=2,(v)->num=(x))
#define M_GetSetParam_p_stEngineObjValue(v) ((v)->obj)
#define M_GetSetParam_Type(v) ((v)->type)
#define HIE_fn_hGetSuperObjectObject(a) (&(a)->obj)
#define HIE_fn_SO_bIsSuperimposed(a) 0
static Actor world,heroes[4],pads[13],*gp_stDynamicWorld=&world;
static struct {
    Actor *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    int xDemoMode,eEngineMode;
    long lSubMapNumber;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned g_ucNRule,live,fresh;
static unsigned GAM_g_ulEngineTrameNumber=4457;
static int g_ucIsInMacro,ucIsInSchedule,GAM_g_bEngineFrozen,GAM_g_bInGameMenu,client,lost;
AI_tdstNodeInterpret *g_p_stTreeMacro;
static unsigned long owners[4],connections[4];
static uint64_t leases[4];
static Std *oso_std(Actor *a) { return &a->st; }
static int fn_ucStandardGameGetPlatFormType(Std *s) { return s->platform; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(int id);
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_seat(void) { return client; }
static int oso_life_wiped(void) { return !live; }
static int oso_party_paused(void) { return 0; }
static int oso_reconnecting(void) { return lost; }
static int oso_scene_active(void) { return 0; }
static int oso_control_sequence(void) { return 0; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return leases[seat-1]; }
static unsigned long oso_direct_connection(unsigned seat) { return connections[seat-1]; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static Actor *oso_player_actor(unsigned seat) { return heroes+seat-1; }
static DNM_tdstDynamics *oso_life_dyn(Actor *a) { return &a->dyn; }
static int oso_rider_linked(DNM_tdstDynamics *d) { return d->locked || d->support; }
static Actor *oso_live_support(unsigned seat)
{
    Actor *h=oso_player_actor(seat);
    return h->dyn.support==h->hFatherDyn ? h->dyn.support : NULL;
}
static AI_tdstMind *oso_fade_mind(tdstEngineObject *o) { return o->mind; }
static int oso_ly_link(AI_tdstMind *m,unsigned i,unsigned offset,Actor *expected)
{
    assert(i==14 && offset==60);
    return !memcmp(m->p_stDsgMem->p_cDsgMemBuffer+offset,&expected,sizeof expected);
}
static float oso_morb_square(Actor *a,Actor *b) { return (a->x-b->x)*(a->x-b->x); }
static AI_tdstComport *oso_col_table(AI_tdstIntelligence *a,unsigned count)
{
    AI_tdstScriptAI *s;
    return a && (s=*a->p_p_stScriptAI) && s->ulNbComport==count ? s->p_stComport : NULL;
}
static Actor *oso_morb_hero(unsigned seat,unsigned mask)
{
    unsigned i=seat-1;
    return (mask&(1u<<i)) && owners[i] && leases[i] ? heroes+i : NULL;
}
static const char *env(const char *key) { return !strcmp(key,"OSO_DIR") ? "fixture" : NULL; }
#define getenv env
static void fn_p_stIntelligenceEvalTreeEngine(Actor *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#include "oso_earth.h"

static AI_tdstComport hero_i[46],hero_r[16],iv[9],sun[10];
static AI_tdstScriptAI scripts[]={{hero_i,46},{hero_r,16},{iv,9},{sun,10}};
static AI_tdstMacro macros[2];
static AI_tdstListOfMacro list={macros,2};
static Model models[]={{scripts,NULL},{scripts+1,NULL},{scripts+2,&list},{scripts+3,NULL}};
static AI_tdstDsgVarInfo fields[115],iv_fields[]={{0,5,0}},sun_fields[]={{49,2,0},{0,5,0}};
static AI_tdstDsgVar schema[]={{fields,523,115},{iv_fields,69,16},{sun_fields,50,8}};
static AI_tdstDsgVar *types[]={schema,schema+1,schema+2};
static AI_tdstNodeInterpret nodes[14][104],pristine[14][104];
static Tree roots[2][10][3],macro_roots[4];
static int fault,arrive,far,elapsed,reset_count;
static Actor *distance_to;
static const char *fn_szFindPersonalTypeNameOfPersonalType(int id)
{
    unsigned i;
    for (i=0;i<13;i++) if (oso_earth_profiles[i].uid==id+1) return oso_earth_profiles[i].name;
    return NULL;
}
static void load(AI_tdstNodeInterpret *n,const OsoEarthNode *s,AI_tdstComport *table)
{
    for (;;n++,s++) {
        unsigned v=s->arg;
        n->uwNodeToSkip=17;
        n->ucDepth=s->depth;
        n->eType=s->type;
        switch (s->type) {
        case 23: n->uParam.p_stEngObjValue=v ? &heroes->obj : &world.obj; break;
        case 28: n->uParam.pComport=(v<100 ? table : v<200 ? hero_i : hero_r)+v%100-1; break;
        case 30: case 35: n->uParam.lValue=1111; break;
        case 39: n->uParam.p_stMacro=macros+v; break;
        default: n->uParam.lValue=(long)v; break;
        }
        if (!s->depth) return;
    }
}
static void scripts_init(void)
{
    static const unsigned counts[]={1,3,3,3,2,1,1,2,1};
    unsigned k,i,j,idx=0;
    for (k=0;k<2;k++) {
        AI_tdstComport *c=k ? sun : iv;
        for (i=0;i<(k ? 10u : 9u);i++) {
            c[i].ucNbRules=k ? 1 : counts[i];
            c[i].p_stRules=roots[k][i];
            for (j=0;j<c[i].ucNbRules;j++) {
                const OsoEarthNode *s=oso_earth_site(!k,i+1,j+1);
                if (!s) continue;
                c[i].p_stRules[j].p_stNodeInterpret=nodes[idx];
                load(nodes[idx++],s,c);
            }
        }
        macros[k]=(AI_tdstMacro){macro_roots+k,macro_roots+k+2};
        macro_roots[k].p_stNodeInterpret=nodes[idx];
        load(nodes[idx++],k ? ivp_0_1 : ivp_0_0,iv);
    }
    assert(idx==14);
    memcpy(pristine,nodes,sizeof nodes);
}
static void support(Actor *h,Actor *a)
{
    h->hFatherDyn=a ? a : &world;
    h->dyn.support=a;
}
static void setup(void)
{
    unsigned i;
    oso_earth_reset();
    scripts_init();
    memset(pads,0,sizeof pads);
    memset(heroes,0,sizeof heroes);
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName="Earth_20";
    live=15;
    client=lost=fault=arrive=far=elapsed=reset_count=0;
    fresh=0;
    distance_to=NULL;
    for (i=0;i<9;i++) {
        const unsigned short *spec=oso_earth_fields[i];
        fields[spec[0]]=(AI_tdstDsgVarInfo){spec[1],spec[2],0};
    }
    for (i=0;i<17;i++) {
        Actor *a=i<4 ? heroes+i : pads+(i-4);
        unsigned k=i<4 ? 0 : i<7 ? 2 : 3;
        a->obj=(tdstEngineObject){&a->mind,a};
        a->mind=(AI_tdstMind){models+k,&a->ai,k ? NULL : &a->reflex,&a->mem};
        a->mem=(AI_tdstDsgMem){types+(k ? k-1 : 0),a->initial,a->vars};
        a->ai.p_p_stScriptAI=&models[k].p_stScriptAIIntell;
        a->reflex.p_p_stScriptAI=&models[1].p_stScriptAIIntell;
        a->hGlobalMatrix=a;
        a->hFatherDyn=&world;
        if (k) {
            const OsoEarthProfile *p=oso_earth_profiles+(i-4);
            a->st=(Std){p->uid-1,p->family,p->model,1,GAM_C_Active,0,a};
            memcpy(a->vars,k==2 ? &p->mode : &p->wait,4);
            if (k==3) a->vars[49]=(char)p->mode;
            memcpy(a->initial,a->vars,69);
        } else {
            a->st.h_SuperObject=a;
            owners[i]=10+i;
            leases[i]=(uint64_t)(100+i)<<32 | 3;
            connections[i]=20+i;
            a->vars[518]=1;
        }
    }
}

/* A native command may be skipped to an exact continuation. */
static int command(AI_tdstNodeInterpret *n,int at,int next)
{
    AI_tdstGetSetParam v={0};
    AI_tdstNodeInterpret *q=oso_earth_eval(n+at,&v);
    if (!q) return 1;
    assert(q==n+next && v.type==1 && !v.num);
    return 0;
}
static Actor *subject(AI_tdstNodeInterpret *n)
{
    AI_tdstGetSetParam v={0};
    assert(oso_earth_eval(n,&v)==n+1 && v.type==E_vt_Perso && v.obj);
    return v.obj->so;
}
static Actor *aboard(Actor *a,AI_tdstNodeInterpret *n)
{
    AI_tdstGetSetParam v={0};
    AI_tdstNodeInterpret *q=oso_earth_eval(n,&v);
    Actor *h;
    if (q) {
        assert(q==n+4 && v.type==2 && !v.num);
        return NULL;
    }
    h=subject(n+1);
    assert(h->dyn.support==a && h->hFatherDyn==a);
    return h;
}
static void write_flag(AI_tdstNodeInterpret *n)
{
    Actor *h=subject(n+2);
    long id=n[3].uParam.lValue;
    assert(id==10 || id==15);
    if (id==10) h->vars[518]=(char)n[4].uParam.lValue;
    else memcpy(h->vars+48,&n[4].uParam,4);
    h->writes++;
}
static void release(Actor *h)
{
    support(h,NULL);
    h->releases++;
}
static void fn_p_stIntelligenceEvalTreeEngine(Actor *a,AI_tdstNodeInterpret *n,AI_tdstGetSetParam *v)
{
    AI_tdstComport *c=a->ai.p_stCurrentComport;
    AI_tdstNodeInterpret *root=c->p_stRules[g_ucNRule-1].p_stNodeInterpret;
    Actor *h;
    unsigned i;
    assert(a==oso_earth_running && (n==root || (c==sun+1 && n==a->cursor)));
    v->num=123;
    if (c==iv+6) {
        if (command(n,6,9)) release(subject(n+7));
        reset_count++;
        a->ai.p_stCurrentComport=iv+4;
    } else if (c==iv+5 || (c==iv+7 && g_ucNRule==2)) {
        int board=c==iv+5;
        h=aboard(a,n+(board ? 1 : 2));
        if (!h || (!board && subject(n+8)->vars[502])) return;
        if (fault==1) support(h,NULL);
        if (!command(n,board ? 8 : 11,board ? 33 : 28)) return;
        subject(n+(board ? 9 : 12))->moves++;
        if (fault==2) leases[h-heroes]+=1ull<<32;
        if (!command(n,board ? 16 : 19,board ? 33 : 28)) return;
        write_flag(n+(board ? 16 : 19));
        if (board && command(n,24,33)) write_flag(n+24);
        a->ai.p_stCurrentComport=iv+1;
    } else if (c==iv+1 && g_ucNRule==2) {
        if (command(n,0,21)) {
            if (!subject(n+3)->vars[502] && aboard(a,n+6)) return;
            if (command(n,11,21)) write_flag(n+11);
            if (command(n,16,21)) write_flag(n+16);
        }
        a->ai.p_stCurrentComport=iv+7;
    } else if (c==iv+1 && g_ucNRule==3) {
        if (command(n,3,12)) subject(n+4)->moves++;
    } else if (c==iv+1 || c==iv+7) {
        AI_tdstNodeInterpret *m=macro_roots[1].p_stNodeInterpret;
        g_ucIsInMacro=1;
        g_p_stTreeMacro=n+(c==iv+7);
        if (arrive && command(m,35,40)) write_flag(m+35);
        g_ucIsInMacro=0;
        g_p_stTreeMacro=NULL;
        if (arrive) a->ai.p_stCurrentComport=iv+3;
        else if (c==iv+7 && command(n,2,19)) {
            distance_to=subject(n+5);
            if (far && command(n,8,13)) write_flag(n+8);
        } else if (c==iv+1 && far) {
            assert(!oso_earth_eval(n+7,v)); /* F66 template */
            if (command(n,34,39)) write_flag(n+34);
        }
    } else if (c==sun+1) {
        if (n==root) {
            if (!aboard(a,n+1)) return;
            a->waits++;
            a->cursor=n+6;
        } else {
            assert(n==root+6 && n->eType==5);
            a->cursor=NULL;
            a->ai.p_stCurrentComport=sun+(a->vars[49]==1 ? 3 : 4);
        }
    } else if (c==sun+3) {
        static const int commands[]={50,55,58,62,67,72,77,82,85};
        static const int subjects[]={52,56,59,64,69,74,79,83,86};
        h=aboard(a,n+29);
        if (!h || (subject(n+38)->vars[519]!=27 && subject(n+42)->ai.p_stCurrentComport!=hero_i+33)) return;
        if (fault==3) support(h,pads);
        if (!command(n,45,103)) return;
        release(subject(n+46));
        if (fault==4) owners[h-heroes]++;
        if (!command(n,48,103)) return;
        for (i=0;i<9;i++) {
            if (!command(n,commands[i],103)) return;
            assert(subject(n+subjects[i])==h);
            if (i<7) h->writes++;
            if (i==7) h->ai.p_stCurrentComport=n[84].uParam.pComport;
            if (i==8) h->reflex.p_stCurrentComport=n[87].uParam.pComport;
        }
        h->falls++;
    } else if (c==sun+4) {
        if (!aboard(a,n+1)) a->ai.p_stCurrentComport=sun+9;
        else if (command(n,6,56)) write_flag(n+6);
    } else if (c==sun+5 || c==sun+9) {
        if (aboard(a,n+1)) a->ai.p_stCurrentComport=sun+4;
        else if (c==sun+9 && elapsed>=n[9].uParam.lValue) a->ai.p_stCurrentComport=sun+5;
    } else assert(0);
}
static int route(Actor *a,AI_tdstComport *c,unsigned rule)
{
    AI_tdstGetSetParam v={0};
    AI_tdstNodeInterpret *tree=a->cursor ? a->cursor : c->p_stRules[rule-1].p_stNodeInterpret;
    int result;
    g_p_stIntelligence=&a->ai;
    g_ucNRule=rule;
    a->ai.p_stCurrentComport=c;
    result=oso_earth_rule(a,&a->ai,tree,&v,!a->cursor);
    assert(!oso_earth_running && !oso_earth_run && (result!=1 || v.num==123));
    assert(!memcmp(pristine,nodes,sizeof nodes));
    return result;
}
static void run(Actor *a,AI_tdstComport *c,unsigned rule)
{
    assert(route(a,c,rule)==1);
}
static void ride(void)
{
    Actor *a=pads,*b=pads+1,*p1=heroes,*p2=heroes+1,*p3=heroes+2;
    setup();
    support(p1,b);
    support(p2,a);
    run(a,iv+6,1);
    assert(reset_count==1 && !p1->releases && !p2->releases);
    p1->vars[502]=1;
    run(a,iv+5,1);
    assert(p2->moves==1 && p2->writes==2 && !p2->vars[518] && p2->vars[51]==63);
    support(p3,a);
    run(a,iv+1,2);
    assert(a->ai.p_stCurrentComport==iv+1);
    run(a,iv+1,3);
    assert(p2->moves==2 && !p3->moves);
    support(p2,NULL);
    run(a,iv+1,2);
    assert(a->ai.p_stCurrentComport==iv+7 && p2->vars[518] && !p2->vars[51]);
    far=1;
    run(a,iv+7,1);
    assert(distance_to==p2 && p2->writes==5);
    run(a,iv+7,2);
    assert(!p3->moves && p2->moves==2);
    support(p2,a);
    p2->vars[502]=1;
    run(a,iv+7,2);
    assert(p2->moves==2);
    p2->vars[502]=0;
    run(a,iv+7,2);
    assert(p2->moves==3 && !p2->vars[518]);
    run(a,iv+1,1);
    assert(p2->writes==7);
    arrive=1;
    run(a,iv+1,1);
    assert(p2->writes==8 && p2->vars[518]);
    run(a,iv+6,1);
    assert(p2->releases==1 && !p3->releases && !p1->moves && !p1->writes && !p1->releases);
    p1->vars[502]=0;
    run(b,iv+5,1);
    run(a,iv+5,1);
    run(b,iv+6,1);
    assert(p1->releases==1 && p1->moves==1 && p3->moves==1 && !p3->releases);
    p3->vars[502]=1;
    run(a,iv+1,2);
    assert(p3->vars[518] && !p3->vars[51] && a->ai.p_stCurrentComport==iv+7);
    run(a,iv+7,1);
    assert(p3->writes==5);
}
static void loss(void)
{
    Actor *a=pads+2,*p=heroes+1;
    int i;
    for (i=0;i<10;i++) {
        setup();
        support(p,a);
        run(a,iv+5,1);
        assert(p->moves==1);
        switch (i) {
        case 0: leases[1]+=1ull<<32; break;
        case 1: connections[1]++; break;
        case 2: owners[1]++; break;
        case 3: live&=~2u; break;
        case 4: lost=1; oso_earth_tick(); lost=0; break;
        case 5: fresh=2; break;
        case 6: g_stEngineStructure.lSubMapNumber++; break;
        case 7: p->mem.p_cDsgMemBuffer=heroes->vars; break;
        case 8: p->mind.p_stReflex=&heroes->reflex; break;
        case 9: oso_earth_reset(); break;
        }
        support(heroes,a);
        run(a,iv+1,3);
        run(a,iv+1,2);
        run(a,iv+7,2);
        arrive=1;
        run(a,iv+7,1);
        run(a,iv+6,1);
        assert(!heroes->moves && !heroes->writes && !heroes->releases);
        assert(p->moves==1 && p->writes==2 && !p->releases);
    }
    setup();
    p->hFatherDyn=a;
    run(a,iv+5,1);
    p->hFatherDyn=&world;
    p->dyn.support=a;
    run(a,iv+5,1);
    assert(!p->moves);
    support(p,a);
    fault=1;
    run(a,iv+5,1);
    assert(!p->moves);
    support(p,a);
    fault=2;
    run(a,iv+5,1);
    assert(p->moves==1 && !p->writes);
    setup();
    support(p,a);
    run(a,iv+5,1);
    support(p,pads);
    run(a,iv+1,2);
    run(a,iv+1,3);
    run(a,iv+6,1);
    assert(p->moves==1 && !p->releases && p->writes==2);
}
static void pillars(void)
{
    Actor *p=heroes+1,*q=heroes+2,*a;
    unsigned i;
    for (i=3;i<12;i++) {
        setup();
        g_stEngineStructure.szLevelName=oso_earth_profiles[i].level;
        a=pads+i;
        support(heroes,pads);
        p->hFatherDyn=a;
        run(a,sun+1,1);
        assert(!a->waits);
        support(p,a);
        run(a,sun+1,1);
        assert(a->waits==1 && a->cursor);
        support(p,NULL);
        run(a,sun+1,1);
        assert(a->waits==1 && !a->cursor && a->ai.p_stCurrentComport==sun+3);
        run(a,sun+3,1);
        assert(!p->releases);
        support(q,a);
        run(a,sun+3,1);
        assert(!q->releases);
        if (i%2) q->vars[519]=27;
        else q->ai.p_stCurrentComport=hero_i+33;
        run(a,sun+3,1);
        assert(q->falls==1 && q->writes==7 && q->releases==1 && q->ai.p_stCurrentComport==hero_i+9 &&
               q->reflex.p_stCurrentComport==hero_r+13 && !p->writes && !heroes->writes && !heroes->releases);
        run(a,sun+3,1);
        assert(q->falls==1);
    }
    for (fault=3;fault<=4;fault++) {
        int f=fault;
        setup();
        fault=f;
        support(p,pads+3);
        p->vars[519]=27;
        run(pads+3,sun+3,1);
        assert(!p->writes && !p->falls && p->releases==(fault==4) && !heroes->releases);
    }
    setup();
    g_stEngineStructure.szLevelName="Earth_30";
    a=pads+12;
    support(p,a);
    run(a,sun+1,1);
    run(a,sun+1,1);
    run(a,sun+4,1);
    assert(p->writes==1 && !heroes->writes && a->ai.p_stCurrentComport==sun+4);
    support(p,NULL);
    run(a,sun+4,1);
    assert(a->ai.p_stCurrentComport==sun+9);
    elapsed=1999;
    run(a,sun+9,1);
    assert(a->ai.p_stCurrentComport==sun+9);
    elapsed=2000;
    support(q,a);
    run(a,sun+9,1);
    assert(a->ai.p_stCurrentComport==sun+4);
    support(q,NULL);
    run(a,sun+9,1);
    assert(a->ai.p_stCurrentComport==sun+5);
    support(p,a);
    run(a,sun+5,1);
    assert(a->ai.p_stCurrentComport==sun+4);
}
static void wall(void)
{
    Actor w={0},*target=&w,*a=pads,*p=heroes+1;
    AI_tdstComport states[5]={0};
    AI_tdstScriptAI script={states,5},*table=&script;
    unsigned i;
    setup();
    w.hFatherDyn=&world;
    w.hGlobalMatrix=&w;
    w.st=(Std){47,15,25,1,GAM_C_Active|GAM_C_Activable,0x11802,&w,4457,70,80};
    w.obj=(tdstEngineObject){&w.mind,&w,1,0,1};
    w.mind.p_stIntelligence=&w.ai;
    w.ai.p_p_stScriptAI=&table;
    w.ai.p_stCurrentComport=states;
    memcpy(a->vars+60,&target,sizeof target);
    support(p,a);
    p->x=27.f;
#define DUE() oso_earth_wall_due(&w,&w.st,live)
    run(a,iv+5,1);
    assert(!DUE()); /* #94 has not cleared NoAI */
    w.st.ulCustomBits=0x1802;
    Actor before=w;
    assert(DUE() && !memcmp(&w,&before,sizeof w));
#define VETO(type,field,value) do { type old=(field); (field)=(value); \
    assert(!DUE()); (field)=old; assert(DUE()); } while (0)
    VETO(int,client,2);
    VETO(const char *,g_stEngineStructure.szLevelName,"Earth_30");
    VETO(int,w.st.otObjectPersonalType,50); /* sibling wall */
    VETO(int,w.st.otObjectModelType,26);
    VETO(int,w.obj.h_CollSet,0);
    VETO(int,w.obj.h_Dynam,1);
    VETO(unsigned,w.st.ulLastTrame,4456);
    VETO(unsigned,w.st.ucMiscFlags,w.st.ucMiscFlags|GAM_C_TooFar);
    VETO(unsigned,w.st.ulCustomBits,0x1002); /* already visible */
    VETO(unsigned,w.st.ulCustomBits,0x9842);
    VETO(float,p->x,70.f);
    VETO(Actor *,p->dyn.support,pads+1);
    VETO(Actor *,p->hFatherDyn,&world);
    VETO(unsigned,live,13);
    VETO(unsigned,fresh,2);
    VETO(unsigned long,connections[1],1);
    VETO(uint64_t,leases[1],leases[1]+(1ull<<32));
    VETO(char,a->vars[60],a->vars[60]^1);
    VETO(AI_tdstComport *,a->ai.p_stCurrentComport,iv+7);
    w.st.ulCustomBits=0x9842;
    for (i=1;i<=3;i++) {
        w.ai.p_stCurrentComport=states+i;
        assert(DUE());
        VETO(unsigned,w.st.ulCustomBits,0x19842);
        VETO(AI_tdstComport *,w.ai.p_stCurrentComport,states+4);
        a->ai.p_stCurrentComport=iv+8; /* I9 continues to wait on #48 */
        assert(DUE());
    }
    support(p,NULL);
    support(heroes,a);
    assert(!DUE());
    run(a,iv+5,1);
    assert(!DUE()); /* P1 rides under native visibility */
#undef VETO
#undef DUE
}
static void reject(void)
{
    AI_tdstGetSetParam v={0};
    AI_tdstNodeInterpret *n;
    setup();
    support(heroes+1,pads);
    client=1;
    assert(!route(pads,iv+5,1));
    client=0;
    g_stEngineStructure.szLevelName="Earth_10";
    assert(!route(pads,iv+5,1));
    g_stEngineStructure.szLevelName="Earth_20";
    pads->st.otObjectModelType++;
    assert(route(pads,iv+5,1)<0);
    pads->st.otObjectModelType--;
    pads->vars[0]=4;
    assert(route(pads,iv+5,1)<0);
    pads->vars[0]=3;
    n=iv[5].p_stRules->p_stNodeInterpret;
    n[19].uParam.lValue++;
    assert(oso_earth_rule(pads,&pads->ai,n,&v,1)<0);
    n[19].uParam.lValue--;
    assert(oso_earth_rule(pads,&pads->ai,n+1,&v,1)<0);
    pads[3].cursor=sun[1].p_stRules->p_stNodeInterpret+8;
    assert(route(pads+3,sun+1,1)<0);
    assert(!heroes[1].moves);
}
int main(void)
{
    ride();
    loss();
    pillars();
    wall();
    puts("PASS x86 Earth #22 guest-only unseen #48 startup, poll, I9 and vetoes");
    reject();
    puts("PASS x86 Earth IVP journey, lease loss, SUN Wait / release / sink and site guards");
    return 0;
}
