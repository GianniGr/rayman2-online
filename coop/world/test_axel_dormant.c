/* Real WORLD + CELLS staging functions, with a synthetic inactive list.
 * The runner supplies the subset of GameEng.c used by those functions. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "oso_scale_types.h"
#include "oso_scale_policy.h"
enum { GAM_C_Always=16,GAM_C_Active=4,GAM_C_Activable=2,GAM_C_DesactivateAtAll=1,
       OI_Always=1,OI_NeverBackWhenTaken=5,OI_WhenMapJustLoaded=3,E_EM_ModePlaying=1 };
typedef struct Actor {
    struct Actor *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,eInitFlagWhenDeadOrTaken;
    void *h_StandardGame,*h_3dData,*h_SectInfo;
} HIE_tdstSuperObject,tdstEngineObject,*MS_tdxHandleToStandardGame;
typedef struct { long id; char family[16],model[16]; unsigned flags; int hp,maximum,interaction; } OsoEntity;
typedef struct { unsigned long tick,epoch; int seat; } OsoGuestSwitch;
static HIE_tdstSuperObject world,inactive,boss,*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&inactive;
static struct { const char *szLevelName; int eEngineMode; } g_stEngineStructure={"Water_20",1};
static int seat,removed;
static unsigned long epoch,tick;
static unsigned long oso_snapshot_epoch(void) { return epoch; }
static unsigned long oso_snapshot_tick(void) { return tick; }
static int oso_seat(void) { return seat; }
static const char *oso_level(void) { return "Water_20"; }
static int oso_world_actor(HIE_tdstSuperObject *so,void *second) { return so==&boss && so!=second; }
static int oso_replicated_enemy(HIE_tdstSuperObject *so) { return so==&boss; }
static void fn_vKillEngineObjectNotAlways(tdstEngineObject *o)
{
    assert(o==&boss);
    ++removed;
    o->ucMiscFlags=43;
}
#define oso_std(o) (o)
#define oso_type_label(buf,id,model) strcpy(buf,(model) ? "STN_ouodeugwod" : "garde_tfeu")
#define HIE_fn_hGetSuperObjectObject(o) (o)
#include <axel_dormant.inc>

int main(void)
{
    unsigned failed=0;
    uint32_t cells[45]={0};
    assert(sizeof(void *)==4);
    for (unsigned party=1;party<=4;party++) for (int i=0;i<18;i++) {
        OsoScaleState stats={0};
        oso_scale_step(&stats,party,3,3,0);
        OsoEntity e={23,"garde_tfeu","STN_ouodeugwod",43,stats.previous_hp,stats.previous_max,0};
        boss=(HIE_tdstSuperObject){NULL,NULL,&inactive,22,13,16,42,OI_WhenMapJustLoaded,&boss,&boss,&boss};
        inactive.hFirstElementDyn=&boss;
        tick+=2;
        epoch=5; seat=4; removed=0; cells[36]=32;
        g_stEngineStructure.szLevelName="Water_20";
        assert(!oso_boss_pool(e.id,e.family,e.model,e.hp,e.maximum)); /* no wake */
        assert(!oso_sync_dormant_enemy(&e,NULL)); /* unpaired WORLD */
        switch (i) {
        case 1: cells[36]=64; break;
        case 2: e.flags=42; break;
        case 3: e.flags=46; break;
        case 4: e.interaction=1; break;
        case 5: --e.hp; break;
        case 6: e.maximum=e.hp=4; break;
        case 7: ++e.id; break;
        case 8: ++boss.otObjectModelType; break;
        case 9: ++boss.otObjectFamilyType; break;
        case 10: e.model[0]='X'; break;
        case 11: boss.eInitFlagWhenDeadOrTaken=OI_Always; break;
        case 12: boss.h_3dData=NULL; break;
        case 13: g_stEngineStructure.szLevelName="Water_10"; break;
        case 14: boss.ucMiscFlags=46; break;
        }
        oso_stage_guardian(&e,tick,seat);
        if (i==15) ++tick;
        if (i==16) ++epoch;
        if (i==17) seat=2;
        oso_guardian_owned(tick,cells,NULL);
        oso_guardian_owned(tick,cells,NULL);
        if (removed!=(i==0)) {
            printf("FAIL dormant Axel party %u case %d callbacks %d\n",party,i,removed);
            ++failed;
        }
    }
    printf("Axel dormant failures: %u\n",failed);
    return failed!=0;
}
