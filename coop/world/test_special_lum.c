/* Standalone interpreter-boundary fixture; compile with -Iworld. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "oso_cage_lums.h"

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1, E_EM_ModePlaying=1 };
typedef struct {
    unsigned otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned eInitFlagWhenOutOfZone,eInitFlagWhenDeadOrTaken,ucMiscFlags,ucHitPoints,ucHitPointsMax;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { Standard *h_StandardGame; int h_3dData; } tdstEngineObject;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType,eInitType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ulSize,ucNbDsgVar; AI_tdstDsgVarInfo *p_stDsgVarInfo; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; unsigned char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef double MTH3D_tdstVector;
typedef struct Actor {
    struct Actor *hFatherDyn,*hFirstElementDyn;
    double *hGlobalMatrix;
    Standard st;
    tdstEngineObject obj;
} HIE_tdstSuperObject;
static HIE_tdstSuperObject heroes[4],lum,root,world,*gp_stDynamicWorld=&root;
static HIE_tdstSuperObject *oso_running_pickup,*oso_pickup_owner,*oso_gate_candidate;
static struct {
    const char *szLevelName;
    int eEngineMode;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure;
static unsigned long GAM_g_ulEngineTrameNumber;
static unsigned GAM_g_bEngineFrozen,GAM_g_bInGameMenu,oso_reaction_kind,oso_pickup_reads;
static unsigned guest,dead,staged,connected,registered,rule,alias,seat,calls,kills,sets,wake;
static uint64_t lease;
static double distance,origin;
static OsoCageLumWorld state;
static AI_tdstDsgVarInfo fields[7];
static AI_tdstDsgVar schema={22,7,fields},*model=&schema;
static unsigned char data[22];
static AI_tdstDsgMem mem={&model,data};
static Standard *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static unsigned oso_learn_rule(HIE_tdstSuperObject *so) { assert(so==&lum); return rule; }
static int oso_world_actor(HIE_tdstSuperObject *so,void *other) { return so==&lum && so!=other; }
static void *oso_actor2(void) { return &heroes[1]; }
static unsigned oso_seat(void) { return guest; }
static unsigned oso_dead_mask(void) { return dead; }
static unsigned oso_active_roster(void) { return connected; }
static uint64_t oso_actor_generation(unsigned slot) { return slot==seat ? lease : 0; }
static void *oso_player_actor(unsigned slot) { return &heroes[(slot==alias ? seat : slot)-1]; }
static int oso_mine_staged(void *so) { return so==oso_pickup_owner && staged==1; }
static int oso_razor_recovery_staged(void *so) { return so==oso_pickup_owner && staged==2; }
static void oso_type_label(char *name,long id,int is_model)
{
    assert(id==(is_model ? 34 : 9));
    strcpy(name,is_model ? "CHR_lums_basic" : "Lums");
}
static AI_tdstDsgMem *oso_cage_lum_mem(HIE_tdstSuperObject *so) { return so==&lum ? &mem : NULL; }
static unsigned oso_cage_lum_integer(AI_tdstDsgMem *m,unsigned i)
{
    uint32_t value;
    memcpy(&value,m->p_cDsgMemBuffer+i,4);
    return value;
}
static HIE_tdstSuperObject *oso_credit_world(void) { return &world; }
static int oso_world_cell_value(unsigned i,unsigned *out) { *out=state.cells[i]; return registered; }
static int oso_cage_lum_snapshot(HIE_tdstSuperObject *w,OsoCageLumWorld *out)
{
    *out=state;
    return w==&world && registered;
}
static void fn_vKillEngineObjectNotAlways(tdstEngineObject *obj)
{
    assert(obj==&lum.obj);
    ++kills;
    lum.st.ucMiscFlags=3;
}
static void oso_cage_lum_react(HIE_tdstSuperObject *,unsigned);
#define oso_party_paused() 0
#define oso_scene_active() 0
#define oso_ski_staged(so) 0
#define oso_shell_staged(so) 0
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) ((so)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(v) (v)
#define MTH3D_M_vSubVector(d,a,b) (*(d)=*(a)-*(b))
#define MTH3D_M_xSqrVector(d) (*(d)* *(d))
#define getenv(name) NULL
#include "oso_special_lum.h"

enum Fault {
    OK, MISS, NO_READ, NO_KEY, BAD_RULE, WRONG_MAX_OBJECT, REPEAT_READ, NO_MAX, WRONG_AMOUNT,
    WRONG_OWNER, REUSE, VETO, REPEATED_SET, NO_WITNESS, BAD_HP, NO_KILL, EXTRA_BIT,
    EXTRA_WORD, COUNTER, ORDINAL, NEW_TICK, LOST_WORLD, CHANGED_DSG, BAD_WITNESS, BAD_FLAGS, LOST_OWNER
};
static enum Fault fault;

/* Fixture only: supply the effects and order of retail I2 to the real hooks.
 * The native setter receives its already redirected object and evaluated byte. */
