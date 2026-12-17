/* Isolated x86 fixture against the actual PC headers. stdout is a synthetic
 * guide stream, suitable for qa.guide_watch.summarize; no game or log file. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "GAM/GAM_types.h"
#include "GAM/PlayAnim.h"
#include "AI/AI_types.h"
#include "DNM/DNM_types.h"

GAM_tdstEngineStructure g_stEngineStructure;
HIE_tdstSuperObject *gp_stDynamicWorld;
AI_tdstIntelligence *g_p_stIntelligence;
unsigned char g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static int host=1,paused,reconnecting,wiped,oso_visit_started=1;
static unsigned cage=128,key;
static HIE_tdstSuperObject *hero;
static int oso_director_host(void) { return host; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }
static void *oso_player_actor(unsigned seat) { assert(seat==1); return hero; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==26 || index==43);
    *value=index==26 ? cage : key;
    return 1;
}
static MS_tdxHandleToStandardGame oso_std(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=so ? HIE_fn_hGetSuperObjectObject(so) : NULL;
    return obj ? obj->h_StandardGame : NULL;
}

static char logtext[32768];
static size_t used;
static int capture(FILE *out,const char *fmt,...)
{
    int count;
    va_list ap;
    assert(out==stdout);
    va_start(ap,fmt);
    count=vsnprintf(logtext+used,sizeof logtext-used,fmt,ap);
    va_end(ap);
    assert(count>=0 && (size_t)count<sizeof logtext-used);
    used+=count;
    return count;
}
#define fprintf capture
#define fputc(c,out) capture(out,"%c",c)
#include "oso_guide_watch.h"
#undef fputc
#undef fprintf

typedef struct {
    HIE_tdstSuperObject so;
    POS_tdstCompletePosition pose;
    struct tdstStandardGame_ st;
    tdstEngineObject obj;
    AI_tdstBrain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstScriptAI script,*table;
    AI_tdstComport states[14];
    AI_tdstTreeInterpret rules[14][8];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*model;
    AI_tdstDsgVarInfo info[42];
    char initial[675],live[675];
} Actor;
static Actor ray,guide,c,lum,w,copy;
static HIE_tdstSuperObject root;
static AI_tdstNodeInterpret start[55],handoff[70],leg[16],wp[16],timer[20],retry[23];
static WP_tdstGraph graph;
static WP_tdstGraphNode nodes[3];
static WP_tdstListOfArc lists[3];
static WP_tdstWayArc arcs[3];
static WP_tdstWayPoint points[3];
static tdstState actions[3];
static struct tdst3dData_ anim;
static struct tdstDynam_ dynam;
static DNM_tdstDynamics dyn;
static DNM_tdstMecBaseIdCard card;
static DNM_tdstReport report;

static void actor(Actor *a,int id,int family,int model,int count,int state,int fields,int size)
{
    int i;
    a->so.hLinkedObject.p_Void=&a->obj;
    a->so.hGlobalMatrix=&a->pose;
    a->so.hFatherDyn=&root;
    a->so.hNextBrotherDyn=root.hFirstElementDyn;
    root.hFirstElementDyn=&a->so;
    a->obj.h_StandardGame=&a->st;
    a->st.h_SuperObject=&a->so;
    a->st.otObjectPersonalType=id-1;
    a->st.otObjectFamilyType=family;
    a->st.otObjectModelType=model;
    a->st.ucMiscFlags=46;
    a->st.ucHitPoints=3;
    a->obj.h_Brain=&a->brain;
    a->brain.p_stMind=&a->mind;
    a->mind.p_stIntelligence=&a->ai;
    a->ai.p_stCurrentComport=a->states+state-1;
    a->ai.p_p_stScriptAI=&a->table;
    a->table=&a->script;
    a->script.ulNbComport=count;
    a->script.p_stComport=a->states;
    for (i=0;i<count;i++) a->states[i].p_stRules=a->rules[i];
    a->mind.p_stDsgMem=&a->mem;
    a->mem.p_cDsgMemBufferInit=a->initial;
    a->mem.p_cDsgMemBuffer=a->live;
    a->mem.p_p_stDsgVar=&a->model;
    a->model=&a->vars;
    a->vars.ucNbDsgVar=(unsigned char)fields;
    a->vars.ulSize=size;
    a->vars.p_stDsgVarInfo=a->info;
}

static void field(Actor *a,int index,int type,int offset,int value)
{
    a->info[index].eDsgVarTypeId=type;
    a->info[index].ulOffsetInDsgMem=offset;
    memcpy(a->live+offset,&value,4);
}

/* Numeric type/operand pairs from the reviewed PC data, not a second
 * invocation of the observer's predicates. */
