/* Built twice by bast_gunner_profiles.py. Real targeting, allocation, impact,
 * damage/kill, guest proxy and HP paths; synthetic hierarchy and AI callbacks. */
#include "authority.inc"
_Static_assert(sizeof(void *)==4,"run in an x86 tools shell");
_Static_assert(GAM_C_Always==16 && GAM_C_DesactivateAtAll==1,"PC WORLD flags");
#define GAM_C_CustBitAIUser1 (1UL<<27)
#define GAM_C_CustBitAIUser2 (1UL<<28)
static Obj root,*expected,*chosen,*distance_target;
static double x[]={100,6,6,6,0};
static int seat,fresh,retry;
typedef Obj tdstEngineObject;
typedef struct { int id,flags,hp,maximum,interaction; const char *family,*model; } OsoEntity;
static Obj inactive,*gp_stInactiveDynamicWorld=&inactive;
enum { GAM_C_Activable=2, OI_Always=0, OI_NeverBackWhenTaken=1, OI_WhenMapJustLoaded=3 };
#define oso_world_actor(so,other) ((so)!=(other))
#define fn_vKillEngineObjectNotAlways(o) (retired=(o))

#ifndef BEFORE
typedef struct { union { Obj *p_stEngObjValue; long lValue; } uParam; unsigned short skip; unsigned char depth,eType; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; void *p_stSchedule; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; AI_tdstComport *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned eDsgVarTypeId,ulOffsetInDsgMem; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstScriptAI *p_stScriptAIIntell; } Model;
typedef struct { AI_tdstIntelligence *p_stIntelligence; Model *p_stAIModel; } AI_tdstMind;
static AI_tdstNodeInterpret nodes[32][150];
static Rule rule;
static AI_tdstComport actions[16];
static AI_tdstScriptAI script={actions,16};
static Model model={&script};
static AI_tdstIntelligence ai={&model.p_stScriptAIIntell};
static AI_tdstMind mind={&ai,&model};
static AI_tdstIntelligence *g_p_stIntelligence=&ai;
static unsigned g_ucNRule=1,ucIsInSchedule,g_ucIsInMacro;
static AI_tdstMind *oso_bast_mind(void *o) { return o ? &mind : NULL; }
static AI_tdstDsgVarInfo *oso_bast_fields(AI_tdstMind *m,unsigned size,unsigned n) {
    static AI_tdstDsgVarInfo v[]={{0},{9,4},{9,8}};
    assert(m==&mind && ((size==130 && n==18) || (size==231 && n==48)));
    return v;
}
#include "oso_driver_binding.h"
static unsigned long oso_socket_generation[4],oso_owners[]={1,2,3,4};
#define oso_owner_id(i) oso_owners[i]
#define oso_connected connected
#define oso_actor_file(name,mode) fopen(name,mode)
#define oso_shell_active() 0
#define oso_shell_connection(a,b,c) ((void)0)
#include "driver.inc"
#include "oso_razor_charge.h"
#define OSO_BAST_BARREL_POOL
#include "oso_bast_barrel.h"
#undef OSO_BAST_BARREL_POOL
#define oso_fresh_clones() fresh
static int wiped,alternate,rotate_socket;
static Obj *superimposed,*staged[4];
#undef HIE_fn_SO_bIsSuperimposed
#undef oso_shell_staged
#undef oso_mine_staged
#undef oso_ski_staged
#undef oso_razor_recovery_staged
#define HIE_fn_SO_bIsSuperimposed(o) ((o)==superimposed)
#define oso_shell_staged(o) ((o)==staged[0])
#define oso_mine_staged(o) ((o)==staged[1])
#define oso_ski_staged(o) ((o)==staged[2])
#define oso_razor_recovery_staged(o) ((o)==staged[3])
#define oso_life_wiped() wiped
#define oso_reconnecting() retry
#include "oso_bast_gunner.h"
#endif
#include "dormant.inc"

