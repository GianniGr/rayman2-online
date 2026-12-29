/* PC Mine_10, host only. Always.c uses the declarations; define
 * OSO_MINE_IMPLEMENTATION in the director after oso_comport_id. The
 * native ship remains main. Only the seat allocator sees fixed Ray. */
#ifndef OSO_MINE_RIDE_H
#define OSO_MINE_RIDE_H
#include "oso_actor_io.h"

void oso_mine_reset(void);
void oso_mine_swap(void *caller);
void *oso_mine_template(OsoSeats *native,void *main);
int oso_mine_prepare(OsoSeats *native,OsoSeatFrame *frame);
void oso_mine_applied(const OsoInputAge *primary,const OsoInputAge applied[4],
                      const unsigned long generation[4]);
int oso_mine_route(void *actor,int route);
int oso_mine_primary(void *actor);
int oso_mine_pad(const OsoInputAge *,unsigned long,unsigned *,unsigned *,unsigned *);
int oso_mine_active(void);
int oso_mine_staged(void *actor);
void *oso_mine_vehicle(void);
unsigned oso_mine_snapshot_pilot(void);
unsigned oso_mine_pilot(void);
#ifdef RAYMAN2_REGRESS
int oso_mine_native_beam(void *,void *,unsigned,const OsoInputAge *,unsigned long);
#endif
#endif

#if defined(OSO_MINE_IMPLEMENTATION) && !defined(OSO_MINE_DEFINED)
#define OSO_MINE_DEFINED

enum { OSO_MINE_IDLE, OSO_MINE_QUEUED, OSO_MINE_PENDING, OSO_MINE_RIDING,
       OSO_MINE_RETURN, OSO_MINE_LANDING, OSO_MINE_BLOCKED };
typedef struct {
    OsoSeats *native;
    HIE_tdstSuperObject *world,*hero,*ship;
    uint64_t session,revision,ticket,lease[4];
    unsigned long owner[4],connection[4],seq[4],frame,swap,loss_connection;
    unsigned phase,pilot,authorized,vacant,keys[4],armed,behavior,loss_departures,boarding,resuming;
    unsigned char hp[4],maximum[4];
    unsigned primary_guard,primary_reset,primary_previous;
    uint64_t primary_release;
} OsoMineRide;
static OsoMineRide oso_mine;

void oso_mine_reset(void)
{
    oso_mine=(OsoMineRide){0};
}

static int oso_mine_map(void)
{
    return oso_director_map_equal(g_stEngineStructure.szLevelName,"Mine_10");
}

static int oso_mine_hero(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    return st && st->h_SuperObject==so && !st->otObjectPersonalType &&
        !st->otObjectFamilyType && !st->otObjectModelType &&
        !(st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll));
}

static int oso_mine_bound(void)
{
    OsoMineRide *s=&oso_mine;
    OsoSeats *n=s->native;
    return n && s->world && gp_stDynamicWorld==s->world && oso_mine_map() &&
        oso_director_host() && oso_visit_started && n->local==1 &&
        n->hero==s->hero && n->ops.context==s->hero && n->session==s->session &&
        n->revision==s->revision && oso_mine_hero(s->hero);
}

int oso_mine_active(void)
{
    return oso_mine.phase!=OSO_MINE_IDLE && oso_mine_bound();
}

int oso_mine_parked_primary(void *actor)
{
    return actor && actor==oso_mine.hero && !oso_player_actor(1) &&
        oso_mine.phase==OSO_MINE_RIDING && oso_mine_active() &&
        oso_mine.ship==g_stEngineStructure.g_hMainActor &&
        !g_stEngineStructure.g_hNextMainActor;
}

int oso_mine_staged(void *actor)
{
    return actor && oso_extra_seat(oso_mine.native,actor) && oso_mine_active();
}

