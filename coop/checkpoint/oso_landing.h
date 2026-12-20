/* Opening scripts can move the native hero across the map while other
 * players stay at the original spawn. Recognize each scene separately.
 * The only destination is a verified, occupied landing in this visit. */
#ifndef OSO_LANDING_H
#define OSO_LANDING_H

enum OsoLandingPhase {
    OSO_LAND_OFF, OSO_LAND_START, OSO_LAND_BOSS, OSO_LAND_MOVIE,
    OSO_LAND_FALL, OSO_LAND_WAIT, OSO_LAND_RESET, OSO_LAND_PLAY, OSO_LAND_READY,
    OSO_LEARN_START, OSO_LEARN_ENTER, OSO_LEARN_HELD, OSO_LEARN_MOVIE, OSO_LEARN_SKIP,
    OSO_LEARN_RELEASE, OSO_LEARN_WALK, OSO_LEARN_FALL, OSO_LEARN_RESET, OSO_LEARN_READY
};
typedef struct {
    HIE_tdstSuperObject *original[4];
    unsigned long owners[4];
} OsoSceneParty;

static void oso_regroup_begin(OsoSceneParty *party)
{
    unsigned i;
    for (i=0;i<4;i++) {
        party->original[i]=oso_player_actor(i+1);
        party->owners[i]=oso_owner_id(i);
    }
}

static int oso_regroup_same(const OsoSceneParty *party,unsigned i,HIE_tdstSuperObject *hero)
{
    return i<4 && hero && hero==party->original[i] && hero==oso_player_actor(i+1) &&
           party->owners[i] && party->owners[i]==oso_owner_id(i);
}

static struct {
    enum OsoLandingPhase phase;
    MTH3D_tdstVector spawn;
    unsigned long until;
    int preview;
    OsoSceneParty party;
    void *learn_controller;
    /* Rhop normal opening: #1 is the movie actor even without a P1.
     * Its landing evidence is visit-local, never a life/respawn sample. */
    void *world;
    HIE_tdstSuperObject *ray,*boss;
    OsoStand floor;
    unsigned long held;
    unsigned normal,stable,hp;
} oso_landing;

extern int oso_has_interaction(void *actor);

static void oso_cp_entry_start(void)
{
    HIE_tdstSuperObject *hero;
    int learn=!_stricmp(g_stEngineStructure.szLevelName,"Learn_10");
    if ((!learn && _stricmp(g_stEngineStructure.szLevelName,"Rhop_10")) || !oso_cp_host() ||
        oso_sim) return;
    hero=oso_player_actor(1);
    if (!hero && !learn && !(oso_active_roster()&1u) && (oso_active_roster()&14u))
        hero=g_stEngineStructure.g_hMainActor;
    if (!hero || hero!=g_stEngineStructure.g_hMainActor ||
        !hero->hGlobalMatrix || hero->hFatherDyn!=gp_stDynamicWorld) return;
    oso_landing.spawn=*POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero));
    if (!oso_cp_valid(oso_landing.spawn)) return;
    if (learn) {
        if (!oso_owner_id(0)) return;
        oso_regroup_begin(&oso_landing.party);
        oso_landing.phase=OSO_LEARN_START;
    } else {
        oso_regroup_begin(&oso_landing.party);
        oso_landing.ray=hero;
        oso_landing.world=gp_stDynamicWorld;
        oso_landing.phase=OSO_LAND_START;
    }
}

/* traversal-q2_ln0tv. Actor 49 releases the hero above the playable
 * floor. The first return to reflex 4 is still before the fall. Require
 * the subsequent native landing, without guessing a destination point. */
