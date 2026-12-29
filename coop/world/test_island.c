/* python -B -m qa.retail_fixtures. Native x86 types and installed MAIN
 * evaluator; supply contact results, controller polls and drawing spies. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "GAM/GAM_types.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/PlayAnim.h"
#include "GAM/STRUCTUR/State.h"
#include "AI/AI_types.h"
#include "AI/StrIntel.h"
#include "AI/GSParam.h"
#include "AI/ActConst.h"
#include "AI/DsgMem.h"
#include "AI/EnumType.h"
#include "HIE/HieSpObj.h"

typedef HIE_tdstSuperObject SO;
typedef AI_tdstNodeInterpret Node;
typedef struct {
    SO so;
    POS_tdstCompletePosition pose;
    struct tdstStandardGame_ st;
    struct tdst3dData_ data;
    tdstEngineObject obj;
    AI_tdstBrain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai[2];
    AI_tdstScriptAI table[2],*ptr[2];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar schema,*vars;
    AI_tdstDsgVarInfo info[115];
    uint32_t d[115];
    tdstState states[7];
    tdstAnim3d clips[7];
    int drawn,frame;
} Actor;
typedef struct { int id,flags,interaction,priority; const char *family,*model; } OsoEntity;
typedef struct { unsigned long tick,epoch; int seat; } OsoGuestSwitch;
static SO world,idle,*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&idle;
static struct { SO *g_hMainActor,*g_hNextMainActor; int eEngineMode,xDemoMode; char szLevelName[24]; } engine;
static Actor a[6],hero[4];
static AI_tdstComport hero_i[46],hero_r[16],actions[6][6];
static AI_tdstTreeInterpret root;
static Node contact[85],count1[21],count2[15],missing[14],gate[99],prison[25],
            hit[19],remove_strip[38],fade[11],poll[9],opening[16];
static int roster=15,dead,fresh,oso_new_deaths,guest,paused,reconnect,tries,winner,draws,staged;
static uint64_t lease[]={1,2,3,UINT64_C(0x100000004)};
static unsigned long tick=44,epoch=7;
static const char line[]="WORLD";
static float center[4],local_y[4];
static OsoEntity rows[6];
#define g_stEngineStructure engine
#define E_EM_ModePlaying 1
#define oso_seat() guest
#define oso_combat_roster() roster
#define oso_active_roster() roster
#define oso_dead_mask() dead
#define oso_fresh_clones() fresh
#define oso_owner_id(i) ((i)+41)
#define oso_actor_generation(i) lease[(i)-1]
#define oso_living_hero(h,b) (!(dead&(b)))
#define oso_shell_staged(h) (staged && (h)==&hero[staged-1].so)
#define oso_ski_staged(h) 0
#define oso_mine_staged(h) 0
#define oso_razor_recovery_staged(h) 0
#define oso_impact_online() 1
#define oso_party_paused() paused
#define oso_team_wipe() 0
#define oso_scene_active() 0
#define oso_reconnecting() reconnect
#undef GAM_g_bEngineFrozen
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
static unsigned long oso_snapshot_tick(void) { return tick; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
#define oso_level() "Ile_10"
static const char *oso_world_line(void) { return line; }
#define getenv(key) "4"
#define fn_h_StandardGameGetSuperObject(s) ((s)->h_SuperObject)
#define fn_ucStandardGameGetTooFarLimit(s) ((s)->ucTooFarLimit)
#define PLA_fn_vInitAllChildInHeapNewAnim(s,c,f) assert((f)<(c)->uwNumberOfFrames)
#define PLA_fn_vDoFrame(c,f,s) draw((Actor *)(s),(c),(f))
#define fn_p_stIntelligenceEvalTreeEngine simulate
static void draw(Actor *h,tdstAnim3d *c,int frame)
{
    h->drawn=c->uwNumOfA3dGENERAL;
    h->frame=frame;
    ++draws;
}
static SO *oso_player_actor(unsigned seat) { return &hero[seat-1].so; }
static void simulate(SO *,Node *,AI_tdstGetSetParam *);
static void oso_type_label(char *,long,int);
#include "island_deps.inc"
#include "oso_island.h"

static void *oso_teensie_running,*oso_whale_running;
#define oso_ai_watch 0
#define oso_ai_observe(a,b,c,d) ((void)0)
#define oso_whale_main(a,b) NULL
#define oso_teensie_ref(a,b) NULL
#define g_ucNRule 1
void oso_air_main(void *s,void *n,void *h) { (void)s; (void)n; (void)h; assert(0); }
AI_tdp_fn_p_stKeyWordFunctionPtr fn_p_fn_pGetKeyWordFunctionPtr(enum tdeKeyWordId_ id)
{ assert(id==eKeyWord_MainActor); return NULL; }
#include "island_keyword.inc"
static tdstEngineObject *recipient(SO *s,Node *n)
{
    AI_tdstGetSetParam v;
    assert(fn_p_stEvalKeyWord(s,n,&v)==n+1 && M_GetSetParam_Type(&v)==E_vt_Perso);
    return M_GetSetParam_p_stEngineObjValue(&v);
}

static void check_zoom(float expected)
{
    POS_tdstCompletePosition pose={0},*g_p_stCurrentInCamCoordsMatrix=&pose;
    SO *_hSprObj=&a[4].so,child={0},*hChild;
    int i,seen=0;
    _hSprObj->hFirstElementDyn=&child;
    _hSprObj->lNumberOfElementsDyn=1;
#define HIE_fn_ulGetSuperObjectType(c) ((c)->ulTypeOfLinkedObject)
#define POS_fn_vSetScaleMatrix(c,x,y,z) do { assert((x)->xX==(y)->xY && (y)->xY==(z)->xZ); \
    (c)->stTranslationVector.xX=(x)->xX; } while (0)
#define HIE_fn_vSendCharacterModulesToViewPort(v,c,m) do { \
    assert((c)==&child && pose.stTranslationVector.xX==expected); ++seen; } while (0)
#include "island_draw.inc"
    assert(seen==1 && !pose.stTranslationVector.xX);
    _hSprObj->hFirstElementDyn=NULL;
    _hSprObj->lNumberOfElementsDyn=0;
}

static void oso_type_label(char *s,long n,int model)
{
    for (int i=0;i<6;i++) if (n==(model ? oso_island_sites[i].model : oso_island_sites[i].family)) {
        strcpy(s,model ? oso_island_sites[i].name : oso_island_sites[i].group);
        return;
    }
    strcpy(s,"_");
}

static void setup_actor(Actor *h,int i,int count)
{
    h->so.ulTypeOfLinkedObject=HIE_C_ulActor;
    h->so.hLinkedObject.p_Void=&h->obj;
    h->so.hFatherDyn=&world;
    h->so.hGlobalMatrix=&h->pose;
    h->st.h_SuperObject=&h->so;
    h->st.ucHitPoints=10;
    h->st.ucMiscFlags=14;
    h->st.ucTooFarLimit=15;
    h->st.eInitFlagWhenOutOfZone=OI_NeverBackWhenTaken;
    h->st.eInitFlagWhenDeadOrTaken=OI_WhenMapJustLoaded;
    h->obj.h_StandardGame=&h->st;
    h->obj.h_3dData=&h->data;
    h->obj.h_Brain=&h->brain;
    h->brain.p_stMind=&h->mind;
    h->mind.p_stAIModel=(void *)hero_i;
    h->mind.p_stIntelligence=h->ai;
    h->mind.p_stReflex=h->ai+1;
    h->mind.p_stDsgMem=&h->mem;
    h->mem.p_cDsgMemBuffer=(char *)h->d;
    h->mem.p_p_stDsgVar=i<0 ? &hero->vars : &h->vars;
    h->vars=&h->schema;
    h->schema.p_stDsgVarInfo=h->info;
    h->schema.ucNbDsgVar=(unsigned char)count;
    h->schema.ulSize=sizeof h->d;
    for (int j=0;j<count;j++) h->info[j].ulOffsetInDsgMem=4*j;
    for (int j=0;j<2;j++) {
        h->ai[j].p_p_stScriptAI=h->ptr+j;
        h->ptr[j]=h->table+j;
        h->table[j].ulNbComport=i<0 ? (j ? 16 : 46) : 6;
        h->table[j].p_stComport=i<0 ? (j ? hero_r : hero_i) : actions[i];
    }
    if (i<0) {
        h->info[9].eDsgVarTypeId=h->info[80].eDsgVarTypeId=2;
        h->info[59].eDsgVarTypeId=9;
        return;
    }
    h->ai->p_stCurrentComport=actions[i]+(i<2 || i==3 ? 2 : 1);
    h->so.hNextBrotherDyn=i<5 ? &h[1].so : NULL;
    h->st.otObjectPersonalType=oso_island_sites[i].id-1;
    h->st.otObjectFamilyType=oso_island_sites[i].family;
    h->st.otObjectModelType=oso_island_sites[i].model;
    h->data.ulNumberOfChannels=oso_island_sites[i].channels;
    h->data.h_InitialState=h->data.h_CurrentState=h->states;
    h->data.stFrame3d.p_stArrayOfElts3d=(void *)h;
    h->data.h_CurrentObjectsTable=h->data.h_InitialObjectsTable=(void *)h;
    h->data.wSizeOfArrayOfElts3d=12;
    for (int j=0;j<7;j++) {
        tdstState *next=j<6 ? h->states+j+1 : NULL;
        memcpy(h->states+j,&next,sizeof next);
        h->states[j].p_stAnim=h->clips+j;
    }
}

static void clip(int i,int slot,int num,int frames)
{
    a[i].clips[slot].uwNumOfA3dGENERAL=(unsigned short)num;
    a[i].clips[slot].uwNumberOfFrames=(unsigned short)frames;
}

static void setup(void)
{
    static int counts[]={7,7,13,7,2,1};
    memset(a,0,sizeof a);
    memset(hero,0,sizeof hero);
    strcpy(engine.szLevelName,"Ile_10");
    engine.eEngineMode=E_EM_ModePlaying;
    engine.g_hMainActor=&hero[0].so;
    world.hFirstElementDyn=&a->so;
    idle.hFirstElementDyn=NULL;
    guest=dead=fresh=paused=reconnect=tries=winner=draws=staged=0;
    roster=15;
    for (int j=0;j<4;j++) {
        setup_actor(hero+j,-1,115);
        center[j]=20;
        local_y[j]=0;
    }
    for (int i=0;i<6;i++) setup_actor(a+i,i,counts[i]);
    root.p_stNodeInterpret=contact;
    for (int i=0;i<2;i++) {
        actions[i][2].p_stRules=&root;
        actions[i][2].ucNbRules=1;
        a[i].info[0].eDsgVarTypeId=a[i].info[1].eDsgVarTypeId=5;
        a[i].info[3].eDsgVarTypeId=7;
        a[i].info[4].eDsgVarTypeId=a[i].info[5].eDsgVarTypeId=9;
        a[i].d[0]=a[i].d[2]=1;
        a[i].d[3]=0x40400000;
        a[i].d[5]=(uint32_t)&a[i].so;
        a[2].d[i+1]=a[i].d[5];
        clip(i,5,355,1); clip(i,6,354,3);
    }
    for (int i=0;i<7;i++) a[2].info[i].eDsgVarTypeId=9;
    for (int i=9;i<=12;i++) a[2].info[i].eDsgVarTypeId=2;
    a[2].d[8]=1; a[2].d[9]=a[2].d[12]=2;
    a[3].info[0].eDsgVarTypeId=a[3].info[6].eDsgVarTypeId=5;
    a[3].info[2].eDsgVarTypeId=9;
    a[3].d[2]=(uint32_t)&a[2].so;
    a[3].d[0]=300; a[3].d[3]=a[3].d[6]=1;
    a[4].info[1].eDsgVarTypeId=7; a[4].d[1]=0x3f800000;
    a[5].info[0].eDsgVarTypeId=9; a[5].d[0]=(uint32_t)&a[4].so;
    clip(3,0,346,1); clip(3,3,348,1); clip(3,5,349,20);
    clip(4,0,363,1);
    clip(5,0,361,1); clip(5,1,362,23);
}

/* PC I3 boundary: supply center and Ultra distance results per seat. */
static void simulate(SO *s,Node *n,AI_tdstGetSetParam *v)
{
    Actor *h=(Actor *)s;
    int side=!!(h->st.ulCustomBits&GAM_C_CustBitAIUser4);
    int j=side ? 8 : 51;
    tdstEngineObject *obj=recipient(s,n+j);
    float limit;
    int k=0;
    while (k<4 && obj!=&hero[k].obj) ++k;
    assert(k<4 && n==contact && !oso_island_main(&a[2].so,n+j) && !oso_island_main(s,n+14));
    assert(n[j-1].uParam.lValue==10 && n[j-2].uParam.lValue==6);
    if (side) assert(recipient(s,n+12)==obj && n[13].uParam.lValue==5);
    memcpy(&limit,h->d+n[j+1].uParam.lValue,4);
    ++tries;
    if (center[k]<limit && (!side || local_y[k]<n[15].uParam.xValue)) {
        int base=side ? 25 : 62;
        h->st.ulCustomBits|=1ul<<(n[base+1].uParam.lValue-1);
        h->d[n[base+17].uParam.lValue]=n[base+18].uParam.lValue;
        h->st.ulCustomBits|=1ul<<(n[base+20].uParam.lValue-1);
        winner=k+1;
    }
    M_Full_GetSetParam_ActionReturn(v,C_TREE_FINISHED);
}

