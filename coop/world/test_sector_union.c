/* Exercise the GameEng sector decisions without allocating engine objects. */
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcmp
#endif
#include "../abilities/oso_grapple_progress.h"
static unsigned long GAM_g_ulEngineTrameNumber;
static struct Actor *finishing;
static struct Actor *oso_panel_animation_sector(long id)
{
    return id==19 ? finishing : NULL;
}
int oso_world_cell_value(unsigned index,unsigned *value)
{
    *value=0;
    return index==34;
}
#include "test_sector_fixture.h"

static HIE_tdstSuperObject adjacent, shared, distant, moved, fourth;
static float pos[4];

/* The native updater assigns the current main sector after comparing roots. */
static void update(int changed, int count)
{
    assert(oso_sector_changed(&native) == changed);
    g_hSOCurrentMainSector = &native;
    if (changed) oso_sector_reenter();
    assert(oso_sectors.count == count);
    assert(oso_sectors.root[0] == &native);
}

static void host_checks(void)
{
    active = 15;
    update(1, 1);
    assert(oso_sector_was_active(&native, 0) && !oso_sector_was_active(&native, 7));
    update(1, 4);
    update(0, 4);
    assert(!native.resets && !adjacent.resets && !distant.resets);
    assert(remote.resets == 1 && moved.resets == 1 && fourth.resets == 1);
    assert(shared.resets == 1);  /* shared by two secondary roots */
    assert(oso_sector_retained(&remote) && oso_sector_retained(&shared));
    assert(!oso_sector_retained(&distant));  /* two hops */
    assert(!oso_sector_retained(&native) && !oso_sector_retained(&adjacent));
    assert(!oso_sector_retained(NULL));

    heroes[1].object.h_SectInfo = &moved;
    heroes[2].object.h_SectInfo = &remote;
    update(0, 4);  /* same roots in another seat order */
    active = 6;    /* P1's template remains, P4 disconnected */
    update(1, 3);
    assert(!oso_sector_retained(&fourth));
    host_dead = 2;
    update(1, 2);
    assert(!oso_sector_retained(&moved));
    assert(shared.resets == 1 && moved.resets == 1);

    /* P3 moves while the main sector is stationary. A wrapped time stamp
       must not make an uncovered sector appear to have been active. */
    moved.counter = 7;
    heroes[2].object.h_SectInfo = &moved;
    update(1, 2);
    assert(moved.resets == 2 && shared.resets == 1);
    assert(remote.resets == 1 && fourth.resets == 1);
    assert(oso_sector_was_active(&remote, 7));
    assert(oso_sector_was_active(&shared, 7));
    assert(!oso_sector_was_active(&moved, 7));
    assert(!oso_sector_retained(&remote) && oso_sector_retained(&moved));

    heroes[2].health.ucHitPoints = 0;
    update(1, 1);
    heroes[2].health.ucHitPoints = 12;
    heroes[2].health.ucMiscFlags |= GAM_C_DesactivateAtAll;
    update(0, 1);
    heroes[2].health.ucMiscFlags = GAM_C_Active;
    heroes[2].hGlobalMatrix = NULL;
    update(0, 1);
    heroes[2].hGlobalMatrix = &pos[2];
    heroes[2].object.h_SectInfo = NULL;
    update(0, 1);
    heroes[2].object.h_SectInfo = &moved;
    update(1, 2);

    /* Initeng resets this pointer even when the map name and addresses repeat. */
    g_hSOCurrentMainSector = NULL;
    assert(!oso_sector_retained(&moved));
    update(1, 1);
    assert(oso_previous_sectors.count == 0);
    update(1, 2);
    host_dir = NULL;
    update(1, 1);
}

static void guest_checks(void)
{
    local = oso_view_slot = 3;
    heroes[2].object.h_SectInfo = &native;
    heroes[1].object.h_SectInfo = &remote;
    active = network = 6;
    tick = 42;
    update(1, 2);  /* host_dead still includes P2, guest_dead does not */
    guest_dead = 2;
    update(1, 1);
    guest_dead = 0;
    update(1, 2);
    network = 4;  /* network changed before the actor table caught up */
    update(1, 1);
    network = 6;
    tick = 0;
    update(0, 1);
    tick = 43;
    level = NULL;
    update(0, 1);
    level = "Other";
    update(0, 1);
    level = "Map";
    oso_view_slot = 0;
    update(0, 1);
    oso_view_slot = 3;
    oso_view_actors[1] = &heroes[0];
    update(0, 1);
    oso_view_actors[1] = &heroes[1];
    update(1, 2);
    assert(oso_sector_retained(&shared));
    heroes[1].object.h_SectInfo = NULL;
    update(1, 1);
    assert(!oso_sector_retained(&shared));
    heroes[1].object.h_SectInfo = &remote;
    update(1, 2);
    assert(oso_sector_retained(&shared));
    heroes[1].object.h_SectInfo = &adjacent;
    update(1, 2);
    assert(adjacent.resets == 0);  /* already covered by the native root */
    tick = 0;
    update(1, 1);
}

