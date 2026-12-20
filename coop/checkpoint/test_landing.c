/* Exercise the actual handoff decisions without a game process or a save. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { int locked, platform, hanging, swimmer; } DNM_tdstDynamics;
typedef struct { int ucHitPoints,ucHitPointsMax; } Standard,*MS_tdxHandleToStandardGame;
typedef struct { MTH3D_tdstVector stMinMaxPoints[2]; int is_virtual; } Sector,*SECT_tdxHandleOfSectorObject;
typedef struct Hero {
    void *hFatherDyn;
    MTH3D_tdstVector *hGlobalMatrix;
    Standard st;
    DNM_tdstDynamics dyn;
    int busy,superimposed;
    struct Hero *hLastElementDyn;
    Sector box;
} HIE_tdstSuperObject;
typedef struct { unsigned long tick; MTH3D_tdstVector pos; void *sector; } OsoStand;
static int root,blocked,dead,unsafe,wrong,placed,bast;
static HIE_tdstSuperObject sector,other,fallback,father,*SECT_hFatherSector=&father;
static unsigned long oso_sim;
static unsigned cell,active;
static unsigned long owner[4];
static unsigned input[4],learn_mask;
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static unsigned oso_actor_keys(int seat) { return input[seat-1]; }
static HIE_tdstSuperObject hero[4], *party[4];
static struct { char szLevelName[16]; HIE_tdstSuperObject *g_hMainActor; }
    g_stEngineStructure={"Rhop_10",hero};
static MTH3D_tdstVector spawn={93,61,23}, point={-5,6,9}, pos[4];
static OsoStand oso_stands[4][90];
#define gp_stDynamicWorld (&root)
#define oso_std(h) (&(h)->st)
#define oso_life_dyn(h) (&(h)->dyn)
#define HIE_fn_SO_bIsSuperimposed(h) ((h)->superimposed)
#define DNM_M_bDynamicsIsLockPlatform(d) ((d)->locked)
#define DNM_M_bDynamicsIsComplexSize(d) 1
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->platform)
#define DNM_M_bDynamicsIsHanging(d) ((d)->hanging)
#define DNM_M_bDynamicsIsSwim(d) ((d)->swimmer)
#define oso_cp_host() 1
#define oso_cp_valid(v) 1
static HIE_tdstSuperObject *oso_player_actor(unsigned n) { return party[n-1]; }
static unsigned oso_active_roster(void) { return active; }
#define POS_fn_p_stGetTranslationVector(m) (m)
#define HIE_fn_hGetSuperObjectGlobalMatrix(h) ((h)->hGlobalMatrix)
#define oso_scene_active() blocked
#define oso_scripted_entry() 0
#define oso_encounter_kind() 0
#define oso_dead_mask() dead
#define oso_life_wiped() 0
#define oso_reflex(h,n) ((n)==4)
#define oso_last_support(n,s) (!unsafe)
#define MTH_C_Inv5 0.2f
#define HIE_fn_hGetSuperObjectObject(h) (&(h)->box)
#define SECT_fn_bIsThisSectorVirtual(h) ((h)->box.is_virtual)
static int SECT_fn_bIsInBorderBox(MTH3D_tdstVector *p,Sector *s)
{
    MTH3D_tdstVector *a=s->stMinMaxPoints,*b=a+1;
    return p->xX>=a->xX && p->xX<=b->xX && p->xY>=a->xY && p->xY<=b->xY &&
           p->xZ>=a->xZ && p->xZ<=b->xZ;
}
static HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *r,MTH3D_tdstVector *p)
{
    assert(r==&father);
    if (bast && !SECT_fn_bIsInBorderBox(p,&sector.box)) return &fallback;
    return wrong ? &other : &sector;
}
#ifndef _WIN32
#define _stricmp strcmp
#endif

int oso_has_interaction(void *h) { return ((HIE_tdstSuperObject *)h)->busy; }
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==35);
    *value=cell;
    return 1;
}
static int oso_life_floor(HIE_tdstSuperObject *h,OsoStand *s)
{
    s->tick=oso_sim;
    s->pos=*h->hGlobalMatrix;
    s->sector=&sector;
    return 1;
}
static int oso_return_to_support(HIE_tdstSuperObject *h,OsoStand *s)
{
    assert(h!=hero && s->tick==oso_sim && s->sector==&sector);
    *h->hGlobalMatrix=s->pos;
    placed++;
    return 1;
}
static void oso_cp_log(const char *event,const char *row,const char *mode)
{
    if (!strcmp(mode,"LEARN")) {
        unsigned long tick;
        assert(!strcmp(event,"LANDING") && sscanf(row,"%lu %u",&tick,&learn_mask)==2);
        assert(tick==oso_sim);
        return;
    }
    assert(!strcmp(event,"LANDING") && !strcmp(mode,"OPENING"));
    assert(!strcmp(row,"5024 3 -5 6 9"));
}
static double oso_cp_distance(MTH3D_tdstVector a,MTH3D_tdstVector b)
{
    double x=a.xX-b.xX, y=a.xY-b.xY, z=a.xZ-b.xZ;
    return x*x+y*y+z*z;
}
#include "oso_landing.h"

static void start(int preview)
{
    unsigned i;
    memset(&oso_landing,0,sizeof oso_landing);
    memset(hero,0,sizeof hero);
    placed=blocked=dead=unsafe=wrong=0;
    active=15;
    oso_sim=0;
    cell=0x00800001u;
    for (i=0;i<4;i++) {
        party[i]=&hero[i];
        hero[i].hFatherDyn=&root;
        hero[i].hGlobalMatrix=&pos[i];
        hero[i].st.ucHitPoints=11;
        hero[i].st.ucHitPointsMax=12;
        pos[i]=spawn;
    }
    oso_cp_entry_start();
    assert(oso_landing.phase==OSO_LAND_START);
    oso_landing.preview=preview;
    oso_cp_entry_edge(&other,20,16,19,0,1,20);
    oso_cp_entry_edge(hero,1,0,0,1,1,14);
    assert(oso_landing.phase==OSO_LAND_MOVIE);
}
static void learn(int skip)
{
    unsigned i,k;
    for (k=0;k<16;k++) {
        strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
        start(0);
        memset(&oso_landing,0,sizeof oso_landing);
        strcpy(g_stEngineStructure.szLevelName,"Learn_10");
        learn_mask=0;
        for (i=0;i<4;i++) { owner[i]=i+1; input[i]=0; }
        oso_cp_entry_start();
        assert(oso_landing.phase==OSO_LEARN_START);
        oso_cp_entry_edge(&other,49,20,k==1?28:29,0,1,6);
        oso_cp_entry_edge(hero,1,0,0,1,1,14);
        oso_sim=2;
        oso_cp_entry_edge(&other,49,20,29,0,6,4);
        assert(!oso_cp_learn_hold());
        blocked=1;
        assert(oso_cp_learn_hold()==(k==1 ? 0u : 14u));
        if (skip) {
            oso_sim=1470;
            oso_cp_entry_edge(&other,49,20,29,0,4,8);
            oso_cp_entry_edge(&fallback,49,20,29,0,8,2);
            assert(!oso_landing.until && oso_cp_learn_hold()==(k==1 ? 0u : 14u));
            assert(oso_cp_learn_status()==(k==1 ? -1 : 0));
        }
        blocked=0;
        oso_sim=1487;
        oso_cp_entry_edge(&other,49,20,29,0,skip ? 8 : 4,2);
        if (k!=1) assert(oso_landing.until==1587 && !oso_cp_learn_status());
        oso_cp_entry_edge(hero,1,0,0,1,14,4);
        for (i=1;i<4;i++) pos[i].xZ-=21;
        pos[0]=point;
        if (k==2) input[1]=1;
        if (k==3) owner[2]=9;
        if (k==4) pos[3].xX+=4;
        if (k==5) hero[3].busy=1;
        if (k==6) hero[2].dyn.platform=1;
        if (k==7) owner[0]++;
        if (k==8) dead=1;
        if (k==9) party[1]=NULL;
        if (k==14) {
            /* traversal-0gvvqmad. All clones settle vertically with
               a tiny horizontal correction before steering resumes. */
            for (i=1;i<4;i++) {
                pos[i].xX+=.01275f;
                pos[i].xY-=.01416f;
            }
        }
        if (k==15) pos[3].xX+=.18f;
        if (k==0 || k==14) assert(oso_cp_learn_hold()==14);
        if (k==3 || k==6) assert(oso_cp_learn_hold()==10);
        if (k==4 || k==5 || k==15) assert(oso_cp_learn_hold()==6);
        if (k==7 || k==8) assert(!oso_cp_learn_hold());
        if (k==9) assert(oso_cp_learn_hold()==12);
        oso_cp_gather_opening(party,pos);
        assert(!placed);
        input[1]=0; owner[2]=3; pos[3].xX=spawn.xX;
        hero[3].busy=0; hero[2].dyn.platform=0; owner[0]=1; dead=0; party[1]=hero+1;
        oso_sim=1494;
        oso_cp_entry_edge(hero,1,0,0,1,4,3);
        oso_sim=1520;
        if (k!=10) oso_cp_entry_edge(hero,1,0,0,1,3,1);
        oso_cp_entry_edge(hero,1,0,0,1,1,4);
        blocked=1;
        oso_cp_gather_opening(party,pos);
        assert(!placed);
        blocked=0; unsafe=1;
        if (k==14) {
            unsigned held[4]={1,1,5,9};
            for (oso_sim=1521;oso_sim<=1535;++oso_sim) {
                unsigned waiting=oso_cp_learn_hold();
                assert(waiting==14);
                for (i=0;i<4;i++) input[i]=(waiting&(1u<<i)) ? 0 : held[i];
                oso_cp_gather_opening(party,pos);
                assert(!placed && input[0]==1);
            }
        }
        oso_cp_gather_opening(party,pos);
        assert(!placed);
        unsafe=0;
        if (k==11) wrong=1;
        if (k==12) pos[0]=spawn;
        oso_sim=k==13?1588:k==14?1536:1534;
        if (k==13) assert(!oso_cp_learn_hold());
        oso_cp_gather_opening(party,pos);
        if (k==0 || k==14) assert(learn_mask==15 && placed==3);
        else if (k==2 || k==9) assert(learn_mask==13 && placed==2);
        else if (k==3 || k==6) assert(learn_mask==11 && placed==2);
        else if (k==4 || k==5 || k==15) assert(learn_mask==7 && placed==2);
        else assert(!learn_mask && !placed);
        for (i=1;i<4;i++)
            assert((!oso_cp_distance(pos[i],point))==!!(learn_mask&(1u<<i)) && hero[i].st.ucHitPoints==11);
        i=placed;
        /* Wrong sector or P1 still at spawn must wait for safe support
           until the original release deadline, then relinquish input. */
        assert(oso_cp_learn_hold()==((k==11 || k==12) ? 14u : 0u));
        if (k==11 || k==12) oso_sim=1588;
        oso_cp_gather_opening(party,pos);
        assert(!oso_cp_learn_hold());
        assert(placed==(int)i);
    }
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
}

