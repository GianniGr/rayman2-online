/* Host director, once after oso_mine_movie.h. See p75-recovery.md.
 * P62 is the positive boarding proof. Losing that proof can revoke flight,
 * but cannot release a guest or make the current main a clone template. */
#ifndef OSO_RAZOR_RECOVERY_H
#define OSO_RAZOR_RECOVERY_H
#include "oso_razor_party.h"

enum { OSO_RR_IDLE, OSO_RR_HOLD, OSO_RR_SKIP, OSO_RR_SKIP_CLEAN,
       OSO_RR_FLY, OSO_RR_RIDE, OSO_RR_CRASH, OSO_RR_SWAP, OSO_RR_WAIT,
       OSO_RR_DISMOUNT, OSO_RR_GROUND, OSO_RR_BLOCKED, OSO_RR_END };
typedef struct {
    uint64_t lease;
    unsigned long owner,generation;
    unsigned char hp,max;
    int vacant,invalid;
} OsoRazorReserve;
typedef struct {
    AI_tdstNodeInterpret *rule;
    unsigned long step,clock,owner[4],primary_generation;
    uint64_t lease[4];
    unsigned roster;
    AI_tdstMind *stopped_ride;
    AI_tdstComport *called;
    unsigned long call_step;
    unsigned staged;
} OsoRazorWait;
/* Separate from vehicle loss. This proof dies with the visit/allocator. */
typedef struct {
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind;
    uint64_t lease;
    unsigned long owner,step,unhide;
    int entered,marked;
} OsoRazorDeath;
typedef struct {
    OsoSeats *seats;
    HIE_tdstSuperObject *world,*inactive,*ray,*vehicle;
    uint64_t session,revision,prepared,committed,lease[4];
    unsigned long step,swap,loss,owner[4],generation[4];
    unsigned phase,behavior,stable,defer,absent;
    OsoStand floor;
    OsoRazorReserve saved[4];
    OsoRazorWait wait;
    OsoRazorDeath death;
    unsigned long returned,return_owner;
    uint64_t return_lease;
} OsoRazorRecovery;
static OsoRazorRecovery oso_rr;

void oso_razor_recovery_reset(void)
{
    oso_rr=(OsoRazorRecovery){0};
    oso_razor_party_reset();
}

static int oso_rr_bound(void)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoSeats *n=s->seats;
    return n && s->world && gp_stDynamicWorld==s->world &&
           gp_stInactiveDynamicWorld==s->inactive && oso_director_host() &&
           !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") &&
           n->session==s->session && n->revision==s->revision && n->local==1 &&
           n->hero==s->ray && n->ops.context==s->ray &&
           g_stEngineStructure.stEngineTimer.ulTrameNumber>=s->step;
}

int oso_razor_recovery_active(void)
{
    return oso_rr.phase && oso_visit_started && oso_rr_bound();
}

static void oso_rr_stop(unsigned phase)
{
    oso_rr.phase=phase;
    oso_rr.stable=0;
    oso_razor_party_reset();
}

void oso_razor_recovery_pilot_lost(void)
{
    /* A vacant vehicle is still mounted. P72 expires the input ticket. */
    oso_rr.stable=0;
}

static int oso_rr_running(void)
{
    return oso_visit_started && !oso_life_wiped() && !oso_outer && !oso_final_group &&
           !oso_entry_actor &&
           !oso_party_paused() && !oso_reconnecting() && !oso_encounter_waiting() &&
           !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu;
}

static int oso_rr_play(void)
{
    return oso_rr_running() && !oso_control_sequence() && !oso_scene_id();
}

static int oso_rr_skip_running(void)
{
#ifdef OSO_RAZOR_MOVIE
    if (OSO_RAZOR_MOVIE()) return oso_rr_running();
#endif
    return oso_rr_play();
}

void *oso_razor_recovery_vehicle(void)
{
    return oso_rr.phase==OSO_RR_FLY && oso_rr_bound() && oso_rr_play() &&
           oso_rr.step==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
           !g_stEngineStructure.g_hNextMainActor && oso_razor_party.phase==OSO_RP_FLIGHT &&
           oso_razor_party_active() && oso_rp_vehicle(0,13,1) &&
           oso_std(oso_rr.vehicle)->ucHitPoints ? oso_rr.vehicle : NULL;
}

/* A vacant P1 makes its Ray intangible, not the installed vehicle. Native
 * collision continues through automatic turns and crash, after input ends. */
int oso_razor_vehicle_main(void)
{
    return oso_rr.vehicle && oso_rr.vehicle==g_stEngineStructure.g_hMainActor &&
           oso_razor_recovery_active() && oso_rr.vehicle==oso_mine_movie_find(24,17,22,1);
}

/* Preserve P62's exclusions even when its movie/boarding proof has gone.
 * A reservation or stale actor address alone is never a parked guest. */
int oso_razor_recovery_staged(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    unsigned seat;
    if (!so || !oso_rr.phase || !(seat=oso_extra_seat(oso_rr.seats,actor)) ||
        !oso_razor_recovery_active()) return 0;
    if (oso_razor_party_active()) return oso_razor_party_staged(actor);
    if (seat<2 || seat>4 || actor!=oso_player_actor(seat) || !oso_owner_id(seat-1) ||
        !oso_actor_generation(seat) || oso_actor_generation(seat)!=oso_rr.seats->slot[seat-1].lease ||
        !(oso_campaign_live(1)&oso_seat_bit(seat))) return 0;
    st=oso_std(so);
    return st && st->h_SuperObject==so && (st->ucMiscFlags&GAM_C_Always) &&
           st->ucHitPointsMax && so->hFatherDyn==oso_rr.world && !HIE_fn_SO_bIsSuperimposed(so) &&
           !oso_has_interaction(so) && oso_life_dyn(so) && !oso_rider_linked(oso_life_dyn(so));
}

/* A native restart bypasses C2. Only #18's actual restart branch may
 * enter BOARD directly. Still require P62's queue and next-step install. */
static int oso_rr_restart(HIE_tdstSuperObject *actor)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(actor);
    AI_tdstMind *m;
    HIE_tdstSuperObject *v=oso_mine_movie_find(24,17,22,1);
    if (!obj || !obj->h_Brain || !(m=obj->h_Brain->p_stMind) ||
        !oso_mine_movie_byte(m,0,eDsgVarType_Boolean,4,0) || !oso_reflex(actor,3) ||
        !oso_rr_play() || !v || g_stEngineStructure.g_hMainActor!=oso_rr.ray ||
        g_stEngineStructure.g_hNextMainActor ||
        oso_razor_party_template(oso_rr.seats,oso_rr.ray)!=oso_rr.ray || !oso_rp_bound()) return 0;
    oso_razor_party.vehicle=v;
    if (!oso_rp_vehicle(0,1,0) && !oso_rp_vehicle(0,21,0)) return 0;
    oso_rr.vehicle=v;
    oso_razor_party.start=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_razor_party.phase=OSO_RP_BOARD;
    return 1;
}

