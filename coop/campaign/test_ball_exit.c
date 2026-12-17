/* Standalone C11; add campaign to the include path. Reuse the direct fixture's
 * body, owner/lease and real relay-file parser. No process or game state. */
#define main original_direct_tests
#include "test_direct_teleport.c"
#undef main

typedef int AI_tdstGetSetParam;
static AI_tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
static int selected,accepted,requests,writes,hp_writes;
static void oso_ai_observe(void *actor,unsigned rule,const char *label,int seat)
{
    assert(actor==&gate);
    if (rule==1) { assert(!strcmp(label,"BALL_OWNER_SEAT")); selected=seat; }
    else { assert(rule==5 && !strcmp(label,"BALL_EXIT_SEAT")); accepted=seat; }
}
#define getenv env
#ifdef _MSC_VER
/* The direct fixture exports globals named ai, script, fresh, etc. */
#pragma warning(push)
#pragma warning(disable:4459)
#endif
#include "oso_ball_exit.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#undef getenv

static AI_tdstNodeInterpret boot[23],range_tree[37],routes[8][21];
static AI_tdstDsgVarInfo mic_fields[6];
static AI_tdstDsgVar mic={mic_fields,0,6},*mic_type=&mic;
static AI_tdstDsgMem mic_mem={&mic_type,initial,live};
static AI_tdstGetSetParam result;
static const char *names[]={"ski_60","mapmonde","learn_40","mine_10","ile_10","boat02","astro_10","astro_00"};
static const int keys[]={965,1005,1000,999,1001,1003,1004,1013};
enum { NORMAL, BAD_ORIGIN, BAD_D0, LOST_SAMPLE, BAD_D5, NO_CAMERA, NO_EDGE, BAD_RECIPIENT,
       BAD_READ, NO_READ, NO_SAVE, NO_ENTRY, BAD_ENTRY, NO_WRITE, FAILED_WRITE, FALSE_WRITE,
       OTHER_BIT, WRONG_MIND, WRONG_INDEX, WRONG_NEXT, WRONG_LITERAL, NO_AUTOSAVE, LATE_LOSS };
static int fault;

static void fixture(void)
{
    const unsigned size=sizeof(HIE_tdstSuperObject *);
    const unsigned offsets[]={0,size,size+10,size+9,size+8,size+4},types[]={9,7,2,2,2,7};
    unsigned i;
    HIE_tdstSuperObject *fixed_ray=heroes;
    float radius=6;
    /* Restore the shared fixture's STH layout before it initializes seats. */
    mind.p_stDsgMem=&memory;
    script.ulNbComport=6;
    one.p_stNodeInterpret=init;
    three.p_stNodeInterpret=entry;
    setup(0);
    oso_direct_reset();
    oso_ball_reset();
    selected=accepted=requests=writes=hp_writes=fault=0;
    p=&oso_ball_profile;
    expected_map=g_stEngineStructure.szLevelName="Ball";
    personal="MIC_FinDeMap";
    gate.st.otObjectPersonalType=15;
    gate.st.otObjectFamilyType=10;
    gate.st.otObjectModelType=15;
    forest_cells[31]=0x80000081u;
    script.ulNbComport=3;
    one.p_stNodeInterpret=boot;
    three.p_stNodeInterpret=range_tree;
    behaviors[1].ucNbRules=8;
    mind.p_stDsgMem=&mic_mem;
    mic.ulSize=size+11;
    for (i=0;i<6;i++) mic_fields[i]=(AI_tdstDsgVarInfo){offsets[i],types[i],0};
    memset(initial,0,sizeof initial);
    memcpy(initial,&fixed_ray,size);
    memcpy(initial+size,&radius,4);
    initial[size+8]=1; initial[size+9]=12; ((unsigned char *)initial)[size+10]=225;
    memcpy(live,initial,sizeof live);
    TREE(boot,oso_ball_init);
    TREE(range_tree,oso_ball_range);
    TREE(routes[0],oso_ball_save);
    for (i=0;i<8;i++) {
        AI_tdstNodeInterpret *n=routes[i]+(i ? 0 : 7);
        two[i].p_stNodeInterpret=routes[i];
        TREE(n,oso_ball_select);
        n[3].uParam.lValue=oso_ball_selectors[i];
        n[9].uParam.lValue=keys[i];
        n[12].uParam.szString=names[i];
    }
    ai.p_stCurrentComport=behaviors;
    ai.p_stPrevComport=behaviors;
    positions[1].x=2;
}

