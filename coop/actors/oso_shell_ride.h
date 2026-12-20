/* Always.c includes the declarations. In GameEng.c define
 * OSO_SHELL_IMPLEMENTATION next to oso_chair_arrival.h in the director.
 * The native main remains the engine's camera/physics subject. Only the
 * argument used by Always for presence and the clone template is pinned. */
#ifndef OSO_SHELL_RIDE_H
#define OSO_SHELL_RIDE_H
#include "oso_actor_io.h"

void oso_shell_reset(void);
void *oso_shell_main(OsoSeats *native,void *main);
int oso_shell_prepare(OsoSeats *native,const OsoSeatFrame *frame);
void oso_shell_inputs(OsoSeatFrame *frame,const OsoInputAge *primary,const OsoInputAge inputs[4]);
int oso_shell_route(void *actor,unsigned extra,const OsoInputAge applied[4]);
int oso_shell_primary_rearm(void *actor,int route);
int oso_shell_active(void);
int oso_shell_staged(void *actor);
void oso_shell_landing_clones(OsoSeats *native,const OsoSeatFrame *frame,unsigned fresh);
void *oso_shell_vehicle(void);
unsigned oso_shell_pilot(void);
int oso_shell_connection(unsigned seat,unsigned long owner,unsigned long generation);
int oso_shell_native_loss(void *actor);
#endif

#if defined(OSO_SHELL_IMPLEMENTATION) && !defined(OSO_SHELL_DEFINED)
#define OSO_SHELL_DEFINED

#ifndef OSO_VEHICLE_H
#include "oso_vehicle.h"
#endif
enum { OSO_SHELL_IDLE, OSO_SHELL_ARMED, OSO_SHELL_PENDING,
       OSO_SHELL_RIDING, OSO_SHELL_LANDING, OSO_SHELL_BLOCKED };

typedef struct {
    OsoSeats *native;
    HIE_tdstSuperObject *world,*hero,*shell;
    uint64_t session,revision,ticket,lease[4];
    unsigned long owner[4],generation[4],sequence[4],edge,handback,primary_pad;
    const OsoShellProfile *profile;
    unsigned phase,pilot,authorized,boarding,crash,awaiting_loss,stable,vacant,keys[4];
#ifdef OSO_ASTRO_SURVIVOR
    unsigned astro,astro_request,astro_cap;
    unsigned long astro_socket;
    HIE_tdstSuperObject *astro_driver;
    unsigned astro_relief,astro_relief_cap;
    unsigned long astro_relief_socket;
    HIE_tdstSuperObject *astro_relief_driver;
#endif
#ifdef OSO_MANUAL_BOARD
    unsigned manual_guest,manual_zero;
#endif
#ifdef OSO_MANUAL_CRASH
    unsigned loss_seat,loss_wait,loss_release;
    unsigned long loss_socket,loss_clock;
    HIE_tdstSuperObject *loss_driver;
    AI_tdstNodeInterpret *loss_rule;
#endif
    OsoStand floor;
} OsoShellRide;
static OsoShellRide oso_ride;

void oso_shell_reset(void)
{
    oso_ride=(OsoShellRide){0};
}

static const OsoShellProfile *oso_shell_map(void)
{
    return oso_shell_profile(g_stEngineStructure.szLevelName);
}

static int oso_shell_hero(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    /* The rider can be hidden or inactive. Do not mistake a vacant seat
       for a missing template, nor a pooled copy for the linked hero. */
    return st && !st->otObjectPersonalType && !st->otObjectFamilyType &&
           !st->otObjectModelType && !(st->ucMiscFlags&GAM_C_Always);
}

/* Refuse to clone even a different instance of this model. Only the
 * audited personal ID can subsequently pass the mount proof. */
static int oso_shell_model(HIE_tdstSuperObject *so,const OsoShellProfile *profile)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    return st && profile && st->otObjectFamilyType==profile->family &&
           st->otObjectModelType==profile->model;
}

/* R01: MIC_Obus_Comple. Variable 32 is a live Boolean, not a rider
 * pointer. The mount macro writes it; the normal dismount clears it.
 * Behavior 12 has a separate return path. Never write the script buffer. */
