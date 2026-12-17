/* Synthetic host, no engine files or network. Run the temporary executable
 * produced by cc -std=c99 -Wall -Wextra -Werror campaign/test_temple_fight.c. */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct { int node; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } RuleTree;
typedef struct { RuleTree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    void *h_SuperObject;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,eInitFlagWhenDeadOrTaken;
    unsigned long ulCustomBits;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct Object {
    struct Object *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    void *hGlobalMatrix;
    Standard st;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstScriptAI script,*table;
    AI_tdstComport behavior[9];
    unsigned reflex;
} HIE_tdstSuperObject;
typedef struct {
    const char *level;
    long actor,family,model;
    int reflex;
    unsigned long from,to;
} OsoRule;
enum { GAM_C_Always=16, OI_WhenMapJustLoaded=3, OI_Always=1,
       OSO_ENCOUNTER_IDLE=0, OSO_FREE_PLAY=0 };
static HIE_tdstSuperObject root,inactive,global,level,boss,ice,hero[4],other;
static HIE_tdstSuperObject *gp_stDynamicWorld,*gp_stInactiveDynamicWorld;
static AI_tdstIntelligence *g_p_stIntelligence;
static AI_tdstNodeInterpret hit[16],clear[103],end[45];
static RuleTree drop[]={{hit}},fade[]={{NULL},{clear}},final[]={{end}};
static unsigned g_ucNRule,ucIsInSchedule,g_ucIsInMacro;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static struct {
    const char *szLevelName;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    void *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static unsigned long oso_outer,oso_final_group,owner[4],tick;
static uint64_t lease[4];
static unsigned roster,dead,fresh,word;
static int oso_count,oso_stage,oso_visit_started,guest,paused,scene,wiped,readable;
static OsoRule oso_rules[]={{"Water_20",23,13,16,0,8,3}};
static char rows[256],*oso_trace;
static void record(char *sink,const char *format,...)
{
    va_list args;
    size_t n=strlen(sink);
    int written;
    va_start(args,format);
    written=vsnprintf(sink+n,sizeof rows-n,format,args);
    va_end(args);
    assert(written>0 && (size_t)written<sizeof rows-n);
}
#define fprintf record
#define fflush(sink) ((void)(sink))
static const char *environment(const char *name)
{
    return !strcmp(name,"OSO_EXPECT_MAP") ? "Water_20" : NULL;
}
#define getenv environment
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static int oso_director_host(void) { return !guest; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_life_wiped(void) { return wiped; }
static int oso_encounter_waiting(void) { return 0; }
static int oso_encounter_kind(void) { return OSO_FREE_PLAY; }
static int oso_reconnecting(void) { return 0; }
static int oso_party_paused(void) { return paused; }
static int oso_control_sequence(void) { return scene; }
static int oso_scene_active(void) { return scene; }
static Standard *oso_std(HIE_tdstSuperObject *so) { return &so->st; }
static int oso_boss_identity(void *so) { return so==&boss; }
static HIE_tdstSuperObject *oso_credit_world(void) { return &global; }
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==36);
    *value=word;
    return readable;
}
static void *oso_player_actor(unsigned seat) { return roster&(1u<<(seat-1)) ? hero+seat-1 : NULL; }
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return lease[seat-1]; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return roster&~dead; }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned oso_fresh_clones(void) { return fresh; }
static int oso_reflex(void *p,unsigned id) { return ((HIE_tdstSuperObject *)p)->reflex==id; }

#include "oso_temple_fight.h"
#undef fprintf
#undef fflush
#define fight oso_temple_fight
#define frame_no g_stEngineStructure.stEngineTimer.ulTrameNumber

static void init(HIE_tdstSuperObject *so,long id,long family,long model,unsigned count)
{
    *so=(HIE_tdstSuperObject){0};
    so->st=(Standard){id-1,family,model,so,3,3,46,3,0};
    so->hGlobalMatrix=so;
    so->obj.h_Brain=&so->brain;
    so->brain.p_stMind=&so->mind;
    so->mind.p_stIntelligence=&so->ai;
    so->script=(AI_tdstScriptAI){so->behavior,count};
    so->table=&so->script;
    so->ai=(AI_tdstIntelligence){&so->table,so->behavior+1};
    so->reflex=4;
    so->hFatherDyn=&root;
    so->hNextBrotherDyn=root.hFirstElementDyn;
    root.hFirstElementDyn=so;
}