static void change(unsigned index)
{
    ai.p_stPrevComport=ai.p_stCurrentComport;
    ai.p_stCurrentComport=behaviors+index;
}

/* Miniature native dispatcher. Only this fixture writes d5, camera bit, HP,
 * exit bytes and the World cell. Inject misses between the pre/post hooks. */
static AI_tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n,AI_tdstGetSetParam *value)
{
    HIE_tdstSuperObject *target;
    float d;
    MTH3D_tdstVector delta;
    tdstEngineObject *recipient,*source;
    Std *st;
    unsigned hp,offset;
    int ok;
    const unsigned size=sizeof target;
    (void)value;
    assert(actor==&gate);
    if (n==boot) { change(2); return n+22; }
    assert(oso_ball_running);
#define STEP(index) do { if (!oso_ball_step(actor,n+(index))) return n; } while (0)
    STEP(0);
    if (n==range_tree) {
        memcpy(&target,live,size);
        target=oso_ball_target(actor,fault==BAD_ORIGIN ? &global : actor,
                               fault==BAD_D0 ? &camera : target,n+4);
        if (!target) return n;
        MTH3D_M_vSubVector(&delta,target->hGlobalMatrix,actor->hGlobalMatrix);
        d=sqrtf(MTH3D_M_xSqrVector(&delta));
        if (fault!=LOST_SAMPLE) oso_ball_sample(actor,actor,target,n+4,d);
        if (fault==BAD_D5) d+=0.5f;
        memcpy(live+size+4,&d,4);
        STEP(4);
        if (d>=6) { STEP(17); STEP(21); STEP(25); return n+36; }
        STEP(9);
        if (fault!=NO_CAMERA) camera.st.ulCustomBits|=1ul<<16;
        STEP(14);
        if (fault!=NO_EDGE) change(1);
        return n+16;
    }
    if (n==routes[0]) {
        recipient=oso_ball_ref(actor,n+1,n[1].uParam.p_stEngObjValue);
        source=oso_ball_ref(actor,n+3,n[3].uParam.p_stEngObjValue);
        st=oso_std(oso_ball.who.hero);
        assert(source==&oso_ball.who.hero->obj && recipient==source);
        hp=st->ucHitPoints;
        if (fault==BAD_READ) hp++;
        if (fault!=NO_READ) oso_ball_read(actor,n+4,source,hp);
        if (fault==BAD_RECIPIENT) recipient=&heroes->obj;
        if (oso_ball_hp(actor,n+4,recipient,hp) && fault!=NO_SAVE) {
            ++hp_writes;
            st->ucSaveHitPoints=hp;
            oso_ball_saved(actor,n+4,recipient,hp);
        }
        STEP(4);
        if (fault!=NO_ENTRY) {
            g_stEngineStructure.ucPreviousLevel=(unsigned char)live[size+9];
            g_stEngineStructure.ucExitIdToQuitPrevLevel=fault==BAD_ENTRY ? 0 : (unsigned char)live[size+8];
            oso_ball_entry(actor,n+7);
        }
        STEP(7);
    }
    offset=n==routes[0] ? 7 : 0;
    if ((unsigned char)live[size+10]!=n[offset+3].uParam.lValue) return n+offset+13;
    assert(n==routes[4]);
    STEP(5);
    if (fault!=NO_WRITE) {
        ok=oso_ball_unlock(actor,n+11,fault==WRONG_MIND ? &mind : &world_mind,
                           42,fault==WRONG_INDEX ? 999 : (unsigned long)n[9].uParam.lValue-1,1);
        if (ok>0) {
            if (fault!=FAILED_WRITE && fault!=FALSE_WRITE) {
                ++writes;
                forest_cells[31]|=0x100u;
                if (fault==OTHER_BIT) forest_cells[31]^=4u;
            }
            oso_ball_written(fault!=FAILED_WRITE);
        }
    }
    STEP(11);
    if (fault==LATE_LOSS) ++connections[1];
    {
        char same[]="ile_10";
        requests+=oso_ball_allow(actor,n+(fault==WRONG_NEXT ? 12 : 13),fault!=NO_AUTOSAVE,
                                 fault==WRONG_LITERAL ? same : n[12].uParam.szString);
        assert(!oso_ball_allow(actor,n+13,1,n[12].uParam.szString));
    }
    return n+13;
#undef STEP
}

