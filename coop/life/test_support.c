/* cc -std=c99 -Wall life/test_support.c -o test_support */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define OSO_SUPPORT_TEST
#include "../world/oso_respawn.h"
typedef struct { float xX, xY, xZ; } MTH3D_tdstVector;
typedef unsigned *GMT_tdxHandleToCollideMaterial;
typedef unsigned **GMT_tdxHandleToGameMaterial;
typedef struct { GMT_tdxHandleToGameMaterial material; } DNM_tdstObstacle;
typedef struct { unsigned surface; DNM_tdstObstacle floor, wall; } DNM_tdstReport;
typedef struct {
    int ground, slide, hanging, swim, crash, linked, hit;
    DNM_tdstReport *report;
    int lock, unsupported;
    void *support;
} DNM_tdstDynamics;
#define DNM_M_p_stDynamicsGetReport(d) ((d)->report)
#define DNM_M_bDynamicsIsCollisionReport(d) ((d)->report != NULL)
static DNM_tdstReport *DNM_p_stReportDefaultInit(DNM_tdstReport *report)
{
    memset(report,0,sizeof *report);
    return report;
}
#define DNM_M_bDynamicsIsComplexSize(d) 1
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->linked ? (d)->support ? (d)->support : (void *)(d) : NULL)
#define DNM_M_bDynamicsIsLockPlatform(d) ((d)->lock)
#define MEC_fn_bIsBaseMechanic(d) (!(d)->unsupported)
#define DNM_M_bDynamicsIsCrash(d) ((d)->hit)
#define DNM_M_ulReportGetSurfaceState(r) ((r)->surface)
#define DNM_M_p_stReportGetGround(r) (&(r)->floor)
#define DNM_M_p_stReportGetWall(r) (&(r)->wall)
#define DNM_M_hObstacleGetCollidedMaterial(o) ((o)->material)
#define GMT_fn_b_ulIsValid(m) ((m)!=NULL)
#define GMT_fn_hGetCollideMaterial(m) (*(m))
#define GMT_C_InvalidCollideMaterial ((unsigned *)(-1))
#define GMT_fn_hGetCollideMaterialIdentifier(c) (*(c))
enum { C_WOT_ulError=1, C_WOT_ulWater=2, C_WOT_ulCeiling=4, C_WOT_ulMobile=8,
       C_WOT_ulForceMobile=16, C_WOT_ulGround=32, C_WOT_ulWall=64 };
enum { C_xDNM_HURT_TYPE_GAME_MATERIAL=1, C_xDNM_WATER_TYPE_GAME_MATERIAL=2,
       C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL=4, C_xDNM_SLIDE_TYPE_GAME_MATERIAL=8,
       C_xDNM_REBOUND_TYPE_GAME_MATERIAL=16 };