static void ly_floor(void)
{
    MTH3D_tdstVector feet={91.5566406f,-85.3886185f,-16.5241623f},query;
    OsoStand samples[4];
    int supported[4]={1,1,1,1};
    int i;
    start(0);
    oso_sim=10020;
    bast=1;
    father.hLastElementDyn=&fallback;
    fallback.box.is_virtual=1;
    sector.box.stMinMaxPoints[0]=(MTH3D_tdstVector){77.507f,-90.907f,-16.524f};
    sector.box.stMinMaxPoints[1]=(MTH3D_tdstVector){110.475f,-79.751f,.17f};
    for (i=0;i<4;i++) {
        pos[i]=feet;
        if (i<2) pos[i].xZ+=1;
        oso_life_floor(hero+i,samples+i);
    }
    assert(!oso_cp_party_ready(party,samples,supported,active)); /* other map */
    strcpy(g_stEngineStructure.szLevelName,"Bast_22");
    assert(SECT_fn_hResearchInWhatSectorIAm(&father,&feet)==&fallback);
    assert(oso_cp_party_ready(party,samples,supported,active));
    assert(oso_cp_floor_sector(samples[2].pos,&query)==&sector);
    assert(query.xX==feet.xX && query.xY==feet.xY && query.xZ==feet.xZ+MTH_C_Inv5);
    assert(!memcmp(&feet,&samples[2].pos,sizeof feet) && !memcmp(&feet,&pos[2],sizeof feet));
    samples[3].sector=&other;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    samples[3].sector=&sector;
    supported[2]=0;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    supported[2]=1;
    hero[2].dyn.locked=1;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    hero[2].dyn.locked=0;
    unsafe=1;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    unsafe=0;
    fallback.box.is_virtual=0;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    fallback.box.is_virtual=1;
    sector.box.is_virtual=1;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    sector.box.is_virtual=0;
    samples[2].pos.xZ-=.001f;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    assert(oso_cp_floor_sector(samples[2].pos,&query)==&fallback && query.xZ==samples[2].pos.xZ);
    samples[2].pos=feet;
    samples[2].pos.xX=77.506f;
    assert(!oso_cp_party_ready(party,samples,supported,active));
    bast=0;
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
}

