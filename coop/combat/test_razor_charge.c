/* Isolated C99 fixture. Real pool serials and seat storage; modeled P72,
 * director readers, AI cursors, and native CollSet operations. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../actors/oso_seats.h"

#define RAYMAN2_REGRESS 1
#define C_AlwaysObjectType 65536
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1, eDsgVarType_Integer=5 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType,ucMiscFlags;
    unsigned long ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { int *p_stNodeInterpret; } Rule;
typedef struct { unsigned ucNbRules; Rule *p_stRules; } AI_tdstComport;
typedef struct { unsigned ulNbComport; AI_tdstComport *p_stComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport,*p_stPrevComport;
} AI_tdstIntelligence;
typedef struct { char *p_cDsgMemBuffer; } Mem;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    Mem *p_stDsgMem;
    void *links[61];
} AI_tdstMind;
typedef struct { unsigned priority,type; float real; } Mailbox;
typedef struct { Mailbox *h_CollSet; } tdstEngineObject;
static unsigned fn_ucCollSetGetColliderPriority(Mailbox *c) { return c->priority; }
static unsigned fn_ucCollSetGetColliderType(Mailbox *c) { return c->type; }
static float fn_xCollSetGetColliderReal(Mailbox *c,int i) { assert(!i); return c->real; }
#define MTH_M_xLongToReal(x) ((float)(x))
typedef struct Actor {
    Std st;
    HIE_tdstSuperObject *hFatherDyn;
    tdstEngineObject object;
    Mailbox mailbox;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstScriptAI table,*script;
    AI_tdstComport behavior[25];
    Rule rules[3];
    int nodes[125],mode;
    Mem mem;
} Actor;
static Actor a[26],pool[3],heroes[4],reflex,root,inactive,*generators[3];
static Actor *gp_stDynamicWorld,*gp_stInactiveDynamicWorld=&inactive;
static struct { unsigned long ulMaxNumberOfAlways; Actor *d_stAlwaysSuperObject;
    Actor **d_hAlwaysGenerator; } g_stAlways={3,pool,generators};
static struct { const char *szLevelName; void *g_hMainActor,*g_hNextMainActor; } g_stEngineStructure;
static OsoSeats oso_native;
static unsigned long oso_socket_generation[4],owners[4],GAM_g_ulEngineTrameNumber;
static unsigned pilot,live,proof,g_ucNRule,guest,arena,paused,oso_visit_started=1;
static int oso_source,ucIsInSchedule,g_ucIsInMacro,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static AI_tdstIntelligence *g_p_stIntelligence;
static void *oso_player_actor(int seat) { return oso_seat_actor(&oso_native,seat); }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static uint64_t oso_actor_generation(int seat)
{
    return oso_player_actor(seat) ? oso_native.slot[seat-1].lease : 0;
}
#include "oso_combat_pool.h"
#include "oso_razor_rebound.h"
void oso_shot_trace(void *a0,const char *event,unsigned long i,uint64_t serial,
                    uint64_t parent,unsigned owner,uint64_t lease,unsigned projectile)
{
    (void)a0; (void)event; (void)i; (void)serial; (void)parent;
    (void)owner; (void)lease; (void)projectile;
}
int oso_combat_projectile(void *actor) { (void)actor; return 0; }
unsigned oso_refresh_combat_owners(void) { return 0; }
int oso_generator_eligible(unsigned seat) { return !!(live & oso_seat_bit(seat)); }

#define oso_seat() guest
#define oso_director_host() (!guest)
#define oso_party_paused() paused
#define oso_life_wiped() 0
#define oso_reconnecting() 0
#define oso_scene_active() 0
#define oso_control_sequence() 0
#define oso_encounter_waiting() 0
#define oso_campaign_live(active) live
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->object)
static Std *oso_std(Actor *so) { return &so->st; }
int oso_rhop_second_arena(void) { return arena; }
void *oso_razor_vehicle(void) { return a+24; }
unsigned oso_razor_pilot(void) { return pilot; }
unsigned oso_razor_projectile_source(void *generator,uint64_t *lease,unsigned long *owner,
                                     unsigned long *generation)
{
    assert(generator==a+25 && pilot>=1 && pilot<=4);
    *lease=oso_actor_generation(pilot)+(proof==2);
    *owner=owners[pilot-1]+(proof==3);
    *generation=oso_socket_generation[pilot-1]+(proof==4);
    return !proof ? 0 : proof==5 ? 1 : pilot;
}
static Actor *oso_mine_movie_find(int id,int family,int model,int active)
{
    Std *s=&a[id].st;
    return s->otObjectPersonalType==id-1 && s->otObjectFamilyType==family &&
        s->otObjectModelType==model && !(s->ucMiscFlags&GAM_C_Always) &&
        (!active || (s->ucMiscFlags&GAM_C_Active)) ? a+id : NULL;
}
static AI_tdstMind *oso_mine_movie_mind(Actor *so,unsigned count,unsigned from,unsigned to,
                                       unsigned fields,unsigned size)
{
    assert(!from && ((count==25 && fields==71 && size==359) ||
        (count==4 && fields==13 && size==57) || (count==2 && fields==4 && size==13) ||
        (count==6 && fields==18 && size==130)));
    return so->table.ulNbComport==count && (!to || so->ai.p_stCurrentComport==so->behavior+to-1)
        ? &so->mind : NULL;
}
static int oso_mine_movie_link(AI_tdstMind *m,unsigned i,void *expected)
{
    return expected && m->links[i]==expected;
}
static int oso_mine_movie_rule(AI_tdstMind *m,unsigned rule)
{
    return m->p_stIntelligence==g_p_stIntelligence && g_ucNRule==rule &&
        !g_ucIsInMacro && !ucIsInSchedule;
}
static const char *oso_poloc_field(AI_tdstMind *m,unsigned i,unsigned type,size_t size)
{
    assert(!i && type==5 && size==4);
    return m->p_stDsgMem->p_cDsgMemBuffer;
}
static int oso_reflex(Actor *so,unsigned r)
{
    return so->mind.p_stReflex==&reflex.ai && reflex.ai.p_stCurrentComport==reflex.behavior+r-1;
}

/* Exercise the actual trace formatter without writing a file. */
static char rows[32][256];
static unsigned used;
static int capture(FILE *out,const char *fmt,...)
{
    va_list ap;
    int n;
    assert(out==stdout && used<32);
    va_start(ap,fmt);
    n=vsnprintf(rows[used++],sizeof rows[0],fmt,ap);
    va_end(ap);
    assert(n>0 && n<(int)sizeof rows[0]);
    return n;
}
static int trace_disabled;
#define getenv(key) (trace_disabled ? NULL : "fixture")
#define fopen(path,mode) stdout
#define fprintf capture
#define fclose(f) ((void)(f))
#define OSO_MINE_MOVIE_H
#include "oso_razor_charge.h"
#undef getenv
#undef fopen
#undef fprintf
#undef fclose

