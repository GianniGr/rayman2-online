/* Isolated native fixture. Reuse the mock engine, real scene callbacks,
 * director and life adapter; no game, network or campaign installation.
 * cc -std=c99 -Wall campaign/test_guardian_fight.c -o test_guardian_fight */
#define main runtime_fixture_main
#include "test_runtime.c"
#undef main

/* The ordinary director fixtures lack the inactive list and World array.
 * Drive the three integration points explicitly, also before shared wiring. */
#undef oso_guardian_fight_edge
#undef oso_guardian_fight_flush
#undef oso_guardian_fight_reset
static HIE_tdstSuperObject inactive, *gp_stInactiveDynamicWorld=&inactive;
static HIE_tdstSuperObject intro, level;
static unsigned cell;
static int readable;
static int fixture_cell(unsigned index, unsigned *word)
{
    assert(index==36 && word);
    *word=cell;
    return readable;
}
#define oso_world_cell_value fixture_cell
#define OSO_GUARDIAN_FIGHT_FIXTURE
#include "oso_guardian_fight.h"
#undef oso_world_cell_value

static void observe(unsigned long frame, HIE_tdstSuperObject *actor, int reflex,
                    unsigned from, unsigned to, unsigned count)
{
    OsoRule e={0};
    int i;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=frame;
    strcpy(e.level,g_stEngineStructure.szLevelName);
    e.actor=actor->data.otObjectPersonalType+1;
    e.family=actor->data.otObjectFamilyType;
    e.model=actor->data.otObjectModelType;
    e.reflex=reflex;
    e.from=from;
    e.to=to;
    if (actor==&level && !reflex)
        oso_guardian_controller=from==4 && to==5 ? actor : NULL;
    oso_guardian_fight_edge(actor,&e,count);
    for (i=0;i<oso_count;++i)
        if (oso_same_edge(&e,oso_rules+i)) oso_dispatch(oso_rules+i);
}

static void visit(int diagnostic)
{
    static MTH3D_tdstVector positions[4];
    static DNM_tdstDynamics support[4]={{1},{1},{1},{1}};
    FILE *rules=tmpfile();
    int i;
    assert(rules);
    oso_director_reset();
    oso_guardian_fight_reset();
    strcpy(g_stEngineStructure.szLevelName,"Helic_30");
    g_stEngineStructure.stEngineTimer.ulTrameNumber=1;
    guest=party_pause=placements=0;
    captured=NULL;
    roster=3;
    reserved=0;
    oso_life=(OsoLife){0};
    memset(oso_returns,0,sizeof oso_returns);
    oso_new_deaths=0;
    for (i=0;i<4;i++) {
        players[i].data=(FixtureData){0,0,0,12,12,GAM_C_Active};
        players[i].hGlobalMatrix=players[i].hLocalMatrix=&positions[i];
        players[i].sector=&sector;
        players[i].hFatherDyn=&world;
        players[i].object.h_Dynam=&support[i];
    }
    oso_life_sync_roster();
    intro.data=(FixtureData){29,16,20,0,0,46};
    level.data=(FixtureData){12,2,12,0,0,46};
    controller.data=(FixtureData){13,11,13,45,45,46};
    world.hFirstElementDyn=&controller;
    inactive.hFirstElementDyn=NULL;
    cell=0;
    readable=1;
    fputs("Helic_30 30 16 20 0 1 6 SCENE 2\n"
          "Helic_30 30 16 20 0 4 2 END_SCENE 2\n",rules);
    if (diagnostic) fputs("Helic_30 14 11 13 0 1 2 BOSS 9001\n",rules);
    rewind(rules);
    oso_ready=1;
    oso_count=oso_read_rules(rules);
    fclose(rules);
    assert(oso_count==2+diagnostic);
    oso_director_visit();
    hero_reflex=14;
    observe(1,&intro,0,1,6,6);
    assert(oso_cut && oso_cut_group==2);
    observe(3,&intro,0,6,4,6);
}

static void handoff(void)
{
    observe(631,&intro,0,4,2,6);
    assert(!oso_cut && !oso_life.token);
    hero_reflex=4;
    observe(631,players,1,14,4,14);
}

static void body(unsigned long frame, unsigned from, unsigned to, unsigned hp)
{
    controller.data.ucHitPoints=hp;
    observe(frame,&controller,0,from,to,7);
}

static void flush_at(unsigned long frame)
{
    g_stEngineStructure.stEngineTimer.ulTrameNumber=frame;
    oso_guardian_fight_flush();
    oso_release_encounter();
}