static void oso_rr_ride_edge(const OsoRule *e)
{
    OsoRazorRecovery *s=&oso_rr;
    void *next=g_stEngineStructure.g_hNextMainActor;
    unsigned from=(unsigned)e->from,to=(unsigned)e->to;
    int dismount=from==6 && (to==5 || to==7);
    if (g_stEngineStructure.g_hMainActor!=s->vehicle || from!=s->behavior ||
        !oso_rp_bound() || !oso_rp_vehicle(from,to,!dismount))
        goto unsupported;
    s->behavior=to;
    if (!next && from==13 && (to==6 || to==15)) s->phase=OSO_RR_RIDE;
    else if (!next && (from==13 || from==15 || from==6) && to==12) s->phase=OSO_RR_CRASH;
    else if (next==s->ray && ((from==12 && to==20) || dismount)) {
        s->swap=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->phase=dismount ? OSO_RR_DISMOUNT : OSO_RR_SWAP;
    } else goto unsupported;
    return;
unsupported:
    oso_rr_stop(OSO_RR_BLOCKED);
}

static int oso_rr_death_held(void)
{
    MS_tdxHandleToStandardGame st=oso_std(oso_rr.ray);
    unsigned long mask=GAM_C_CustBitNoMechanic|GAM_C_CustBitNoAnimPlayer;
    return st && (st->ulCustomBits&mask)==mask && (oso_rr.ray->ulFlags&HIE_C_Flag_ulHidden);
}

#ifdef OSO_LIFE_H
static void oso_rr_handback_edge(AI_tdstMind *m);
#endif

static void oso_razor_recovery_edge(void *actor,const OsoRule *e,unsigned long count)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorParty *p=&oso_razor_party;
    AI_tdstMind *m;
    if (!actor || !e || strcmp(e->level,"Rhop_10") || !oso_rr_bound() ||
        !oso_visit_started || s->phase==OSO_RR_END) return;
    if (actor==s->ray && s->death.st && !e->reflex) {
        OsoRazorDeath *d=&s->death;
        if (!d->entered && e->from==22 && e->to==44 && d->step==s->step &&
            count==46 && oso_rr_death_held()) d->entered=1;
        else if (!d->entered || e->from!=44 || e->to!=45) *d=(OsoRazorDeath){0};
    }
    if (e->reflex) {
        if (!s->phase && e->actor==18 && e->family==15 && e->model==17 && count==3 &&
            e->from==1 && e->to==3 && actor==oso_mine_movie_find(18,15,17,1))
            s->phase=oso_rr_restart(actor) ? OSO_RR_HOLD : OSO_RR_BLOCKED;
        return;
    }
    if (e->actor==55 && count==9 && e->family==15 && e->model==39 &&
        actor==oso_mine_movie_find(55,15,39,1)) {
        oso_rr_stop(OSO_RR_END);
        return;
    }
    if (e->actor==24) {
        if (!s->phase) {
            if (e->to==13 && actor==oso_mine_movie_find(24,17,22,1))
                oso_rr_stop(OSO_RR_BLOCKED);
            return;
        }
        if (actor!=s->vehicle || count!=21 || e->family!=17 || e->model!=22)
            goto unsupported;
        /* Fresh zero HP still belongs to Ray's M58. Only a previously
         * stopped primary can use the paired vehicle teardown instead. */
        if (s->phase==OSO_RR_WAIT && s->behavior==20 && e->from==20 && e->to==19 &&
            g_stEngineStructure.g_hMainActor==s->ray && !g_stEngineStructure.g_hNextMainActor &&
            s->ray==oso_mine_movie_find(1,0,0,0) && !oso_std(s->ray)->ucHitPoints &&
            actor==oso_mine_movie_find(24,17,22,0) &&
            (m=oso_mine_movie_mind(actor,21,20,19,46,190)) && oso_mine_movie_rule(m,1) &&
            oso_mine_movie_byte(m,32,eDsgVarType_Boolean,183,1)) {
            s->behavior=19;
#ifdef OSO_LIFE_H
            oso_rr_handback_edge(m);
#endif
            return;
        }
        if (s->phase==OSO_RR_FLY || s->phase==OSO_RR_RIDE || s->phase==OSO_RR_CRASH) {
            oso_rr_ride_edge(e);
            return;
        }
        if (s->phase==OSO_RR_GROUND && e->to!=13) return;
        if (s->phase!=OSO_RR_HOLD || p->phase!=OSO_RP_BOARD) goto unsupported;
    } else if (e->actor==51) {
        if (count!=9 || e->family!=15 || e->model!=39 ||
            actor!=oso_mine_movie_find(51,15,39,1)) return;
        if (!s->phase) {
            if (e->to==4 || e->to==8) goto unsupported; /* missed entry */
            if (e->from!=1 || e->to!=6) return;
            /* The first director callback may have started the visit. */
            if (!p->seats) oso_razor_party_template(s->seats,s->ray);
        } else if (actor!=p->controller || !oso_rp_bound()) goto unsupported;
        else if (e->to==8 || s->phase==OSO_RR_SKIP) {
            if (!oso_rr_skip_running() || g_stEngineStructure.g_hMainActor!=s->ray ||
                g_stEngineStructure.g_hNextMainActor ||
                !(m=oso_rp_controller(e->from,e->to)) || !oso_mine_movie_rule(m,2))
                goto unsupported;
            if (s->phase==OSO_RR_HOLD && p->phase==OSO_RP_MOVIE && e->from==4 && e->to==8)
                s->phase=OSO_RR_SKIP;
            else if (s->phase==OSO_RR_SKIP && e->from==8 && e->to==2 &&
                     !(oso_std(s->ray)->ulCustomBits&0x12000ul)) s->phase=OSO_RR_SKIP_CLEAN;
            else goto unsupported;
            return;
        } else if (s->phase!=OSO_RR_HOLD) goto unsupported;
    } else return;
    oso_razor_party_edge(actor,e,count);
    if (!p->phase) goto unsupported;
    s->vehicle=p->vehicle;
    s->phase=OSO_RR_HOLD;
    return;
unsupported:
    oso_rr_stop(OSO_RR_BLOCKED);
}

