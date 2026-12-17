/* Exercise the actual secondary-sector decision without a renderer or a map. */
#define OSO_TEST_GATE
#include <math.h>
#define MTH_fn_fSquareRootOpt sqrtf
static int grapple_identity;
#define oso_grapple_lum(so) grapple_identity
#include "test_sector_fixture.h"

static void anchor_checks(void)
{
    HIE_tdstSuperObject anchor={0}, *p=&heroes[1];
    Mind mind={1,1};
    Brain brain={&mind};
    float x=0, y=13.974f;
    Standard *s=&anchor.health;
    memcpy(g_stEngineStructure.szLevelName,"Learn_60",sizeof "Learn_60");
    g_stEngineStructure.g_hMainActor=heroes;
    active=participants=owners=leases=15;
    g_hSOCurrentMainSector=&native;
    oso_sectors=(OsoSectorSet){{&native,&remote},2};
    *p=(HIE_tdstSuperObject){0};
    p->object.h_SectInfo=anchor.object.h_SectInfo=&remote;
    p->hGlobalMatrix=&y;
    p->health.self=p;
    p->health.ucMiscFlags=14;
    p->health.ucHitPoints=12;
    anchor.object.h_Brain=&brain;
    anchor.object.h_Dynam=anchor.object.h_3dData=anchor.object.h_CollSet=1;
    anchor.hGlobalMatrix=&x;
    anchor.hFatherDyn=gp_stDynamicWorld;
    s->self=&anchor;
    s->otObjectPersonalType=41; s->otObjectFamilyType=9; s->otObjectModelType=21;
    s->platform=1; s->ucMiscFlags=14; s->ulCustomBits=0x201821;
    s->ulLastTrame=tick=9304;
    s->ucTransparencyZoneMin=40; s->ucTransparencyZoneMax=50;
    oso_running_pickup=&anchor; oso_pickup_owner=p; oso_reaction_kind=grapple_identity=1;
    Standard before=*s;
    assert(oso_sector_controller_due(&anchor));
#define REJECT(type,field,v) do { type old=(field); (field)=(v); \
    assert(!oso_sector_controller_due(&anchor)); (field)=old; assert(oso_sector_controller_due(&anchor)); \
} while (0)
    REJECT(float,y,40.f); REJECT(float,y,-41.f);
    REJECT(char,g_stEngineStructure.szLevelName[6],'4');
    REJECT(int,s->otObjectPersonalType,42); REJECT(int,s->otObjectModelType,33);
    REJECT(int,s->otObjectFamilyType,8); REJECT(int,grapple_identity,0);
    REJECT(int,s->platform,0); REJECT(int,s->ucMiscFlags,142); REJECT(int,s->ucMiscFlags,10);
    REJECT(unsigned long,s->ulLastTrame,9303); REJECT(unsigned long,s->ulCustomBits,0x201021);
    REJECT(unsigned long,s->ulCustomBits,0x211821); REJECT(int,anchor.hidden,1);
    REJECT(int,anchor.object.h_CollSet,0); REJECT(int,oso_reaction_kind,2);
    REJECT(struct Actor *,oso_running_pickup,p); REJECT(struct Actor *,oso_pickup_owner,heroes);
    REJECT(struct Actor *,p->object.h_SectInfo,&native); REJECT(int,oso_sectors.count,1);
    REJECT(int,scene,1); REJECT(int,local,2); REJECT(int,paused,1); REJECT(int,scripted,1);
    REJECT(unsigned,owners,13); REJECT(unsigned,leases,13); REJECT(unsigned,participants,13);
    REJECT(unsigned,active,13); REJECT(unsigned,host_dead,2); REJECT(unsigned,fresh,2);
    REJECT(int,p->terminal,1); REJECT(int,p->health.ucHitPoints,0);
    assert(!memcmp(s,&before,sizeof before));
    mind=(Mind){11,4}; assert(oso_sector_controller_due(&anchor));
    mind=(Mind){9,3}; s->ulCustomBits=0xa0b801;
    assert(oso_sector_controller_due(&anchor));
    REJECT(int,mind.p_stIntelligence,7); REJECT(int,mind.p_stReflex,1); REJECT(int,mind.p_stReflex,2);
    mind=(Mind){9,1}; s->ulCustomBits|=32; y=40.1f;
    assert(oso_sector_controller_due(&anchor));
    REJECT(float,y,40.f); REJECT(int,mind.p_stReflex,2); REJECT(int,mind.p_stReflex,3);