static int run(unsigned rule,AI_tdstNodeInterpret *node)
{
    g_ucNRule=rule;
    return oso_ball_rule(&gate,&ai,node,&result,1);
}
static void start_ball(void)
{
    fixture();
    assert(run(1,boot)==1 && oso_ball.who.stage==3);
    g_stEngineStructure.stEngineTimer.ulTrameNumber++;
}
static int finish(void)
{
    unsigned i;
    for (i=0;i<5;i++) if (run(i+1,routes[i])!=1) break;
    return requests;
}
static void win(int seat)
{
    unsigned i;
    assert(run(1,range_tree)==1 && selected==seat);
    assert(finish()==1 && accepted==seat && writes==1 && hp_writes==1);
    for (i=0;i<4;i++) assert(heroes[i].st.ucSaveHitPoints==
                              (i+1==(unsigned)seat ? heroes[i].st.ucHitPoints : 1u));
    assert(forest_cells[31]==0x80000181u && oso_ball_pair() && !oso_ball_running);
    assert(!memcmp(initial,live,sizeof(void *)+4) && g_stEngineStructure.g_hMainActor==heroes);
    assert(routes[0][1].uParam.p_stEngObjValue==&heroes->obj &&
           routes[0][3].uParam.p_stEngObjValue==&heroes->obj);
    assert(!oso_ball_allow(&gate,routes[4]+13,1,names[4]));
}
static void positive(void)
{
    start_ball(); positions[0].x=5.99f; positions[2].x=0; win(1);
    start_ball(); positions[3].x=0; heroes[1].st.ucHitPoints=3; win(2);
    start_ball(); positions[0].x=positions[2].x=0; active=5; dead=1; win(3);
    start_ball(); active=8; bound[0]=NULL; identities[0]=0;
    positions[3].x=0; forest_cells[31]|=0x100u; win(4);
    start_ball(); active=2; positions[0].x=0; positions[1].x=6;
    assert(run(1,range_tree)<0 && !selected && !camera.st.ulCustomBits);
    g_stEngineStructure.stEngineTimer.ulTrameNumber++;
    positions[1].x=5; win(2);
    start_ball(); positions[1]=(MTH3D_tdstVector){0,0,6};
    assert(run(1,range_tree)==1 && !selected && !camera.st.ulCustomBits);
    positions[1].z=5; win(2);
}
static void negative(void)
{
    int i;
    HIE_tdstSuperObject duplicate;
    for (i=BAD_ORIGIN;i<=LATE_LOSS;i++) {
        start_ball(); fault=i;
        if (i==NO_SAVE) heroes[1].st.ucSaveHitPoints=heroes[1].st.ucHitPoints;
        if (i==NO_ENTRY) { g_stEngineStructure.ucPreviousLevel=12; g_stEngineStructure.ucExitIdToQuitPrevLevel=1; }
        if (i==NO_WRITE || i==FAILED_WRITE) forest_cells[31]|=0x100u;
        run(1,range_tree);
        assert(!finish() && !accepted);
        if (i<=NO_SAVE) assert(!hp_writes);
        if (i<=NO_WRITE || i==WRONG_MIND || i==WRONG_INDEX) assert(!writes);
    }
#define MISS(edit) do { start_ball(); edit; run(1,range_tree); \
    assert(!selected && !finish() && !hp_writes && !writes); } while (0)
    MISS(dead=2); MISS(combat=1); MISS(active=1); MISS(fresh=2); MISS(terminal=2);
    MISS(identities[1]=0); MISS(connections[1]=0); MISS(leases[1]=0);
    MISS(heroes[1].st.ucHitPoints=0); MISS(heroes[1].st.ucHitPoints=13);
    MISS(heroes[1].st.ucMiscFlags=4); MISS(positions[1].x=NAN);
    MISS(positions[1].z=6); MISS(positions[1].x=6);
    MISS(hero_mem[1].p_cDsgMemBuffer=vars[0]); MISS(identities[2]=identities[1]);
    MISS(duplicate=gate; global.hNextBrotherDyn=&duplicate);
    MISS(g_stEngineStructure.h_StdCamCaracter=NULL);
    MISS(g_stEngineStructure.h_StdCamCaracter=&global);
    MISS(duplicate=camera; global.hNextBrotherDyn=&duplicate);
    MISS(gate.st.otObjectFamilyType++); MISS(personal="MIC_FinDeMap_Normale");
    MISS(gate.st.ulCustomBits|=GAM_C_CustBitNoAI); MISS(expected_map="Astro_00");
    MISS(registered=0); MISS(oso_world_preview.active=1); MISS(g_ucIsInMacro=1);
    MISS(range_tree[3].uParam.lValue=1); MISS(range_tree[10].uParam.p_stEngObjValue=&global.obj);
    MISS(initial[0]^=1); MISS(live[0]^=1); MISS(live[sizeof(void *)+10]=125);
    MISS(initial[sizeof(void *)+9]=11); MISS(mic_fields[5].eSaveType=128);
    MISS(routes[0][3].uParam.p_stEngObjValue=&gate.obj); MISS(routes[3][3].uParam.lValue=225);
    MISS(routes[4][9].uParam.lValue=999); MISS(routes[4][12].uParam.szString="mine_10");