typedef struct HIE_tdstSuperObject {
    MTH3D_tdstVector *hGlobalMatrix;
    void *hLocalMatrix;
    struct HIE_tdstSuperObject *hFatherDyn;
    void *sector;
    DNM_tdstDynamics dynamics;
    int ulTypeOfLinkedObject, superimposed;
} HIE_tdstSuperObject;
static int origin, destination, attempts, reject, releases;
static HIE_tdstSuperObject world, *gp_stDynamicWorld = &world;
#define HIE_C_ulActor 2
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->superimposed)
#define oso_std(so) (so)
#define fn_ucStandardGameGetPlatFormType(so) 0
#define HIE_fn_vChangeFather(so,parent,kind) ((so)->hFatherDyn=(parent))
static void MEC_fn_vFreePlatformLink(DNM_tdstDynamics *dyn,HIE_tdstSuperObject *actor)
{
    assert(dyn == &actor->dynamics);
    ++releases;
    dyn->linked=dyn->lock=0;
    actor->hFatherDyn=gp_stDynamicWorld;
}
static void *party[4];
static unsigned present, lost;
static int in_scene, scripted;
static void *interacting;
static int oso_scene_active(void) { return in_scene; }
static int oso_scripted_entry(void) { return scripted; }
static int oso_has_interaction(void *actor) { return actor==interacting; }
static int oso_seat(void) { return 0; }
static unsigned oso_active_roster(void) { return present; }
static int oso_dead(void) { return 0; }
static int oso_dead_mask(void) { return (int)lost; }
static void *oso_player_actor(unsigned id) { return party[id-1]; }
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *so) { return &so->dynamics; }
#define DNM_M_bDynamicsIsOnGround(d) ((d)->ground)
#define DNM_M_bDynamicsIsSlidingGround(d) ((d)->slide)
#define DNM_M_bDynamicsIsHanging(d) ((d)->hanging)
#define DNM_M_bDynamicsIsSwim(d) ((d)->swim)
#define DNM_M_bDynamicsIsPlatformCrash(d) ((d)->crash)
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) ((so)->hGlobalMatrix)
#define GAM_fn_hGetCurrentSector(so) ((so)->sector)
#define POS_fn_p_stGetTranslationVector(pos) (pos)
#ifndef _MSC_VER
#define __cdecl
#endif
typedef struct { unsigned uwNumOfA3dGENERAL; } tdstAnim3d;
typedef tdstAnim3d *MS_tdxHandleTo3dData, *tdxHandleToState;
typedef struct { int otObjectFamilyType,otObjectModelType,ucHitPoints; } StandardGame;
typedef StandardGame *MS_tdxHandleToStandardGame;
typedef struct { unsigned test; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { unsigned ucNbEntries; void *p_stEntry; } AI_tdstActionTable;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    void *p_stCurrentComport;
    AI_tdstActionTable *p_stActionTable;
} AI_tdstIntelligence;
typedef struct { void **p_p_stDsgVar; void *p_cDsgMemBuffer; } DsgMem;
typedef struct { AI_tdstIntelligence *p_stIntelligence,*p_stReflex; DsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; unsigned *h_CollSet; } tdstEngineObject;
#define fn_ucCollSetGetColliderPriority(ptr) (*(ptr))
#define fn_vCollSetSetColliderPriority(ptr,value) (*(ptr)=(value))
typedef enum { OTI_PlayerDead=4 } tdeObjectTreeInit;
static tdstEngineObject entity;
static tdstAnim3d animation={143};
static int resets;
#define HIE_fn_hGetSuperObjectObject(so) ((so) ? &entity : NULL)
#define M_GetMSHandle(so,id) ((so) ? &animation : NULL)
#define fn_h3dDataGetCurrentState(data) (data)
#define fn_p_stGetAnimInState(state) (state)
void __cdecl fn_vReinitDesignerVariablesWithFlags(AI_tdstMind *mind,tdeObjectTreeInit flag)
{
    assert(mind==entity.h_Brain->p_stMind && flag==OTI_PlayerDead);
    ++resets;
}
static int fn_ucChangeComportIntell(AI_tdstIntelligence *ai,AI_tdstComport *to)
{
    ai->p_stCurrentComport=to;
    return 1;
}
#include "oso_life.h"