static unsigned long oso_mine_behavior_check(HIE_tdstSuperObject *so,int ship,int writing)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *f;
    unsigned long id;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=(ship ? 8u : 46u) ||
        !oso_comport_id(table,ai->p_stCurrentComport,&id) || !id ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || !(f=vars->p_stDsgVarInfo)) return 0;
    if (!ship) {
        /* I1r2 writes 9 before FrozenWait(1); Fix I11 may already have
         * replaced it with 100 when the ship freezes Ray's AI. */
        return vars->ucNbDsgVar==115 && vars->ulSize==523 &&
            f[9].ulOffsetInDsgMem==519 && f[9].eDsgVarTypeId==eDsgVarType_0To255 &&
            (mem->p_cDsgMemBuffer[519]==9 || mem->p_cDsgMemBuffer[519]==100) &&
            (oso_std(so)->ulCustomBits&GAM_C_CustBitNoAI) && oso_reflex(so,2) ? id : 0;
    }
    if (mind->p_stReflex || vars->ucNbDsgVar!=20 || vars->ulSize!=87 ||
        f[3].ulOffsetInDsgMem!=12 || f[3].eDsgVarTypeId!=eDsgVarType_Perso ||
        f[10].ulOffsetInDsgMem!=86 || f[10].eDsgVarTypeId!=eDsgVarType_0To255 ||
        f[11].ulOffsetInDsgMem!=85 || f[11].eDsgVarTypeId!=eDsgVarType_0To255 ||
        f[17].ulOffsetInDsgMem!=72 || f[17].eDsgVarTypeId!=eDsgVarType_Integer ||
        (unsigned char)mem->p_cDsgMemBuffer[85]>4) return 0;
    /* M4 precedes both HP writes and the d10 reset. Only check the
     * 60 - damage invariant after I1 has actually finished. */
    if (id!=1) {
        unsigned damage=(unsigned char)mem->p_cDsgMemBuffer[86];
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (damage>60 || damage%6 || st->ucHitPointsMax!=60 ||
            (writing && (id!=2 || damage<6)) ||
            st->ucHitPoints!=60-damage+(writing ? 6 : 0)) return 0;
    }
    return id;
}

static unsigned long oso_mine_behavior(HIE_tdstSuperObject *so,int ship)
{
    return oso_mine_behavior_check(so,ship,0);
}

/* Find the fixed wrapper in this world before following its brain.
 * The personal ID alone also matches unrelated vehicles on other maps. */
static unsigned long oso_mine_link_check(int writing)
{
    OsoMineRide *s=&oso_mine;
    HIE_tdstSuperObject *so;
    const char *name;
    int found=0;
    if (!s->ship || !oso_mine_bound()) return 0;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (!st || st->otObjectPersonalType!=18) continue;
        if (found || so!=s->ship || so->hFatherDyn!=s->world || st->h_SuperObject!=so ||
            st->otObjectFamilyType!=14 || st->otObjectModelType!=18 ||
            (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(18)) ||
            strcmp(name,"MIC_NefVolee")) return 0;
        found=1;
    }
    return found ? oso_mine_behavior_check(s->ship,1,writing) : 0;
}

static unsigned long oso_mine_link(void)
{
    return oso_mine_link_check(0);
}

static int oso_mine_alive(unsigned i,unsigned live)
{
    OsoMineRide *s=&oso_mine;
    HIE_tdstSuperObject *actor;
    MS_tdxHandleToStandardGame st;
    return i<4 && (live&(1u<<i)) && s->owner[i] && s->owner[i]==oso_owner_id(i) &&
        s->lease[i] && s->lease[i]==oso_actor_generation(i+1) &&
        (actor=oso_player_actor(i+1)) && actor==s->native->slot[i].actor &&
        (st=oso_std(actor)) && st->h_SuperObject==actor && st->ucHitPoints &&
        st->ucHitPoints<=st->ucHitPointsMax && !st->otObjectFamilyType &&
        !st->otObjectModelType && !(st->ucMiscFlags&GAM_C_DesactivateAtAll) &&
        (i ? !!(st->ucMiscFlags&GAM_C_Always) : actor==s->hero);
}

static void oso_mine_block(void)
{
    oso_mine.phase=OSO_MINE_BLOCKED;
    oso_mine.authorized=oso_mine.armed=oso_mine.pilot=0;
}

/* #38's scene may outlast a connection. Pin live participants before
 * the first caption, while their actors and relay bindings still exist. */
