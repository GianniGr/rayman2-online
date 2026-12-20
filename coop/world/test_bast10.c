/* Standalone boundary fixture. Generate bast10_nodes.inc via
 * python -B -m world.bast10_profiles --fixture DIR; compile with -IDIR.
 * The interpreter and renderer below are spies, not a game simulation. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
enum { GAM_C_Always=16,GAM_C_TooFar=128,GAM_C_CustBitAIUser1=1<<27,
       GAM_C_CustBitNoAI=1<<16,C_AlwaysObjectType=150,OI_WhenMapJustLoaded=3,
       E_EM_ModePlaying=1,eDsgVarType_Boolean=0,eDsgVarType_Perso=9,FALSE=0,TRUE=1 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct { int uwNumOfA3dGENERAL,uwNumberOfFrames,ucMaxNumberOfElements,d_stMorphDataArray; } tdstAnim3d;
typedef struct State { tdstAnim3d *p_stAnim; struct State *next,*h_NextState; } State,*tdxHandleToState;
typedef struct {
    State *h_InitialState,*h_CurrentState;
    int uwCurrentFrame,ulNumberOfChannels,wSizeOfArrayOfElts3d;
    int h_CurrentObjectsTable,h_InitialObjectsTable;
    struct { int p_stArrayOfElts3d; } stFrame3d;
} Data,*MS_tdxHandleTo3dData;
typedef struct { Data *h_3dData; void *h_CollSet; } tdstEngineObject;
typedef struct AI_tdstComport AI_tdstComport;
typedef struct {
    int ucDepth,eType;
    union { long lValue; tdstEngineObject *p_stEngObjValue; State *tdxstHandleToState;
            AI_tdstComport *pComport; } uParam;
} AI_tdstNodeInterpret;
#include "bast10_nodes.inc"
struct AI_tdstComport { int ucNbRules; AI_tdstNodeInterpret *p_stRules; };
typedef struct { int phase,p_stActionTable; AI_tdstComport *base; } AI_tdstIntelligence;
typedef int AI_tdstGetSetParam;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    HIE_tdstSuperObject *links[5];
    unsigned char d[17];
} AI_tdstMind;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType,ucMiscFlags,eInitFlagWhenDeadOrTaken;
    unsigned long ulCustomBits;
    HIE_tdstSuperObject *self;
} Standard,*MS_tdxHandleToStandardGame;
struct Actor {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    int hGlobalMatrix,drawn;
    Standard st;
    AI_tdstMind m;
    AI_tdstIntelligence ai,r;
    Data data;
    tdstEngineObject obj;
};
typedef struct { int id,flags,interaction; const char *family,*model; int priority; } OsoEntity;
typedef struct { unsigned long tick,epoch; int seat; } OsoGuestSwitch;
static HIE_tdstSuperObject world,*gp_stDynamicWorld=&world,objects[6],heroes[5];
static struct {
    char szLevelName[32];
    int eEngineMode;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure={"Bast_10",1,&heroes[1]};
static int guest,scene,stale,draws,wake,turns,anim_end,elapsed,drop,writer,receiver,channels;
static unsigned long tick=3,epoch=4,GAM_g_ulEngineTrameNumber=81;
static uint64_t lease[5]={0,1,2,3,UINT64_C(0x100000004)};
static char line[]="WORLD";
static AI_tdstComport a[46],r[16],c[7],b[3],doorai[12];
static tdstAnim3d clips[]={{392,1,2,0},{391,3,3,0},{398,1,4,0},{356,1,2,0},{358,1,2,0},{359,20,2,0}};
static State poses[9];
static tdstAnim3d action={163,50,0,0};
static State forced={&action,NULL,NULL};
static void oso_type_label(char *s,int id,int model)
{
    strcpy(s,model ? (id==35 ? "STN_SaveSwitch" : id==37 ? "JEZ_lumiere" : "CHR_Porte") :
                    (id==26 ? "interrupteur" : id==27 ? "lumiere" : "porte"));
}
static const unsigned char *oso_key_field(AI_tdstMind *m,unsigned n,unsigned i,unsigned k,unsigned width)
{
    assert(i<n && width==(k ? sizeof(void *) : 1));
    if (!m) return NULL;
    return k ? (const unsigned char *)(m->links+i) : m->d+i;
}
static AI_tdstMind *oso_key_mind(HIE_tdstSuperObject *s) { return s ? &s->m : NULL; }
static AI_tdstMind *oso_key_player(unsigned i,HIE_tdstSuperObject *s)
{ return i && i<=4 && s && s==heroes+i && drop!=(int)i ? &s->m : NULL; }
static void fn_ucChangeComportIntell(AI_tdstIntelligence *ai,AI_tdstComport *to)
{ ai->phase=(int)(to-ai->base)+1; }
static void fn_vStandardGameSetTooFar(Standard *s,int far)
{ if (far) s->ucMiscFlags|=128; else s->ucMiscFlags&=~128; }
static void oso_plum_key_react(HIE_tdstSuperObject *);
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,int *);
#define getenv(name) "4"
#define oso_key_byte(m,n,i) ((m)->d[i])
#define oso_std(s) (&(s)->st)
#define fn_h_StandardGameGetSuperObject(s) ((s)->self)
#define M_GetMSHandle(s,k) ((s)->obj.h_##k)
#define HIE_fn_hGetSuperObjectObject(s) (&(s)->obj)
#define oso_player_actor(i) (heroes+(i))
#define oso_owner_id(i) ((unsigned long)(i)+11)
#define oso_actor_generation(i) lease[i]
#define oso_mushroom_live(i,s) (oso_key_player(i,s)!=NULL)
#define oso_mushroom_table(ai,n) ((ai)->base)
#define oso_barrel_rule(ai) ((ai)->phase)
#define oso_party_paused() 0
#define oso_team_wipe() 0
#define oso_reconnecting() 0
#define oso_scene_active() scene
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
#define oso_shell_staged(s) 0
#define oso_ski_staged(s) 0
#define oso_mine_staged(s) 0
#define oso_seat() guest
#define oso_impact_online() 1
#define AI_M_GetRules(ai) ((ai)->base[(ai)->phase-1].p_stRules)
#define AI_M_GetNbRules(ai) ((ai)->base[(ai)->phase-1].ucNbRules)
#define AI_M_GetRuleN(ai,i) AI_M_GetRules(ai)
#define AI_M_GetNodeInterpret(rules) (rules)
static unsigned long oso_snapshot_tick(void) { return tick; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
#define oso_level() "Bast_10"
static const char *oso_world_line(void) { return line; }
#define fn_h3dDataGetChannelSOList(d) 1
#define LST2_M_StaticGetNextElement(s) ((s)->next)
#define PLA_fn_vInitAllChildInHeapNewAnim(s,clip,f) assert((f)<(clip)->uwNumberOfFrames)
#define PLA_fn_vDoFrame(clip,f,s) ((s)->drawn=(clip)->uwNumOfA3dGENERAL,++draws)
#define fn_vActivateChannel(s,i,on) (channels|=(on)<<(i))
#define OSO_BAST10_ENABLED
enum { OSO_CAUSE_GENERATOR=2,GAM_C_DesactivateAtAll=1 };
static int oso_bast10_input(HIE_tdstSuperObject *);
static int old_switch;
static int oso_combat_source(void *source,unsigned *cause)
{
    *cause=OSO_CAUSE_GENERATOR;
    return (int)((HIE_tdstSuperObject *)source-heroes);
}
#define oso_attack_allowed(i) ((i)>0 && (i)<=4 && (i)!=drop)
#define oso_generator_eligible(i) oso_attack_allowed((int)(i))
static uint64_t oso_damage_lease(unsigned i) { return lease[i]; }
static int oso_grapple_report(void *actor,void *collider,int owner,unsigned last)
{ (void)actor; (void)collider; (void)owner; (void)last; return 0; }
#define oso_switch_host(s) old_switch
#define oso_is_player_actor(s) 0
#define oso_grapple_contact(source,actor) 0
#define oso_rhop_amount(actor,p) 0
#define oso_grapple_read(actor,owner) 0
#define oso_drop_index(actor) (-1)
#define oso_drop_consume(a,b,c,d) 1
#define oso_player_effect_source(a) 0
#define oso_cage_impact_target(actor) 0
#define oso_cage_shooter(actor) 0
#define oso_incoming_write(a,b,c,d,e,f) (!(f))
#define oso_replicated_enemy(actor) 0
#define oso_enemy_driven(actor) 0
#define oso_impact_trace(a,b,c,d,e) ((void)0)
#include "bast10_impact.inc"
/* Only the Rhop_10 bomb pool can veto a stale rebound. */
static int oso_rebound_stale_write(HIE_tdstSuperObject *source,HIE_tdstSuperObject *actor)
{
    assert(source && actor && !strcmp(g_stEngineStructure.szLevelName,"Bast_10"));
    return 0;
}
static int oso_rebound_stale_read(HIE_tdstSuperObject *actor,void *collider)
{
    assert(actor && collider && !strcmp(g_stEngineStructure.szLevelName,"Bast_10"));
    return 0;
}
#include "oso_bast10.h"
#define light objects[4]
#define door objects[5]

