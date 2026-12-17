/* Standalone host/allocator fixture. Drive the real creation, reaction and
 * pre-invalidation hooks; no engine checkout, trace file or game needed. */
#include <stdio.h>
#include <stdlib.h>
#include "oso_cage_lums.h"

static unsigned checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } ++checks; } while (0)
enum {
    C_AlwaysObjectType=65536, GAM_C_Active=4, GAM_C_DesactivateAtAll=1, GAM_C_Always=16,
    eDsgVarType_Boolean=0, eDsgVarType__128To127=1, eDsgVarType_0To255=2,
    eDsgVarType_Integer=5, eDsgVarType_IntegerArray=21, E_EM_ModePlaying=1
};
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct {
    unsigned ulSize,ucNbDsgVar;
    AI_tdstDsgVarInfo *p_stDsgVarInfo;
} AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; unsigned char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstDsgMem *p_stDsgMem; } Mind;
typedef struct { Mind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned eInitFlagWhenDeadOrTaken,ucMiscFlags,ucHitPoints;
} Standard, *MS_tdxHandleToStandardGame;
typedef struct Actor {
    struct Actor *hFatherDyn;
    Standard st;
    tdstEngineObject obj;
    Brain brain;
    Mind mind;
    AI_tdstDsgMem mem;
    AI_tdstDsgVar model,*schema;
    AI_tdstDsgVarInfo fields[46];
    unsigned char data[760];
    int rule;
} HIE_tdstSuperObject;
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static HIE_tdstSuperObject cage,child,hero,root,*generator,*gp_stDynamicWorld=&root;
static HIE_tdstSuperObject *oso_running_pickup,*oso_pickup_owner;
static struct { unsigned long ulMaxNumberOfAlways; HIE_tdstSuperObject *d_stAlwaysSuperObject;
                HIE_tdstSuperObject **d_hAlwaysGenerator; } g_stAlways={1,&child,&generator};
static struct { int eEngineMode; const char *szLevelName; } g_stEngineStructure;
static unsigned long GAM_g_ulEngineTrameNumber;
static unsigned oso_pickup_reads,base,roster,dead,player,guest,alias,registered,calls;
static int oso_reaction_kind;
static uint64_t lease;
static OsoCredit oso_credit;
static const OsoCageLumProfile *profile;
static Standard *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static int oso_learn_rule(HIE_tdstSuperObject *so) { return so->rule; }
static int oso_fixed_world_id(long id,long limit,int always) { return id>=0 && id<limit && !always; }
static void oso_type_label(char *out,long id,int model)
{
    long cage_id=model ? profile->model : profile->family;
    long lum_id=model ? profile->child_model : 9;
    const char *name=id==cage_id ? (model ? "ARG_CageLums" : "Cage") :
                     id==lum_id ? (model ? "Alw_Lums_Model" : "Lums") : "Other";
    memcpy(out,name,strlen(name)+1);
}
static unsigned oso_seat(void) { return guest; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_dead_mask(void) { return dead; }
static void *oso_player_actor(unsigned i) { return i==player || i==alias ? &hero : NULL; }
static uint64_t oso_actor_generation(unsigned i) { return i==player ? lease : 0; }
static int oso_shell_staged(void *so) { (void)so; return 0; }
static int oso_ski_staged(void *so) { (void)so; return 0; }
static int mine,razor;
static int oso_razor_recovery_staged(void *so) { return so==&hero && razor; }
static int oso_mine_staged(void *so) { return so==&hero && mine; }
static HIE_tdstSuperObject *oso_credit_world(void);
static unsigned oso_yellow_total(void) { return base; }
static void oso_set_yellow_total(unsigned value) { base=value; }
static void oso_credit_sync_level(void) {}
static int oso_world_cell_value(unsigned index,unsigned *value);
static void fn_vMakeCharacterReact(HIE_tdstSuperObject *so);
#define OSO_CAGE_LUM_NATIVE
#include "oso_cage_lums.h"

static unsigned key,weight;
static HIE_tdstSuperObject world;
static HIE_tdstSuperObject *oso_credit_world(void) { return &world; }
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    memcpy(value,world.data+152+4*index,4);
    return registered;
}