static void oso_cp_learn_edge(void *actor,long id,long family,long model,
                              int reflex,unsigned long from,unsigned long to)
{
    enum OsoLandingPhase phase=oso_landing.phase;
    if (id==49 && family==20 && model==29 && !reflex) {
        /* Ignore other objects carrying this ID, as the scene director does.
         * I8 plays #49's alternate track. Both tracks end with E29/E104. */
        if (!actor || (phase!=OSO_LEARN_START && actor!=oso_landing.learn_controller)) return;
        if (phase==OSO_LEARN_START && !oso_sim && from==1 && to==6) {
            oso_landing.learn_controller=actor;
            oso_landing.phase=OSO_LEARN_ENTER;
        } else if (phase==OSO_LEARN_HELD && from==6 && to==4)
            oso_landing.phase=OSO_LEARN_MOVIE;
        else if (phase==OSO_LEARN_MOVIE && from==4 && to==8)
            oso_landing.phase=OSO_LEARN_SKIP;
        else if ((phase==OSO_LEARN_MOVIE && from==4 && to==2) ||
                 (phase==OSO_LEARN_SKIP && from==8 && to==2)) {
            oso_landing.phase=OSO_LEARN_RELEASE;
            oso_landing.until=oso_sim+100;
        } else oso_landing.phase=OSO_LAND_OFF;
    } else if (actor==g_stEngineStructure.g_hMainActor && id==1 && !family && !model && reflex) {
        if (phase==OSO_LEARN_ENTER && !oso_sim && from==1 && to==14)
            oso_landing.phase=OSO_LEARN_HELD;
        else if (phase==OSO_LEARN_RELEASE && from==14 && to==4)
            oso_landing.phase=OSO_LEARN_WALK;
        else if (phase==OSO_LEARN_WALK && from==4 && to==3)
            oso_landing.phase=OSO_LEARN_FALL;
        else if (phase==OSO_LEARN_FALL && from==3 && to==1)
            oso_landing.phase=OSO_LEARN_RESET;
        else if (phase==OSO_LEARN_RESET && from==1 && to==4)
            oso_landing.phase=OSO_LEARN_READY;
        else oso_landing.phase=OSO_LAND_OFF;
    }
}

/* The director has already excluded cloned actors and validated the
 * script table. A normal movie releases directly to reflex 4. A skipped
 * movie passes through the falling and landing reflexes first. */
static void oso_cp_entry_edge(void *actor,long id,long family,long model,
                              int reflex,unsigned long from,unsigned long to)
{
    enum OsoLandingPhase phase=oso_landing.phase;
#ifdef OSO_PLACEMENT_H
    oso_cp_open_edge(actor,id,family,model,reflex,from,to);
#endif
    if (phase==OSO_LAND_OFF) return;
    if (phase>=OSO_LEARN_START) {
        oso_cp_learn_edge(actor,id,family,model,reflex,from,to);
        return;
    }
    if (id==20 && family==16 && model==19 && !reflex) {
        if (phase==OSO_LAND_START && !oso_sim && from==1 && to==20) {
            oso_landing.boss=actor;
            oso_landing.phase=OSO_LAND_BOSS;
        } else if ((phase==OSO_LAND_FALL || phase==OSO_LAND_PLAY) &&
                   actor==oso_landing.boss && from==20 && to==17) {
            oso_landing.phase=phase==OSO_LAND_PLAY ? OSO_LAND_READY : OSO_LAND_WAIT;
            oso_landing.until=oso_sim+60;
        } else oso_landing.phase=OSO_LAND_OFF;
    } else if (actor==g_stEngineStructure.g_hMainActor && id==1 && !family && !model && reflex) {
        if (actor!=oso_landing.ray) oso_landing.phase=OSO_LAND_OFF;
        else if (phase==OSO_LAND_BOSS && !oso_sim && from==1 && to==14)
            oso_landing.phase=OSO_LAND_MOVIE;
        else if (phase==OSO_LAND_MOVIE && from==14 && to==3)
            oso_landing.phase=OSO_LAND_FALL;
        else if (phase==OSO_LAND_MOVIE && from==14 && to==4 && !oso_landing.preview) {
            oso_landing.normal=1;
            oso_landing.phase=OSO_LAND_PLAY;
        } else if (phase==OSO_LAND_WAIT && from==3 && to==1)
            oso_landing.phase=OSO_LAND_RESET;
        else if (phase==OSO_LAND_RESET && from==1 && to==4)
            oso_landing.phase=OSO_LAND_READY;
        else oso_landing.phase=OSO_LAND_OFF;
    }
}

static int oso_cp_past_movie(void)
{
    unsigned bits;
    return oso_world_cell_value(35,&bits) && (bits & 0x00800000u);
}

static int oso_cp_spawn_row(const char *row,const MTH3D_tdstVector *pos)
{
    return !strncmp(row,"CP1 ",4) && oso_cp_distance(pos[0],oso_landing.spawn)==0 &&
           oso_cp_distance(pos[1],oso_landing.spawn)==0;
}

/* After the last fighter's lease expires, the remaining seats can inherit a
 * solo arena checkpoint. SAI still registers HP against the engine's main
 * actor. Use that identity only to validate the early World read. Never
 * include the vacant actor in the roster or borrow its current position. */