static void init(Actor *so,int id,int family,int model,unsigned count,unsigned current,unsigned rules)
{
    memset(so,0,sizeof *so);
    so->hFatherDyn=gp_stDynamicWorld;
    so->st=(Std){so,id-1,family,model,GAM_C_Active,0};
    so->object.h_CollSet=&so->mailbox;
    so->table=(AI_tdstScriptAI){count,so->behavior};
    so->script=&so->table;
    so->ai=(AI_tdstIntelligence){&so->script,so->behavior+current-1,NULL};
    so->rules[0].p_stNodeInterpret=so->rules[2].p_stNodeInterpret=so->nodes;
    so->behavior[current-1]=(AI_tdstComport){rules,so->rules};
    so->mind.p_stIntelligence=&so->ai;
    so->mem.p_cDsgMemBuffer=(char *)&so->mode;
    so->mind.p_stDsgMem=&so->mem;
}
static void tick(void)
{
    ++GAM_g_ulEngineTrameNumber;
    ++oso_native.tick;
    oso_expire_generators();
    oso_charge_tick();
}
static void setup(unsigned seat)
{
    unsigned i;
    oso_charge_reset();
    memset(oso_shots,0,sizeof oso_shots);
    memset(generators,0,sizeof generators);
    gp_stDynamicWorld=&root;
    g_stEngineStructure.szLevelName="Rhop_10";
    g_stEngineStructure.g_hMainActor=a+24;
    g_stEngineStructure.g_hNextMainActor=NULL;
    oso_native=(OsoSeats){0};
    oso_native.session=9;
    oso_native.revision=oso_native.local=oso_native.seen=1;
    for (i=0;i<4;i++) {
        oso_native.slot[i].actor=heroes+i;
        oso_native.slot[i].lease=901+i;
        owners[i]=101+i;
        oso_socket_generation[i]=201+i;
    }
    init(a+24,24,17,22,21,13,3);
    init(a+25,25,18,23,4,3,1);
    a[25].mind.links[0]=a+24;
    init(a+20,20,16,19,25,8,5);
    init(&reflex,0,0,0,4,1,3);
    a[20].mind.p_stReflex=&reflex.ai;
    a[20].mind.links[60]=a+24;
    for (i=0;i<2;i++) {
        init(a+21+i,21+i,14,20,2,2,1);
        a[21+i].st.ulCustomBits=OSO_CH_READY;
        a[20].mind.links[54-i]=a+21+i;
    }
    trace_disabled=used=guest=paused=g_ucIsInMacro=ucIsInSchedule=0;
    pilot=seat;
    proof=arena=1;
    live=15;
    tick();
}
static void release(unsigned i)
{
    oso_charge_forget(i);
    oso_forget_generator(i);
    generators[i]=NULL;
}
static void spawn(unsigned i,unsigned hand)
{
    Actor *s=pool+i;
    init(s,C_AlwaysObjectType+1+i,6,12,6,4,2);
    s->st.ucMiscFlags|=GAM_C_Always;
    generators[i]=a+25;
    oso_charge_forget(i);
    oso_record_generator(i,s,a+25);
    g_p_stIntelligence=&a[25].ai;
    g_ucNRule=1;
    oso_charge_spawn(a+25,s,a[25].nodes+22);
    assert(!oso_damage_generator(s,i) && !oso_direct_serial(s,i) &&
           generators[i]==a+25 && oso_generator_matches(i,a+25));
    s->mode=6;
    s->mind.links[1]=a+hand;
}
static void write_step(unsigned i,unsigned hand,unsigned step)
{
    static const unsigned offsets[]={0,24,30,39,45};
    static const unsigned kinds[]={0,OSO_RB_TYPE,OSO_RB_REAL,OSO_RB_VECTOR,OSO_RB_VECTOR};
    g_p_stIntelligence=&pool[i].ai;
    g_ucNRule=1;
    a[hand].mailbox.priority=100;
    if (step==2) a[hand].mailbox.real=3;
    oso_charge_field(pool+i,a+hand,a[hand].object.h_CollSet,step==1 ? 0 : 100,100,
                     kinds[step],step==4,pool[i].nodes+offsets[step]);
}
static void deliver(unsigned i,unsigned hand)
{
    for (unsigned n=1;n<=4;n++) write_step(i,hand,n);
}
static void consume(unsigned hand)
{
    g_p_stIntelligence=&a[hand].ai;
    g_ucNRule=1;
    oso_charge_consume(a+hand,a[hand].object.h_CollSet,100,1,a[hand].nodes+6);
    a[hand].mailbox.priority=0;
}
static void bit(unsigned hand,unsigned long after,int next)
{
    unsigned long before=a[hand].st.ulCustomBits;
    a[hand].st.ulCustomBits=after;
    oso_charge_bit(a+hand,a+hand,a[hand].nodes+next,before,after);
}
static void latch(unsigned hand)
{
    consume(hand);
    bit(hand,OSO_CH_READY|OSO_CH_DOWN,12);
    bit(hand,OSO_CH_DOWN,15);
}
static void phase(void)
{
    a[20].ai.p_stPrevComport=a[20].ai.p_stCurrentComport;
    a[20].ai.p_stCurrentComport=a[20].behavior+8;
    reflex.ai.p_stPrevComport=reflex.ai.p_stCurrentComport;
    reflex.ai.p_stCurrentComport=reflex.behavior+1;
    g_p_stIntelligence=&reflex.ai;
    g_ucNRule=3;
    oso_charge_phase(a+20,reflex.nodes+124);
}

