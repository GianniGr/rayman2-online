#ifndef OSO_SECTOR_UNION_H
#define OSO_SECTOR_UNION_H

#include "oso_sector_set.h"

/* GameEng.c owns the dynamic hierarchy. Keep its main sector and camera
 * intact. Each other live seat contributes the same one-hop activity list
 * that the engine uses when the main hero enters a sector. */
static OsoSectorSet oso_sectors, oso_previous_sectors;
/* Compare only. Never dereference a support remembered from a past step. */
static OsoSectorSet oso_occupied;

#ifdef RAYMAN2_REGRESS
#include <stdlib.h>

/* The host's pre-step support scan runs between the keyboard and clone
 * polls. Keep one append stream for this process's diagnostic path.
 * Guests also write other passenger events through separate handles. */
static FILE *oso_sector_log(int guest)
{
    static FILE *host;
    const char *path;
    FILE *out;
    if (!guest && host) return host;
    path=getenv("OSO_PASSENGER_LOG");
    if (!path || !*path) return NULL;
    out=fopen(path,"ab");
    if (!out) exit(EXIT_FAILURE);
    if (!guest) host=out;
    return out;
}

static void oso_sector_logged(FILE *out,int guest)
{
    /* Win32 regression exit can bypass CRT cleanup. Make the whole scan
     * visible now, including the last tick, or fail the capture. */
    if (ferror(out) || (guest ? fclose(out) : fflush(out))) exit(EXIT_FAILURE);
}

#ifdef OSO_ENTITIES_H
/* Read only current collision flags, never follow an obstacle pointer
   retained by the engine from a preceding sector. */
static unsigned oso_support_contact(HIE_tdstSuperObject *hero,HIE_tdstSuperObject *floor)
{
    DNM_tdstDynamics *dyn=oso_life_dyn(hero), *support=oso_life_dyn(floor);
    DNM_tdstReport *report=DNM_M_p_stDynamicsGetReport(dyn);
    return (DNM_M_bDynamicsIsOnGround(dyn) ? 1u : 0u) |
        (report && (DNM_M_ulReportGetSurfaceState(report)&C_WOT_ulMobile) ? 2u : 0u) |
        (DNM_M_bDynamicsIsLockPlatform(dyn) ? 4u : 0u) |
        (support && !DNM_M_bDynamicsIsInit(support) && MEC_fn_bIsBaseMechanic(support) ? 8u : 0u);
}
#endif

static unsigned oso_sector_live(int guest)
{
    unsigned live=oso_active_roster() & 15u;
    if (!guest) return live & ~oso_campaign_deaths();
    if (!oso_snapshot_tick() || !oso_level() ||
        _stricmp(g_stEngineStructure.szLevelName,oso_level()) || oso_view_slot!=guest) return 0;
    return live & oso_roster() & ~(unsigned)oso_dead();
}

static HIE_tdstSuperObject *oso_sector_hero(int i,int guest,unsigned live)
{
    HIE_tdstSuperObject *hero=(live & (1u<<i)) ? oso_player_actor(i+1) : NULL;
    MS_tdxHandleToStandardGame st;
    if (!hero || (guest && hero!=oso_view_actors[i])) return NULL;
    st=oso_std(hero);
    return st && st->ucHitPoints && hero->hGlobalMatrix &&
        (st->ucMiscFlags & (GAM_C_Active|GAM_C_DesactivateAtAll))==GAM_C_Active ? hero : NULL;
}

/* A platform can cross a sector boundary one step before its passenger.
 * Keep only this occupied fixed actor, never the entire destination sector.
 * A scripted parent or an unconfirmed network rider bit is insufficient. */
static HIE_tdstSuperObject *oso_sector_support(HIE_tdstSuperObject *hero)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    if (!hero || !(so=hero->hFatherDyn) || so==gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        HIE_fn_SO_bIsSuperimposed(hero) || !oso_view_on_platform(hero)) return NULL;
    st=oso_std(so);
    return st && (st->ucMiscFlags & (GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always))==GAM_C_Active &&
        st->otObjectPersonalType>=0 && st->otObjectPersonalType<C_AlwaysObjectType &&
        fn_ucStandardGameGetPlatFormType(st) && !HIE_fn_SO_bIsSuperimposed(so) ? so : NULL;
}
#endif

/* Bast_20 #115 locks Ray, places itself at the camera and flies back.
 * A checkpoint can put the camera in a different activity list at that
 * instant. Retain the already active guide during that native flight only.
 * Do not activate its remote sector or advance any dialogue state. */