void oso_razor_recovery_activate(void *caller,void *target)
{
    OsoRazorParty *p=&oso_razor_party;
    AI_tdstMind *m;
    if (!caller || !target || !oso_rr_bound()) return;
    if (caller==oso_mine_movie_find(20,16,19,1) &&
        target==oso_mine_movie_find(55,15,39,0) &&
        oso_mine_movie_mind(caller,25,0,12,71,359)) {
        oso_rr_stop(OSO_RR_END);
        return;
    }
    if (caller!=p->controller || target!=p->vehicle) return;
    if (oso_rr.phase==OSO_RR_SKIP_CLEAN && oso_rp_bound() &&
        target==oso_mine_movie_find(24,17,22,0) &&
        g_stEngineStructure.g_hMainActor==p->ray && !g_stEngineStructure.g_hNextMainActor &&
        (m=oso_rp_controller(8,2)) && oso_mine_movie_rule(m,4)) {
        p->phase=OSO_RP_BOARD;
        oso_rr.phase=OSO_RR_HOLD;
    } else oso_razor_party_activate(caller,target);
    if (p->phase!=OSO_RP_BOARD) oso_rr_stop(OSO_RR_BLOCKED);
}

static int oso_rr_vehicle_state(unsigned behavior,int mounted)
{
    AI_tdstMind *m;
    HIE_tdstSuperObject *v=oso_rr.vehicle;
    return v && v==oso_mine_movie_find(24,17,22,behavior && behavior!=19) &&
           (m=oso_mine_movie_mind(v,21,0,behavior,46,190)) &&
           oso_mine_movie_byte(m,32,eDsgVarType_Boolean,183,mounted);
}

/* Phase zero hands the guest its physical controls. Only an applied frame
 * outside the hold can do that, including before C2. A missed mount,
 * crash handback, failed apply or unpaired main change cannot release. */
static int oso_razor_recovery_physical(void)
{
    OsoRazorRecovery *s=&oso_rr;
    HIE_tdstSuperObject *v;
    AI_tdstMind *m;
    if (s->phase!=OSO_RR_IDLE || !s->committed || !oso_rr_bound() || !oso_rr_play() ||
        s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        s->committed!=s->seats->tick || g_stEngineStructure.g_hNextMainActor ||
        s->ray!=g_stEngineStructure.g_hMainActor || s->ray!=oso_mine_movie_find(1,0,0,1) ||
        (oso_std(s->ray)->ulCustomBits&0x12000ul) || oso_reflex(s->ray,14)) return 0;
    v=oso_mine_movie_find(24,17,22,0);
    return v && (m=oso_mine_movie_mind(v,21,0,0,46,190)) &&
           oso_mine_movie_byte(m,32,eDsgVarType_Boolean,183,0);
}

void *oso_razor_recovery_template(OsoSeats *n,void *main)
{
    OsoRazorRecovery *s=&oso_rr;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    void *result;
    if (strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) {
        oso_razor_recovery_reset();
        return main;
    }
    if (!n || !main || main!=g_stEngineStructure.g_hMainActor) return NULL;
    if (s->seats && (s->seats!=n || !oso_rr_bound())) {
        /* A stale epoch cannot reopen from a movie pose. The coordinator
         * resets both adapters at the actual visit/allocator boundary. */
        if (s->phase) {
            oso_rr_stop(OSO_RR_BLOCKED);
            return NULL;
        }
        oso_razor_recovery_reset();
    }
    if (!s->seats) {
        if (main!=oso_mine_movie_find(1,0,0,0)) return NULL;
        return oso_razor_party_template(n,main);
    }
    s->step=now;
    s->committed=0;
    s->prepared=0;
    s->absent=0;
    if (s->ray!=oso_mine_movie_find(1,0,0,0)) {
        oso_rr_stop(OSO_RR_BLOCKED);
        return NULL;
    }
    if (oso_life_wiped()) oso_rr_stop(OSO_RR_END);
    if (s->phase==OSO_RR_SWAP || s->phase==OSO_RR_DISMOUNT) {
        int crash=s->phase==OSO_RR_SWAP;
        int ok=main==s->ray && !g_stEngineStructure.g_hNextMainActor && now==s->swap+1 &&
               oso_rr_vehicle_state(s->behavior,crash);
        oso_rr_stop(!ok ? OSO_RR_BLOCKED : crash ? OSO_RR_WAIT : OSO_RR_GROUND);
    }
    if (s->phase==OSO_RR_WAIT && (main!=s->ray || !oso_rr_vehicle_state(s->behavior,1)))
        oso_rr_stop(OSO_RR_BLOCKED);
    if (s->phase==OSO_RR_END || s->phase==OSO_RR_BLOCKED || s->phase==OSO_RR_WAIT ||
        s->phase==OSO_RR_GROUND) {
        if (s->phase==OSO_RR_GROUND && main!=s->ray) oso_rr_stop(OSO_RR_BLOCKED);
        return s->ray;
    }
    result=oso_razor_party_template(n,main);
    if (!result || result!=s->ray || (s->phase && !oso_razor_party.phase) ||
        (s->phase>=OSO_RR_FLY && !oso_rp_vehicle(0,s->behavior,1)))
        oso_rr_stop(OSO_RR_BLOCKED);
    else if (s->phase==OSO_RR_HOLD && oso_razor_party.phase==OSO_RP_FLIGHT) {
        s->phase=OSO_RR_FLY;
        s->behavior=13;
    }
    return s->ray;
}

/* Fix I45r1 n27 -> M58. No timer- or zero-HP-only loss. */
static int oso_rr_ray_death(void *next,void *first,void *second)
{
    extern AI_tdstNodeInterpret *g_p_stTreeMacro;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *call,*n;
    AI_tdstMacro *macro;
    HIE_tdstSuperObject *ray=oso_rr.ray;
    if (oso_std(ray)->ucHitPoints || first!=HIE_fn_hGetSuperObjectObject(ray) || second ||
        !(m=oso_mine_movie_mind(ray,46,44,45,115,523)) ||
        m->p_stIntelligence!=g_p_stIntelligence || ucIsInSchedule ||
        g_ucIsInMacro!=1 || g_ucNRule!=1 ||
        !(c=m->p_stIntelligence->p_stCurrentComport) || c->ucNbRules!=1 || !c->p_stRules ||
        !(call=c->p_stRules[0].p_stNodeInterpret) || g_p_stTreeMacro!=call+27 ||
        call[27].eType!=E_ti_MacroRef || !(macro=call[27].uParam.p_stMacro) ||
        !macro->p_stInitTree || !macro->p_stCurrentTree ||
        !(n=macro->p_stInitTree->p_stNodeInterpret) ||
        n!=macro->p_stCurrentTree->p_stNodeInterpret) return 0;
    return next==n+9 && n[6].eType==E_ti_Procedure &&
           n[6].uId.eProcedureId==eProc_PlayerIsDeadWithPlacement;
}