static void start(void)
{
    visit(0);
    handoff();
    body(727,1,2,45);
    assert(oso_guardian_fight_bound() && oso_group==1159 && oso_life.token==oso_outer);
    assert(oso_boss_active() && oso_life.participants==3);
}

static void reactions(void)
{
    /* r2awrafy: omit ordinary attack cycles returning to the same behavior. */
    body(1969,2,5,32);
    observe(1976,&level,0,4,5,9);
    body(2151,5,3,32);
    body(3239,3,5,19);
    body(3439,5,3,19);
    body(3467,3,2,19);
    body(4969,2,7,6);
}

static void deactivate(void)
{
    cell|=64;
    controller.data.ucMiscFlags=43;
    flush_at(5017); /* KillPerso can precede the hierarchy update. */
    world.hFirstElementDyn=NULL;
    inactive.hFirstElementDyn=&controller;
}

static void stop(void)
{
    g_stEngineStructure.stEngineTimer.ulTrameNumber=5026;
    oso_guardian_world_bit(&level);
    assert(oso_guardian_outro.stopped);
    assert(oso_life.token && !oso_terminal_token);
    oso_guardian_fight_flush();
    assert(oso_life.token && !oso_terminal_token);
}

static void test_recorded_finish(void)
{
    char trace[512]={0};
    visit(0);
    handoff();
    oso_serial=1;
    oso_trace=tmpfile();
    assert(oso_trace);
    body(727,1,2,45);
    reactions();
    assert(oso_guardian_fight.hits==3 && oso_life.token==2);
    flush_at(5016);
    assert(!oso_guardian_fight.deactivated);
    deactivate();
    flush_at(5025);
    assert(oso_guardian_fight.deactivated==5017 && oso_guardian_fight_bound());
    oso_guardian_world_bit(&intro);
    assert(!oso_guardian_outro.stopped);
    stop();
    assert(oso_stage==OSO_ENCOUNTER_ENDING);
    oso_release_encounter();
    flush_at(6600);
    assert(oso_stage==OSO_ENCOUNTER_RELEASED && oso_terminal_token==2);
    assert(!oso_outer && !oso_life.token && !oso_final_group && !placements);
    assert(controller.data.ucHitPoints==6 && controller.data.ucMiscFlags==43 && cell==64);
    rewind(oso_trace);
    assert(fread(trace,1,sizeof trace-1,oso_trace)>0);
    fclose(oso_trace);
    oso_trace=NULL;
    assert(!strcmp(trace,"GUARDIAN 727 BEGIN 1159 2\n"
                         "GUARDIAN 5017 DEACTIVATED 1159 2\n"
                         "CONTROL_BIT 5026 13 2 12 17\n"
                         "GUARDIAN 5026 END 1159 2\n"
                         "RELEASE 5026 1159 2 3 0\n"));
}

static void test_activation(void)
{
    int i;
    for (i=0;i<12;++i) {
        visit(0);
        if (i!=0) handoff();
        switch (i) {
        case 1: oso_guardian_fight_reset(); break;
        case 2: cell=64; break;
        case 3: readable=0; break;
        case 4: party_pause=1; break;
        case 5: guest=1; break;
        case 6: controller.data.otObjectModelType++; break;
        case 7: controller.data.ucMiscFlags=43; break;
        case 8: controller.data.ucHitPoints--; break;
        case 9: oso_new_deaths=3; break;
        case 10: strcpy(g_stEngineStructure.szLevelName,"Helic_31"); break;
        }
        observe(727,&controller,0,1,2,i==11 ? 8 : 7);
        assert(!oso_outer && !oso_life.token);
    }
    visit(0);
    observe(631,&intro,0,4,2,6);
    hero_reflex=4;
    observe(632,players,1,14,4,14);
    body(727,1,2,45);
    assert(!oso_outer);
    visit(1);
    handoff();
    body(727,1,2,45);
    assert(oso_group==9001 && !oso_guardian_fight.token);
    reactions();
    deactivate();
    stop();
    oso_release_encounter();
    assert(oso_group==9001 && oso_life.token==oso_outer && oso_stage==OSO_ENCOUNTER_ACTIVE);
}