static MS_tdxHandleToStandardGame oso_cp_observer_registration(
    const char *row,const MTH3D_tdstVector *pos,unsigned long key,const char *base)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    HIE_tdstSuperObject *actors[4]={NULL};
    MTH3D_tdstVector spawn;
    unsigned active=oso_active_roster()&15u,i,j;
    unsigned long tick;
    char boundary[16];
    if (_stricmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        !active || (active&1u) || oso_player_actor(1) ||
        !main || !main->hGlobalMatrix || main->hFatherDyn!=gp_stDynamicWorld ||
        strncmp(row,"CP1 ",4) || oso_cp_distance(pos[0],pos[1])!=0) return NULL;
    actors[0]=main;
    for (i=1;i<4;i++) if (active & (1u<<i)) {
        actors[i]=oso_player_actor(i+1);
        if (!actors[i]) return NULL;
        for (j=0;j<i;j++) if (actors[j]==actors[i]) return NULL;
    }
    tick=strtoul(base,NULL,10);
    snprintf(boundary,sizeof boundary,"%lu",tick);
    if (tick<=key || strcmp(boundary,base)) return NULL;
    spawn=*POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(main));
    if (!oso_cp_valid(spawn)) return NULL;
    spawn.xZ=pos[0].xZ;
    return oso_cp_distance(spawn,pos[0])>4.0 ? oso_std(main) : NULL;
}

static int oso_cp_mobile(HIE_tdstSuperObject *hero)
{
    DNM_tdstDynamics *dyn;
    MS_tdxHandleToStandardGame st;
    return hero && hero->hFatherDyn==gp_stDynamicWorld &&
           !HIE_fn_SO_bIsSuperimposed(hero) && (st=oso_std(hero)) &&
           st->ucHitPoints && st->ucHitPointsMax && (dyn=oso_life_dyn(hero)) &&
           !DNM_M_bDynamicsIsLockPlatform(dyn) &&
           !(DNM_M_bDynamicsIsComplexSize(dyn) && DNM_M_hDynamicsGetPlatformSO(dyn)) &&
           !DNM_M_bDynamicsIsHanging(dyn) && !DNM_M_bDynamicsIsSwim(dyn) &&
           !oso_has_interaction(hero);
}

/* Bast_22: the entrance floor is 0.000162 below its sector box. The
 * uncorrected foot lookup falls through to the last (virtual) sector.
 * Match SectInfo.c's upright movement probe only within half a 0.001
 * sector grid step below the box. Capture still checks the live sector.
 * Never substitute the query point for a saved or restored translation. */
static HIE_tdstSuperObject *oso_cp_floor_sector(MTH3D_tdstVector feet,MTH3D_tdstVector *query)
{
    HIE_tdstSuperObject *raw,*raised;
    SECT_tdxHandleOfSectorObject box;
    MTH3D_tdstVector probe=feet;
    float gap;
    if (query) *query=feet;
    if (!SECT_hFatherSector) return NULL;
    raw=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&feet);
    if (!raw || _stricmp(g_stEngineStructure.szLevelName,"Bast_22") ||
        raw!=SECT_hFatherSector->hLastElementDyn || !SECT_fn_bIsThisSectorVirtual(raw) ||
        SECT_fn_bIsInBorderBox(&feet,HIE_fn_hGetSuperObjectObject(raw))) return raw;
    probe.xZ+=MTH_C_Inv5;
    raised=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&probe);
    if (!raised || SECT_fn_bIsThisSectorVirtual(raised)) return raw;
    box=HIE_fn_hGetSuperObjectObject(raised);
    gap=box->stMinMaxPoints[0].xZ-feet.xZ;
    if (!(gap>0 && gap<=0.0005f) || !SECT_fn_bIsInBorderBox(&probe,box)) return raw;
    if (query) *query=probe;
    return raised;
}

/* A quest can finish away from a native checkpoint. Save the actual party
 * positions only after every occupied seat has stable, independent footing. */
