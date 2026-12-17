/* Synthetic AI transitions only. No campaign IDs, game process or sockets.
 * The director, scene callbacks, life adapter, respawn policy and spectator
 * camera run together. Mock engine data, grounded support and translation.
 * cc -std=c99 -Wall campaign/test_runtime.c -o test_runtime */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OSO_ENCOUNTER_FIXTURE
#define OSO_VIEW_TEST
#define OSO_DIRECTOR_TEST
#define OSO_GUIDE_FIXTURE
#ifndef _WIN32
#define _stricmp strcmp
#endif
#include "../world/oso_respawn.h"
#include "../view/oso_spectator.h"

enum { E_EM_ModePlaying = 1, E_EM_ModeChangeLevel = 2 };
typedef struct { float xX, xY, xZ; } MTH3D_tdstVector;
typedef struct { int ground; } DNM_tdstDynamics;
typedef struct { DNM_tdstDynamics *h_Dynam; } tdstEngineObject;
typedef struct {
    long otObjectPersonalType, otObjectFamilyType, otObjectModelType;
    unsigned ucHitPoints, ucHitPointsMax, ucMiscFlags;
} FixtureData;
enum { GAM_C_Active = 4, GAM_C_DesactivateAtAll = 1 };
typedef FixtureData *MS_tdxHandleToStandardGame;
typedef struct FixtureActor {
    MTH3D_tdstVector *hGlobalMatrix;
    void *hLocalMatrix, *hFatherDyn, *sector;
    tdstEngineObject object;
    FixtureData data;
    struct FixtureActor *hFirstElementDyn, *hNextBrotherDyn;
} HIE_tdstSuperObject;
typedef struct { int index; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
static HIE_tdstSuperObject players[4], controller;
static struct {
    int eEngineMode;
    char szLevelName[16];
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure = {1, "Fixture", {0}, players};
static int sector, placements;
static HIE_tdstSuperObject world, *gp_stDynamicWorld = &world;
static unsigned roster = 3;
static unsigned reserved;
static OsoSpectator camera;

static const char *test_env(const char *key)
{
    if (!strcmp(key,"OSO_CAMPAIGN")) return "1";
    if (!strcmp(key,"OSO_EXPECT_MAP")) return g_stEngineStructure.szLevelName;
    if (!strcmp(key,"OSO_DIR")) return ".";
    return NULL;
}
#define getenv test_env
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
#define HIE_fn_hGetSuperObjectObject(p) (&(p)->object)
#define HIE_fn_hGetSuperObjectGlobalMatrix(p) ((p)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(p) (p)
#define GAM_fn_hGetCurrentSector(p) ((p)->sector)
#define fn_p_stDynamGetDynamics(p) (p)
#define DNM_M_bDynamicsIsOnGround(p) ((p)->ground)
#define DNM_M_bDynamicsIsSlidingGround(p) 0
#define DNM_M_bDynamicsIsHanging(p) 0
#define DNM_M_bDynamicsIsSwim(p) 0
#define DNM_M_bDynamicsIsPlatformCrash(p) 0
#define DNM_M_bDynamicsIsComplexSize(p) 0
#define DNM_M_hDynamicsGetPlatformSO(p) 0
#define DNM_M_bDynamicsIsLockPlatform(p) 0
#define SECT_fn_hResearchInWhatSectorIAm(root,pos) (&sector)
#define fn_vStandardGameSetHitPoints(p,hp) ((p)->ucHitPoints = (hp))
static int guest;
static unsigned long net_tick, net_epoch=1;
static int oso_seat(void) { return guest; }
static unsigned long oso_snapshot_tick(void) { return net_tick; }
static unsigned long oso_snapshot_epoch(void) { return net_epoch; }
static int oso_team_wipe(void) { return 0; }
static int oso_reconnecting(void) { return 0; }
static int party_pause;
static int oso_party_paused(void) { return party_pause; }
static const char *oso_level(void) { return "Learn_10"; }
static unsigned long approved_page;
int oso_campaign_page_vote(unsigned long token) { return approved_page==token; }
static int oso_boss_identity(void *actor) { return actor==&controller; }
static unsigned hero_reflex;
static void *captured;
static unsigned oso_hero_terminal(void *p) { return p==captured ? 22u : 0u; }
static int oso_reflex(void *p, unsigned id) { return p==players && id==hero_reflex; }
static void oso_type_label(char *name,long id,int model)
{
    if (id==(model ? 12 : 11)) strcpy(name,model ? "YAM_Pastille" : "pastille");
    else if (id==(model ? 14 : 9)) strcpy(name,model ? "YAM_Lums" : "Lums");
    else if (id==(model ? 13 : 12)) strcpy(name,model ? "YAM_PastilleVer" : "pastille");
    else if (id==(model ? 11 : 10)) strcpy(name,model ? "OLD_THX" : "Gen_Cinematique");
    else {
        assert(id==(model ? 9 : 8));
        strcpy(name,model ? "ARG_DebutDeMap" : "Gen_ARG");
    }
}
static int oso_dead(void) { return 0; }
static int oso_coord(float x) { return x >= -100000 && x <= 100000; }
static FixtureData *oso_std(HIE_tdstSuperObject *p) { return p ? &p->data : NULL; }
unsigned oso_active_roster(void) { return roster; }
void oso_drop_interactions(void *actor) { assert(actor); }
void *oso_player_actor(int seat)
{
    assert(seat >= 1 && seat <= 4);
    return roster & (1u << (seat-1)) ? &players[seat-1] : NULL;
}
static unsigned long oso_owner_id(unsigned i) { return ((roster|reserved) & (1u << i)) ? i + 1 : 0; }
int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==30);
    *value=1;
    return 1;
}
int oso_life_mark(void *);
static void fn_vSnifThePlayerIsDead(void) { assert(oso_life_mark(NULL)); }