static void test_incomplete_finish(void)
{
    int i;
    for (i=0;i<15;++i) {
        start();
        if (i==0) body(1969,2,7,32);         /* early 7 */
        if (i==1) body(1969,2,5,33);         /* wrong damage */
        if (i==2) body(1969,2,5,32);         /* duplicate 5 */
        if (i==3) cell=64;                   /* pre-earned key */
        if (i==4) {
            body(1969,2,5,32);
            body(1969,5,3,32);
            body(1969,3,5,19);              /* same-frame pair */
            assert(oso_guardian_fight.invalid);
        }
        reactions();
        if (i==5) {
            cell=64;
            flush_at(5016);                  /* key without deactivation */
        }
        if (i==6) {
            controller.data.ucMiscFlags=43;
            flush_at(5016);                  /* deactivation without key */
        }
        if (i==7) world.hFirstElementDyn=NULL;
        if (i==8) controller.data.otObjectFamilyType++;
        if (i==9) readable=0;
        if (i==10) oso_guardian_world_bit(&level);
        if (i==11) controller.data.ucHitPoints=0;
        if (i==13) observe(5016,&level,0,5,6,9);
        if (i==14) body(5016,7,2,6);
        deactivate();
        if (i==12) cell=0;
        if (i==13) {
            oso_guardian_world_bit(&level);
            assert(!oso_guardian_outro.stopped);
            flush_at(5026);
        } else stop();
        oso_release_encounter();
        assert(oso_stage==OSO_ENCOUNTER_ACTIVE && oso_life.token && !oso_terminal_token);
    }
    start();
    reactions();
    deactivate();
    flush_at(99999); /* No timeout victory. */
    assert(oso_guardian_fight_bound());
    oso_director_reset();
    oso_guardian_fight_reset();
    assert(!oso_life.token && !oso_terminal_token && !oso_guardian_fight.body);
}

static void test_pool_changes(void)
{
    start();
    body(1969,2,5,32);
    observe(1976,&level,0,4,5,9);
    roster=1;
    reserved=2;
    oso_life_sync_roster();
    controller.data.ucHitPointsMax=30;
    body(2151,5,3,21);
    roster=3;
    reserved=0;
    oso_life_sync_roster();
    controller.data.ucHitPointsMax=45;
    body(3239,3,5,19);
    body(3439,5,3,19);
    body(3467,3,2,19);
    roster=1;
    oso_life_sync_roster();
    controller.data.ucHitPointsMax=30;
    body(4969,2,7,0); /* 19/45 projects to 13/30. Zero alone cannot finish. */
    flush_at(5016);
    assert(oso_guardian_fight_bound() && !oso_guardian_fight.deactivated);
    deactivate();
    stop();
    oso_release_encounter();
    assert(oso_stage==OSO_ENCOUNTER_RELEASED && !oso_life.token);
}

static void test_deferred_release(void)
{
    unsigned long token;
    start();
    token=oso_life.token;
    reactions();
    deactivate();
    oso_life_notify(players+1);
    tick(1);
    roster=5; /* P2 dead, P3 arrives, P1 still alive. */
    oso_life_sync_roster();
    assert(oso_life.dead==4 && oso_combat_roster()==1);
    roster=4;
    reserved=1;
    oso_life_sync_roster();
    assert(oso_encounter_waiting());
    stop();
    assert(oso_guardian_fight_bound());
    roster=5;
    reserved=0;
    oso_life_sync_roster();
    party_pause=1;
    flush_at(5027);
    assert(oso_guardian_fight_bound() && oso_life.token==token);
    party_pause=0;
    captured=players; /* Pending lethal reaction: P3 cannot release the fight. */
    flush_at(5028);
    assert(oso_stage==OSO_ENCOUNTER_ENDING && oso_life.token==token);
    captured=NULL;
    flush_at(5029);
    assert(oso_terminal_token==token && !oso_life.token && oso_life.dead==4 && !placements);
    tick(15);
    assert(!oso_life.dead && placements==1);

    start();
    reactions();
    deactivate();
    stop();
    oso_life_notify(players);
    oso_life_notify(players+1);
    tick(1);
    assert(oso_life_wiped() && oso_life.token && !oso_terminal_token);
    oso_campaign_boundary("WIPE",5027,"Helic_30",0);
    flush_at(5028);
    assert(oso_stage==OSO_ENCOUNTER_DEFEATED && !oso_terminal_token);
}

int main(void)
{
    test_recorded_finish();
    test_activation();
    test_incomplete_finish();
    test_pool_changes();
    test_deferred_release();
    puts("PASS Guardian activation, reactions, deactivation, bit and deferred release");
    return 0;
}
