/* cc -std=c99 -Wall view/test_view.c -o test_view && ./test_view
 * Mock only the adapter, game state, keyboard and translation primitive.
 * The actual client dispatch and scene visibility logic run below. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "oso_remote.h"
#include "../world/oso_platform.h"
static OsoPassengerFrame oso_passengers;

#define OSO_VIEW_TEST
#define _stricmp strcmp
#define E_EM_ModePlaying 1
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector origin; unsigned flags; } POS_tdstCompletePosition;
typedef struct {
    void *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags;
    int platform;
} StandardGame,*MS_tdxHandleToStandardGame;
typedef struct {
    int count; float x;
    POS_tdstCompletePosition *hLocalMatrix,*hGlobalMatrix;
    void *hFatherDyn;
    StandardGame *st;
    void *object;
} HIE_tdstSuperObject;
static HIE_tdstSuperObject actors[4], cast;
static HIE_tdstSuperObject root, *gp_stDynamicWorld=&root, pool[2];
static StandardGame floor_st={&cast,118,2,7,4,1};
enum { GAM_C_Active=4, GAM_C_DesactivateAtAll=1, C_AlwaysObjectType=65536 };
#define HIE_fn_SO_bIsSuperimposed(so) 0
#define HIE_fn_hGetSuperObjectObject(so) ((so)->object)
#define oso_std(so) ((so)->st)
#define fn_ucStandardGameGetPlatFormType(st) ((st)->platform)
static int oso_local_child(HIE_tdstSuperObject *so,StandardGame *st)
{
    return st->otObjectPersonalType>=0 && (st->otObjectPersonalType<C_AlwaysObjectType ||
           (so==pool && st->otObjectPersonalType==C_AlwaysObjectType));
}
typedef struct { void *object; } Obstacle;
typedef struct { unsigned surface; Obstacle ground,character; } DNM_tdstReport;
typedef struct { int enabled; DNM_tdstReport *report; } DNM_tdstDynamics;
static DNM_tdstDynamics dynamics[4];
enum { C_WOT_ulGround=1, C_WOT_ulMobile=2, C_WOT_ulForceMobile=4, C_WOT_ulWall=8 };
static int slide,crash;
#define DNM_M_bDynamicsIsSlidingGround(d) slide
#define DNM_M_bDynamicsIsPlatformCrash(d) crash
static int oso_support_hazard(DNM_tdstDynamics *dyn)
{
    return dyn->report && (dyn->report->surface&(C_WOT_ulMobile|C_WOT_ulForceMobile));
}
static int oso_view_clear_ground(DNM_tdstDynamics *dyn);
#define DNM_M_bDynamicsIsCollisionReport(d) ((d)->enabled)
#define DNM_M_p_stDynamicsGetReport(d) ((d)->report)
#define DNM_M_ulReportGetSurfaceState(r) ((r)->surface)
#define DNM_M_p_stReportGetGround(r) (&(r)->ground)
#define DNM_M_p_stReportGetCharacter(r) (&(r)->character)
#define DNM_M_p_stObstacleGetObject(o) ((o)->object)
static HIE_tdstSuperObject *handles[4], *GAM_g_hMainCharacterSO;
static struct { int eEngineMode; const char *szLevelName; }
    g_stEngineStructure = { E_EM_ModePlaying, "test" };
static int local, occupied, dead, sends, world, credit;
static unsigned keys, yaw, anim, applied_yaw, applied_anim;
static unsigned donor_pose,clone_pose;
static int swim_controller,seeds;
static unsigned oso_actor_anim(int seat) { return seat==local ? donor_pose : clone_pose; }
static int oso_reflex(void *actor,unsigned ordinal)
{
    assert(actor==GAM_g_hMainCharacterSO && ordinal==7);
    return swim_controller;
}
static int oso_seed_swimmer(void *actor,void *hero,int remote)
{
    assert(remote && actor==&actors[1] && hero==GAM_g_hMainCharacterSO);
    ++seeds;
    return 1;
}
static unsigned long tick = 1, epoch = 1;
static uint64_t generation = 1;
static float shift, platform_delta, applied_z;
static int mounted, linked, first_mounted;
static int sequence;
static int oso_control_sequence(void) { return sequence; }
static unsigned passenger_yaw;
static int oso_view_on_platform(HIE_tdstSuperObject *actor)
{
    return (mounted && actor==&actors[1]) || (first_mounted && actor==&actors[0]);
}
static int oso_view_attached(HIE_tdstSuperObject *actor)
{
    return oso_view_on_platform(actor) || linked;
}
static int detach[4];
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *actor) { return dynamics+(actor-actors); }
static int oso_release_rider(HIE_tdstSuperObject *actor, void *dyn)
{
    assert(actor>=actors && actor<actors+4 && dyn==oso_life_dyn(actor));
    ++detach[actor-actors];
    return 1;
}

uint64_t oso_actor_generation(int seat) { assert(seat >= 1 && seat <= 4); return generation; }
unsigned long oso_snapshot_tick(void) { return tick; }
unsigned long oso_snapshot_epoch(void) { return epoch; }
unsigned oso_player_yaw(int seat) { return seat == 2 ? yaw : 0; }
unsigned oso_player_anim(int seat) { return seat == 2 ? anim : 0; }
static void oso_view_pose(HIE_tdstSuperObject *actor, unsigned angle, unsigned frame)
{
    if (actor == GAM_g_hMainCharacterSO) {
        assert(!frame && mounted);
        passenger_yaw=angle;
        return;
    }
    if (actor == &actors[1]) { applied_yaw = angle; applied_anim = frame; }
}

static int oso_seat(void) { return local; }
static int oso_dead(void) { return dead; }
static int wipe, rider_hp, rider_max=30;
static int oso_team_wipe(void) { return wipe; }
static int oso_health(int seat,int *maximum)
{
    assert(seat==2);
    *maximum=rider_max;
    return rider_hp;
}
static int paused, reconnecting;
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static const char *oso_level(void) { return "test"; }
static const char *oso_world_line(void) { return "snapshot"; }
void oso_apply_world(const char *line)
{
    assert(line);
    ++world;
    /* A platform hierarchy refresh also moves its two attached riders. */
    actors[0].x += platform_delta;
    actors[1].x += platform_delta;
}
static void oso_sync_credit(void) { ++credit; }
static void oso_send(unsigned mask, int acquired)
{
    assert(acquired || !mask);
    keys = mask;
    ++sends;
}
void *oso_player_actor(int seat)
{
    assert(seat >= 1 && seat <= 4);
    return handles[seat - 1];
}
int oso_position(int seat, float *xyz)
{
    assert(seat >= 1 && seat <= 4);
    if (!(occupied & (1 << (seat - 1)))) return 0;
    xyz[0] = (float)seat + shift;
    xyz[1] = xyz[2] = 0;
    return 1;
}
static int oso_view_place(HIE_tdstSuperObject *actor, const float xyz[3])
{
    assert(actor);
    actor->x = xyz[0];
    if (actor==actors+1) applied_z=xyz[2];
    ++actor->count;
    return 1;
}