static unsigned oso_shell_behavior(HIE_tdstSuperObject *so,const OsoShellProfile *profile,int mounted)
{
    const char *name;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *scripts;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *field;
    if (!oso_shell_model(so,profile) || (oso_std(so)->ucMiscFlags&GAM_C_Always) ||
        oso_std(so)->otObjectPersonalType!=profile->id-1 ||
        !(name=fn_szFindPersonalTypeNameOfPersonalType(profile->id-1)) || strcmp(name,profile->personal) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
        !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(scripts=*ai->p_p_stScriptAI) || scripts->ulNbComport!=21 || !scripts->p_stComport ||
        !(mem=mind->p_stDsgMem) || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        !mem->p_cDsgMemBuffer || !vars->p_stDsgVarInfo || vars->ucNbDsgVar!=46 ||
        vars->ulSize!=190) return 0;
    field=vars->p_stDsgVarInfo+32;
    if (field->eDsgVarTypeId!=eDsgVarType_Boolean || field->ulOffsetInDsgMem!=183 ||
        (unsigned char)mem->p_cDsgMemBuffer[183]>1 ||
        (mounted && mem->p_cDsgMemBuffer[183]!=1)) return 0;
    for (unsigned i=0;i<21;i++)
        if (ai->p_stCurrentComport==(AI_tdstComport *)scripts->p_stComport+i) return i+1;
    return 0;
}

/* A native remount may occur before the landing hold expires. Retire
 * the previous ticket and all rider identities before taking a new set. */
static void oso_shell_idle(OsoShellRide *s)
{
    OsoShellRide idle={0};
    idle.native=s->native;
    idle.world=s->world;
    idle.hero=s->hero;
    idle.profile=s->profile;
    idle.session=s->session;
    idle.revision=s->revision;
    *s=idle;
}

static int oso_shell_bound(void)
{
    OsoShellRide *s=&oso_ride;
    OsoSeats *n=s->native;
    return n && s->world && s->world==gp_stDynamicWorld && s->profile==oso_shell_map() &&
           n->local==1 && n->hero==s->hero && n->ops.context==s->hero &&
           n->session==s->session && n->revision==s->revision &&
           oso_shell_hero(s->hero);
}

int oso_shell_active(void)
{
    return oso_ride.phase!=OSO_SHELL_IDLE && oso_shell_bound();
}

int oso_shell_staged(void *actor)
{
    return actor && oso_shell_active() && !!oso_extra_seat(oso_ride.native,actor);
}

void *oso_shell_vehicle(void)
{
    return oso_ride.phase==OSO_SHELL_RIDING && oso_ride.shell==g_stEngineStructure.g_hMainActor &&
           oso_shell_bound() ? oso_ride.shell : NULL;
}

/* Compare both identities: the owner survives a relay reservation; the
 * native lease distinguishes pool reuse and a replacement in the same slot.
 * A shell hides Rayman, so Active is not a requirement on the rider. */
static int oso_shell_alive(unsigned i)
{
    OsoShellRide *s=&oso_ride;
    HIE_tdstSuperObject *so=oso_player_actor(i+1);
    MS_tdxHandleToStandardGame st;
    return s->owner[i] && s->owner[i]==oso_owner_id(i) && s->lease[i] &&
           s->lease[i]==oso_actor_generation(i+1) &&
           (oso_active_roster()&oso_combat_roster()&~oso_campaign_deaths()&(1u<<i)) &&
           so && (st=oso_std(so)) && !st->otObjectFamilyType && !st->otObjectModelType &&
           st->ucHitPoints && st->ucHitPointsMax && !oso_hero_terminal(so) &&
           (i ? !!(st->ucMiscFlags&GAM_C_Always) : so==s->hero);
}

/* Called only from the director's validated, non-clone edge path. The
 * native SetMainActor procedure queues g_hNextMainActor: do not claim
 * success until GameEng actually installs this exact object next step. */