static void interpret(void *actor)
{
    ++reactions;
    chosen=oso_ai_target(actor);
    if (actor==&enemy) {
        distance_target=oso_aim_at(actor,heroes);
        assert(chosen==expected && distance_target==expected);
        assert(oso_ai_target(shots)==heroes);
    }
#ifndef BEFORE
    AI_tdstNodeInterpret *tree=rule.p_stNodeInterpret=nodes[phase+(actor==&enemy ? 0 : 16)];
    script.ulNbComport=actor==&enemy ? 16 : 6;
    ai.p_stCurrentComport=actions+phase-1;
    *ai.p_stCurrentComport=(AI_tdstComport){&rule,NULL,1};
    if (actor==shots+1 || actor==shots) {
        int bias=phase==2 ? 3 : 0;
        int sites[]={11,18,23,29};
        for (int i=0;i<4;i++) {
            Obj *to=oso_gunner_read(actor,tree+bias+sites[i],heroes);
            assert(to==expected);
            if (i) assert(oso_impact_write(actor,to,to,i==1 ? 0 : 10,10));
        }
        assert(oso_gunner_read(actor,tree+12,heroes)==heroes);
        return;
    }
    if (phase==3) {
        assert(oso_gunner_read(actor,tree+8,heroes)==expected);
        g_ucNRule=2;
        assert(oso_gunner_read(actor,tree+8,heroes)==heroes);
        g_ucNRule=1;
        assert(oso_gunner_state(actor,tree+37,heroes)==expected);
        assert(oso_gunner_state(actor,tree+38,heroes)==heroes);
    } else if (phase==4 || phase==10) {
        assert(oso_gunner_read(actor,tree+(phase==4 ? 4 : 10),heroes)==expected);
    } else if (phase==9) {
        assert(oso_gunner_read(actor,tree+15,heroes)==expected);
        assert(oso_gunner_read(actor,tree+28,heroes)==expected);
        assert(oso_gunner_read(actor,tree+91,heroes)==heroes);
        assert(oso_gunner_read(actor,tree+138,heroes)==heroes);
        assert(oso_gunner_read(actor,tree+15,&root)==&root);
        Obj sun={11,6,11,0,0,GAM_C_Always};
        sun.h_StandardGame=&sun;
        int index=alternate ? 0 : 1, operand=alternate ? 98 : 58;
        tree[operand].uParam.p_stEngObjValue=&sun;
        creators[index]=&enemy;
        oso_record_generator(index,shots+index,&enemy);
        if (rotate_socket) oso_socket_generation[rotate_socket-1]+=10;
        oso_gunner_spawn(actor,&sun,shots+index,tree+operand+2);
        tree[operand].uParam.p_stEngObjValue=NULL;
    }
#endif
}

static void setup(int id)
{
    oso_combat_reset();
    memset(oso_scales,0,sizeof oso_scales);
    gp_stDynamicWorld=&root;
    root.hFirstElementDyn=&enemy;
    strcpy(g_stEngineStructure.szLevelName,"Bast_20");
    remote_map="Bast_20";
    family_name="pirate_sbire"; model_name="OLD_SBIRE_shoot";
    connected=participants=15;
    dead=15^(1u<<(seat-1));
    client=scene=paused=fresh=oso_new_deaths=0;
    terminal=retired=NULL;
    phase=15;
    enemy=(Obj){id-1,18,25,3,0xc020|0x800001|GAM_C_CustBitOutOfVisibility,GAM_C_Active,3};
    enemy.h_SuperObject=enemy.h_StandardGame=&enemy;
    enemy.eInitFlagWhenDeadOrTaken=OI_WhenMapJustLoaded;
    enemy.h_3dData=enemy.h_SectInfo=1;
    enemy.hGlobalMatrix=x+4;
    for (int i=0;i<4;i++) {
        heroes[i]=(Obj){0,0,0,12,0,GAM_C_Active,12};
        heroes[i].hGlobalMatrix=x+i;
        oso_native.slot[i].lease=100+i;
    }
    shots[0]=(Obj){C_AlwaysObjectType,5,5,1,GAM_C_CustBitProjectile,GAM_C_Active};
    shots[1]=(Obj){C_AlwaysObjectType+1,6,11,1,GAM_C_CustBitProjectile,GAM_C_Always|GAM_C_Active};
    shots[1].h_SuperObject=shots+1;
    ++current_tick;
    ++GAM_g_ulEngineTrameNumber;
#ifndef BEFORE
    oso_native.local=oso_native.seen=oso_native.session=oso_native.revision=oso_native.tick=1;
    FILE *f=fopen("drivers.txt","wb");
    assert(f); fputs("15 1 2 3 4 1 2 3 4\n",f); fclose(f);
    oso_driver_connections("Bast_20");
    assert(oso_socket_generation[seat-1]==(unsigned long)seat);
#endif
}

