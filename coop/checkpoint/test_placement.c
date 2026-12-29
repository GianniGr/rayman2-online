/* Exercise the same party placement policy as the native checkpoint hook. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#ifndef _WIN32
#define _stricmp strcmp
#endif
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; unsigned long tick; } OsoStand;
typedef struct { int id; } HIE_tdstSuperObject;
static HIE_tdstSuperObject actors[4], *roster[4];
static unsigned mask,dead_mask,unsteady;
static int sector, *SECT_hFatherSector=&sector;
static struct { char szLevelName[16]; HIE_tdstSuperObject *g_hMainActor; }
    g_stEngineStructure={"Water_10",actors};
static int wiped,hero_reflex,status_value;
static uint64_t lease=1;
static unsigned long primary=1;
#define oso_actor_generation(n) lease
#define oso_owner_id(i) primary
static int test_status(void) { return status_value; }
#define oso_life_wiped() wiped
#define oso_reflex(actor,n) ((actor)==actors && (n)==hero_reflex)
#define oso_player_actor(n) roster[(n)-1]
#define oso_active_roster() mask
#define oso_dead_mask() dead_mask
static int oso_cp_valid(MTH3D_tdstVector p)
{
    return fabs(p.xX)<=1e6 && fabs(p.xY)<=1e6 && fabs(p.xZ)<=1e6;
}
static double oso_cp_distance(MTH3D_tdstVector a,MTH3D_tdstVector b)
{
    double x=a.xX-b.xX,y=a.xY-b.xY,z=a.xZ-b.xZ;
    return x*x+y*y+z*z;
}
static int *SECT_fn_hResearchInWhatSectorIAm(int *root,MTH3D_tdstVector *p)
{
    return p->xZ>=0 ? root : NULL;
}
static OsoStand *oso_last_support(int seat,OsoStand *floor)
{
    assert(mask & (1u<<seat));
    return unsteady&(1u<<seat) ? NULL : floor;
}
#define OSO_PICKUPS_H 1
#define OSO_CREDIT_H 1
#define OSO_HAS_ENTRY 1
#include "../world/oso_credit_ledger.h"
static unsigned long oso_cage_granted_at[OSO_CAGE_COUNT];
#define observed_at oso_cage_granted_at[0]
#define second_at oso_cage_granted_at[1]
static unsigned world_cell,lum_cell,gate_cell,lum_award;
static unsigned long lum_at;
unsigned long oso_first_gate_lum_tick(void) { return lum_at; }
static unsigned oso_yellow_award(unsigned long id) { assert(id==81); return lum_award; }
static int oso_yellow_count(void) { return (int)lum_award; }
static int registered;
static unsigned expected_cell=26;
static int oso_world_required(void) { return registered; }
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==expected_cell || index==36 || index==43);
    *value=index==43 ? lum_cell : index==36 ? gate_cell : world_cell;
    return registered;
}
#include "oso_placement.h"

static void arm_flight(const char *level)
{
    memset(&oso_cp_opening,0,sizeof oso_cp_opening);
    oso_cp_flight=OSO_FLIGHT_START;
    oso_cp_open_arm(level,oso_cp_flight_status,300);
}

static void arm_water(void) { arm_flight("Water_10"); }

static void learn30_opening(void)
{
    unsigned n;
    HIE_tdstSuperObject portal={75};
    strcpy(g_stEngineStructure.szLevelName,"Learn_30");
    mask=15;
    roster[0]=actors;
    arm_flight("Learn_30");
    /* earned-drop-0c9hxssc: frame 2 is a script write with no behavior
     * edge. The first public tick must wait through that write and I4. */
    for (n=1;n<220;n++) {
        if (n==1) oso_cp_open_edge(actors,1,0,0,1,1,14);
        if (n==3) oso_cp_open_edge(&portal,75,28,39,0,1,4);
        if (n==184) {
            oso_cp_open_edge(actors,1,0,0,1,14,5);
            oso_cp_open_edge(actors,1,0,0,1,5,3);
        }
        if (n==185) oso_cp_open_edge(&portal,75,28,39,0,4,7);
        if (n==188) oso_cp_open_edge(&portal,75,28,39,0,7,2);
        assert(oso_cp_open_wait() && oso_cp_open_hold());
    }
    oso_cp_open_edge(actors,1,0,0,1,3,1);
    oso_cp_open_edge(actors,1,0,0,1,1,4);
    hero_reflex=4;
    assert(!oso_cp_open_wait() && oso_cp_opening.stage==OSO_CP_OPEN_READY);
    arm_flight("Learn_30");
    oso_cp_open_edge(actors,1,0,0,1,1,14);
    assert(oso_cp_open_wait());
    oso_cp_open_edge(&portal,75,28,39,0,1,4);
    oso_cp_open_edge(actors,1,0,0,1,14,3);
    assert(oso_cp_open_wait() && !oso_cp_open_hold());
    /* Distant marker 48: no portal, a direct fall still needs landing. */
    arm_flight("Learn_30");
    oso_cp_open_edge(actors,1,0,0,1,1,14);
    assert(oso_cp_open_wait());
    oso_cp_open_edge(actors,1,0,0,1,14,3);
    assert(oso_cp_open_wait());
    oso_cp_open_edge(actors,1,0,0,1,3,1);
    oso_cp_open_edge(actors,1,0,0,1,1,4);
    assert(!oso_cp_open_wait() && oso_cp_opening.stage==OSO_CP_OPEN_READY);
    oso_cp_opening.stage=OSO_CP_OPEN_OFF;
}