static void node(AI_tdstNodeInterpret *n,int type,long operand)
{
    n->eType=(unsigned char)type;
    n->uParam.lValue=operand;
}

static void setup(void)
{
    unsigned i;
    assert(sizeof(void *)==4);
    gp_stDynamicWorld=&root;
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    actor(&ray,1,0,0,1,1,17,523);
    actor(&guide,79,23,32,11,2,42,675);
    actor(&c,80,3,41,6,4,6,48);
    actor(&lum,81,9,13,6,3,11,51);
    actor(&w,82,0,42,14,4,17,86);
    hero=g_stEngineStructure.g_hMainActor=&ray.so;
    field(&guide,3,5,96,0);
    field(&lum,3,5,8,1399);
    field(&w,0,17,0,(int)&graph);
    memcpy(w.initial,w.live,4);
    field(&w,3,8,8,(int)&points[1]);
    field(&w,6,5,16,0);
    field(&w,8,5,24,1000);
    field(&w,16,5,80,1);
    w.info[4].ulOffsetInDsgMem=84;
    for (i=0;i<3;i++) {
        nodes[i].m_hWayPoint=points+i;
        nodes[i].m_hListOfArc=lists+i;
        if (i!=1) {
            arcs[i].m_hNode=nodes+1;
            arcs[i].m_ulCapabilityInit=2;
            arcs[i].m_lWeightInit=7;
            LST2_M_DynamicAddTail(&lists[i].m_hArc, &arcs[i]);
        }
        LST2_M_DynamicAddTail(&graph.m_hListOfNode, &nodes[i]);
    }
    points[1].m_xRadius=5;
    points[1].m_stVertex.xX=-12.113674f;
    points[1].m_stVertex.xY=290.924103f;
    points[1].m_stVertex.xZ=-13.867881f;
    w.pose.stTranslationVector.xX=-0.200943291f;
    w.pose.stTranslationVector.xY=301.716583f;
    w.pose.stTranslationVector.xZ=-8.06269646f;
    c.states[3].ucNbRules=1; c.rules[3][0].p_stNodeInterpret=start;
    c.states[5].ucNbRules=2; c.rules[5][1].p_stNodeInterpret=handoff;
    w.states[1].ucNbRules=8; w.rules[1][0].p_stNodeInterpret=leg;
    w.states[3].ucNbRules=3; w.rules[3][1].p_stNodeInterpret=wp;
    w.rules[3][2].p_stNodeInterpret=timer;
    w.states[6].ucNbRules=1; w.rules[6][0].p_stNodeInterpret=retry;
    node(start+5,12,840); node(start+9,23,(long)&ray.obj); node(start+15,23,(long)&w.obj);
    node(start+48,23,(long)&lum.obj); node(start+53,28,(long)&c.states[5]);
    node(handoff+6,23,(long)&ray.obj); node(handoff+8,23,(long)&w.obj);
    node(handoff+16,1,68); node(handoff+17,23,(long)&w.obj);
    node(handoff+18,28,(long)&w.states[8]); node(handoff+45,23,(long)&guide.obj);
    node(handoff+54,23,(long)&lum.obj);
    node(leg+12,24,(long)&actions[0]);
    node(wp+1,1,74); node(wp+2,0,11); node(wp+3,11,3);
    node(timer+1,1,27); node(timer+4,11,8); node(timer+5,3,60); node(timer+8,1,48);
    node(timer+9,11,8); node(timer+10,12,250); node(timer+16,24,(long)&actions[1]);
    node(timer+18,28,(long)&w.states[6]);
    node(retry+1,1,29); node(retry+4,24,(long)&actions[2]);
    node(retry+6,1,74); node(retry+7,0,11); node(retry+8,11,3);
    node(start+54,8,0); node(handoff+69,8,0); node(leg+15,8,0);
    node(wp+15,8,0); node(timer+19,8,0); node(retry+22,8,0);
    w.obj.h_3dData=&anim;
    anim.h_CurrentState=actions;
    actions[0].h_LinkedMechanicsIdCard=&card;
    card.m_eIdentity=DNM_eBase;
    card.ulFlags=0x2825;
    w.obj.h_Dynam=&dynam;
    dynam.p_stDynamics=&dyn;
    dyn.m_tdstDynamicsBaseBlock.m_pCurrentIdCard=&card;
    dyn.m_tdstDynamicsBaseBlock.m_pstReport=&report;
    report.m_ulCurrSurfaceState=5;
    GAM_g_ulEngineTrameNumber=3738;
    GAM_g_ulAccumulatedTime=1016;
}

