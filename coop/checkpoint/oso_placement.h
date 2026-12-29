/* A checkpoint is a single, level-local party operation. Validate every
 * occupied slot before the sidecar or any hero can be changed. */
#ifndef OSO_PLACEMENT_H
#define OSO_PLACEMENT_H

static int oso_cp_roster(HIE_tdstSuperObject **heroes,unsigned active)
{
    unsigned i,j;
    if (!active || active>15u || active!=(oso_active_roster()&15u)) return 0;
    for (i=0;i<4;i++) {
        if (!(active & (1u<<i))) {
            if (heroes[i]) return 0;
            continue;
        }
        if (!heroes[i] || heroes[i]!=oso_player_actor(i+1)) return 0;
        for (j=0;j<i;j++) if (heroes[j]==heroes[i]) return 0;
    }
    return 1;
}

static int oso_cp_decode(const char *row,MTH3D_tdstVector *p,unsigned long *key)
{
    char level[16],extra;
    int i;
    if (!strncmp(row,"CP2 ",4)) {
        if (sscanf(row,"CP2 %15s %lu %f %f %f %f %f %f %f %f %f %f %f %f %c",level,key,
                   &p[0].xX,&p[0].xY,&p[0].xZ,&p[1].xX,&p[1].xY,&p[1].xZ,
                   &p[2].xX,&p[2].xY,&p[2].xZ,&p[3].xX,&p[3].xY,&p[3].xZ,&extra)!=14) return 0;
    } else {
        if (strncmp(row,"CP1 ",4) ||
            sscanf(row,"CP1 %15s %lu %f %f %f %f %f %f %c",level,key,
                   &p[0].xX,&p[0].xY,&p[0].xZ,&p[1].xX,&p[1].xY,&p[1].xZ,&extra)!=8) return 0;
        /* Legacy pairs inherit their original P1/P2 split on expansion. */
        p[2]=p[0];
        p[3]=p[1];
    }
    if (!*key || _stricmp(level,g_stEngineStructure.szLevelName) || !SECT_hFatherSector) return 0;
    for (i=0;i<4;i++) if (!oso_cp_valid(p[i])) return 0;
    return 1;
}

static int oso_cp_target(MTH3D_tdstVector point)
{
    return SECT_hFatherSector && oso_cp_valid(point) &&
           SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&point)!=NULL;
}

static int oso_cp_source(unsigned bit,unsigned active)
{
    int i;
    for (i=0;i<4;i++) if (bit==(1u<<i) && (bit&active)) return i;
    return -1;
}

/* A native restore previously disabled all later proximity markers. Keep
 * the accepted poses only, never actor pointers. The source of a CP1/CP2
 * record is unknown, so a restored party must arrive from traversed floor
 * outside a different marker before taking another proximity save. */
static struct {
    int active;
    MTH3D_tdstVector point[4];
} oso_cp_origin;

static void oso_cp_remember_origin(const MTH3D_tdstVector *pos)
{
    memcpy(oso_cp_origin.point,pos,sizeof oso_cp_origin.point);
    oso_cp_origin.active=1;
}

static int oso_cp_overlap_positions(MTH3D_tdstVector *pos,unsigned active,
                                    MTH3D_tdstVector anchor,OsoStand *floor,
                                    const int *supported,unsigned long saved_at)
{
    int i,owner=-1;
    OsoStand *fallback=NULL;
    unsigned safe=0;
    if (!active || active>15u || active!=(oso_active_roster()&15u) ||
        oso_dead_mask() || oso_life_wiped() || !oso_cp_valid(anchor)) return -1;
    /* The marker radius is 1.5. An accepted support sample can be up to
     * another 2 units behind its owner. Exclude that whole restored area. */
    if (oso_cp_origin.active) for (i=0;i<4;i++)
        if (oso_cp_distance(anchor,oso_cp_origin.point[i])<=3.5*3.5) return -1;
    for (i=0;i<4;i++) {
        OsoStand *prior;
        if (!(active&(1u<<i)) || !supported[i] || oso_cp_distance(anchor,pos[i])>2.25 ||
            !oso_cp_target(pos[i]) || !(prior=oso_last_support(i,&floor[i])) ||
            !oso_cp_target(prior->pos)) continue;
        safe|=1u<<i;
        /* A previous capture consumed this approach for the entire party.
         * Keep idle teammates' safe poses, but only a new outside support
         * sample can own a return. First contact still permits spawn saves. */
        if ((saved_at && prior->tick<=saved_at) ||
            ((saved_at || oso_cp_origin.active) && oso_cp_distance(anchor,prior->pos)<=2.25)) continue;
        if (owner<0) {
            owner=i;
            fallback=prior;
        }
    }
    if (!fallback) return -1;
    for (i=0;i<4;i++) if (!(safe&(1u<<i))) pos[i]=fallback->pos;
    return owner;
}