static void test_flight(void)
{
    char expected[128];
    uint64_t first,second;
    setup(3);
    live=4; /* Sparse guest pilot; no P1 authority. */
    spawn(0,21);
    first=oso_shots[0].serial;
    tick();
    deliver(0,21);
    release(0);
    spawn(0,22); /* same pointer, new serial before #21 reads */
    second=oso_shots[0].serial;
    assert(second!=first);
    tick();
    latch(21);
    a[20].ai.p_stCurrentComport=a[20].behavior+20;
    deliver(0,22);
    release(0);
    latch(22);
    assert(used==8 && strstr(rows[0]," ALLOC ") && strstr(rows[1]," WRITE 21 ") &&
           strstr(rows[3]," READ 21 ") && strstr(rows[4]," HAND 21 ") &&
           strstr(rows[4]," 3 103 903 203 ") && strstr(rows[7]," HAND 22 "));
    tick();
    tick();
    phase();
    snprintf(expected,sizeof expected," I9_R2 20 0 0 0 0 0 0 0 %llu %llu\n",
             (unsigned long long)first,(unsigned long long)second);
    assert(used==9 && strstr(rows[8],expected));
    assert(!oso_ch.box[0].stage && !oso_ch.box[1].stage);

    setup(1);
    spawn(2,22);
    deliver(2,22);
    latch(22);
    phase(); /* one down is not a phase witness */
    assert(used==4 && strstr(rows[3]," 1 101 901 201 "));
    setup(2);
    a[21].st.ulCustomBits=a[22].st.ulCustomBits=OSO_CH_DOWN;
    phase(); /* unobserved hands are never attributed */
    assert(used==1 && strstr(rows[0]," I9_R2 20 0 0 0 0 0 0 0 0 0\n"));
}