static void vacancy(HIE_tdstSuperObject *so, StandardGame *st,
                    AI_tdstIntelligence *ai, AI_tdstIntelligence *reflex)
{
    unsigned long owners[4]={1,2,0,0};
    OsoLife life={0};
    OsoReturn slots[4]={{0}};
    OsoLifeFrame frame={0};
    OsoDecision d;
    HIE_tdstSuperObject other={0};
    AI_tdstComport *actions=ai->p_stCurrentComport,*responses=reflex->p_stCurrentComport;
    assert(oso_sync_owners(&life,slots,owners,3,so,st)==3);
    slots[0].hp=7; slots[1].hp=12;
    life.dead=1; life.ticks[0]=431;
    oso_death_pose[0]=oso_death_clip(so);
    /* A transport loss releases the roster bit, not the terminal script. */
    assert(oso_sync_owners(&life,slots,owners,2,so,st)==1);
    assert(oso_main_held(so) && !oso_main_held(&other));
    assert(!life.dead && life.roster==2 && slots[0].dead && slots[0].ticks==431);
    frame.present=frame.grounded=frame.safe_neighbor=2; frame.gates_known=1;
    d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    assert(d.action==OSO_CONTINUE && !life.dead && slots[1].hp==12);
    assert(!oso_sync_owners(&life,slots,owners,2,so,st) && oso_main_held(so));
    /* Reserved reconnect keeps this death's timer, clip and owner. */
    assert(oso_sync_owners(&life,slots,owners,3,so,st)==1 && !oso_main_held(so));
    assert(life.dead==1 && life.ticks[0]==431 && oso_death_pose[0]==oso_death_clip(so));
    frame.present=3;
    d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    assert(d.action==OSO_SPECTATE && life.ticks[0]==430);
    /* Voluntary release and a new identity cannot inherit the old wait. */
    owners[0]=0;
    assert(oso_sync_owners(&life,slots,owners,2,so,st)==1 && oso_main_held(so));
    assert(!oso_death_pose[0] && !slots[0].hp && !slots[0].dead);
    owners[0]=7;
    assert(oso_sync_owners(&life,slots,owners,3,so,st)==1 && !oso_main_held(so));
    assert(life.dead==1 && life.ticks[0]==0 && oso_death_pose[0]==oso_death_clip(so));
    frame.safe_neighbor=0;
    assert(oso_life_step(&life,frame,(OsoCheckpoint){0}).action==OSO_SPECTATE);
    frame.safe_neighbor=2;
    d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    assert(d.action==OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead==1 && d.follow==2);
    assert(oso_recover_hero(0,so,st,0) && !resets);
    assert(oso_life_commit(&life,d,1,OSO_FREE_PLAY,0));
    /* Neither ordinary HP zero nor stale death evidence may park a hero. */
    oso_sync_owners(&life,slots,owners,2,so,st);
    assert(!oso_main_held(so));
    for (unsigned i=0;i<5;i++) {
        oso_sync_owners(&life,slots,owners,3,so,st);
        life.dead=1; oso_death_pose[0]=oso_death_clip(so);
        if (i==0) st->ucHitPoints=1;
        if (i==1) ai->p_stCurrentComport=actions+23; /* AI45 */
        if (i==2) reflex->p_stCurrentComport=responses+3;
        if (i==3) ++oso_death_pose[0];
        oso_sync_owners(&life,slots,owners,2,so,st);
        if (i==4) {
            assert(oso_main_held(so));
            gp_stDynamicWorld=&other;
            oso_sync_owners(&life,slots,owners,2,so,st);
            gp_stDynamicWorld=&world;
        }
        assert(!oso_main_held(so));
        st->ucHitPoints=0;
        ai->p_stCurrentComport=actions;
        reflex->p_stCurrentComport=responses;
    }
    oso_death_pose[0]=0;
}