static void setup(void)
{
    unsigned i;
    root.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    gp_stDynamicWorld=&root;
    gp_stInactiveDynamicWorld=&inactive;
    g_stEngineStructure.g_hMainActor=hero;
    g_stEngineStructure.szLevelName="Water_20";
    oso_stage=oso_count=guest=paused=scene=wiped=oso_world_preview.active=0;
    oso_outer=oso_final_group=fresh=dead=0;
    oso_visit_started=readable=1;
    frame_no=1;
    tick=900;
    roster=3;
    word=0x40; /* Adjacent 1159 is unrelated. */
    for (i=0;i<4;++i) {
        init(hero+i,i ? 65536+i : 1,0,0,46);
        owner[i]=10+i;
        lease[i]=UINT64_C(0x100000001)+i;
    }
    init(&global,3,2,2,2);
    init(&level,13,2,12,5);
    init(&ice,38,10,22,6);
    ice.st.eInitFlagWhenDeadOrTaken=OI_Always;
    init(&boss,23,13,16,9);
    boss.behavior[1]=(AI_tdstComport){fade,2};
    boss.behavior[4]=(AI_tdstComport){final,1};
    ice.behavior[0]=(AI_tdstComport){drop,1};
    oso_temple_fight_visit();
}

static void edge(HIE_tdstSuperObject *so,unsigned from,unsigned to)
{
    OsoRule r={"Water_20",so->st.otObjectPersonalType+1,so->st.otObjectFamilyType,
               so->st.otObjectModelType,0,from,to};
    assert(to && to<=9);
    g_p_stIntelligence=&so->ai;
    g_ucNRule=1;
    if (so==&level || (so==&ice && from==2) || (so==&boss && from==4)) g_ucNRule=2;
    if (so==&boss && (to==4 || to==5)) g_ucNRule=3;
    so->ai.p_stCurrentComport=so->behavior+to-1;
    oso_temple_fight_edge(so,&r,so->script.ulNbComport);
}

static void control(void)
{
    OsoRule r={"Water_20",1,0,0,1,2,4};
    g_ucNRule=1;
    g_p_stIntelligence=&boss.ai;
    hero->ai.p_stCurrentComport=hero->behavior+1;
    hero->reflex=4;
    oso_temple_fight_edge(hero,&r,16);
}

static void pair(unsigned long seq)
{
    unsigned i;
    for (i=1;i<=4;++i)
        oso_temple_fight_sample(tick,i,100+i,seq);
    oso_temple_fight_snapshot(tick,0,boss.st.ucMiscFlags,ice.st.ucMiscFlags);
    oso_temple_fight_flush(tick,0);
    ++tick;
    ++frame_no;
}

static void intro(void)
{
    pair(1);
    edge(&level,1,3);
    pair(2);
    edge(&ice,2,6); /* Independently active adjacent sector. */
    edge(&boss,1,6);
    pair(3);
    edge(&boss,6,7);
    edge(&boss,7,8);
    pair(4);
    control();
    boss.st.ulCustomBits|=OSO_TEMPLE_OPEN;
    pair(5);
}

static void begin(void)
{
    edge(&boss,8,3);
    pair(6);
    edge(&boss,3,4);
    edge(&ice,6,1);
    pair(7);
}

static void contact(void)
{
    unsigned long before=boss.st.ulCustomBits;
    boss.st.ulCustomBits|=OSO_TEMPLE_CONTACT;
    g_ucNRule=1;
    g_p_stIntelligence=&ice.ai;
    oso_temple_fight_bit(&ice,&boss,hit+11,before,boss.st.ulCustomBits);
    edge(&ice,1,5);
}

static void defeat(void)
{
    unsigned long before;
    edge(&boss,4,3);
    edge(&boss,3,9); /* Body can react before the ice finishes settling. */
    pair(8);
    edge(&ice,5,3);
    edge(&boss,9,2);
    pair(9);
    ice.st.ucMiscFlags=40; /* Explicit DesactivateObject, not sector culling. */
    before=boss.st.ulCustomBits;
    boss.st.ulCustomBits&=~OSO_TEMPLE_CONTACT;
    g_ucNRule=2;
    g_p_stIntelligence=&boss.ai;
    oso_temple_fight_bit(&boss,&boss,clear+43,before,boss.st.ulCustomBits);
    pair(10);
    edge(&boss,2,5);
    pair(11);
}

