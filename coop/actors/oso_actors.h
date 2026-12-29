#ifndef OSO_ACTORS_H
#define OSO_ACTORS_H
#include <stdint.h>
uint64_t oso_clone_allocation(unsigned seat);
uint64_t oso_actor_generation(int seat);
uint64_t oso_reserved_main_generation(void *actor);
void *oso_player_actor(int seat);
unsigned oso_active_roster(void);
unsigned oso_fresh_clones(void);
unsigned oso_new_guests(void);
#ifdef RAYMAN2_REGRESS
uint64_t oso_plum_allocation(unsigned *pending);
#endif
unsigned long oso_owner_id(unsigned index);
unsigned oso_actor_keys(int seat);
unsigned oso_bound_key(void *entry);
unsigned oso_actor_yaw(int seat);
unsigned oso_actor_anim(int seat);
int oso_player_position(int seat, double *x, double *y, double *z);
void *oso_actor2(void);
int oso_player2(double *x, double *y, double *z);
int oso_reflex(void *main, unsigned ordinal);
void oso_lead_edge(void *actor,const char *level,long id,long family,long model,
                   int reflex,unsigned long from,unsigned long to,unsigned long count);
int oso_seed_swimmer(void *recipient,void *source_actor,int remote);
char *oso_bank_swim_grant(void *actor);
void oso_actor_tick(void *main);
void oso_actor_recovered(unsigned seat,void *actor);
int oso_actor_enter(void *actor);
void oso_pad_leave(void);
int oso_shell_active(void);
int oso_shell_staged(void *actor);
int oso_shell_native_loss(void *actor);
void *oso_shell_vehicle(void);
int oso_ski_active(void);
int oso_ski_staged(void *actor);
void *oso_ski_vehicle(void);
int oso_mine_active(void);
int oso_mine_staged(void *actor);
void *oso_mine_vehicle(void);
int oso_razor_recovery_active(void);
int oso_razor_recovery_staged(void *actor);
int oso_razor_vehicle_main(void);
void oso_razor_flight_reset(void);
void *oso_bonus_template(void *main);
int oso_bonus_stage(void *actor);
int oso_bonus_shared_runner(void);
unsigned long oso_bonus_sample(unsigned seat,unsigned *keys);
void oso_bonus_input(void);
int oso_bonus_replay(void *source);

#ifdef OSO_ACTORS_IMPLEMENTATION
#include "oso_net.h"
#include "oso_actor_io.h"
#include "IPT/IPT.h"
#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"
#include <stdlib.h>
#include <math.h>
extern unsigned oso_player_keys(int seat);
extern unsigned long oso_snapshot_epoch(void);
extern void oso_drop_interactions(void *actor);
extern int oso_has_interaction(void *actor);
extern void oso_forget_dialogue(void *actor);
extern unsigned oso_chair_prepare(OsoSeats *,const OsoSeatFrame *);
extern void oso_departure_inputs(const OsoSeatFrame *,const OsoInputAge [4]);
extern unsigned oso_departure_route(void *,unsigned *,unsigned *,unsigned *);

/* Procedur.c writes these globals during the AI's analog movement action.
   Swap the whole pad context across the actor step including its inertia. */
extern MTH3D_tdstVector IPT_g_FieldPadGlobalVector;
extern short IPT_g_FieldPadHorizontalAxis, IPT_g_FieldPadVerticalAxis;
extern float IPT_g_FieldPadAnalogForce, IPT_g_FieldPadTrueAnalogForce, IPT_g_FieldPadRotationAngle;
extern int IPT_g_FieldPadSector;
typedef struct {
    MTH3D_tdstVector vector;
    float force, raw, angle, oldx, oldy;
    short ax, ay;
    int sector;
    long cx, cy;
    unsigned char reset;
    OsoPadCalibration calibration;
} OSO_Pad;

static void oso_reset_pad(OSO_Pad *pad)
{
    memset(pad,0,sizeof *pad);
    pad->calibration=oso_pad_neutral();
}

typedef struct {
    struct tdstBrain_ brain;
    AI_tdstMind mind;
    AI_tdstIntelligence intel[2];
    AI_tdstActionTable tables[2];
    AI_tdstActionTableEntry entries[2][256];
    AI_tdstDsgMem dsg;
    union { double align; char data[65536]; } vars, initial;
    OSO_Pad pad;
} OsoClone;

/* Always.c borrows the source model and private brain synchronously. */
static struct tdstAlwaysModelList_ *oso_source;
static OsoClone oso_clones[4], *oso_allocating;
static OsoSeats oso_native;
static unsigned oso_connected;
/* Allocation, not socket presence. A delayed or retried allocation can
 * occur after the corresponding seat first appeared in the roster. */
static unsigned oso_allocated;
static unsigned oso_joined;
unsigned oso_new_guests(void) { return oso_joined & oso_fresh_clones(); }
unsigned oso_fresh_clones(void) { return oso_allocated & oso_connected; }
static unsigned long oso_owners[4];
static int oso_presence_seen;
unsigned long oso_owner_id(unsigned index) { return index<4 ? oso_owners[index] : 0; }
unsigned oso_active_roster(void) { return oso_connected; }
/* A zero mask after the first presence or seat update is meaningful.
 * Before either update leave the native startup fallback alone. */
int oso_pickup_roster_known(void)
{
    return oso_connected || oso_presence_seen || oso_native.seen;
}
#ifdef RAYMAN2_REGRESS
#include "oso_plum_presence.h"
#endif
static OsoInputAge oso_inputs[4];
static OsoInputAge oso_applied[4];
void oso_take_clone_sample(int seat, unsigned long *generation, unsigned long *seq)
{
    if (seat < 2 || seat > 4) return;
    OsoInputAge *sample = &oso_applied[seat-1];
    if (sample->sampled) {
        *generation = sample->generation;
        *seq = sample->seq;
        sample->sampled = 0;
    }
}
static uint64_t oso_serial;
#ifdef RAYMAN2_REGRESS
/* Synchronous read at the two host callbacks. No seat storage escapes. */
uint64_t oso_plum_allocation(unsigned *pending)
{
    *pending=oso_native.joining;
    return oso_serial;
}
#endif
static unsigned oso_stepping;

static const OsoInputAge *oso_axis_sample(unsigned seat)
{
#ifdef RAYMAN2_REGRESS
    if (seat==1) {
        extern const OsoInputAge *oso_primary_axis(void);
        return oso_primary_axis();
    }
#endif
    return &oso_applied[seat-1];
}

/* Return 1 for the submitted viewport, -1 for a clone using the host
   camera's parallel axes, or 0 to leave the native choice untouched.
   The host's physical camera position belongs to just one hero. It
   cannot be used as the radial origin of every clone's joystick. */
int oso_control_heading(void *actor,float *x,float *y)
{
    unsigned seat=oso_stepping,heading=0;
    if (!actor || oso_seat() || oso_scene_active()) return 0;
    if (seat>=2 && seat<=4 && actor==oso_player_actor((int)seat)) {
        const OsoInputAge *sample=oso_axis_sample(seat);
        if (sample->sampled) heading=sample->heading;
        if (!heading) return -1;
    }
#ifdef RAYMAN2_REGRESS
    else if (!seat && actor==oso_player_actor(1)) {
        const OsoInputAge *sample=oso_axis_sample(1);
        if (sample->sampled) heading=sample->heading;
    }
#endif
    return oso_decode_camera_axis(heading,x,y);
}
void oso_actor_recovered(unsigned seat,void *actor)
{
    unsigned i;
    if (seat<2 || seat>4 || oso_stepping || oso_seat() || !(oso_connected & oso_seat_bit(seat))) return;
    i=seat-1;
    if (oso_recovered_input(&oso_native,seat,actor,&oso_inputs[i],&oso_applied[i]))
        oso_reset_pad(&oso_clones[i].pad);
}
static unsigned long oso_actor_epoch;
static OsoHandoff oso_handoff[4];
static OsoIdleArrival oso_idle_arrivals[4];
static int oso_entering;
static int oso_locked;
extern int oso_control_sequence(void);
extern int oso_scripted_entry(void);
extern long oso_entry_controller(void);
extern unsigned oso_arrival_input_hold(void);
extern unsigned oso_campaign_deaths(void);

static AI_tdstIntelligence *oso_copy_intel(OsoClone *c, AI_tdstIntelligence *s, int slot)
{
    if (!s) return NULL;
    c->intel[slot] = *s;
    if (s->p_stActionTable) {
        c->tables[slot] = *s->p_stActionTable;
        if (c->tables[slot].ucNbEntries && !c->tables[slot].p_stEntry) return NULL;
        if (c->tables[slot].ucNbEntries)
            memcpy(c->entries[slot], c->tables[slot].p_stEntry,
                   c->tables[slot].ucNbEntries * sizeof(AI_tdstActionTableEntry));
        c->tables[slot].p_stEntry = c->entries[slot];
        c->intel[slot].p_stActionTable = &c->tables[slot];
    }
    return &c->intel[slot];
}