/* Reserve the script target for the player who triggered it. Other live
 * seats can keep nearby supported positions. Vacant slots inherit the exact
 * marker, never a departed player's old coordinates. */
static int oso_cp_script_positions(MTH3D_tdstVector *p,unsigned active,int owner,
                                   MTH3D_tdstVector anchor,OsoStand *floor,const int *supported)
{
    MTH3D_tdstVector fallback=anchor;
    OsoStand *neighbor;
    unsigned dead=oso_dead_mask();
    int i;
    if (owner<0 || owner>=4 || !(active & (1u<<owner)) || !oso_cp_target(anchor)) return 0;
    if (supported[owner] && !(dead & (1u<<owner)) &&
        (neighbor=oso_last_support(owner,&floor[owner])) &&
        oso_cp_distance(neighbor->pos,anchor)<4.0 && oso_cp_distance(neighbor->pos,anchor)>0.25 &&
        oso_cp_target(neighbor->pos)) fallback=neighbor->pos;
    for (i=0;i<4;i++) {
        unsigned bit=1u<<i;
        if (i==owner || !(active&bit)) p[i]=anchor;
        else if ((dead&bit) || !supported[i] || oso_cp_distance(p[i],anchor)>=4.0 ||
                 !oso_cp_target(p[i])) p[i]=fallback;
    }
    return 1;
}

#if defined(OSO_PICKUPS_H) && defined(OSO_HAS_ENTRY) && defined(OSO_CREDIT_H)
#define OSO_CP_CAGE_GRANT 1
/* The pickup observer owns the verified 0-to-1 transition and byte
 * increment. A preloaded bit alone cannot schedule a rescue checkpoint. */
static unsigned long oso_cp_saved_cage[OSO_CAGE_COUNT];

static unsigned long oso_cp_cage_due(unsigned index)
{
    unsigned word;
    unsigned long grant;
    const OsoCageProfile *p;
    if (index>=OSO_CAGE_COUNT) return 0;
    grant=oso_cage_granted_at[index];
    p=oso_cage_profiles+index;
    if (!grant || grant==oso_cp_saved_cage[index] ||
        _stricmp(g_stEngineStructure.szLevelName,p->level) || !oso_world_required() ||
        !oso_world_cell_value((p->key-1)/32,&word) || !(word&oso_lum_mask(p->key,1))) return 0;
    return grant;
}

static int oso_cp_cage_pending(void)
{
    unsigned i;
    for (i=0;i<OSO_CAGE_COUNT;++i) if (oso_cp_cage_due(i)) return 1;
    return 0;
}

/* Learn_10 gate 77 moves only after a real contact with the fixed
 * yellow Lum. A held World bit on return is not a new pickup. */
extern unsigned long oso_first_gate_lum_tick(void);
static unsigned long oso_cp_gate_started,oso_cp_gate_finished,oso_cp_gate_saved;

static void oso_cp_gate_edge(unsigned long from,unsigned long to)
{
    unsigned long grant=oso_first_gate_lum_tick();
    if (grant && from==2 && to==4) {
        oso_cp_gate_started=grant;
        oso_cp_gate_finished=0;
    } else {
        oso_cp_gate_finished=from==4 && to==3 && grant==oso_cp_gate_started ? grant : 0;
        oso_cp_gate_started=0;
    }
}

static unsigned long oso_cp_gate_due(void)
{
    unsigned word;
    unsigned long grant=oso_cp_gate_finished;
    if (!grant || grant==oso_cp_gate_saved || grant!=oso_first_gate_lum_tick() ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        !oso_world_required() || oso_yellow_award(81)!=1 || oso_yellow_count()<1 ||
        !oso_world_cell_value(26,&word) || !(word&128u) ||      /* rescue 840 */
        !oso_world_cell_value(43,&word) || !(word&4194304u) ||  /* Lum 1399 */
        !oso_world_cell_value(36,&word) || !(word&2097152u))    /* grille 1174 */
        return 0;
    return grant;
}
#endif

/* Keep the transport clock separate from native startup. An adapter may
 * report absent (-1), observed but waiting (0), or safely released (1).
 * Never turn a later unrelated reflex into a successful recovery. The map
 * name is a constant from the adapter registration, not a mutable engine
 * buffer. No pointer from this process is written to the checkpoint. */
enum OsoCpOpening {
    OSO_CP_OPEN_OFF, OSO_CP_OPEN_ARMED, OSO_CP_OPEN_WAITING,
    OSO_CP_OPEN_READY, OSO_CP_OPEN_INVALID
};
static struct {
    enum OsoCpOpening stage;
    const char *level;
    int (*status)(void);
    unsigned frames,limit;
    unsigned long owner;
    uint64_t lease;
} oso_cp_opening;