static void glob_opening(void)
{
    HIE_tdstSuperObject intro={37},level={22},other={37};
    unsigned n,trial;
    strcpy(g_stEngineStructure.szLevelName,"GLob_10");
    roster[0]=actors;
    for (trial=0;trial<15;trial++) for (mask=1;mask<=15;mask++) {
        memset(&oso_cp_opening,0,sizeof oso_cp_opening);
        memset(&oso_glob_open,0,sizeof oso_glob_open);
        oso_cp_open_arm("GLob_10",oso_cp_glob_status,360);
        if (!(mask&1)) { assert(!oso_cp_opening.stage); continue; }
        hero_reflex=14;
        if (trial==1) {
            assert(!oso_cp_open_wait() && !oso_cp_opening.stage);
            continue;
        }
        for (n=1;n<=316;n++) {
            if (n==1) {
                oso_cp_open_edge(actors+1,1,0,0,1,1,14);
                oso_cp_open_edge(actors,1,0,0,1,1,14);
            }
            if (n==2) oso_cp_open_edge(&intro,37,18,trial==2 ? 36 : 35,0,1,4);
            if (n==7) oso_cp_open_edge(actors,1,0,0,1,14,3);
            if (n==9) {
                oso_cp_open_edge(actors,1,0,0,0,3,11);
                oso_cp_open_edge(actors,1,0,0,1,3,2);
                oso_cp_open_edge(trial==3 ? &other : &intro,37,18,35,0,4,2);
            }
            if (n==314) {
                oso_cp_open_edge(actors,1,0,0,1,2,14);
                oso_cp_open_edge(actors,1,0,0,1,14,4);
                hero_reflex=(trial==4 || trial>=13) ? 3 : 4;
                if (trial==5) oso_cp_open_edge(&level,22,2,21,0,1,2);
            }
            if (n==315) oso_cp_open_edge(&intro,37,18,35,0,2,3);
            if (n==316 && trial!=6 && trial!=11 && trial!=12)
                oso_cp_open_edge(trial==7 ? &intro : &level,22,2,trial==8 ? 20 : 21,0,1,2);
            if (n==316 && trial==9) ++lease;
            if (n==316 && trial==10) ++primary;
            if (n==316 && !trial) {
                assert(!oso_cp_open_wait() && oso_cp_opening.stage==OSO_CP_OPEN_READY);
                break;
            }
            assert(oso_cp_open_wait());
            if (!oso_cp_open_hold()) {
                assert(trial==2 || trial==3 || trial==5 || (trial>=7 && trial<=10));
                break;
            }
        }
        if (trial>=11) {
            unsigned last=(trial==11 || trial==13) ? 360 : 361;
            assert(n==317);
            for (;n<last;n++) assert(oso_cp_open_wait() && oso_cp_open_hold());
            assert(oso_cp_opening.frames==last-1);
            if (trial<=12) oso_cp_open_edge(&level,22,2,21,0,1,2);
            else hero_reflex=4;
            assert(oso_glob_open.step==9);
            if (last==360)
                assert(!oso_cp_open_wait() && oso_cp_opening.stage==OSO_CP_OPEN_READY);
            else
                assert(oso_cp_open_wait() && !oso_cp_open_hold());
        } else if (trial==4 || trial==6) {
            assert(n==317);
            for (;n<=360;n++) assert(oso_cp_open_wait() && oso_cp_open_hold());
            assert(oso_cp_open_wait() && !oso_cp_open_hold());
        } else assert(n<=316);
    }
    memset(&oso_cp_opening,0,sizeof oso_cp_opening);
    puts("PASS GLob_10: 15 rosters, native handback and World initialization, 10 controls, controller/reflex 360 accepted 361 refused");
}