static void oso_shell_edge(void *actor,const OsoRule *r)
{
    OsoShellRide *s=&oso_ride;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    const OsoShellProfile *p=s->profile;
    OsoSeats *n=s->native;
    if (!n || !p || !r || r->reflex || r->actor!=p->id ||
        r->family!=p->family || r->model!=p->model ||
        !oso_director_map_equal(r->level,g_stEngineStructure.szLevelName) ||
        !oso_director_host() || !oso_shell_bound() ||
        oso_shell_behavior(actor,s->profile,0)!=r->to) return;
    if (s->phase==OSO_SHELL_RIDING) {
        if (actor!=s->shell) return;
        if (s->boarding) {
            /* The native action ends well after the main switch. Never
             * borrow a pad or infer a driving crash from a different edge. */
            if (r->from!=18 || r->to!=6 || !oso_shell_behavior(actor,s->profile,1)) {
                s->phase=OSO_SHELL_BLOCKED;
                s->pilot=s->authorized=0;
            }
            s->boarding=0;
            return;
        }
        /* M19 can be triggered by Jump or a path flag. d43 selects I5
         * instead of I7. Only the installed main gets a final pose. */
        if (!p->automatic && r->from==6 && (r->to==7 || r->to==5) && !s->crash &&
             g_stEngineStructure.g_hNextMainActor==s->hero &&
             !oso_shell_behavior(actor,s->profile,1)) {
            s->handback=now;
            s->authorized=0;
            return;
        }
        /* A loose I5/I7 shell can also explode in this traversal. I12
         * only returns Ray and enters the loss wait while d32 is set. */
        if (r->to==12 && !s->handback && oso_shell_behavior(actor,p,1)) {
            s->crash=1;
            s->authorized=0;
        }
        /* Mounted shells return control to Rayman before the shell finishes
         * FrozenWait and calls PlayerIsDeadWithPlacement. Preserve only
         * that shell's verified crash -> return, never a normal dismount. */
        s->awaiting_loss=s->crash && r->from==12 && r->to==20 && oso_shell_behavior(actor,p,1) &&
            g_stEngineStructure.g_hNextMainActor==s->hero;
#ifdef OSO_MANUAL_CRASH
        if (s->awaiting_loss && s->manual_zero && oso_shell_vehicle()==actor &&
            s->pilot>1 && s->pilot<=4 && oso_shell_alive(s->pilot-1)) {
            /* The pilot is cleared when Always observes the main swap. */
            s->loss_seat=s->pilot;
            s->loss_driver=oso_player_actor(s->pilot);
            s->loss_socket=s->generation[s->pilot-1];
        }
#endif
        return;
    }
#ifdef OSO_MANUAL_CRASH
    if (s->phase==OSO_SHELL_LANDING && s->manual_guest && s->awaiting_loss &&
        actor==s->shell && r->from==20 && r->to==19 && oso_shell_behavior(actor,p,1))
        s->loss_release=1;
#endif
    if (s->phase==OSO_SHELL_LANDING && actor==s->shell) s->awaiting_loss=0;
    if (g_stEngineStructure.g_hMainActor!=s->hero || oso_scene_active() ||
        oso_life_wiped() || oso_control_sequence()) return;
    if (p->automatic && now==1 && r->from==1 && r->to==21 && !s->phase) {
        s->shell=actor;
        s->phase=OSO_SHELL_ARMED;
        return;
    }
    if (p->automatic) {
        if (s->phase!=OSO_SHELL_ARMED || actor!=s->shell || now!=2 ||
            r->from!=21 || r->to!=13) return;
    } else {
        /* M9 precedes I4/11 -> I18 or the free runner's I7 -> I6.
         * I18 -> I6, I6 -> I13 and I13 -> I6 never establish a ride. */
        int boarding=(r->from==4 || r->from==11) && r->to==18;
        if ((!boarding && !(r->from==7 && r->to==6)) ||
            (s->phase!=OSO_SHELL_IDLE && !(s->phase==OSO_SHELL_LANDING &&
                actor==s->shell && s->handback && !s->crash)) ||
            g_stEngineStructure.g_hNextMainActor!=actor ||
            !oso_shell_behavior(actor,s->profile,1)) return;
        oso_shell_idle(s);
        s->boarding=boarding;
    }
    s->shell=actor;
    s->edge=now;
    s->phase=OSO_SHELL_PENDING;
    for (unsigned i=0;i<4;i++) {
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
        if (!oso_shell_alive(i)) {
            s->owner[i]=0;
            s->lease[i]=0;
        }
        s->generation[i]=s->owner[i];
    }
    s->primary_pad=s->generation[0];
}

/* Host only, before reading presence or comparing native.hero with main.
 * A missing edge, bad schema or shell-first startup cannot turn the
 * vehicle into a template. NULL means abort this actor tick. */
