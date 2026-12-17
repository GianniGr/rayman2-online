#include <assert.h>
#include <stddef.h>
/* Native engine doubles for the guest's correction between mechanics steps. */
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *support;
    int init, simple, locked, rotate, translate, invert;
    float current, previous, add;
} DNM_tdstDynamics;
struct Actor {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    int ulTypeOfLinkedObject,hLocalMatrix,hGlobalMatrix,superimposed;
    DNM_tdstDynamics dyn;
};
static HIE_tdstSuperObject heroes[4];
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,scene,dead,gone;
static unsigned live=15,leases=15;
#define HIE_C_ulActor 1
#define HIE_fn_SO_bIsSuperimposed(a) ((a)->superimposed)
#define oso_scene_active() scene
#define oso_control_sequence() 0
#define oso_encounter_held() 0
#define oso_team_wipe() 0
#define oso_reconnecting() 0
#define oso_party_paused() 0
#define oso_roster() live_mask()
static unsigned live_mask(void) { return live; }
#define oso_dead() dead
#define oso_player_actor(n) (&heroes[(n)-1])
#define oso_actor_generation(n) (leases & (1u<<((n)-1)))
static int oso_position(int seat,float xyz[3]) { xyz[0]=10; return seat!=gone; }
#define fn_p_stDynamGetDynamicsSO(a) (&(a)->dyn)
#define DNM_M_bDynamicsIsInit(d) ((d)->init)
#define DNM_M_bDynamicsIsComplexSize(d) (!(d)->simple)
#define DNM_M_bDynamicsIsLockPlatform(d) ((d)->locked)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->support)
#define MEC_fn_bIsBaseMechanic(d) (!(d)->simple)
#define DNM_M_pDynamicsGetAddTranslation(d) (&(d)->add)
#define MTH3D_M_vNullVector(v) (*(v)=0)
#define DNM_M_vDynamicsSetImposeTranslation(d,n) ((d)->translate=(n))
#define DNM_M_vDynamicsSetImposeRotation(d,n) ((d)->rotate=(n))
#define DNM_M_vDynamicsSetComputeInvertMatrix(d,n) ((d)->invert=(n))
static void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *so)
{
    so->dyn.current=so->dyn.previous=(float)so->hGlobalMatrix;
}
#define OSO_PLATFORM_ENGINE
#include "oso_platform.h"
#define ROT " 73,32767,0,0,0,32767,0"

static void passenger_dynamics(void)
{
    HIE_tdstSuperObject board={0},npc={0};
    OsoPassengerFrame frame={7,10};
    DNM_tdstDynamics *d=&board.dyn;
    board.hGlobalMatrix=8;
    board.hFirstElementDyn=&heroes[1];
    heroes[1].hNextBrotherDyn=&heroes[3];
    for (int i=1;i<=3;i+=2) {
        heroes[i].ulTypeOfLinkedObject=HIE_C_ulActor;
        heroes[i].hLocalMatrix=heroes[i].hGlobalMatrix=1;
        heroes[i].hFatherDyn=heroes[i].dyn.support=&board;
        frame.support[i]=frame.local_parent[i]=&board;
    }
    d->current=d->previous=3;
    d->translate=d->rotate=1;
    d->add=5;
    npc.ulTypeOfLinkedObject=HIE_C_ulActor;
    assert(!oso_platform_rebase(&frame,&board,d,8));
#define REJECT(field,value,reset) do { (field)=(value); \
    assert(!oso_platform_rebase(&frame,&board,d,7)); (field)=(reset); } while(0)
    REJECT(heroes[3].hNextBrotherDyn,&npc,NULL);
    REJECT(heroes[3].dyn.support,&npc,&board);
    REJECT(heroes[3].dyn.locked,1,0);
    REJECT(heroes[3].hLocalMatrix,0,1);
    REJECT(frame.support[3],NULL,&board);
    REJECT(frame.announced,2,10);
    REJECT(scene,1,0);
    REJECT(dead,8,0);
    REJECT(gone,4,0);
    REJECT(live,7,15);
    REJECT(leases,7,15);
    REJECT(d->init,1,0);