static void opening(void)
{
    unsigned n;
    roster[0]=actors;
    for (mask=1;mask<=15;mask++) {
        arm_water();
        if (!(mask&1)) {
            assert(!oso_cp_opening.stage);
            continue;
        }
        assert(oso_cp_opening.stage==OSO_CP_OPEN_ARMED);
        oso_cp_open_edge(actors+1,1,0,0,1,1,14);
        oso_cp_open_edge(actors,1,0,0,0,1,14);
        assert(oso_cp_opening.stage==OSO_CP_OPEN_ARMED);
        oso_cp_open_edge(actors,1,0,0,1,1,14);
        /* Recorded Water_10 startup. No publish until release at local 212. */
        for (n=1;n<212;n++) {
            if (n==184) {
                oso_cp_open_edge(actors,1,0,0,1,14,5);
                oso_cp_open_edge(actors,1,0,0,1,5,3);
            }
            assert(oso_cp_open_wait() && oso_cp_open_hold());
        }
        oso_cp_open_edge(actors,1,0,0,1,3,1);
        oso_cp_open_edge(actors,1,0,0,1,1,4);
        hero_reflex=3; assert(oso_cp_open_wait());
        hero_reflex=4; assert(!oso_cp_open_wait());
    }
    mask=1;
    arm_water();
    assert(!oso_cp_open_wait() && !oso_cp_open_hold());
    arm_water();
    oso_cp_open_edge(actors,1,0,0,1,1,14);
    assert(oso_cp_open_wait() && oso_cp_open_hold());
    oso_cp_open_edge(actors,1,0,0,1,14,4);
    assert(oso_cp_open_wait() && !oso_cp_open_hold());
    arm_water();
    oso_cp_open_edge(actors,1,0,0,1,1,14);
    for (n=0;n<300;n++) assert(oso_cp_open_wait() && oso_cp_open_hold());
    assert(!oso_cp_open_hold());
    arm_water();
    oso_cp_open_edge(actors,1,0,0,1,1,14);
    wiped=1; assert(!oso_cp_open_hold()); wiped=0;
    arm_water(); ++primary; assert(oso_cp_open_wait() && !oso_cp_open_hold());
    arm_water(); ++lease; assert(oso_cp_open_wait() && !oso_cp_open_hold());
    arm_water(); roster[0]=NULL; assert(!oso_cp_open_hold()); roster[0]=actors;
    strcpy(g_stEngineStructure.szLevelName,"Other");
    assert(!oso_cp_open_hold());
    arm_water();
    assert(!oso_cp_opening.stage);

    /* A second adapter cannot consume the Water_10 signal or inherit its
     * timeout. Test the transport lifecycle with a controlled status source.
     * The actual Learn_10 recognition is exercised by test_landing.c. */
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    arm_water(); assert(!oso_cp_opening.stage);
    oso_cp_open_arm("Learn_10",test_status,1800);
    oso_cp_open_edge(actors,1,0,0,1,1,14);
    assert(oso_cp_flight==OSO_FLIGHT_START);
    for (n=0;n<1532;n++) assert(oso_cp_open_wait() && oso_cp_open_hold());
    status_value=1;
    assert(!oso_cp_open_wait() && oso_cp_opening.stage==OSO_CP_OPEN_READY);
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    assert(oso_cp_open_wait() && !oso_cp_open_hold());
    oso_cp_opening.stage=OSO_CP_OPEN_OFF;
    oso_cp_open_arm("Learn_10",test_status,1800);
    assert(!oso_cp_opening.stage);
    /* Cold Ski_10 #50: a first-frame restore was overwritten on turn 2. */
    strcpy(g_stEngineStructure.szLevelName,"Ski_10");
    for (mask=1;mask<=15;mask++) {
        arm_flight("Ski_10");
        if (!(mask&1)) { assert(!oso_cp_opening.stage); continue; }
        for (n=1;n<=220;n++) {
            if (n==1) oso_cp_open_edge(actors,1,0,0,1,1,14);
            if (n==184) {
                oso_cp_open_edge(actors,1,0,0,1,14,5);
                oso_cp_open_edge(actors,1,0,0,1,5,3);
            }
            if (n==220) {
                oso_cp_open_edge(actors,1,0,0,1,3,1);
                oso_cp_open_edge(actors,1,0,0,1,1,4);
                hero_reflex=4;
                assert(!oso_cp_open_wait() && oso_cp_opening.stage==OSO_CP_OPEN_READY);
            } else assert(oso_cp_open_wait() && oso_cp_open_hold());
        }
    }
    mask=1;
    oso_cp_opening.stage=OSO_CP_OPEN_OFF;
    learn30_opening();
    glob_opening();
}