static void oso_mine_boarding(const unsigned long generation[4])
{
    OsoMineRide *s=&oso_mine;
    if (!generation || s->phase || !oso_mine_bound() || !oso_scene_active()) return;
    unsigned live=oso_campaign_live(0);
    s->boarding=s->vacant=0;
    for (unsigned i=0;i<4;i++) {
        s->hp[i]=s->maximum[i]=0;
        s->connection[i]=0;
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
        if (generation[i]>=s->owner[i] && oso_mine_alive(i,live)) {
            s->boarding|=1u<<i;
            s->connection[i]=generation[i];
        } else {
            s->owner[i]=0;
            s->lease[i]=0;
        }
    }
}

/* Intell.c keeps the calling macro node live throughout SetMainActor.
 * The two retail sites are I1r2 n21 (M4) and I6r1 n2 (M5). */
static int oso_mine_swap_site(int returning)
{
    extern AI_tdstNodeInterpret *g_p_stTreeMacro;
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(oso_mine.ship);
    AI_tdstIntelligence *ai=obj->h_Brain->p_stMind->p_stIntelligence;
    AI_tdstComport *c=ai->p_stCurrentComport;
    AI_tdstNodeInterpret *n;
    unsigned rule=returning ? 1 : 2;
    return g_p_stIntelligence==ai && !ucIsInSchedule && g_ucIsInMacro==1 &&
        g_ucNRule==rule && c->ucNbRules==2 && c->p_stRules &&
        (n=c->p_stRules[rule-1].p_stNodeInterpret) &&
        g_p_stTreeMacro==n+(returning ? 2 : 21) &&
        g_p_stTreeMacro->eType==E_ti_MacroRef && g_p_stTreeMacro->ucDepth==1;
}

void oso_mine_swap(void *caller)
{
    OsoMineRide *s=&oso_mine;
    void *main=g_stEngineStructure.g_hMainActor,*next=g_stEngineStructure.g_hNextMainActor;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!caller || !oso_mine_bound()) return;
    if (!s->phase) {
        unsigned live;
        MS_tdxHandleToStandardGame st;
        if (main!=s->hero || next!=caller || caller==main || oso_life_wiped()) return;
        s->ship=caller;
        if (oso_mine_link()!=1 || !oso_mine_swap_site(0) ||
            oso_mine_behavior(s->hero,0)!=11 || !(st=oso_std(s->ship)) ||
            !(st->ucMiscFlags&GAM_C_Active) || (st->ulCustomBits&GAM_C_CustBitNoAI)) {
            s->ship=NULL;
            return;
        }
        live=oso_campaign_live(0);
        for (unsigned i=0;i<4;i++) {
            unsigned bit=1u<<i;
            OsoSeats *n=s->native;
            /* An unoccupied P1 retains its local template. A guest must
             * have actually lost its clone under the original reservation. */
            if ((s->boarding&bit) && oso_scene_active() &&
                !((oso_active_roster()|oso_campaign_deaths())&bit) &&
                s->owner[i]==oso_owner_id(i) &&
                (i ? !n->slot[i].actor && n->reserved[i]==s->lease[i] && s->hp[i] :
                     n->slot[0].actor==s->hero && n->localLease==s->lease[0])) {
                s->vacant|=bit;
                continue;
            }
            if (s->owner[i]!=oso_owner_id(i) || s->lease[i]!=oso_actor_generation(i+1)) {
                s->connection[i]=s->hp[i]=0;
                s->vacant&=~bit;
            }
            s->owner[i]=oso_owner_id(i);
            s->lease[i]=oso_actor_generation(i+1);
            if (!oso_mine_alive(i,live)) {
                s->owner[i]=0;
                s->lease[i]=0;
                continue;
            }
        }
        s->boarding=0;
        s->phase=OSO_MINE_QUEUED;
        s->swap=now;
        return;
    }
    if (s->phase==OSO_MINE_RIDING && caller==s->ship && main==caller && next==s->hero &&
        s->behavior==6 && oso_mine_link()==6 && !oso_std(s->ship)->ucHitPoints &&
        oso_mine_swap_site(1)) {
        s->swap=now;
        s->phase=OSO_MINE_RETURN;
        s->authorized=s->armed=0;
        return;
    }
    oso_mine_block();
}