void *oso_shell_main(OsoSeats *native,void *main)
{
    OsoShellRide *s=&oso_ride;
    const OsoShellProfile *profile=oso_shell_map();
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    int shell=profile && oso_shell_model(main,profile);
    if (!profile || !native || !oso_director_host() || !gp_stDynamicWorld) {
        oso_shell_reset();
        return shell ? NULL : main;
    }
    s->authorized=0;
    if (s->native && (s->native!=native || !oso_shell_bound())) oso_shell_reset();
    if (s->native && main==s->hero) {
        if (s->phase==OSO_SHELL_RIDING || s->phase==OSO_SHELL_BLOCKED) {
            s->phase=OSO_SHELL_LANDING;
            s->pilot=0;
        }
        if (s->phase==OSO_SHELL_LANDING ||
            (s->phase==OSO_SHELL_ARMED && now==2)) return main;
    }
    if (shell || (s->shell && main==s->shell)) {
        if (!s->native) return NULL;
        if (s->phase==OSO_SHELL_PENDING && main==s->shell &&
            main==g_stEngineStructure.g_hMainActor && now-s->edge==1 &&
            oso_shell_behavior(main,profile,1)==(profile->automatic ? 13u : s->boarding ? 18u : 6u))
            s->phase=OSO_SHELL_RIDING;
        else if (s->phase!=OSO_SHELL_RIDING || main!=s->shell ||
                 !oso_shell_behavior(main,profile,0)) {
            s->phase=OSO_SHELL_BLOCKED;
            s->pilot=0;
            s->shell=main;
        }
        return s->hero;
    }
    oso_shell_reset();
    if (oso_shell_hero(main)) {
        s->native=native;
        s->world=gp_stDynamicWorld;
        s->hero=main;
        s->profile=profile;
        /* First frame: seats_open runs after this call. Bind the session
           in prepare, before any director edge can be observed. */
    }
    return main;
}

/* Ordinary ground-idle only. Require the current matrix, current sector
 * lookup and 12 consecutive stationary, undamaged support reports. */
static int oso_shell_floor(OsoShellRide *s)
{
    HIE_tdstSuperObject *rider=s->hero;
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(rider);
    MS_tdxHandleToStandardGame st=oso_std(rider);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    OsoStand now;
    MTH3D_tdstVector check;
    if (rider!=g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        oso_scene_active() || oso_control_sequence() || oso_life_wiped() ||
        (oso_campaign_deaths()&1u) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&GAM_C_DesactivateAtAll) || !st->ucHitPointsMax ||
        !obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || !table->p_stComport || table->ulNbComport<2 ||
        ai->p_stCurrentComport!=(AI_tdstComport *)table->p_stComport+1 ||
        !oso_reflex(rider,4) || oso_rider_linked(oso_life_dyn(rider)) ||
        !SECT_hFatherSector || !oso_life_floor(rider,&now) || !now.tick || !now.sector)
        goto unsafe;
    check=now.pos;
    if (SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&check)!=now.sector) goto unsafe;
    if (!s->stable || s->floor.tick+1!=now.tick || s->floor.sector!=now.sector ||
        s->floor.hp!=now.hp || oso_cp_distance(s->floor.pos,now.pos)>.0025) {
        s->floor=now;
        s->stable=0;
    }
    s->floor.tick=now.tick;
    return ++s->stable>=12;
unsafe:
    s->stable=0;
    return 0;
}

#ifdef OSO_DIRECTOR_H
/* Always copies complex dynamics, including platform and lock, but parents
 * new heroes to the world. Staged guests cannot run mechanics to correct
 * that mismatch. Only discard a proven copy in the successful spawn batch,
 * before any guest step. Check the pinned template directly: P1 can be vacant. */