static int test(int i)
{
    AI_tdstGetSetParam v;
    int result=oso_island_rule(&a[i].so,a[i].ai,contact,&v,1);
    assert(!oso_island_running && !oso_island_main(&a[i].so,contact+8));
    return result;
}

/* Supply the two native link polls, ordinary valid-input branch and
 * strict elapsed-time edge. No adapter API is called to set a signal. */
static void poll_prison(int ms)
{
    uint32_t *d=a[2].d;
    d[10]=d[11]=0;
    for (int i=0;i<2;i++) {
        Node *n=i ? count2 : count1+6;
        SO *s=(SO *)d[n[2].uParam.lValue];
        d[n[5].uParam.lValue]++;
        if (oso_bast10_bit(s)) d[n[13].uParam.lValue]++;
    }
    d[10]+=d[missing[3].uParam.lValue]-d[missing[4].uParam.lValue];
    if (d[11] && d[gate[10].uParam.lValue]>=d[gate[11].uParam.lValue])
        a[2].st.ulCustomBits|=(1ul<<(gate[23].uParam.lValue-1))|GAM_C_CustBitNoAI;
    if (ms>(int)a[3].d[prison[4].uParam.lValue] && oso_bast10_bit(&a[2].so)) {
        a[3].ai->p_stCurrentComport=actions[3]+3;
        a[3].data.h_CurrentState=a[3].states+5;
    }
}