/* Only the fixed, on-foot P1 before the real C2. Never borrow a vacant
 * template, a movie hold or the M58 issued after a vehicle crash. */
static int oso_rr_death_bound(const OsoRazorDeath *d)
{
    OsoRazorRecovery *s=&oso_rr;
    HIE_tdstSuperObject *v,*controller;
    AI_tdstMind *m;
    return !s->phase && !oso_razor_party.phase && oso_rr_bound() && oso_rr_play() &&
           s->step==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
           s->committed && s->committed==s->seats->tick &&
           d->owner && d->owner==oso_owner_id(0) && d->lease &&
           d->lease==s->seats->localLease && d->lease==oso_actor_generation(1) &&
           (oso_active_roster()&1u) && s->ray==oso_player_actor(1) &&
           s->ray==g_stEngineStructure.g_hMainActor && !g_stEngineStructure.g_hNextMainActor &&
           s->ray==oso_mine_movie_find(1,0,0,1) && d->st==oso_std(s->ray) &&
           !HIE_fn_SO_bIsSuperimposed(s->ray) && !oso_rider_linked(oso_life_dyn(s->ray)) &&
           (controller=oso_mine_movie_find(51,15,39,0)) &&
           oso_mine_movie_mind(controller,9,0,1,120,4147) &&
           (v=oso_mine_movie_find(24,17,22,0)) && (m=oso_mine_movie_mind(v,21,0,0,46,190)) &&
           oso_mine_movie_byte(m,32,eDsgVarType_Boolean,183,0);
}

/* After the self write at Fix I22r1 -> M7 n35, before n38 and n41.
 * The PC loader can insert a rumble at either site independently. */
void oso_razor_death_bit(void *actor,void *next,unsigned long before)
{
    extern AI_tdstNodeInterpret *g_p_stTreeMacro;
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorDeath d={0};
    AI_tdstComport *c;
    AI_tdstNodeInterpret *root,*site,*n;
    AI_tdstMacro *macro;
    if (!actor || actor!=s->ray || s->phase) return;
    s->death=d;
    d.st=oso_std(s->ray);
    d.owner=oso_owner_id(0);
    d.lease=oso_actor_generation(1);
    if (!d.st || !oso_rr_death_bound(&d) || (oso_campaign_deaths()&1u) ||
        d.st->ucHitPoints || (before&(GAM_C_CustBitNoMechanic|GAM_C_CustBitNoAnimPlayer)) ||
        d.st->ulCustomBits!=(before|GAM_C_CustBitNoMechanic) || !oso_reflex(actor,1) ||
        !(d.mind=oso_mine_movie_mind(actor,46,0,22,115,523)) ||
        d.mind->p_stIntelligence!=g_p_stIntelligence || ucIsInSchedule ||
        g_ucIsInMacro!=1 || g_ucNRule!=1 ||
        !(c=g_p_stIntelligence->p_stCurrentComport) || c->ucNbRules!=1 || !c->p_stRules ||
        !(root=c->p_stRules[0].p_stNodeInterpret)) return;
    site=root+32;
#ifdef RAYMAN2_REGRESS
    if (oso_water_rumble(root+30,45,2)) site+=4;
#endif
    if (site!=g_p_stTreeMacro || site->eType!=E_ti_MacroRef || !(macro=site->uParam.p_stMacro) ||
        !macro->p_stInitTree || !(n=macro->p_stInitTree->p_stNodeInterpret)) return;
#ifdef RAYMAN2_REGRESS
    if (oso_water_rumble(n,30,0)) n+=4;
#endif
    if (next!=n+38 || n[38].eType!=E_ti_Procedure || n[38].uId.eProcedureId!=eProc_ChangeOneCustomBit ||
        n[39].eType!=E_ti_Constant || n[39].uParam.lValue!=14 ||
        n[40].eType!=E_ti_Constant || n[40].uParam.lValue!=1 ||
        n[41].eType!=E_ti_Procedure || n[41].uId.eProcedureId!=eProc_ActChangeSpoFlag ||
        n[42].eType!=E_ti_Constant || n[42].uParam.lValue!=1 ||
        n[43].eType!=E_ti_Constant || n[43].uParam.lValue!=1) return;
    d.unhide=HIE_C_Flag_ulHidden & ~s->ray->ulFlags;
    d.step=s->step;
    s->death=d;
    if (oso_life_log)
        fprintf(oso_life_log,"RAZOR_M7 %lu %lu %llu %lu %lu\n",d.step,d.owner,
                (unsigned long long)d.lease,before,s->ray->ulFlags);
}

/* Called only after life commits a successful survivor placement. I45
 * must actually have been replaced by I2/R4 on this same mind. */
void oso_razor_death_return(void *actor)
{
    OsoRazorDeath d=oso_rr.death;
    unsigned long bits,flags;
    oso_rr.death=(OsoRazorDeath){0};
    if (!d.marked || actor!=oso_rr.ray || !oso_rr_death_bound(&d) ||
        (oso_campaign_deaths()&1u) || !d.st->ucHitPoints || !oso_rr_death_held() ||
        d.mind!=oso_mine_movie_mind(actor,46,45,2,115,523) || !oso_reflex(actor,4)) return;
    bits=d.st->ulCustomBits;
    flags=oso_rr.ray->ulFlags;
    d.st->ulCustomBits&=~(GAM_C_CustBitNoMechanic|GAM_C_CustBitNoAnimPlayer);
    oso_rr.ray->ulFlags&=~d.unhide;
    oso_rr.returned=oso_rr.step;
    oso_rr.return_owner=d.owner;
    oso_rr.return_lease=d.lease;
    if (oso_life_log)
        fprintf(oso_life_log,"RAZOR_RETURN %lu %lu %llu %lu %lu %lu %lu\n",oso_rr.step,
                d.owner,(unsigned long long)d.lease,bits,flags,
                (unsigned long)d.st->ulCustomBits,oso_rr.ray->ulFlags);
}

#ifdef OSO_LIFE_H
/* Only a committed death blocks Ray's own M58 for this proof. A pending
 * death notification or a vacant local template is not that evidence. */
static int oso_rr_dead_primary(void)
{
    return (oso_active_roster()&1u) && (oso_dead_mask()&1) &&
           oso_rr.owner[0] && oso_rr.owner[0]==oso_owner_id(0) &&
           oso_rr.ray==oso_mine_movie_find(1,0,0,0) && oso_rr.ray==oso_player_actor(1) &&
           oso_rr.seats->localLease==oso_actor_generation(1) && oso_life_stopped(oso_rr.ray) &&
           !oso_std(oso_rr.ray)->ucHitPoints;
}