static uint32_t render_clock;
static int pending_roster;
static OsoRemoteTrail trails[4];
static uint32_t oso_remote_time(void) { return render_clock; }
static const OsoRemoteTrail *oso_remote_trail(int seat) { return &trails[seat-1]; }
static void oso_poll(void)
{
    render_clock+=1000;
    if (pending_roster) {
        occupied=pending_roster;
        pending_roster=0;
    }
    for (int i=1;i<=4;++i) {
        float xyz[3];
        if (i!=local && !paused && !reconnecting && !(dead&(1<<(i-1))) && oso_position(i,xyz))
            oso_remote_push(&trails[i-1],tick,render_clock,xyz,oso_player_yaw(i));
        else trails[i-1].count=0;
    }
}

#include "oso_scene.c"
enum { INO_C_wNbMaxDevice=2, INO_C_uwKeyboard=1, INO_C_ucAccessError=1, INO_C_ucKeyDown=128 };
typedef struct {
    unsigned wCurrentTab, ucStatus;
    unsigned char a_ucTabKey[2][256];
} INO_tdstKeyboardState;
typedef struct {
    unsigned type, ready;
    INO_tdstKeyboardState *p_stState;
} Device, *INO_tdhDevice;
static INO_tdstKeyboardState keyboard;
static Device device={1,1,&keyboard};
INO_tdhDevice INO_PC_g_a_hDevices[INO_C_wNbMaxDevice]={&device,0};
#define INO_M_uwType(d) ((d)->type)
#define INO_M_bDeviceReady(d) ((d)->ready)
static int GAM_g_bInGameMenu, GAM_g_bEngineFrozen, held, votes, cycles;
static int oso_encounter_held(void) { return held; }
void oso_vote_scene_skip(void) { ++votes; }
void oso_cycle_spectator(void) { ++cycles; }
static unsigned applied,refreshes;
static int preview,air;
static void oso_preview_cancel(void) { preview=0; }
static int oso_preview_offset(void *actor,uint64_t lease,float *x,float *y,float *z)
{
    assert(actor==GAM_g_hMainCharacterSO);
    if (!preview || lease!=1 || paused || dead) return 0;
    *x=0.25f; *y=-0.125f; *z=air ? 0.1875f : 0;
    return 1;
}
static void oso_preview_report(int pass,float x,float y,float z,int restored)
{
    assert(x==0.25f && y==-0.125f && z==(air ? 0.1875f : 0) && restored);
    applied|=1u<<pass;
}
static int oso_view_predictable(HIE_tdstSuperObject *actor)
{
    return !mounted && !sequence && actor==GAM_g_hMainCharacterSO &&
           (air || oso_view_clear_ground(oso_life_dyn(actor)));
}
static void oso_view_refresh(HIE_tdstSuperObject *actor)
{
    assert(actor==GAM_g_hMainCharacterSO); ++refreshes;
}
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) ((a)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(m) (&(m)->origin)
static void POS_fn_vSetTranslationVector(POS_tdstCompletePosition *m,MTH3D_tdstVector *to)
{
    m->origin=*to; m->flags=42;
}
static void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *actor)
{
    *actor->hLocalMatrix=*actor->hGlobalMatrix;
    actor->hLocalMatrix->origin.xX-=10;
}
/* Exercise real retirement dispatch with tracing disabled. */
static struct {
    unsigned long ulMaxNumberOfAlways;
    HIE_tdstSuperObject *d_stAlwaysSuperObject;
    void **d_hAlwaysGenerator;
} g_stAlways={2,pool,NULL};
#define oso_cage_lum_created(rank) ((void)(rank))
#define oso_cage_lum_retired(rank) ((void)(rank))
#define oso_cage_lum_teardown() ((void)0)
#define oso_type_label(label,id,model) ((label)[0]=0)
#define oso_coord(x) 1
#define oso_interaction_seat(so) 0
#include "../world/oso_pool_trace.h"
#include "oso_view.h"

