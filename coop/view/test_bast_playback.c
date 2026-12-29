/* Isolated C11 fixture. Supply the verified nodes with
 * python -B -m view.bast_playback_profiles --fixture PATH_TO_EXE
 * Director lookups and the authenticated transport are test doubles.
 * The adapter sees the actual PC rules, with relocated start operands. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { GAM_C_CustBitAIUser1=1<<27, E_EM_ModePlaying=1, eDsgVarType_Boolean=0,
       eDsgVarType_0To255=2, eDsgVarType_Integer=5, eDsgVarType_Float=7 };
#define MTH_C_InfinitPlus 3.402822e38f
typedef struct {
    unsigned ucDepth,eType;
    union { long lValue; void *p_stEngObjValue,*pComport; } uParam;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; void *p_stSchedule; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; } Script;
typedef struct { unsigned ucNbEntriesUsed; } Actions;
typedef struct { Script *p_stScriptAIIntell; void *p_stDsgVar; } Model;
typedef struct { void **p_p_stDsgVar; char *p_cDsgMemBuffer; } Storage;
typedef struct {
    AI_tdstComport *p_stCurrentComport;
    Script **p_p_stScriptAI;
    Actions *p_stActionTable;
} AI_tdstIntelligence;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    Model *p_stAIModel;
    Storage *p_stDsgMem;
} AI_tdstMind;
typedef struct { unsigned long ulCustomBits; void *hGlobalMatrix; int obj; } HIE_tdstSuperObject;
#define oso_std(so) (so)
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static HIE_tdstSuperObject ray,trigger,movie,foreign;
#define GAM_g_hMainCharacterSO (&ray)
static struct {
    const char *szLevelName;
    int eEngineMode,xDemoMode;
    void *g_hNextMainActor;
} g_stEngineStructure={"Bast_20",E_EM_ModePlaying};
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,gcGlobAleat;
static unsigned g_ucNRule=1;
static const char *level="bast_20";
static unsigned long tick=4129,epoch=5,token=3887,start=4129,controller=102,paired=4129;
static int seat=4,authenticated=1,paused,retry,stalled;
static int oso_seat(void) { return seat; }
static const char *oso_level(void) { return level; }
static unsigned long oso_snapshot_tick(void) { return tick; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
static unsigned long oso_scene_id(void) { return token; }
static int oso_reconnecting(void) { return retry; }
static int oso_link_stalled(void) { return stalled; }
static int oso_party_paused(void) { return paused; }
int oso_movie_opening(unsigned long actor,unsigned long *out)
{
    assert(actor==102 && out);
    if (!authenticated || paired!=tick || controller!=actor) return 0;
    *out=start;
    return 1;
}

static AI_tdstNodeInterpret test[24],wait[282];
static Rule tr={test},wr={wait};
static AI_tdstComport tc[3],wc[9];
static Script ts={tc},ws={wc};
static Model tm={&ts},wm={&ws};
static Actions ta,wa;
static float radius=7.5f;
static Storage td={&tm.p_stDsgVar,(char *)&radius},wd={&wm.p_stDsgVar,NULL};
static AI_tdstIntelligence ti={tc+1,&tm.p_stScriptAIIntell,&ta},wi={wc+5,&wm.p_stScriptAIIntell,&wa};
static AI_tdstMind t={&ti,NULL,&tm,&td},w={&wi,NULL,&wm,&wd};
static int ambiguous,macro,selector,key=1094;
static void *linked=&trigger;
static HIE_tdstSuperObject *oso_ly_find(int id,int family,int model,const char *name)
{
    if (id==ambiguous) return NULL;
    if (id==1 && !family && !model && !strcmp(name,"Rayman")) return &ray;
    if (id==105 && family==32 && model==53 && !strcmp(name,"OLP_switch_auto_intro")) return &trigger;
    if (id==102 && family==35 && model==50 && !strcmp(name,"SDZ_THX_Sbire")) return &movie;
    return NULL;
}
static AI_tdstMind *oso_ly_mind(void *so,int count,int fields,int bytes,int from,int to)
{
    if (from!=1) return NULL;
    if (so==&trigger && count==3 && fields==4 && bytes==10 && to==2 &&
        ti.p_stCurrentComport==tc+1) return &t;
    if (so==&movie && count==9 && fields==120 && bytes==4147 && to==6 &&
        wi.p_stCurrentComport==wc+5) return &w;
    return NULL;
}
static int oso_ly_rule(AI_tdstMind *m,unsigned n) { return m==&t && n==g_ucNRule && !macro; }
static const char *oso_poloc_field(AI_tdstMind *m,int index,int type,size_t size)
{
    assert(m==&t && !index && type==7 && size==4);
    return (char *)&radius;
}
static int oso_ly_value(AI_tdstMind *m,int index,int offset,int type,int value)
{
    if (m==&t && type==0)
        return (index==1 && offset==9 && selector==value) || (index==2 && offset==8 && value==1);
    return m==&w && ((index==14 && offset==4141 && type==2 && value==2) ||
                    (index==49 && offset==2384 && type==5 && value==key));
}
static int oso_ly_cast_link(AI_tdstMind *m,int index,void *target)
{
    return m==&w && ((index==2 && target==linked) || (index==3 && target==&ray));
}

#define OSO_BAST_PLAYBACK 1
#include "oso_bast_playback.h"

static void load(AI_tdstNodeInterpret *nodes,unsigned count)
{
    unsigned long value;
    for (unsigned i=0;i<count;++i) {
        assert(scanf("%u%u%lu",&nodes[i].ucDepth,&nodes[i].eType,&value)==3);
        nodes[i].uParam.lValue=(long)value;
    }
}
static long admit(void) { return oso_bast_playback_compare(&trigger,test+5,test+8,12.7f,7.5f,0); }
static long near_switch(void) { return oso_bast_playback_compare(&trigger,test+5,test+8,2.f,7.5f,1); }

int main(void)
{
    load(test,24);
    load(wait,282);
    ray.hGlobalMatrix=&ray;
    trigger.hGlobalMatrix=&trigger;
    tc[1]=(AI_tdstComport){&tr,1};
    wc[5]=(AI_tdstComport){&wr,1};
    wc[3].ucNbRules=6;
    for (unsigned i=0;i<282;++i)
        if (wait[i].eType==23 && wait[i].uParam.lValue==0x1a22d8)
            wait[i].uParam.p_stEngObjValue=&ray.obj;
    wait[158].uParam.pComport=wc+3;
    wait[163].uParam.pComport=wc+1;
    wait[278].uParam.pComport=wc+7;

    /* No failed attempt arms a later evaluation. */