static unsigned oso_rr_staged_guests(void)
{
    unsigned bits=0;
    for (unsigned i=1;i<4;i++)
        if (oso_razor_recovery_staged(oso_rr.seats->slot[i].actor)) bits|=1u<<i;
    return bits;
}
#endif

/* The no-checkpoint case has no placement actor to corroborate. Bind the
 * actual I20 FrozenWait to its rule and the committed party instead. It can
 * start in the handback dispatch itself, before Ray is installed. */
void oso_razor_recovery_wait(void *actor,void *next,long duration)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorWait *w=&s->wait;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=s->vehicle || (s->phase!=OSO_RR_SWAP && s->phase!=OSO_RR_WAIT)) return;
    if (w->step || duration!=500 || !oso_rr_bound() || !oso_rr_play() ||
        s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        s->step!=s->swap+(s->phase==OSO_RR_WAIT) ||
        g_stEngineStructure.g_hMainActor!=(s->phase==OSO_RR_SWAP ? s->vehicle : s->ray) ||
        g_stEngineStructure.g_hNextMainActor!=(s->phase==OSO_RR_SWAP ? s->ray : NULL) ||
        !s->committed || s->committed!=s->seats->tick ||
        !oso_rr_vehicle_state(20,1) || !(m=oso_mine_movie_mind(actor,21,12,20,46,190)) ||
        !oso_mine_movie_rule(m,1) || !(c=m->p_stIntelligence->p_stCurrentComport) ||
        c->ucNbRules!=1 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+2 || n[0].eType!=E_ti_MetaAction || n[0].uParam.lValue!=eMetaAction_FrozenWait ||
        n[1].eType!=E_ti_Constant || n[1].uParam.lValue!=500) {
        w->rule=NULL;
        return;
    }
    w->rule=n;
    w->step=s->step;
    w->clock=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    w->roster=oso_active_roster();
    w->primary_generation=s->saved[0].generation;
    for (unsigned i=0;i<4;i++) {
        w->owner[i]=oso_owner_id(i);
        w->lease[i]=s->seats->slot[i].lease;
    }
#ifdef OSO_LIFE_H
    if (oso_rr_dead_primary()) {
        w->stopped_ride=m;
        w->staged=oso_rr_staged_guests();
    }
#endif
    oso_ai_observe(actor,1,"RAZOR_LOSS_WAIT",500);
}

/* The native I20 runs on #24, not on the keyboard owner's socket. The
 * fixed Ray must still be the same allocation. A P1-only presence change
 * also needs a committed surviving guest from the wait, and a return must
 * prove the original reservation on a newer socket. */
static int oso_rr_wait_roster(void)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorWait *w=&s->wait;
    OsoRazorReserve *r=s->saved;
    unsigned active=oso_active_roster();
    if (active==w->roster) return 1;
    if ((active^w->roster)!=1u || !w->owner[0] ||
        s->owner[0]!=oso_owner_id(0) || s->seats->slot[0].lease!=w->lease[0]) return 0;
    if (active&1u) {
        if (s->owner[0]!=w->owner[0] || r->owner!=w->owner[0] || r->lease!=w->lease[0] ||
            r->vacant || !w->primary_generation || r->generation<=w->primary_generation ||
            r->generation!=s->generation[0]) return 0;
    } else if (s->generation[0] || (s->owner[0] && s->owner[0]!=w->owner[0])) return 0;
    for (unsigned i=1;i<4;i++)
        if ((active&(1u<<i)) && oso_razor_recovery_staged(s->seats->slot[i].actor)) return 1;
    return 0;
}

/* Both branches execute after this same wait, on the same installed Ray. */
static int oso_rr_wait_party(AI_tdstNodeInterpret *n)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorWait *w=&s->wait;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    if (!n || n!=w->rule || now<w->clock || now-w->clock<500 || s->step<=w->step ||
        !s->committed || s->committed!=s->seats->tick || !w->roster ||
        !oso_rr_wait_roster() || s->seats->localLease!=w->lease[0] ||
        s->seats->slot[0].actor!=s->ray || n[5].eType!=E_ti_PersoRef || n[5].ucDepth!=4 ||
        n[5].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->ray)) return 0;
    for (unsigned i=0;i<4;i++) {
        OsoSeat *p=s->seats->slot+i;
        if (!(oso_active_roster()&(1u<<i))) continue;
        if (!w->owner[i] || w->owner[i]!=oso_owner_id(i) ||
            !w->lease[i] || p->lease!=w->lease[i] ||
            (i && (s->owner[i]!=w->owner[i] || s->lease[i]!=w->lease[i])) ||
            (p->actor ? p->actor!=oso_player_actor(i+1) || p->lease!=oso_actor_generation(i+1)
                      : !(s->absent&(1u<<i)))) return 0;
    }
    return 1;
}

#ifdef OSO_LIFE_H
/* Existing P69 observer: after evaluation, BEFORE the comport changes.
 * I20r1 n16 hides #24, n19 sets NoAI and n22 changes it to I19.
 * A matching call by itself cannot spend a life. */
static void oso_rr_handback_call(void *actor,void *next)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorWait *w=&s->wait;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=s->vehicle || s->phase!=OSO_RR_WAIT || !w->stopped_ride) return;
    w->called=NULL;
    if (w->call_step) return;
    w->call_step=s->step; /* Consume even a mismatched P69. */
    if (s->behavior!=20 || !oso_rr_bound() || !oso_rr_play() ||
        s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        actor!=oso_mine_movie_find(24,17,22,0) ||
        (m=oso_mine_movie_mind(actor,21,12,20,46,190))!=w->stopped_ride ||
        !oso_mine_movie_rule(m,1) || !(c=m->p_stIntelligence->p_stCurrentComport) ||
        c->ucNbRules!=1 || !c->p_stRules ||
        !(n=c->p_stRules[0].p_stNodeInterpret) || n!=w->rule) return;