static void write_key(void)
{
    oso_temple_fight_before(&boss,end+42,&global.mind,42,1157,1);
    word|=32;
    oso_temple_fight_written(&boss,end+42,1);
}

static void killed(void)
{
    boss.st.ucMiscFlags=43;
    oso_temple_fight_killed(&boss,end+44,&boss.obj);
    pair(12);
}

static void test_lifecycle(void)
{
    setup();
    oso_trace=rows;
    intro();
    assert(fight.cold && !fight.start);
    begin();
    assert(fight.start==6 && !fight.contact && !oso_outer);
    contact();
    defeat();
    assert(fight.contact==8 && fight.cleared && !fight.finish && !fight.kill);
    control();
    write_key();
    assert(fight.written && !fight.kill);
    killed();
    assert(fight.kill==12 && !fight.finish);
    root.hFirstElementDyn=&ice;
    inactive.hFirstElementDyn=&boss;
    boss.hFatherDyn=&inactive;
    boss.hNextBrotherDyn=NULL;
    pair(13);
    pair(13); /* Held sample, no new control. */
    hero[1].reflex=14;
    pair(15);
    hero[1].reflex=4;
    pair(16);
    paused=1;
    pair(17);
    paused=0;
    pair(18);
    assert(!fight.finish && !fight.invalid);
    pair(19);
    pair(20);
    assert(fight.finish==19 && boss.st.ucHitPoints==3 && word==0x60);
    assert(!oso_outer && !oso_stage && !oso_final_group && g_stEngineStructure.g_hMainActor==hero);
    oso_trace=NULL;
    assert(!strcmp(rows,"TEMPLE 6 BEGIN 1158 3\nTEMPLE 8 CONTACT 1158 3\n"
                        "TEMPLE 12 KEY 1158 3\nTEMPLE 12 DEACTIVATED 1158 3\n"
                        "TEMPLE 19 END 1158 3\n"));
}

static void test_cold_entry(void)
{
    int i;
    for (i=0;i<19;++i) {
        setup();
        switch (i) {
        case 0: guest=1; break;
        case 1: word|=32; oso_temple_fight_visit(); word&=~32u; break;
        case 2: readable=0; break;
        case 3: roster=2; break;
        case 4: dead=1; break;
        case 5: fresh=2; break;
        case 6: owner[1]=0; break;
        case 7: lease[1]=0; break;
        case 8: boss.script.ulNbComport=8; break;
        case 9: ice.st.otObjectModelType++; break;
        case 10: oso_count=1; oso_temple_fight_visit(); break;
        case 11: oso_world_preview.active=1; break;
        case 12: edge(&boss,1,6); break; /* No cold branch. */
        case 13: edge(&level,1,3); edge(&boss,1,7); break;
        case 14: oso_outer=9; break;
        case 15: frame_no=40; oso_temple_fight_visit(); break;
        case 16: boss.st.ulCustomBits=OSO_TEMPLE_CONTACT; break;
        case 17: boss.st.eInitFlagWhenDeadOrTaken=5; break;
        case 18: g_stEngineStructure.szLevelName="Water_10"; break;
        }
        intro();
        begin();
        assert(!fight.start);
    }
    setup();
    intro();
    hero->ai.p_stCurrentComport=hero->behavior;
    begin();
    assert(!fight.start);
    setup();
    intro();
    oso_temple_fight_reset();
    begin();
    assert(!fight.start);
}