static void publish(void)
{
    guest=0;
    for (int i=0;i<6;i++)
        rows[i]=(OsoEntity){oso_island_sites[i].id,a[i].st.ucMiscFlags,0,0,
                           oso_island_sites[i].group,oso_island_sites[i].name};
    oso_island_world(rows,6,tick,NULL);
}

static void apply(int count)
{
    guest=3;
    oso_island_world(rows,count,tick,line);
}

static void passage_cases(void)
{
    for (int seat=1;seat<=4;seat++) {
        setup();
        oso_island_reset();
        ++tick;
        publish();
        guest=seat;
        oso_island_world(rows,6,tick,line);
        assert(!oso_island_passage(&a[4].so) && !oso_island_passage(&a[5].so));
        ++tick;
        rows[4].interaction=IS_OPEN;
        rows[4].flags=11;
        rows[5].interaction=IS_EARLY;
        oso_island_world(rows,5,tick,line);
        assert(!oso_island_passage(&a[4].so));
        rows[4].flags=10;
        oso_island_world(rows,6,tick,line);
        assert(!oso_island_passage(&a[4].so));
        rows[4].flags=11;
        oso_island_world(rows,6,tick,line);
        assert(oso_island_passage(&a[4].so) && !oso_island_passage(&a[5].so));
        rows[5].interaction=IS_OPEN;
        rows[5].flags=43;
        oso_island_world(rows,6,tick,line);
        assert(!oso_island_passage(&a[5].so)); /* conflicting repeat */
        ++tick;
        oso_island_world(rows,6,tick,line);
        for (int i=0;i<6;i++) assert(!!oso_island_passage(&a[i].so)==(i>=4));
        assert(!oso_island_passage(NULL));
        for (int i=4;i<6;i++) {
            Actor copy=a[i];
            copy.so.hLinkedObject.p_Void=&copy.obj;
            copy.obj.h_StandardGame=&copy.st;
            copy.st.h_SuperObject=&copy.so;
            assert(oso_island_id(&copy.so) && !oso_island_passage(&copy.so));
            a[i].so.hFatherDyn=&idle;
            assert(!oso_island_passage(&a[i].so));
            a[i].so.hFatherDyn=&world;
            assert(a[i].st.ucMiscFlags==14 && !a[i].st.ulCustomBits);
        }
        --tick; assert(!oso_island_passage(&a[5].so)); ++tick;
        guest=0; assert(!oso_island_passage(&a[5].so));
        guest=seat%4+1; assert(!oso_island_passage(&a[5].so)); guest=seat;
        reconnect=1; assert(!oso_island_passage(&a[5].so)); reconnect=0;
        ++epoch; assert(!oso_island_passage(&a[5].so));
        oso_island_world(rows,6,tick,line);
        assert(oso_island_passage(&a[4].so) && oso_island_passage(&a[5].so));
        ++tick;
        rows[4].interaction=rows[5].interaction=IS_CLOSED;
        rows[4].flags=rows[5].flags=14;
        oso_island_world(rows,6,tick,line);
        assert(!oso_island_passage(&a[4].so) && !oso_island_passage(&a[5].so));
        oso_island_reset();
    }
}