#define OSO_RR_NODE(i,t,d,v) (n[i].eType==(t) && n[i].ucDepth==(d) && n[i].uParam.lValue==(v))
    if (next!=n+24 || !OSO_RR_NODE(0,E_ti_MetaAction,1,eMetaAction_FrozenWait) ||
        !OSO_RR_NODE(1,E_ti_Constant,2,500) || !OSO_RR_NODE(2,E_ti_KeyWord,1,eKeyWord_If) ||
        !OSO_RR_NODE(3,E_ti_Condition,2,eCond_Greater) ||
        !OSO_RR_NODE(4,E_ti_Function,3,eFunc_GetHitPoints) ||
        !OSO_RR_NODE(6,E_ti_Real,3,0) || !OSO_RR_NODE(7,E_ti_KeyWord,1,eKeyWord_Then) ||
        !OSO_RR_NODE(8,E_ti_Procedure,2,eProc_PlayerIsDeadWithPlacement) ||
        !OSO_RR_NODE(15,E_ti_KeyWord,1,eKeyWord_Else) ||
        !OSO_RR_NODE(16,E_ti_Procedure,2,eProc_ActChangeSpoFlag) ||
        !OSO_RR_NODE(17,E_ti_Constant,3,1) || !OSO_RR_NODE(18,E_ti_Constant,3,1) ||
        !OSO_RR_NODE(19,E_ti_Procedure,2,eProc_ChangeOneCustomBit) ||
        !OSO_RR_NODE(20,E_ti_Constant,3,17) || !OSO_RR_NODE(21,E_ti_Constant,3,1) ||
        !OSO_RR_NODE(22,E_ti_Procedure,2,eProc_ChangeMyComport) ||
        n[23].eType!=E_ti_ComportRef || n[23].ucDepth!=3) return;
#undef OSO_RR_NODE
    w->called=n[23].uParam.pComport;
}

/* Post-change director callback. The terminal zero-HP arm has no P92 or
 * placement operands. Use the normal ride-loss queue exactly once; the
 * ledger still decides whether a wipe and checkpoint restore are due. */
static void oso_rr_handback_edge(AI_tdstMind *m)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorWait *w=&s->wait;
    HIE_tdstSuperObject *boss;
    AI_tdstMind *body;
    AI_tdstComport *called=w->called;
    unsigned staged;
    w->called=NULL;
    if (!called || m!=w->stopped_ride || m->p_stIntelligence->p_stCurrentComport!=called ||
        w->call_step!=s->step || s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_rr_play() || !oso_rr_dead_primary() || !oso_rr_wait_party(w->rule) ||
        !(s->vehicle->ulFlags&HIE_C_Flag_ulHidden) ||
        !(oso_std(s->vehicle)->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(staged=w->staged&oso_rr_staged_guests()) ||
        !(boss=oso_mine_movie_find(20,16,19,1)) || !oso_std(boss)->ucHitPoints ||
        !(body=oso_mine_movie_mind(boss,25,0,0,71,359)) ||
        oso_mine_movie_mind(boss,25,0,12,71,359) || !oso_mine_movie_link(body,60,s->vehicle)) return;
    s->phase=OSO_RR_END;
    s->loss=s->step;
    oso_ai_observe(s->vehicle,1,"RAZOR_STOPPED_I19",(int)staged);
    oso_life_ride_loss();
}
#endif

/* Objinit.c enters ModePlayerDead even when both positions are NULL.
 * Require two typed nulls from the actual fixed World.d29, not two failed
 * argument conversions, a missing field or an unresolved non-null link. */
static int oso_rr_default_placement(AI_tdstNodeInterpret *n,HIE_tdstSuperObject *world)
{
    AI_tdstMind *m;
    HIE_tdstSuperObject *target;
    const char *field;
    if (!oso_rr_wait_party(n) || world!=oso_mine_movie_find(3,2,2,0) ||
        !(m=oso_mine_movie_mind(world,2,0,0,68,770)) ||
        !(field=oso_poloc_field(m,29,eDsgVarType_Perso,sizeof target)) ||
        field!=m->p_stDsgMem->p_cDsgMemBuffer+80) return 0;
    memcpy(&target,field,sizeof target);
    if (target) return 0;
    for (unsigned i=9;i<=12;i+=3) {
        if (n[i].eType!=E_ti_Operator || n[i].ucDepth!=3 || n[i].uParam.lValue!=eOperator_Dot ||
            n[i+1].eType!=E_ti_PersoRef || n[i+1].ucDepth!=4 ||
            n[i+1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||
            n[i+2].eType!=E_ti_DsgVarRef || n[i+2].ucDepth!=4 || n[i+2].uParam.lValue!=29) return 0;
    }
    return 1;
}

/* Only at native P92 after both Perso arguments have been evaluated.
 * I12 damage, I20's wait and the Ray handback are not loss notifications. */
int oso_razor_recovery_native_loss(void *actor,void *next,void *first,void *second,int both_perso)
{
    OsoRazorRecovery *s=&oso_rr;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *world;
    tdstEngineObject *obj;
    if (!s->phase && actor==s->ray && s->death.st) {
        OsoRazorDeath *d=&s->death;
        if (d->entered && !d->marked && both_perso && oso_rr_death_bound(d) &&
            !(oso_campaign_deaths()&1u) && oso_reflex(actor,1) && oso_rr_death_held() &&
            d->mind==oso_mine_movie_mind(actor,46,44,45,115,523) &&
            oso_rr_ray_death(next,first,second)) d->marked=1;
        else *d=(OsoRazorDeath){0};
        return 0; /* The original P92 still owns checkpoint capture and death. */
    }
    if (s->phase!=OSO_RR_WAIT || (actor!=s->vehicle && actor!=s->ray) || !oso_rr_bound()) return 0;
    oso_rr_stop(OSO_RR_BLOCKED); /* consume even a mismatched attempt */
    if (!oso_rr_play() || s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_rr_vehicle_state(s->behavior,1) ||
        g_stEngineStructure.g_hMainActor!=s->ray || g_stEngineStructure.g_hNextMainActor ||
        s->ray!=oso_mine_movie_find(1,0,0,1)) return 0;
    if (actor==s->ray) {
        if (!first || !oso_rr_ray_death(next,first,second)) return 0;
        goto confirmed;
    }
    if (!both_perso || first!=second || !oso_std(s->ray)->ucHitPoints ||
        !(m=oso_mine_movie_mind(actor,21,12,20,46,190)) || !oso_mine_movie_rule(m,1) ||
        !(c=m->p_stIntelligence->p_stCurrentComport) || c->ucNbRules!=1 || !c->p_stRules ||
        !(n=c->p_stRules[0].p_stNodeInterpret) || next!=n+15 ||
        n[8].eType!=E_ti_Procedure || n[8].uId.eProcedureId!=eProc_PlayerIsDeadWithPlacement ||
        !(world=oso_credit_world()) || !(obj=HIE_fn_hGetSuperObjectObject(world)) ||
        !obj->h_Brain || !(m=obj->h_Brain->p_stMind)) return 0;
    if (!first) {
        int match=oso_rr_default_placement(n,world);
        oso_ai_observe(actor,1,"RAZOR_NULL_P92",match);
        if (!match) return 0;
        goto confirmed;
    }
    for (unsigned i=0;i<2;i++) {
        HIE_tdstSuperObject *parent=i ? s->inactive : s->world,*so;
        for (so=parent ? parent->hFirstElementDyn : NULL;so;so=so->hNextBrotherDyn)
            if (so->hFatherDyn==parent && HIE_fn_hGetSuperObjectObject(so)==first &&
                oso_mine_movie_link(m,29,so)) goto confirmed;
    }
    return 0;
confirmed:
    s->phase=OSO_RR_END;
    s->loss=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

/* The life ledger normally derives present from physical actors. During
 * the one confirmed ride loss only, count a committed, still connected
 * deferred lease towards that death too. Never a spawn or survivor bit. */
unsigned oso_razor_recovery_loss_present(void)
{
    OsoRazorRecovery *s=&oso_rr;
    unsigned bits=0;
    if (!s->loss || s->phase!=OSO_RR_END || !oso_rr_bound() || s->step!=s->loss ||
        s->loss!=g_stEngineStructure.stEngineTimer.ulTrameNumber) return 0;
    for (unsigned i=1;i<4;i++) {
        OsoSeat *p=s->seats->slot+i;
        if ((s->absent&(1u<<i)) && !p->actor && p->lease && p->lease==s->lease[i] &&
            s->owner[i] && s->owner[i]==oso_owner_id(i)) bits|=1u<<i;
    }
    return bits&oso_active_roster();
}

/* The only return candidate is the native I6 -> I5/I7 dismount with
 * d32 cleared. The fixed Ray can still be airborne for many steps. */
static int oso_rr_support(OsoStand *now)
{
    HIE_tdstSuperObject *ray=oso_rr.ray;
    MTH3D_tdstVector check;
    if (!oso_rr_play() || !oso_rr_vehicle_state(0,0) || g_stEngineStructure.g_hMainActor!=ray ||
        g_stEngineStructure.g_hNextMainActor || ray!=oso_mine_movie_find(1,0,0,1) ||
        (oso_std(ray)->ulCustomBits&0x12000ul) || !oso_std(ray)->ucHitPointsMax ||
        (oso_campaign_deaths()&1u) || oso_hero_terminal(ray) ||
        !oso_mine_movie_mind(ray,46,0,2,115,523) || !oso_reflex(ray,4) ||
        oso_rider_linked(oso_life_dyn(ray)) || !SECT_hFatherSector ||
        !oso_life_floor(ray,now) || !now->tick || !now->sector) return 0;
    check=now->pos;
    return SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&check)==now->sector;
}

static int oso_rr_stable(void)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoStand now;
    if (!oso_rr_support(&now)) {
        s->stable=0;
        return 0;
    }
    if (!s->stable || now.tick!=s->floor.tick+1 || now.sector!=s->floor.sector ||
        now.hp!=s->floor.hp || oso_cp_distance(s->floor.pos,now.pos)>.0025) {
        s->floor=now;
        s->stable=0;
    }
    s->floor.tick=now.tick;
    if (s->stable<12) ++s->stable;
    return s->stable==12;
}

