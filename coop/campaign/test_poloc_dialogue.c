/* Isolated C11 fixture. No engine, keyboard, relay files or campaign save. */
#include <assert.h>
#include <stddef.h>
#include <string.h>

#define OSO_POLOC_FIXTURE
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2, eDsgVarType_Perso=9,
       eDsgVarType_Text=14, eDsgVarType_TextArray=23,
       E_ti_Condition=1, E_ti_Button=14, eCond_PressedBut=44 };
typedef struct {
    const char *level,*event;
    long actor,family,model;
    int reflex;
    unsigned long from,to,group;
} OsoRule;
typedef struct { int lValue; } C_TypeOfArrayElement;
typedef struct { int eType; unsigned char ucMaxSize; C_TypeOfArrayElement d_ArrayElement[40]; } tdstArray;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; size_t ulSize; unsigned ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { unsigned eType; union { int eCondId; void *hInputAction; } uId; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stPrevComport,*p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags;
} Std,*MS_tdxHandleToStandardGame;
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn;
    Std st;
    tdstEngineObject obj;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return &so->st; }

static HIE_tdstSuperObject world,hero,*gp_stDynamicWorld=&world;
static struct { const char *szLevelName; void *g_hMainActor; } g_stEngineStructure={"Poloc_40",&hero};
static int actions[23];
static struct { int *d_stEntryElementArray; unsigned ulNumberOfEntryElement; } IPT_g_hInputStructure={actions,23};
static AI_tdstNodeInterpret nodes[53];
static Rule rules[2]={{nodes},{NULL}};
static AI_tdstComport movie[9],dialogue[3];
static AI_tdstScriptAI a={movie,9},b={dialogue,3},*ma=&a,*mb=&b;
static AI_tdstIntelligence controller={&ma,movie+5,movie+3},reader={&mb,dialogue+1,dialogue+2};
static AI_tdstIntelligence *g_p_stIntelligence=&reader;
static unsigned g_ucNRule=1,g_ucIsInMacro,ucIsInSchedule;
static struct Caption { tdstArray text; char wait,index; } caption;
static AI_tdstDsgVarInfo fields[10],links[6];
static unsigned long oso_cut,oso_cut_group,oso_outer,oso_entry_actor,oso_final_group,published;
static long oso_movie_actor;
static const char *oso_scene_destination;
static int oso_visit_started=1,host=1,locked=1,paused,reconnecting,wiped;
static int oso_director_map_equal(const char *a1,const char *b1) { return !strcmp(a1,b1); }
static int oso_director_host(void) { return host; }
static unsigned long oso_scene_id(void) { return published; }
static int oso_reflex(void *actor,unsigned n) { return actor==&hero && n==14 && locked; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }

/* Seam for oso_campaign.h (lease/decision parsing covered by test_boundary).
 * A changed owner or revoked approval must take effect on the very next poll. */
static unsigned calls,approved,owner=4;
static int oso_campaign_page_vote(unsigned long token);
#include "oso_poloc_dialogue.h"
static HIE_tdstSuperObject thx,speaker,partner,*link=&speaker;
static AI_tdstDsgVar x={links,sizeof link,6},y={fields,sizeof caption,10},*vx=&x,*vy=&y;
static AI_tdstDsgMem dx={&vx,(char *)&link},dy={&vy,(char *)&caption};
static AI_tdstMind mx={&controller,&dx},my={&reader,&dy};
static Brain bx={&mx},by={&my};

static int oso_campaign_page_vote(unsigned long token)
{
    assert(token==97 && token==oso_poloc_prompt());
    ++calls;
    return approved==15 && owner==4;
}

static void edge(unsigned from,unsigned to)
{
    OsoRule r={"Poloc_40","",14,10,13,0,from,to,0};
    reader.p_stPrevComport=dialogue+(from-1);
    reader.p_stCurrentComport=dialogue+(to-1);
    oso_poloc_edge(&speaker,&r,3);
}

static void start(const char *event)
{
    OsoRule r={"Poloc_40","",12,10,11,0,1,6,0};
    oso_poloc_reset();
    oso_movie_actor=0;
    oso_cut=published=0;
    oso_poloc_edge(&thx,&r,9);
    edge(1,2);
    oso_movie_actor=12;
    oso_cut=published=97;
    r.from=6;
    r.to=4;
    r.event=event;
    oso_poloc_edge(&thx,&r,9);
}

static long poll(long native)
{
    return oso_poloc_button(&speaker,actions+21,nodes+39,native);
}