static void oso_mine_edge(void *actor,const OsoRule *r)
{
    OsoMineRide *s=&oso_mine;
    if (!r || r->reflex || !actor || actor!=s->ship || !oso_mine_active()) return;
    s->authorized=s->armed=0;
    if (r->actor!=19 || r->family!=14 || r->model!=18 ||
        !oso_director_map_equal(r->level,"Mine_10") || !r->to || oso_mine_link()!=r->to)
        goto invalid;
    if (s->phase==OSO_MINE_QUEUED && r->from==1 && r->to==2 &&
        g_stEngineStructure.g_hMainActor==s->hero && g_stEngineStructure.g_hNextMainActor==actor &&
        s->swap==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        oso_std(s->ship)->ucHitPoints==60) {
        s->phase=OSO_MINE_PENDING;
    } else if (s->phase==OSO_MINE_RIDING && s->behavior==r->from &&
               g_stEngineStructure.g_hMainActor==actor && !g_stEngineStructure.g_hNextMainActor) {
        if (!((r->from==2 && (r->to==3 || r->to==7)) ||
              (r->from==3 && r->to==4) || ((r->from==4 || r->from==7) && r->to==2) ||
              (((r->from==2 && r->to==5) || (r->from==5 && r->to==6)) &&
               !oso_std(s->ship)->ucHitPoints))) goto invalid;
    } else if (!((s->phase==OSO_MINE_RETURN || s->phase==OSO_MINE_LANDING) &&
                 s->behavior==6 && r->from==6 && r->to==8)) goto invalid;
    s->behavior=(unsigned)r->to;
    return;
invalid:
    oso_mine_block();
}

void *oso_mine_template(OsoSeats *native,void *main)
{
    OsoMineRide *s=&oso_mine;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!oso_mine_map()) {
        oso_mine_reset();
        return main;
    }
    if (!native || !gp_stDynamicWorld || !oso_director_host()) {
        oso_mine_reset();
        return oso_mine_hero(main) ? main : NULL;
    }
    s->authorized=0;
    s->ticket=0;
    if (native!=s->native || !oso_mine_bound()) oso_mine_reset();
    if (!main || main!=g_stEngineStructure.g_hMainActor) return NULL;
    if (!s->native) {
        if (!oso_mine_hero(main)) return NULL;
        s->native=native;
        s->world=gp_stDynamicWorld;
        s->hero=main;
    }
    if (main==s->hero) {
        if (s->phase==OSO_MINE_RETURN && now-s->swap==1 &&
            !g_stEngineStructure.g_hNextMainActor && oso_mine_link()==s->behavior)
            s->phase=OSO_MINE_LANDING;
        else if (s->phase==OSO_MINE_PENDING || s->phase==OSO_MINE_QUEUED)
            oso_mine_reset(); /* queued installation never happened */
        else if (s->phase==OSO_MINE_RETURN || s->phase==OSO_MINE_RIDING ||
                 (s->phase==OSO_MINE_LANDING && g_stEngineStructure.g_hNextMainActor))
            oso_mine_block();
        return main;
    }
    if (main!=s->ship || g_stEngineStructure.g_hNextMainActor ||
        (s->phase!=OSO_MINE_RIDING && !(s->phase==OSO_MINE_PENDING &&
         now-s->swap==1 && oso_mine_link()==2 && oso_mine_behavior(s->hero,0)==11)))
        oso_mine_block();
    else s->phase=OSO_MINE_RIDING;
    return s->hero;
}

void *oso_mine_vehicle(void)
{
    OsoMineRide *s=&oso_mine;
    return s->phase==OSO_MINE_RIDING && s->ship==g_stEngineStructure.g_hMainActor &&
        !g_stEngineStructure.g_hNextMainActor && s->behavior && oso_mine_link()==s->behavior &&
        oso_mine_behavior(s->hero,0)==11 ? s->ship : NULL;
}

/* Occupancy continues through automatic docking, turn and crash. M5
 * queues Ray before subtracting HP; never turn that last image into input. */
unsigned oso_mine_snapshot_pilot(void)
{
    OsoMineRide *s=&oso_mine;
    if (!s->pilot || !oso_mine_active() || oso_life_wiped() ||
        !oso_mine_alive(s->pilot-1,oso_campaign_live(0))) return 0;
    if (s->phase==OSO_MINE_RETURN)
        return s->ship==g_stEngineStructure.g_hMainActor &&
            g_stEngineStructure.g_hNextMainActor==s->hero &&
            s->swap==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            oso_mine_link()==s->behavior ? s->pilot : 0;
    return oso_mine_vehicle() ? s->pilot : 0;
}