static int oso_copy_brain(OsoClone *c, struct tdstBrain_ *s)
{
    unsigned long size;
    if (!s || !s->p_stMind) return 0;
    c->brain = *s;
    c->mind = *s->p_stMind;
    c->brain.p_stMind = &c->mind;
    c->mind.p_stIntelligence = oso_copy_intel(c, c->mind.p_stIntelligence, 0);
    c->mind.p_stReflex = oso_copy_intel(c, c->mind.p_stReflex, 1);
    if ((s->p_stMind->p_stIntelligence && !c->mind.p_stIntelligence) ||
        (s->p_stMind->p_stReflex && !c->mind.p_stReflex)) return 0;
    if (!c->mind.p_stDsgMem) return 1;
    c->dsg = *c->mind.p_stDsgMem;
    if (!c->dsg.p_p_stDsgVar || !*c->dsg.p_p_stDsgVar) return 0;
    size = (*c->dsg.p_p_stDsgVar)->ulSize;
    if (size > sizeof c->vars.data || !c->dsg.p_cDsgMemBuffer) return 0;
    memcpy(c->vars.data, c->dsg.p_cDsgMemBuffer, size);
    c->dsg.p_cDsgMemBuffer = c->vars.data;
    if (c->dsg.p_cDsgMemBufferInit) {
        memcpy(c->initial.data, c->dsg.p_cDsgMemBufferInit, size);
        c->dsg.p_cDsgMemBufferInit = c->initial.data;
    }
    c->mind.p_stDsgMem = &c->dsg;
    return 1;
}


static FILE *oso_actor_file(const char *file, const char *mode)
{
    const char *dir = getenv("OSO_DIR");
    char path[4096];
    if (!dir || !*dir || strlen(dir) + strlen(file) + 2 > sizeof path) return NULL;
    sprintf(path, "%s/%s", dir, file);
    if (!strcmp(mode,"rb")) return oso_read_snapshot(path);
    return fopen(path, mode);
}

FILE *oso_open_driver_snapshot(void)
{
    return oso_actor_file("drivers.txt","rb");
}

void *oso_player_actor(int seat)
{
    if (!(oso_connected & oso_seat_bit((unsigned)seat))) return NULL;
    return oso_seat_actor(&oso_native, (unsigned)seat);
}

/* Per-seat allocation counters survive pool teardown and lease reuse.
 * Removal clears the seat binding; zero also means counter exhausted. */
static uint64_t oso_clone_serial[4];
static void oso_clone_created(unsigned seat)
{
    uint64_t *serial=&oso_clone_serial[seat-1];
    if (*serial!=UINT64_MAX) ++*serial;
}

uint64_t oso_clone_allocation(unsigned seat)
{
    uint64_t serial;
    if (!oso_seat_bit(seat) || seat==oso_native.local || !oso_player_actor((int)seat)) return 0;
    serial=oso_clone_serial[seat-1];
    return serial==UINT64_MAX ? 0 : serial;
}

uint64_t oso_actor_generation(int seat)
{
    if (!oso_player_actor(seat)) return 0;
    return oso_native.slot[seat - 1].lease;
}

#ifdef OSO_CONTACT_GUEST
/* A relay generation alone cannot distinguish a reallocated local hero. */
/* A current table can be temporarily invisible to oso_player_actor.
 * Otherwise only the very next seats_open allocation may qualify. */
uint64_t oso_water_opening_lease(unsigned long epoch)
{
    if (!epoch || oso_seat()!=1) return 0;
    if (oso_actor_epoch==epoch && oso_native.hero && oso_native.local==1)
        return oso_native.localLease;
    return oso_serial+1;
}

uint64_t oso_pending_local_lease(int local,unsigned long epoch,const char *map)
{
    if (local<1 || local>4 || local!=oso_seat() || !epoch || oso_actor_epoch!=epoch ||
        oso_native.local!=(unsigned)local || !oso_native.hero ||
        oso_native.hero!=g_stEngineStructure.g_hMainActor ||
        oso_native.hero!=oso_player_actor(local) ||
        oso_native.localLease!=oso_actor_generation(local) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        GAM_g_bInGameMenu || GAM_g_bEngineFrozen || !map ||
        _stricmp(g_stEngineStructure.szLevelName,map)) return 0;
    return oso_native.localLease;
}
#endif

#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
/* Reject a previous epoch's still-allocated main actor before actor_tick
 * has reopened its seats. A reserved template is never a guest lease. */
uint64_t oso_guide_local_lease(int seat,unsigned long epoch)
{
    if (seat<1 || seat>4 || seat!=oso_seat() || !epoch || oso_actor_epoch!=epoch ||
        oso_native.local!=(unsigned)seat || !oso_native.hero ||
        oso_native.hero!=g_stEngineStructure.g_hMainActor ||
        oso_native.hero!=oso_player_actor(seat) ||
        oso_native.localLease!=oso_actor_generation(seat) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        GAM_g_bInGameMenu || GAM_g_bEngineFrozen ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10")) return 0;
    return oso_native.localLease;
}
#endif
/* Identity only. During a relay reservation P1's native template keeps
 * its lease but is neither a player nor a survivor until ready again. */
uint64_t oso_reserved_main_generation(void *actor)
{
    if (!actor || oso_seat() || (oso_connected&1u) || !oso_owners[0] ||
        oso_native.local!=1 || oso_native.hero!=actor || oso_native.slot[0].actor!=actor ||
        oso_native.slot[0].lease!=oso_native.localLease) return 0;
    return oso_native.localLease;
}

unsigned oso_actor_keys(int seat)
{
    if (!oso_player_actor(seat)) return 0;
    return oso_native.slot[seat - 1].current & OSO_BUTTONS;
}

/* Encode the azimuth of the first basis vector, preserving zero as
   "unavailable". Rotation corrections turn the whole basis about Z. */
unsigned oso_actor_yaw(int seat)
{
    HIE_tdstSuperObject *actor = oso_player_actor(seat);
    MTH3D_tdstVector x, y, z;
    double angle;
    if (!actor || !actor->hGlobalMatrix) return 0;
    POS_fn_vGetRotationMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(actor), &x, &y, &z);
    if (!(x.xX * x.xX + x.xY * x.xY > 0.000001f)) return 0;
    angle = atan2((double)x.xY, (double)x.xX);
    if (!isfinite(angle)) return 0;
    return 1u + ((unsigned)((angle + 6.283185307179586) *
                            (65536.0 / 6.283185307179586) + 0.5) & 65535u);
}

static unsigned oso_pose(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    tdstAnim3d *clip;
    if (!actor || !HIE_fn_hGetSuperObjectObject(actor)) return 0;
    data = M_GetMSHandle(actor, 3dData);
    if (!data || !(state = fn_h3dDataGetCurrentState(data))) return 0;
    clip = fn_p_stGetAnimInState(state);
    return clip ? oso_pack_anim(clip->uwNumOfA3dGENERAL,
        fn_uw3dDataGetCurrentFrame(data), clip->uwNumberOfFrames) : 0;
}

unsigned oso_actor_anim(int seat)
{
    return oso_pose(oso_player_actor(seat));
}

/* Only for KEYS. PlayAnim publishes the next cursor after computing the
 * current matrices. On the final step that cursor is the frame count.
 * Use the final decoded pose only when it belongs to this exact clip.
 * Leave simulation, local animation, events and vehicle sampling alone. */
unsigned oso_actor_wire_anim(int seat)
{
    HIE_tdstSuperObject *actor=oso_player_actor(seat);
    unsigned ordinary=oso_pose(actor);
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    tdstAnim3d *clip;
    tdstFrame3d *decoded;
    unsigned count;
    if (ordinary || !actor || !HIE_fn_hGetSuperObjectObject(actor)) return ordinary;
    data=M_GetMSHandle(actor,3dData);
    if (!data || data->ucFlagEndOfAnim!=1 || data->ucFlagEndState ||
        data->bStateJustModified || data->bSkipCurrentFrame ||
        !(state=fn_h3dDataGetCurrentState(data)) ||
        !(clip=fn_p_stGetAnimInState(state))) return 0;
    count=clip->uwNumberOfFrames;
    if (count<2 || fn_uw3dDataGetCurrentFrame(data)!=count || data->sLastFrame<0 ||
        (unsigned)data->sLastFrame!=count-1) return 0;
    decoded=fn_p_st3dDataGetCurrentFrame(data);
    if (!decoded || decoded->p_stAnim!=clip || decoded->ucMatrixUpdated!=1 ||
        decoded->uwFrameNumber!=count-1) return 0;
    /* An absent air or swim sample is meaningful to guest prediction. */
    if (clip->uwNumOfA3dGENERAL<30 || clip->uwNumOfA3dGENERAL>42) return 0;
    return oso_pack_anim(clip->uwNumOfA3dGENERAL,decoded->uwFrameNumber,count);
}


unsigned oso_vehicle_anim(void *actor)
{
    return oso_pose(actor);
}

/* Legacy callers expect the other actor even on the seat-two client. */
void *oso_actor2(void)
{
    return oso_player_actor(oso_native.local == 2 ? 1 : 2);
}