static void view_step(void)
{
    uint32_t start=render_clock;
    oso_poll();
    oso_view_apply();
    assert(render_clock==start+1000);
}

static void check_fourth_arrival(void)
{
    /* Water_10: P4 becomes active on the first display of tick 136.
       A later roster change is queued while the hierarchy is running. */
    local=1;
    occupied=7;
    tick=134;
    shift=0; /* The preceding platform cases offset every mock host position. */
    actors[3]=(HIE_tdstSuperObject){0};
    for (int i=0;i<3;i++) handles[i]=&actors[i];
    GAM_g_hMainCharacterSO=handles[0];
    handles[3]=NULL;
    view_step();
    assert(!oso_view_actors[3]);
    tick=136;
    pending_roster=15;
    oso_poll();
    if (occupied&8) handles[3]=&actors[3];
    pending_roster=7;
    oso_view_apply();
    assert(occupied==15 && pending_roster==7 && oso_view_slot==1);
    for (int i=0;i<4;i++) assert(oso_view_actors[i]==&actors[i]);
    assert(actors[3].count==1 && actors[3].x==4 && !oso_history[3].clock.lag);
    view_step();
    assert(occupied==7 && !oso_view_actors[3] && !oso_history[3].actor);
    assert(actors[3].count==1);
}

static void check_preview(void)
{
    POS_tdstCompletePosition world_matrix={{11,2,3},5},relative={{1,2,3},9};
    POS_tdstCompletePosition original=world_matrix,old_local=relative;
    HIE_tdstSuperObject *actor=&actors[0];
    GAM_g_hMainCharacterSO=handles[0]=actor;
    actor->hGlobalMatrix=&world_matrix;
    actor->hLocalMatrix=&relative;
    oso_view_actors[0]=actor;
    preview=local=oso_view_slot=1;
    for (int pass=1;pass<=2;pass++) {
        oso_preview_begin(pass);
        assert(world_matrix.origin.xX==11.25f && world_matrix.origin.xY==1.875f);
        assert(relative.origin.xX==1.25f && relative.origin.xY==1.875f);
        assert(relative.origin.xZ==3 && world_matrix.origin.xZ==3);
        oso_preview_begin(pass); /* cannot accumulate another lead */
        oso_preview_end();
        oso_preview_end();
        assert(!memcmp(&world_matrix,&original,sizeof original));
        assert(!memcmp(&relative,&old_local,sizeof old_local));
    }
    assert(applied==6 && refreshes==4);
    mounted=1; oso_preview_begin(2); oso_preview_end(); mounted=0;
    generation=2; oso_preview_begin(2); oso_preview_end(); generation=1;
    GAM_g_bInGameMenu=1; oso_preview_begin(1); oso_preview_end(); GAM_g_bInGameMenu=0;
    oso_view_actors[0]=&actors[1]; oso_preview_begin(2); oso_preview_end();
    assert(refreshes==4);
    oso_view_actors[0]=actor;
    DNM_tdstReport contact={C_WOT_ulGround|C_WOT_ulWall};
    dynamics[0]=(DNM_tdstDynamics){1,&contact};
    oso_preview_begin(1); oso_preview_end();
    contact.surface=C_WOT_ulGround|C_WOT_ulMobile;
    oso_preview_begin(2); oso_preview_end();
    contact.surface=C_WOT_ulGround;
    slide=1; oso_preview_begin(1); oso_preview_end(); slide=0;
    crash=1; oso_preview_begin(2); oso_preview_end(); crash=0;
    assert(refreshes==4 && oso_view_clear_ground(&dynamics[0]));
    dynamics[0]=(DNM_tdstDynamics){0};
    air=1;
    applied=0;
    for (int pass=1;pass<=2;pass++) {
        oso_preview_begin(pass);
        assert(world_matrix.origin.xZ==3.1875f && relative.origin.xZ==3.1875f);
        oso_preview_end();
        assert(!memcmp(&world_matrix,&original,sizeof original));
        assert(!memcmp(&relative,&old_local,sizeof old_local));
    }
    assert(applied==6 && refreshes==8);
    mounted=1; oso_preview_begin(2); oso_preview_end(); mounted=0;
    sequence=1; oso_preview_begin(2); oso_preview_end(); sequence=0;
    dead=1; oso_preview_begin(2); oso_preview_end(); dead=0;
    local=2; oso_preview_begin(2); oso_preview_end(); local=1;
    assert(refreshes==8);
    air=0;
    actor->hGlobalMatrix=actor->hLocalMatrix=NULL;
}