unsigned oso_mine_pilot(void)
{
    OsoMineRide *s=&oso_mine;
    MS_tdxHandleToStandardGame st;
    if (s->phase!=OSO_MINE_RIDING || s->behavior!=2 || !oso_mine_snapshot_pilot() ||
        oso_scene_active() || oso_control_sequence() || oso_party_paused() ||
        oso_reconnecting()) return 0;
    st=oso_std(s->ship);
    /* Docks and MIC_Testnef can claim the ship earlier in this traversal,
     * before I2r1 consumes bits 28 and 29. */
    return (st->ucMiscFlags&GAM_C_Active) && st->ucHitPoints &&
        !(st->ulCustomBits&(GAM_C_CustBitNoAI|(1ul<<27)|(1ul<<28))) ? s->pilot : 0;
}

#ifdef RAYMAN2_REGRESS
int oso_mine_native_beam(void *generator,void *actor,unsigned seat,
                         const OsoInputAge *a,unsigned long generation)
{
    OsoMineRide *s=&oso_mine;
    unsigned i=seat-1;
    MS_tdxHandleToStandardGame st;
    tdhHandleToObjectTypeElement type;
    long n;
    if (seat<2 || seat>4 || !generator || generator!=s->ship ||
        s->authorized!=seat || s->pilot!=seat || oso_mine_pilot()!=seat ||
        !s->ticket || s->ticket!=s->native->tick ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !generation || generation!=s->connection[i] || !a || a->generation!=generation ||
        !a->valid || !a->seen || !a->sampled || a->age>=15 || !a->seq ||
        a->seq!=s->seq[i] || !(a->raw&32u) || a->raw!=s->keys[i] ||
        a->raw!=s->native->slot[i].current || !actor || !(st=oso_std(actor)) ||
        st->h_SuperObject!=actor || !(st->ulCustomBits&GAM_C_CustBitProjectile)) return 0;
    type=LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hFamilyType);
    for (n=st->otObjectFamilyType;type && n>0;--n) type=LST2_M_DynamicGetNextElement(type);
    if (n || !type || !type->szName || strcmp(type->szName,"faisceau")) return 0;
    type=LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hModelType);
    for (n=st->otObjectModelType;type && n>0;--n) type=LST2_M_DynamicGetNextElement(type);
    return !n && type && type->szName && !strcmp(type->szName,"SUN_basic");
}
#endif

static int oso_mine_electing(void)
{
    unsigned b=oso_mine.behavior;
    return oso_mine.phase==OSO_MINE_RIDING && (b==2 || b==3 || b==4 || b==7);
}