int oso_player_position(int seat, double *x, double *y, double *z)
{
    HIE_tdstSuperObject *actor = oso_player_actor(seat);
    MTH3D_tdstVector *pos;
    if (!actor || !x || !y || !z || !HIE_fn_hGetSuperObjectGlobalMatrix(actor)) return 0;
    pos = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(actor));
    if (!pos) return 0;
    *x = pos->xX;
    *y = pos->xY;
    *z = pos->xZ;
    return 1;
}

int oso_player2(double *x, double *y, double *z)
{
    return oso_player_position(oso_native.local == 2 ? 1 : 2, x, y, z);
}

static void oso_swap_pad(OSO_Pad *pad)
{
    oso_swap_calibration(&pad->calibration);
#define OSO_SWAP(t,n,m) do { t tmp = AI_PAD_##n; AI_PAD_##n = pad->m; pad->m = tmp; } while (0)
    OSO_SWAP(float, xPrevX, oldx);
    OSO_SWAP(float, xPrevY, oldy);
    OSO_SWAP(long, lCurXValue, cx);
    OSO_SWAP(long, lCurYValue, cy);
    OSO_SWAP(unsigned char, bResetInertia, reset);
#undef OSO_SWAP
#define OSO_SWAP(t,n,m) do { t tmp = IPT_g_FieldPad##n; IPT_g_FieldPad##n = pad->m; pad->m = tmp; } while (0)
    OSO_SWAP(MTH3D_tdstVector, GlobalVector, vector);
    OSO_SWAP(short, HorizontalAxis, ax);
    OSO_SWAP(short, VerticalAxis, ay);
    OSO_SWAP(float, AnalogForce, force);
    OSO_SWAP(float, TrueAnalogForce, raw);
    OSO_SWAP(float, RotationAngle, angle);
    OSO_SWAP(int, Sector, sector);
#undef OSO_SWAP
}

static unsigned oso_key(IPT_tdstEntryElement *e)
{
    unsigned long i;
    IPT_tdstKeyWordElement *k = e->d_stKeyWordElementArray;
    if (e == AI_PAD_hKeyUp) return 1;
    if (e == AI_PAD_hKeyDown) return 2;
    if (e == AI_PAD_hKeyLeft) return 4;
    if (e == AI_PAD_hKeyRight) return 8;
    for (i = 1; k && i < e->ulNumberOfKeyWordElement; ++i) {
        /* Match IPT_Anal.c's low-byte dispatch. GOG uses 0xf006 for KeyPressed. */
        if ((k[i-1].u_ElementUnion.swKeyWord & 0xff) != 6) continue;
        {
            unsigned bit = oso_control_bit((unsigned short)k[i].u_ElementUnion.swKey);
            if (bit) return bit;
        }
    }
    return 0;
}

unsigned oso_bound_key(void *entry)
{
    return entry ? oso_key((IPT_tdstEntryElement *)entry) : 0;
}

#include "oso_driver_pad.h"
#include "oso_razor_driver.h"
extern void *oso_razor_recovery_template(OsoSeats *,void *);
extern int oso_razor_recovery_prepare(OsoSeats *,OsoSeatFrame *,const unsigned long [4]);
extern int oso_razor_recovery_apply(OsoSeats *,const OsoSeatFrame *);
#include "oso_ski_ride.h"
#include "oso_mine_ride.h"
#include "oso_shell_exit.h"
static IPT_tdstEntryElement oso_saved[1024];
static unsigned long oso_count;
static unsigned long oso_steps;
/* Log the axis actually used after normalization, before the horizontal
   matrix multiplication. Keep the existing MOVE1 file format intact. */
void oso_record_axis(float x,float y)
{
    static int checked;
    static FILE *out;
    unsigned seat=oso_stepping ? oso_stepping : 1;
    const OsoInputAge *sample;
    if (!checked) {
        const char *path=getenv("OSO_HEADING_LOG");
        checked=1;
        if (path && *path) out=fopen(path,"ab");
    }
    if (!out || seat>4) return;
    sample=oso_axis_sample(seat);
    fprintf(out,"HEADING1 %lu %u %llu %s %u %lu %lu %u %.9g %.9g\n",oso_steps,seat,
        (unsigned long long)oso_actor_generation((int)seat),g_stEngineStructure.szLevelName,
        seat==1 ? sample->raw : oso_actor_keys((int)seat),
        sample->sampled ? sample->generation : 0ul,sample->sampled ? sample->seq : 0ul,
        sample->sampled ? sample->heading : 0u,x,y);
    fflush(out);
}
static int oso_trace;
static unsigned oso_primary, oso_effective;

static unsigned oso_active_keys(void)
{
    unsigned long i;
    unsigned mask = 0;
    for (i = 0; i < IPT_g_hInputStructure.ulNumberOfEntryElement; ++i) {
        IPT_tdstEntryElement *e = &IPT_g_hInputStructure.d_stEntryElementArray[i];
        if (e->lState > 0) mask |= oso_key(e);
    }
    return mask;
}


static unsigned oso_movement_flags(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToDynam handle = M_GetMSHandle(actor,Dynam);
    DNM_tdstDynamics *dyn = handle ? fn_p_stDynamGetDynamics(handle) : NULL;
    unsigned flags = 0;
    if (!dyn) return 32;
    if (DNM_M_bDynamicsIsOnGround(dyn)) flags |= 1;
    if (DNM_M_bDynamicsIsSwim(dyn)) flags |= 2;
    if (DNM_M_bDynamicsIsHanging(dyn)) flags |= 4;
    if (DNM_M_bDynamicsIsComplexSize(dyn) && DNM_M_hDynamicsGetPlatformSO(dyn))
        flags |= 8;
    if (actor->hFatherDyn && actor->hFatherDyn->ulTypeOfLinkedObject == HIE_C_ulActor)
        flags |= 16;
    return flags;
}

static int oso_busy(HIE_tdstSuperObject *actor)
{
    /* Ground contact is compatible with ordinary control. */
    return (oso_movement_flags(actor) & ~1u) || oso_has_interaction(actor);
}

/* The guide disables walking/jumping on the fixed hero. Its release writes
 * only to that same hero, never to a private DSG copied during the lesson.
 * Defer creation while the template carries that lock. Never pause, reset
 * or write a movement flag on an existing player. */
typedef struct {
    const char *map;
    long id,family,model;
} OsoGuideSource;
static const OsoGuideSource oso_guide_sources[]={
    {"Bast_20",115,39,58},{"Learn_10",54,23,32},{"Learn_10",63,23,32},
    {"Learn_10",79,23,32},{"Learn_60",49,20,26},{"Plum_00",114,31,41},
    {"Rodeo_10",43,27,37},{"Water_10",91,30,41},{"Water_10",92,30,41},
    {"Water_20",56,21,27},{"Whale_05",48,26,35}
};
typedef struct {
    const OsoGuideSource *source;
    void *world,*ray,*guide;
} OsoGuideTemplate;
static OsoGuideTemplate oso_lesson;

static int oso_walk_locked(HIE_tdstSuperObject *so)
{
    struct tdstEngineObject_ *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *f;
    if (!so || !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_StandardGame ||
        obj->h_StandardGame->otObjectPersonalType || obj->h_StandardGame->otObjectFamilyType ||
        obj->h_StandardGame->otObjectModelType || !obj->h_Brain ||
        !(mind=obj->h_Brain->p_stMind) || !mind->p_stAIModel ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars!=mind->p_stAIModel->p_stDsgVar ||
        !vars->p_stDsgVarInfo || vars->ucNbDsgVar!=115 || vars->ulSize!=523) return 0;
    f=vars->p_stDsgVarInfo+16;
    return f->ulOffsetInDsgMem==515 && f->eDsgVarTypeId==eDsgVarType_Boolean &&
           !f->eSaveType && !mem->p_cDsgMemBuffer[515];
}

static void oso_lesson_edge(void *actor,const char *level,long id,long family,long model,
                            int reflex,unsigned long from,unsigned long to,unsigned long count)
{
    if (reflex || count!=11 || !actor || oso_seat()) return;
    if (actor==oso_lesson.guide && (to==5 || to==1 || to==6 || to==2))
        oso_lesson=(OsoGuideTemplate){0};
    if (from!=2 || to!=3 || !gp_stDynamicWorld) return;
    for (unsigned j=0;j<sizeof oso_guide_sources/sizeof *oso_guide_sources;j++) {
        const OsoGuideSource *p=oso_guide_sources+j;
        if (p->id==id && p->family==family && p->model==model && !_stricmp(level,p->map) &&
            oso_walk_locked(g_stEngineStructure.g_hMainActor)) {
            oso_lesson=(OsoGuideTemplate){p,gp_stDynamicWorld,g_stEngineStructure.g_hMainActor,actor};
            break;
        }
    }
}

static int oso_guide_template_busy(void)
{
    if (!oso_lesson.source) return 0;
    if (!oso_seat() && oso_lesson.world==gp_stDynamicWorld &&
        oso_lesson.ray==g_stEngineStructure.g_hMainActor &&
        !_stricmp(oso_lesson.source->map,g_stEngineStructure.szLevelName) &&
        oso_walk_locked(g_stEngineStructure.g_hMainActor)) return 1;
    oso_lesson=(OsoGuideTemplate){0};
    return 0;
}