static void oso_landing_clones(OsoSeats *native,const OsoSeatFrame *frame,unsigned fresh)
{
    HIE_tdstSuperObject *hero=native->hero,*support;
    DNM_tdstDynamics *source;
    if (!frame || frame->tick!=native->tick || frame->session!=native->session ||
        frame->revision!=native->revision || g_stEngineStructure.g_hMainActor!=hero ||
        g_stEngineStructure.g_hNextMainActor || HIE_fn_SO_bIsSuperimposed(hero) ||
        !(support=hero->hFatherDyn) || support==gp_stDynamicWorld ||
        support->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        !(source=oso_life_dyn(hero)) || !DNM_M_bDynamicsIsComplexSize(source) ||
        DNM_M_hDynamicsGetPlatformSO(source)!=support) return;
    fresh&=frame->occupied & oso_active_roster() & ~(frame->dead|oso_campaign_deaths());
    for (unsigned i=1;i<4;i++) {
        HIE_tdstSuperObject *so=native->slot[i].actor;
        DNM_tdstDynamics *copy;
        MS_tdxHandleToStandardGame st;
        if (!(fresh&(1u<<i)) || !so || so==hero || so!=oso_player_actor(i+1) ||
            !oso_owner_id(i) || !frame->lease[i] || frame->lease[i]!=oso_actor_generation(i+1) ||
            so->hFatherDyn!=gp_stDynamicWorld || HIE_fn_SO_bIsSuperimposed(so) || oso_has_interaction(so) ||
            !(st=oso_std(so)) || st->h_SuperObject!=so || !(st->ucMiscFlags&GAM_C_Always) ||
            st->otObjectFamilyType || st->otObjectModelType ||
            !(copy=oso_life_dyn(so)) || copy==source || !DNM_M_bDynamicsIsComplexSize(copy) ||
            DNM_M_hDynamicsGetPlatformSO(copy)!=support ||
            DNM_M_bDynamicsIsLockPlatform(copy)!=DNM_M_bDynamicsIsLockPlatform(source)) continue;
        DNM_M_vDynamicsSetPlatformSO(copy,NULL);
        DNM_M_bDynamicsSetLockPlatform(copy,0);
    }
}

void oso_shell_landing_clones(OsoSeats *native,const OsoSeatFrame *frame,unsigned fresh)
{
    OsoShellRide *s=&oso_ride;
    if (s->phase==OSO_SHELL_LANDING && s->handback && !s->crash &&
        native==s->native && oso_shell_bound() && oso_director_host())
        oso_landing_clones(native,frame,fresh);
}
#endif

/* Refresh only living private heroes on the same lease. Validate the whole
 * batch before dropping anything. seats_apply retains HP on pool failure. */
#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H)
static void oso_ski_journal_refresh(unsigned i);
#endif
static int oso_shell_release(OsoSeats *n,const OsoSeatFrame *frame)
{
    unsigned live=frame->ready & oso_active_roster() & oso_combat_roster() &
                  ~frame->dead & ~oso_campaign_deaths();
    unsigned char hp[4]={0},maximum[4]={0};
    for (unsigned i=1;i<4;i++) {
        HIE_tdstSuperObject *so=n->slot[i].actor;
        MS_tdxHandleToStandardGame st;
        DNM_tdstDynamics *dyn;
        if (!(live&(1u<<i)) || !so) continue;
        if (so!=oso_player_actor(i+1) || !frame->lease[i] ||
            frame->lease[i]!=oso_actor_generation(i+1) || !(st=oso_std(so)) ||
            st->otObjectFamilyType || st->otObjectModelType || !(st->ucMiscFlags&GAM_C_Always) ||
            !(dyn=oso_life_dyn(so))) return 0;
        /* Don't break an unrelated native carry or hierarchy link. An
           already attached guest resumes in place instead of holding the
           rest of the party indefinitely while its own AI is suspended. */
        if (so->hFatherDyn!=gp_stDynamicWorld || HIE_fn_SO_bIsSuperimposed(so) ||
            oso_rider_linked(dyn) || oso_has_interaction(so)) continue;
        if (!st->ucHitPoints || !st->ucHitPointsMax || oso_hero_terminal(so)) continue;
        hp[i]=st->ucHitPoints;
        maximum[i]=st->ucHitPointsMax;
    }
    for (unsigned i=1;i<4;i++) if (hp[i]) {
        oso_seat_refresh(n,i,hp[i],maximum[i]);
#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H)
        oso_ski_journal_refresh(i);
#endif
    }
    return 1;
}

/* Immediately after oso_actor_frame. While true skip generic handoff and
 * chair recovery. Do not skip presence, input polling or seats_apply. */