/* Spies for the native I2 hit edge and the target of each interpreter operand. */
static void oso_plum_key_react(HIE_tdstSuperObject *s)
{
    ++turns;
    if (s==&door) { wake+=!(s->st.ucMiscFlags&128); return; }
    if (!writer || s->ai.phase!=2) return;
    assert(oso_impact_write(heroes+writer,s,s,0,10));
    if (stale) ++lease[writer];
    GAM_g_ulEngineTrameNumber+=8;
    assert(oso_impact_consume(s,s,10));
    s->m.d[0]=1;
    s->st.ulCustomBits|=GAM_C_CustBitAIUser1;
    s->ai.phase=3;
}
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *s,AI_tdstNodeInterpret *n,int *v)
{
    HIE_tdstSuperObject *h=heroes+receiver;
    assert(s==&light && (n==lock || n==release || n==release+10));
    for (AI_tdstNodeInterpret *q=n;q->ucDepth;q++) if (q->eType==23) {
        assert(oso_bast10_ref(s,q,&heroes[1].obj)==&h->obj);
        assert(oso_bast10_ref(&door,q,&heroes[1].obj)==&heroes[1].obj);
    }
    ++*v;
    if (n==lock) {
        if (h->r.phase!=4) return;
        h->m.d[16]=0;
        h->ai.phase=21;
        h->r.phase=2;
        s->ai.phase=4;
    } else if (n==release) {
        if (anim_end) h->m.d[16]=1;
    } else if (elapsed) {
        h->ai.phase=2;
        h->r.phase=4;
        s->st.ulCustomBits|=GAM_C_CustBitNoAI;
    }
}
static void reset(void)
{
    oso_bast10_forget(NULL);
    memset(oso_impacts,0,sizeof oso_impacts);
    oso_switch_hit=(OsoImpact){0};
    old_switch=0;
    memset(objects,0,sizeof objects);
    memset(heroes,0,sizeof heroes);
    guest=scene=stale=draws=wake=turns=anim_end=elapsed=drop=writer=receiver=channels=0;
    world.hFirstElementDyn=objects;
    for (int i=0;i<6;i++) {
        HIE_tdstSuperObject *s=objects+i;
        s->hFatherDyn=&world;
        s->hNextBrotherDyn=i<5 ? s+1 : NULL;
        s->hGlobalMatrix=1;
        s->st=(Standard){oso_bast10_sites[i].id-1,oso_bast10_sites[i].family,
            oso_bast10_sites[i].model,70,3,0,s};
        s->m.p_stIntelligence=&s->ai;
        s->ai=(AI_tdstIntelligence){i==5 ? 5 : 2,1,i<4 ? b : i==4 ? c : doorai};
        s->data=(Data){poses+(i<4 ? 0 : i==4 ? 4 : 5),NULL,0,i<4 ? 10 : i==4 ? 4 : 3,4,1,1,{1}};
        s->data.h_CurrentState=s->data.h_InitialState;
        s->obj=(tdstEngineObject){&s->data,s};
        if (i<4) light.m.links[i+1]=s;
    }
    light.m.d[5]=4;
    door.m.links[0]=&light;
    door.m.d[2]=1;
    door.st.ucMiscFlags|=128;
    for (int i=1;i<=4;i++) {
        heroes[i].m.p_stIntelligence=&heroes[i].ai;
        heroes[i].m.p_stReflex=&heroes[i].r;
        heroes[i].ai=(AI_tdstIntelligence){2,1,a};
        heroes[i].r=(AI_tdstIntelligence){4,1,r};
        heroes[i].m.d[16]=1;
    }
}
static void setup(void)
{
    poses[0].h_NextState=poses+1;
    poses[1].p_stAnim=clips;
    poses[2].h_NextState=poses+3;
    poses[3].p_stAnim=clips+1;
    poses[4].p_stAnim=clips+2;
    poses[5].p_stAnim=clips+3;
    poses[7].p_stAnim=clips+4;
    poses[8].p_stAnim=clips+5;
    for (int i=5;i<8;i++) poses[i].next=poses+i+1;
    hit[24].uParam.tdxstHandleToState=poses+2;
    hit[26].uParam.pComport=b+2;
    b[1]=(AI_tdstComport){1,hit};
    c[2]=(AI_tdstComport){1,lock};
    c[3]=(AI_tdstComport){1,release};
    for (int i=0;i<2;i++) {
        AI_tdstNodeInterpret *n=i ? release : lock;
        for (int j=0;n[j].ucDepth;j++) if (n[j].eType==23) n[j].uParam.p_stEngObjValue=&heroes[1].obj;
    }
    lock[3].uParam.pComport=r+3;
    lock[14].uParam.pComport=a+20;
    lock[17].uParam.pComport=r+1;
    lock[21].uParam.tdxstHandleToState=&forced;
    lock[25].uParam.pComport=c+3;
    release[14].uParam.pComport=a+1;
    release[17].uParam.pComport=r+3;
}
static int rule(AI_tdstNodeInterpret *tree,int start)
{
    int calls=0;
    int result=oso_bast10_rule(&light,&light.ai,tree,&calls,start);
    assert(calls==(result==1) && !oso_bast10_running);
    return result;
}
static void finish(int player)
{
    reset();
    drop=player==1 ? 0 : 1;
    OsoBast10Graph g;
    for (int i=0;i<4;i++) {
        writer=i==3 ? player : 2;
        oso_bast10_react(objects+i);
        assert(oso_bast10_graph(&g) && g.set==(2u<<i)-1 && g.consumed==(1u<<i)-1);
        /* Supply the observed M2 output, independent of the hook. */
        light.m.links[i+1]=NULL;
        --light.m.d[5];
        assert(oso_bast10_graph(&g) && !g.signal);
        writer=3;
        oso_bast10_react(objects+i);
        assert(oso_bast10_pin.seat==(unsigned)(i==3 ? player : 2));
    }
    assert(!rule(lock,1)); /* Never dispatch M0 or choose a behavior. */
    oso_bast10_react(&door);
    assert(!wake);
    light.ai.phase=3;
    assert(rule(lock,1)==-1);
    light.st.ulCustomBits|=GAM_C_CustBitAIUser1;
    oso_bast10_react(&door);
    assert(wake==1 && door.ai.phase==5 && (door.st.ucMiscFlags&128));
    receiver=player;
    assert(rule(lock+1,1)==-1);
    lock[10].uParam.lValue++;
    assert(rule(lock,1)==-1);
    lock[10].uParam.lValue--;
    heroes[player].r.phase=3;
    assert(rule(lock,1)==1 && !oso_bast10_pin.locked);
    heroes[player].r.phase=4;
    assert(rule(lock,1)==1 && oso_bast10_pin.locked && light.ai.phase==4);
    assert(!heroes[player].m.d[16] && (player==1 || heroes[1].m.d[16]));
}
int main(void)
{
    OsoBast10Graph g;
    OsoEntity rows[6];
    setup();
    for (int i=1;i<=4;i++) {
        finish(i);
        assert(rule(release,1)==1 && !heroes[i].m.d[16]);
        anim_end=1;
        assert(rule(release,1)==1 && heroes[i].m.d[16]);
        assert(rule(release+12,0)==-1);
        assert(rule(release+10,0)==1 && heroes[i].ai.phase==21);
        elapsed=1;
        assert(rule(release+10,0)==1 && !oso_bast10_pin.seat && heroes[i].ai.phase==2 &&
               heroes[i].r.phase==4 && heroes[1].ai.phase==2);
    }
    finish(4);
    drop=4;
    oso_bast10_tick();
    assert(heroes[4].m.d[16] && heroes[4].ai.phase==2 && heroes[4].r.phase==4);
    assert(rule(release,1)==-1);
    finish(3);
    ++lease[3];
    assert(rule(release,1)==-1 && !heroes[3].m.d[16]); /* Never touch a replacement. */
    reset();
    assert(oso_impact_write(heroes+2,objects,objects,0,10));
    assert(oso_impact_write(heroes+3,objects,objects,10,10));
    assert(oso_impact_consume(objects,objects,10) && !oso_switch_hit.actor);
    assert(oso_impact_write(heroes+2,objects,objects,0,10));
    assert(oso_impact_consume(objects,objects+1,10) && !oso_switch_hit.actor);
    assert(oso_impact_write(heroes+2,objects,objects,0,10));
    GAM_g_ulEngineTrameNumber+=9;
    assert(oso_impact_consume(objects,objects,10) && !oso_switch_hit.actor);
    objects->ai.phase=1;
    assert(oso_impact_write(heroes+2,objects,objects,0,10));
    assert(oso_impact_consume(objects,objects,10) && !oso_switch_hit.actor);
    old_switch=1;
    assert(oso_impact_write(heroes+2,objects,objects,0,10));
    GAM_g_ulEngineTrameNumber+=5;
    assert(oso_impact_consume(objects,objects,10) && !oso_switch_hit.actor);
    reset();
    hit[1].uParam.lValue=75;
    assert(!oso_bast10_input(objects));
    hit[1].uParam.lValue=66;
    writer=2;
    oso_bast10_react(objects);
    assert(oso_bast10_pin.seat==2);
    drop=2;
    oso_bast10_tick();
    assert(!oso_bast10_pin.seat);
    reset();
    writer=2;
    stale=1;
    oso_bast10_react(objects);
    assert(!oso_bast10_pin.seat);
    objects[1].st.ucMiscFlags|=16;
    assert(!oso_bast10_input(objects+1) && !oso_bast10_graph(&g));
    reset();
    light.ai.phase=5;
    objects[2].m.d[0]=1;
    objects[2].st.ulCustomBits=GAM_C_CustBitAIUser1;
    light.m.links[3]=NULL;
    light.m.d[6]=1;
    light.m.d[5]=0;
    assert(oso_bast10_graph(&g) && g.set==4 && g.consumed==4 && !g.signal);
    light.ai.phase=2;
    assert(!oso_bast10_graph(&g));
    light.m.d[5]=3;
    assert(oso_bast10_graph(&g) && !g.signal);
    reset();
    light.m.links[3]=objects;
    assert(!oso_bast10_graph(&g));
    light.m.links[3]=NULL;
    assert(!oso_bast10_graph(&g));
    reset();
    for (int i=0;i<6;i++) rows[i]=(OsoEntity){oso_bast10_sites[i].id,78,0,
        oso_bast10_sites[i].group,oso_bast10_sites[i].name,0};
    /* I6 fast path does not run I3. */
    for (int i=0;i<4;i++) {
        objects[i].m.d[0]=1;
        objects[i].st.ulCustomBits|=GAM_C_CustBitAIUser1;
        light.m.links[i+1]=NULL;
    }
    light.ai.phase=6;
    light.m.d[5]=0;
    light.m.d[6]=4;
    light.st.ulCustomBits=GAM_C_CustBitAIUser1|GAM_C_CustBitNoAI;
    assert(oso_bast10_graph(&g) && g.signal && !rule(lock,1));
    light.ai.phase=3;
    assert(rule(lock,1)==-1 && heroes[1].m.d[16]);
    light.ai.phase=6;
    door.ai.phase=6;
    door.m.d[2]=0;
    door.data.h_CurrentState=poses+8;
    oso_bast10_world(rows,6,tick,NULL);
    assert(rows[5].interaction==7 && rows[5].priority==1);
    for (int i=0;i<6;i++) rows[i].interaction=0;
    door.data.h_CurrentState=poses+7;
    oso_bast10_world(rows,6,tick,NULL);
    assert(rows[5].interaction==15 && rows[4].interaction==7);
    reset();
    guest=2;
    oso_bast10_react(&light);
    assert(!turns);
    oso_bast10_world(rows,5,tick,line);
    oso_bast10_world(rows,6,tick-1,line);
    rows[0].interaction=7;
    oso_bast10_world(rows,6,tick,line);
    assert(!draws);
    rows[0].interaction=15;
    oso_bast10_world(rows,6,tick,line);
    assert(draws==6 && channels==15 && door.drawn==358 && objects[0].drawn==391 &&
           oso_bast10_owns(&door) && !light.st.ulCustomBits && door.m.d[2]==1 && !objects[0].m.d[0]);
    ++epoch;
    assert(!oso_bast10_owns(&door));
    for (int i=0;i<6;i++) rows[i].interaction=5;
    channels=0;
    oso_bast10_world(rows,6,tick,line);
    assert(draws==12 && !channels && door.drawn==356 && objects[0].drawn==392);
    puts("PASS Bast_10 contacts, graph, I3/4 owner, wait, loss, door and late display");
    return 0;
}