int main(void)
{
    unsigned i;
    world.hFirstElementDyn=&thx;
    thx.hNextBrotherDyn=&speaker;
    thx.st=(Std){&thx,11,10,11,GAM_C_Active};
    speaker.st=(Std){&speaker,13,10,13,GAM_C_Active};
    thx.obj.h_Brain=&bx;
    speaker.obj.h_Brain=&by;
    links[5].eDsgVarTypeId=eDsgVarType_Perso;
    fields[0].eDsgVarTypeId=eDsgVarType_TextArray;
    fields[8]=(AI_tdstDsgVarInfo){offsetof(struct Caption,index),eDsgVarType_0To255};
    fields[9]=(AI_tdstDsgVarInfo){offsetof(struct Caption,wait),eDsgVarType_Boolean};
    caption.text.eType=eDsgVarType_Text;
    caption.text.ucMaxSize=40;
    for (i=0;i<12;++i) caption.text.d_ArrayElement[i].lValue=312+(int)i;
    dialogue[2]=(AI_tdstComport){rules,2};
    nodes[37].eType=E_ti_Condition;
    nodes[37].uId.eCondId=eCond_PressedBut;
    nodes[38].eType=E_ti_Button;
    nodes[38].uId.hInputAction=actions+21;

    start(""); /* A matching edge without the director's AUTO is insufficient. */
    assert(!oso_poloc_prompt());
    start("SCENE");
    assert(oso_poloc_prompt()==97 && !poll(0));
    for (i=0;i<2;++i) {
        caption.index=(char)i;
        edge(2,3);
        assert(!poll(0) && poll(1));
        edge(3,2);
    }
    caption.index=2;
    edge(2,3);
    assert(!poll(0) && poll(1)); /* Still drawing, no /e5: yet. */
    caption.wait=1;
    assert(oso_poloc_button(&partner,actions+21,nodes+39,1));
    assert(oso_poloc_button(&speaker,actions+20,nodes+39,1));
    assert(oso_poloc_button(&speaker,actions+21,nodes+40,1));
    g_ucNRule=2; assert(poll(1)); g_ucNRule=1;
    g_p_stIntelligence=&controller; assert(poll(1)); g_p_stIntelligence=&reader;
    controller.p_stCurrentComport=movie+4; assert(poll(1)); controller.p_stCurrentComport=movie+3;
    link=&partner; assert(poll(1)); link=&speaker;
    thx.hNextBrotherDyn=NULL; assert(poll(1)); thx.hNextBrotherDyn=&speaker;
    speaker.st.otObjectModelType=12; assert(poll(1)); speaker.st.otObjectModelType=13;
    caption.text.d_ArrayElement[2].lValue=321; assert(poll(1)); caption.text.d_ArrayElement[2].lValue=314;
    g_stEngineStructure.szLevelName="Poloc_10"; assert(poll(1)); g_stEngineStructure.szLevelName="Poloc_40";
    host=0; assert(poll(1)); host=1;
    locked=0; assert(poll(1)); locked=1;
    published=98; assert(!oso_poloc_prompt() && poll(1)); published=97;
    oso_cut_group=1; assert(!oso_poloc_prompt() && poll(1)); oso_cut_group=0;
    paused=1; assert(!poll(1)); paused=0;
    reconnecting=1; assert(!poll(1)); reconnecting=0;
    wiped=1; assert(!poll(1)); wiped=0;
    assert(!calls);

    approved=7;
    assert(!poll(1) && calls==1); /* Even native held input cannot bypass unanimity. */
    approved=15;
    for (i=2;i<=8;++i) {
        if (i!=2) {
            caption.index=(char)i;
            edge(2,3);
            caption.wait=1;
        }
        if (i==3) {
            owner=5; assert(!poll(0)); owner=4;
            approved=0; assert(!poll(0)); approved=15;
        }
        assert(poll(0)==1 && !poll(1) && caption.wait==1);
        caption.wait=0; /* The native script clears DSG9 and later leaves I3. */
        edge(3,2);
        assert(!poll(0) && oso_poloc_prompt()==97);
    }
    assert(calls==10);
    caption.index=9;
    caption.wait=1;
    edge(2,3);
    assert(!poll(0) && poll(1) && calls==10);
    oso_cut=published=0;
    assert(!oso_poloc_prompt());
    oso_poloc_reset();
    oso_cut=published=97;
    assert(!oso_poloc_prompt() && !poll(0) && poll(1));
    return 0;
}