#undef MISS
#define LOST(edit) do { start_ball(); assert(run(1,range_tree)==1 && selected==2); edit; \
    assert(!finish() && !writes); } while (0)
    LOST(active=1; positions[0].x=0); LOST(dead=2); LOST(terminal=2);
    LOST(leases[1]+=UINT64_C(0x100000000)); LOST(identities[1]++); LOST(connections[1]++);
    LOST(positions[1].x=6); LOST(g_stEngineStructure.g_hNextMainActor=&gate);
    LOST(g_stEngineStructure.stEngineTimer.ulTrameNumber++); LOST(paused=1);
    LOST(oso_ball_reset()); LOST(gp_stDynamicWorld=NULL);
#undef LOST
    start_ball(); assert(run(1,range_tree)==1 && run(1,routes[0])==1);
    heroes[1].st.ucSaveHitPoints=1;
    assert(run(2,routes[1])<0 && !writes);
    start_ball(); assert(run(1,range_tree)==1 && run(5,routes[4])<0 && !writes);
    start_ball(); assert(oso_ball_rule(&gate,&ai,range_tree,&result,0)<0);
    assert(!oso_ball_allow(&gate,routes[3]+13,1,"mine_10"));
    assert(!oso_ball_allow(&camera,routes[4]+13,1,"ile_10"));
    assert(oso_ball_unlock(&gate,NULL,&world_mind,42,1000,1)<0);
    assert(oso_ball_unlock(&camera,NULL,&world_mind,42,1001,1)==0);
    fixture(); client=1;
    assert(!run(1,boot) && oso_ball_allow(&gate,NULL,1,"ile_10"));
    client=0; g_stEngineStructure.szLevelName="Astro_00";
    assert(!run(1,boot) && oso_ball_allow(&gate,NULL,1,"astro_10"));
    assert(oso_ball_hp(&gate,NULL,&gate.obj,2) && oso_ball_unlock(&gate,NULL,NULL,42,1000,1)==0);
}
int main(void)
{
    positive();
    negative();
    puts("PASS Ball departure: four seats, native HP/entry, real write receipt, rejection matrix");
    return 0;
}