int oso_mine_prepare(OsoSeats *native,OsoSeatFrame *frame)
{
    OsoMineRide *s=&oso_mine;
    if (!native || native!=s->native) return 0;
    if (!s->phase) {
        s->session=native->session;
        s->revision=native->revision;
        if (!oso_scene_active()) s->boarding=0;
        if (!s->boarding) return 0;
    }
    s->ticket=s->authorized=s->resuming=0;
    if (!oso_mine_bound() || !frame || frame->session!=s->session ||
        frame->revision!=s->revision || frame->tick!=native->tick+1) return !!s->phase;
    s->vacant|=~oso_active_roster()&15u;
    /* Presence frees disconnected clones. Save their last actual health
     * before removal, not a boarding value or the ship's current HP. */
    for (unsigned i=1;i<4;i++) {
        OsoSeat *p=native->slot+i;
        if (!s->lease[i] || native->reserved[i]!=s->lease[i] || p->lease!=s->lease[i] ||
            s->owner[i]!=oso_owner_id(i)) continue;
        if (p->actor && !frame->lease[i]) {
            MS_tdxHandleToStandardGame st=oso_std(p->actor);
            s->hp[i]=0;
            if (st && st->h_SuperObject==p->actor && (st->ucMiscFlags&GAM_C_Always) &&
                st->ucHitPoints<=st->ucHitPointsMax) {
                /* Remember a reserved drop through socket rotation. A
                 * generation change alone is not a reservation. */
                if (s->behavior==5 || s->behavior==6 || s->behavior==8)
                    s->loss_departures|=1u<<i;
                s->hp[i]=st->ucHitPoints;
                s->maximum[i]=st->ucHitPointsMax;
            }
        } else if (!p->actor && s->hp[i] && frame->lease[i]==p->lease &&
                   !((frame->dead|oso_campaign_deaths())&(1u<<i))) {
            p->restore_hp=s->hp[i];
            p->restore_max=s->maximum[i];
            s->resuming|=frame->ready&s->vacant&(1u<<i);
        }
    }
    if (!s->phase) return 0; /* dialogue still owns staging and input */
    /* Track validated connections through the final I8 wait too. Ray is
     * already main then; only RIDING may elect or route a driver. */
    if (s->phase==OSO_MINE_RIDING || s->phase==OSO_MINE_LANDING) {
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->ticket=frame->tick;
        /* Freeze the loss identity at the lethal edge. A missing input
         * sample never changes the election, even for an entire flight. */
        if (oso_mine_electing()) {
            unsigned eligible=0,live=oso_campaign_live(0)&frame->ready&~frame->dead;
            for (unsigned i=0;i<4;i++) if (frame->lease[i]==s->lease[i] &&
                oso_mine_alive(i,live)) eligible|=1u<<i;
            if (!(eligible&oso_seat_bit(s->pilot))) {
                s->pilot=s->armed=0;
                for (unsigned i=0;i<4;i++) if (eligible&(1u<<i)) { s->pilot=i+1; break; }
            }
            /* An empty election also ends the initial native keyboard tenure. */
            if (s->pilot!=1 || (s->vacant&1u)) s->primary_guard=1;
        }
    }
    frame->ready&=1u|oso_seat_bit(oso_mine_pilot());
    return 1;
}

void oso_mine_applied(const OsoInputAge *primary,const OsoInputAge applied[4],
                      const unsigned long generation[4])
{
    OsoMineRide *s=&oso_mine;
    unsigned pilot=oso_mine_pilot(),i=pilot-1;
    const OsoInputAge *a;
    unsigned long gen;
    s->authorized=0;
    if (!generation || !s->ticket || s->ticket!=s->native->tick ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber) goto neutral;
    /* Track passenger generations too: a vacancy must invalidate even a
     * previously rotated socket that never held the controls. */
    for (unsigned j=0;j<4;j++) {
        gen=generation[j];
        if (!s->owner[j] || gen<s->owner[j] || gen<=s->connection[j] ||
            ((s->vacant&(1u<<j)) && gen==s->owner[j])) continue;
        /* A reserved reconnect may complete between two presence polls.
         * Record only the relay binding applied to the original pilot lease. */
        if (s->pilot==j+1 && s->connection[j] &&
            (s->behavior==5 || s->behavior==6 || s->behavior==8) &&
            s->owner[j]==oso_owner_id(j) && s->lease[j]==oso_actor_generation(j+1))
            s->loss_connection=gen;
        /* A reserved passenger can be rebuilt in the same batch that
         * removed the last pilot. Finish the empty election on that new
         * binding before I2r2 M10 can hit. Keep the pre-apply pilot local:
         * this batch supplied no steering sample for the new occupant. */
        if (!s->pilot && (s->resuming&(1u<<j)) && oso_mine_electing() &&
            oso_mine_vehicle() && oso_mine_alive(j,oso_campaign_live(0)))
            s->pilot=j+1;
        s->connection[j]=gen;
        s->vacant&=~(1u<<j);
        s->seq[j]=0;
        if (j==i) s->armed=0;
    }
    /* The original binding can use the native keyboard immediately. Once
     * another pilot or socket has had it, even a return during a lock
     * needs its own release. Never infer a release from absent input. */
    if (s->connection[0] && s->connection[0]!=s->owner[0]) s->primary_guard=1;
    if (s->primary_guard && pilot!=1 && primary && primary->seen && primary->valid &&
        primary->generation && primary->generation==s->connection[0] &&
        primary->seq>s->seq[0]) {
        /* A passenger/locked neutral cannot be replayed as a new release. */
        s->seq[0]=primary->seq;
        s->keys[0]=primary->raw;
    }
    if (!pilot || !(gen=generation[i]) || gen!=s->connection[i] ||
        (s->vacant&(1u<<i))) goto neutral;
    a=i ? (applied ? applied+i : NULL) : primary;
    /* Only the original P1 keyboard may have a legacy two-field record. */
    if (!a || !a->seen || !a->valid || a->age>=15 || !a->seq || a->raw>OSO_BUTTONS ||
        ((i || s->primary_guard || a->generation || gen!=s->owner[i]) && (!a->sampled || a->generation!=gen)) ||
        a->seq<s->seq[i] || (a->seq==s->seq[i] && a->raw!=s->keys[i]) ||
        (i && a->raw!=s->native->slot[i].current)) goto neutral;
    if (!i && s->primary_guard) {
        if (s->primary_release==s->ticket) return;
        if (!s->armed) {
            if (a->seq==s->seq[0]) return;
            s->seq[0]=a->seq;
            s->keys[0]=a->raw;
            if (a->raw&(15u|32u)) return;
            if (a->age) {
#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H) && !defined(OSO_DIRECTOR_TEST)
                /* The PC can poll twice before Always. Only the keyboard
                 * TU can prove two identical reads of one fresh neutral
                 * in this frame, including the original receipt deadline. */
                extern int oso_take_razor_repeat(const OsoInputAge *);
                if (!oso_take_razor_repeat(a)) return;
#else
                return;
#endif
            }
            s->primary_release=s->ticket;
            s->primary_reset=s->armed=1;
            return; /* Consume the entire release step on the neutral pad. */
        }
        s->primary_previous=s->keys[0];
    }
    if (i && !s->armed && (a->age || a->seq==s->seq[i])) return;
    s->seq[i]=a->seq;
    s->keys[i]=a->raw;
    if (i && !s->armed) {
        const unsigned controls=15u|32u; /* arrows and Space */
        if (a->raw&controls) return;
        s->armed=1;
        if (s->native->slot[i].previous&controls) return; /* swallow the release edge */
    }
    s->authorized=pilot;
    return;
neutral:
    s->armed=0;
}