static int oso_cp_party_ready(HIE_tdstSuperObject **heroes, OsoStand *floor,
                              const int *supported, unsigned active)
{
    unsigned i,j;
    if (!active || active>15u || active!=(oso_active_roster()&15u) ||
        oso_scene_active() || oso_scripted_entry() || oso_encounter_kind() ||
        oso_dead_mask() || oso_life_wiped()) return 0;
    for (i=0;i<4;i++) if (active & (1u<<i)) {
        if (!supported[i] || !oso_cp_mobile(heroes[i]) || heroes[i]!=oso_player_actor(i+1) ||
            floor[i].tick!=oso_sim || !floor[i].sector || !oso_last_support(i,&floor[i]) ||
            oso_cp_floor_sector(floor[i].pos,NULL)!=floor[i].sector)
            return 0;
        for (j=0;j<i;j++) if ((active & (1u<<j)) && heroes[j]==heroes[i]) return 0;
    }
    return 1;
}

/* A vertical drop at the old spawn is not a map handoff. Allow the
 * same two-unit horizontal spacing as a shared checkpoint. */
static int oso_cp_at_spawn(MTH3D_tdstVector pos)
{
    pos.xZ=oso_landing.spawn.xZ;
    return oso_cp_distance(pos,oso_landing.spawn)<=4.0;
}

static int oso_cp_confirm_landing(HIE_tdstSuperObject *hero,OsoStand *stand)
{
    return oso_landing.phase==OSO_LAND_READY && oso_sim<=oso_landing.until &&
           !oso_scene_active() && !oso_scripted_entry() && !oso_encounter_kind() &&
           !oso_dead_mask() && !oso_life_wiped() && oso_cp_past_movie() &&
           hero==g_stEngineStructure.g_hMainActor && oso_cp_mobile(hero) && oso_reflex(hero,4) &&
           oso_life_floor(hero,stand) && !oso_cp_at_spawn(stand->pos) &&
           oso_last_support(0,stand) &&
           SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&stand->pos)==stand->sector;
}

static void oso_cp_note_landing(const char *event,unsigned mask,const OsoStand *stand)
{
    char row[128];
    snprintf(row,sizeof row,"%lu %u %.9g %.9g %.9g",oso_sim,mask,
             stand->pos.xX,stand->pos.xY,stand->pos.xZ);
    oso_cp_log("LANDING",row,event);
}

/* The opening drops the waiting clones vertically. On the observed
 * Learn_10 landing they settled 0.019 units from the starting XY.
 * The ordinary two-unit checkpoint tolerance would recall a walking
 * player, so use the stationary support tolerance for this decision. */
static int oso_regroup_stationary(MTH3D_tdstVector pos,MTH3D_tdstVector origin)
{
    origin.xZ=pos.xZ;
    return oso_cp_distance(pos,origin)<=0.0025;
}

/* The first unlocked input frame can precede the playable landing by
 * several physics steps. Keep reading the mailbox, but do not let an
 * original clone walk off the cinematic shelf while the hero lands.
 * Never extend the deadline, borrow P1's controls or delay a new seat. */
static unsigned oso_cp_learn_hold(void)
{
    unsigned hold=0,active=oso_active_roster()&14u;
    if (!active || oso_landing.phase<OSO_LEARN_MOVIE ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        !oso_regroup_same(&oso_landing.party,0,g_stEngineStructure.g_hMainActor) ||
        oso_dead_mask() || oso_life_wiped() || oso_encounter_kind()) return 0;
    if (oso_landing.phase==OSO_LEARN_MOVIE || oso_landing.phase==OSO_LEARN_SKIP) {
        if (!oso_scene_active() || oso_sim>1800) return 0;
    } else if (!oso_landing.until || oso_sim>oso_landing.until) return 0;
    for (unsigned i=1;i<4;i++) if (active&(1u<<i)) {
        HIE_tdstSuperObject *so=oso_player_actor(i+1);
        if (oso_regroup_same(&oso_landing.party,i,so) && so->hGlobalMatrix &&
            oso_cp_mobile(so) && oso_regroup_stationary(
                *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
                oso_landing.spawn)) hold|=1u<<i;
    }
    return hold;
}

/* Once a guest takes control, leaves the origin, mounts an object or
 * changes identity, a later idle frame cannot recall that player. */
static unsigned oso_regroup_idle(OsoSceneParty *party,HIE_tdstSuperObject **heroes,
                                 MTH3D_tdstVector *pos,unsigned source,MTH3D_tdstVector origin)
{
    unsigned i,eligible=0;
    for (i=0;i<4;i++) if (i!=source) {
        if (!oso_regroup_same(party,i,heroes[i]) || oso_actor_keys(i+1) ||
            !oso_regroup_stationary(pos[i],origin) || !oso_cp_mobile(heroes[i]))
            party->original[i]=NULL;
        else eligible|=1u<<i;
    }
    return eligible;
}