static void check_keyboard(void)
{
    int acquired;
    unsigned char *now=keyboard.a_ucTabKey[0], *before=keyboard.a_ucTabKey[1];
    local=1;
    dead=1;
    now[0xc8]=now[0xd0]=now[0xcb]=INO_C_ucKeyDown;
    now[0x1c]=now[0x40]=INO_C_ucKeyDown;
    assert(oso_view_keys(&acquired)==7 && acquired && cycles==1 && !votes);
    assert(oso_view_keys(&acquired)==7 && acquired && cycles==1 && !votes);
    keyboard.wCurrentTab=2;
    assert(!oso_view_keys(&acquired) && !acquired);
    keyboard.wCurrentTab=0;
    assert(oso_view_keys(&acquired)==7 && acquired && cycles==1);
    now[0x40]=0;
    assert(oso_scene_snapshot(1,1,77));
    before[0x1c]=INO_C_ucKeyDown;
    assert(!oso_view_keys(&acquired) && acquired && !votes);
    before[0x1c]=0;
    paused=1;
    assert(!oso_view_keys(&acquired) && acquired && !votes);
    paused=0;
    held=1;
    assert(!oso_view_keys(&acquired) && acquired && !votes);
    held=0;
    GAM_g_bInGameMenu=1;
    assert(!oso_view_keys(&acquired) && !acquired && !votes);
    GAM_g_bInGameMenu=0;
    keyboard.ucStatus=INO_C_ucAccessError;
    assert(!oso_view_keys(&acquired) && !acquired && !votes);
    keyboard.ucStatus=0;
    device.ready=0;
    assert(!oso_view_keys(&acquired) && !acquired && !votes);
    device.ready=1;
    GAM_g_bEngineFrozen=1;
    INO_PC_g_a_hDevices[1]=&device;
    assert(!oso_view_keys(&acquired) && acquired && votes==1);
    INO_PC_g_a_hDevices[1]=0;
    assert(oso_scene_snapshot(1,2,0));
    assert(!oso_view_keys(&acquired) && !acquired && votes==1);
    GAM_g_bEngineFrozen=0;
    now[0x1c]=0;
    dead=0;
}

static float remote_step(float x,float z,int fresh)
{
    float target[3]={x,0,z};
    render_clock+=1000;
    if (fresh) oso_remote_push(trails+1,++tick,render_clock,target,yaw);
    assert(oso_view_remote(2,&actors[1],target));
    return actors[1].x;
}

static float ground_case(int path)
{
    DNM_tdstReport contact={C_WOT_ulGround|C_WOT_ulMobile,{&cast},{&cast}};
    local=1;
    occupied=3;
    dead=mounted=linked=0;
    handles[0]=GAM_g_hMainCharacterSO=actors;
    handles[1]=actors+1;
    oso_history[1]=(OsoViewHistory){0};
    oso_passengers=(OsoPassengerFrame){0};
    trails[1]=(OsoRemoteTrail){0};
    dynamics[1]=(DNM_tdstDynamics){0};
    anim=0;
    yaw=100;
    remote_step(2,0,1);
    dynamics[1]=(DNM_tdstDynamics){1,&contact};
    if (path==1) contact.surface=C_WOT_ulGround; /* stale character */
    if (path==2) contact.surface=C_WOT_ulMobile; /* stale ground */
    if (path==3) contact.character.object=&root;
    if (path==4) contact.ground.object=contact.character.object=NULL;
    if (path==5) contact.surface=C_WOT_ulGround|C_WOT_ulForceMobile;
    if (path==6) dynamics[1].enabled=0;
    if (path==7) dynamics[1].report=NULL;
    yaw=900;
    float x=remote_step(3,.75f,1);
    dynamics[1]=(DNM_tdstDynamics){0};
    return x;
}