#undef REJECT
    oso_running_pickup=oso_pickup_owner=NULL; oso_reaction_kind=0;
    puts("PASS Learn_60 #42 selected guest startup, range polling and tether isolation");
}

static void guide_checks(void)
{
    HIE_tdstSuperObject guide={0};
    Mind murfy={3,2}, ray={2,4};
    Brain script={&murfy}, hero={&ray};
    memcpy(g_stEngineStructure.szLevelName,"Bast_20",sizeof "Bast_20");
    g_stEngineStructure.g_hMainActor=heroes;
    heroes[0].object.h_Brain=&hero;
    active=15;
    guide.object.h_Brain=&script;
    guide.hFatherDyn=gp_stDynamicWorld;
    guide.health.self=&guide;
    guide.health.otObjectPersonalType=114;
    guide.health.otObjectFamilyType=39;
    guide.health.otObjectModelType=58;
    guide.health.ucMiscFlags=14;
    assert(!oso_keep_bast_guide(&guide));
    ray_control=0;
    assert(oso_keep_bast_guide(&guide));
    guide.health.ucMiscFlags=10;
    assert(!oso_keep_bast_guide(&guide));
    guide.health.ucMiscFlags=46;
    assert(oso_keep_bast_guide(&guide));
    local=2;
    assert(!oso_keep_bast_guide(&guide));
    local=0;
    murfy.p_stIntelligence=4;
    assert(!oso_keep_bast_guide(&guide));
    murfy.p_stIntelligence=3;
    murfy.p_stReflex=1;
    assert(!oso_keep_bast_guide(&guide));
    murfy.p_stReflex=2;
    guide.health.otObjectPersonalType=115;
    assert(!oso_keep_bast_guide(&guide));
    guide.health.otObjectPersonalType=114;
#define GUIDE_VETO(type,field,value) do { type old=(field); (field)=(value); \
    assert(!oso_keep_bast_guide(&guide)); (field)=old; assert(oso_keep_bast_guide(&guide)); \
} while (0)
    assert(!oso_keep_bast_guide(NULL));
    GUIDE_VETO(char,g_stEngineStructure.szLevelName[6],'2');
    GUIDE_VETO(int,g_stEngineStructure.eEngineMode,0);
    GUIDE_VETO(int,online,0);
    GUIDE_VETO(int,wipe,1);
    GUIDE_VETO(unsigned,active,14);
    GUIDE_VETO(HIE_tdstSuperObject *,g_stEngineStructure.g_hMainActor,NULL);
    GUIDE_VETO(HIE_tdstSuperObject *,g_stEngineStructure.g_hMainActor,&heroes[1]);
    GUIDE_VETO(HIE_tdstSuperObject *,guide.hFatherDyn,&remote);
    GUIDE_VETO(HIE_tdstSuperObject *,gp_stDynamicWorld,NULL);
    GUIDE_VETO(HIE_tdstSuperObject *,guide.health.self,&heroes[1]);
    GUIDE_VETO(int,guide.health.otObjectFamilyType,38);
    GUIDE_VETO(int,guide.health.otObjectModelType,57);
    GUIDE_VETO(int,guide.health.ucMiscFlags,14|GAM_C_Always);
    GUIDE_VETO(int,guide.health.ucMiscFlags,14|GAM_C_DesactivateAtAll);
    GUIDE_VETO(Brain *,guide.object.h_Brain,NULL);
    GUIDE_VETO(Brain *,heroes[0].object.h_Brain,NULL);
    GUIDE_VETO(int,ray_control,-1);
#undef GUIDE_VETO
    heroes[0].object.h_Brain=NULL;
    ray_control=1;
}