#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
#define OSO_BAST_HAND_BACK
#include "MEC/mbase.h"
#include "AI/GSParam.h"
#include "AI/StrIntel.h"
/* On the unlabelled #102 replay Ray stays I2/R4. I6 sets NoAI and
 * NoAnimPlayer on fixed Ray. An Always born here copies both; I4r3
 * releases only fixed Ray. Keep the reservation playable on the relay
 * throughout. Never enrol an existing actor by appearance alone. */
typedef struct {
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleTo3dData draw;
    DNM_tdstDynamics *dyn;
    AI_tdstMind *mind;
    uint64_t lease;
    unsigned long owner,connection;
} OsoBastCopy;
typedef struct {
    void *world,*controller;
    uint64_t session;
    unsigned phase;
    unsigned long release;
    OsoBastCopy seat[4];
} OsoBastHand;
static OsoBastHand oso_bh;
enum { BH_HELD=1, BH_I10, BH_R14, BH_RETURN, BH_I2, BH_DONE };

static void oso_bh_free(void *actor)
{
    if (!oso_bh.phase || !actor) return;
    if (actor==oso_bh.seat[0].so ||
        (actor==oso_bh.controller && oso_bh.phase<BH_RETURN)) oso_bh.phase=0;
    for (unsigned i=1;i<4;i++) if (oso_bh.seat[i].so==actor)
        oso_bh.seat[i]=(OsoBastCopy){0};
}

/* PC Ray I10r1, d8==0: use the action operand at n91 only if the
 * actual released Ray is running that very state with its ground card. */
static tdxHandleToState oso_bh_action(AI_tdstMind *mind)
{
    AI_tdstIntelligence *ai=mind->p_stIntelligence;
    AI_tdstScriptAI *table;
    AI_tdstComport *actions;
    AI_tdstNodeInterpret *rule;
    if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport!=46 || !(actions=table->p_stComport) ||
        ai->p_stCurrentComport!=actions+1 || actions[9].ucNbRules!=1 ||
        !actions[9].p_stRules || !(rule=actions[9].p_stRules->p_stNodeInterpret)) return NULL;
    for (unsigned j=0;j<=91;j++) if (!rule[j].ucDepth) return NULL;
    if (rule[90].eType!=E_ti_Procedure || M_eProcedureIdInterpret(rule+90)!=eProc_ChangeAction ||
        rule[91].eType!=E_ti_ActionRef) return NULL;
    return M_ActionInterpret(rule+91);
}