static void oso_cage_lum_react(HIE_tdstSuperObject *so,unsigned slot)
{
    tdstEngineObject *operand=&heroes[0].obj,*recipient=&heroes[slot-1].obj;
    unsigned amount;
    ++calls;
    assert(so==&lum && slot==seat);
    wake=oso_gate_candidate==so;
    if (fault==MISS) return;
    if (fault!=NO_READ) ++oso_pickup_reads;
    if (fault!=NO_KEY) state.cells[31]|=0x00200000u;
    if (fault==BAD_RULE) rule=1;
    if (fault==WRONG_MAX_OBJECT) operand=&heroes[2].obj;
    assert(oso_special_lum_max(&world,operand)==operand);
    assert(oso_special_lum_allow(&world,operand,7));
    oso_special_lum_set(&world,&heroes[0],7);
    if (fault!=NO_MAX) operand=oso_special_lum_max(so,operand);
    if (fault==REPEAT_READ) oso_special_lum_max(so,&heroes[0].obj);
    amount=operand->h_StandardGame->ucHitPointsMax;
    if (fault==WRONG_AMOUNT) ++amount;
    if (fault==WRONG_OWNER) recipient=&heroes[0].obj;
    if (fault==REUSE) ++lease;
    if (oso_special_lum_allow(so,recipient,amount) && fault!=VETO) {
        ++sets;
        recipient->h_StandardGame->ucHitPoints=amount-(fault==BAD_HP);
        if (fault!=NO_WITNESS)
            oso_special_lum_set(so,fault==BAD_WITNESS ? &heroes[0] : oso_pickup_owner,amount);
        if (fault==REPEATED_SET) assert(!oso_special_lum_allow(so,recipient,amount));
    }
    if (fault!=NO_KILL) fn_vKillEngineObjectNotAlways(&lum.obj);
    if (fault==EXTRA_BIT) state.cells[31]^=4;
    if (fault==EXTRA_WORD) state.cells[44]^=1;
    if (fault==COUNTER) --state.remaining;
    if (fault==ORDINAL) state.ordinal=0;
    if (fault==NEW_TICK) ++GAM_g_ulEngineTrameNumber;
    if (fault==LOST_WORLD) registered=0;
    if (fault==CHANGED_DSG) data[12]^=1;
    if (fault==BAD_FLAGS) lum.st.ucMiscFlags=1;
    if (fault==LOST_OWNER) oso_pickup_owner=&heroes[0];
}

static void setup(unsigned slot)
{
    static const unsigned offsets[]={0,4,8,12,21,20,16},types[]={5,7,9,5,0,2,5};
    static const uint32_t initial[]={1,0x40a00000,0x21515a0,1014,0xffffffff};
    seat=slot;
    fault=OK;
    distance=4;
    for (unsigned i=0;i<4;i++) {
        heroes[i].st=(Standard){i,0,0,0,0,6,7+i,36-i*7};
        heroes[i].obj=(tdstEngineObject){&heroes[i].st,1};
        heroes[i].hGlobalMatrix=&origin;
    }
    for (unsigned i=0;i<7;i++) fields[i]=(AI_tdstDsgVarInfo){offsets[i],types[i],0,4};
    memset(data,0,sizeof data);
    memcpy(data,initial,sizeof initial);
    lum.st=(Standard){105,9,34,5,3,6,0,0};
    lum.obj=(tdstEngineObject){&lum.st,1};
    lum.hFatherDyn=&root;
    lum.hGlobalMatrix=&distance;
    g_stEngineStructure.szLevelName="mOrB_00";
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.g_hMainActor=&heroes[0];
    GAM_g_ulEngineTrameNumber=123;
    guest=dead=alias=staged=calls=kills=sets=wake=oso_pickup_reads=0;
    connected=15;
    lease=0x100000005ULL;
    registered=1;
    rule=2;
    state=(OsoCageLumWorld){{0},0,255};
    state.cells[31]=0x80100000u;
    oso_running_pickup=&lum;
    oso_pickup_owner=&heroes[seat-1];
    oso_reaction_kind=1;
}