static void deck_checks(void)
{
    HIE_tdstSuperObject deck={0}, upstream={0}, *p=&heroes[1];
    Mind mind={1,0};
    Brain brain={&mind};
    float x=0, y=69.99f;
    Standard *s=&deck.health;
    memcpy(g_stEngineStructure.szLevelName,"Morb_10",sizeof "Morb_10");
    g_stEngineStructure.g_hMainActor=&heroes[0];
    active=participants=owners=leases=2; /* dedicated P2, P1 absent */
    g_hSOCurrentMainSector=&native;
    *p=(HIE_tdstSuperObject){0};
    p->object.h_SectInfo=&upstream;
    p->hGlobalMatrix=&y;
    p->health.self=p;
    p->health.ucMiscFlags=14;
    p->health.ucHitPoints=12;
    deck.object.h_Brain=&brain;
    deck.object.h_Dynam=deck.object.h_3dData=1;
    deck.object.h_SectInfo=&remote;
    deck.hGlobalMatrix=&x;
    deck.hFatherDyn=gp_stDynamicWorld;
    s->self=&deck;
    s->otObjectPersonalType=s->otObjectModelType=20;
    s->otObjectFamilyType=15;
    s->platform=1;
    s->ucMiscFlags=14;
    s->ulCustomBits=0x201a03;
    s->ulLastTrame=tick=1292;
    s->ucTransparencyZoneMin=70;
    s->ucTransparencyZoneMax=80;
    assert(oso_sector_changed(&native));
    assert(!oso_morb_deck_near(&deck));
    upstream.neighbors[0]=&remote;
    Standard before=*s;
    assert(oso_morb_deck_near(&deck) && !oso_sector_controller_due(&deck));
    mind.p_stIntelligence=3;
    assert(oso_morb_deck_near(&deck));
    assert(!memcmp(s,&before,sizeof before) && !deck.hFirstElementDyn && !p->support);
#define DENY(type,field,value) do { type old=(field); (field)=(value); \
    assert(!oso_morb_deck_near(&deck)); (field)=old; assert(oso_morb_deck_near(&deck)); \
} while (0)
#define BLOCK(field,value) DENY(unsigned long,field,value)
    DENY(float,y,70); DENY(float,y,-71); y=.2f;
    BLOCK(mind.p_stIntelligence,6); BLOCK(mind.p_stReflex,1);
    BLOCK(local,2); BLOCK(online,0); BLOCK(scripted,1);
    BLOCK(scene,1); BLOCK(paused,1); BLOCK(wipe,1);
    BLOCK(disconnected,1); BLOCK(encounter,1); BLOCK(GAM_g_bEngineFrozen,1);
    BLOCK(active,1); BLOCK(host_dead,2); BLOCK(fresh,2);
    BLOCK(owners,0); BLOCK(leases,0); BLOCK(participants,1);
    BLOCK(p->terminal,1); BLOCK(p->health.ucHitPoints,0);
    DENY(struct Actor *,p->health.self,&heroes[0]);
    DENY(struct Actor *,p->object.h_SectInfo,&native);
    BLOCK(deck.hidden,1); BLOCK(deck.superimposed,1);
    BLOCK(s->otObjectPersonalType,19); BLOCK(s->otObjectPersonalType,21);
    BLOCK(s->otObjectModelType,19); BLOCK(s->platform,0);
    BLOCK(s->ulLastTrame,tick-1); BLOCK(s->ucMiscFlags,10);
    BLOCK(s->ucMiscFlags,14|GAM_C_TooFar);
    BLOCK(s->ulCustomBits,0x201203); /* displayed */
    for (unsigned bit=0x2000;bit<=0x10000;bit*=2) BLOCK(s->ulCustomBits,before.ulCustomBits|bit);
    /* A near P2 one hop upstream can initialize the planks and keep their
       idle poll running. Neither call grants a rider or changes visibility. */
    const int bridge[]={26,27,28,56};
    for (unsigned i=0;i<sizeof bridge/sizeof bridge[0];i++) {
        int ponton=bridge[i]<=27;
        s->otObjectPersonalType=bridge[i]-1;
        s->otObjectFamilyType=ponton ? 19 : 15;
        s->otObjectModelType=ponton ? 24 : 20;
        s->ulCustomBits=ponton ? 0x201a13 : 0x201a03;
        s->ucTransparencyZoneMin=40;
        s->ucTransparencyZoneMax=50;
        Standard saved=*s;
        y=39.99f;
        mind.p_stIntelligence=1;
        assert(oso_morb_deck_near(&deck) && !oso_sector_controller_due(&deck));
        mind.p_stIntelligence=ponton ? 2 : 3;
        assert(oso_morb_deck_near(&deck));
        DENY(float,y,40); DENY(float,y,-40); DENY(float,y,43.56f);
        BLOCK(mind.p_stIntelligence,ponton ? 3 : 2);
        BLOCK(mind.p_stIntelligence,0); BLOCK(mind.p_stReflex,1);
        BLOCK(s->otObjectPersonalType,ponton ? 27 : 25);
        BLOCK(s->otObjectPersonalType,28); /* #29 network barrel */
        BLOCK(s->otObjectFamilyType,18); BLOCK(s->otObjectModelType,19);
        BLOCK(s->ucTransparencyZoneMin,70); BLOCK(s->ucTransparencyZoneMax,80);
        BLOCK(s->ulLastTrame,tick-1); BLOCK(s->platform,0);
        BLOCK(s->ucMiscFlags,14|GAM_C_TooFar); BLOCK(s->ucMiscFlags,10);
        BLOCK(s->ulCustomBits,saved.ulCustomBits^0x10);
        BLOCK(s->ulCustomBits,saved.ulCustomBits^GAM_C_CustBitOutOfVisibility);
        for (unsigned bit=0x2000;bit<=0x10000;bit*=2) BLOCK(s->ulCustomBits,saved.ulCustomBits|bit);
        BLOCK(deck.object.h_CollSet,1); BLOCK(deck.object.h_Dynam,0); BLOCK(deck.object.h_3dData,0);
        DENY(struct Actor *,s->self,p); DENY(struct Actor *,deck.hFatherDyn,&native);
        DENY(struct Actor *,upstream.neighbors[0],NULL);
        DENY(struct Actor *,p->object.h_SectInfo,&native);
        DENY(char,g_stEngineStructure.szLevelName[5],'2');
        BLOCK(owners,0); BLOCK(leases,0); BLOCK(host_dead,2); BLOCK(fresh,2);
        BLOCK(participants,1); BLOCK(local,2); BLOCK(online,0); BLOCK(GAM_g_bInGameMenu,1);
        assert(!memcmp(s,&saved,sizeof saved) && !deck.hFirstElementDyn && !p->support);
    }
    *s=before;
    y=.2f;
    /* A different guest in the deck's root can qualify directly. */
    heroes[3]=*p;
    heroes[3].health.self=&heroes[3];
    heroes[3].object.h_SectInfo=&remote;
    active=participants=owners=leases=8;
    assert(!oso_morb_deck_near(&deck));
    assert(oso_sector_changed(&native) && oso_morb_deck_near(&deck));
    DENY(struct Actor *,g_hSOCurrentMainSector,NULL);