static void exercise(int id)
{
    int collider;
    setup(id);
    unsigned bit=1u<<(seat-1);
    expected=heroes;
#ifndef BEFORE
    expected=heroes+seat-1;
#endif
    oso_combat_react(&enemy);
    assert(!oso_enemy.actor && chosen==expected);
    assert(enemy.ulCustomBits==(0xc020|0x800001|GAM_C_CustBitOutOfVisibility));
    int near=*chosen->hGlobalMatrix<(id==81 ? 10 : 7.5); /* I15 r1 horizontal slice */
    x[seat-1]=1.5;
    oso_combat_react(&enemy);
    int close=*distance_target->hGlobalMatrix<1.75; /* I15 r2 F3(d2), independent of action */
    x[seat-1]=6;
    OsoEntity tomb={id,43,0,3,0,family_name,model_name};
    creators[0]=heroes+seat-1;
    oso_record_generator(0,shots,creators[0]);
    assert(oso_impact_write(shots,&enemy,&collider,0,10));
    oso_impact_field(&enemy,&collider,10,0,1);
    connected&=~bit;
    oso_expire_generators();
    connected|=bit; /* reserved reconnect: same pointer + lease */
    int stale=oso_impact_consume(&enemy,&collider,10);
#ifdef BEFORE
    client=seat;
    assert(!near && !close && stale && !oso_replicated_enemy(&enemy));
    assert(!oso_apply_scaled_hp(&enemy,0,3) && enemy.ucHitPoints==3);
    printf("BASE #%d P%d: I15 misses guest; stale hit accepted; active zero and dormant retirement rejected\n",id,seat);
#else
    assert(near && close && !stale && oso_replicated_enemy(&enemy));
    oso_scale_enemies();
    assert(enemy.ucHitPointsMax==3);
    assert(!oso_impact_write(shots,&enemy,&collider,0,10));
    assert(!oso_impact_write(heroes,&enemy,&collider,0,10));
    for (phase=2;phase<=10;phase++)
        if (phase<=4 || phase>=9) oso_combat_react(&enemy);
    for (phase=2;phase<=3;phase++) oso_combat_react(shots+1);
    assert(!oso_gunner_current);
    oso_socket_generation[seat-1]+=10;
    oso_combat_react(shots+1);
    assert(retired==shots+1);
    retired=NULL;
    oso_record_generator(1,shots+1,&enemy);
    assert(!oso_gunner_flight(shots+1) && !retired);
    phase=15;
    connected=bit;
    oso_combat_react(&enemy);
    connected=15;
    expected=heroes;
    dead&=~1u; oso_combat_react(&enemy); dead|=1;
    oso_socket_generation[seat-1]=0; oso_combat_react(&enemy);
    oso_socket_generation[seat-1]=seat;
    fresh=bit; oso_combat_react(&enemy); fresh=0;
    participants&=~bit; oso_combat_react(&enemy); participants=15;
    oso_new_deaths=bit; oso_combat_react(&enemy); oso_new_deaths=0;
    scene=1; oso_combat_react(&enemy); scene=0;
    terminal=heroes+seat-1; oso_combat_react(&enemy); terminal=NULL;
    phase=8; oso_combat_react(&enemy);
    ++enemy.otObjectPersonalType; assert(!oso_replicated_enemy(&enemy)); --enemy.otObjectPersonalType;
    ++enemy.otObjectModelType; assert(!oso_replicated_enemy(&enemy)); --enemy.otObjectModelType;
    strcpy(g_stEngineStructure.szLevelName,"Bast_22"); assert(!oso_replicated_enemy(&enemy));
    strcpy(g_stEngineStructure.szLevelName,"Bast_20");
    phase=3;
    uint64_t kills=oso_combat_kills(seat);
    for (int hit=0;hit<3;hit++) {
        ++GAM_g_ulEngineTrameNumber;
        int token=clark_shot(&enemy,seat,10,0,1,1);
        assert(token>=OSO_DAMAGE_BASE);
        --enemy.ucHitPoints;
        oso_combat_end(&enemy,token);
        oso_combat_end(&enemy,token);
        assert(oso_combat_kills(seat)==kills+(hit==2));
    }
    client=seat;
    enemy.ucHitPoints=15; enemy.ucHitPointsMax=0;
    assert(oso_enemy_frame(current_tick));
    assert(!oso_apply_scaled_hp(&enemy,5,5) && oso_apply_scaled_hp(&enemy,2,3));
    assert(oso_combat_begin(&enemy,&enemy,1,1)<0);
    OsoEntity row={id,46,2,3,id==81 ? 3 : 0,family_name,model_name};
    assert(oso_gunner_packet(&row,1)<0 && oso_gunner_packet(&row,0)==1);
    row.interaction=7; assert(oso_gunner_packet(&row,0)<0);
    row.interaction=id==81 ? 1 : 0;
    row.flags|=GAM_C_Always; assert(oso_gunner_packet(&row,0)<0);
    row.flags=14; assert(oso_gunner_packet(&row,0)==1);
    oso_gunner_signal(&enemy,&row);
    assert(!(enemy.ulCustomBits&GAM_C_CustBitAIUser1));
    if (id==81) row.interaction=3;
    oso_gunner_signal(&enemy,&row);
    assert(!!(enemy.ulCustomBits&GAM_C_CustBitAIUser1)==(id==81));
    oso_enemy_positioned(&enemy,current_tick);
    assert(oso_enemy_driven(&enemy));
    ++epoch;
    assert(!oso_enemy_frame(current_tick) && !oso_enemy_driven(&enemy));
    assert(oso_enemy_frame(++current_tick) && oso_apply_scaled_hp(&enemy,0,3));
    oso_enemy_positioned(&enemy,current_tick);
    assert(oso_enemy_driven(&enemy) && !oso_apply_scaled_hp(&enemy,2,3));
    assert(!oso_combat_script(&enemy,&enemy,0,0));
    assert(!(enemy.ulCustomBits&GAM_C_CustBitAIUser2));
    row.flags=43; row.interaction=0;
    assert((oso_gunner_packet(&row,0)>0)==(id==27));
    assert(!!oso_dormant_enemy_pool(id,family_name,model_name,3,2,3)==(id==27));
    row.hp=0;
    assert(oso_gunner_packet(&row,0)>0);
    assert(!oso_dormant_enemy_pool(id,family_name,model_name,2,0,3));
    assert(!oso_dormant_enemy_pool(id,family_name,model_name,3,0,5));
    assert(oso_dormant_enemy_pool(id,family_name,model_name,3,0,3));
    oso_gunner_signal(&enemy,&row);
    assert(!!(enemy.ulCustomBits&GAM_C_CustBitAIUser2)==(id==81));
#endif
    /* A fresh guest may see only a retirement, before local I1 has run. */
    root.hFirstElementDyn=NULL;
    inactive.hFirstElementDyn=&enemy;
    enemy.hFatherDyn=&inactive;
    enemy.ucMiscFlags=GAM_C_Activable;
    enemy.ucHitPoints=15; enemy.ucHitPointsMax=0; enemy.ulCustomBits=0xc020;
    assert(!retired);
#ifdef BEFORE
    assert(!oso_sync_dormant_enemy(&tomb,NULL) && !retired);
#else
    retry=1;
    assert(!oso_sync_dormant_enemy(&tomb,NULL) && !retired);
    retry=0;
    assert(oso_sync_dormant_enemy(&tomb,NULL) && retired==&enemy);
    assert(!!(enemy.ulCustomBits&GAM_C_CustBitAIUser2)==(id==81));
    printf("FIX #%d P%d: scoped wake/aim/contact, reconnect, single defeat, proxy and relay PASS\n",id,seat);
#endif
}