static void markers(void)
{
    MTH3D_tdstVector anchor={100,10,5},pos[4],origin[4];
    OsoStand floor[4];
    int i,owner,supported[4]={1,1,1,1};
    for (mask=1;mask<=15;mask++) for (owner=0;owner<4;owner++) {
        if (!(mask&(1u<<owner))) continue;
        for (i=0;i<4;i++) {
            pos[i]=origin[i]=floor[i].pos=anchor;
            pos[i].xX+=1.4f;
            origin[i].xX-=12;
            floor[i].pos.xX+=2.5f;
        }
        unsteady=mask & ~(1u<<owner);
        oso_cp_origin.active=0;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==owner);
        for (i=0;i<4;i++) if (i!=owner)
            assert(!oso_cp_distance(pos[i],floor[owner].pos));
        oso_cp_remember_origin(pos);
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==-1);
        oso_cp_remember_origin(origin);
        dead_mask=1u<<owner;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==-1);
        dead_mask=0;
        wiped=1;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==-1);
        wiped=0;
        floor[owner].pos=pos[owner]; /* Stationary beside a newly loaded marker. */
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==-1);
        floor[owner].pos.xX+=1.1f;
        floor[owner].pos.xZ=-1;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==-1);
        floor[owner].pos.xZ=5;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==owner);
        assert(oso_cp_overlap_positions(pos,mask^1u,anchor,floor,supported,0)==-1);
    }
    /* A stationary P1 near a later marker need not block an arriving P4. */
    mask=9;
    unsteady=0;
    pos[0]=floor[0].pos=anchor;
    pos[3]=anchor;
    pos[3].xX+=1.45f;
    floor[3].pos=pos[3];
    floor[3].pos.xX+=1.1f;
    assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,0)==3);
    assert(!oso_cp_distance(pos[0],anchor));
    assert(!oso_cp_distance(pos[1],floor[3].pos));
    oso_cp_origin.active=0;
}

static void returns(void)
{
    MTH3D_tdstVector anchor={100,10,5},pos[4],before[4];
    OsoStand floor[4];
    int i,owner,supported[4]={1,1,1,1};
    for (mask=1;mask<=15;mask++) for (owner=0;owner<4;owner++) {
        if (!(mask&(1u<<owner))) continue;
        /* Everyone else stayed put while this player went to another
         * checkpoint. Even a new stationary sample cannot take it back. */
        for (i=0;i<4;i++) {
            pos[i]=floor[i].pos=anchor;
            floor[i].tick=9000;
        }
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,100)==-1);
        pos[owner].xX+=.5f;
        floor[owner].pos.xX+=1.5f;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,100)==-1);
        floor[owner].pos.xX+=.5f;
        memcpy(before,pos,sizeof pos);
        for (floor[owner].tick=99;floor[owner].tick<=100;floor[owner].tick++)
            assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,100)==-1);
        unsteady=1u<<owner;
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,100)==-1);
        unsteady=0;
        assert(!memcmp(before,pos,sizeof pos));
        /* A failed publication leaves this approach available for retry. */
        for (i=0;i<2;i++) {
            memcpy(pos,before,sizeof pos);
            assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,100)==owner);
        }
        for (i=0;i<4;i++)
            assert(!oso_cp_distance(pos[i],mask&(1u<<i) ? before[i] : floor[owner].pos));
        assert(oso_cp_overlap_positions(pos,mask,anchor,floor,supported,104)==-1);
    }
}