int main(void)
{
    for (unsigned i=1;i<=4;i++) {
        setup(i);
        assert(oso_special_react(&lum,i));
        assert(calls==1 && sets==1 && kills==1 && wake==(i>1));
        assert(!oso_special_watch && !oso_gate_candidate);
        assert(state.cells[31]==0x80300000u && !state.remaining && state.ordinal==255);
        for (unsigned j=0;j<4;j++)
            assert(heroes[j].st.ucHitPoints==(j+1==i ? 36-j*7 : 7+j));
        /* Returned visual with native ownership must retire without a second fill. */
        lum.st.ucMiscFlags=6;
        oso_pickup_reads=0;
        heroes[i-1].st.ucHitPoints=2;
        assert(!oso_special_react(&lum,i));
        assert(kills==2 && calls==1 && sets==1 && heroes[i-1].st.ucHitPoints==2);
    }
    setup(3);
    heroes[2].st.ucHitPoints=heroes[2].st.ucHitPointsMax;
    assert(oso_special_react(&lum,3) && sets==1);
    for (enum Fault f=MISS;f<=LOST_OWNER;f++) {
        setup(4);
        state.remaining=10;
        fault=f;
        if (f==VETO || f==NO_WITNESS) heroes[3].st.ucHitPoints=heroes[3].st.ucHitPointsMax;
        if (f==MISS) distance=6;
        assert(!oso_special_react(&lum,4) && !oso_special_watch && calls==1);
        if (f<=VETO) assert(!sets);
        if (f==MISS) assert(!wake && !kills);
    }
#define REJECT(change) do { setup(2); change; assert(!oso_special_react(&lum,2)); \
                            assert(!calls && !sets && !kills); } while (0)
    REJECT(guest=2); REJECT(dead=2); REJECT(connected=1); REJECT(alias=1);
    REJECT(lease=0); REJECT(staged=1); REJECT(registered=0); REJECT(heroes[1].st.ucHitPoints=0);
    REJECT(staged=2);
    REJECT(g_stEngineStructure.szLevelName="Morb_10"); REJECT(lum.st.otObjectPersonalType=104);
    REJECT(lum.st.otObjectFamilyType=8); REJECT(lum.st.otObjectModelType=33);
    REJECT(lum.st.eInitFlagWhenOutOfZone=0); REJECT(lum.st.eInitFlagWhenDeadOrTaken=5);
    REJECT(lum.st.ucMiscFlags|=GAM_C_Always); REJECT(data[0]=0); REJECT(data[4]=1);
    REJECT(data[12]^=1); REJECT(data[20]=5); REJECT(data[21]=1);
    for (unsigned i=0;i<7;i++) {
        REJECT(fields[i].ulOffsetInDsgMem++); REJECT(fields[i].eDsgVarTypeId++);
        REJECT(fields[i].eSaveType=128); REJECT(fields[i].eInitType=0);
    }
    setup(3);
    assert(!oso_special_display(&lum,state.cells));
    guest=3;
    assert(!oso_special_display(&lum,NULL) && !oso_special_display(&lum,state.cells));
    state.cells[31]|=0x00200000;
    assert(oso_special_display(&lum,state.cells));
    lum.st.ucMiscFlags=2;
    assert(oso_special_display(&lum,state.cells));
    data[12]^=1;
    assert(!oso_special_display(&lum,state.cells) && !kills && !calls && !sets);
    assert(oso_special_lum_max(&lum,&heroes[0].obj)==&heroes[0].obj);
    assert(oso_special_lum_allow(&lum,&heroes[0].obj,123));
    assert(!oso_cage_lum_weight("Morb_00",1014));
    puts("PASS Morb_00 #106: P1-P4, full HP, ownership, guest, native failure and alias cases");
    return 0;
}