static void test_expiry(void)
{
    for (int k=0;k<16;k++) {
        setup(4);
        spawn(0,21);
        spawn(1,22);
        deliver(0,21);
        assert(used==3);
        switch (k) {
        case 0: ++owners[3]; break;
        case 1: ++oso_native.slot[3].lease; break;
        case 2: ++oso_socket_generation[3]; break;
        case 3: oso_native.slot[3].actor=&reflex; break;
        case 4: ++oso_native.session; break;
        case 5: pilot=2; break;
        case 6: live=7; break;
        case 7: guest=1; break;
        case 8: paused=1; break;
        case 9: arena=0; break;
        case 10: ++GAM_g_ulEngineTrameNumber; break;
        case 11: gp_stDynamicWorld=&inactive; break;
        case 12: g_stEngineStructure.g_hNextMainActor=heroes; break;
        case 13: owners[0]=owners[3]; break;
        case 14: oso_native.slot[3].actor=NULL; break;
        case 15: ++oso_native.revision; break;
        }
        tick();
        if (k<=3 || k==5) {
            assert(oso_ch.shots[1].expired && oso_ch.shots[1].serial==oso_shots[1].serial);
            assert(oso_ch.box[0].stage==OSO_CH_VECTOR1 && oso_ch.box[0].shot.expired);
        } else assert(!oso_ch.shots[1].serial && !oso_ch.box[0].stage);
        consume(21);
        deliver(1,22);
        assert(used==3);
    }
    setup(3);
    spawn(0,21);
    deliver(0,21);
    ++oso_socket_generation[2];
    consume(21);
    --oso_socket_generation[2];
    tick();
    latch(21);
    assert(used==2); /* failed revalidation cannot be undone */
}