static void passenger_checks(void)
{
    HIE_tdstSuperObject board={0},other={0};
    board.hFatherDyn=gp_stDynamicWorld;
    board.hFirstElementDyn=&heroes[1];
    board.health.platform=1;
    board.health.ucMiscFlags=GAM_C_Active;
    board.hGlobalMatrix=pos;
    board.object.h_SectInfo=&distant;
    host_dir="host";
    host_dead=guest_dead=0;
    active=network=15;
    heroes[0].object.h_SectInfo=&native;
    heroes[1].object.h_SectInfo=&remote;
    heroes[2].object.h_SectInfo=&moved;
    heroes[3].object.h_SectInfo=&fourth;
    tick=64;
    for (int guest=0;guest<=1;guest++) {
        local=oso_view_slot=guest;
        update(guest==0,4);
        heroes[1].hFatherDyn=&board;
        assert(!oso_keep_occupied_platform(&board)); /* scripted parent */
        heroes[1].support=&board;
        assert(oso_keep_occupied_platform(&board));
        assert(!oso_keep_occupied_platform(&other));
        assert(!oso_sector_retained(&distant)); /* no additional roots */
        update(0,4);
        heroes[3].support=heroes[3].hFatherDyn=&board;
        heroes[1].support=heroes[1].hFatherDyn=NULL;
        board.hFirstElementDyn=&heroes[3];
        update(0,4);
        assert(oso_keep_occupied_platform(&board));
        board.health.ucMiscFlags|=GAM_C_Always;
        assert(!oso_keep_occupied_platform(&board));
        board.health.ucMiscFlags=GAM_C_Active;
        board.health.otObjectPersonalType=C_AlwaysObjectType;
        assert(!oso_keep_occupied_platform(&board));
        board.health.otObjectPersonalType=118;
        host_dead=guest_dead=8;
        assert(!oso_keep_occupied_platform(&board));
        host_dead=guest_dead=0;
        if (guest) {
            network=7;
            assert(!oso_keep_occupied_platform(&board));
            network=15;
            level="Other";
            assert(!oso_keep_occupied_platform(&board));
            level="Map";
        }
        heroes[3].support=heroes[3].hFatherDyn=NULL;
        board.hFirstElementDyn=&heroes[1];
        assert(!oso_keep_occupied_platform(&board));
        update(1,4); /* re-cull the board after last dismount, same roots */
        update(0,4);
    }
}

static void panel_checks(void)
{
    local=host_dead=0;
    host_dir="host";
    strcpy(g_stEngineStructure.szLevelName,"Bast_22");
    heroes[1].object.h_SectInfo=&remote;
    for (int scenario=0;scenario<8;scenario++) {
        int keep=scenario<3;
        oso_grapple_progress_reset();
        active=3;
        update(1,2);
        finishing=&shared;
        oso_grapple_progress_edge("Bast_22",45,29,35,0,1,6);
        oso_grapple_progress_edge("Bast_22",48,32,38,0,1,2);
        oso_grapple_progress_edge("Bast_22",23,14,18,0,2,3);
        oso_grapple_progress_edge("Bast_22",22,14,18,0,2,3);
        if (scenario!=3) oso_grapple_progress_edge("Bast_22",19,14,18,0,2,3);
        GAM_g_ulEngineTrameNumber=5479;
        update(0,2);
        active=1; /* P2 has left, P1 remains far away. */
        GAM_g_ulEngineTrameNumber=5550;
        if (scenario==4) finishing=&distant; /* never activated by P2 */
        if (scenario==5) oso_grapple_progress_reset();
        if (scenario==6) scene=1;
        if (scenario==7) active=0;
        update(!keep,keep ? 2 : 1);
        scene=0;
        if (keep) {
            assert(oso_sector_retained(&shared) && !oso_sector_retained(&distant));
            GAM_g_ulEngineTrameNumber=5671;
            update(0,2);
            if (scenario==0) finishing=NULL; /* native retirement */
            if (scenario==1) oso_grapple_progress_edge("Bast_22",48,32,38,0,2,3);
            if (scenario==2) GAM_g_ulEngineTrameNumber=5479+360;
            update(1,1);
        }
        assert(!oso_grapple_checkpoint_due());
    }
}

int main(void)
{
    int i;
    native.neighbors[0] = &adjacent;
    remote.neighbors[0] = &shared;
    moved.neighbors[0] = &shared;
    shared.neighbors[0] = &distant;
    heroes[0].object.h_SectInfo = &native;
    heroes[1].object.h_SectInfo = &remote;
    heroes[2].object.h_SectInfo = &moved;
    heroes[3].object.h_SectInfo = &fourth;
    for (i = 0; i < 4; ++i) {
        heroes[i].health.ucHitPoints = 12;
        heroes[i].health.ucMiscFlags = GAM_C_Active;
        heroes[i].hGlobalMatrix = &pos[i];
        oso_view_actors[i] = &heroes[i];
    }
    host_checks();
    guest_checks();
    passenger_checks();
    panel_checks();
    puts("Sector union host, guest and reload checks passed");
    return 0;
}