static void oso_cp_open_arm(const char *level,int (*status)(void),unsigned limit)
{
    if (oso_cp_opening.stage || !status || !limit ||
        _stricmp(g_stEngineStructure.szLevelName,level) || !g_stEngineStructure.g_hMainActor ||
        !(oso_active_roster()&1u) || oso_player_actor(1)!=g_stEngineStructure.g_hMainActor) return;
    oso_cp_opening.stage=OSO_CP_OPEN_ARMED;
    oso_cp_opening.level=level;
    oso_cp_opening.status=status;
    oso_cp_opening.limit=limit;
    oso_cp_opening.frames=0;
    oso_cp_opening.owner=oso_owner_id(0);
    oso_cp_opening.lease=oso_actor_generation(1);
}

static int oso_cp_open_same(void)
{
    return !_stricmp(g_stEngineStructure.szLevelName,oso_cp_opening.level) &&
           (oso_active_roster()&1u) && oso_player_actor(1) &&
           oso_player_actor(1)==g_stEngineStructure.g_hMainActor &&
           oso_cp_opening.owner==oso_owner_id(0) && oso_cp_opening.lease==oso_actor_generation(1);
}

static int oso_cp_open_wait(void)
{
    int signal;
    if (!oso_cp_opening.stage) return 0;
    if (oso_cp_opening.stage==OSO_CP_OPEN_INVALID || !oso_cp_open_same()) return 1;
    signal=oso_cp_opening.status();
    if (signal<0) {
        /* No recognized intro on the first update keeps ordinary restore.
         * Once observed, losing the sequence must reject that placement. */
        oso_cp_opening.stage=oso_cp_opening.stage==OSO_CP_OPEN_ARMED ?
                             OSO_CP_OPEN_OFF : OSO_CP_OPEN_INVALID;
    } else if (!signal) oso_cp_opening.stage=OSO_CP_OPEN_WAITING;
    else if (oso_cp_opening.stage==OSO_CP_OPEN_ARMED)
        oso_cp_opening.stage=OSO_CP_OPEN_INVALID;
    else oso_cp_opening.stage=OSO_CP_OPEN_READY;
    return oso_cp_opening.stage && oso_cp_opening.stage!=OSO_CP_OPEN_READY;
}

/* Bound by publication attempts too, even if an encounter suspends life ticks. */
static int oso_cp_open_hold(void)
{
    return oso_cp_opening.stage && oso_cp_opening.stage!=OSO_CP_OPEN_INVALID &&
           ++oso_cp_opening.frames<=oso_cp_opening.limit && oso_cp_open_same() && !oso_life_wiped();
}

/* Water_10 and Learn_30 enter reflex 14 before the first script placement.
 * Learn_30 #75 I1 waits a frame, then fixes MainActor at its own position.
 * I4 keeps moving the hero; wait for the portal AND the hero to release. */
enum OsoCpFlight {
    OSO_FLIGHT_START, OSO_FLIGHT_MOVIE, OSO_FLIGHT_PORTAL, OSO_FLIGHT_JUMP,
    OSO_FLIGHT_LAUNCHED, OSO_FLIGHT_FALL, OSO_FLIGHT_RESET, OSO_FLIGHT_READY,
    OSO_FLIGHT_INVALID
};
static enum OsoCpFlight oso_cp_flight;

static int oso_cp_flight_status(void)
{
    if (oso_cp_flight==OSO_FLIGHT_START || oso_cp_flight==OSO_FLIGHT_INVALID) return -1;
    return oso_cp_flight==OSO_FLIGHT_READY && oso_reflex(g_stEngineStructure.g_hMainActor,4);
}

/* GLob_10 starts with a signed -1 in World[43]. The entrance (#37)
 * moves Ray before the level controller (#22) finishes initialization.
 * Withhold the first publication through both scripts. The ordinary
 * checkpoint reader must still resolve every actor, counter and owner. */
static struct {
    void *entrance;
    unsigned step;
} oso_glob_open;

static int oso_cp_glob_status(void)
{
    /* Restore runs before the publication hold. Once all attempts have
     * elapsed, let the hold reject even a newly completed sequence. */
    if (oso_cp_opening.frames>=oso_cp_opening.limit) return 0;
    if (!oso_glob_open.step) return -1;
    return oso_glob_open.step==9 && oso_reflex(g_stEngineStructure.g_hMainActor,4);
}