#undef REJECT
    assert(d->current==3 && d->previous==3 && d->translate && d->rotate && d->add==5);
    assert(oso_platform_rebase(&frame,&board,d,7));
    assert(!d->translate && !d->rotate && !d->add && d->invert);
    assert(d->previous==8 && d->current==8);
    /* A rider corrected to 10 only inherits the next native one-unit move. */
    d->current+=1+d->add;
    assert(10+(d->current-d->previous)==11);
}
int main(void)
{
    OsoRotation r[OSO_PLATFORM_CAP];
    double v[9];
    short q[6];
    passenger_dynamics();
    assert(oso_rotation_frame("PLATFORM 7 1" ROT "\n",7,r)==1 && r[0].id==73);
    assert(r[0].riders==-1);
    {
        int a,b;
        void *support[4]={&a,&b,&a,NULL};
        OsoPassengerFrame observed={7,5};
        assert(oso_platform_passengers(support,&a)==5 && oso_platform_passengers(support,&b)==2);
        assert(!oso_platform_passengers(support,NULL));
        assert(oso_platform_riding(&observed,7,3) && oso_platform_riding(&observed,7,1));
        assert(!oso_platform_riding(&observed,7,4) && !oso_platform_riding(&observed,8,1));
        assert(!oso_platform_riding(&observed,7,0) && !oso_platform_riding(&observed,7,5));
        assert(oso_rotation_frame("PLATFORM 7 2" ROT ",R5 82,32767,0,0,0,32767,0,R10\n",7,r)==2);
        assert(r[0].riders==5 && r[1].riders==10);
        assert(!oso_rotation_frame("PLATFORM 7 2" ROT ",R5 82,32767,0,0,0,32767,0,R12\n",7,r));
        assert(oso_rotation_frame("PLATFORM 7 1" ROT ",R0\n",7,r)==1 && !r[0].riders);
        assert(!oso_rotation_frame("PLATFORM 7 1" ROT ",R16\n",7,r));
        assert(!oso_rotation_frame("PLATFORM 7 1" ROT ",R01\n",7,r));
        assert(!oso_rotation_frame("PLATFORM 7 1" ROT ",R-1\n",7,r));
        assert(!oso_rotation_frame("PLATFORM 7 1" ROT ",2\n",7,r));
    }
    assert(!oso_rotation_frame("PLATFORM 7 1" ROT,8,r));
    assert(!oso_rotation_frame("PLATFORM 7 2" ROT ROT,7,r));
    assert(!oso_rotation_frame("PLATFORM 7 2" ROT,7,r));
    assert(!oso_rotation_frame("PLATFORM 7 1" ROT " x",7,r));
    assert(!oso_rotation_frame("PLATFORM 7 1 4,32768,0,0,0,32767,0",7,r));
    assert(!oso_rotation_frame("PLATFORM 7 1 4,32767,0,0,32767,0,0",7,r));
    {
        char rows[96]=ROT ",R5", line[128];
        int count=1,used=(int)strlen(rows),initial=used;
        short right[]={0,32767,0,-32767,0,0};
        short malformed[]={0,32767,0,0,32767,0};
        assert(!oso_append_facing(rows,sizeof rows,&used,&count,14,malformed));
        assert(!oso_append_facing(rows,sizeof rows,&used,&count,0,right));
        assert(!oso_append_facing(rows,initial+5,&used,&count,14,right));
        assert(count==1 && used==initial && !strcmp(rows,ROT ",R5"));
        assert(oso_append_facing(rows,sizeof rows,&used,&count,14,right));
        snprintf(line,sizeof line,"PLATFORM 123 %d%s\n",count,rows);
        assert(oso_rotation_frame(line,123,r)==2);
        assert(r[0].id==73 && r[0].riders==5 && r[1].id==14 && r[1].riders==-1);
        assert(!memcmp(r[1].v,right,sizeof right));
        count=OSO_PLATFORM_CAP;
        assert(!oso_append_facing(rows,sizeof rows,&used,&count,16,right));
        assert(count==OSO_PLATFORM_CAP && used==(int)strlen(rows));
    }
    for (int i=0;i<360;i++) {
        double a=i*.0174532925199433,b=i*.051;
        double input[]={cos(a),sin(a),0, -sin(a)*cos(b),cos(a)*cos(b),sin(b),
                        sin(a)*sin(b),-cos(a)*sin(b),cos(b)};
        assert(oso_rotation_pack(q,input) && oso_rotation_unpack(v,q));
        for (int j=0;j<9;j++) assert(fabs(input[j]-v[j])<.00008);
        assert(fabs(oso_dot3(v,v+3))<1e-8);
        input[6]*=-1; input[7]*=-1; input[8]*=-1;
        assert(!oso_rotation_pack(q,input));
        input[0]=NAN;
        assert(!oso_rotation_pack(q,input));
    }
    puts("360 platform rotations and malformed snapshot cases passed");
    return 0;
}