/* The scene policy supplies eligible seats and an actual occupied stand.
 * Validate ownership and attachments again at placement. A failed guest
 * remains at its original position and cannot affect the other guests. */
static unsigned oso_regroup_place(HIE_tdstSuperObject **heroes,MTH3D_tdstVector *pos,
                                   unsigned source,unsigned eligible,OsoStand *stand)
{
    unsigned i,j,placed=0,active=oso_active_roster()&15u;
    if (source>=4 || !(active&(1u<<source)) || !stand || stand->tick!=oso_sim || !stand->sector ||
        oso_scene_active() || oso_scripted_entry() || oso_encounter_kind() ||
        oso_dead_mask() || oso_life_wiped() || heroes[source]!=oso_player_actor(source+1) ||
        !oso_cp_mobile(heroes[source]) ||
        SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&stand->pos)!=stand->sector) return 0;
    for (i=0;i<4;i++) if (active&(1u<<i))
        for (j=0;j<i;j++) if ((active&(1u<<j)) && heroes[j]==heroes[i]) return 0;
    for (i=0;i<4;i++) if (i!=source && (active&eligible&(1u<<i))) {
        if (heroes[i]!=oso_player_actor(i+1) || !oso_cp_mobile(heroes[i]) ||
            !oso_return_to_support(heroes[i],stand)) continue;
        memset(oso_stands[i],0,sizeof oso_stands[i]);
        pos[i]=stand->pos;
        placed|=1u<<i;
    }
    return placed;
}

/* The checkpoint gate and live arrival must observe the same release.
 * A missing or invalid chain returns -1, a pending landing 0, ready 1. */
static int oso_cp_learn_status(void)
{
    HIE_tdstSuperObject *hero=g_stEngineStructure.g_hMainActor;
    OsoStand stand;
    if (oso_landing.phase<OSO_LEARN_START || _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        (oso_landing.until && oso_sim>oso_landing.until) ||
        !oso_regroup_same(&oso_landing.party,0,hero) || oso_dead_mask() || oso_life_wiped()) return -1;
    return oso_landing.phase==OSO_LEARN_READY && !oso_scene_active() &&
           !oso_scripted_entry() && !oso_encounter_kind() && oso_cp_mobile(hero) &&
           oso_reflex(hero,4) && oso_life_floor(hero,&stand) && !oso_cp_at_spawn(stand.pos) &&
           oso_last_support(0,&stand) &&
           SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&stand.pos)==stand.sector;
}

static void oso_cp_gather_learn(HIE_tdstSuperObject **heroes,MTH3D_tdstVector *pos)
{
    int status=oso_cp_learn_status();
    unsigned i,eligible,placed;
    OsoStand stand;
    if (status<0) { oso_landing.phase=OSO_LAND_OFF; return; }
    if (oso_landing.phase<OSO_LEARN_RELEASE) return;
    eligible=oso_regroup_idle(&oso_landing.party,heroes,pos,0,oso_landing.spawn);
    if (!status || heroes[0]!=g_stEngineStructure.g_hMainActor || !oso_life_floor(heroes[0],&stand)) return;
    oso_landing.phase=OSO_LAND_OFF;
    for (i=1;i<4;i++) if (eligible&(1u<<i)) {
        OsoStand old;
        if (!oso_life_floor(heroes[i],&old) || !oso_last_support(i,&old)) eligible&=~(1u<<i);
    }
    placed=oso_regroup_place(heroes,pos,0,eligible,&stand);
    if (placed) oso_cp_note_landing("LEARN",placed|1u,&stand);
}

/* The movie moves fixed #1 off the shelf before #20 enters I17. LIFE
 * deliberately clears the history of an unoccupied seat. Observe the
 * actual script actor across a disconnect, without populating that slot.
 * Require twelve consecutive stationary samples, never a walking trail. */