static void integer(HIE_tdstSuperObject *so,unsigned offset,unsigned value)
{
    memcpy(so->data+offset,&value,4);
}
static void own(unsigned bit)
{
    unsigned at=bit-1;
    world.data[152+at/8]|=(unsigned char)(1u<<(at%8));
}
static void init(HIE_tdstSuperObject *so,Standard st,unsigned size,unsigned n)
{
    memset(so,0,sizeof *so);
    so->hFatherDyn=&root;
    so->st=st;
    so->obj.h_Brain=&so->brain;
    so->brain.p_stMind=&so->mind;
    so->mind.p_stDsgMem=&so->mem;
    so->schema=&so->model;
    so->model=(AI_tdstDsgVar){size,n,so->fields};
    so->mem=(AI_tdstDsgMem){&so->schema,so->data};
}

enum Fault {
    OK, MISS, NO_READ, NO_KILL, WRONG_RULE, WRONG_KEY, WRONG_PARENT, BAD_GRANT, BAD_TYPE,
    EXTRA_BIT, NO_TAIL, WRONG_ORDINAL, WRONG_REMAINING, CHANGED_LEASE, CHANGED_TICK,
    CHANGED_SERIAL, DOUBLE_RETIRE, BEFORE_RETIRE_REUSE, AFTER_RETIRE_REUSE, AFTER_KILL_EDIT,
    TEARDOWN, WRONG_SCOPE, LOST_REGISTRATION
};
static enum Fault fault;

/* Fake the script's external effects, including opaque post-kill storage. */
static void fn_vMakeCharacterReact(HIE_tdstSuperObject *so)
{
    unsigned i;
    ++calls;
    CHECK(so==&child);
    if (fault!=NO_READ) ++oso_pickup_reads;
    if (fault==MISS) return;
    child.rule=2;
    for (i=0;i<weight;i++) if (fault!=NO_TAIL || i<2) own(key+i);
    world.data[754]+=(unsigned char)weight;
    world.data[756]-=(unsigned char)weight;
    child.data[48]=weight==5 ? 5 : 0;
    switch (fault) {
    case NO_KILL: return;
    case WRONG_RULE: child.rule=1; break;
    case WRONG_KEY: integer(&child,8,key+5); break;
    case WRONG_PARENT: generator=&hero; break;
    case BAD_GRANT: child.data[48]=1; break;
    case BAD_TYPE: child.fields[7].eDsgVarTypeId=1; break;
    case EXTRA_BIT: own(1399); break;
    case WRONG_ORDINAL: ++world.data[754]; break;
    case WRONG_REMAINING: ++world.data[756]; break;
    case CHANGED_LEASE: ++lease; break;
    case CHANGED_TICK: ++GAM_g_ulEngineTrameNumber; break;
    case CHANGED_SERIAL: ++oso_cage_lum_slots[0].serial; break;
    case BEFORE_RETIRE_REUSE: oso_cage_lum_created(0); break;
    case WRONG_SCOPE: oso_pickup_owner=&root; break;
    case LOST_REGISTRATION: registered=0; break;
    default: break;
    }
    oso_cage_lum_retired(0);
    if (fault==DOUBLE_RETIRE) oso_cage_lum_retired(0);
    generator=NULL;
    memset(&child,0,sizeof child);
    if (fault==TEARDOWN) oso_cage_lum_teardown();
    if (fault==AFTER_RETIRE_REUSE) oso_cage_lum_created(0);
    if (fault==AFTER_KILL_EDIT) own(888);
}

