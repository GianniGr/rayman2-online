/* Isolated guest fixture. Inputs start at the successful oso_decode_world
 * boundary. P22's cast check and the native placement primitive are mocked. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { E_EM_ModePlaying=1, GAM_C_Active=4, GAM_C_Always=16,
       GAM_C_DesactivateAtAll=1, OSO_ENTITY_CAP=192 };
typedef struct { long id; char family[16],model[16]; int flags; } OsoEntity;
typedef struct { unsigned ucMiscFlags,hp,maxhp; } Std,*MS_tdxHandleToStandardGame;
typedef struct Actor {
    struct Actor *hFatherDyn;
    Std st;
    float pos[3];
} HIE_tdstSuperObject;
static HIE_tdstSuperObject world,other,adult,clones[4],runner,*players[4];
static HIE_tdstSuperObject *gp_stDynamicWorld=&world;
static struct {
    int eEngineMode;
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure={E_EM_ModePlaying,"bonux",&runner,NULL};
static int local,paired,shared,paused,retry,wipe,scene,held,refuse;
static unsigned roster,placements;
static uint64_t lease=UINT64_C(0x100000004);
static unsigned long tick=2,epoch=8;
static const char *level="Bonux";
static const char wire[]="committed WORLD",foreign[]="other WORLD";
/* Relevant rows and positions from the first two PC Bonux receipts.
 * The rotating entity order and UselessCulling bit can both change. */
static OsoEntity cast[]={
    {21,"ludiv","MIC_LudiBonux",46},
    {22,"bebe_globox","OLD_bebe_globox",14},
    {15,"Pirate_lunette","MIC_LunetteBonu",14},
    {13,"bebe_globox","MIC_Bebe_Bonux",14}
};
static float state[2][3]={{178.537598f,-122.194725f,-55.6991615f},
                          {307.997314f,-115.116104f,-35.7532845f}};

static int oso_seat(void){return local;}
static const char *oso_level(void){return level;}
static unsigned oso_roster(void){return roster;}
static unsigned long oso_snapshot_tick(void){return paired ? tick : 0;}
static unsigned long oso_snapshot_epoch(void){return epoch;}
static const char *oso_world_line(void){return paired ? wire : NULL;}
static int oso_client_snapshot(float out[2][3])
{
    if (!paired) return 0;
    memcpy(out,state,sizeof state);
    return paired;
}
static void *oso_player_actor(int seat)
{
    assert(seat>=1 && seat<=4);
    return (roster&(1u<<(seat-1))) ? players[seat-1] : NULL;
}
static uint64_t oso_actor_generation(int seat){return oso_player_actor(seat) ? lease : 0;}
static Std *oso_std(HIE_tdstSuperObject *so){return so ? &so->st : NULL;}
static int oso_party_paused(void){return paused;}
static int oso_reconnecting(void){return retry;}
static int oso_team_wipe(void){return wipe;}
static int oso_scene_active(void){return scene;}
static int oso_encounter_held(void){return held;}
int oso_bonus_shared_runner(void){return shared && g_stEngineStructure.g_hMainActor==&runner;}
void *oso_bonus_template(void *main){return main==&runner && shared ? &adult : NULL;}
static int oso_view_place(HIE_tdstSuperObject *actor,const float xyz[3])
{
    assert(actor==&runner && actor==g_stEngineStructure.g_hMainActor);
    if (refuse) return 0;
    memcpy(actor->pos,xyz,sizeof actor->pos);
    ++placements;
    return 1;
}
#include "oso_bonus_view.h"

static void join(int seat,unsigned mask)
{
    local=paired=seat;
    roster=mask;
    shared=1;
    ++epoch;
    adult=(HIE_tdstSuperObject){&world,{0,12,30},{0}};
    runner=(HIE_tdstSuperObject){&world,{14,3,3},{0}};
    for (int i=0;i<4;i++) {
        clones[i]=adult;
        clones[i].st.ucMiscFlags=GAM_C_Always|GAM_C_Active;
        players[i]=i+1==seat ? &adult : &clones[i];
    }
}

static OsoBonusView sample(void)
{
    return oso_bonus_view_begin(wire,tick,3,cast,3,0);
}