#define REJECT(change,undo) do { change; assert(!oso_gw_bind()); undo; } while (0)
static void guards(void)
{
    assert(oso_gw_bind());
    REJECT(host=0,host=1);
    REJECT(paused=1,paused=0);
    REJECT(wiped=1,wiped=0);
    REJECT(reconnecting=1,reconnecting=0);
    REJECT(g_stEngineStructure.szLevelName[7]='1',g_stEngineStructure.szLevelName[7]='0');
    REJECT(hero=&w.so,hero=&ray.so);
    REJECT(cage=0,cage=128);
    REJECT(key=4194304,key=0);
    REJECT(lum.ai.p_stCurrentComport=lum.states+1,lum.ai.p_stCurrentComport=lum.states+2);
    REJECT(guide.live[96]=20,guide.live[96]=0);
    REJECT(c.st.otObjectModelType++,c.st.otObjectModelType--);
    REJECT(w.st.ucMiscFlags|=GAM_C_Always,w.st.ucMiscFlags=46);
    REJECT(w.st.h_SuperObject=&ray.so,w.st.h_SuperObject=&w.so);
    REJECT(w.script.ulNbComport--,w.script.ulNbComport++);
    REJECT(w.vars.ulSize--,w.vars.ulSize++);
    REJECT(w.info[3].eDsgVarTypeId=9,w.info[3].eDsgVarTypeId=8);
    REJECT(w.info[8].ulOffsetInDsgMem++,w.info[8].ulOffsetInDsgMem--);
    REJECT(timer[10].uParam.lValue--,timer[10].uParam.lValue++);
    REJECT(timer[6].eType=8,timer[6].eType=0);
    REJECT(handoff[17].uParam.p_stEngObjValue=&ray.obj,handoff[17].uParam.p_stEngObjValue=&w.obj);
    REJECT(handoff[18].uParam.pComport=w.states+7,handoff[18].uParam.pComport=w.states+8);
    REJECT(points[1].m_hSuperObject=hero,points[1].m_hSuperObject=NULL);
    REJECT(arcs[2].m_hNode=nodes,arcs[2].m_hNode=nodes+1);
    copy=w;
    REJECT(root.hFirstElementDyn=&copy.so,root.hFirstElementDyn=&w.so);
    assert(oso_gw_bind());
    oso_guide_watch_end();
}