static void recovery(HIE_tdstSuperObject *so)
{
    AI_tdstComport action[45]={0},response[14]={0};
    AI_tdstScriptAI intel={action,45},reflex={response,14},*a=&intel,*b=&reflex;
    AI_tdstActionTable it={0},rt={0};
    AI_tdstIntelligence i={&a,action+21,&it},r={&b,response,&rt};
    void *model=&i;
    DsgMem designer={&model,&r};
    AI_tdstMind mind={&i,&r,&designer};
    Brain brain={&mind};
    StandardGame st={0};
    unsigned collider=4;
    entity.h_CollSet=&collider;
    entity.h_Brain=&brain;
    vacancy(so,&st,&i,&r);
    assert(!oso_recover_hero(3,so,&st,0)); /* no recorded death */
    oso_death_pose[3]=oso_death_clip(so);
    ++animation.uwNumOfA3dGENERAL;
    assert(!oso_recover_hero(3,so,&st,0));
    --animation.uwNumOfA3dGENERAL;
    st.otObjectModelType=1;
    assert(oso_recover_hero(3,so,&st,1) && !resets);
    st.otObjectModelType=0;
    r.p_stCurrentComport=response+2;
    assert(oso_recover_hero(3,so,&st,1) && !resets);
    r.p_stCurrentComport=response;
    designer.p_cDsgMemBuffer=NULL;
    assert(!oso_recover_hero(3,so,&st,0) && !resets);
    designer.p_cDsgMemBuffer=&r;
    it.ucNbEntries=1;
    assert(!oso_recover_hero(3,so,&st,0) && !resets);
    it.ucNbEntries=0;
    assert(oso_recover_hero(3,so,&st,0) && !resets);
    assert(collider==4);
    assert(oso_recover_hero(3,so,&st,1) && resets==1);
    oso_discard_old_contacts(so,oso_life_dyn(so));
    assert(!collider);
    entity.h_CollSet=NULL;
    assert(i.p_stCurrentComport==action+1 && r.p_stCurrentComport==response+3);
    assert(oso_recover_hero(3,so,&st,1) && resets==1);
    i.p_stCurrentComport=action+44;
    r.p_stCurrentComport=response;
    assert(oso_recover_hero(3,so,&st,1) && resets==2);
    assert(i.p_stCurrentComport==action+1 && r.p_stCurrentComport==response+3);
    entity.h_Brain=NULL;
}

static int oso_view_place(HIE_tdstSuperObject *actor, const float xyz[3])
{
    ++attempts;
    if (reject == 1) return 0;
    *actor->hGlobalMatrix = (MTH3D_tdstVector){xyz[0],xyz[1],xyz[2]};
    if (!reject) actor->sector = xyz[0] == 5 ? &destination : &origin;
    return 1;
}