#undef BLOCK
#undef DENY
    puts("PASS Morb #21/26/27/28/56 guest proximity, sector membership, turn and vetoes");
}

#define VETO(field, value) do { \
    long old=(long)(field); (field)=(value); assert(!oso_sector_controller_due(&logic)); \
    (field)=old; assert(oso_sector_controller_due(&logic)); \
} while (0)
int main(void)
{
    Mind mind={1,0};
    Brain brain={&mind};
    float x=0, y=12;
    Standard before;
    HIE_tdstSuperObject logic={0}, adjacent={0};
    active=3;
    g_hSOCurrentMainSector=&native;
    logic.health.ulCustomBits=0x201801;
    logic.health.ucMiscFlags=78;
    logic.health.ucTransparencyZoneMin=20;
    logic.health.ucTransparencyZoneMax=30;
    logic.object.h_Brain=&brain;
    logic.object.h_SectInfo=&remote;
    logic.hGlobalMatrix=&x;
    logic.hFatherDyn=gp_stDynamicWorld;
    /* A selected off-camera Lum in the same sector may run its own
       reaction only while the matching generator waits for contact. */
    oso_gate_candidate=oso_running_pickup=&logic;
    oso_pickup_owner=&heroes[1];
    oso_reaction_kind=gate_waiting=1;
    logic.health.ucMiscFlags=14;
    logic.health.ulCustomBits=0x1800;
    assert(oso_sector_controller_due(&logic));
    VETO(gate_waiting,0); VETO(oso_reaction_kind,2);
    VETO(scene,1); VETO(paused,1); VETO(local,1);
    VETO(logic.health.ulCustomBits,0x800); VETO(logic.health.ulCustomBits,0x1000);
    VETO(logic.health.ulCustomBits,0x11800); VETO(logic.health.ucMiscFlags,11);
    oso_running_pickup=&adjacent;
    assert(!oso_sector_controller_due(&logic));
    oso_gate_candidate=oso_running_pickup=oso_pickup_owner=NULL;
    oso_reaction_kind=gate_waiting=0;
    logic.health.ucMiscFlags=78;
    logic.health.ulCustomBits=0x201801;
    heroes[1].hGlobalMatrix=&y;
    heroes[1].health.ucHitPoints=12;
    heroes[1].health.ucMiscFlags=14;
    heroes[1].object.h_SectInfo=&remote;
    remote.neighbors[0]=&adjacent;
    oso_sector_add(&oso_sectors, &native);
    assert(!oso_sector_controller_due(&logic));
    /* A real dependency can finish while the remote player is leaving.
     * Keep all scene/party and engine guards on the polling exception. */
    puzzle_due=1;
    active=1;
    assert(oso_sector_controller_due(&logic));
    VETO(host_dead,1); VETO(active,0); VETO(online,0); VETO(paused,1);
    VETO(scene,1); VETO(wipe,1); VETO(disconnected,1); VETO(encounter,1);
    VETO(GAM_g_bEngineFrozen,1); VETO(GAM_g_bInGameMenu,1);
    VETO(logic.hidden,1); VETO(logic.superimposed,1);
    VETO(logic.health.ulCustomBits,0x211801);
    VETO(logic.health.ulCustomBits,0x201001);
    local=1;
    network=1;
    assert(oso_sector_controller_due(&logic));
    VETO(network,0); VETO(network,2);
    VETO(guest_dead,1);
    local=0;
    active=3;
    puzzle_due=0;
    assert(!oso_sector_controller_due(&logic));
    oso_sector_add(&oso_sectors, &remote);
    before=logic.health;
    assert(oso_sector_controller_due(&logic));
    VETO(online,0); VETO(local,2); VETO(active,1); VETO(host_dead,2);
    VETO(GAM_g_bEngineFrozen,1); VETO(GAM_g_bInGameMenu,1);
    VETO(paused,1); VETO(scene,1); VETO(encounter,1); VETO(encounter,2);
    VETO(wipe,1); VETO(disconnected,1); VETO(heroes[1].health.ucHitPoints,0);
    VETO(heroes[1].health.ucMiscFlags,11); VETO(logic.hidden,1); VETO(logic.superimposed,1);
    VETO(logic.health.ucMiscFlags,14); VETO(logic.health.ucMiscFlags,75);
    VETO(logic.health.ucMiscFlags,78|GAM_C_Always); VETO(logic.health.ucMiscFlags,78|GAM_C_TooFar);
    VETO(logic.health.otObjectPersonalType,C_AlwaysObjectType);
    VETO(logic.health.ulCustomBits,0x201001); VETO(logic.health.ulCustomBits,0x211801);
    VETO(logic.health.ulCustomBits,0x1201801); VETO(logic.health.ulCustomBits,0x201805);
    VETO(logic.health.eInitFlagWhenOutOfZone,5); VETO(logic.health.eInitFlagWhenDeadOrTaken,2);
    VETO(logic.health.ucHitPointsMax,3); VETO(logic.object.h_Dynam,1);
    VETO(logic.object.h_CollSet,1); VETO(logic.object.h_Cineinfo,1);
    VETO(mind.p_stReflex,1); VETO(mind.p_stIntelligence,0);
    y=20;
    assert(!oso_sector_controller_due(&logic));
    y=12;
    heroes[1].object.h_SectInfo=&native;
    assert(!oso_sector_controller_due(&logic));
    heroes[1].object.h_SectInfo=logic.object.h_SectInfo=&adjacent;
    assert(oso_sector_retained(&adjacent) && !oso_sector_controller_due(&logic));
    heroes[1].object.h_SectInfo=logic.object.h_SectInfo=&native;
    assert(!oso_sector_controller_due(&logic));
    assert(!memcmp(&before,&logic.health,sizeof before));
    oso_sector_reenter();
    assert(!oso_sector_was_active(&remote,1));
    assert(oso_sector_changed(&native) && oso_sectors.count == 1);
    puts("PASS stationary controller visibility and vetoes");
    deck_checks();
    anchor_checks();
    guide_checks();
    return 0;
}
