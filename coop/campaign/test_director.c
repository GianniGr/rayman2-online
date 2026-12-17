/* Synthetic controller edges and sparse party. Build with
 * cc -std=c99 -Wall campaign/test_director.c -o test_director */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define OSO_DIRECTOR_TEST
enum { E_EM_ModePlaying = 1, E_EM_ModeChangeLevel = 2, OSO_SCRIPTED_PART = 1, OSO_BOSS_FIGHT = 2 };
typedef struct { float xX, xY, xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector *hGlobalMatrix; void *hFatherDyn; } HIE_tdstSuperObject;
typedef struct { long otObjectPersonalType, otObjectFamilyType, otObjectModelType;
                 unsigned ucHitPoints, ucHitPointsMax, ucMiscFlags; } Std;
enum { GAM_C_Active = 4, GAM_C_DesactivateAtAll = 1 };
typedef Std *MS_tdxHandleToStandardGame;
typedef struct { int dummy; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
static HIE_tdstSuperObject heroes[4];
static struct {
    int eEngineMode;
    char szLevelName[16];
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure = {1, "Fixture", {1}, heroes};
static Std controller = {6, 8, 9};
static int oso_boss_identity(void *actor) { return actor==&controller; }
static int world, seat, moves, starts, ends;
static void *gp_stDynamicWorld = &world;
static unsigned roster = 14;
static unsigned long active, scene;
typedef struct { int linked; } DNM_tdstDynamics;
typedef struct { MTH3D_tdstVector pos; void *sector; } OsoStand;
static DNM_tdstDynamics dynamics[4];
static int floor_ok, wrong_sector, releases;
#define DNM_M_bDynamicsIsComplexSize(p) 1
#define DNM_M_hDynamicsGetPlatformSO(p) ((p)->linked)
#define DNM_M_bDynamicsIsLockPlatform(p) 0
#define SECT_fn_hResearchInWhatSectorIAm(root,pos) (wrong_sector ? NULL : &world)
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *p) { return dynamics+(p-heroes); }
static int oso_life_floor(HIE_tdstSuperObject *p, OsoStand *stand)
{
    stand->pos=*p->hGlobalMatrix;
    stand->sector=&world;
    return floor_ok;
}
static int oso_return_to_support(HIE_tdstSuperObject *p, const OsoStand *stand)
{
    assert(p==heroes+1 && stand->sector==&world && stand->pos.xX==3);
    releases++;
    p->hFatherDyn=gp_stDynamicWorld;
    oso_life_dyn(p)->linked=0;
    return 1;
}
static int hero_locked;
static const char *movie_model = "Old_thx";
static const char *expected_map;
static int wrong_hub_label;
static int oso_reflex(void *actor, unsigned id)
{
    return actor == heroes && hero_locked && id == 14;
}
static void oso_type_label(char *label, long id, int model)
{
    if (!strcmp(g_stEngineStructure.szLevelName,"Mapmonde")) {
        if (id==(model ? 14 : 9)) { strcpy(label,model ? "YAM_Lums" : "Lums"); return; }
        if (id==(model ? 12 : 11) && !wrong_hub_label) {
            strcpy(label,model ? "YAM_Pastille" : "pastille");
            return;
        }
    }
    strcpy(label,model ? (id==39 ? "SDZ_FinLearn10" : movie_model) :
           id == 8 || id==16 || id==20 ? "Gen_Cinematique" : id==13 ? "World" : "Other");
}
static const char *test_env(const char *key)
{
    if (!strcmp(key,"OSO_HUB_GUARD_LOG")) return NULL;
    if (!strcmp(key,"OSO_EXPECT_MAP")) return expected_map ? expected_map : g_stEngineStructure.szLevelName;
    if (!strcmp(key,"OSO_TICK_BASE")) return "211";
    return "1";
}
#define getenv test_env
#define HIE_fn_hGetSuperObjectGlobalMatrix(x) ((x)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(x) (x)
static int oso_seat(void) { return seat; }
static unsigned long approved;
int oso_campaign_page_vote(unsigned long token) { return token && token==approved; }
static Std hero_data[4];
static Std *oso_std(HIE_tdstSuperObject *so)
{
    unsigned i;
    for (i=0;i<4;i++) if (so==heroes+i) return hero_data+i;
    return so ? &controller : NULL;
}
static unsigned oso_active_roster(void) { return roster; }
static unsigned fighters=15;
static unsigned oso_combat_roster(void) { return roster & fighters; }
static unsigned long owners[4]={1,2,3,4};
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static int dead=4;
static int oso_dead_mask(void) { return dead; }
static unsigned terminal[4];
static unsigned oso_hero_terminal(void *p) { return terminal[(HIE_tdstSuperObject *)p-heroes]; }
static int oso_life_wiped(void) { return 0; }
static int GAM_g_bEngineFrozen, GAM_g_bInGameMenu, paused, reconnecting;
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_coord(float x) { return x >= -10000 && x <= 10000; }
static void *oso_player_actor(int i)
{
    assert(i >= 1 && i <= 4);
    return roster & (1u << (i-1)) ? &heroes[i-1] : NULL;
}
static int oso_view_place(HIE_tdstSuperObject *p, const float xyz[3])
{
    assert(xyz[0] == 3 && xyz[1] == 4 && xyz[2] == 5);
    moves |= 1 << (p - heroes);
    return 1;
}
static int oso_encounter_begin(int kind, unsigned long id)
{
    assert((kind == OSO_BOSS_FIGHT || kind == OSO_SCRIPTED_PART) && !active && id);
    ++starts;
    active = id;
    return 1;
}
static int oso_encounter_finish(int kind, unsigned long id)
{
    assert((kind == OSO_BOSS_FIGHT || kind == OSO_SCRIPTED_PART) && id && id == active);
    ++ends;
    active = 0;
    return 1;
}
static int oso_scene_begin(unsigned long id) { scene = id; return 1; }
static int oso_scene_finish(unsigned long id)
{
    assert(id && scene == id);
    scene = 0;
    return 1;
}
static unsigned hub_cells[45];
static int cells_available;
int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index<45 && value);
    if (!cells_available) return 0;
    *value=hub_cells[index];
    return 1;
}
#include "oso_director.h"