int oso_keep_bast_guide(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor, *ray=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *m;
    if (!st || st->otObjectPersonalType!=114 || st->otObjectFamilyType!=39 ||
        st->otObjectModelType!=58 || _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
#ifdef OSO_B115_GUEST
        (oso_seat() && !oso_b115_flying(so,ray)) ||
        !oso_impact_online() || !gp_stDynamicWorld ||
#else
        oso_seat() || !oso_impact_online() || !gp_stDynamicWorld ||
#endif
        so->hFatherDyn!=gp_stDynamicWorld || fn_h_StandardGameGetSuperObject(st)!=so ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable|GAM_C_DesactivateAtAll|GAM_C_Always))
            !=(GAM_C_Active|GAM_C_Activable) ||
#if defined(OSO_LESSON_HOST) || defined(OSO_B115_GUEST)
        !ray || (ray!=oso_player_actor(1) && !oso_b115_reserved_flight(so,ray)) || oso_team_wipe() ||
#else
        !ray || ray!=oso_player_actor(1) || oso_team_wipe() ||
#endif
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    m=oso_key_mind(so);
    return m && oso_barrel_rule(m->p_stIntelligence)==3 &&
        oso_barrel_rule(m->p_stReflex)==2 && oso_key_bool(oso_key_mind(ray),115,16)==0;
#else
    (void)actor;
    return 0;
#endif
}

int oso_keep_occupied_platform(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor;
    int guest;
    unsigned live;
    if (!so || !so->hFirstElementDyn || !g_hSOCurrentMainSector ||
        so->hFatherDyn!=gp_stDynamicWorld || !oso_impact_online()) return 0;
    guest=oso_seat();
    live=oso_sector_live(guest);
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *hero=oso_sector_hero(i,guest,live);
        if (hero && hero->hFatherDyn==so && oso_sector_support(hero)==so) {
            FILE *log=oso_sector_log(guest);
            if (log) {
                if (fprintf(log,"KEEP %lu %d %ld %d\n",(unsigned long)GAM_g_ulEngineTrameNumber,guest,
                            (long)oso_std(so)->otObjectPersonalType+1,i+1)<0) exit(EXIT_FAILURE);
                oso_sector_logged(log,guest);
            }
            oso_sector_add(&oso_occupied,so);
            return 1;
        }
    }
#else
    (void)actor;
#endif
    return 0;
}

#ifdef OSO_GRAPPLE_PROGRESS_H
static int oso_sector_covered(const OsoSectorSet *,int,int,void *);

static void oso_keep_panel_animation(OsoSectorSet *next)
{
    long id=oso_grapple_finishing_panel(g_stEngineStructure.szLevelName,
                                        (unsigned long)GAM_g_ulEngineTrameNumber);
    HIE_tdstSuperObject *sector;
    if (!id || next->count>=4 || oso_sectors.count<2 ||
        oso_sectors.root[0]!=g_hSOCurrentMainSector ||
        !(sector=oso_panel_animation_sector(id)) ||
        oso_sector_covered(next,0,next->count,sector)) return;
    /* A departing player's root may cover the panel through a neighbor.
       Keep the same root. Never promote a neighbor or evict a live seat. */
    for (int i=1;i<oso_sectors.count;i++) {
        if (oso_sector_covered(&oso_sectors,i,i+1,sector)) {
            oso_sector_add(next,oso_sectors.root[i]);
            return;
        }
    }
}
#endif