static int oso_cp_rhop_floor(OsoStand *stand)
{
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st;
    if (!oso_landing.normal || !oso_landing.boss ||
        (oso_landing.phase!=OSO_LAND_PLAY && oso_landing.phase!=OSO_LAND_READY) ||
        !ray || ray!=oso_landing.ray || gp_stDynamicWorld!=oso_landing.world ||
        _stricmp(g_stEngineStructure.szLevelName,"Rhop_10") || !oso_cp_host() ||
        oso_scene_active() || oso_scripted_entry() || oso_encounter_kind() ||
        oso_dead_mask() || oso_life_wiped() || !oso_cp_past_movie() ||
        !(st=oso_std(ray)) || !oso_cp_mobile(ray) || !oso_reflex(ray,4) ||
#ifdef OSO_LIFE_H
        st->h_SuperObject!=ray || st->otObjectPersonalType || st->otObjectFamilyType ||
        st->otObjectModelType || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) || oso_hero_terminal(ray) ||
        st->ulLastTrame!=GAM_g_ulEngineTrameNumber || g_stEngineStructure.g_hNextMainActor ||
#endif
        !oso_life_floor(ray,stand) || stand->tick!=oso_sim || !stand->sector ||
        oso_cp_at_spawn(stand->pos) || !SECT_hFatherSector ||
        SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&stand->pos)!=stand->sector) {
        oso_landing.stable=0;
        return 0;
    }
    if (!oso_landing.stable || oso_landing.floor.tick+1!=oso_sim ||
        oso_landing.floor.sector!=stand->sector || oso_landing.hp!=st->ucHitPoints ||
        oso_cp_distance(oso_landing.floor.pos,stand->pos)>.0025) {
        oso_landing.floor=*stand;
        oso_landing.hp=st->ucHitPoints;
        oso_landing.stable=0;
        oso_landing.held=0;
    }
    if (!(oso_active_roster()&1u)) oso_landing.held=oso_owner_id(0);
    oso_landing.floor.tick=oso_sim;
    return ++oso_landing.stable>=12 && oso_landing.phase==OSO_LAND_READY;
}

/* A last-frame return has no contiguous P1 support history yet. Only
 * the original reserved owner may bridge that gap with the movie proof. */
static int oso_cp_rhop_gap(HIE_tdstSuperObject *primary,OsoStand *stand)
{
    if (!oso_cp_rhop_floor(stand) || primary!=oso_player_actor(1)) return 0;
    if (!primary) return !(oso_active_roster()&1u);
    return (oso_active_roster()&1u) && primary==oso_landing.ray && oso_landing.held &&
           oso_landing.held==oso_landing.party.owners[0] && oso_landing.held==oso_owner_id(0) &&
           !oso_last_support(0,stand);
}

/* Non-checkpoint opening. Only bring along players left at the old
 * spawn. Keep existing health, input leases and independent movement. */
static void oso_cp_gather_opening(HIE_tdstSuperObject **heroes,MTH3D_tdstVector *pos)
{
    OsoStand stand;
    unsigned i,eligible=0,placed;
    if (oso_landing.phase==OSO_LAND_OFF || oso_landing.preview) return;
    if (oso_landing.until && oso_sim>oso_landing.until) oso_landing.phase=OSO_LAND_OFF;
    if (oso_landing.phase>=OSO_LEARN_START) {
        oso_cp_gather_learn(heroes,pos);
        return;
    }
    if (oso_cp_rhop_gap(heroes[0],&stand)) {
        unsigned guests=oso_active_roster()&14u;
        oso_landing.phase=OSO_LAND_OFF;
        placed=0;
        for (i=1;i<4;i++) {
            OsoStand old;
            if (!(guests&(1u<<i)) || heroes[i]==oso_landing.ray ||
                !oso_regroup_same(&oso_landing.party,i,heroes[i]) ||
                !oso_cp_at_spawn(pos[i]) || !oso_cp_mobile(heroes[i]) ||
                !oso_life_floor(heroes[i],&old) || !oso_return_to_support(heroes[i],&stand)) continue;
            memset(oso_stands[i],0,sizeof oso_stands[i]);
            pos[i]=stand.pos;
            placed|=1u<<i;
        }
        if (placed) oso_cp_note_landing("OPENING",placed|(oso_active_roster()&1u),&stand);
        return;
    }
    if (!oso_cp_confirm_landing(heroes[0],&stand)) return;
    oso_landing.phase=OSO_LAND_OFF;
    for (i=1;i<4;i++) if (heroes[i] && oso_cp_at_spawn(pos[i])) eligible|=1u<<i;
    placed=oso_regroup_place(heroes,pos,0,eligible,&stand);
    oso_cp_note_landing("OPENING",placed|1u,&stand);
}
#endif