int oso_shell_prepare(OsoSeats *native,const OsoSeatFrame *frame)
{
    OsoShellRide *s=&oso_ride;
    unsigned eligible=0;
    if (!s->native || native!=s->native) return 0;
    if (s->phase==OSO_SHELL_IDLE) {
        s->session=native->session;
        s->revision=native->revision;
        return 0;
    }
    s->authorized=0;
    s->ticket=0;
    if (!oso_shell_bound() || !frame || frame->session!=native->session ||
        frame->revision!=native->revision || frame->tick!=native->tick+1) return 1;
#ifdef OSO_MANUAL_BOARD
    if (s->phase==OSO_SHELL_LANDING && s->manual_zero && s->handback &&
        !s->crash && !s->awaiting_loss && g_stEngineStructure.g_hMainActor==s->hero &&
        !g_stEngineStructure.g_hNextMainActor && !oso_std(s->hero)->ucHitPoints) {
        /* No living floor source: resume guests in place, never clone a corpse. */
        oso_shell_idle(s);
        return 0;
    }
#endif
#ifdef OSO_MANUAL_CRASH
    /* I19 has no rules or schedule. Only its actual edge releases a
     * declined loss, on the next seat frame, at the guests' own positions. */
    if (s->phase==OSO_SHELL_LANDING && s->loss_release && !s->awaiting_loss &&
        g_stEngineStructure.g_hMainActor==s->hero && !g_stEngineStructure.g_hNextMainActor) {
        oso_shell_idle(s);
        return 0;
    }
#endif
    if (s->phase==OSO_SHELL_LANDING && !s->awaiting_loss &&
        oso_shell_floor(s) && oso_shell_release(native,frame)) {
        oso_shell_idle(s);
        return 0;
    }
    if (s->phase!=OSO_SHELL_RIDING) return 1;
    s->ticket=frame->tick;
    for (unsigned i=0;i<4;i++) {
        unsigned b=1u<<i;
        /* Never accept a cached mailbox after a vacancy. A reserved
           reconnect needs the relay's rotated connection binding. */
        if (!(oso_active_roster()&b)) s->vacant|=b;
        if ((frame->ready&~frame->dead&b) && frame->lease[i]==s->lease[i] &&
            !(s->vacant&b) && oso_shell_alive(i)) eligible|=b;
    }
    if (!(eligible&oso_seat_bit(s->pilot))) {
        s->pilot=0;
        for (unsigned i=0;i<4;i++) if (eligible&(1u<<i)) { s->pilot=i+1; break; }
    }
    return 1;
}

/* Optional: after atomic presence reconciliation, supply the CURRENT
 * connection generation from a trusted relay binding, never from inputN.
 * Without it a reserved reconnect stays staged for the rest of the ride. */
int oso_shell_connection(unsigned seat,unsigned long owner,unsigned long generation)
{
    OsoShellRide *s=&oso_ride;
    unsigned i=seat-1;
    if (i>=4 || !owner || !generation || !oso_shell_active() ||
        owner!=s->owner[i] || owner!=oso_owner_id(i) ||
        !(oso_active_roster()&(1u<<i)) || generation<s->generation[i] ||
        ((s->vacant&(1u<<i)) && generation==s->generation[i])) return 0;
    if (s->generation[i]!=generation) {
        s->sequence[i]=0;
        if (s->authorized==seat) s->authorized=0;
    }
    s->generation[i]=generation;
    s->vacant&=~(1u<<i);
    return 1;
}

static unsigned oso_shell_snapshot_pilot(int publishing)
{
    OsoShellRide *s=&oso_ride;
    unsigned behavior;
    MS_tdxHandleToStandardGame st;
    int returning=publishing && s->handback &&
        s->handback==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        g_stEngineStructure.g_hNextMainActor==s->hero;
    if (!s->pilot || !oso_shell_vehicle() || s->crash || oso_scene_active() ||
        oso_control_sequence() || oso_life_wiped() || !oso_shell_alive(s->pilot-1) ||
        !(behavior=oso_shell_behavior(s->shell,s->profile,!returning)) || behavior==12 ||
        (s->handback && (!returning || (behavior!=7 && behavior!=5))) ||
        !(st=oso_std(s->shell)) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&GAM_C_DesactivateAtAll)) return 0;
    return s->pilot;
}

unsigned oso_shell_pilot(void) { return oso_shell_snapshot_pilot(0); }

/* After mailbox polling, just before seats_apply. A missing/invalid sample
 * is neutral, never permission to pick another pilot or reuse an old mask. */