static int oso_rr_frame(OsoSeats *n,const OsoSeatFrame *f)
{
    if (!f || f->session!=n->session || f->revision!=n->revision ||
        !f->tick || f->tick!=n->tick+1 || f->lease[0]!=n->localLease ||
        f->occupied!=(oso_active_roster()|1u) || (f->occupied&~15u) ||
        ((f->ready|f->dead)&~f->occupied)) return 0;
    for (unsigned i=0;i<4;i++) {
        if (!!f->lease[i]!=!!(f->occupied&(1u<<i)) || f->keys[i]>OSO_BUTTONS ||
            (i && f->lease[i] && n->slot[i].lease && f->lease[i]!=n->slot[i].lease)) return 0;
        for (unsigned j=0;j<i;j++)
            if (f->lease[i] && f->lease[i]==f->lease[j]) return 0;
    }
    return 1;
}

/* After presence, before apply frees the outgoing actor. At this point
 * player_actor is already NULL for a disconnected slot. Only its actual
 * reserved lease can carry health; never keep an actor or a pad in escrow. */
static void oso_rr_reserve(OsoSeats *n,unsigned i,const OsoSeatFrame *f,unsigned long gen)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorReserve *r=s->saved+i;
    OsoSeat *p=n->slot+i;
    unsigned long id=oso_owner_id(i);
    uint64_t lease=f->lease[i] ? f->lease[i] : n->reserved[i];
    HIE_tdstSuperObject *so=p->actor;
    MS_tdxHandleToStandardGame st;
    if (!id || r->owner!=id || r->lease!=lease) *r=(OsoRazorReserve){0};
    if (s->owner[i]!=id) s->generation[i]=0;
    if (id && lease && s->phase && !f->lease[i] && lease==p->lease &&
        s->owner[i]==id && s->lease[i]==lease) {
        r->lease=lease;
        r->owner=id;
        r->vacant=1;
        r->generation=s->generation[i];
        if (so && so!=s->ray && (st=oso_std(so)) && st->h_SuperObject==so &&
            (st->ucMiscFlags&GAM_C_Always) && !(st->ucMiscFlags&GAM_C_DesactivateAtAll) &&
            !st->otObjectFamilyType && !st->otObjectModelType &&
            st->ucHitPoints && st->ucHitPoints<=st->ucHitPointsMax &&
            !oso_hero_terminal(so) && !(oso_campaign_deaths()&(1u<<i))) {
            r->hp=st->ucHitPoints;
            r->max=st->ucHitPointsMax;
        } else if (so) r->invalid=1;
        else if (p->restore_hp) {
            r->hp=p->restore_hp;
            r->max=p->restore_max;
        }
    }
    if (gen && f->lease[i] && gen>=id && gen>=s->generation[i]) s->generation[i]=gen;
    s->owner[i]=id;
    s->lease[i]=f->lease[i];
}