static void test_terminal_rejections(void)
{
    int i;
    for (i=0;i<34;++i) {
        setup();
        intro();
        begin();
        assert(fight.start && !fight.invalid);
        switch (i) {
        case 0: edge(&ice,1,4); break;
        case 1: edge(&ice,1,5); break;
        case 2: edge(&boss,4,9); break;
        case 3: edge(&ice,6,1); break;
        case 4: ice.ai.p_stCurrentComport=ice.behavior+5; break;
        case 5: boss.st.ulCustomBits|=OSO_TEMPLE_CONTACT; break;
        case 6: drop->p_stNodeInterpret=clear; break;
        case 7: ice.brain.p_stMind=&other.mind; break;
        case 8: boss.st.ucMiscFlags=2; break;
        case 9: edge(&boss,4,3); edge(&boss,3,9); break;
        case 10: oso_temple_fight_bit(&boss,&boss,hit+11,0,OSO_TEMPLE_CONTACT); break;
        case 11: ice.st.h_SuperObject=&boss; break;
        }
        if (i!=12) contact();
        drop->p_stNodeInterpret=hit;
        if (i==13) {
            edge(&boss,4,3);
            edge(&boss,3,4);
        }
        if (i==14) fade[1].p_stNodeInterpret=hit;
        if (i==15) edge(&ice,5,4);
        defeat();
        fade[1].p_stNodeInterpret=clear;
        if (i!=16) control();
        switch (i) {
        case 17: word|=32; break;
        case 18: global.brain.p_stMind=&hero->mind; break;
        case 19: g_p_stIntelligence=&ice.ai; break;
        case 20: g_ucNRule=2; break;
        case 21: final->p_stNodeInterpret=clear; break;
        case 22: oso_temple_fight_before(&boss,end+42,&level.mind,42,1157,1); break;
        }
        if (i==23 || i==24) {
            oso_temple_fight_before(&boss,end+42,&global.mind,42,1157,1);
            word|=i==23 ? 32u : 33u;
            oso_temple_fight_written(&boss,end+42,i!=23);
        } else if (i==25) word|=32; /* No setter. */
        else write_key();
        final->p_stNodeInterpret=end;
        if (i==26) oso_temple_fight_killed(&boss,end+44,&boss.obj); /* Still active. */
        if (i==27) boss.st.ucMiscFlags=43; /* No kill callback. */
        else if (i==28) {
            boss.st.ucMiscFlags=43;
            oso_temple_fight_killed(&boss,end+43,&boss.obj);
        } else killed();
        if (i==29) word&=~32u;
        if (i==30) wiped=1;
        if (i==31) dead=3;
        if (i==32) boss.st.ucMiscFlags=46;
        if (i==33) readable=0;
        pair(15);
        pair(16);
        pair(17);
        assert(!fight.finish && fight.invalid);
    }
}

static void test_stale_evidence(void)
{
    int i;
    for (i=0;i<21;++i) {
        setup();
        intro();
        begin();
        contact();
        defeat();
        control();
        write_key();
        killed();
        assert(fight.kill && !fight.invalid);
        switch (i) {
        case 0: root.hFirstElementDyn=&ice; break;
        case 1: init(&other,23,13,16,9); break;
        case 2: boss.st.otObjectFamilyType++; break;
        case 3: gp_stDynamicWorld=&other; break;
        case 4: lease[1]+=UINT64_C(0x100000000); break;
        case 5: owner[0]++; break;
        case 6: roster=4; break;
        case 7: ++frame_no; break;
        case 8: ++tick; break;
        case 9: oso_temple_fight_snapshot(tick,1,43,40); break;
        case 10: oso_temple_fight_snapshot(tick,0,-1,40); break;
        case 11: oso_temple_fight_flush(tick,0); break;
        case 12: boss.ai.p_stCurrentComport=boss.behavior; break;
        case 13: boss.brain.p_stMind=&global.mind; break;
        case 14: oso_visit_started=0; break;
        case 15: root.hFirstElementDyn=&ice; fight.body.so=(void *)(uintptr_t)1; break;
        case 16: g_stEngineStructure.g_hMainActor=hero+1; break;
        case 17: roster=7; break;
        case 18: ice.st.ucMiscFlags=42; break;
        case 19: oso_temple_fight_snapshot(tick,0,43,-1); break;
        case 20: hero->st.h_SuperObject=&other; break;
        }
        if (i==9 || i==10 || i==11 || i==19) assert(fight.invalid);
        pair(13);
        pair(14);
        assert(fight.invalid && !fight.finish && !oso_outer);
    }
    setup();
    roster=9; /* Sparse P1/P4; only the original survivor can finish. */
    intro();
    begin();
    contact();
    defeat();
    control();
    write_key();
    killed();
    dead=1;
    pair(13);
    pair(14);
    assert(fight.survivors==8 && fight.finish==14);
}

int main(void)
{
    test_lifecycle();
    test_cold_entry();
    test_terminal_rejections();
    test_stale_evidence();
    puts("PASS Water_20 passive encounter, native contact, key, self-kill and control");
    return 0;
}