static int oso_sector_changed(HIE_tdstSuperObject *main_sector)
{
    OsoSectorSet next = {0}, occupied = {0};
    int changed;
    oso_sector_add(&next, main_sector);
#ifdef RAYMAN2_REGRESS
    {
        int guest = oso_seat();
        const char *path = guest ? NULL : getenv("OSO_DIR");
        if (main_sector && g_hSOCurrentMainSector && (guest || (path && *path)) &&
            g_stEngineStructure.eEngineMode == E_EM_ModePlaying &&
            *g_stEngineStructure.szLevelName && _stricmp(g_stEngineStructure.szLevelName, "Menu")) {
            unsigned live = oso_sector_live(guest);
            FILE *log=NULL;
            int i;
            for (i = 0; i < 4; ++i) {
                HIE_tdstSuperObject *hero = oso_sector_hero(i,guest,live);
                tdstEngineObject *obj;
                if (!hero) continue;
                HIE_tdstSuperObject *floor=oso_sector_support(hero);
                if (floor) {
                    if (!log) log=oso_sector_log(guest);
                    if (log) {
                        if (fprintf(log,"SUPPORT %lu %d %ld %d %lu %u\n",
                                    (unsigned long)GAM_g_ulEngineTrameNumber,guest,
                                    (long)oso_std(floor)->otObjectPersonalType+1,i+1,oso_snapshot_tick(),
                                    oso_support_contact(hero,floor))<0) exit(EXIT_FAILURE);
                    }
                    oso_sector_add(&occupied,floor);
                }
                obj = HIE_fn_hGetSuperObjectObject(hero);
                if (obj && obj->h_SectInfo)
                    oso_sector_add(&next, fn_h_SectInfoGetCurrentSector(obj->h_SectInfo));
            }
            if (log) oso_sector_logged(log,guest);
#ifdef OSO_GRAPPLE_PROGRESS_H
            if (!guest && live && !oso_team_wipe() && !oso_scene_active() &&
                oso_encounter_kind()==OSO_FREE_PLAY)
                oso_keep_panel_animation(&next);
#endif
        }
    }
#endif
    /* Initeng clears this global on level teardown, even for a same-map
     * reload. Never traverse saved sector pointers from the preceding map. */
    if (!g_hSOCurrentMainSector) oso_sectors = oso_occupied = (OsoSectorSet){0};
    changed = main_sector != g_hSOCurrentMainSector || !oso_sector_equal(&next, &oso_sectors);
    /* A dismount can leave a retained platform outside every active list
       even when no hero changed sector. Let native culling resume once. */
    for (int i=0;!changed && i<oso_occupied.count;i++)
        if (!oso_sector_set_contains(&occupied,oso_occupied.root[i])) changed=1;
    oso_occupied=occupied;
    if (changed) {
        oso_previous_sectors = oso_sectors;
        oso_sectors = next;
    }
    return changed;
}

/* Use membership for co-op transitions. The engine's frame stamp is a
 * single byte and can wrap while teammates explore different regions. */
static int oso_sector_covered(const OsoSectorSet *set, int first, int limit, void *sector)
{
    int i, j;
    SECT_tdxHandleOfElementLstActivityInteraction link;
    for (i = first; i < limit; ++i) {
        HIE_tdstSuperObject *root = set->root[i];
        if (root == sector) return 1;
        SECT_M_ForEachActivityNodeInActivityInteractionList(root, link, j) {
            if (SECT_GetSectorInActivityList(link) == sector) return 1;
        }
    }
    return 0;
}

static int oso_sector_was_active(HIE_tdstSuperObject *sector, char counter)
{
    if (oso_previous_sectors.count <= 1 && oso_sectors.count <= 1)
        return SECT_cGetCounterInSector(sector) == counter;
    return oso_sector_covered(&oso_previous_sectors, 0, oso_previous_sectors.count, sector);
}

/* Also used by the engine's moving-actor culling and sector-entry reset.
 * The native main-hero checks have already run at both call sites. */
int oso_sector_retained(void *sector)
{
    return sector && g_hSOCurrentMainSector && oso_sectors.count > 1 &&
        oso_sectors.root[0] == g_hSOCurrentMainSector &&
        oso_sector_covered(&oso_sectors, 1, oso_sectors.count, sector);
}

#ifdef RAYMAN2_REGRESS
/* Return the idle rider poll for this exact unseen retail profile. The
 * pontons poll in I2; their I3 is not the tonneau's idle behavior. */
static int oso_morb_deck_idle(MS_tdxHandleToStandardGame st)
{
    static const struct {
        int personal, family, model, inner, outer, idle;
        unsigned long bits;
    } decks[]={
        {20,15,20,70,80,3,0x201203},
        {25,19,24,40,50,2,0x201213},
        {26,19,24,40,50,2,0x201213},
        {27,15,20,40,50,3,0x201203},
        {55,15,20,40,50,3,0x201203}
    };
    if (!st) return 0;
    for (unsigned i=0;i<sizeof decks/sizeof decks[0];i++)
        if (st->otObjectPersonalType==decks[i].personal &&
            st->otObjectFamilyType==decks[i].family && st->otObjectModelType==decks[i].model &&
            st->ucTransparencyZoneMin==decks[i].inner && st->ucTransparencyZoneMax==decks[i].outer &&
            st->ulCustomBits==(decks[i].bits|GAM_C_CustBitOutOfVisibility)) return decks[i].idle;
    return 0;
}

/* PC OLD_ponton has no retail reflex. RumbleAfterLoad attaches an empty
 * R1 and inserts ChangeMyReflex(R2) in I2r1 after the rider test. Admit
 * only that idle pair on the two pontons, never an executing reflex. */