int main(void)
{
    MTH3D_tdstVector anchor={100,10,0},p[4],unsafe={100,10,-1};
    HIE_tdstSuperObject *heroes[4];
    OsoStand floor[4];
    int i,j,owner,supported[4]={1,1,1,1};
    unsigned long key=0;
    assert(oso_cp_decode("CP1 Water_10 19 1 2 3 4 5 6",p,&key));
    assert(key==19 && !oso_cp_distance(p[0],p[2]) && !oso_cp_distance(p[1],p[3]));
    assert(!oso_cp_decode("CP2 Water_10 19 1 2 3 4 5 6",p,&key));
    assert(!oso_cp_decode("CP1 Other 19 1 2 3 4 5 6",p,&key));
    assert(!oso_cp_decode("CP1 Water_10 0 1 2 3 4 5 6",p,&key));
    assert(!oso_cp_decode("CP1 Water_10 1 1 2 3 4 5 6 7",p,&key));
    assert(!oso_cp_decode("CP2 Water_10 1 1 2 3 4 5 6 7 8 9 10 11 1e9",p,&key));
    assert(oso_cp_decode("CP2 Water_10 20 1 2 3 4 5 6 7 8 9 10 11 12",p,&key));
    for (i=0;i<4;i++) assert(p[i].xX==1+i*3 && p[i].xY==2+i*3 && p[i].xZ==3+i*3);
    SECT_hFatherSector=NULL;
    assert(!oso_cp_target(anchor));
    assert(!oso_cp_decode("CP1 Water_10 19 1 2 3 4 5 6",p,&key));
    SECT_hFatherSector=&sector;
    assert(!oso_cp_roster(heroes,0));
    for (mask=1;mask<=15;mask++) {
        for (i=0;i<4;i++) roster[i]=heroes[i]=(mask&(1u<<i)) ? actors+i : NULL;
        assert(oso_cp_roster(heroes,mask));
        assert(!oso_cp_roster(heroes,mask^1u));
        for (i=0;i<4;i++) {
            heroes[i]=heroes[i] ? NULL : actors+i;
            assert(!oso_cp_roster(heroes,mask));
            heroes[i]=roster[i];
            if (!heroes[i]) continue;
            for (j=0;j<i;j++) if (heroes[j]) {
                heroes[i]=roster[i]=heroes[j];
                assert(!oso_cp_roster(heroes,mask));
                heroes[i]=roster[i]=actors+i;
            }
        }
        assert(oso_cp_source(0,mask)==-1 && oso_cp_source(3,mask)==-1);
        for (owner=0;owner<4;owner++) {
            int occupied=!!(mask&(1u<<owner));
            assert(oso_cp_source(1u<<owner,mask)==(occupied ? owner : -1));
            for (i=0;i<4;i++) {
                p[i]=floor[i].pos=anchor;
                p[i].xX+=.25f*(i+1);
                floor[i].pos.xX-=.75f+.25f*i;
            }
            assert(!oso_cp_script_positions(p,mask,owner,unsafe,floor,supported));
            assert(oso_cp_script_positions(p,mask,owner,anchor,floor,supported)==occupied);
            if (!occupied) continue;
            for (i=0;i<4;i++) {
                int preserve=i!=owner && (mask&(1u<<i));
                assert(p[i].xX==anchor.xX+(preserve ? .25f*(i+1) : 0));
                if (i!=owner) p[i]=unsafe;
            }
            assert(oso_cp_script_positions(p,mask,owner,anchor,floor,supported));
            for (i=0;i<4;i++) {
                int neighbor=i!=owner && (mask&(1u<<i));
                assert(!oso_cp_distance(p[i],neighbor ? floor[owner].pos : anchor));
            }
            for (i=0;i<4;i++) p[i]=unsafe;
            dead_mask=1u<<owner;
            assert(oso_cp_script_positions(p,mask,owner,anchor,floor,supported));
            for (i=0;i<4;i++) assert(!oso_cp_distance(p[i],anchor));
            dead_mask=0;
        }
    }
    markers();
    returns();
    opening();
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    registered=1;
    world_cell=128u;
    assert(!oso_cp_cage_due(0)); /* Existing owner on arrival. */
    observed_at=1720;
    world_cell=64u;
    assert(!oso_cp_cage_due(0));
    registered=0; world_cell=0x80000080u;
    assert(!oso_cp_cage_due(0));
    registered=1;
    strcpy(g_stEngineStructure.szLevelName,"Learn_20");
    assert(!oso_cp_cage_due(0));
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    assert(oso_cp_cage_due(0)==1720 && oso_cp_cage_due(0)==1720);
    oso_cp_saved_cage[0]=observed_at;
    assert(!oso_cp_cage_due(0));
    world_cell=384u;
    assert(!oso_cp_cage_due(1)); /* Bit alone cannot represent a fresh award. */
    second_at=observed_at;
    world_cell=128u;
    assert(!oso_cp_cage_due(1)); /* A different rescued cage cannot authorize this one. */
    world_cell=256u;
    assert(oso_cp_cage_due(1)==1720 && !oso_cp_cage_due(0));
    oso_cp_saved_cage[0]=0;
    world_cell=384u;
    assert(oso_cp_cage_due(0)==1720 && oso_cp_cage_due(1)==1720);
    oso_cp_saved_cage[1]=second_at;
    assert(oso_cp_cage_due(0)==1720 && !oso_cp_cage_due(1));
    assert(!oso_cp_cage_due(2));
    assert(!oso_cp_cage_due(OSO_CAGE_COUNT));
    for (unsigned k=0;k<OSO_CAGE_COUNT;k++) {
        const OsoCageProfile *p=oso_cage_profiles+k;
        memset(oso_cage_granted_at,0,sizeof oso_cage_granted_at);
        strcpy(g_stEngineStructure.szLevelName,p->level);
        expected_cell=(p->key-1)/32;
        world_cell=oso_lum_mask(p->key,1);
        assert(!oso_cp_cage_pending());
        oso_cage_granted_at[k]=2100;
        world_cell=~world_cell;
        assert(!oso_cp_cage_pending());
        world_cell=~world_cell;
        assert(oso_cp_cage_pending() && oso_cp_cage_due(k)==2100);
        oso_cp_saved_cage[k]=2100;
        assert(!oso_cp_cage_pending());
    }
    expected_cell=26;
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    /* V17 P2. The old opening, a replayed bit, a mismatched model and
     * an interrupted movement cannot create a fresh gate checkpoint. */
    lum_cell=4194304u; gate_cell=14680064u; lum_award=1;
    oso_cp_open_edge(actors,77,27,40,0,2,4);
    oso_cp_open_edge(actors,77,27,40,0,4,3);
    assert(!oso_cp_gate_due());
    lum_at=6369;
    oso_cp_open_edge(actors,77,27,36,0,2,4);
    oso_cp_open_edge(actors,77,27,40,0,4,3);
    assert(!oso_cp_gate_due());
    oso_cp_open_edge(actors,77,27,40,0,2,4);
    oso_cp_open_edge(actors,77,27,40,0,4,2);
    oso_cp_open_edge(actors,77,27,40,0,4,3);
    assert(!oso_cp_gate_due());
    gate_cell=12582912u;
    oso_cp_open_edge(actors,77,27,40,0,2,4);
    assert(!oso_cp_gate_due());
    oso_cp_open_edge(actors,77,27,40,0,4,3);
    assert(!oso_cp_gate_due());
    gate_cell=14680064u; lum_cell=0; assert(!oso_cp_gate_due());
    lum_cell=4194304u; world_cell=256; assert(!oso_cp_gate_due());
    world_cell=128u; lum_award=5; assert(!oso_cp_gate_due());
    lum_award=1; registered=0; assert(!oso_cp_gate_due());
    registered=1;
    strcpy(g_stEngineStructure.szLevelName,"Learn_20"); assert(!oso_cp_gate_due());
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    assert(oso_cp_gate_due()==6369 && oso_cp_gate_due()==6369);
    oso_cp_gate_saved=lum_at;
    assert(!oso_cp_gate_due());
    puts("PASS CP1 and CP2 placement, 15 rosters, 32 owners, absent targets and map boundaries");
    return 0;
}