int main(void)
{
    OsoStand s;
    MTH3D_tdstVector pair[2];
    unsigned i;
    ly_floor();
    learn(0);
    learn(1);
    start(1);
    {
        OsoStand samples[4];
        int supported[4]={1,1,1,1};
        for (i=0;i<4;i++) oso_life_floor(hero+i,samples+i);
        for (active=1;active<=15;active++) {
            assert(oso_cp_party_ready(party,samples,supported,active));
            for (i=0;i<4;i++) {
                int absent=!(active & (1u<<i));
                supported[i]=0; assert(oso_cp_party_ready(party,samples,supported,active)==absent);
                supported[i]=1;
                hero[i].dyn.platform=1; assert(oso_cp_party_ready(party,samples,supported,active)==absent);
                hero[i].dyn.platform=0;
                hero[i].busy=1; assert(oso_cp_party_ready(party,samples,supported,active)==absent);
                hero[i].busy=0;
            }
        }
        active=15;
        blocked=1; assert(!oso_cp_party_ready(party,samples,supported,active)); blocked=0;
        unsafe=1; assert(!oso_cp_party_ready(party,samples,supported,active)); unsafe=0;
        wrong=1; assert(!oso_cp_party_ready(party,samples,supported,active)); wrong=0;
        dead=1; assert(!oso_cp_party_ready(party,samples,supported,active)); dead=0;
        party[3]=hero; assert(!oso_cp_party_ready(party,samples,supported,active)); party[3]=hero+3;
        assert(!oso_cp_party_ready(party,samples,supported,7));
        ++samples[0].tick; assert(!oso_cp_party_ready(party,samples,supported,active));
    }
    assert(oso_cp_spawn_row("CP1 Rhop_10",pos));
    assert(!oso_cp_spawn_row("CP2 Rhop_10",pos));
    pos[1].xZ--;
    assert(!oso_cp_spawn_row("CP1 Rhop_10",pos));
    oso_sim=6;
    oso_cp_entry_edge(hero,1,0,0,1,14,3);
    oso_sim=13;
    oso_cp_entry_edge(&other,20,16,19,0,20,17);
    pos[0]=point;
    assert(!oso_cp_confirm_landing(hero,&s));
    oso_sim=20;
    oso_cp_entry_edge(hero,1,0,0,1,3,1);
    oso_cp_entry_edge(hero,1,0,0,1,1,4);
    oso_sim=32;
    assert(oso_cp_confirm_landing(hero,&s));
    oso_cp_gather_opening(party,pos);
    assert(!placed); /* Preview must wait for revalidation of the full pair. */
    blocked=1; assert(!oso_cp_confirm_landing(hero,&s)); blocked=0;
    unsafe=1; assert(!oso_cp_confirm_landing(hero,&s)); unsafe=0;
    wrong=1; assert(!oso_cp_confirm_landing(hero,&s)); wrong=0;
    dead=2; assert(!oso_cp_confirm_landing(hero,&s)); dead=0;
    hero[0].dyn.locked=1; assert(!oso_cp_confirm_landing(hero,&s)); hero[0].dyn.locked=0;
    hero[0].busy=1; assert(!oso_cp_confirm_landing(hero,&s)); hero[0].busy=0;
    pos[0]=spawn; pos[0].xZ-=7; assert(!oso_cp_confirm_landing(hero,&s)); pos[0]=point;
    cell=1; assert(!oso_cp_confirm_landing(hero,&s)); cell=1u<<23;
    oso_sim=74;
    assert(!oso_cp_confirm_landing(hero,&s));
    start(1);
    oso_cp_entry_edge(hero,1,0,0,1,14,4);
    assert(oso_landing.phase==OSO_LAND_OFF);
    start(0);
    oso_sim=5006;
    oso_cp_entry_edge(hero,1,0,0,1,14,4);
    oso_sim=5011;
    oso_cp_entry_edge(&other,20,16,19,0,20,17);
    oso_sim=5024;
    pos[0]=point;
    pos[1].xZ-=7;
    hero[2].dyn.platform=1;
    pos[3].xX+=10;
    oso_cp_gather_opening(party,pos);
    assert(placed==1 && !oso_cp_distance(pos[1],point) && hero[1].st.ucHitPoints==11);
    hero[2].dyn.platform=0;
    oso_cp_gather_opening(party,pos);
    assert(placed==1 && !oso_cp_distance(pos[2],spawn));
    start(0);
    pair[0]=pair[1]=point;
    active=2;
    assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679"));
    party[0]=NULL;
    assert(oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679")==&hero[0].st);
    assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679x"));
    assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5050"));
    assert(!oso_cp_observer_registration("CP2 Rhop_10",pair,5050,"5679"));
    for (active=0;active<16;active++) {
        MS_tdxHandleToStandardGame expected=(active && !(active&1u)) ? &hero[0].st : NULL;
        for (i=1;i<4;i++) party[i]=(active & (1u<<i)) ? hero+i : NULL;
        assert(oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679")==expected);
    }
    active=14;
    party[3]=NULL; assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679"));
    party[3]=party[1]; assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679"));
    active=2;
    party[1]=hero; assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679"));
    party[1]=hero+1;
    pair[1]=spawn;
    assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679"));
    pair[0]=pair[1];
    assert(!oso_cp_observer_registration("CP1 Rhop_10",pair,5050,"5679"));
    puts("PASS Rhop intro, skipped opening, support guards and one-shot party landing");
    return 0;
}