#include "../view/oso_scene.c"
#include "../life/oso_life.h"

/* Match GameEng.c's declaration order and the actual view header signature. */
static int oso_view_place(HIE_tdstSuperObject *p, const float xyz[3])
{
    *p->hGlobalMatrix = (MTH3D_tdstVector){xyz[0],xyz[1],xyz[2]};
    p->sector = &sector;
    ++placements;
    return 1;
}
#include "oso_director.h"

static void tick(unsigned count)
{
    while (count--) {
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        oso_life_sync_roster();
        oso_life_tick();
        oso_director_flush();
        oso_camera_step(&camera,2,roster,(unsigned)oso_dead_mask(),roster,
                        oso_scene_active(),oso_life_wiped());
    }
}

static void edge_count(unsigned from, unsigned to, unsigned count)
{
    static AI_tdstComport states[11];
    AI_tdstScriptAI table = {states,count}, *ptr = &table;
    AI_tdstIntelligence ai = {&ptr,states+to-1};
    oso_director_change(&controller,0,&ai,states+from-1);
}
static void edge(unsigned from, unsigned to) { edge_count(from,to,11); }

int main(void)
{
    MTH3D_tdstVector positions[4] = {{0}};
    DNM_tdstDynamics support[4] = {{1},{1},{1},{1}};
    unsigned i;
    unsigned long boss;
    FILE *f = tmpfile();
    assert(f);
    fputs("Fixture 7 8 9 0 1 2 SCENE 3\n"
          "Fixture 7 8 9 0 2 1 END_SCENE 3\n"
          "Fixture 7 8 9 0 1 3 BOSS 4\n"
          "Fixture 7 8 9 0 3 4 PHASE 4\n"
          "Fixture 7 8 9 0 4 5 SCENE 5\n"
          "Fixture 7 8 9 0 5 6 END_BOSS 4\n"
          "Fixture 7 8 9 0 6 7 END_SCENE 5\n"
          "Fixture 7 8 9 0 7 8 SCRIPT 6\n"
          "Fixture 7 8 9 0 8 9 END_SCRIPT 6\n", f);
    rewind(f);
    oso_ready = 1;
    oso_count = oso_read_rules(f);
    assert(oso_count == 9);
    fclose(f);
    controller.data = (FixtureData){6,8,9,1,1};
    for (i=0;i<4;i++) {
        players[i].hGlobalMatrix = &positions[i];
        players[i].hLocalMatrix = &positions[i];
        players[i].sector = &sector;
        players[i].hFatherDyn = &world;
        players[i].object.h_Dynam = &support[i];
        players[i].data = (FixtureData){0,0,0,12,12,GAM_C_Active};
    }

    {
        void *choices[4];
        HIE_tdstSuperObject other={0};
        OsoRule second={0};
        controller.data = (FixtureData){41,12,13,0,0,GAM_C_Active};
        edge(1,4);
        assert(!oso_portal_choices(&controller,&controller,players,choices,0));
        edge(4,7);
        assert(oso_portal_choices(&controller,&controller,players,choices,0));
        assert(choices[0]==players && choices[1]==players+1 && !choices[2] && !choices[3]);
        captured=players; /* terminal with HP, before PlayerIsDead */
        assert(oso_portal_choices(&controller,&controller,players,choices,0));
        assert(!choices[0] && choices[1]==players+1);
        assert(!oso_portal_choices(&controller,&controller,players,choices,1));
        edge(7,2);
        assert(oso_portal_choices(&controller,&controller,players,choices,1));
        assert(!choices[0] && choices[1]==players+1);
        captured=NULL;
        assert(!oso_portal_choices(&controller,&controller,players+1,choices,1));
        assert(!oso_portal_choices(players,players,&controller,choices,1));
        other.data=(FixtureData){42,12,13,0,0,GAM_C_Active};
        second.actor=43;
        second.family=12;
        second.model=13;
        second.from=4;
        second.to=7;
        oso_portal_edge(&other,&second);
        assert(oso_portal_choices(&other,players,&other,choices,0));
        assert(!oso_portal_choices(&other,&other,players,choices,1));
        assert(oso_portal_choices(&controller,&controller,players,choices,1));
        second.from=7;
        second.to=2;
        oso_portal_edge(&other,&second);
        assert(oso_portal_choices(&other,&other,players,choices,1));
        other.data.otObjectPersonalType++; /* reused handle */
        assert(!oso_portal_choices(&other,players,&other,choices,1));
        assert(!oso_portal_slot(&other,0) && oso_portal_slot(&controller,0));
        roster=14;
        players[1].data.ucHitPoints=0;
        players[2].data.ucMiscFlags |= GAM_C_DesactivateAtAll;
        assert(oso_portal_choices(&controller,players,&controller,choices,1));
        assert(!choices[0] && !choices[1] && !choices[2] && choices[3]==players+3);
        oso_new_deaths=8;
        assert(oso_portal_choices(&controller,&controller,players,choices,1));
        assert(!choices[0] && !choices[1] && !choices[2] && !choices[3]);
        oso_new_deaths=0;
        players[1].data.ucHitPoints=12;
        players[2].data.ucMiscFlags=GAM_C_Active;
        roster=3;
        edge(2,3);
        assert(!oso_portal_choices(&controller,&controller,players,choices,1));
        edge(1,7);
        assert(oso_portal_slot(&controller,0));
        oso_director_reset();
        assert(!oso_portal_slot(&controller,0));
        controller.data.otObjectModelType=9;
        edge(1,7);
        assert(!oso_portal_slot(&controller,0));
        controller.data=(FixtureData){6,8,9,1,1};
    }

    {
        unsigned long page;
        controller.data=(FixtureData){53,23,32,1,1,GAM_C_Active};
        edge(4,11); /* Same numeric identity on a different level. */
        assert(!oso_scene_active() && oso_tutorial_button(&controller,1));
        strcpy(g_stEngineStructure.szLevelName,"Learn_10");
        controller.data.otObjectPersonalType=77;
        edge(4,11);
        assert(!oso_scene_active());
        controller.data.otObjectPersonalType=53;
        edge(3,4);
        assert(!oso_scene_active());
        edge(4,11);
        page=oso_tutorial_scene();
        assert(page && page==oso_scene_id() && oso_control_sequence()==1);
        assert(oso_page_number(page)==1);
        assert(oso_tutorial_button(&players[0],1) && !oso_tutorial_button(&controller,1));
        approved_page=page;
        assert(oso_tutorial_button(&controller,0));
        assert(!oso_tutorial_button(&controller,1));
        edge(11,4);
        assert(oso_tutorial_scene()==page && oso_scene_active());
        edge(4,11);
        assert(oso_tutorial_scene()!=page && !oso_tutorial_button(&controller,1));
        approved_page=oso_tutorial_scene();
        assert(oso_page_number(approved_page)==2);
        assert(approved_page && oso_tutorial_button(&controller,0));
        edge(11,5);
        assert(!oso_scene_active() && !oso_tutorial_scene() && !oso_control_sequence());
        /* Each instance has its own new vote even on the same actor pointer. */
        for (int slot=1;slot<OSO_GUIDE_COUNT;++slot) {
            controller.data.otObjectPersonalType=oso_guides[slot].actor-1;
            for (unsigned n=1;n<=oso_guides[slot].pages;++n) {
                edge(4,11);
                assert(oso_guide_token_slot(oso_tutorial_scene())==slot);
                assert(oso_page_number(oso_tutorial_scene())==n);
                assert(!oso_tutorial_button(&controller,1));
                approved_page=oso_tutorial_scene();
                assert(oso_tutorial_button(&controller,0));
                edge(11,n==oso_guides[slot].pages ? 5 : 4);
            }
            assert(!oso_scene_active() && !oso_control_sequence());
        }
        controller.data.otObjectPersonalType=53;
        approved_page=oso_guide_token(0,77,2);
        edge(4,11);
        assert(oso_scene_active());
        oso_director_reset();
        assert(!oso_tutorial_scene() && !oso_scene_active());
        /* Local native dialogue follows received approvals. Never teleport
           the local avatar or activate a guide from network data alone. */
        guest=2;
        assert(oso_scene_enter_map(net_epoch));
        assert(oso_scene_snapshot(net_epoch,++net_tick,page));
        oso_guide_poll();
        assert(!oso_guest_prompt[0] && !oso_guest_guide[0].local);
        edge(4,11);
        assert(oso_guest_prompt[0]==&controller && !oso_tutorial_button(&controller,1));
        assert(oso_tutorial_button(players,1)); /* unrelated actor */
        assert(oso_scene_snapshot(net_epoch,++net_tick,approved_page));
        assert(oso_tutorial_button(&controller,0));
        assert(!oso_tutorial_button(&controller,0));
        edge(11,4);
        edge(4,11);
        assert(!oso_tutorial_button(&controller,1));
        assert(oso_scene_snapshot(net_epoch,++net_tick,0));
        assert(oso_tutorial_button(&controller,0));
        edge(11,5);
        assert(!oso_guest_prompt[0] && !oso_guest_guide[0].local);
        controller.data.otObjectPersonalType=78;
        assert(oso_scene_snapshot(net_epoch,++net_tick,oso_guide_token(1,78,1)));
        edge(4,11);
        assert(oso_guest_prompt[1]==&controller && !oso_tutorial_button(&controller,1));
        assert(oso_scene_snapshot(net_epoch,++net_tick,oso_guide_token(2,79,3)));
        assert(!oso_tutorial_button(&controller,0) && !oso_guest_guide[1].approved);
        assert(oso_scene_snapshot(net_epoch,++net_tick,oso_guide_token(1,80,2)));
        assert(oso_tutorial_button(&controller,0));
        edge(11,5);
        assert(!oso_guest_prompt[1] && !oso_guest_guide[1].local);
        assert(!placements);
        oso_scene_disconnect();
        guest=0;
        oso_director_reset();
        strcpy(g_stEngineStructure.szLevelName,"Fixture");
        controller.data=(FixtureData){6,8,9,1,1};
    }

    {
        MTH3D_tdstVector position={0};
        OsoStand landing={{0}};
        strcpy(g_stEngineStructure.szLevelName,"Helic_30");
        world.hFirstElementDyn=&controller;
        controller.hGlobalMatrix=&position;
        controller.data=(FixtureData){13,11,13,32,45,GAM_C_Active};
        edge(2,5); /* Unrecognized behavior table. */
        assert(oso_guardian_landing_clear(&landing));
        edge_count(2,5,7);
        landing.pos.xZ=7.99f;
        assert(!oso_guardian_landing_clear(&landing));
        landing.pos.xZ=8;
        assert(oso_guardian_landing_clear(&landing));
        landing.pos.xZ=0;
        edge_count(5,3,7);
        assert(oso_guardian_landing_clear(&landing));
        edge_count(2,6,7);
        position.xX=3;
        assert(oso_guardian_landing_clear(&landing));
        position.xX=2.9f;
        assert(!oso_guardian_landing_clear(&landing));
        controller.data.otObjectModelType++;
        assert(oso_guardian_landing_clear(&landing));
        controller.data.otObjectModelType--;
        world.hFirstElementDyn=NULL;
        assert(oso_guardian_landing_clear(&landing));
        world.hFirstElementDyn=&controller;
        tick(1);
        oso_life_notify(players+1);
        tick(605);
        assert(oso_dead_mask()==2 && !placements && !oso_life.token);
        position.xX=3.1f;
        tick(1);
        assert(!oso_dead_mask() && placements==1 && !oso_campaign_final_group());
        position.xX=0;
        oso_director_reset();
        assert(oso_guardian_landing_clear(&landing));
        world.hFirstElementDyn=NULL;
        controller.hGlobalMatrix=NULL;
        controller.data=(FixtureData){6,8,9,1,1};
        strcpy(g_stEngineStructure.szLevelName,"Fixture");
        placements=0;
    }

    /* A pending native death beats the marker before the life tick. */
    {
        FixtureData saved=players[0].data;
        roster=1;
        strcpy(g_stEngineStructure.szLevelName,"Mapmonde");
        players[0].data=(FixtureData){34,9,14,0,0,110};
        controller.data=(FixtureData){13,11,12,0,0,110};
        controller.hGlobalMatrix=positions+1;
        oso_life_sync_roster();
        edge(2,3);
        assert(oso_allow_map_request(&controller) && !oso_campaign_survivors());
        oso_life_notify(players);
        assert(oso_new_deaths==1 && !oso_dead_mask() && !oso_allow_map_request(&controller));
        oso_director_reset();
        players[0].data=saved;
        controller.hGlobalMatrix=NULL;
        controller.data=(FixtureData){6,8,9,1,1};
        strcpy(g_stEngineStructure.szLevelName,"Fixture");
        oso_life_sync_roster();
        assert(!oso_new_deaths);
        oso_life_notify(players);
        assert(!oso_allow_map_request(&controller) && !oso_allow_map_request(players));
        oso_new_deaths=0;
    }

    /* A disconnected P1 leaves a playable template, not an obstacle.
       Keep the controller collidable with actual living players. */
    roster=2;
    assert(oso_skip_character_collision(&players[0],&controller));
    assert(oso_skip_character_collision(&controller,&players[0]));
    assert(!oso_skip_character_collision(&controller,&players[1]));
    assert(!oso_life_stopped(&players[0]));
    roster=3;
    assert(!oso_skip_character_collision(&players[0],&controller));
    assert(oso_skip_character_collision(&players[0],&players[1]));
    tick(1);
    assert(camera.mode == OSO_CAM_LOCAL && oso_camera_input(&camera,3) == 3);
    oso_life_notify(&players[1]);
    assert(oso_life_stopped(&players[1]) && !oso_life_stopped(&players[0]));
    assert(!oso_allow_map_request(&players[1]) && oso_allow_map_request(&players[0]));
    tick(1);
    assert(oso_seat_seconds(2) == 10 && !players[1].data.ucHitPoints);
    assert(oso_life_stopped(&players[1]));
    assert(camera.mode == OSO_CAM_FOLLOW && camera.target == 1 && !oso_camera_input(&camera,3));
    tick(60);
    assert(oso_seat_seconds(2) == 9 && oso_life.remaining == 540);
    edge(4,2);
    assert(!oso_scripted_entry()); /* Same controller, wrong hero state. */
    hero_reflex=2;
    edge(4,2);
    assert(oso_scripted_entry() && oso_control_sequence() && !oso_scene_active());
    roster=7;
    tick(120);
    assert(oso_life.remaining==540 && !placements && oso_dead_mask()==2);
    assert(!oso_life_stopped(players+2) && !oso_encounter_kind());
    /* A movie starts before the entry script relinquishes the hero. */
    controller.data=(FixtureData){7,10,11,1,1};
    edge(6,4);
    assert(oso_scripted_entry() && oso_scene_active());
    controller.data=(FixtureData){6,8,9,1,1};
    hero_reflex=14;
    edge(2,3);
    tick(20);
    assert(!oso_scripted_entry() && oso_scene_active() && oso_life.remaining==540);
    controller.data=(FixtureData){7,10,11,1,1};
    edge(4,2);
    controller.data=(FixtureData){6,8,9,1,1};
    hero_reflex=4;
    roster=3;
    assert(!oso_scripted_entry() && !oso_control_sequence() && !oso_campaign_final_group());
    edge(1,2);
    tick(120);
    assert(camera.mode == OSO_CAM_SCENE && oso_scene_hide_actor(&players[1]));
    assert(oso_life.remaining == 540 && !placements);
    edge(2,1);
    tick(539);
    assert(oso_life.remaining == 1 && camera.mode == OSO_CAM_FOLLOW);
    tick(1);
    assert(placements == 1 && !oso_dead_mask() && players[1].data.ucHitPoints == 12);
    assert(camera.mode == OSO_CAM_LOCAL);

    edge(1,3);
    boss = oso_life.token;
    assert(boss && oso_encounter_kind() == OSO_BOSS_FIGHT);
    oso_life_notify(&players[1]);
    roster=1;
    reserved=2;
    oso_life_sync_roster();
    assert(!oso_life.reserved_alive && oso_returns[1].dead);
    roster=3;
    reserved=0;
    tick(1);
    roster |= 4; /* Mid-boss arrival. */
    tick(1);
    assert(oso_dead_mask() == 6 && oso_life_stopped(&players[2]));
    assert(!oso_seat_seconds(2) && !oso_seat_seconds(3));
    edge(3,4);
    tick(610);
    assert(oso_stage==OSO_ENCOUNTER_PHASE && oso_phase_count==1);
    assert(oso_life.token == boss && placements == 1 && camera.mode == OSO_CAM_FOLLOW);
    edge(4,5);
    tick(1);
    edge(5,6);
    tick(60);
    assert(oso_life.token==boss && camera.mode == OSO_CAM_SCENE && oso_dead_mask() == 6);
    assert(oso_stage==OSO_ENCOUNTER_ENDING && !oso_terminal_token);
    roster |= 8; /* A late visitor during the outro must still spectate. */
    tick(10);
    assert(oso_dead_mask()==14 && oso_combat_roster()==3 && oso_life_stopped(players+3));
    assert((oso_combat_roster() & ~oso_campaign_deaths())==1);
    edge(6,7);
    party_pause=1;
    oso_director_flush(); /* GameEng skips both the life and roster updates. */
    assert(oso_life.token==boss && oso_stage==OSO_ENCOUNTER_ENDING && !oso_terminal_token);
    party_pause=0;
    players[0].data.ucMiscFlags=0;
    tick(3);
    assert(oso_life.token==boss && oso_dead_mask()==14 && !oso_terminal_token);
    players[0].data.ucMiscFlags=GAM_C_Active;
    tick(1);
    assert(!oso_life.token && oso_stage==OSO_ENCOUNTER_RELEASED && oso_terminal_token==boss);
    captured=players; /* HP and a ground report remain during a lethal capture. */
    tick(15);
    assert(placements==1 && oso_dead_mask()==14 && players[0].data.ucHitPoints==12);
    captured=NULL;
    players[0].data.ucMiscFlags=GAM_C_DesactivateAtAll;
    tick(15);
    assert(placements==1 && oso_dead_mask()==14);
    players[0].data.ucMiscFlags=GAM_C_Active;
    tick(10);
    assert(placements == 1);
    tick(4);
    assert(!oso_dead_mask() && placements == 4 && camera.mode == OSO_CAM_LOCAL);

    edge(7,8);
    oso_life_notify(&players[1]);
    tick(620);
    assert(oso_encounter_kind() == OSO_SCRIPTED_PART && placements == 4);
    edge(8,9);
    tick(13);
    assert(!oso_dead_mask() && placements == 5);
    /* A terminal and a party wipe in the same traversal cannot release
       the encounter, even if a finale edge was accepted before damage. */
    edge(1,3);
    boss=oso_life.token;
    edge(5,6);
    {
        OsoRule finale={0};
        finale.group=4;
        strcpy(finale.event,"FINALE");
        oso_dispatch(&finale);
    }
    assert(oso_pending_finale && !oso_campaign_final_group());
    party_pause=1;
    oso_director_flush();
    assert(oso_pending_finale && oso_life.token==boss && !oso_campaign_final_group());
    party_pause=0;
    for (i=0;i<4;i++) oso_life_notify(&players[i]);
    assert(!oso_dead_mask() && oso_campaign_deaths()==15);
    tick(1);
    assert(oso_life_wiped() && camera.mode == OSO_CAM_WIPE && placements == 5);
    assert(oso_life.token==boss && !oso_campaign_final_group());
    oso_campaign_boundary("WIPE",100,"Fixture",0);
    assert(oso_stage==OSO_ENCOUNTER_DEFEATED && !oso_pending_finale);
    oso_director_reset();
    assert(oso_stage==OSO_ENCOUNTER_IDLE && !oso_life.token && !oso_terminal_token);
    return 0;
}