#ifndef BEFORE
/* Exercise the actual applied driver snapshot, including reserved owners
 * whose native slots may exist even while the seat is disconnected. */
static void roster(unsigned active,unsigned alive)
{
    FILE *f=fopen("drivers.txt","wb");
    assert(f && !(alive&~active));
    connected=active;
    dead=active&~alive;
    fprintf(f,"%u 1 2 3 4",active);
    for (unsigned i=0;i<4;i++) fprintf(f," %u",active&(1u<<i) ? i+1 : 0);
    fclose(f);
    oso_driver_connections("Bast_20");
    for (unsigned i=0;i<4;i++)
        assert(oso_socket_generation[i]==(active&(1u<<i) ? i+1 : 0));
    ++oso_native.tick;
    ++GAM_g_ulEngineTrameNumber;
}

static void react(Obj *actor,int behavior,int recipient)
{
    unsigned long before=reactions;
    expected=heroes+recipient-1;
    phase=behavior;
    oso_combat_react(actor);
    assert(reactions==before+1 && !oso_enemy.actor && !oso_gunner_current);
#ifndef P235_REPRO
    assert(!oso_gunner_selected);
#endif
}

static void groups(int id)
{
    static const unsigned masks[]={6,10,12,14};
    seat=2;
    setup(id);
    x[1]=5; x[2]=-1; x[3]=0.5;
    for (int absent=0;absent<=1;absent++) for (int m=0;m<4;m++) {
        unsigned live=masks[m];
        roster(absent ? live : 15,live);
        int nearest=live&8 ? 4 : 3;
#ifdef P235_REPRO
        int target=1;
#else
        int target=nearest;
#endif
        react(&enemy,15,target);
        double dx=*distance_target->hGlobalMatrix;
        assert((dx*dx<1.75*1.75)==(target!=1));
        react(&enemy,3,target);
        react(&enemy,10,target);
        react(&enemy,9,target);
        int bound=oso_gunner_shots[1].serial==oso_shots[1].serial;
        assert(bound==(target!=1));
        if (bound) assert(oso_gunner_shots[1].pilot.seat==nearest);
        react(shots+1,2,target);
        printf("#%d P1 %s live=%u: P%d (nearest P%d), shot %s\n",id,
            absent ? "absent" : "dead",live,target,nearest,bound ? "bound" : "unbound");
    }
}