static void visit(const char *level,unsigned first,unsigned seat)
{
    oso_cage_lum_teardown();
    oso_cage_lum_reset();
    oso_credit=(OsoCredit){0,0,-1,{0}};
    base=guest=dead=alias=mine=razor=0;
    player=seat; lease=42; registered=1; roster=15;
    GAM_g_ulEngineTrameNumber=100;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName=level;
    profile=oso_cage_lum_source(level,first);
    CHECK(profile);
    init(&hero,(Standard){0,1,1,0,GAM_C_Active,10},0,0);
    init(&world,(Standard){2,2,2,0,GAM_C_Active,0},760,46);
    world.fields[42]=(AI_tdstDsgVarInfo){144,21,128};
    world.fields[43]=(AI_tdstDsgVarInfo){756,1,0};
    world.fields[45]=(AI_tdstDsgVarInfo){754,2,128};
    world.data[754]=254;
    world.data[756]=50;
    own(profile->rescue);
    init(&cage,(Standard){profile->id-1,profile->family,profile->model,profile->reset,GAM_C_Active,0},33,9);
    cage.fields[0]=(AI_tdstDsgVarInfo){0,5,0};
    cage.fields[4]=(AI_tdstDsgVarInfo){12,5,0};
    cage.fields[5]=(AI_tdstDsgVarInfo){16,5,0};
    cage.fields[8]=(AI_tdstDsgVarInfo){28,5,0};
    integer(&cage,0,profile->rescue);
    integer(&cage,16,profile->first);
}
static void prepare(unsigned start)
{
    key=start;
    weight=oso_cage_lum_weight(profile->level,key);
    generator=&cage;
    cage.rule=3;
    integer(&cage,12,profile->count==10 && key!=profile->first ? 5 : profile->count);
    integer(&cage,28,key);
    init(&child,(Standard){65536,9,profile->child_model,0,GAM_C_Always|GAM_C_Active,0},51,11);
    child.fields[0]=(AI_tdstDsgVarInfo){50,2,0};
    child.fields[3]=(AI_tdstDsgVarInfo){8,5,0};
    child.fields[4]=(AI_tdstDsgVarInfo){49,0,0};
    child.fields[7]=(AI_tdstDsgVarInfo){48,2,0};
}
static void spawn(void)
{
    oso_cage_lum_created(0);
    integer(&child,8,key);
    child.data[50]=1;
    child.data[49]=weight==5;
    cage.rule=4;
    integer(&cage,28,key+weight);
    child.rule=1;
    oso_running_pickup=&child;
    oso_pickup_owner=&hero;
    oso_reaction_kind=1;
    oso_pickup_reads=0;
}
static void react(enum Fault f)
{
    calls=0;
    fault=f;
    oso_cage_lum_react(&child,(int)player);
    CHECK(calls==1 && !oso_cage_lum_watch);
}
static void reject(void)
{
    CHECK(!oso_credit.lums && !oso_credit.cages && oso_credit.yellow==-1);
    CHECK(!base && !oso_cage_lum_count());
}