int main(void)
{
    FILE *f=fopen("island_nodes.bin","rb");
    assert(f && sizeof(Node)==8 && sizeof(void *)==4);
#define READ(arr) assert(fread(arr,1,sizeof arr,f)==sizeof arr)
    READ(contact); READ(count1); READ(count2); READ(missing); READ(gate); READ(prison);
    READ(hit); READ(remove_strip); READ(fade); READ(poll); READ(opening);
    assert(fgetc(f)==EOF);
    fclose(f);
    for (int i=0;i<4;i++) {
        setup();
        roster=1<<i;
        center[i]=3;
        assert(test(0)==1 && !winner);
        center[i]=2.999f;
        assert(test(0)==1 && winner==i+1 && test(0)<0);
    }
    setup();
    a[0].st.ucMiscFlags|=GAM_C_TooFar;
    hero[1].pose.stTranslationVector.xX=15;
    roster=2;
    assert(!oso_island_due(&a[0].so));
    hero[1].pose.stTranslationVector.xX=14;
    assert(oso_island_due(&a[0].so) && (a[0].st.ucMiscFlags&GAM_C_TooFar));
    fresh=2; assert(test(0)<0 && !tries); fresh=0;
    staged=2; assert(test(0)<0 && !tries); staged=0;
    dead=2; assert(test(0)<0 && !tries); dead=0;
    paused=1; assert(test(0)<0 && !tries); paused=0;
    lease[1]=0; assert(test(0)<0 && !tries); lease[1]=2;
    a[2].d[2]=a[2].d[1]; assert(test(0)<0); a[2].d[2]=(uint32_t)&a[1].so;
    a[2].d[9]=1; assert(test(0)<0); a[2].d[9]=2;
    contact[51].uParam.lValue++; assert(test(0)<0); contact[51].uParam.lValue--;
    a[0].st.ulCustomBits|=GAM_C_CustBitAIUser4;
    roster=15; dead=1; center[0]=center[1]=1; local_y[0]=-1;
    local_y[2]=-1;
    assert(test(0)==1 && !winner && tries==3); /* no mixing center and side */
    center[2]=2; center[3]=1; local_y[3]=-1;
    assert(test(0)==1 && winner==3 && tries==5 && test(0)<0);
    poll_prison(500); poll_prison(501);
    publish();
    assert(rows[0].interaction==15 && rows[1].interaction==5 && rows[2].interaction==5 &&
           rows[3].interaction==5 && rows[5].interaction==5);
    roster=8; assert(test(1)==1 && winner==4);
    poll_prison(300); publish();
    assert(rows[2].interaction==15 && rows[3].interaction==5);
    a[2].d[10]=1; publish(); assert(!rows[2].interaction); a[2].d[10]=2;
    poll_prison(301); publish(); assert(rows[3].interaction==7);
    apply(6); assert(a[3].drawn==349 && a[3].frame==5);
    ++tick; a[3].data.uwCurrentFrame=11; publish(); assert(rows[3].interaction==13);
    apply(6); assert(a[3].drawn==349 && a[3].frame==15);
    ++tick;
    a[3].data.h_CurrentState=a[3].states+3; publish(); assert(rows[3].interaction==15);
    /* No generic switch privileges on #38. Supply real I2 mask, I3
     * shrink/retire and #37's independent 1000ms schedule outcomes. */
    assert(test(4)==0 && !oso_island_due(&a[4].so) && hit[1].uParam.lValue==66);
    a[4].st.ulCustomBits=hit[7].uParam.lValue;
    publish(); assert(rows[4].interaction==7 && rows[5].interaction==5);
    apply(6); check_zoom(0.6f); guest=0;
    assert(a[4].st.ulCustomBits&(1ul<<(poll[4].uParam.lValue-1)));
    a[5].ai->p_stCurrentComport=actions[5]+2;
    a[5].data.h_CurrentState=a[5].states+1;
    assert(oso_island_motion(&a[5].so) && opening[3].uParam.lValue==1000);
    float scale=1;
    for (int i=0;i<4;i++) {
        assert(scale>=remove_strip[3].uParam.xValue);
        scale*=fade[2].uParam.xValue;
        memcpy(&a[4].d[1],&scale,sizeof scale);
        ++tick; publish(); apply(6);
        check_zoom(i<2 ? 0.6f : 0.216f);
    }
    assert(scale<remove_strip[3].uParam.xValue && remove_strip[35].uParam.lValue==139);
    ++tick; a[4].st.ucMiscFlags=11; publish();
    assert(rows[4].interaction==15 && rows[5].interaction==7);
    setup(); apply(6);
    assert(a[0].drawn==354 && a[1].drawn==354 && a[3].drawn==348 && a[5].drawn==362 &&
           oso_island_hide(&a[4].so) && !oso_island_hide(&a[5].so) && !a[0].d[6] &&
           !a[2].st.ulCustomBits && !oso_island_due(&a[0].so) && !test(0));
    draws=0;
    rows[5].interaction=13; apply(6); assert(draws==3 && a[5].frame==5);
    draws=0;
    ++tick; rows[1].interaction=5; rows[5].interaction=15;
    apply(6); assert(!draws && !oso_island_hide(&a[5].so));
    rows[1].interaction=15; rows[5].flags=11;
    a[3].clips[3].uwNumOfA3dGENERAL++; apply(5); assert(!draws);
    a[3].clips[3].uwNumOfA3dGENERAL--;
    reconnect=1; apply(6); assert(!draws); reconnect=0;
    apply(6); assert(draws==3 && oso_island_hide(&a[5].so));
    tick-=2; rows[5].flags=14; rows[5].interaction=5; rows[4].flags=14; rows[4].interaction=5;
    apply(6); assert(oso_island_hide(&a[5].so) && draws==3);
    ++epoch; assert(!oso_island_owns(&a[5].so));
    apply(6); assert(!oso_island_hide(&a[5].so) && a[5].drawn==361 && a[4].drawn==363);
    ++tick;
    a[3].so.hNextBrotherDyn=NULL;
    idle.hFirstElementDyn=&a[4].so;
    for (int i=4;i<6;i++) {
        a[i].so.hFatherDyn=&idle;
        a[i].st.ucMiscFlags=10;
    }
    publish(); assert(rows[4].interaction==5 && rows[5].interaction==5);
    a[4].st.ucMiscFlags=a[5].st.ucMiscFlags=11;
    publish(); assert(rows[4].interaction==15 && rows[5].interaction==15);
    setup(); apply(6);
    assert(oso_island_hide(&a[4].so) && oso_island_hide(&a[5].so) && !a[5].drawn);
    ++tick; rows[1].model="OLD_porte"; draws=0;
    apply(6); assert(!draws);
    oso_island_reset(); assert(!oso_island_owns(&a[0].so));
    strcpy(engine.szLevelName,"Bast_10"); assert(!oso_island_id(&a[0].so));
    passage_cases();
    puts("PASS Ile_10: independent strip/door collision, four guest seats, rejoin and closure");
    puts("PASS island x86: scoped native contacts, controller, clocks, inner hit, guest poses and reconnect");
    return 0;
}