#ifndef P235_REPRO
static void eligibility(int id)
{
    seat=2;
    setup(id);
    roster(15,14);
    x[1]=3; x[2]=-3; x[3]=0.5;
    react(&enemy,15,4);
    /* Reject the closest P4 independently. P2 wins the equal P2/P3
     * distances by the existing strict comparison, not enumeration here. */
#define SKIP_NEAREST(field,bad,good) do { \
    (field)=(bad); react(&enemy,15,2); (field)=(good); \
} while (0)
    SKIP_NEAREST(fresh,8,0);
    SKIP_NEAREST(participants,7,15);
    SKIP_NEAREST(dead,9,1);
    SKIP_NEAREST(oso_new_deaths,8,0);
    SKIP_NEAREST(terminal,heroes+3,NULL);
    SKIP_NEAREST(heroes[3].ucHitPoints,0,12);
    SKIP_NEAREST(heroes[3].ucMiscFlags,GAM_C_Active|GAM_C_DesactivateAtAll,GAM_C_Active);
    SKIP_NEAREST(heroes[3].hGlobalMatrix,NULL,x+3);
    SKIP_NEAREST(x[3],1.e8,0.5);
    SKIP_NEAREST(superimposed,heroes+3,NULL);
    for (int i=0;i<4;i++) SKIP_NEAREST(staged[i],heroes+3,NULL);
    SKIP_NEAREST(oso_native.slot[3].lease,0,103);
    SKIP_NEAREST(oso_owners[3],0,4);
    SKIP_NEAREST(oso_socket_generation[3],0,4);
    SKIP_NEAREST(oso_socket_generation[3],3,4);