#define OSO_BH_LOCK (GAM_C_CustBitNoAI|GAM_C_CustBitNoAnimPlayer)
static int oso_bh_body(unsigned i,OsoBastCopy *p,int bind,int released)
{
    HIE_tdstSuperObject *so=oso_player_actor(i+1);
    struct tdstEngineObject_ *obj;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    OsoBastCopy q={0};
    q.so=so;
    q.lease=oso_actor_generation(i+1);
    q.owner=oso_owner_id(i);
    q.connection=oso_socket_generation[i];
    if (!so || !q.lease || !q.owner || so->hFatherDyn!=gp_stDynamicWorld ||
        !so->hGlobalMatrix || !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
        !(q.st=obj->h_StandardGame) || q.st->h_SuperObject!=so ||
        q.st->otObjectFamilyType || q.st->otObjectModelType ||
        !q.st->ucHitPoints || !q.st->ucHitPointsMax ||
        (q.st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=
            (i ? GAM_C_Always|GAM_C_Active : GAM_C_Active) ||
        (q.st->ulCustomBits&(OSO_BH_LOCK|GAM_C_CustBitActorHasShadow|GAM_C_CustBitNoMechanic))!=
            (released ? GAM_C_CustBitActorHasShadow : OSO_BH_LOCK) ||
        !(q.draw=obj->h_3dData) || !obj->h_Dynam || !(q.dyn=fn_p_stDynamGetDynamics(obj->h_Dynam)) ||
        !obj->h_Brain || !(q.mind=obj->h_Brain->p_stMind) || !q.mind->p_stAIModel ||
        !(mem=q.mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars!=q.mind->p_stAIModel->p_stDsgVar ||
        vars->ulSize!=523 || vars->ucNbDsgVar!=115 || !vars->p_stDsgVarInfo ||
        vars->p_stDsgVarInfo[10].ulOffsetInDsgMem!=518 || vars->p_stDsgVarInfo[16].ulOffsetInDsgMem!=515 ||
        vars->p_stDsgVarInfo[10].eDsgVarTypeId!=eDsgVarType_Boolean ||
        vars->p_stDsgVarInfo[16].eDsgVarTypeId!=eDsgVarType_Boolean ||
        mem->p_cDsgMemBuffer[518]!=1 || mem->p_cDsgMemBuffer[515]!=1 ||
        !oso_reflex(so,4) || !oso_bh_action(q.mind) || oso_has_interaction(so) ||
        (oso_campaign_deaths()&(1u<<i))) return 0;
    if (!released && (oso_pose(so)!=oso_pack_anim(105,0,1) || oso_movement_flags(so))) return 0;
    if (i) {
        OsoClone *c=oso_clones+i;
        tdxHandleToState initial=q.draw->h_InitialState;
        DNM_tdstMecBaseIdCard *base;
        if (q.st->otObjectPersonalType<C_AlwaysObjectType ||
            obj->h_Brain!=&c->brain || q.mind!=&c->mind || mem!=&c->dsg ||
            mem->p_cDsgMemBuffer!=c->vars.data || q.mind->p_stIntelligence!=c->intel ||
            q.mind->p_stReflex!=c->intel+1 || q.mind->p_stAIModel!=oso_bh.seat[0].mind->p_stAIModel ||
            q.draw==oso_bh.seat[0].draw || q.dyn==oso_bh.seat[0].dyn ||
            q.st==oso_bh.seat[0].st || !fn_h3dDataGetFamily(q.draw) ||
            fn_h3dDataGetFamily(q.draw)!=fn_h3dDataGetFamily(oso_bh.seat[0].draw) ||
            !initial || initial!=oso_bh.seat[0].draw->h_InitialState || initial->h_NextState!=initial ||
            !(base=initial->h_LinkedMechanicsIdCard) || base->m_eIdentity!=DNM_eBase || base->ulFlags ||
            fn_h3dDataGetCurrentState(q.draw)!=initial || fn_h3dDataGetWantedState(q.draw)!=initial ||
            fn_h3dDataGetFirstStateOfAction(q.draw)!=initial) return 0;
    } else if (q.st->otObjectPersonalType || so!=g_stEngineStructure.g_hMainActor ||
               so!=oso_native.hero || q.lease!=oso_native.localLease) return 0;
    if (bind) *p=q;
    /* A split drivers/presence read does not prove a generation change.
     * Bind only to a complete row, and require it again for handback. */
    if (p->so!=so || p->st!=q.st || p->draw!=q.draw || p->dyn!=q.dyn || p->mind!=q.mind ||
        p->lease!=q.lease || p->owner!=q.owner ||
        (p->connection && q.connection && p->connection!=q.connection)) return 0;
    if (!p->connection) p->connection=q.connection;
    return 1;
}

static int oso_bh_visit(void)
{
    return !oso_seat() && oso_native.local==1 && gp_stDynamicWorld &&
        !_stricmp(g_stEngineStructure.szLevelName,"Bast_20") &&
        !g_stEngineStructure.g_hNextMainActor && !oso_control_sequence() && !oso_scene_active();
}

static void oso_bh_edge(void *actor,long id,long family,long model,int reflex,
                        unsigned long from,unsigned long to,unsigned long count)
{
    OsoBastHand *s=&oso_bh;
    if (id==102 && !reflex && family==35 && model==50 && count==9) {
        if (from==6 && to==4 && actor && oso_bh_visit()) {
            *s=(OsoBastHand){0};
            if (!oso_bh_body(0,s->seat,1,0)) return;
            s->world=gp_stDynamicWorld;
            s->controller=actor;
            s->session=oso_native.session;
            s->phase=BH_HELD;
        } else if (s->phase==BH_R14 && s->release==oso_steps &&
                   actor==s->controller && from==4 && to==2 &&
                   s->world==gp_stDynamicWorld && s->seat[0].so==oso_player_actor(1) &&
                   oso_reflex(s->seat[0].so,14)) {
            s->phase=BH_RETURN;
        } else s->phase=0;
    } else if (s->phase && actor==s->seat[0].so) {
        if (id!=1 || family || model || count!=(reflex?16:46)) s->phase=0;
        else if (s->phase==BH_HELD && !reflex && from==2 && to==10) {
            s->release=oso_steps;
            s->phase=BH_I10;
        } else if (s->release!=oso_steps) s->phase=0;
        else if (s->phase==BH_I10 && reflex && from==4 && to==14) s->phase=BH_R14;
        else if (s->phase==BH_RETURN && !reflex && from==10 && to==2) s->phase=BH_I2;
        else if (s->phase==BH_I2 && reflex && from==14 && to==4) s->phase=BH_DONE;
        else s->phase=0;
    }
}

/* Successful host batches only. Consume the release once, before the next
 * native AI pass; no input, lease, health, transform or DSG writes. */
static void oso_bh_batch(void)
{
    OsoBastHand *s=&oso_bh;
    OsoBastCopy *hero=s->seat;
    tdxHandleToState action=NULL;
    DNM_tdstMecBaseIdCard *card=NULL;
    int release=s->phase==BH_DONE;
    if (!s->phase) return;
    if (!oso_bh_visit() || s->world!=gp_stDynamicWorld || s->session!=oso_native.session ||
        (!release && s->phase!=BH_HELD) || (release && !hero->connection) ||
        !oso_bh_body(0,hero,0,release)) { s->phase=0; return; }
    if (release) {
        s->phase=0;
        if (oso_steps!=s->release+1 || !oso_socket_generation[0] ||
            oso_movement_flags(hero->so)!=1 || !(action=oso_bh_action(hero->mind)) ||
            action!=fn_h3dDataGetCurrentState(hero->draw) || !action->p_stAnim ||
            action->p_stAnim->uwNumOfA3dGENERAL!=0 || action->p_stAnim->uwNumberOfFrames!=15 ||
            !(card=action->h_LinkedMechanicsIdCard) || card->m_eIdentity!=DNM_eBase ||
            card->ulFlags!=0x2825 || card!=DNM_M_pDynamicsGetCurrentIdCard(hero->dyn)) return;
    }
    for (unsigned i=1;i<4;i++) {
        OsoBastCopy *p=s->seat+i;
        int fresh=!!(oso_allocated&(1u<<i));
        if (fresh) *p=(OsoBastCopy){0};
        if ((!p->so && !fresh) || (release && !p->connection)) continue;
        if (!oso_bh_body(i,p,fresh,0)) { *p=(OsoBastCopy){0}; continue; }
        if (!release || !oso_socket_generation[i] ||
            DNM_M_pDynamicsGetCurrentIdCard(p->dyn)!=p->draw->h_InitialState->h_LinkedMechanicsIdCard ||
            oso_bh_action(p->mind)!=action) continue;
        /* The base card initializes ground. Only use it at the same
         * point as the grounded source, never to recover a displaced body. */
        const MTH3D_tdstVector *a=POS_fn_vGetTranslationVectorReadOnly(hero->so->hGlobalMatrix);
        const MTH3D_tdstVector *b=POS_fn_vGetTranslationVectorReadOnly(p->so->hGlobalMatrix);
        if (a->xX!=b->xX || a->xY!=b->xY || a->xZ!=b->xZ) continue;
        /* Match native ChangeAction; a failed or redirected transition
         * gives no authority to change the card or release the bits. */
        if (PLA_fn_bSetNewState(p->so,action,FALSE,FALSE,FALSE) &&
            fn_h3dDataGetCurrentState(p->draw)==action) {
            if (DNM_M_pDynamicsGetCurrentIdCard(p->dyn)!=card) DNM_fn_vChangeIdCard(p->dyn,card);
            fn_vStandardGameSetCustomBits(p->st,(p->st->ulCustomBits&~OSO_BH_LOCK)|GAM_C_CustBitActorHasShadow);
        }
    }
}
#undef OSO_BH_LOCK
#endif

static OsoGuideLead oso_lead;

void oso_lead_edge(void *actor,const char *level,long id,long family,long model,
                   int reflex,unsigned long from,unsigned long to,unsigned long count)
{
    oso_lesson_edge(actor,level,id,family,model,reflex,from,to,count);
#ifdef OSO_BAST_HAND_BACK
    oso_bh_edge(actor,id,family,model,reflex,from,to,count);
#endif
    if (_stricmp(level,"Learn_10")) {
        oso_lead=(OsoGuideLead){0};
        return;
    }
    oso_lead_observe(&oso_lead,g_stEngineStructure.stEngineTimer.ulTrameNumber,
                     actor,id,family,model,reflex,from,to,count);
}

static unsigned oso_lead_hold(const char *level)
{
    unsigned hold=0,dead;
    if (!oso_lead.guide) return 0;
    if (_stricmp(level,"Learn_10") || oso_control_sequence() || oso_scene_active()) {
        oso_lead=(OsoGuideLead){0};
        return 0;
    }
    if (!oso_lead_active(&oso_lead,g_stEngineStructure.stEngineTimer.ulTrameNumber)) return 0;
    dead=oso_campaign_deaths();
    for (unsigned i=1;i<4;i++) {
        HIE_tdstSuperObject *so=oso_player_actor(i+1);
        if (so && !(dead&(1u<<i)) && oso_lead_grounded(oso_movement_flags(so),
            oso_has_interaction(so),oso_reflex(so,4))) hold|=1u<<i;
    }
    return hold;
}

/* Passive movement QA. Host clone inputs have already been installed.
   Position, animation and dynamics describe the start of this native step.
   Use a separate output path for each run. Never write into a mailbox. */
static void oso_record_movement(unsigned seat)
{
    static int checked;
    static FILE *out;
    HIE_tdstSuperObject *actor;
    unsigned mapped = 0, active = 0, repeated = 0, flags = 0;
    double x, y, z;
    if (!checked) {
        const char *path = getenv("OSO_MOVEMENT_LOG");
        checked = 1;
        if (path && *path && !oso_seat()) out = fopen(path, "ab");
    }
    if (!out || oso_seat()) return;
    actor = oso_player_actor((int)seat);
    if (!actor || !HIE_fn_hGetSuperObjectObject(actor) ||
        !oso_player_position((int)seat, &x, &y, &z)) return;
    for (unsigned long i = 0; i < oso_count; ++i) {
        IPT_tdstEntryElement *e = &IPT_g_hInputStructure.d_stEntryElementArray[i];
        unsigned bit;
        if (!e->bIsActivate) continue;
        bit = oso_key(e);
        repeated |= mapped & bit;
        mapped |= bit;
        if (e->lState > 0) active |= bit;
    }
    flags = oso_movement_flags(actor);
    fprintf(out, "MOVE1 %lu %u %llu %s %u %u %u %u %u %u %.9g %.9g %.9g\n",
            oso_steps, seat, (unsigned long long)oso_actor_generation((int)seat),
            g_stEngineStructure.szLevelName, oso_actor_keys((int)seat),
            mapped, active, repeated, flags, oso_actor_anim((int)seat), x, y, z);
    fflush(out);
}

/* Zero for an ordinary engine actor, one for a managed clone, negative
   if a clone cannot safely borrow the input table during this step. */
int oso_actor_enter(void *actor)
{
    /* Ray writes FieldPadHorizontalAxis; #20 reads it in another actor
       step. Keep a single pad for these two readers, separate from both
       P1 and the staged clone. oso_pad_leave restores the outer context. */
    static OSO_Pad chair_pad,mine_pad;
    unsigned mine=0,previous=0;
    unsigned chair,keys=0,press=0,reset=0;
    unsigned long i;
    unsigned mode;
    if (oso_bonus_stage(actor) || oso_razor_recovery_staged(actor)) return -1;
    unsigned extra=oso_extra_seat(&oso_native,actor);
    int hub=oso_hub_cursor_seat(actor);
    int route=hub ? hub : oso_shell_route(actor,extra,oso_applied);
    unsigned seat;
    route=oso_ski_route(actor,route);
    route=oso_mine_route(actor,route);
    if (!route && oso_mine_primary(actor)) route=mine=1;
    route=oso_razor_driver_route(actor,route,&mode);
    if (!oso_stepping && !hub && !extra && oso_shell_primary_rearm(actor,route))
        AI_PAD_xPrevX=AI_PAD_xPrevY=0.0f;
    /* A #24 rearm swallows neutral on a borrowed pad. Native P1 bypasses
       borrow below, so its first P346 would blend in the old pilot epoch. */
    if (!route && mode==OSO_RD_REARM && !oso_stepping)
        AI_PAD_xPrevX=AI_PAD_xPrevY=0.0f;
    chair=route ? 0 : oso_departure_route(actor,&keys,&press,&reset);
    if (chair) route=(int)chair;
    if (route<=0) return route;
    if (route>4) return -1;
    seat=(unsigned)route;
    if (oso_stepping || IPT_g_hInputStructure.ulNumberOfEntryElement >
        sizeof oso_saved / sizeof oso_saved[0]) return -1;
    oso_stepping = seat;
    if (chair && reset) oso_reset_pad(&chair_pad);
    /* P1's external table may still contain the last pilot's edges and
       P346 history. Borrow only for #19; leave the keyboard and votes intact. */
    if (mine) {
        mine=oso_mine_pad(oso_axis_sample(1),oso_socket_generation[0],&keys,&previous,&reset);
        if (mine && reset) oso_reset_pad(&mine_pad);
    }
    oso_borrowed_pad=mine ? &mine_pad : chair ? &chair_pad :
        extra ? &oso_clones[seat-1].pad : oso_razor_driver_borrow(actor,seat,mode);
    oso_swap_pad(oso_borrowed_pad);
    if (chair && actor!=oso_native.hero) {
        extern void oso_ai_observe(void *,unsigned,const char *,int);
        oso_ai_observe(actor,0,"CHAIR_DRIVER",chair==1 ? 0 : (int)chair);
        oso_ai_observe(actor,0,"CHAIR_AXIS",IPT_g_FieldPadHorizontalAxis);
    }
    if (oso_trace) oso_primary = oso_active_keys();
    oso_count = IPT_g_hInputStructure.ulNumberOfEntryElement;
    for (i = 0; i < oso_count; ++i) {
        IPT_tdstEntryElement *e = &IPT_g_hInputStructure.d_stEntryElementArray[i];
        unsigned bit = oso_key(e);
        oso_saved[i] = *e;
        e->xAnalogicValue = 0;
        if (mine) {
            e->lState=(bit&keys) ? ((bit&previous) ? 2 : 1) :
                       (bit&previous) ? -1 : -2;
        } else if (chair) {
            /* Only X and the I26 JustPressed action (Fix entry 11). */
            e->lState=(bit&keys&12u) ? 1 :
                (i==11 && bit==32 && (keys&32u)) ? (press ? 1 : 2) : -2;
        } else e->lState = (!extra && (seat==1 || (hub && !(bit&15u)))) ?
                     -2 : oso_seat_key(&oso_native,seat,bit);
    }
    if (oso_trace) oso_effective = oso_active_keys();
    if (extra) oso_record_movement(seat);
    return 1;
}

void oso_pad_leave(void)
{
    unsigned seat = oso_stepping;
    HIE_tdstSuperObject *actor;
    if (!seat) return;
    if (oso_count && oso_count == IPT_g_hInputStructure.ulNumberOfEntryElement)
        memcpy(IPT_g_hInputStructure.d_stEntryElementArray, oso_saved, oso_count * sizeof oso_saved[0]);
    oso_swap_pad(oso_borrowed_pad);
    oso_borrowed_pad=NULL;
    oso_stepping = 0;
    actor = oso_player_actor((int)seat);
    if (oso_trace) {
        FILE *out = oso_actor_file("actors.txt", "a");
        if (out) {
            fprintf(out, "PAD %lu %u %u %u %u %lu\n", oso_steps, oso_primary,
                    oso_native.slot[seat - 1].current, oso_effective, oso_active_keys(),
                    actor ? fn_ulGetNumberOfAlwaysBelongingToMe(actor) : 0ul);
            fclose(out);
        }
    }
}

/* Called before a native Always slot can be reused. No recursive kill. */
static void oso_actor_freed(void *actor)
{
    unsigned seat = oso_extra_seat(&oso_native, actor);
    if (actor==oso_lesson.guide) oso_lesson=(OsoGuideTemplate){0};
#ifdef OSO_BAST_HAND_BACK
    oso_bh_free(actor);
#endif
    if (actor==oso_lead.guide || actor==oso_lead.camera) oso_lead=(OsoGuideLead){0};
    if (seat) {
        oso_forget_dialogue(actor);
        oso_native.slot[seat - 1] = (OsoSeat){0};
    }
}

static void oso_clear_handoff(void)
{
    oso_locked = 0;
    oso_entering = 0;
    memset(oso_idle_arrivals,0,sizeof oso_idle_arrivals);
    memset(oso_handoff, 0, sizeof oso_handoff);
}

static void oso_actor_teardown(void)
{
#ifdef OSO_BAST_HAND_BACK
    oso_bh=(OsoBastHand){0};
#endif
    oso_driver_reset();
    oso_shell_reset();
    oso_ski_reset();
    oso_mine_reset();
    oso_lead=(OsoGuideLead){0};
    oso_clear_handoff();
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    extern void oso_guide_invalidate(void);
    oso_guide_invalidate();
#endif
    oso_lesson=(OsoGuideTemplate){0};
    /* The engine owns pool destruction. Invalidate all borrowed handles. */
    oso_native = (OsoSeats){0};
    oso_connected = 0;
    oso_allocated = 0;
    oso_joined = 0;
    oso_presence_seen=0;
    memset(oso_owners,0,sizeof oso_owners);
    memset(oso_inputs, 0, sizeof oso_inputs);
}

static void oso_drop_clone(void *context, unsigned seat, void *actor)
{
    HIE_tdstSuperObject *clone = actor;
    struct tdstEngineObject_ *obj = HIE_fn_hGetSuperObjectObject(clone);
    (void)context;
    if (obj && obj->h_StandardGame && obj->h_Brain == &oso_clones[seat - 1].brain) {
        unsigned long idx = M_ObjectGetPersonalType(obj) - C_AlwaysObjectType;
        if (idx < g_stAlways.ulMaxNumberOfAlways && g_stAlways.d_stAlwaysSuperObject &&
            clone == &g_stAlways.d_stAlwaysSuperObject[idx]) {
            if (!oso_seat() && getenv("OSO_DIR")) oso_drop_interactions(clone);
            fn_vKillAlwaysByPersonalType(M_ObjectGetPersonalType(obj));
        }
    }
}

/* Whale_00 World 23 and Whale_05 World 18 grant d85 once in I1. */
static int oso_bank_level(const char *level)
{
    return !_stricmp(level,"Whale_00") || !_stricmp(level,"Whale_05");
}

/* Borrow only across the synchronous designer reset of the fixed hero.
   The guest path below reads this same grant even when P1 is vacant. */
char *oso_bank_swim_grant(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    struct tdstEngineObject_ *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *field;
    if (!so || oso_seat() || !oso_bank_level(g_stEngineStructure.szLevelName) ||
        so!=g_stEngineStructure.g_hMainActor || so!=oso_player_actor(1) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_StandardGame ||
        obj->h_StandardGame->otObjectPersonalType || (obj->h_StandardGame->ucMiscFlags&GAM_C_Always) ||
        !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || !mind->p_stAIModel ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars!=mind->p_stAIModel->p_stDsgVar ||
        !vars->p_stDsgVarInfo || vars->ucNbDsgVar!=115 || vars->ulSize!=523) return NULL;
    field=&vars->p_stDsgVarInfo[OSO_BANK_SWIM_VAR];
    if (field->ulOffsetInDsgMem!=498 || field->eDsgVarTypeId!=eDsgVarType_Boolean ||
        field->eSaveType || field->eInitType!=OTI_PlayerDead || mem->p_cDsgMemBuffer[498]!=1)
        return NULL;
    return mem->p_cDsgMemBuffer+498;
}

/* World sets the linked hero's bank entry permission after
   startup clones have private DSG buffers. Reflex 4 needs it; the airborne
   branch does not. Leave water detection and the transition to the AI. */
static void oso_share_bank_swim(HIE_tdstSuperObject *hero,HIE_tdstSuperObject *actor,OsoClone *c)
{
    struct tdstEngineObject_ *src=HIE_fn_hGetSuperObjectObject(hero);
    struct tdstEngineObject_ *dst=HIE_fn_hGetSuperObjectObject(actor);
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *field;
    if (!src || !dst || dst->h_Brain!=&c->brain || c->brain.p_stMind!=&c->mind ||
        c->mind.p_stDsgMem!=&c->dsg || c->dsg.p_cDsgMemBuffer!=c->vars.data ||
        !src->h_Brain || !(mind=src->h_Brain->p_stMind) ||
        !mind->p_stAIModel || mind->p_stAIModel!=c->mind.p_stAIModel ||
        !(mem=mind->p_stDsgMem) || !mem->p_p_stDsgVar ||
        mem->p_p_stDsgVar!=c->dsg.p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        !vars->p_stDsgVarInfo || vars->ucNbDsgVar<=OSO_BANK_SWIM_VAR) return;
    field=&vars->p_stDsgVarInfo[OSO_BANK_SWIM_VAR];
    if (!oso_enable_bank_swim(mem->p_cDsgMemBuffer,c->dsg.p_cDsgMemBuffer,
        vars->ucNbDsgVar,vars->ulSize,field->ulOffsetInDsgMem,
        field->eDsgVarTypeId==eDsgVarType_Boolean)) return;
#ifdef RAYMAN2_REGRESS
    {
        const char *path=getenv("OSO_BANK_SWIM_LOG");
        FILE *log=path && *path ? fopen(path,"ab") : NULL;
        if (log) {
            fprintf(log,"BANK1 %lu %u %d %d\n",oso_steps,(unsigned)(c-oso_clones)+1,
                    OSO_BANK_SWIM_VAR,(int)c->vars.data[field->ulOffsetInDsgMem]);
            fclose(log);
        }
    }
#endif
}

/* Always allocation initializes the family's startup animation, even when
   the source AI is already swimming. That leaves a new swimmer locked on
   clip 105 after a valid release. Only seed the verified swim idle, once,
   through the normal player so the clone allocates its own event state. */
extern long __cdecl PLA_fn_vInitNewState(HIE_tdstSuperObject *,tdxHandleToState);
int oso_seed_swimmer(void *recipient,void *source_actor,int remote)
{
    HIE_tdstSuperObject *actor=recipient,*hero=source_actor;
    MS_tdxHandleTo3dData source,copy;
    MS_tdxHandleToStandardGame st;
    tdxHandleToState state;
    if (!actor || !hero || actor==hero || !HIE_fn_hGetSuperObjectObject(actor) ||
        !HIE_fn_hGetSuperObjectObject(hero) ||
        oso_pose(actor)!=oso_pack_anim(105,0,1) || !oso_reflex(hero,7) ||
        !oso_swim_template(oso_pose(hero),oso_movement_flags(hero)) ||
        (!oso_reflex(actor,7) && !(remote && oso_seat() &&
          (oso_reflex(actor,2) || oso_reflex(actor,14)))) ||
        (remote && ((oso_movement_flags(actor)&~2u) || oso_has_interaction(actor))) ||
        oso_has_interaction(hero) || !(st=M_GetMSHandle(hero,StandardGame)) ||
        st->otObjectFamilyType || st->otObjectModelType || !st->ucHitPoints ||
        !(source=M_GetMSHandle(hero,3dData)) || !(copy=M_GetMSHandle(actor,3dData)) ||
        source==copy || !fn_h3dDataGetFamily(source) ||
        fn_h3dDataGetFamily(copy)!=fn_h3dDataGetFamily(source) ||
        !(state=fn_h3dDataGetCurrentState(source)) || !fn_p_stGetAnimInState(state)) return 0;
    return !!PLA_fn_vInitNewState(actor,state);
}

static void *oso_spawn_clone(void *context, unsigned seat, uint64_t lease)
{
    HIE_tdstSuperObject *hero = context, *actor;
    struct tdstAlwaysModelList_ model;
    struct tdstEngineObject_ *obj;
    POS_tdstCompletePosition transform;
    OsoClone *c = &oso_clones[seat - 1];
    (void)lease;
    if (oso_source || !g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn ||
        !HIE_fn_hGetSuperObjectGlobalMatrix(hero) ||
        IPT_g_hInputStructure.ulNumberOfEntryElement > 1024) return NULL;
    obj = HIE_fn_hGetSuperObjectObject(hero);
    if (!obj || !obj->h_3dData || !obj->h_StandardGame || !obj->h_SectInfo ||
        !obj->h_Dynam || !GAM_fn_hGetCurrentSector(hero) ||
        !oso_copy_brain(c, obj->h_Brain)) return NULL;
#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_REGRESS) && !defined(OSO_DIRECTOR_TEST)
    /* A remote roster change can rebuild every clone during P1's private
     * Bast_20 lesson. Only seed this unpublished copy; never edit a seat. */
    if (seat>=2 && seat<=4 && oso_seat()==1 && !oso_native.slot[seat-1].actor &&
        hero==oso_native.hero && oso_native.local==1 && oso_walk_locked(hero) &&
        c->mind.p_stDsgMem==&c->dsg && c->dsg.p_cDsgMemBuffer==c->vars.data) {
        extern int oso_b115_copy_walk(void *,void *);
        int before=oso_b115_copy_walk(hero,obj->h_Brain->p_stMind);
        if (before==1) c->vars.data[515]=(char)before;
    }
#endif
    oso_reset_pad(&c->pad);
    model = *g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn;
    model.p_stAlwaysObject = obj;
    transform = *HIE_fn_hGetSuperObjectGlobalMatrix(hero);
    oso_allocating = c;
    oso_source = &model;
    actor = fn_p_stAllocateAlways(model.otObjectModelType, gp_stDynamicWorld, hero, 0, &transform);
    oso_source = NULL;
    oso_allocating = NULL;
    if (actor) oso_clone_created(seat);
    oso_seed_swimmer(actor,hero,0);
    if (actor && !oso_seat()) oso_allocated |= oso_seat_bit(seat);
    return actor;
}

/* Native shared hero reflex table. A transient reflex alone may be damage. */
int oso_reflex(void *main, unsigned ordinal)
{
    struct tdstEngineObject_ *obj = HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)main);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind) return 0;
    ai = obj->h_Brain->p_stMind->p_stReflex;
    if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI)) return 0;
    return table->p_stComport && ordinal && ordinal<=table->ulNbComport &&
           ai->p_stCurrentComport == ((AI_tdstComport *)table->p_stComport + ordinal - 1);
}