static void test_hub_request(void)
{
    AI_tdstComport states[3]={{0}};
    AI_tdstScriptAI table={states,3}, *ptr=&table;
    AI_tdstIntelligence ai={&ptr,states+2};
    MTH3D_tdstVector *pos=heroes[0].hGlobalMatrix;
    HIE_tdstSuperObject marker={pos}, other={pos};
    Std saved=controller;
    int i;
    strcpy(g_stEngineStructure.szLevelName,"Mapmonde");
    oso_ready=1;
    dead=0;
    roster=15;
    controller=(Std){13,11,12,0,0,110};
    for (i=0;i<4;i++) hero_data[i]=(Std){i ? 65535+i : 34,9,14,0,0,i ? 126 : 110};
    assert(!oso_allow_map_request(&marker));
    oso_director_change(&marker,0,&ai,states+1);
    assert(!oso_campaign_live(1) && !oso_campaign_survivors());
    hub_cells[29]=0x80000000u; /* 960 unlocks marker 13 only. */
    assert(!oso_allow_map_request(&marker));
    cells_available=1;
    assert(!oso_allow_map_request(&marker));
    hub_cells[30]=1;
    assert(oso_allow_map_request(&marker) && !oso_allow_map_request(&other));
    assert(!oso_allow_map_request(heroes) && !oso_allow_map_request(heroes+1));
    for (i=0;i<4;i++) {
        roster=1u<<i;
        assert(oso_allow_map_request(&marker));
        dead=roster;
        assert(!oso_allow_map_request(&marker));
        dead=0;
    }
    /* A sparse P4 can own the first allocated clone. A retained reservation
       or a replacement occupying the same address cannot inherit the edge. */
    hero_data[3].otObjectPersonalType=65536;
    roster=0;
    assert(!oso_allow_map_request(&marker));
    roster=8;
    reconnecting=1;
    assert(!oso_allow_map_request(&marker));
    reconnecting=0;
    assert(oso_allow_map_request(&marker));
    owners[3]=0;
    assert(!oso_allow_map_request(&marker));
    owners[3]=9;
    assert(!oso_allow_map_request(&marker));
    oso_director_change(&marker,0,&ai,states+1);
    assert(oso_allow_map_request(&marker));
    fighters=7;
    assert(!oso_allow_map_request(&marker));
    fighters=15;
    terminal[3]=22;
    assert(!oso_allow_map_request(&marker));
    terminal[3]=0;
    heroes[3].hGlobalMatrix=NULL;
    assert(!oso_allow_map_request(&marker));
    heroes[3].hGlobalMatrix=pos;
    hero_data[3].ucMiscFlags|=GAM_C_DesactivateAtAll;
    assert(!oso_allow_map_request(&marker));
    hero_data[3].ucMiscFlags=0;
    assert(!oso_allow_map_request(&marker));
    hero_data[3].ucMiscFlags=126;
    hero_data[3].ucHitPointsMax=12;
    assert(!oso_allow_map_request(&marker));
    hero_data[3]=(Std){33,12,13,0,0,110}; /* animated controller, not a cursor */
    assert(!oso_allow_map_request(&marker));
    hero_data[3]=(Std){65539,9,14,0,0,126};
    assert(!oso_allow_map_request(&marker));
    hero_data[3].otObjectPersonalType=65536;
    expected_map="Learn_10";
    assert(!oso_allow_map_request(&marker));
    expected_map=NULL;
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    assert(!oso_allow_map_request(&marker));
    g_stEngineStructure.eEngineMode=0;
    assert(!oso_allow_map_request(&marker));
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    assert(oso_allow_map_request(&marker));
    wrong_hub_label=1;
    assert(!oso_allow_map_request(&marker));
    wrong_hub_label=0;
    assert(!oso_allow_map_request(&marker)); /* stale binding */
    controller.otObjectPersonalType=32;
    oso_director_change(&marker,0,&ai,states+1);
    assert(!oso_allow_map_request(&marker)); /* unlinked marker 33 */
    controller.otObjectPersonalType=80;
    oso_director_change(&marker,0,&ai,states+1);
    hub_cells[31]=1u<<12; /* 1005, not 1007 */
    assert(!oso_allow_map_request(&marker));
    hub_cells[31]=1u<<14;
    assert(oso_allow_map_request(&marker));
    controller.otObjectPersonalType=12;
    oso_director_change(&other,0,&ai,states+1);
    assert(oso_allow_map_request(&other) && !oso_allow_map_request(&marker));
    hub_cells[29]=0;
    assert(!oso_allow_map_request(&other));
    hub_cells[29]=0x80000000u;
    ai.p_stCurrentComport=states+1;
    oso_director_change(&other,0,&ai,states+2);
    assert(!oso_allow_map_request(&other));
    ai.p_stCurrentComport=states+2;
    oso_director_change(&other,0,&ai,states+1);
    oso_director_reset();
    assert(!oso_allow_map_request(&other));
    owners[3]=4;
    dead=4;
    roster=14;
    controller=saved;
    for (i=0;i<4;i++) hero_data[i]=(Std){0,0,0,12,12,GAM_C_Active};
    strcpy(g_stEngineStructure.szLevelName,"Fixture");
}