#undef SKIP_NEAREST
    /* Sparse tie: preserve the indices when seat two is absent. */
    roster(12,12);
    x[3]=3;
    react(&enemy,4,3);
    roster(15,15);
    x[3]=0.5;
    react(&enemy,15,1);
    react(&enemy,9,1);
    assert(oso_gunner_shots[1].serial!=oso_shots[1].serial);
    /* A pending/terminal P1 with positive HP is not a living P1. */
    oso_new_deaths=1; react(&enemy,15,4); oso_new_deaths=0;
    terminal=heroes; react(&enemy,15,4); terminal=NULL;
    roster(15,14);
    react(shots+1,2,1); /* Never acquire a guest for P1's native shot. */
    /* A stale drivers.txt for a different roster certifies nobody. */
    connected=14;
    oso_driver_connections("Bast_20");
    react(&enemy,15,1);
    roster(15,14);
    fresh=14; react(&enemy,15,1); fresh=0;
    paused=1; react(&enemy,15,1); paused=0;
    scene=1; react(&enemy,15,1); scene=0;
    retry=1; react(&enemy,15,1); retry=0;
    wiped=1; react(&enemy,15,1); wiped=0;
    encounter=OSO_SCRIPTED_PART; react(&enemy,15,1); encounter=OSO_FREE_PLAY;
    client=2; react(&enemy,15,1); client=0;
    react(&enemy,8,1);
    /* Another pirate still uses the normal selector, with a live P1. */
    roster(15,15);
    enemy.otObjectPersonalType=58; enemy.otObjectModelType=38;
    model_name="FRH_sbire_gnak";
    react(&enemy,15,4);
}

static void expired(Obj *shot)
{
    unsigned long before=reactions;
    phase=2; retired=NULL;
    oso_combat_react(shot);
    assert(retired==shot && reactions==before && !oso_gunner_current);
}

static void flights(int id)
{
    seat=2;
    setup(id);
    roster(6,6);
    x[1]=3; x[2]=1; x[3]=0.5;
    react(&enemy,9,3);
    /* A closer arrival changes only the next reaction. Use both F66
     * sites and keep the first shot alive in a different pool slot. */
    roster(14,14);
    alternate=1;
    shots[0]=shots[1];
    shots[0].otObjectPersonalType=C_AlwaysObjectType;
    shots[0].h_SuperObject=shots;
    react(&enemy,9,4);
    alternate=0;
    x[1]=0.25;
    react(&enemy,3,2);
    react(shots+1,2,3);
    react(shots,3,4);
    roster(13,13); /* P2 leaves, P1 returns. */
    react(&enemy,4,1);
    react(shots+1,3,3);
    react(shots,2,4);
    roster(11,10); /* P3 leaves; no P3 -> P2/P4 handoff. */
    expired(shots+1);
    react(shots,2,4);
    react(&enemy,10,2);
    /* A reused slot is not a stale flight to be killed. */
    oso_record_generator(0,shots,&enemy);
    assert(!oso_gunner_flight(shots));
    roster(15,14);
    x[1]=3;
    /* Same actor address and lease, but socket changes during F66. */
    rotate_socket=4; react(&enemy,9,4); rotate_socket=0;
    assert(oso_gunner_shots[1].pilot.generation==4);
    expired(shots+1);
    roster(15,14);
#define LOSE_TARGET(field,bad,good) do { \
    react(&enemy,9,4); (field)=(bad); expired(shots+1); (field)=(good); \
} while (0)
    LOSE_TARGET(oso_native.slot[3].lease,203,103);
    LOSE_TARGET(oso_socket_generation[3],15,4);
    oso_socket_generation[3]=15;
    LOSE_TARGET(oso_owners[3],9,4);
    oso_socket_generation[3]=4;
    LOSE_TARGET(oso_native.session,2,1);
    LOSE_TARGET(oso_native.revision,2,1);
    LOSE_TARGET(fresh,8,0);
    LOSE_TARGET(dead,9,1);
    LOSE_TARGET(terminal,heroes+3,NULL);
    LOSE_TARGET(staged[1],heroes+3,NULL);
    LOSE_TARGET(participants,7,15);
#undef LOSE_TARGET
    printf("#%d PASS eligibility, ties, P1 priority, overlapping shots, roster and identity changes\n",id);
}
#endif
#endif

int main(void)
{
#ifndef BEFORE
    FILE *f=fopen("nodes.bin","rb");
    assert(f && sizeof(nodes[0][0])==8 && fread(nodes,sizeof nodes,1,f)==1);
    fclose(f);
#endif
#ifndef P235_REPRO
    for (seat=2;seat<=4;seat++) { exercise(27); exercise(81); }
#endif
#ifndef BEFORE
    groups(27); groups(81);
#ifndef P235_REPRO
    eligibility(27); eligibility(81);
    flights(27); flights(81);
#endif
#endif
    return 0;
}