int main(void)
{
    DNM_tdstMecObstacle floor={0},wall={0};
    MTH3D_tdstVector move={0},safe={0};
    size_t before;
    setup();
    guards();
    oso_gw_output=stdout;
    _putenv_s("OSO_GUIDE_WATCH","");
    oso_guide_watch_begin();
    assert(!used && !oso_gw.world);
    _putenv_s("OSO_GUIDE_WATCH","fixture");
    oso_guide_watch_begin();
    assert(used && strstr(logtext,"d3=2") && strstr(logtext,"radius=5") && strstr(logtext,"action=walk"));
    c.ai.p_stCurrentComport=c.states+5;
    oso_guide_watch_stage(&c.so,"thought");
    oso_guide_watch_end();
    before=used;
    oso_guide_watch_stage(&w.so,"react");
    assert(used==before);

    ++GAM_g_ulEngineTrameNumber;
    w.st.ulCustomBits=GAM_C_CustBitNoAI | GAM_C_CustBitNoMechanic;
    oso_guide_watch_begin();
    oso_guide_watch_stage(&w.so,"react");
    oso_guide_watch_end();
    assert(strstr(logtext,"bits=98304") && !strstr(logtext,"dispatch"));

    ++GAM_g_ulEngineTrameNumber;
    w.st.ulCustomBits=0;
    Actor saved=w;
    DNM_tdstDynamics old=dyn;
    oso_guide_watch_begin();
    g_p_stIntelligence=&c.ai;
    g_ucNRule=2;
    oso_guide_watch_ai(&c.so,handoff+19,68,0);
    before=used;
    oso_guide_watch_ai(&w.so,wp+4,74,0);
    g_p_stIntelligence=&w.ai;
    oso_guide_watch_ai(&w.so,wp+3,74,0);
    oso_guide_watch_stage(&copy.so,"think");
    oso_guide_watch_path(&w.so,&old,"walk",0,0,NULL,NULL,NULL,NULL);
    assert(used==before);
    oso_guide_watch_ai(&w.so,wp+4,74,0);
    g_ucNRule=3;
    oso_guide_watch_ai(&w.so,timer,-1,0);
    oso_guide_watch_ai(&w.so,timer+2,27,1);
    oso_guide_watch_ai(&w.so,timer+6,60,-1);
    oso_guide_watch_stage(&w.so,"dispatch");
    oso_guide_watch_path(&w.so,&dyn,"walk",0,0,NULL,NULL,NULL,NULL);
    oso_guide_watch_path(&w.so,&dyn,"contacts",1,2,&move,&safe,&floor,&wall);
    oso_guide_watch_path(&w.so,&dyn,"restore",1,1,&move,&safe,NULL,NULL);
    oso_guide_watch_stage(&w.so,"returned");
    oso_guide_watch_end();
    assert(strstr(logtext,"ground i=4 clock=1016 rule=3 result=1 d8=1000 dyn=1 report=1 surf=5"));
    assert(strstr(logtext,"rule=3 resumed=0") && strstr(logtext,"restore i=4"));
    assert(!memcmp(&saved,&w,sizeof w) && !memcmp(&old,&dyn,sizeof dyn));

    ++GAM_g_ulEngineTrameNumber;
    GAM_g_ulAccumulatedTime=1250;
    dyn.m_tdstDynamicsBaseBlock.m_pstReport=NULL;
    field(&w,3,8,8,1); /* unrelated d3: must not follow */
    oso_guide_watch_begin();
    oso_guide_watch_ai(&w.so,timer+2,27,0);
    oso_guide_watch_ai(&w.so,timer+11,48,1);
    w.ai.p_stCurrentComport=w.states+6;
    g_ucNRule=1;
    oso_guide_watch_ai(&w.so,retry+2,29,0);
    oso_guide_watch_end();
    assert(strstr(logtext,"d3=-1") && strstr(logtext,"elapsed i=4 clock=1250 rule=3 result=1 d8=1000 dyn=1 report=0"));
    assert(strstr(logtext,"nothing i=7"));
    fputs(logtext,stdout);
    return 0;
}