static void oso_cp_glob_edge(void *actor,long id,long family,long model,
                             int reflex,unsigned long from,unsigned long to)
{
    static const struct {
        unsigned char id,family,model,from,to;
    } sequence[]={
        {1,0,0,1,14}, {37,18,35,1,4}, {1,0,0,14,3},
        {1,0,0,3,2}, {37,18,35,4,2}, {1,0,0,2,14},
        {1,0,0,14,4}, {37,18,35,2,3}, {22,2,21,1,2}
    };
    unsigned i=oso_glob_open.step;
    if (id==1) {
        if (!reflex || actor!=g_stEngineStructure.g_hMainActor) return;
    } else if (reflex || (id!=37 && id!=22)) return;
    if (!actor || i>=sizeof sequence/sizeof *sequence ||
        id!=sequence[i].id || family!=sequence[i].family || model!=sequence[i].model ||
        from!=sequence[i].from || to!=sequence[i].to ||
        (id==37 && i!=1 && actor!=oso_glob_open.entrance) ||
        (id!=1 && actor==g_stEngineStructure.g_hMainActor) ||
        (id==22 && actor==oso_glob_open.entrance)) {
        oso_cp_opening.stage=OSO_CP_OPEN_INVALID;
        return;
    }
    if (id==37 && i==1) oso_glob_open.entrance=actor;
    ++oso_glob_open.step;
}


/* Reset with the director. Only authored cage initialization opens
 * capture; accepted release switch, later edges or key 958 close it. */
enum { OSO_GLOB_UNKNOWN, OSO_GLOB_IDLE, OSO_GLOB_CLOSED };
static int oso_glob_capture;
static int oso_glob_next(int prior,long id,long family,long model,
                         unsigned long from,unsigned long to)
{
    if (id==35) return OSO_GLOB_CLOSED;
    if (id!=36) return prior;
    if (prior==OSO_GLOB_UNKNOWN && family==25 && model==34 && from==1 && to==2)
        return OSO_GLOB_IDLE;
    return OSO_GLOB_CLOSED;
}

static void oso_cp_open_edge(void *actor,long id,long family,long model,
                             int reflex,unsigned long from,unsigned long to)
{
    int learn30;
    if (!reflex && (id==35 || id==36) &&
        !_stricmp(g_stEngineStructure.szLevelName,"GLob_10"))
        oso_glob_capture=oso_glob_next(oso_glob_capture,id,family,model,from,to);
#ifdef OSO_CP_CAGE_GRANT
    if (!reflex && actor && id==77 && family==27 && model==40 &&
        !_stricmp(g_stEngineStructure.szLevelName,"Learn_10")) oso_cp_gate_edge(from,to);
#endif
    if (oso_cp_opening.stage && oso_cp_opening.status==oso_cp_glob_status) {
        oso_cp_glob_edge(actor,id,family,model,reflex,from,to);
        return;
    }
    if (!oso_cp_opening.stage || oso_cp_opening.status!=oso_cp_flight_status) return;
    learn30=!_stricmp(oso_cp_opening.level,"Learn_30");
    if (learn30 && !reflex && actor && id==75 && family==28 && model==39) {
        if (oso_cp_flight==OSO_FLIGHT_MOVIE && from==1 && to==4)
            oso_cp_flight=OSO_FLIGHT_PORTAL;
        else if (oso_cp_flight==OSO_FLIGHT_LAUNCHED && from==4 && to==7)
            oso_cp_flight=OSO_FLIGHT_FALL;
        else if (from==1 || from==4)
            oso_cp_flight=OSO_FLIGHT_INVALID;
        return;
    }
    if (!reflex || id!=1 || family || model || actor!=g_stEngineStructure.g_hMainActor) return;
    if (oso_cp_flight==OSO_FLIGHT_START && from==1 && to==14)
        oso_cp_flight=OSO_FLIGHT_MOVIE;
    else if (oso_cp_flight==(learn30 ? OSO_FLIGHT_PORTAL : OSO_FLIGHT_MOVIE) && from==14 && to==5)
        oso_cp_flight=OSO_FLIGHT_JUMP;
    else if (oso_cp_flight==OSO_FLIGHT_JUMP && from==5 && to==3)
        oso_cp_flight=learn30 ? OSO_FLIGHT_LAUNCHED : OSO_FLIGHT_FALL;
    /* A distant Learn_30 restart can go straight into free fall without
     * #75. Never accept that shortcut after observing the arrival branch. */
    else if (learn30 && oso_cp_flight==OSO_FLIGHT_MOVIE && from==14 && to==3)
        oso_cp_flight=OSO_FLIGHT_FALL;
    else if (oso_cp_flight==OSO_FLIGHT_FALL && from==3 && to==1)
        oso_cp_flight=OSO_FLIGHT_RESET;
    else if (oso_cp_flight==OSO_FLIGHT_RESET && from==1 && to==4)
        oso_cp_flight=OSO_FLIGHT_READY;
    else oso_cp_flight=OSO_FLIGHT_INVALID;
}
#endif