static void test_spoofs(void)
{
    for (unsigned v=0;v<=5;v++) if (v!=1) {
        setup(3);
        proof=v;
        spawn(0,21);
        proof=1;
        deliver(0,21);
        latch(21);
        assert(!used);
    }
    for (int k=0;k<11;k++) {
        setup(2);
        spawn(0,21);
        switch (k) {
        case 0: pool[0].mode=7; break;
        case 1: pool[0].mind.links[1]=a+22; break;
        case 2: generators[0]=a+24; break;
        case 3: a[20].mind.links[54]=a+22; break;
        case 4: a[20].ai.p_stCurrentComport=a[20].behavior+14; break;
        case 5: a[21].ai.p_stCurrentComport=a[21].behavior; break;
        case 6: pool[0].st.otObjectModelType=15; break;
        case 7: release(0); proof=0; spawn(0,21); break;
        case 8: for (int n=0;n<257;n++) tick(); break;
        case 9: g_ucIsInMacro=1; break;
        case 10: oso_record_generator(0,pool,a+25); break; /* even a missed retire fails serial */
        }
        deliver(0,21);
        latch(21);
        assert(used==1);
    }
    setup(2);
    spawn(0,21);
    write_step(0,21,1);
    release(0);
    spawn(0,21);
    for (unsigned n=2;n<=4;n++) write_step(0,21,n);
    latch(21);
    assert(used==2);
    for (int k=0;k<8;k++) {
        setup(3);
        spawn(0,21);
        deliver(0,21);
        switch (k) {
        case 0: oso_charge_field(NULL,a+21,a[21].object.h_CollSet,100,100,OSO_RB_TYPE,0,NULL); break;
        case 1: tick(); tick(); break;
        case 2: a[21].object.h_CollSet=&inactive.mailbox; break;
        case 3: oso_charge_consume(a+21,a[21].object.h_CollSet,100,0,a[21].nodes+6); break;
        case 4: oso_charge_consume(a+21,a[21].object.h_CollSet,10,1,a[21].nodes+6); break;
        case 5: oso_charge_reset(); break;
        case 6: a[21].mailbox.type=1; break;
        case 7: a[21].mailbox.real=2; break;
        }
        latch(21);
        assert(used==2);
    }
    setup(3);
    spawn(0,21);
    deliver(0,21);
    consume(21);
    bit(21,OSO_CH_READY|OSO_CH_DOWN,12);
    tick();
    bit(21,OSO_CH_DOWN,15);
    assert(used==3 && !oso_ch.box[0].stage);
}

static void window(unsigned intel,unsigned r)
{
    a[20].ai.p_stCurrentComport=a[20].behavior+intel-1;
    reflex.ai.p_stCurrentComport=reflex.behavior+r-1;
    *reflex.ai.p_stCurrentComport=(AI_tdstComport){1,reflex.rules};
}

static void poll_shell(int next)
{
    g_p_stIntelligence=&reflex.ai;
    g_ucNRule=1;
    oso_charge_consume(a+20,&a[20].mailbox,100,1,reflex.nodes+next);
    a[20].mailbox.priority=0;
}

/* Delays relative to the complete I15/R2 delivery. The host samples the
 * preceding AI state on each tick. No diagnostic files or receipt writer. */
static void test_closed_cycle(void)
{
    enum { CLEAN, EDGE, TOO_OLD, REWRITE, BAD_REAL, GAP, SWITCH, SKIP, REVERSE, LATE };
    for (int fault=CLEAN;fault<=LATE;++fault) {
        unsigned delay=fault==EDGE ? 225 : fault==TOO_OLD ? 226 : 0;
        unsigned read=1311+delay+(fault==LATE ? 2 : 0);
        uint64_t serial=0,original;
        setup(1);
        trace_disabled=1;
        window(15,4);
        spawn(1,20);
        original=oso_shots[1].serial;
        window(15,2);
        deliver(1,20);
        release(1);
        for (unsigned n=1;n<=read;++n) {
            if (n==57 && fault!=SKIP) window(10,2);
            if (n==123) window(8,1);
            if (n==650) {
                if (fault==REWRITE)
                    oso_charge_field(NULL,a+20,&a[20].mailbox,100,100,OSO_RB_TYPE,0,NULL);
                if (fault==BAD_REAL) a[20].mailbox.real=2;
                if (fault==GAP) ++oso_native.tick;
                if (fault==SWITCH) ++oso_socket_generation[0];
                if (fault==REVERSE) window(10,2);
            }
            if (n==651) { a[20].mailbox.real=3; window(8,1); }
            if (n==1102+delay) window(9,2);
            if (n==1310+delay) window(15,4);
            tick();
            if (n==1309+delay) assert(!oso_charge_damage(a+20,NULL,&serial));
        }
        poll_shell(13);
        oso_charge_type(a+20,&a[20].mailbox,0,reflex.nodes+17);
        if (fault==CLEAN || fault==EDGE) {
            assert(oso_charge_damage(a+20,reflex.nodes+100,&serial)==1 && serial==original);
            assert(oso_charge_finish(a+20,serial,1,3,2));
            assert(!oso_charge_finish(a+20,serial,1,3,2));
        } else assert(!oso_charge_damage(a+20,reflex.nodes+100,&serial));
        assert(!used);
    }
}