static int oso_morb_deck_reflex_ok(AI_tdstMind *mind,int idle)
{
    if (!mind->p_stReflex) return 1;
#ifdef RAYMAN2_RUMBLE
    AI_tdstIntelligence *r=mind->p_stReflex;
    AI_tdstScriptAI *script,*intel;
    AI_tdstComport *rc,*ic;
    AI_tdstNodeInterpret *n;
    if (idle!=2 || !mind->p_stAIModel || mind->p_stAIModel->p_stScriptAIReflex ||
        !r->p_p_stScriptAI || !(script=*r->p_p_stScriptAI) ||
        script->ulNbComport!=2 || script->ucActionTableNbEntry!=3 ||
        !(rc=script->p_stComport) || r->p_stCurrentComport!=rc || r->p_stCurrentSchedule ||
        rc->ucNbRules || rc->p_stSchedule || rc->p_stRules ||
        rc[1].ucNbRules!=2 || !rc[1].p_stRules || rc[1].p_stSchedule ||
        !mind->p_stIntelligence || !mind->p_stIntelligence->p_p_stScriptAI ||
        !(intel=*mind->p_stIntelligence->p_p_stScriptAI) ||
        intel!=mind->p_stAIModel->p_stScriptAIIntell || intel->ulNbComport!=3 ||
        !(ic=intel->p_stComport) || ic[1].ucNbRules!=1 || !ic[1].p_stRules ||
        !(n=ic[1].p_stRules->p_stNodeInterpret)) return 0;
    static const unsigned char prefix[][3]={
        {1,0,0},{2,2,24},{3,0,12},{3,1,104},{4,0,11},{1,0,8},{2,4,70}
    };
    for (unsigned i=0;i<sizeof prefix/sizeof *prefix;i++)
        if (n[i].ucDepth!=prefix[i][0] || n[i].eType!=prefix[i][1] ||
            n[i].uParam.ulValue!=prefix[i][2]) return 0;
    return n[7].ucDepth==3 && n[7].eType==28 && n[7].uParam.pComport==rc+1;
#else
    (void)idle;
    return 0;
#endif
}

/* Return the simulation radius for a fixed, unseen Sanctuary puzzle.
 * The timed interrupteurs poll C66 in I3 and refresh/expire in I2.
 * PFMurale reads its own d1 (bit 28); I1 sets bits 14 and 16, travel
 * toggles 16. Earth_30 #70 has no transparency range: bound relevance
 * by its linked #69's inner range, after native activation clears NoAI. */
static int oso_earth_puzzle_radius(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st)
{
    static const struct {
        const char *level;
        int uid,family,model,inner,outer,radius,idle,travel;
        unsigned long switch_bits;
    } sites[]={
        {"Earth_20",47,15,24,70,80,70, 2,3,0},         /* PFMurale */
        {"Earth_20",49,15,26,70,80,70, 3,0,0x1822},    /* ZOR_InterrupteurPFMurale */
        {"Earth_30",68,19,35,70,80,70, 3,0,0x6c1822},  /* Interrupt_PorteRonce */
        {"Earth_30",70,19,37, 0, 0,30,10,8,0}          /* PFMurale */
    };
    unsigned i;
    int platform,rule;
    unsigned long bits;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    if (!st || st->otObjectPersonalType<46 || st->otObjectPersonalType>69) return 0;
    for (i=0;i<sizeof sites/sizeof *sites;i++)
        if (st->otObjectPersonalType==sites[i].uid-1 &&
            st->otObjectFamilyType==sites[i].family && st->otObjectModelType==sites[i].model &&
            st->ucTransparencyZoneMin==sites[i].inner && st->ucTransparencyZoneMax==sites[i].outer &&
            !_stricmp(g_stEngineStructure.szLevelName,sites[i].level)) break;
    if (i==sizeof sites/sizeof *sites || oso_seat() || fn_h_StandardGameGetSuperObject(st)!=so ||
        st->ulLastTrame!=GAM_g_ulEngineTrameNumber) return 0;
    platform=sites[i].travel!=0;
    if (fn_ucStandardGameGetPlatFormType(st)!=platform ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_3dData || !obj->h_CollSet ||
        !!obj->h_Dynam!=platform || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        mind->p_stReflex) return 0;
    rule=oso_barrel_rule(mind->p_stIntelligence);
    bits=st->ulCustomBits;
    if (!platform) {
        if (rule<1 || rule>4 || (bits&~0x08000000ul)!=sites[i].switch_bits) return 0;
    } else if (rule==1) {
        if (bits!=0x1a12) return 0;
    } else if (rule==sites[i].idle) {
        if (bits!=0xba12) return 0;
    } else if (rule==sites[i].travel || rule==sites[i].travel+1) {
        if ((bits&~0x8000ul)!=0x3a12) return 0;
    } else return 0;
    return sites[i].radius;
}
#endif