void oso_shell_inputs(OsoSeatFrame *frame,const OsoInputAge *primary,const OsoInputAge inputs[4])
{
    OsoShellRide *s=&oso_ride;
    unsigned pilot,bit,i;
    const OsoInputAge *a;
    if (!frame || !oso_shell_active()) return;
    s->authorized=0;
    pilot=oso_shell_pilot();
    bit=oso_seat_bit(pilot);
    frame->ready&=1u|bit;
    if (!pilot || s->boarding) return;
    i=pilot-1;
    a=i ? (inputs ? inputs+i : NULL) : primary;
    if (s->ticket && frame->tick==s->ticket && frame->session==s->session && frame->revision==s->revision &&
        frame->lease[i]==s->lease[i] && (frame->ready&~frame->dead&bit) &&
        a && a->valid && a->sampled && a->seen && a->age<15 && a->generation &&
        a->generation==s->generation[i] && a->seq &&
        (a->seq>s->sequence[i] || (a->seq==s->sequence[i] && a->raw==s->keys[i])) &&
        a->raw<=OSO_BUTTONS && (!i || frame->keys[i]==a->raw)) {
        s->sequence[i]=a->seq;
        s->keys[i]=a->raw;
        s->authorized=pilot;
    } else frame->ready&=~bit;
}

/* Replace the extra-seat lookup in oso_actor_enter. -1 skips staged
 * guests, 0 keeps native IPT, 2..4 borrow the regular guest pad, 1 must
 * borrow a freshly neutral pad with all IPT states -2 (no release edge).
 * Check again here: a death or a cut can occur earlier in this traversal. */
int oso_shell_route(void *actor,unsigned extra,const OsoInputAge applied[4])
{
    OsoShellRide *s=&oso_ride;
    if (!actor) return (int)extra;
    if (!oso_shell_active()) {
        /* Missing template at startup or a lost native session. */
        if (actor==g_stEngineStructure.g_hMainActor && actor!=s->hero &&
            oso_shell_map() && oso_director_host() && oso_shell_model(actor,oso_shell_map())) return 1;
        return (int)extra;
    }
    if (extra && oso_shell_staged(actor)) return -1;
    if (actor!=s->shell || actor!=g_stEngineStructure.g_hMainActor) return (int)extra;
    if (!s->authorized || s->native->tick!=s->ticket ||
        s->authorized!=oso_shell_pilot()) return 1;
    if (s->authorized==1) return 0;
    /* A failed late-join batch can advance native.tick without installing
       the new durations. Require the exact sample committed by Always. */
    unsigned i=s->authorized-1;
    if (!applied || !applied[i].sampled || applied[i].generation!=s->generation[i] ||
        applied[i].seq!=s->sequence[i] || applied[i].raw!=s->keys[i] ||
        s->native->slot[i].current!=s->keys[i]) return 1;
    return (int)s->authorized;
}

/* Always calls this only on actor entry, never from an exit proof's route
 * query. A neutral or delegated step swaps its pad back out, leaving the
 * native keyboard's previous turn frozen until P1 next steers. */
int oso_shell_primary_rearm(void *actor,int route)
{
    OsoShellRide *s=&oso_ride;
    unsigned behavior;
    if (!actor || actor!=s->shell || actor!=oso_shell_vehicle() ||
        !oso_shell_tuple(s->profile,14,11,13) || s->boarding || s->crash ||
        s->handback || route<0) return 0;
    behavior=oso_shell_behavior(actor,s->profile,1);
    if (behavior!=6 && behavior!=13) return 0;
    if (route) s->primary_pad=0;
    else if (s->authorized==1 && s->primary_pad!=s->generation[0]) {
        s->primary_pad=s->generation[0];
        return 1;
    }
    return 0;
}

/* Query only inside an actual native PlayerIsDead callback. A crash
 * behavior alone is not a death: the script can return to normal play.
 * The life adapter owns the wipe decision, timer and checkpoint. */
int oso_shell_native_loss(void *actor)
{
    OsoShellRide *s=&oso_ride;
#ifdef OSO_MANUAL_CRASH
    /* A repeat notification by the death that predated boarding cannot
     * stand in for the shell's delayed placement callback. */
    if (s->manual_zero && actor==s->hero) return 0;
#endif
    return actor && s->crash && oso_shell_active() &&
        ((actor==s->shell && actor==oso_shell_vehicle() && oso_shell_behavior(actor,s->profile,1)) ||
         (s->awaiting_loss && s->phase==OSO_SHELL_LANDING && actor==s->shell &&
          g_stEngineStructure.g_hMainActor==s->hero && !g_stEngineStructure.g_hNextMainActor &&
          oso_shell_behavior(actor,s->profile,1)==20) ||
         (s->phase==OSO_SHELL_LANDING && actor==s->hero &&
          actor==g_stEngineStructure.g_hMainActor && oso_hero_terminal(actor)));
}
#endif