int main(void)
{
    MTH3D_tdstVector point = {5,2,1}, old = {0,0,1};
    HIE_tdstSuperObject live = {&point,&point,&world,&destination,{1,0,0,0,0}};
    HIE_tdstSuperObject dead = {&old,&old,&world,&origin,{0,0,0,0,0}};
    OsoStand *now = NULL, *row = oso_stands[3];
    unsigned a,b,hazard,*material=&hazard;
    DNM_tdstReport report={0,{&material},{&material}};
    recovery(&dead);
    party[3]=&live;
    present=9;
    assert(!oso_near_player(&dead,7) && oso_near_player(&dead,8));
    lost=8;
    assert(!oso_near_player(&dead,8));
    present=1;
    lost=0;
    assert(!oso_near_player(&dead,8));
    {
        HIE_tdstSuperObject mount={&old,&old,&world,&origin,{0},HIE_C_ulActor};
        for (a=0;a<4;a++) {
            unsigned bit=1u<<a;
            party[a]=&live;
            present=bit;
            live.hFatherDyn=&mount;
            live.dynamics.support=&mount;
            assert(!oso_near_player(&mount,1)); /* script-only parent */
            assert(!oso_live_support(a+1));
            live.dynamics.linked=1;
            assert(oso_near_player(&mount,1)); /* rider far from pivot */
            assert(oso_live_support(a+1)==&mount);
            assert(!oso_near_player(&mount,0));
            in_scene=1;
            assert(!oso_near_player(&mount,1));
            in_scene=0;
            scripted=1;
            assert(!oso_near_player(&mount,1));
            scripted=0;
            live.superimposed=1;
            assert(!oso_near_player(&mount,1));
            live.superimposed=0;
            lost=bit;
            assert(!oso_near_player(&mount,1));
            assert(!oso_live_support(a+1));
            lost=0;
            live.dynamics.support=&dead;
            assert(!oso_near_player(&mount,1)); /* stale unrelated link */
            assert(!oso_live_support(a+1));
            live.dynamics.support=NULL;
            live.dynamics.linked=0;
            live.hFatherDyn=&world;
            party[a]=NULL;
        }
    }
    for (a=1;a<=8;a*=2) {
        assert(!oso_intangible_pair(a,0,0) && !oso_intangible_pair(0,a,0));
        assert(oso_intangible_pair(0,a,a) && oso_intangible_pair(a,0,a));
        for (b=1;b<=8;b*=2) assert(oso_intangible_pair(a,b,0)==(a!=b));
    }
    assert(!oso_intangible_pair(0,0,15));
    for (oso_sim = 1; oso_sim <= 11; ++oso_sim) {
        now = &row[oso_sim];
        assert(oso_support_sample(&live,now,8));
        assert(!oso_last_support(3,now));
    }
    now = &row[12];
    assert(oso_support_sample(&live,now,8));
    assert(oso_last_support(3,now) == now);
    row[6].hp = 7;
    assert(!oso_last_support(3,now));
    row[6].hp = 8;
    row[6].sector = &origin;
    assert(!oso_last_support(3,now));
    row[6].sector = &destination;
    row[6].tick = 0;
    assert(!oso_last_support(3,now));
    row[6].tick = 6;
    row[6].pos.xX = 3.5f;
    assert(!oso_last_support(3,now)); /* warp */
    row[7].pos.xX=3.85f;
    row[8].pos.xX=4.2f;
    row[9].pos.xX=4.55f;
    assert(oso_last_support(3,now) == &row[7]);
    reject = 1;
    assert(!oso_return_to_support(&dead,now) && attempts == 1);
    reject = 2;
    assert(!oso_return_to_support(&dead,now) && attempts == 3 && old.xX == 0);
    reject = 0;
    assert(oso_return_to_support(&dead,now));
    assert(old.xX == 5 && dead.sector == &destination);
    {
        OsoStand wrong_sector=*now;
        OsoStand *candidate[4]={&wrong_sector,NULL,NULL,now};
        int before=attempts;
        wrong_sector.pos.xX=0;
        assert(oso_return_to_party(&dead,candidate,1) && attempts==before+3);
        assert(old.xX==5 && dead.sector==&destination);
        assert(oso_return_to_party(&dead,candidate,8) && attempts==before+4);
        candidate[3]=NULL;
        assert(!oso_return_to_party(&dead,candidate,1) && attempts==before+6);
        assert(old.xX==5 && dead.sector==&destination);
    }
    {
        HIE_tdstSuperObject mount={0};
        dead.hFatherDyn=&mount;
        dead.dynamics.linked=dead.dynamics.lock=1;
        assert(!oso_return_to_support(&dead,now)); /* non-actor parent */
        mount.ulTypeOfLinkedObject=HIE_C_ulActor;
        dead.dynamics.unsupported=1;
        assert(!oso_return_to_support(&dead,now));
        dead.dynamics.unsupported=0;
        dead.superimposed=1;
        assert(!oso_return_to_support(&dead,now));
        dead.superimposed=0;
        assert(!oso_return_to_support(&dead,NULL));
        assert(dead.hFatherDyn==&mount && !releases);
        assert(oso_return_to_support(&dead,now) && releases==1);
        assert(!dead.dynamics.lock && !dead.dynamics.linked && dead.hFatherDyn==&world);
        dead.hFatherDyn=&mount; /* hierarchy link without an MEC platform */
        assert(!oso_detach_dead_platform(&dead) && dead.hFatherDyn==&mount);
        assert(oso_return_to_support(&dead,now) && releases==1 && dead.hFatherDyn==&world);
        /* A moving attachment is already released on death, before a
           safe return point exists. Later landing must not free it twice. */
        dead.hFatherDyn=&mount;
        dead.dynamics.linked=dead.dynamics.lock=1;
        dead.superimposed=1;
        assert(!oso_detach_dead_platform(&dead) && dead.hFatherDyn==&mount);
        dead.superimposed=0;
        dead.dynamics.unsupported=1;
        assert(!oso_detach_dead_platform(&dead) && dead.hFatherDyn==&mount);
        dead.dynamics.unsupported=0;
        assert(oso_detach_dead_platform(&dead) && releases==2);
        assert(!dead.dynamics.lock && !dead.dynamics.linked && dead.hFatherDyn==&world);
        assert(!oso_detach_dead_platform(&dead) && releases==2);
        assert(!oso_detach_dead_platform(NULL));
        assert(oso_return_to_support(&dead,now) && releases==2);
        /* A forced link can outlive its platform handle. The lock still
           blocks native platform reassignment until the rider is freed. */
        dead.hFatherDyn=&mount;
        dead.dynamics.lock=1;
        assert(!dead.dynamics.linked);
        assert(oso_detach_dead_platform(&dead) && releases==3);
        assert(!dead.dynamics.lock && dead.hFatherDyn==&world);
        assert(!oso_detach_dead_platform(&dead) && releases==3);
        /* No forced link: leave a script's parent-only attachment alone. */
        dead.hFatherDyn=&mount;
        assert(!oso_detach_dead_platform(&dead) && dead.hFatherDyn==&mount);
        dead.hFatherDyn=&world;
        dead.dynamics.lock=1;
        assert(oso_detach_dead_platform(&dead) && releases==4);
        assert(!dead.dynamics.lock && dead.hFatherDyn==&world);
        assert(oso_return_to_support(&dead,now) && releases==4);
    }
    live.superimposed=1;
    assert(!oso_support_sample(&live,now,8));
    live.superimposed=0;
    interacting=&live;
    assert(!oso_support_sample(&live,now,8));
    interacting=&dead;
    assert(oso_support_sample(&live,now,8));
    interacting=NULL;
    live.dynamics.slide = 1;
    assert(!oso_support_sample(&live,now,8));
    live.dynamics.slide = 0;
    live.dynamics.ground = 0;
    assert(!oso_support_sample(&live,now,8));
    live.dynamics.ground = 1;
    live.dynamics.linked=1;
    assert(!oso_support_sample(&live,now,8));
    live.dynamics.linked=0;
    live.dynamics.lock=1;
    assert(!oso_support_sample(&live,now,8));
    live.dynamics.lock=0;
    live.dynamics.hit=1;
    assert(!oso_support_sample(&live,now,8));
    live.dynamics.hit=0;
    live.dynamics.report=&report;
    hazard=0;
    for (a=1;a<=16;a*=2) {
        report.surface=a;
        assert(!oso_support_sample(&live,now,8));
    }
    report.surface=C_WOT_ulGround;
    assert(oso_support_sample(&live,now,8));
    for (hazard=1;hazard<=16;hazard*=2)
        assert(!oso_support_sample(&live,now,8));
    report.surface=C_WOT_ulWall;
    hazard=C_xDNM_HURT_TYPE_GAME_MATERIAL;
    assert(!oso_support_sample(&live,now,8));
    report.surface=0;
    assert(oso_support_sample(&live,now,8)); /* Ignore stale report slots. */
    {
        DNM_tdstReport stale=report;
        dead.dynamics.report=&stale;
        reject=1;
        assert(!oso_return_to_support(&dead,now));
        assert(stale.floor.material==&material && stale.wall.material==&material);
        reject=0;
        assert(oso_return_to_support(&dead,now));
        oso_discard_old_contacts(&dead,oso_life_dyn(&dead));
        assert(!stale.floor.material && !stale.wall.material && !stale.surface);
        assert(report.floor.material==&material && report.wall.material==&material);
        /* The next actual hazard must still be recognized immediately. */
        stale.floor.material=&material;
        stale.surface=C_WOT_ulGround;
        assert(oso_support_hazard(&dead.dynamics));
        dead.dynamics.report=NULL;
    }
    oso_sim+=90;
    assert(!oso_return_to_support(&dead,now));
    point.xX = NAN;
    assert(!oso_support_sample(&live,now,8));
    assert(!oso_return_to_support(&dead,now));
    return 0;
}