/* Shared animation and reaction hook. Morb_10 decks have no actor CollSet
 * and qualify only for startup and the idle poll. The Earth profiles also
 * need ordinary mechanics during travel. Never report a camera draw. */
int oso_morb_deck_near(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor, *sector;
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    unsigned live;
    int rule, idle=oso_morb_deck_idle(st), earth=0;
    float radius;
    if (idle) {
        if (_stricmp(g_stEngineStructure.szLevelName,"Morb_10")) return 0;
    } else if (!(earth=oso_earth_puzzle_radius(so,st))) return 0;
    if (oso_seat() || !oso_impact_online() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_party_paused() || oso_scene_active() || oso_scripted_entry() ||
        oso_encounter_kind()!=OSO_FREE_PLAY || oso_team_wipe() || oso_reconnecting()) return 0;
    /* Reject TooFar, hidden actors and calls outside this platform's turn. */
    if ((st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable|GAM_C_DesactivateAtAll|GAM_C_Always|
                          GAM_C_AlwaysActive|GAM_C_TooFar))!=(GAM_C_Active|GAM_C_Activable) ||
        st->ulLastTrame!=GAM_g_ulEngineTrameNumber || (!earth && fn_ucStandardGameGetPlatFormType(st)!=1) ||
        fn_h_StandardGameGetSuperObject(st)!=so || !gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        HIE_fn_SO_bIsHidden(so) || HIE_fn_SO_bIsSuperimposed(so) ||
        !g_hSOCurrentMainSector || !oso_sectors.count || oso_sectors.root[0]!=g_hSOCurrentMainSector ||
        !(sector=GAM_fn_hGetCurrentSector(so))) return 0;
    if (earth) radius=(float)earth;
    else {
        obj=HIE_fn_hGetSuperObjectObject(so);
        if (!obj->h_3dData || !obj->h_Dynam || obj->h_CollSet || !obj->h_Brain ||
            !obj->h_Brain->p_stMind || !oso_morb_deck_reflex_ok(obj->h_Brain->p_stMind,idle)) return 0;
        rule=oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence);
        if (rule!=1 && rule!=idle) return 0;
        radius=(float)st->ucTransparencyZoneMin;
    }
    live=oso_sector_live(0) & oso_combat_roster() & ~oso_fresh_clones() & 14u;
    for (int i=1;i<4;i++) {
        HIE_tdstSuperObject *hero=oso_sector_hero(i,0,live), *root;
        MTH3D_tdstVector delta;
        if (!hero || hero==g_stEngineStructure.g_hMainActor || hero==so ||
            fn_h_StandardGameGetSuperObject(oso_std(hero))!=hero || !oso_owner_id(i) ||
            !oso_actor_generation(i+1) || oso_hero_terminal(hero) ||
            HIE_fn_SO_bIsSuperimposed(hero) || !(root=GAM_fn_hGetCurrentSector(hero))) continue;
        MTH3D_M_vSubVector(&delta,
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero)));
        if (!(MTH3D_M_xSqrVector(&delta)<radius*radius)) continue;
        /* During approach the guest can still be one sector upstream.
         * Another seat's coverage alone is not sufficient. */
        for (int j=0;j<oso_sectors.count;j++)
            if (oso_sectors.root[j]==root && oso_sector_covered(&oso_sectors,j,j+1,sector)) return 1;
    }
#else
    (void)actor;
#endif
    return 0;
}

#if defined(RAYMAN2_REGRESS) && defined(OSO_PICKUPS_H)
/* Learn_60 #42 starts with an ordinary ZDE. Its stationary I11/R3 must
 * run before a shot can reach the grapple material. Only admit the
 * selected guest's own Lum reaction; the script still tests MainActor
 * against d11, changes action and controls when the ZDE is live. */