static void hub_change(HIE_tdstSuperObject *actor,long id,unsigned count,unsigned from,unsigned to)
{
    static AI_tdstComport states[16];
    AI_tdstScriptAI table={states,count}, *ptr=&table;
    AI_tdstIntelligence ai={&ptr,states+to-1};
    controller=(Std){id-1,id==73 ? 26 : id==64 ? 27 : 20,
                     id==73 ? 39 : id==64 ? 36 : (id==58 || id==70) ? 28 : 29};
    oso_director_change(actor,id==1,&ai,states+from-1);
}

int main(void)
{
    FILE *f = tmpfile();
    AI_tdstComport states[6] = {{0}};
    AI_tdstScriptAI table = {states,6}, *ptr = &table;
    AI_tdstIntelligence ai = {&ptr,states+1};
    MTH3D_tdstVector pos = {3,4,5};
    unsigned long token;
    int i;
    assert(f);
    for (i=0;i<4;i++) {
        hero_data[i]=(Std){0,0,0,12,12,GAM_C_Active};
        heroes[i].hGlobalMatrix=&pos;
    }
    assert(!oso_player_actor(1) && g_stEngineStructure.g_hMainActor == heroes);
    assert(!oso_allow_map_request(heroes)); /* vacant */
    assert(oso_allow_map_request(heroes+1));
    assert(!oso_allow_map_request(heroes+2)); /* dead */
    assert(oso_allow_map_request(heroes+3));
    assert(oso_allow_map_request(&controller));
    assert(!oso_allow_map_request(NULL));
    roster=8;
    assert(!oso_allow_map_request(heroes+1)); /* disconnected clone */
    assert(oso_allow_map_request(&controller));
    hero_data[3].ucHitPoints=0;
    assert(!oso_allow_map_request(heroes+3) && !oso_allow_map_request(&controller));
    hero_data[3].ucHitPoints=12;
    hero_data[3].ucMiscFlags|=GAM_C_DesactivateAtAll;
    assert(!oso_allow_map_request(heroes+3) && !oso_allow_map_request(&controller));
    hero_data[3].ucMiscFlags=GAM_C_Active;
    roster=15;
    assert(oso_allow_map_request(heroes));
    terminal[0]=22;
    terminal[1]=44;
    assert(!oso_allow_map_request(heroes) && !oso_allow_map_request(heroes+1));
    assert(oso_allow_map_request(heroes+3) && oso_allow_map_request(&controller));
    terminal[3]=45;
    assert(!oso_allow_map_request(heroes+3) && !oso_allow_map_request(&controller));
    assert(oso_campaign_deaths()==4); /* still waiting for the real death events */
    memset(terminal,0,sizeof terminal);
    roster=14;
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    assert(!oso_allow_map_request(heroes+3) && !oso_allow_map_request(&controller));
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    {
        /* Synthetic non-hero IDs, not an eligibility profile. A reserved
           owner and an identical clone ID do not prove pointer equality. */
        FILE *log=tmpfile();
        char line[256];
        Std saved=hero_data[1];
        assert(log);
        strcpy(g_stEngineStructure.szLevelName,"Mapmonde");
        hero_data[1]=hero_data[3]=(Std){40,8,9,0,0,GAM_C_Active};
        assert(!oso_hub_guard_log() && !oso_allow_map_request(&controller));
        oso_hub_guard_actor(log,1,oso_player_actor(1),heroes+3);
        oso_hub_guard_actor(log,2,oso_player_actor(2),heroes+3);
        oso_hub_guard_actor(log,4,oso_player_actor(4),heroes+3);
        rewind(log);
        assert(fgets(line,sizeof line,log) && strstr(line,"seat=1 owner=1 bound=0 main=0 caller=0"));
        assert(fgets(line,sizeof line,log) && strstr(line,"caller=0 id=41") && strstr(line,"hp=0/0"));
        assert(fgets(line,sizeof line,log) && strstr(line,"caller=1 id=41") && strstr(line,"hp=0/0"));
        fclose(log);
        hero_data[1]=hero_data[3]=saved;
        strcpy(g_stEngineStructure.szLevelName,"Fixture");
    }
    test_hub_request();
    fputs("Fixture 7 8 9 0 1 2 BOSS 5\n"
          "Fixture 7 8 9 0 2 3 PHASE 5\n"
          "Fixture 7 8 9 0 3 4 SCENE 6\n"
          "Fixture 7 8 9 0 4 5 END_SCENE 6\n"
          "Fixture 7 8 9 0 5 6 END_BOSS 5\n"
          "Fixture 7 8 9 0 6 1 FINALE 5\n",f);
    rewind(f);
    oso_trace = tmpfile();
    assert(oso_trace);
    oso_ready = 1;
    oso_count = oso_read_rules(f);
    assert(oso_count == 6);
    {
        char line[128];
        oso_ai_log=tmpfile();
        assert(oso_ai_log);
        assert(!oso_watch_parse(NULL) && !oso_watch_parse(""));
        assert(!oso_watch_parse("0") && !oso_watch_parse("65537"));
        assert(!oso_watch_parse("pool,1") && !oso_watch_parse("1,1"));
        assert(!oso_watch_parse("1,") && !oso_watch_parse("1,,2"));
        assert(!oso_watch_parse("1, 2") && !oso_watch_parse("1,2,3,4,5,6,7,8,9"));
        assert(oso_watch_parse("65536")==65536);
        oso_ai_watch=oso_watch_parse("7");
        oso_ai_observe(&controller,1,"eCond_Equal",1); /* before VISIT */
        oso_director_visit();
        oso_ai_watch=8;
        oso_ai_observe(&controller,1,"eCond_Equal",1);
        oso_ai_observe(&controller,2,"eProc_ChangeMapNoAutosave",-1);
        oso_ai_watch=7;
        oso_ai_observe(&controller,3,"eCond_Equal",0);
        oso_ai_watch=oso_watch_parse("21,7,48");
        assert(oso_ai_watch==-2 && oso_watch_actor(21) && oso_watch_actor(48));
        assert(!oso_watch_actor(47) && !oso_watch_actor(8));
        oso_ai_observe(&controller,5,"eCond_Equal",1);
        oso_ai_watch=oso_watch_parse("pool");
        oso_ai_observe(&controller,3,"eCond_Equal",0);
        controller.otObjectPersonalType=65536;
        oso_ai_observe(&controller,4,"eKeyWord_MainActor",-1);
        controller.otObjectPersonalType=66560;
        oso_ai_observe(&controller,4,"eKeyWord_MainActor",-1);
        controller.otObjectPersonalType=6;
        rewind(oso_ai_log);
        assert(fgets(line,sizeof line,oso_ai_log) && !strcmp(line,"Fixture 1 7 2 eProc_ChangeMapNoAutosave -1\n"));
        assert(fgets(line,sizeof line,oso_ai_log) && !strcmp(line,"Fixture 1 7 3 eCond_Equal 0\n"));
        assert(fgets(line,sizeof line,oso_ai_log) && !strcmp(line,"Fixture 1 7 5 eCond_Equal 1\n"));
        assert(fgets(line,sizeof line,oso_ai_log) && !strcmp(line,"Fixture 1 65537 4 eKeyWord_MainActor -1\n"));
        assert(!fgets(line,sizeof line,oso_ai_log));
        fclose(oso_ai_log);
        oso_ai_log=NULL;
        oso_ai_watch=0;
    }
    oso_dispatch(&oso_rules[5]);
    assert(!oso_campaign_final_group());
    seat = 2;
    oso_director_change(&controller,0,&ai,states);
    assert(!active);
    seat = 0;
    oso_director_change(heroes+1,0,&ai,states);
    assert(!active); /* Clone with the controller's identity must be ignored. */
    oso_director_change(&controller,1,&ai,states);
    assert(!active);
    oso_director_change(&controller,0,&ai,states);
    token = active;
    assert(token == 212 && starts == 1);
    for (i=2; i<=5; ++i) {
        ai.p_stCurrentComport = states+i;
        oso_director_change(&controller,0,&ai,states+i-1);
        assert(!!scene == (i == 3));
        assert(oso_control_sequence() == (i == 3));
        if (i < 5) assert(active == token && !ends);
    }
    assert(active && !ends && oso_stage==OSO_ENCOUNTER_ENDING && oso_phase_count==1);
    oso_dispatch(&oso_rules[1]); /* stale phase cannot change a terminal */
    assert(oso_phase_count==1);
    assert(!oso_campaign_final_group());
    ai.p_stCurrentComport = states;
    oso_director_change(&controller,0,&ai,states+5);
    assert(oso_pending_finale && !oso_campaign_final_group());
    {
        int *holds[]={&GAM_g_bEngineFrozen,&GAM_g_bInGameMenu,&paused,&reconnecting};
        for (i=0;i<4;i++) {
            *holds[i]=1;
            oso_director_flush();
            assert(active==token && !ends && oso_pending_finale && !oso_campaign_final_group());
            *holds[i]=0;
        }
        hero_data[1].ucMiscFlags=0;
        heroes[3].hGlobalMatrix=NULL;
        oso_director_flush();
        assert(active==token && !ends && oso_pending_finale && !oso_campaign_final_group());
        assert(oso_campaign_survivors()==10 && !oso_campaign_live(1));
        heroes[3].hGlobalMatrix=&pos;
        assert(oso_campaign_live(1)==8);
        hero_data[1].ucMiscFlags=GAM_C_Active;
    }
    oso_director_flush();
    assert(!active && ends==1 && starts==1 && oso_stage==OSO_ENCOUNTER_RELEASED);
    assert(oso_campaign_final_group() == 5 && oso_control_sequence() < 0);
    oso_cancel_finale();
    oso_dispatch(&oso_rules[5]);
    assert(!oso_campaign_final_group()); /* Wipe invalidates the terminal pair. */
    for (i=0; i<4; ++i) heroes[i].hFatherDyn = gp_stDynamicWorld;
    heroes[0].hGlobalMatrix = &pos;
    oso_submap_arrived(heroes);
    pos.xX = 0;
    assert(!moves);
    oso_director_flush();
    assert(moves == 10);
    moves = 0;
    terminal[1]=22;
    pos.xX=3;
    oso_submap_arrived(heroes);
    oso_director_flush();
    assert(moves==8);
    terminal[1]=0;
    moves=0;
    oso_director_flush();
    assert(!moves);
    pos.xX=3;
    heroes[1].hFatherDyn=&controller;
    dynamics[1].linked=1;
    oso_submap_arrived(heroes);
    oso_director_flush();
    assert(!releases && moves==8); /* No supported floor. */
    floor_ok=1;
    wrong_sector=1;
    oso_submap_arrived(heroes);
    oso_director_flush();
    wrong_sector=0;
    assert(oso_queue_gather(heroes));
    oso_director_flush();
    assert(!releases && dynamics[1].linked); /* Unverified GATHER. */
    oso_submap_arrived(heroes);
    oso_director_flush();
    assert(releases==1 && !dynamics[1].linked && heroes[1].hFatherDyn==gp_stDynamicWorld);
    fseek(f,0,SEEK_END);
    fputs("Fixture 7 8 9 0 1 2 END_BOSS 5\n",f);
    rewind(f);
    assert(!oso_read_rules(f));
    fclose(f);
    oso_director_reset();
    assert(!oso_campaign_final_group());
    {
        char line[256];
        unsigned visits = 0, applied = 0, retired = 0, removed = 0, released = 0;
        OsoRule script = {0};
        script.group = 11;
        strcpy(script.event,"SCRIPT");
        oso_director_visit();
        oso_dispatch(&script);
        assert(active && active != token && oso_control_sequence() == 1);
        oso_director_retired(&controller); /* uninitialized maximum */
        controller.ucHitPointsMax=30;
        controller.ucHitPoints=1;
        oso_director_retired(&controller);
        controller.ucHitPoints=31;
        oso_director_retired(&controller);
        controller.ucHitPoints=0;
        oso_director_retired(heroes);
        oso_director_retired(&controller);
        assert(active && !oso_campaign_final_group());
        strcpy(script.event,"END_BOSS");
        oso_dispatch(&script);
        assert(active && !oso_campaign_final_group());
        strcpy(script.event,"END_SCRIPT");
        oso_dispatch(&script);
        assert(active && oso_stage==OSO_ENCOUNTER_ENDING);
        oso_director_flush();
        assert(!active && !oso_control_sequence());
        strcpy(script.event,"FINALE");
        script.group = 12;
        oso_dispatch(&script);
        assert(!oso_campaign_final_group());
        rewind(oso_trace);
        while (fgets(line,sizeof line,oso_trace)) {
            if (!strcmp(line,"VISIT 1 Fixture\n")) ++visits;
            if (!strncmp(line,"APPLIED 1 ",10)) ++applied;
            if (!strncmp(line,"RELEASE ",8)) {
                if (!released) assert(!strcmp(line,"RELEASE 1 5 212 10 1\n"));
                ++released;
            }
            if (!strcmp(line,"RETIRED 1 7 8 9 30\n")) ++retired;
            if (!strncmp(line,"REMOVED ",8)) {
                assert(!strcmp(line,"REMOVED 1 7 8 9 1 30\n"));
                ++removed;
            }
        }
        assert(visits == 2 && applied == 8 && retired == 1 && removed == 1 && released==2);
        fclose(oso_trace);
        oso_trace = NULL;
    }
    {
        FILE *map_scene = tmpfile();
        assert(map_scene);
        fputs("Fixture 7 8 9 0 1 2 SCENE_TO_EXIT 7 Next\n"
              "Fixture 7 8 9 0 2 3 END_SCENE 7\n",map_scene);
        rewind(map_scene);
        assert(oso_read_rules(map_scene)==2);
        oso_dispatch(&oso_rules[0]);
        assert(oso_control_sequence() < 0);
        assert(oso_reviewed_exit("NEXT")==7 && !oso_reviewed_exit("Other"));
        assert(scene && oso_scene_destination && !strcmp(oso_scene_destination,"Next"));
        oso_dispatch(&oso_rules[1]);
        assert(scene);
        oso_director_reset();
        assert(!scene && !oso_scene_destination && !oso_control_sequence());
        assert(!oso_reviewed_exit("Next"));
        fclose(map_scene);
    }
    {
        HIE_tdstSuperObject director = {0};
        oso_count=0; /* Shared controllers must work without map rules or tracing. */
        ai.p_stCurrentComport=states+3;
        oso_director_change(&director,0,&ai,states+5);
        assert(!scene); /* Hero still has control. */
        hero_locked=1;
        controller.otObjectFamilyType=12;
        oso_director_change(&director,0,&ai,states+5);
        controller.otObjectFamilyType=8;
        movie_model="THX_BlaBla";
        oso_director_change(&director,0,&ai,states+5);
        movie_model="Old_thx";
        oso_director_change(&director,0,&ai,states+4);
        oso_director_change(&director,1,&ai,states+5);
        oso_director_change(heroes+1,0,&ai,states+5);
        assert(!scene);
        oso_director_change(&director,0,&ai,states+5);
        token=scene;
        assert(token && oso_control_sequence()==1);
        ai.p_stCurrentComport=states+1;
        controller.otObjectPersonalType=7;
        oso_director_change(&director,0,&ai,states+3);
        assert(scene==token);
        controller.otObjectPersonalType=6;
        oso_director_change(&director,0,&ai,states+3);
        assert(!scene && !oso_control_sequence());
        movie_model="THX_Spielberg";
        ai.p_stCurrentComport=states+3;
        oso_director_change(&director,0,&ai,states+4);
        assert(scene && scene!=token);
        {
            AI_tdstComport reflexes[14]={{0}};
            AI_tdstScriptAI script={reflexes,14}, *ref=&script;
            AI_tdstIntelligence reflex={&ref,reflexes+3};
            oso_director_change(heroes,1,&reflex,reflexes+13);
            assert(!scene && !oso_movie_actor);
        }
        oso_director_change(&director,0,&ai,states+4);
        assert(scene);
        oso_count=1;
        strcpy(oso_rules[0].level,"Prior");
        strcpy(oso_rules[0].destination,"Fixture");
        assert(!oso_credits_movie("prior",6) && !oso_credits_movie("Wrong",7));
        assert(oso_credits_movie("PRIOR",7));
        controller.otObjectFamilyType=13;
        movie_model="LevelFixture";
        oso_note_map_caller(&director,1);
        assert(!oso_credits_controller());
        g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
        oso_note_map_caller(&director,0);
        assert(!oso_credits_controller());
        oso_note_map_caller(&director,1);
        assert(oso_credits_controller()==7);
        oso_director_reset();
        assert(!scene && !oso_movie_actor && !oso_campaign_final_group() && !oso_credits_controller());
    }
    {
        FILE *probe=tmpfile();
        const char *invalid[] = {
            "Fixture 7 8 9 0 1 2 BOSS 5\n",
            "Fixture 7 8 9 0 1 2 SCRIPT 6\nFixture 7 8 9 0 2 3 END_BOSS 6\n",
            "Fixture 7 8 9 0 1 2 SCRIPT 6\nOther 7 8 9 0 2 3 END_SCRIPT 6\n",
            "Fixture 7 8 9 0 1 2 SCRIPT 6\nFixture 7 8 9 0 2 3 END_SCRIPT 7\n",
            "Fixture 7 8 9 0 1 2 BOSS 9001\n",
            "Fixture 7 8 9 0 1 2 SCENE_TO_EXIT 3\n",
            "Fixture 7 8 9 0 1 2 SCENE_TO_EXIT 3 fixture\n",
            "Fixture 7 8 9 0 1 2 SCENE_TO_EXIT 3 Next extra\n",
            "Fixture 7 8 9 0 1 2 BOSS -5\n",
            "Fixture 7 8 9 0 1 65536 BOSS 5\n",
            "Fixture 7 8 9 0 1 2 BOSS5\n",
            "Menu 7 8 9 0 1 2 BOSS 5\n",
            "Fixture 1000001 8 9 0 1 2 BOSS 5\n"
        };
        unsigned n;
        assert(probe);
        fputs("Helic_30 14 11 13 0 1 2 BOSS 9001\nRhop_10 20 16 19 0 17 2 BOSS 9001\n",probe);
        rewind(probe);
        assert(oso_read_rules(probe)==2);
        fclose(probe);
        for (n = 0; n < sizeof invalid / sizeof invalid[0]; ++n) {
            FILE *bad = tmpfile();
            assert(bad);
            fputs("Fixture 7 8 9 0 4 5 GATHER 3\n",bad);
            fputs(invalid[n],bad);
            rewind(bad);
            assert(!oso_read_rules(bad));
            fclose(bad);
        }
    }
    {
        HIE_tdstSuperObject director={0},other={0};
        OsoRule intro={"Helic_30","","",25,16,20,0,1,6};
        OsoRule playing={"Helic_30","","",25,16,20,0,6,4};
        OsoRule lock={"Helic_30","","",1,0,0,1,4,14};
        OsoRule release={"Helic_30","","",25,16,20,0,4,2};
        g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
        strcpy(g_stEngineStructure.szLevelName,"Helic_30");
        movie_model="OLD_THX";
        roster=3;
        hero_data[0]=(Std){0,0,0,3,12,GAM_C_Active};
        hero_data[1]=(Std){0,0,0,12,12,GAM_C_Active};
        controller=(Std){12,2,12};
        oso_visit_started=1;
        oso_guardian_controller=&other;
        oso_guardian_world_bit(&director);
        assert(!oso_guardian_outro.stopped);
        oso_guardian_world_bit(&other);
        assert(oso_guardian_outro.stopped && !scene);
        hero_locked=0;
        oso_shared_edge(&intro,&director);
        oso_shared_edge(&playing,&other);
        assert(!oso_guardian_outro.pending && !scene);
        oso_shared_edge(&intro,&director);
        oso_shared_edge(&playing,&director);
        assert(oso_guardian_outro.pending && !scene);
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        hero_locked=1;
        oso_shared_edge(&lock,heroes);
        assert(!scene); /* An unrelated later scripted lock. */
        hero_locked=0;
        oso_shared_edge(&intro,&director);
        oso_shared_edge(&playing,&director);
        hero_locked=1;
        oso_shared_edge(&lock,heroes);
        assert(scene && oso_movie_actor==25 && !oso_reviewed_exit("poloc_30"));
        controller=(Std){26,18,22};
        assert(oso_allow_map_request(&other)); /* Cinematic actor, no fabricated request. */
        oso_shared_edge(&release,&director);
        assert(!scene && !oso_movie_actor);
        oso_director_reset();
        assert(!oso_guardian_outro.stopped && !oso_guardian_outro.pending);
    }
    {
        HIE_tdstSuperObject gate={0},movie={0},unrelated={0};
        MTH3D_tdstVector origin={0},visitor={6,0,7};
        void *choices[4];
        long ids[4]={57,67,68,69};
        strcpy(g_stEngineStructure.szLevelName,"Learn_10");
        roster=2;
        hero_locked=0;
        hub_change(&gate,73,6,1,3);
        assert(!oso_portal_slot(&gate,0));
        hub_change(&gate,73,5,1,3);
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
        gate.hGlobalMatrix=&origin;
        heroes[1].hGlobalMatrix=&visitor;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
        visitor.xZ=8; /* Exact radius is outside the native strict inequality. */
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0));
        assert(!choices[0] && choices[1]==heroes+1 && !choices[2] && !choices[3]);
        visitor.xZ=7;
        assert(oso_portal_choices(&gate,heroes,&gate,choices,0) && choices[1]);
        owners[1]++;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
        visitor.xZ=8;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && choices[1]);
        assert(!oso_portal_choices(&gate,&gate,heroes,choices,1));
        terminal[1]=22;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
        terminal[1]=0;
        visitor.xZ=7;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
        visitor.xZ=8;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && choices[1]);
        hub_change(&gate,73,5,3,2);
        hub_change(&gate,73,5,2,5);
        hub_change(&gate,73,5,5,1);
        hub_change(&gate,73,5,1,3);
        visitor.xZ=7;
        assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
        heroes[1].hGlobalMatrix=&pos;
        hub_change(&gate,73,5,3,2);
        assert(!oso_portal_slot(&gate,0) && !scene);
        hub_change(&movie,57,9,1,6);
        hub_change(&unrelated,57,9,6,4);
        assert(!oso_learn_hub.pending && !scene);
        hub_change(&movie,57,9,1,6);
        hub_change(&movie,57,9,6,4);
        assert(oso_learn_hub.pending==57 && !scene);
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        hero_locked=1;
        hub_change(heroes,1,16,4,14);
        assert(!scene && !oso_learn_hub.pending);
        oso_director_reset();
        for (unsigned i=0;i<4;++i) {
            long id=ids[i];
            hero_locked=0;
            hub_change(&gate,73,5,1,4);
            assert(!oso_portal_slot(&gate,0));
            hub_change(&gate,73,5,4,2);
            hub_change(&movie,id,9,1,6);
            hub_change(&movie,id,9,6,4);
            assert(oso_learn_hub.pending==id && !scene);
            hero_locked=1;
            hub_change(heroes,1,16,4,14);
            assert(scene && oso_movie_actor==id && !oso_reviewed_exit("mapmonde"));
            FILE *wire=tmpfile();
            unsigned long start=scene+100;
            assert(wire);
            oso_publish_movie(wire,start-1,scene+1);
            assert(!ftell(wire));
            oso_publish_movie(wire,start,scene);
            oso_publish_movie(wire,start+70,scene);
            if (id==57 || id==67) {
                unsigned long tick,token,first;
                long actor;
                rewind(wire);
                for (int j=0;j<2;++j) {
                    assert(fscanf(wire," MOVIE %lu %lu %ld %lu",&tick,&token,&actor,&first)==4);
                    assert(tick==start+70*j && token==scene && actor==id && first==start);
                }
            } else assert(!ftell(wire));
            fclose(wire);
            hub_change(&movie,id,9,4,2);
            assert(!scene && !oso_movie_actor && !oso_control_sequence());
            oso_director_reset();
            assert(!oso_learn_hub.gate && !oso_learn_hub.pending);
        }
        /* First rescue route, observed twice without a hero reflex edge.
           Mutate one precondition per replay. Nothing here issues an exit. */
        for (int success=0;success<2;success++) for (int variant=0;variant<=11;variant++) {
            HIE_tdstSuperObject cage={0};
            long first=success ? 57 : 67, repeat=success ? 68 : 69;
            long speaker=success ? 58 : 70;
            long movie_id=variant==5 ? repeat : first;
            hero_locked=0;
            hub_change(&gate,73,5,1,variant==4 ? 3 : 4);
            hub_change(&cage,64,8,3,7);
            hub_change(variant==1 ? &unrelated : &cage,64,8,7,8);
            hub_change(&cage,64,variant==2 ? 9 : 8,8,4);
            if (variant==3) ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
            hub_change(&gate,73,5,variant==4 ? 3 : 4,2);
            assert(!scene);
            ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
            if (variant==9) ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
            hub_change(&movie,movie_id,9,1,6);
            assert(!scene);
            ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
            if (variant==10) ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
            if (variant==7) terminal[1]=22;
            if (variant==8) oso_director_reset();
            hub_change(variant==6 ? &unrelated : &movie,variant==11 ? (success ? 67 : 57) : movie_id,9,6,4);
            terminal[1]=0;
            if (!variant) {
                assert(scene && oso_movie_actor==first && oso_control_sequence()==1);
                assert(!oso_reviewed_exit("mapmonde") && !oso_campaign_final_group());
                hub_change(&gate,73,5,2,5);
                assert(scene && oso_movie_actor==first && oso_tutorial_scene()==scene);
                approved=scene;
                assert(!oso_rescue_button(&unrelated,0));
                hub_change(&unrelated,success ? 70 : 58,3,2,3);
                assert(!oso_rescue_button(&unrelated,0));
                hub_change(&unrelated,speaker,4,2,3);
                assert(!oso_rescue_button(&unrelated,0));
                hub_change(&unrelated,speaker,3,2,3);
                assert(!oso_rescue_button(&movie,0));
                assert(oso_rescue_button(&movie,1));
                approved=scene-1;
                assert(!oso_rescue_button(&unrelated,1));
                approved=scene;
                assert(oso_rescue_button(&unrelated,0));
                assert(!oso_rescue_button(&unrelated,0));
                hub_change(&unrelated,speaker,3,3,2);
                assert(!oso_rescue_button(&unrelated,0));
                hub_change(&unrelated,speaker,3,2,3);
                assert(oso_rescue_button(&unrelated,0));
                assert(!oso_rescue_button(&unrelated,0));
                hub_change(&movie,first,9,4,2);
                assert(!oso_tutorial_scene() && !oso_rescue_button(&unrelated,0));
                assert(!scene && !oso_movie_actor && !oso_control_sequence());
                /* The same rescuer must exit before deliberately replaying.
                   The prior vote cannot answer this separate movie. */
                heroes[1].hGlobalMatrix=&visitor;
                hub_change(&gate,73,5,5,1);
                hub_change(&gate,73,5,1,3);
                assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && !choices[1]);
                visitor.xZ=9;
                assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && choices[1]);
                visitor.xZ=7;
                assert(oso_portal_choices(&gate,&gate,heroes,choices,0) && choices[1]);
                hub_change(&gate,73,5,3,2);
                ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
                hub_change(&movie,repeat,9,1,6);
                ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
                hub_change(&movie,repeat,9,6,4);
                assert(scene && scene!=approved && oso_movie_actor==repeat);
                assert(!oso_tutorial_scene() && !oso_rescue_button(&unrelated,0));
                hub_change(&gate,73,5,2,5);
                hub_change(&movie,repeat,9,4,2);
                assert(!scene && !oso_movie_actor && !oso_control_sequence());
                heroes[1].hGlobalMatrix=&pos;
                approved=0;
            } else assert(!scene);
            oso_director_reset();
        }
    }
    return 0;
}