int oso_razor_recovery_prepare(OsoSeats *n,OsoSeatFrame *f,const unsigned long sockets[4])
{
    OsoRazorRecovery *s=&oso_rr;
    unsigned pending=0;
    if (!n || !oso_director_host() || strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) return 0;
    if (!s->seats && n->hero && n->local==1 && n->session && n->revision &&
        n->hero==n->ops.context && n->hero==oso_mine_movie_find(1,0,0,0)) {
        s->seats=n;
        s->world=gp_stDynamicWorld;
        s->inactive=gp_stInactiveDynamicWorld;
        s->session=n->session;
        s->revision=n->revision;
        s->ray=n->hero;
        s->step=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        oso_razor_party_template(n,s->ray);
    }
    s->prepared=0;
    if (s->seats!=n || !oso_rr_bound() || !oso_rr_frame(n,f) ||
        s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber) return !!s->phase;
    s->prepared=f->tick;
    s->owner[0]=oso_owner_id(0);
    s->generation[0]=sockets ? sockets[0] : 0;
    s->defer=s->absent=0;
    for (unsigned i=1;i<4;i++) {
        unsigned long gen=sockets ? sockets[i] : 0;
        OsoRazorReserve *r=s->saved+i;
        oso_rr_reserve(n,i,f,gen);
        if (!f->lease[i] || n->slot[i].actor || (!s->phase && !r->lease)) continue;
        pending|=1u<<i;
        if (!s->owner[i] || !gen || gen!=s->generation[i] || r->invalid ||
            (r->vacant && (!r->generation || gen<=r->generation ||
                           n->reserved[i]!=r->lease)) ||
            ((oso_campaign_deaths()|f->dead)&(1u<<i))) s->defer|=1u<<i;
    }
    if (!s->phase && !pending) return 0;
    if ((s->phase && s->phase!=OSO_RR_GROUND) || !oso_rr_stable()) s->defer|=pending;
    if (s->phase && !oso_razor_party_prepare(n,f))
        for (unsigned i=1;i<4;i++)
            if (oso_razor_recovery_staged(n->slot[i].actor)) f->ready&=~(1u<<i);
    f->ready&=~pending;
    return 1;
}

/* Unlike a dropped guest, the fixed local slot keeps its body. Remember
 * only a proven owner/lease and socket high water across an empty P1.
 * No HP, input, or right to displace an existing pilot is reserved. */
static void oso_rr_primary(OsoSeats *n)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoRazorReserve *r=s->saved;
    unsigned long id=s->owner[0],gen=s->generation[0];
    if (!id || id!=oso_owner_id(0) || n->slot[0].actor!=s->ray ||
        n->slot[0].lease!=n->localLease) {
        *r=(OsoRazorReserve){0};
        return;
    }
    if (r->owner!=id || r->lease!=n->localLease) *r=(OsoRazorReserve){0};
    if (!(oso_active_roster()&1u)) {
        if (r->owner) r->vacant=1;
        return;
    }
    if (gen<id || gen<r->generation || (r->vacant && gen==r->generation) ||
        s->ray!=oso_player_actor(1) ||
        n->localLease!=oso_actor_generation(1)) return;
    r->owner=id;
    r->lease=n->localLease;
    r->generation=gen;
    r->vacant=0;
}

/* Validate the whole living batch before refreshing even one lease. No
 * placement call: only the normal allocator can rebuild actors from Ray. */
static int oso_rr_release(OsoSeats *n,const OsoSeatFrame *f)
{
    unsigned char hp[4]={0},max[4]={0};
    unsigned excluded=oso_campaign_deaths()|f->dead;
    OsoStand now;
    if (oso_rr.stable!=12 || !oso_rr_support(&now) || now.tick!=oso_rr.floor.tick ||
        now.sector!=oso_rr.floor.sector || now.hp!=oso_rr.floor.hp ||
        oso_cp_distance(now.pos,oso_rr.floor.pos)>.0025) return 0;
    for (unsigned i=1;i<4;i++) {
        HIE_tdstSuperObject *so=n->slot[i].actor;
        MS_tdxHandleToStandardGame st;
        if (!f->lease[i] || (excluded&(1u<<i)) || !so) continue;
        if (!oso_razor_recovery_staged(so) || !(st=oso_std(so)) ||
            !st->ucHitPoints || st->ucHitPoints>st->ucHitPointsMax) return 0;
        hp[i]=st->ucHitPoints;
        max[i]=st->ucHitPointsMax;
    }
    for (unsigned i=1;i<4;i++) if (hp[i]) oso_seat_refresh(n,i,hp[i],max[i]);
    return 1;
}

int oso_razor_recovery_apply(OsoSeats *n,const OsoSeatFrame *f)
{
    OsoRazorRecovery *s=&oso_rr;
    OsoSeatFrame physical;
    unsigned deferred=0;
    int release,result;
    if (!s->seats) return oso_seats_apply(n,f);
    if (s->seats!=n || !oso_rr_bound() || !oso_rr_frame(n,f) ||
        s->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber || s->prepared!=f->tick)
        return 0;
    s->prepared=0;
    for (unsigned i=1;i<4;i++)
        if (s->lease[i]!=f->lease[i] || s->owner[i]!=oso_owner_id(i)) return 0;
    release=s->phase==OSO_RR_GROUND && oso_rr_release(n,f);
    physical=*f;
    for (unsigned i=1;i<4;i++) {
        unsigned bit=1u<<i;
        OsoRazorReserve *r=s->saved+i;
        if (!f->lease[i] || n->slot[i].actor) continue;
        if ((s->phase && !release) || (s->defer&bit)) {
            deferred|=bit;
            physical.occupied&=~bit;
            physical.ready&=~bit;
            physical.dead&=~bit;
            physical.lease[i]=0;
            if (!r->lease) {
                r->owner=s->owner[i];
                r->lease=f->lease[i];
            }
            if (n->slot[i].restore_hp) {
                r->hp=n->slot[i].restore_hp;
                r->max=n->slot[i].restore_max;
            }
        } else if (r->hp) {
            n->slot[i].lease=r->lease;
            n->slot[i].restore_hp=r->hp;
            n->slot[i].restore_max=r->max;
        }
    }
    result=oso_seats_apply(n,&physical);
    if (s->death.st && (result!=1 || s->phase || !s->death.entered ||
        s->death.owner!=oso_owner_id(0) || s->death.lease!=oso_actor_generation(1) ||
        s->ray!=oso_player_actor(1) || s->death.st!=oso_std(s->ray) || !oso_rr_death_held() ||
        !!(oso_campaign_deaths()&1u)!=s->death.marked)) s->death=(OsoRazorDeath){0};
    if (result==1) {
        oso_rr_primary(n);
        s->absent=deferred;
        s->committed=f->tick;
    }
    if (result==1 || result==-2) {
        for (unsigned i=1;i<4;i++) {
            /* A rolled-back batch already consumed the frame. Keep its
             * lease even if the next presence poll is unavailable. */
            if ((deferred&(1u<<i)) || (result==-2 && s->phase && !n->slot[i].actor))
                n->slot[i].lease=f->lease[i];
            if (n->slot[i].actor) s->saved[i]=(OsoRazorReserve){0};
        }
        if (release && result==1) oso_rr_stop(OSO_RR_IDLE);
    }
    return result;
}
#endif