#define DENY(field,bad,good) do { field=bad; assert(!admit()); field=good; } while (0)
    DENY(seat,0,4);
    DENY(seat,5,4);
    DENY(authenticated,0,1);
    DENY(paired,tick-1,tick);
    DENY(controller,106,102);
    DENY(token,0,3887);
    DENY(epoch,0,5);
    DENY(start,0,4129);
    DENY(start,tick+1,4129);
    DENY(start,tick-20,4129);
    DENY(start,3887,4129);
    DENY(level,NULL,"Bast_20");
    DENY(level,"Bast_22","Bast_20");
    DENY(g_stEngineStructure.szLevelName,"Learn_31","Bast_20");
    DENY(g_stEngineStructure.g_hNextMainActor,&foreign,NULL);
    DENY(stalled,1,0);
    DENY(paused,1,0);
    DENY(retry,1,0);
    DENY(GAM_g_bEngineFrozen,1,0);
    DENY(ambiguous,102,0);
    DENY(ambiguous,105,0);
    DENY(selector,1,0);
    DENY(radius,8.0f,7.5f);
    DENY(key,1095,1094);
    DENY(linked,&foreign,&trigger);
    DENY(trigger.ulCustomBits,GAM_C_CustBitAIUser1,0);
    DENY(macro,1,0);
    DENY(gcGlobAleat,1,0);
    DENY(g_ucNRule,2,1);
    DENY(ti.p_stCurrentComport,tc+2,tc+1);
    DENY(wi.p_stCurrentComport,wc+3,wc+5); /* already playing */
    DENY(wi.p_stCurrentComport,wc+1,wc+5); /* finishing */
    DENY(ta.ucNbEntriesUsed,1,0);
    DENY(wc[5].ucNbRules,2,1);
    DENY(wait[77].uParam.p_stEngObjValue,&foreign.obj,&ray.obj);
    DENY(wait[158].uParam.pComport,wc+1,wc+3);
    DENY(wait[4].uParam.lValue,27,28);
    DENY(wait[123].ucDepth,4,5);
    DENY(test[10].uParam.lValue,29,28);
    DENY(test[18].eType,8,0);
    DENY(test[23].ucDepth,1,0);
#undef DENY
    assert(!oso_bast_playback_compare(&foreign,test+5,test+8,12,7.5f,0));
    assert(!oso_bast_playback_compare(&trigger,test+4,test+8,12,7.5f,0));
    assert(!oso_bast_playback_compare(&trigger,test+5,test+9,12,7.5f,0));
    assert(!oso_bast_playback_compare(&trigger,test+5,test+8,MTH_C_InfinitPlus,7.5f,0));
    assert(!oso_bast_playback_compare(&trigger,test+5,test+8,12,8,0));
    /* A real proximity success used to bypass every network check. */
    authenticated=0;
    assert(!near_switch());
    seat=0; assert(near_switch()); seat=4; /* host/offline */
    assert(oso_bast_playback_compare(&foreign,test+5,test+8,2,7.5f,1));
    assert(oso_bast_playback_compare(&trigger,test+4,test+8,2,7.5f,1));
    authenticated=1;
    ambiguous=102; assert(!near_switch()); ambiguous=0;
    start=tick-20; assert(!near_switch()); start=tick;
    assert(admit() && !admit() && !near_switch());
    paired=++tick;
    start=tick; /* a rewritten start cannot mint another occurrence */
    assert(!admit() && !near_switch());
    token=0;
    authenticated=0;
    assert(!admit() && !near_switch());
    token=5000;
    start=5200;
    paired=tick=start+19;
    assert(!admit() && !near_switch()); /* new visit without matching MOVIE */
    authenticated=1;
    assert(near_switch() && !near_switch() && !admit());
    /* Miss all local comparisons while watching. After the host release,
     * a respawn in radius is still a native success but cannot start #102. */
    ++epoch;
    paired=tick=5600;
    token=0;
    authenticated=0;
    assert(!near_switch());
    assert(!trigger.ulCustomBits && key==1094 && radius==7.5f &&
           ti.p_stCurrentComport==tc+1 && wi.p_stCurrentComport==wc+5);
    puts("PASS Bast playback admission, timing, script guards and release");
    return 0;
}