int oso_mine_route(void *actor,int route)
{
    OsoMineRide *s=&oso_mine;
    if (!actor || route<0) return route;
    if (oso_mine_staged(actor)) return -1;
    /* I1 starts its step with Ray still main. Even an immediate native
     * change to I2 must not see the keyboard before installation. */
    if (!s->ship && s->native && actor!=s->hero) {
        MS_tdxHandleToStandardGame st=oso_std(actor);
        if (st && st->otObjectPersonalType==18 && st->otObjectFamilyType==14 &&
            st->otObjectModelType==18 && oso_mine_map() && oso_director_host()) return 1;
    }
    if ((actor!=s->ship && actor!=g_stEngineStructure.g_hMainActor) ||
        !oso_mine_map() || !oso_director_host() || oso_mine_hero(actor)) return route;
    if (actor!=s->ship || !s->authorized || s->authorized!=oso_mine_pilot() ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        s->native->tick!=s->ticket || (s->authorized>1 &&
        s->native->slot[s->authorized-1].current!=s->keys[s->authorized-1])) {
        if (s->primary_guard && s->authorized==1) s->armed=0;
        s->authorized=0;
        return 1;
    }
    return s->authorized==1 ? 0 : (int)s->authorized;
}

/* Route 0 still denotes P1. Only a successor uses a private ship pad.
 * Never consume its reset in a route probe, failed borrow or other actor. */
int oso_mine_primary(void *actor)
{
    return actor && actor==oso_mine.ship && oso_mine.primary_guard &&
        oso_mine.authorized==1;
}

int oso_mine_pad(const OsoInputAge *a,unsigned long gen,unsigned *keys,
                 unsigned *previous,unsigned *reset)
{
    OsoMineRide *s=&oso_mine;
    if (!a || !a->valid || !a->seen || !a->sampled || a->age>=15 ||
        !gen || gen!=s->connection[0] || gen!=a->generation ||
        a->seq!=s->seq[0] || a->raw!=s->keys[0]) {
        s->authorized=s->armed=0;
        return 0;
    }
    *keys=s->keys[0]&(15u|32u);
    *previous=s->primary_previous&(15u|32u);
    *reset=s->primary_reset;
    s->primary_reset=0;
    return 1;
}
#endif