static void check_seat(int seat,unsigned mask)
{
    OsoBonusView v;
    join(seat,mask);
    assert(oso_bonus_view_guest());
    v=sample();
    assert(v.first_hp==2);
    /* Exercise the coordinator's loop with a baby 3/3 in the primary
     * channel. Even remote P1 is an adult, while P2..4 still take updates. */
    for (int i=v.first_hp;i<=4;i++) {
        Std *st=oso_std(oso_player_actor(i));
        if (st) { st->hp=i==1 ? 3 : 10; st->maxhp=i==1 ? 3 : 30; }
    }
    assert(oso_bonus_view_apply(&v));
    assert(!memcmp(runner.pos,state[0],sizeof runner.pos));
    assert(memcmp(runner.pos,state[1],sizeof runner.pos));
    assert(runner.st.hp==3 && runner.st.maxhp==3);
    for (int i=1;i<=4;i++) {
        HIE_tdstSuperObject *so=oso_player_actor(i);
        if (so) {
            assert(so->st.hp==(i==1 ? 12u : 10u) && so->st.maxhp==30);
            assert(!so->pos[0] && !so->pos[1] && !so->pos[2]);
        }
    }
    runner.pos[1]+=4; /* a guest step between two receipts */
    v=sample();
    assert(oso_bonus_view_apply(&v) && runner.pos[1]==state[0][1]);
}

static void reject(OsoBonusView v)
{
    assert(v.first_hp==2 && !oso_bonus_view_apply(&v));
}

static void transitions(void)
{
    OsoBonusView v;
    unsigned before=placements;
    join(4,8);
    /* Late join: host has switched, guest has only queued the swap. */
    g_stEngineStructure.g_hMainActor=&adult;
    g_stEngineStructure.g_hNextMainActor=&runner;
    v=sample();
    assert(oso_bonus_view_guest() && v.first_hp==2);
    g_stEngineStructure.g_hMainActor=&runner;
    g_stEngineStructure.g_hNextMainActor=NULL;
    reject(v);
    /* Opposite skew: native guest runner, host adult. A low adult HP
     * cannot stand in for the absence of the runner's ordinary WORLD row. */
    reject(oso_bonus_view_begin(wire,tick,12,cast,4,0));
    reject(oso_bonus_view_begin(wire,tick,3,cast,4,0));
    reject(oso_bonus_view_begin(wire,tick,12,cast,3,0));
    reject(oso_bonus_view_begin(wire,tick,3,cast,3,1));
    reject(oso_bonus_view_begin(wire,tick,3,cast,2,0));
    reject(oso_bonus_view_begin(foreign,tick,3,cast,3,0));
    reject(oso_bonus_view_begin(wire,tick-1,3,cast,3,0));
    cast[0].model[0]='X'; reject(sample()); cast[0].model[0]='M';
    cast[2].flags|=GAM_C_Always; reject(sample()); cast[2].flags=46;
    shared=0; reject(sample()); shared=1;
    paired=0; reject(sample()); paired=3; reject(sample()); paired=local;
    state[0][0]=NAN; reject(sample());
    state[0][0]=100001.f; reject(sample()); state[0][0]=186.652023f;
    v=sample(); ++tick; reject(v);
    v=sample(); ++epoch; reject(v);
    v=sample(); ++lease; reject(v);
    v=sample(); gp_stDynamicWorld=&other; reject(v); gp_stDynamicWorld=&world;
    v=sample(); g_stEngineStructure.g_hNextMainActor=&runner; reject(v);
    g_stEngineStructure.g_hNextMainActor=NULL;
    v=sample(); shared=0; reject(v); shared=1;
    players[3]=&runner; reject(v); players[3]=&adult;
    runner.hFatherDyn=&adult; reject(v); runner.hFatherDyn=&world;
    runner.st.ucMiscFlags=0; reject(v); runner.st.ucMiscFlags=14;
    paused=1; reject(v); paused=0;
    retry=1; reject(v); retry=0;
    wipe=1; reject(v); wipe=0;
    scene=1; reject(v); scene=0;
    held=1; reject(v); held=0;
    refuse=1; reject(v); refuse=0;
    assert(placements==before);
    assert(oso_bonus_view_apply(&v) && runner.pos[0]==state[0][0]);
    local=0; v=sample();
    assert(v.first_hp==1 && !oso_bonus_view_apply(&v));
    local=4; level="Mapmonde";
    v=sample();
    assert(v.first_hp==1 && !oso_bonus_view_apply(&v));
    g_stEngineStructure.szLevelName=level;
    assert(!oso_bonus_view_guest() && sample().first_hp==1);
}

int main(void)
{
    for (int seat=1;seat<=4;seat++) check_seat(seat,15);
    for (int seat=2;seat<=4;seat++) check_seat(seat,1u<<(seat-1));
    transitions();
    puts("PASS Bonux guest runner: shared STATE, WORLD identity, sparse seats and HP isolation");
    return 0;
}