static int replaced_support(int path)
{
    HIE_tdstSuperObject *actor=actors+1,*board=path>=9 ? pool : &cast;
    StandardGame st={board,path>=9 ? C_AlwaysObjectType : 118,2,7,GAM_C_Active,1},copy=st;
    int before=detach[1];
    mounted=1;
    handles[1]=actor;
    actor->hFatherDyn=board;
    board->object=&st;
    board->st=&st;
    board->hFatherDyn=gp_stDynamicWorld;
    oso_passengers=(OsoPassengerFrame){++tick,0};
    dead=2;
    oso_view_respawn(2,actor);
    if (path==1) ++st.otObjectPersonalType;
    if (path==2) ++st.otObjectModelType;
    if (path==3) ++st.otObjectFamilyType;
    if (path==4) board->object=&copy;
    if (path==5) board->st=&copy;
    if (path==6) st.h_SuperObject=&root;
    if (path==7) st.ucMiscFlags|=GAM_C_DesactivateAtAll;
    if (path==8) mounted=0;
    if (path==9) oso_pool_retired(1); /* different slot */
    if (path==10 || path==11) oso_pool_retired(0); /* identical replacement */
    if (path==11) oso_view_respawn(2,actor); /* repeat of the dead snapshot */
    if (path==12) oso_pool_teardown();
    dead=0;
    oso_passengers.tick=++tick;
    if (path==13) --oso_passengers.tick;
    oso_view_respawn(2,actor);
    oso_view_respawn(2,actor);
    actor->hFatherDyn=NULL;
    board->object=board->st=NULL;
    return detach[1]-before;
}

static int replaced_live(int path)
{
    HIE_tdstSuperObject *actor=actors+1;
    StandardGame copy=floor_st;
    int before=detach[1];
    mounted=1;
    handles[1]=actor;
    actor->hFatherDyn=&cast;
    cast.st=&floor_st;
    cast.object=&cast;
    cast.hFatherDyn=gp_stDynamicWorld;
    oso_passengers=(OsoPassengerFrame){++tick,2};
    oso_passengers.local_parent[1]=oso_passengers.support[1]=&cast;
    oso_passengers.local_id[1]=119;
    oso_view_dismount(2,actor);
    oso_passengers.announced=0;
    oso_passengers.support[1]=NULL;
    oso_passengers.tick=++tick;
    oso_view_dismount(2,actor);
    if (path==1) cast.st=&copy;
    if (path==2) ++floor_st.otObjectModelType;
    if (path==3) cast.object=&copy;
    oso_passengers.tick=++tick;
    oso_view_dismount(2,actor);
    floor_st=copy;
    cast.st=&floor_st;
    cast.object=&cast;
    return detach[1]-before;
}

static void check_moving_ground(void)
{
    for (int path=1;path<=7;path++) {
        assert(ground_case(path)==2.5f && applied_yaw==500 && oso_history[1].clock.lag==500);
    }
    assert(ground_case(0)==3 && applied_z==.75f && applied_yaw==900 && !oso_history[1].clock.lag);
    assert(remote_step(3,.75f,0)==3 && oso_history[1].blocked);
    assert(remote_step(4,1,1)==4 && !oso_history[1].clock.lag);
    assert(remote_step(5,1,1)<5 && oso_history[1].clock.lag);
    for (int path=0;path<=13;path++) assert(replaced_support(path)==(path==0 || path==9));
    for (int path=0;path<=3;path++) assert(replaced_live(path)==!path);
    puts("Mobile ground, transition, native rebind and Always retirement checks passed");
}