int main(void)
{
    unsigned i,j,contacts=0,keys=0;
    const OsoCageLumAward valid[]={{671,5},{676,5}}, repeated[]={{671,5},{671,5}},
        reverse[]={{676,5},{671,5}}, invalid[]={{671,1}}, interior[]={{672,5}};
    CHECK(!oso_cage_lum_weight("Learn_30",842) && !oso_cage_lum_weight("Learn_30",7));
    CHECK(oso_cage_lum_weight("LEARN_30",1)==5 && !oso_cage_lum_weight("Learn_30X",1));
    CHECK(!oso_cage_lum_weight(NULL,1) && !oso_cage_lum_weight("Morb_10",UINT32_MAX));
    CHECK(oso_cage_lum_restore("Morb_10",valid,2));
    CHECK(!oso_cage_lum_restore("Morb_10",repeated,2));
    CHECK(!oso_cage_lum_restore("Morb_10",reverse,2));
    CHECK(!oso_cage_lum_restore("Morb_10",invalid,1));
    CHECK(!oso_cage_lum_restore("Morb_10",interior,1));
    CHECK(!oso_cage_lum_restore("Morb_00",valid,1));
    CHECK(!oso_cage_lum_restore("Morb_10",NULL,1));
    CHECK(!oso_cage_lum_restore("Morb_10",valid,129));
    CHECK(oso_cage_lum_count()==2 && oso_cage_lum_awards()[1].key==676);
    CHECK(oso_cage_lum_restore("Learn_10",NULL,0) && !oso_cage_lum_count());

    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++) {
        const OsoCageLumProfile *p=oso_cage_lum_profiles+i;
        unsigned step=p->count>=5 ? 5 : 1;
        visit(p->level,p->first,1+i%4);
        /* Recycle the very same local slot for different keys, reverse
         * contact order, and include a miss before each actual take. */
        for (j=p->count;j;j-=step) {
            uint64_t previous=oso_cage_lum_serial;
            prepare(p->first+j-step); spawn();
            CHECK(oso_cage_lum_slots[0].serial>previous);
            react(MISS);
            CHECK(oso_credit.lums==(p->count-j)/step);
            oso_pickup_reads=0;
            react(OK);
            CHECK(oso_credit.lums==(p->count-j)/step+1 && !oso_credit.cages);
            CHECK(oso_credit.yellow==(int)(p->count-j+step) && base==50);
            CHECK(oso_cage_lum_count()==oso_credit.lums && oso_cage_lum_awards()[0].key==key);
            CHECK(oso_cage_lum_validate(p->level,oso_cage_lum_awards(),oso_cage_lum_count()));
            CHECK(!memcmp(oso_credit.taken,(unsigned char[8192]){0},sizeof oso_credit.taken));
            contacts++; keys+=step;
        }
    }
    CHECK(contacts==128 && keys==236);
    /* P2 alone takes the outstanding five, then leaves at the boundary.
     * The next visit inherits the receipt, not the departed input lease. */
    {
        OsoCageLumAward saved;
        visit("Learn_30",1,2);
        roster=2;
        prepare(1); cage.rule=1; spawn(); react(OK);
        roster=0; lease=0;
        CHECK(oso_cage_lum_count()==1 && oso_credit.yellow==5 && world.data[756]==45);
        saved=oso_cage_lum_awards()[0];
        CHECK(saved.key==1 && saved.weight==5);
        visit("Learn_30",12,2);
        roster=2; lease=43;
        own(842);
        for (i=1;i<=5;i++) own(i);
        CHECK(oso_cage_lum_restore("Learn_30",&saved,1));
        oso_credit.lums=1; oso_credit.yellow=5; base=50;
        world.data[756]=45;
        prepare(12); cage.rule=1; spawn(); react(OK);
        CHECK(oso_cage_lum_count()==2 && oso_credit.lums==2 && oso_credit.yellow==6);
        CHECK(oso_cage_lum_awards()[1].key==12 && world.data[756]==44);
        prepare(12); spawn(); react(OK);
        CHECK(oso_cage_lum_count()==2 && oso_credit.lums==2 && oso_credit.yellow==6);
        visit("Learn_30",1,2);
        roster=2;
        prepare(1); spawn(); react(CHANGED_LEASE); reject();
    }
    /* I1 can regenerate an outstanding drop on a revisit. It cannot grant
     * the rescue and must see registered ownership at allocation time. */
    visit("Bast_20",13,2); prepare(13); cage.rule=1; spawn(); react(OK);
    CHECK(oso_credit.lums==1 && oso_credit.yellow==5 && !oso_credit.cages);
    visit("Bast_20",13,2); prepare(13); cage.rule=1; registered=0; spawn();
    CHECK(!oso_cage_lum_slots[0].serial);
    visit("Bast_20",13,2); prepare(13); cage.rule=1;
    memset(world.data+152,0,180); spawn();
    CHECK(!oso_cage_lum_slots[0].serial);
    prepare(13); spawn(); /* I3 can precede the newly earned rescue. */
    CHECK(oso_cage_lum_slots[0].serial);
    own(profile->rescue); react(OK);
    CHECK(oso_credit.yellow==5 && !oso_credit.cages);
    for (i=NO_READ;i<=LOST_REGISTRATION;i++) {
        visit("Morb_10",671,4); prepare(671); spawn(); react((enum Fault)i); reject();
    }
    for (i=0;i<34;i++) {
        visit("Learn_30",1,2); prepare(1);
        switch (i) {
        case 0: cage.st.otObjectPersonalType=23; break;
        case 1: cage.st.eInitFlagWhenDeadOrTaken=3; break;
        case 2: cage.st.ucMiscFlags|=GAM_C_Always; break;
        case 3: integer(&cage,12,10); break;
        case 4: integer(&cage,16,2); break;
        case 5: integer(&cage,28,2); break;
        case 6: integer(&cage,0,843); break;
        case 7: cage.rule=2; break;
        case 8: cage.fields[8].eSaveType=128; break;
        }
        spawn();
        switch (i) {
        case 9: child.data[50]=0; break;
        case 10: child.data[49]=0; break;
        case 11: child.data[48]=5; break;
        case 12: child.fields[3].eDsgVarTypeId=6; break;
        case 13: world.fields[45].eSaveType=0; break;
        case 14: world.fields[43].eDsgVarTypeId=2; break;
        case 15: own(4); world.data[756]--; break;
        case 16: world.data[756]--; break;
        case 17: guest=1; break;
        case 18: lease=0; break;
        case 19: alias=4; break;
        case 20: dead=2; break;
        case 21: roster=1; break;
        case 22: oso_pickup_reads=1; break;
        case 23: memset(world.data+152,0,180); break;
        case 24: oso_cage_lum_teardown(); break;
        case 25: child.fields[3].eSaveType=256; break;
        case 26: child.fields[4].ulOffsetInDsgMem=48; break;
        case 27: child.model.ulSize=50; break;
        case 28: g_stEngineStructure.szLevelName="Learn_31"; break;
        case 29: world.st.otObjectPersonalType=3; break;
        case 30: world.fields[42].eSaveType=0; break;
        case 31: child.st.otObjectPersonalType++; break;
        case 32: mine=1; break;
        case 33: razor=1; break;
        }
        react(OK); reject();
    }
    visit("Learn_30",1,1);
    own(6); own(7); world.data[756]=48;
    CHECK(oso_credit_add(&oso_credit,34,1));
    oso_credit.yellow=1; base=49; /* one inherited bit and one fixed take */
    prepare(1); spawn(); react(OK);
    CHECK(oso_credit.lums==2 && oso_credit.yellow==6 && base==49);
    CHECK(world.data[754]==3 && world.data[756]==43 && oso_cage_lum_count()==1);
    prepare(1); spawn(); react(OK);
    CHECK(oso_credit.lums==2 && oso_credit.yellow==6 && oso_cage_lum_count()==1);
    visit("Learn_30",1,1);
    oso_credit.yellow=1; base=50;
    prepare(1); spawn(); react(OK);
    CHECK(!oso_credit.lums && !oso_cage_lum_count() && oso_credit.yellow==1);
    visit("Learn_30",1,1);
    CHECK(oso_cage_lum_restore("Learn_30",(OsoCageLumAward[]){{1,5}},1));
    prepare(1); spawn(); react(OK);
    CHECK(!oso_credit.lums && oso_cage_lum_count()==1);
    visit("Learn_30",1,1);
    oso_cage_lum_serial=UINT64_MAX;
    prepare(1); spawn(); react(OK); reject();
    printf("%u cage Lum checks passed; %u generated pickups, %u keys.\n",checks,contacts,keys);
    return 0;
}