static int oso_learn_anchor_due(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,unsigned live)
{
    HIE_tdstSuperObject *hero=oso_pickup_owner,*sector;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    MTH3D_tdstVector delta;
    float distance;
    int rule,reflex;
    unsigned seat;
    if (so!=oso_running_pickup || oso_reaction_kind!=1 || !hero ||
        st->otObjectPersonalType!=41 || st->otObjectFamilyType!=9 || st->otObjectModelType!=21 ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_60") || oso_seat() || oso_scripted_entry() ||
        !gp_stDynamicWorld || fn_h_StandardGameGetSuperObject(st)!=so ||
        st->ulLastTrame!=GAM_g_ulEngineTrameNumber || fn_ucStandardGameGetPlatFormType(st)!=1 ||
        st->ucTransparencyZoneMin!=40 || st->ucTransparencyZoneMax!=50 ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable|GAM_C_DesactivateAtAll|GAM_C_Always|
                          GAM_C_AlwaysActive|GAM_C_TooFar))!=(GAM_C_Active|GAM_C_Activable) ||
        !oso_grapple_lum(so)) return 0;
    seat=oso_interaction_seat(hero);
    live &= oso_combat_roster() & ~oso_fresh_clones();
    if (seat<2 || seat>4 || hero==g_stEngineStructure.g_hMainActor ||
        oso_sector_hero(seat-1,0,live)!=hero || !oso_owner_id(seat-1) || !oso_actor_generation(seat) ||
        oso_hero_terminal(hero) || HIE_fn_SO_bIsSuperimposed(hero) ||
        fn_h_StandardGameGetSuperObject(oso_std(hero))!=hero || !g_hSOCurrentMainSector ||
        !oso_sectors.count || oso_sectors.root[0]!=g_hSOCurrentMainSector ||
        !(sector=GAM_fn_hGetCurrentSector(so)) || sector!=GAM_fn_hGetCurrentSector(hero) ||
        !oso_sector_set_contains(&oso_sectors,sector)) return 0;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!obj->h_3dData || !obj->h_CollSet || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind)) return 0;
    rule=oso_barrel_rule(mind->p_stIntelligence);
    reflex=oso_barrel_rule(mind->p_stReflex);
    MTH3D_M_vSubVector(&delta,POS_fn_p_stGetTranslationVector(hero->hGlobalMatrix),
                      POS_fn_p_stGetTranslationVector(so->hGlobalMatrix));
    distance=MTH_fn_fSquareRootOpt(MTH3D_M_xSqrVector(&delta));
    /* Allow the native leave test. In-range R1 and held R2 remain the
     * responsibility of oso_grapple_due and the live projectile. */
    if (rule==9 && reflex==1) return distance>40.f;
    return ((rule==1 && (reflex==1 || reflex==3)) || (rule==11 && reflex==4) ||
            (rule==9 && reflex==3)) && distance<40.f;
}
#endif

#if defined(RAYMAN2_REGRESS) && defined(OSO_CASK_H)
/* These fixed flames have a CollSet and freeze unseen. Admit only the
 * normal I1/I2 for a selected guest carry. The native list and collider
 * tests still decide ignition. Cask_30 lacks UsesTransparencyZone. */
static int oso_cask_flame_due(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,unsigned live)
{
    OsoCaskTurn *t=oso_cask_turn;
    OsoCask *b;
    HIE_tdstSuperObject *root,*sector;
    tdstEngineObject *obj;
    int rule,map,id,radius;
    float d;
    if (!t || t->actor!=so || t->role!=CASK_FIRE || !(b=t->barrel) ||
        b->seat<2 || b->seat>4 || t->recipient!=b->player ||
        st->ulLastTrame!=GAM_g_ulEngineTrameNumber || oso_scripted_entry() ||
        (st->ucMiscFlags&(7u|GAM_C_Always|GAM_C_AlwaysActive|GAM_C_TooFar))!=6u ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_Dynam || !obj->h_CollSet ||
        !obj->h_3dData || !obj->h_SectInfo || !t->mind || t->mind->p_stReflex ||
        oso_cask_controller(so,0)!=b || oso_barrel_rule(b->mind->p_stIntelligence)!=4 ||
        oso_barrel_rule(b->mind->p_stReflex)!=2 ||
        !(live & oso_combat_roster() & (1u<<(b->seat-1))) || oso_hero_terminal(b->hero) ||
        oso_skip_character_collision(so,b->hero) || HIE_fn_SO_bIsSuperimposed(b->hero) ||
        !g_hSOCurrentMainSector || !oso_sectors.count || oso_sectors.root[0]!=g_hSOCurrentMainSector ||
        !(sector=GAM_fn_hGetCurrentSector(so)) || !(root=GAM_fn_hGetCurrentSector(b->hero))) return 0;
    map=oso_cask_map();
    id=st->otObjectPersonalType+1;
    if (map==CASK_MORB) {
        if (b->id!=71 || id!=200 || st->otObjectFamilyType!=20 || st->otObjectModelType!=25) return 0;
        radius=50;
    } else {
        int first=map==10;
        if ((first ? id<43 || id>45 : id<20 || id>22) ||
            st->otObjectFamilyType!=(first ? 20 : 14) || st->otObjectModelType!=(first ? 29 : 19))
            return 0;
        radius=id==45 ? 40 : 70;
        d=fn_xExtendedDistanceBetweenPerso(so,b->item,C_DISTANCE_XYZ);
        if (!(d>=0 && d<1.8f)) return 0; /* I2 compares the keg, not Ray */
    }
    if (!!(st->ulCustomBits&GAM_C_CustBitUsesTransparencyZone)!=(map!=30) ||
        st->ucTransparencyZoneMin!=radius || st->ucTransparencyZoneMax!=radius+10) return 0;
    rule=oso_barrel_rule(t->mind->p_stIntelligence);
    if (rule!=1 && rule!=2) return 0;
    d=fn_xExtendedDistanceBetweenPerso(so,b->hero,C_DISTANCE_XYZ);
    if (!(d>=0 && d<st->ucTransparencyZoneMin)) return 0;
    for (int j=0;j<oso_sectors.count;j++)
        if (oso_sectors.root[j]==root && oso_sector_covered(&oso_sectors,j,j+1,sector)) return 1;
    return 0;
}
#endif