int main(void)
{
    int i, placed, roster;
    assert(oso_skip_edge(1,0,128,0));
    assert(!oso_skip_edge(1,0,128,128));
    assert(!oso_skip_edge(1,0,0,128));
    assert(!oso_skip_edge(1,1,128,0));
    assert(!oso_skip_edge(0,0,128,0));
    assert(oso_scene_enter_map(1));
    check_keyboard();
    check_preview();
    local=1;
    occupied=3;
    handles[0]=GAM_g_hMainCharacterSO=&actors[0];
    handles[1]=&actors[1];
    paused=1;
    view_step();
    assert(!preview);
    assert(!world && !keys && !credit && sends==1 && !actors[0].count);
    paused=0;
    reconnecting=1;
    view_step();
    assert(!world && !keys && !credit && sends==2 && !actors[0].count);
    reconnecting=0;
    for (local = 1; local <= 4; ++local) {
        GAM_g_hMainCharacterSO = &actors[local - 1];
        for (roster = 0; roster < 16; ++roster) {
            occupied = roster;
            dead = 1 << (local - 1);
            world = credit = sends = 0;
            memset(actors, 0, sizeof(actors));
            for (i = 0; i < 4; ++i) handles[i] = &actors[i];
            view_step();
            assert(!keys && sends == 1);
            assert(world == !!(roster & dead) && credit == world);
            for (i = 0; i < 4; ++i) {
                placed = (roster & dead) && (roster & (1 << i));
                assert(actors[i].count == placed);
                if (placed) assert(actors[i].x == i + 1);
            }
        }
        for (dead = 0; dead <= 15; ++dead) {
            assert(!oso_scene_hide_actor(&cast) && !oso_scene_hide_actor(NULL));
            for (i = 0; i < 4; ++i)
                assert(oso_scene_hide_actor(&actors[i]) == !!(dead & (1 << i)));
            assert(oso_scene_snapshot(1,100*local+2*dead,9));
            for (i=0;i<4;i++)
                assert(oso_scene_hide_actor(&actors[i]) == (i+1!=local));
            assert(!oso_scene_hide_actor(&cast));
            assert(oso_scene_snapshot(1,100*local+2*dead+1,0));
            for (i=0;i<4;i++)
                assert(oso_scene_hide_actor(&actors[i]) == !!(dead & (1<<i)));
        }
        dead = 15;
        assert(!oso_scene_begin(9));
        assert(oso_scene_snapshot(1, 100*local+32, 9));
        assert(!oso_scene_hide_actor(&cast));
        for (i = 0; i < 4; ++i)
            assert(oso_scene_hide_actor(&actors[i]) == (i + 1 != local));
        view_step();
        assert(keys == 0 && world == 2 && credit == 2);
        for (i = 0; i < 4; ++i) assert(actors[i].count == 1);
        assert(oso_scene_snapshot(1, 100*local+33, 0));
        for (i = 0; i < 4; ++i) assert(oso_scene_hide_actor(&actors[i]));
        dead = 0;
        view_step();
        assert(keys == 7);
        for (i = 0; i < 4; ++i) {
            assert(!oso_scene_hide_actor(&actors[i]));
            assert(actors[i].count == 2);
        }
    }

    local = 1;
    GAM_g_hMainCharacterSO = &actors[0];
    handles[2] = handles[1];
    handles[3] = 0;
    view_step();
    assert(actors[0].count == 3 && actors[1].count == 3);
    assert(actors[2].count == 2 && actors[3].count == 2);
    handles[1] = handles[0];
    view_step();
    assert(actors[0].count == 4);

    handles[1] = &actors[1];
    handles[2] = &actors[2];
    occupied = 3;
    yaw = 65535;
    anim = 0x12340008u;
    ++tick;
    view_step();
    assert(actors[1].x == 2 && applied_yaw == 65535 && applied_anim == anim);
    ++tick;
    shift = 4;
    yaw = 3;
    view_step();
    assert(actors[0].x == 5 && actors[1].x == 4);
    assert(applied_yaw == 1 && applied_anim == anim);
    view_step();
    assert(actors[1].x == 6 && applied_yaw == 3 && !applied_anim);
    /* Correcting an attached platform must not shift either rider again.
       The remote actor snaps to current host coordinates and yaw. */
    ++tick;
    mounted = 1;
    yaw = 11;
    shift = 8;
    platform_delta = 5;
    view_step();
    assert(actors[0].x == 9 && actors[1].x == 10 && applied_yaw == 11);
    ++tick;
    shift = 9;
    platform_delta = -3;
    view_step();
    assert(actors[0].x == 10 && actors[1].x == 11);
    mounted = 0;
    platform_delta = 0;
    view_step(); /* A repeated render must preserve the dismount edge. */
    ++tick;
    shift = 10;
    view_step();
    assert(actors[1].x == 12);
    ++tick;
    shift = 12;
    view_step();
    assert(actors[1].x == 13); /* Normal blending resumed. */
    linked=1; /* Lock remains even though the platform handle is absent. */
    ++tick;
    shift=13;
    view_step();
    assert(actors[1].x==15 && !oso_history[1].clock.lag);
    linked=0;
    ++tick;
    shift=14;
    view_step();
    assert(actors[1].x==16);
    /* A burst of three complete frames, followed by two empty polls. */
    for (i=0;i<3;i++) {
        float point[3]={17.0f+i,0,0};
        ++tick;
        ++shift;
        oso_remote_push(&trails[1],tick,render_clock+1000,point,yaw);
    }
    view_step();
    assert(actors[0].x==18 && actors[1].x==17 && oso_history[1].clock.lag==2000);
    view_step();
    assert(actors[1].x==18 && !applied_anim);
    view_step();
    assert(actors[1].x==19 && !applied_anim && !oso_history[1].clock.lag);
    ++tick;
    ++shift;
    view_step();
    assert(actors[1].x==19.5f);
    ++generation; /* A reused actor pointer must not carry the remaining lag. */
    view_step();
    assert(actors[1].x==20 && !oso_history[1].clock.lag);
    held=1;
    ++tick;
    ++shift;
    view_step();
    assert(actors[1].x==21 && !oso_history[1].clock.lag);
    held=0;
    ++tick;
    shift = 40;
    view_step();
    assert(actors[1].x == 42); /* abrupt warp */
    ++tick;
    ++epoch;
    shift = 41;
    view_step();
    assert(actors[1].x == 43);
    ++tick;
    ++generation;
    shift = 42;
    view_step();
    assert(actors[1].x == 44);
    tick += 9;
    shift = 45;
    view_step();
    assert(actors[1].x == 47);
    ++tick;
    shift = 46;
    dead = 2;
    view_step();
    assert(actors[1].x == 48);

    /* A confirmed respawn releases local and remote attachment once.
       Epoch and lease changes invalidate a previously observed death. */
    cast.st=&floor_st;
    cast.object=&cast;
    cast.hFatherDyn=gp_stDynamicWorld;
    first_mounted=mounted=1;
    actors[0].hFatherDyn=actors[1].hFatherDyn=&cast;
    oso_passengers.tick=++tick;
    dead=0;
    view_step();
    dead=3;
    view_step();
    memset(detach,0,sizeof detach);
    dead=0;
    view_step();
    view_step();
    assert(detach[0]==1 && detach[1]==1);
    dead=3;
    view_step();
    ++generation;
    dead=0;
    view_step();
    dead=3;
    view_step();
    ++epoch;
    dead=0;
    view_step();
    assert(detach[0]==1 && detach[1]==1);
    first_mounted=mounted=0;
    actors[0].hFatherDyn=actors[1].hFatherDyn=NULL;

    anim=donor_pose=oso_pack_anim(50,1,16);
    clone_pose=oso_pack_anim(105,0,1);
    for (i=0;i<6;i++) { ++tick; view_step(); }
    assert(!seeds); /* Local controller has not exited its scene. */
    swim_controller=1;
    for (i=0;i<3;i++) { ++tick; view_step(); }
    ++generation;
    for (i=0;i<3;i++) { ++tick; view_step(); }
    view_step();
    assert(!seeds); /* A repeated packet cannot complete confirmation. */
    dead=2;
    for (i=0;i<6;i++) { ++tick; view_step(); }
    assert(!seeds);
    dead=0;
    for (i=0;i<7;i++) { ++tick; view_step(); }
    assert(seeds==1);
    /* A host-confirmed rider stays current even when prediction missed
       the local parent. Roster reuse, first dismount and repeated packets
       cannot blend that movement with an earlier unsupported step. */
    dead=0; linked=mounted=0;
    ++tick;
    shift=50;
    oso_passengers=(OsoPassengerFrame){tick,2};
    view_step();
    assert(oso_history[1].blocked && actors[1].x==52 && !oso_history[1].clock.lag);
    ++tick;
    shift=51;
    view_step();
    assert(!oso_history[1].blocked && actors[1].x==53 && !oso_history[1].clock.lag);
    local=2;
    GAM_g_hMainCharacterSO=&actors[1];
    mounted=1;
    actors[1].hFatherDyn=&cast;
    yaw=51073;
    ++tick;
    oso_passengers=(OsoPassengerFrame){tick,2};
    view_step();
    assert(!passenger_yaw); /* A host mask alone cannot turn the camera. */
    oso_passengers.support[1]=&cast;
    held=1;
    view_step(); assert(!passenger_yaw);
    held=0; sequence=1;
    view_step(); assert(!passenger_yaw);
    sequence=0;
    view_step(); assert(passenger_yaw==yaw);
    passenger_yaw=0;
    dead=2;
    view_step(); assert(!passenger_yaw);
    i=detach[1];
    dead=0;
    view_step(); assert(detach[1]==i && passenger_yaw==yaw);
    passenger_yaw=0;
    /* A different authoritative ride releases the old one only if
       both attachment identities are resolved outside a script. */
    for (int step=0; step<4; ++step) {
        ++tick;
        oso_passengers.tick=tick;
        oso_passengers.support[1]=step ? &actors[3] : NULL;
        sequence=step==1;
        held=step==2;
        dead=2;
        view_step();
        dead=0;
        view_step(); view_step();
        assert(detach[1]==i+(step==3) && !passenger_yaw);
    }
    oso_passengers.support[1]=&cast;
    ++epoch; ++tick;
    view_step(); assert(!passenger_yaw);
    /* A living passenger must have shared this exact parent first.
       Two independent current R0 records release a stranded guest,
       even when the new platform carries a different passenger. */
    for (int path=0;path<14;path++) {
        int before=detach[1];
        oso_passengers=(OsoPassengerFrame){++tick,2};
        oso_passengers.support[1]=&cast;
        oso_passengers.local_parent[1]=&cast;
        oso_passengers.local_id[1]=119;
        if (path!=2) view_step();
        oso_passengers.announced=path==1 || path==3 ? 2 : 8;
        oso_passengers.support[1]=path==1 ? &actors[3] : NULL;
        oso_passengers.tick=++tick;
        view_step();
        view_step(); /* Repeated draw of the same host snapshot. */
        assert(detach[1]==before);
        if (path==4) ++generation;
        if (path==5) ++epoch;
        if (path==6) oso_passengers.local_id[1]=42;
        if (path==7) oso_passengers.local_parent[1]=NULL;
        if (path==8) tick+=9;
        if (path==9) sequence=1;
        if (path==10) paused=1;
        if (path==11) reconnecting=1;
        if (path==12) anim=oso_pack_anim(105,0,1);
        if (path==13) {
            oso_passengers.announced=2;
            oso_passengers.support[1]=&cast;
        }
        oso_passengers.tick=++tick;
        view_step();
        sequence=paused=reconnecting=0;
        anim=0;
        oso_passengers.tick=++tick;
        view_step();
        assert(detach[1]==before+(path<2));
    }
    /* A host death releases a confirmed parent on the first new explicit
       exclusion. Other riders may keep travelling. Never detach on a
       stale lease, an unpaired row or a simultaneous wipe. */
    for (int path=0;path<16;path++) {
        int before=detach[1];
        dead=0;
        actors[1].hFatherDyn=&cast;
        oso_passengers=(OsoPassengerFrame){++tick,2};
        oso_passengers.support[1]=oso_passengers.local_parent[1]=&cast;
        oso_passengers.local_id[1]=119;
        if (path!=2) view_step();
        dead=2;
        if (path!=3) ++tick;
        if (path==4) ++generation;
        if (path==5) ++epoch;
        if (path==6) tick+=9;
        if (path==7) oso_passengers.local_id[1]=42;
        if (path==8) oso_passengers.local_parent[1]=NULL;
        if (path==9) held=1;
        if (path==10) sequence=1;
        if (path==11) wipe=1;
        if (path==12) rider_hp=12;
        if (path==13) rider_max=0;
        if (path!=14) oso_passengers.tick=tick;
        oso_passengers.announced=path==1 ? 8 : path==15 ? 2 : 0;
        oso_passengers.support[1]=path==15 ? &actors[3] : NULL;
        view_step();
        view_step();
        assert(detach[1]==before+(path<2));
        held=sequence=wipe=rider_hp=0;
        rider_max=30;
        oso_riders[1]=(OsoDeadRider){0};
        oso_live_rides[1]=(OsoLiveRide){0};
    }
    /* A missed final ride or a reset during reconnect loses the positive
       witness. Require two fresh dead exclusions of this exact native link. */
    for (int path=0;path<18;path++) {
        int before=detach[1];
        dead=0;
        actors[1].hFatherDyn=&cast;
        oso_passengers=(OsoPassengerFrame){++tick,2};
        oso_passengers.support[1]=oso_passengers.local_parent[1]=&cast;
        oso_passengers.local_id[1]=119;
        view_step();
        if (path==1) {
            reconnecting=1;
            view_step();
            reconnecting=0;
        } else tick+=12;
        dead=2;
        oso_passengers.tick=++tick;
        oso_passengers.announced=path==1 ? 8 : 0;
        oso_passengers.support[1]=NULL;
        view_step();
        view_step();
        assert(detach[1]==before);
        if (path==2) ++generation;
        if (path==3) ++epoch;
        if (path==4) oso_passengers.local_id[1]=42;
        if (path==5) actors[1].hFatherDyn=oso_passengers.local_parent[1]=&actors[3];
        if (path==6) tick+=9;
        if (path==7) held=1;
        if (path==8) sequence=1;
        if (path==9) wipe=1;
        if (path==10) rider_hp=12;
        if (path==11) rider_max=0;
        if (path==12) oso_passengers.announced=2;
        if (path==13) oso_passengers.local_parent[1]=NULL;
        if (path==14) reconnecting=1;
        if (path==15) paused=1;
        if (path==16) tick-=2;
        ++tick;
        if (path!=17) oso_passengers.tick=tick;
        view_step();
        assert(detach[1]==before+(path<2));
        held=sequence=wipe=rider_hp=reconnecting=paused=0;
        rider_max=30;
        oso_riders[1]=(OsoDeadRider){0};
        oso_live_rides[1]=(OsoLiveRide){0};
    }
    /* A delayed first living frame still belongs to the old mount.
       Preserve a remount or scripted transfer during the delay. */
    for (int path=0;path<7;path++) {
        int before=detach[1];
        actors[1].hFatherDyn=&cast;
        dead=2;
        oso_passengers=(OsoPassengerFrame){++tick,0};
        view_step();
        dead=0;
        held=path!=1;
        sequence=path==1;
        oso_passengers.tick=++tick;
        view_step();
        assert(detach[1]==before);
        held=sequence=0;
        if (path==2) actors[1].hFatherDyn=&actors[3];
        if (path==3) ++generation;
        if (path==4) ++epoch;
        if (path==5) tick+=9;
        if (path==6) {
            oso_passengers.announced=2;
            oso_passengers.support[1]=&cast;
        }
        oso_passengers.tick=++tick;
        view_step();
        view_step();
        assert(detach[1]==before+(path<2));
    }
    check_fourth_arrival();
    check_moving_ground();
    local = 0;
    dead = 15;
    assert(!oso_scene_hide_actor(handles[0]) && !oso_scene_hide_actor(handles[1]));
    assert(oso_scene_begin(10));
    assert(!oso_scene_hide_actor(handles[0]));
    assert(oso_scene_hide_actor(handles[2]));
    assert(!oso_scene_finish(9) && oso_scene_finish(10));
    assert(!oso_scene_hide_actor(handles[2]));
    return 0;
}