void oso_actor_tick(void *main)
{
    int online = oso_seat();
    unsigned local = online ? (unsigned)online : 1;
    unsigned limit = online ? 15u : oso_actor_limit(getenv("OSO_PLAYERS")), mask;
    const char *dir = getenv("OSO_DIR");
    const char *level = g_stEngineStructure.szLevelName;
    OsoSeatOps ops = {main, oso_spawn_clone, oso_drop_clone};
    oso_allocated = 0;
    oso_joined = 0;
    memset(oso_applied,0,sizeof oso_applied);
    OsoSeatFrame frame;
    FILE *file;
    if ((!online && (!dir || !*dir)) || !(limit & oso_seat_bit(local))) {
        oso_connected = 0;
        oso_razor_flight_reset();
        oso_seats_close(&oso_native);
        memset(oso_inputs, 0, sizeof oso_inputs);
        return;
    }
    if (!main || g_stEngineStructure.eEngineMode != E_EM_ModePlaying) return;
    if (!level[0] || !strcmp(level, "Menu") || !strcmp(level, "menu") || !strcmp(level, "MENU")) return;
    main=oso_bonus_template(main);
    if (!main) return;
    ops.context=main;
    if (!online && getenv("OSO_PLAYERS")) {
        main=oso_shell_main(&oso_native,main);
        if (main) main=oso_ski_main(&oso_native,main);
        if (main) main=oso_mine_template(&oso_native,main);
        if (main) main=oso_razor_recovery_template(&oso_native,main);
        if (!main) return;
        ops.context=main;
    }
    if (online) {
        unsigned long epoch = oso_snapshot_epoch();
        if (epoch != oso_actor_epoch) {
#ifdef OSO_CONTACT_GUEST
            /* Keep only the existing Water guest table across one proven
             * peer edge. seats_apply still drops departed slots before
             * spawning arrivals. Do not retain motion or camera history. */
            extern int oso_water_roster_edge(unsigned long,unsigned);
            extern void oso_water_kept(unsigned long);
            unsigned long previous=oso_actor_epoch;
            int keep=oso_native.seen && oso_native.hero==main && main==g_stEngineStructure.g_hMainActor &&
                oso_native.local==local && oso_seat_actor(&oso_native,local)==main &&
                oso_native.localLease && oso_native.slot[local-1].lease==oso_native.localLease &&
                !_stricmp(level,"Water_10") && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
                !oso_control_sequence() && oso_water_roster_edge(oso_actor_epoch,oso_connected);
#endif
            oso_actor_epoch = epoch;
#ifdef OSO_CONTACT_GUEST
            if (keep) {
                extern unsigned oso_water_reused(void);
                unsigned replaced=oso_water_reused();
                /* A same-mask reconnect must retire the old clone even
                 * when a new ACTIVE arrived before this actor step. */
                for (unsigned j=1;j<4;j++) if (replaced&(1u<<j))
                    oso_seat_remove(&oso_native,j);
                oso_water_kept(previous);
            } else
#endif
                oso_seats_close(&oso_native);
        }
        mask = oso_roster() & limit;
        oso_connected = mask;
    } else {
        file = oso_actor_file("presence.txt","rb");
        if (file) {
            unsigned long ids[4];
            unsigned ready, i;
            if (oso_read_presence(file,limit,&ready,ids)) {
#ifdef RAYMAN2_REGRESS
                extern void oso_teensie_presence(unsigned,const unsigned long *);
                extern void oso_tp_presence(unsigned,const unsigned long *);
                oso_teensie_presence(ready,ids);
                oso_tp_presence(ready,ids);
                oso_plum_recovery_presence(ready,ids);
#endif
                for (i=0;i<4;i++) {
                    if (oso_native.hero==main)
                        oso_host_presence(&oso_native,i,oso_owners[i],ids[i],ready,&oso_serial);
                    if (ids[i]!=oso_owners[i]) oso_inputs[i]=(OsoInputAge){0};
                    oso_owners[i]=ids[i];
                }
                oso_connected=ready;
                oso_presence_seen=1;
            }
            fclose(file);
        }
        file = oso_presence_seen ? NULL : oso_actor_file("roster.txt", "rb");
        /* Keep the native main actor allocated as a clone template, but
         * never count an empty seat one as a survivor or an AI target.
         * A sharing violation during an atomic file update is transient. */
        if (file) {
            unsigned ready;
            char extra;
            if (fscanf(file,"%u %c",&ready,&extra)==1 && !(ready & ~limit))
                oso_connected=ready;
        } else if (!oso_presence_seen && !getenv("OSO_PLAYERS")) {
            oso_connected=oso_host_mask(NULL,limit);
        }
        mask = (oso_connected & limit) | 1u;
        if (file) fclose(file);
    }
    if (!(mask & oso_seat_bit(local))) {
        oso_seats_close(&oso_native);
        return;
    }
    if (oso_native.hero != main || oso_native.local != local) {
#ifdef OSO_BAST_HAND_BACK
        oso_bh=(OsoBastHand){0};
#endif
        oso_lesson=(OsoGuideTemplate){0};
        oso_lead=(OsoGuideLead){0};
        oso_clear_handoff();
        oso_razor_flight_reset();
        oso_seats_close(&oso_native);
        memset(oso_inputs, 0, sizeof oso_inputs);
        ++oso_serial;
        if (!oso_seats_open(&oso_native, ops, main, local, oso_serial, oso_serial, 1)) return;
    }
    ++oso_steps;
    oso_trace = getenv("OSO_TRACE_ACTORS") && !strcmp(getenv("OSO_TRACE_ACTORS"), "1");
    oso_actor_frame(&frame, &oso_native, mask, online ? oso_dead() : 0, &oso_serial);
    if (!online && getenv("OSO_PLAYERS")) {
        HIE_tdstSuperObject *hero = main;
        MS_tdxHandleToStandardGame model = M_GetMSHandle(hero,StandardGame);
        int sequence = oso_control_sequence();
        unsigned held = oso_pack_anim(105,0,1);
        oso_driver_connections(level);
        int ride=oso_shell_prepare(&oso_native,&frame);
        { extern void oso_finish_tick(void); oso_finish_tick(); }
        if (!ride) ride=oso_ski_prepare(&oso_native,&frame);
        if (!ride) ride=oso_mine_prepare(&oso_native,&frame);
        unsigned ready=frame.ready;
        ride|=oso_razor_recovery_prepare(&oso_native,&frame,oso_socket_generation);
        oso_razor_driver_prepare(&oso_native,&frame,ready,oso_socket_generation);
        unsigned chair=ride ? 0 : oso_chair_prepare(&oso_native,&frame);
        frame.ready &= ~chair;
        if (ride || chair || oso_bonus_shared_runner() || sequence < 0 || !model || model->otObjectFamilyType || model->otObjectModelType)
            oso_clear_handoff();
        else {
            /* Detect an unlabelled native lock only with the held pose.
               Intermediate reflexes may run before gameplay resumes. */
            unsigned blocked = oso_campaign_deaths();
            int swimming = !sequence && oso_reflex(main,7) &&
                oso_swim_template(oso_pose(hero),oso_movement_flags(hero)) &&
                !oso_has_interaction(hero);
            int control = swimming || (!sequence && oso_reflex(main,4));
            /* Never copy a dead or attached hero. An empty P1 still owns
               a native template so a sparse party can leave a sequence. */
            if (control && ((blocked & oso_connected & 1u) || (!swimming && oso_busy(hero)))) control = 0;
            if (control) oso_locked = 0;
            else if (!oso_locked && (sequence || (oso_reflex(main,14) && oso_pose(hero) == held))) {
                oso_clear_handoff();
                oso_locked = 1;
            }
            int entry=sequence && oso_scripted_entry();
            int begin=entry && !oso_entering && frame.tick<=30;
            double pilot[3]={0};
            int tunnel=(entry || oso_entering) && !_stricmp(level,"Bast_22");
            /* #51 drives only the native hero. At its first grounded R4
               return use the same live template as a locked late joiner. */
            int valid=!tunnel || (hero==g_stEngineStructure.g_hMainActor &&
                !(blocked&1u) && !oso_scene_active() && model->ucHitPoints &&
                oso_player_position(1,pilot,pilot+1,pilot+2) &&
                (entry ? oso_entry_controller()==51 && oso_reflex(hero,2) :
                 control && !swimming && oso_movement_flags(hero)==1u));
            oso_entering=entry;
            for (unsigned i=1;i<4;i++) {
                HIE_tdstSuperObject *so = oso_native.slot[i].actor;
                OsoHandoff *watch = &oso_handoff[i];
                OsoIdleArrival *arrival=&oso_idle_arrivals[i];
                unsigned bit = 1u<<i, pose = 0;
                double xyz[3] = {0};
                int stranded=0;
                if (!sequence && so && (oso_connected & bit) && !(blocked & bit) &&
                    oso_bank_level(level) && oso_reflex(so,4))
                    oso_share_bank_swim(hero,so,&oso_clones[i]);
                if (!oso_locked && !watch->lease && !arrival->actor) continue;
                if ((blocked & bit) || (!oso_locked && !control) ||
                    (so && (oso_busy(so) || !oso_player_position(i+1,xyz,xyz+1,xyz+2)))) {
                    *watch = (OsoHandoff){0};
                    *arrival=(OsoIdleArrival){0};
                    continue;
                }
                if (so) {
                    pose = oso_pose(so);
                    if (pose != held && !oso_reflex(so,14)) pose = 0;
                }
                if (begin || arrival->actor)
                    stranded=oso_idle_arrival(arrival,begin,entry,control && (swimming || tunnel),
                        valid ? frame.lease[0] : 0,frame.lease[i],so,oso_native.slot[i].current,
                        so && !pose && oso_movement_flags(so)==1u && oso_reflex(so,4),xyz,
                        tunnel ? pilot : NULL);
                if (!oso_handoff_step(watch, frame.lease[i], oso_locked, pose, xyz) && !stranded)
                    continue;
                MS_tdxHandleToStandardGame st = M_GetMSHandle(so,StandardGame);
                if (!st || !st->ucHitPoints || !st->ucHitPointsMax) continue;
                oso_seat_refresh(&oso_native,i,st->ucHitPoints,st->ucHitPointsMax);
            }
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        char name[] = "input1.txt";
        oso_inputs[i].sampled = 0;
        if (!(mask & (1u << i))) oso_inputs[i] = (OsoInputAge){0};
        if (i + 1 == local || !(mask & (1u << i)) || oso_scene_active()) continue;
        if (online) {
            /* Replay held input through the clone's own AI and IPT transition
               history. The local hero always keeps its physical device. */
            frame.keys[i] = oso_player_keys((int)i + 1) & OSO_BUTTONS;
            continue;
        }
        name[5] = (char)('1' + i);
        frame.keys[i] = oso_poll_input(i+1, &oso_inputs[i], oso_actor_file, name);
    }
    /* Keep identities and current mailbox ages intact. A held key
       becomes a first press on the first playable frame at the landing. */
    if (!online) frame.ready &= ~((oso_arrival_input_hold() | oso_lead_hold(level)) & 14u);
    if (!online && oso_shell_active()) oso_shell_inputs(&frame,oso_axis_sample(1),oso_inputs);
    if (online) {
        oso_seats_apply(&oso_native, &frame);
        return;
    }
#ifdef RAYMAN2_REGRESS
    /* A new clone must not inherit P1's dance lock or portal transform. */
    {
        extern int oso_teensie_template_busy(void);
        extern int oso_tp_template_busy(void);
        extern int oso_cask_template_busy(void);
        if (oso_teensie_template_busy() || oso_tp_template_busy() || oso_cask_template_busy() ||
            oso_guide_template_busy()) {
            for (unsigned i=1;i<4;i++) {
                if (oso_native.slot[i].actor && frame.lease[i]==oso_native.slot[i].lease) continue;
                if ((frame.occupied&(1u<<i)) && oso_seat_can_defer(&oso_native,i,frame.lease[i]))
                    frame.deferred[i]=frame.lease[i];
                frame.occupied&=~(1u<<i);
                frame.ready&=~(1u<<i);
                frame.dead&=~(1u<<i);
                frame.lease[i]=0;
            }
        }
    }
#endif
    int applied=oso_razor_recovery_apply(&oso_native,&frame);
#ifdef RAYMAN2_REGRESS
    unsigned restored=0;
    oso_plum_recovery_batch(applied,frame.session,frame.tick,frame.lease);
    if (applied!=1)
        oso_ski_journal_apply(&oso_native,oso_steps,oso_socket_generation,frame.ready,
                              applied,oso_allocated,0);
#endif
    if (applied!=1) return;
    if (oso_allocated) {
        oso_shell_landing_clones(&oso_native,&frame,oso_allocated);
        oso_ski_landing_clones(&oso_native,&frame,oso_allocated);
    }
    oso_departure_inputs(&frame,oso_inputs);
    oso_joined = oso_joined_now(&oso_native,oso_allocated);
#ifdef OSO_BAST_HAND_BACK
    oso_bh_batch();
#endif
    for (unsigned i=1;i<4;i++) {
        OsoSeat *seat = &oso_native.slot[i];
        if (seat->actor && (frame.ready & (1u<<i)) && seat->current == frame.keys[i] && !(frame.dead & (1u<<i)))
            oso_applied[i] = oso_inputs[i];
        if (!seat->restore_hp || !seat->actor) continue;
        HIE_tdstSuperObject *so = seat->actor;
        MS_tdxHandleToStandardGame st = M_GetMSHandle(so,StandardGame);
        fn_vStandardGameSetHitPointsMax(st,seat->restore_max);
        fn_vStandardGameSetHitPoints(st,seat->restore_hp);
#ifdef RAYMAN2_REGRESS
        restored|=1u<<i;
#endif
        seat->restore_hp = seat->restore_max = 0;
    }
#ifdef RAYMAN2_REGRESS
    oso_ski_journal_apply(&oso_native,oso_steps,oso_socket_generation,frame.ready,
                          applied,oso_allocated,restored);
#endif
    if (oso_bonus_shared_runner()) oso_bonus_input();
    if (oso_ski_active()) oso_ski_applied(oso_axis_sample(1),oso_applied,oso_socket_generation);
    if (oso_mine_active()) oso_mine_applied(oso_axis_sample(1),oso_applied,oso_socket_generation);
    oso_razor_driver_applied(&frame,oso_axis_sample(1),oso_applied);
}
#endif
#endif