/* A host camera can leave the out-of-visibility bit set on a stationary
 * controller in another player's sector. Only admit its ordinary AI pass.
 * The native visibility bits, mechanics and animation remain untouched. */
int oso_sector_controller_due(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so = actor, *sector;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    unsigned live;
    int i;
    float radius;
    const unsigned long required = GAM_C_CustBitUsesTransparencyZone |
        GAM_C_CustBitUnseenFrozen | GAM_C_CustBitOutOfVisibility;
    const unsigned long blocked = GAM_C_CustBitNoAI | GAM_C_CustBitProtection |
        GAM_C_CustBitProjectile | GAM_C_CustBitMovable | GAM_C_CustBitFightable |
        GAM_C_CustBitCollectable | GAM_C_CustBitRayman;
    if (!so || !oso_impact_online() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() ||
        oso_scene_active() || oso_encounter_kind() != OSO_FREE_PLAY ||
        oso_team_wipe() || oso_reconnecting()) return 0;
    live = oso_active_roster() & ~(oso_seat() ? (unsigned)oso_dead() : oso_campaign_deaths()) & 15u;
    if (oso_seat()) live &= oso_roster();
    if (!live || so->hFatherDyn != gp_stDynamicWorld || !so->hGlobalMatrix ||
        HIE_fn_SO_bIsHidden(so) || HIE_fn_SO_bIsSuperimposed(so)) return 0;
    st = oso_std(so);
#ifdef OSO_EARTH_H
    if (st && oso_earth_wall_due(so,st,live)) return 1;
#endif
#ifdef OSO_CASK_H
    if (st && !(st->ulCustomBits&blocked) &&
        (st->ulCustomBits&(GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility))==
            (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility) &&
        oso_cask_flame_due(so,st,live)) return 1;
#endif
#ifdef OSO_MEGASHOOT_H
    if (st && oso_mega_due(so) &&
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always|GAM_C_TooFar))==GAM_C_Active &&
        (st->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitProtection|
           GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility))==
           (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility)) return 1;
#endif
#ifdef OSO_PICKUPS_H
    if (st && (st->ulCustomBits&required)==required && !(st->ulCustomBits&blocked) &&
        oso_learn_anchor_due(so,st,live)) return 1;
    /* Outside P1's camera the normal reaction would be frozen. Limit the
       exception to the selected Lum, inside this host reaction only. */
    if (!oso_seat() && st && so==oso_gate_candidate && so==oso_running_pickup &&
        oso_reaction_kind==1 &&
        (st->ucMiscFlags & (GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always|GAM_C_TooFar))==GAM_C_Active &&
        (st->ulCustomBits & (GAM_C_CustBitNoAI|GAM_C_CustBitProtection|
           GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility))==
           (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility) && oso_gate_waiting()) {
        const char *path=getenv("OSO_CREDIT_LOG");
        FILE *log=path && *path ? fopen(path,"ab") : NULL;
        if (log) {
            fprintf(log,"%s %s %lu %ld %u\n",
                    st->otObjectPersonalType==80 && !_stricmp(g_stEngineStructure.szLevelName,"Learn_10") ? "GATE_WAKE" : "LUM_WAKE",g_stEngineStructure.szLevelName,
                    (unsigned long)GAM_g_ulEngineTrameNumber,(long)st->otObjectPersonalType+1,
                    oso_interaction_seat(oso_pickup_owner));
            fclose(log);
        }
        return 1;
    }