static void test_shell(void)
{
    uint64_t shot,serial=0;
    char expected[200];
    setup(3);
    live=4;
    window(15,4);
    spawn(0,20);
    shot=oso_shots[0].serial;
    deliver(0,20);
    release(0);
    spawn(0,21);
    tick(); tick();
    poll_shell(13);
    oso_charge_type(a+20,&a[20].mailbox,0,reflex.nodes+17);
    assert(oso_charge_damage(a+20,reflex.nodes+100,&serial)==3 && serial==shot);
    assert(oso_charge_finish(a+20,serial,3,1,0));
    assert(!oso_charge_finish(a+20,serial,3,1,0));
    snprintf(expected,sizeof expected,"BEAM Rhop_10 %lu 20 3 103 903 203 0 %llu %lu %lu 1 0\n",
             oso_ch.frame,(unsigned long long)shot,oso_ch.frame-2,oso_ch.frame-2);
    assert(used==3 && !strcmp(rows[2],expected));
    /* A late delivery in R2 can remain unread through the NEXT fall.
     * The two-point F45 in I9 cannot claim or consume the queued hit. */
    setup(1);
    trace_disabled=1;
    window(15,2);
    spawn(1,20);
    deliver(1,20);
    release(1);
    for (int n=1;n<=257;n++) {
        if (n==51) window(10,2);
        if (n==125) window(8,1);
        if (n==240) window(9,2);
        if (n==256) window(15,4);
        tick();
        if (n==255) assert(!oso_charge_damage(a+20,NULL,&serial));
    }
    poll_shell(13);
    oso_charge_type(a+20,&a[20].mailbox,0,reflex.nodes+17);
    assert(oso_charge_damage(a+20,reflex.nodes+100,&serial)==1);
    assert(oso_charge_finish(a+20,serial,1,17,16) && !used);
    for (int k=0;k<26;k++) {
        setup(2);
        window(15,4);
        if (k==0) proof=0;
        spawn(0,20);
        if (k==1) pool[0].mode=7;
        if (k==2) pool[0].mind.links[1]=a+21;
        if (k==3) generators[0]=a+24;
        if (k==4) a[20].mind.links[60]=a+25;
        if (k==5) window(15,2);
        if (k==6) window(8,1);
        for (unsigned n=1;n<=4;n++) {
            if (k==7 && n==3) { release(0); spawn(0,20); }
            if (k!=8 || n!=3) write_step(0,20,n);
        }
        release(0);
        if (k==9) ++oso_socket_generation[1];
        if (k==10) a[20].mailbox.priority=0;
        if (k==11) a[20].mailbox.type=1;
        if (k==12) oso_charge_field(NULL,a+20,&a[20].mailbox,100,100,OSO_RB_TYPE,0,NULL);
        if (k==13) pilot=3;
        tick();
        if (k==23) { tick(); tick(); }
        if (k==24) oso_charge_field(NULL,a+21,&a[20].mailbox,100,100,OSO_RB_TYPE,0,NULL);
        if (k==25) oso_charge_consume(a+22,&a[20].mailbox,100,1,NULL);
        window(15,4);
        a[20].mailbox.priority=100;
        a[20].mailbox.type=0;
        if (k==14) g_ucIsInMacro=1;
        poll_shell(k==15 ? 14 : 13);
        if (k==16) poll_shell(13);
        if (k!=17) oso_charge_type(a+20,&a[20].mailbox,k==18,reflex.nodes+(k==19 ? 16 : 17));
        if (k==20) tick();
        if (k==21) ++oso_native.slot[1].lease;
        assert(!oso_charge_damage(a+20,reflex.nodes+(k==22 ? 99 : 100),&serial));
        assert(!oso_charge_damage(a+20,reflex.nodes+100,&serial));
    }
    for (int k=0;k<4;k++) {
        setup(4);
        window(15,4);
        spawn(0,20);
        deliver(0,20);
        poll_shell(13);
        oso_charge_type(a+20,&a[20].mailbox,0,reflex.nodes+17);
        assert(oso_charge_damage(a+20,reflex.nodes+100,&serial)==4);
        if (k==0) ++oso_socket_generation[3];
        if (k==1) oso_charge_reset();
        if (k==2) live=7;
        assert(!oso_charge_finish(a+20,serial,4,35,k==3 ? 33 : 34));
        assert(used==1);
    }
}

int main(void)
{
    test_flight();
    test_expiry();
    test_spoofs();
    test_shell();
    test_closed_cycle();
    return 0;
}