#endif
    /* A completed dependency may outlast the teammate who activated it.
     * Permit only the exact waiting behavior to poll through the ordinary
     * AI path. The generic proximity rule remains host-only. */
#ifdef OSO_PLUM_KEYS_H
    if (st && !(st->ulCustomBits & (GAM_C_CustBitNoAI|GAM_C_CustBitProtection)) &&
        oso_key_door_due(so)) return 1;
#endif
    if (st && !(st->ulCustomBits & blocked) &&
        (st->ulCustomBits & (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility)) ==
        (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility) &&
        (oso_native_puzzle_due(so) || oso_ly_guest_due(so))) return 1;
    if (oso_sectors.count < 2 || oso_seat() || !(live & 14u)) return 0;
    if (!st || (st->ucMiscFlags & (GAM_C_Active | GAM_C_AlwaysActive | GAM_C_Always |
        GAM_C_DesactivateAtAll | GAM_C_TooFar)) != (GAM_C_Active | GAM_C_AlwaysActive) ||
        st->otObjectPersonalType < 0 || st->otObjectPersonalType >= C_AlwaysObjectType ||
        (st->ulCustomBits & required) != required || (st->ulCustomBits & blocked) ||
        st->ucHitPoints || st->ucHitPointsMax || st->ucHitPointsMaxMax ||
        st->eInitFlagWhenOutOfZone != OI_WhenPlayerGoOutOfActionZone ||
        st->eInitFlagWhenDeadOrTaken != OI_WhenPlayerGoOutOfActionZone ||
        !st->ucTransparencyZoneMin || st->ucTransparencyZoneMin >= st->ucTransparencyZoneMax) return 0;
    obj = HIE_fn_hGetSuperObjectObject(so);
    if (!obj || obj->h_Dynam || obj->h_CollSet || obj->h_Cineinfo || !obj->h_SectInfo ||
        !obj->h_Brain || !obj->h_Brain->p_stMind || !obj->h_Brain->p_stMind->p_stIntelligence ||
        obj->h_Brain->p_stMind->p_stReflex) return 0;
    sector = fn_h_SectInfoGetCurrentSector(obj->h_SectInfo);
    /* A neighbor on an activity list alone is not a player's own sector. */
    if (!sector || sector == g_hSOCurrentMainSector || !oso_sector_set_contains(&oso_sectors, sector) ||
        !oso_sector_retained(sector)) return 0;
    radius = (float)st->ucTransparencyZoneMin;
    for (i = 1; i < 4; ++i) {
        HIE_tdstSuperObject *hero = (live & (1u << i)) ? oso_player_actor(i+1) : NULL;
        MTH3D_tdstVector delta;
        if (!hero || hero == so || !hero->hGlobalMatrix) continue;
        st = oso_std(hero);
        if (!st || !st->ucHitPoints || !(st->ucMiscFlags & GAM_C_Active) ||
            (st->ucMiscFlags & GAM_C_DesactivateAtAll)) continue;
        obj = HIE_fn_hGetSuperObjectObject(hero);
        if (!obj || !obj->h_SectInfo || fn_h_SectInfoGetCurrentSector(obj->h_SectInfo) != sector) continue;
        MTH3D_M_vSubVector(&delta,
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero)));
        if (MTH3D_M_xSqrVector(&delta) < radius * radius) return 1;
    }
#else
    (void)actor;
#endif
    return 0;
}

/* The ordinary sector-change callback runs only for the main hero.
 * Run the same object reset once on newly covered secondary areas, before
 * inserting actors. Keep objects intact where any player was still present. */
extern void __cdecl fn_vReInitActorsWhenSectorBecomesActive(HIE_tdstSuperObject *);

static void oso_sector_enter(int index, HIE_tdstSuperObject *sector)
{
    if (sector && !oso_sector_covered(&oso_previous_sectors, 0, oso_previous_sectors.count, sector) &&
        !oso_sector_covered(&oso_sectors, 0, index, sector))
        fn_vReInitActorsWhenSectorBecomesActive(sector);
}

static void oso_sector_reenter(void)
{
    int i, j;
    SECT_tdxHandleOfElementLstActivityInteraction link;
    for (i = 1; i < oso_sectors.count; ++i) {
        HIE_tdstSuperObject *root = oso_sectors.root[i];
        SECT_M_ForEachActivityNodeInActivityInteractionList(root, link, j) {
            HIE_tdstSuperObject *neighbor = SECT_GetSectorInActivityList(link);
            if (neighbor != root) oso_sector_enter(i, neighbor);
        }
        oso_sector_enter(i, root);
    }
}
#endif
