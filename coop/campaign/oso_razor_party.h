/* Rhop_10 PC, host only. Include once after oso_mine_movie.h in the director.
 * Reuse its fixed-world, OLD_THX and typed DSG readers. Always.c calls
 * template before presence, prepare before generic handoff, staged before
 * borrowing a guest pad. See buildlogs/p62-party.md for the full contract.
 *
 * This is a guest hold, not a scene token, pilot grant or landing. Never
 * copy #1's movie transform/ride state into an independently simulated Ray.
 */
#ifndef OSO_RAZOR_PARTY_H
#define OSO_RAZOR_PARTY_H

enum { OSO_RP_IDLE, OSO_RP_ARMED, OSO_RP_MOVIE, OSO_RP_CLEANUP,
       OSO_RP_BOARD, OSO_RP_QUEUED, OSO_RP_FLIGHT };
typedef struct {
    OsoSeats *seats;
    HIE_tdstSuperObject *world,*inactive,*ray,*controller,*vehicle;
    uint64_t session,revision;
    unsigned long start,queued;
    unsigned phase;
} OsoRazorParty;
static OsoRazorParty oso_razor_party;

static void oso_razor_party_reset(void)
{
    oso_razor_party=(OsoRazorParty){0};
}

static int oso_rp_bound(void)
{
    OsoRazorParty *s=&oso_razor_party;
    OsoSeats *n=s->seats;
    return n && s->world && s->world==gp_stDynamicWorld &&
           s->inactive==gp_stInactiveDynamicWorld && oso_visit_started && oso_director_host() &&
           !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") &&
           n->local==1 && n->session==s->session && n->revision==s->revision &&
           n->hero==s->ray && n->ops.context==s->ray && s->ray &&
           (!s->start || g_stEngineStructure.stEngineTimer.ulTrameNumber>=s->start) &&
           s->ray==oso_mine_movie_find(1,0,0,0);
}

static AI_tdstMind *oso_rp_controller(unsigned from,unsigned to)
{
    OsoRazorParty *s=&oso_razor_party;
    AI_tdstMind *m;
    if (!s->controller || s->controller!=oso_mine_movie_find(51,15,39,1) ||
        !(m=oso_mine_movie_mind(s->controller,9,from,to,120,4147)) ||
        !oso_mine_movie_link(m,3,s->ray) || !oso_mine_movie_link(m,45,s->vehicle) ||
        !oso_mine_movie_byte(m,14,eDsgVarType_0To255,4141,24)) return NULL;
    return m;
}

static int oso_rp_vehicle(unsigned from,unsigned to,int mounted)
{
    OsoRazorParty *s=&oso_razor_party;
    AI_tdstMind *m;
    return s->vehicle && s->vehicle==oso_mine_movie_find(24,17,22,1) &&
           (m=oso_mine_movie_mind(s->vehicle,21,from,to,46,190)) &&
           oso_mine_movie_byte(m,1,eDsgVarType_Boolean,188,1) &&
           oso_mine_movie_byte(m,17,eDsgVarType_Boolean,185,1) &&
           oso_mine_movie_byte(m,32,eDsgVarType_Boolean,183,mounted);
}

/* Observe only validated non-clone intelligence edges. Neither a boss HP
 * delta nor an arbitrary hero reflex (including 4->14) arms this hold. */
static void oso_razor_party_edge(void *actor,const OsoRule *e,unsigned long count)
{
    OsoRazorParty *s=&oso_razor_party;
    HIE_tdstSuperObject *boss;
    AI_tdstMind *m;
    unsigned long t=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!e || e->reflex || (e->actor!=51 && e->actor!=24) || strcmp(e->level,"Rhop_10")) return;
    if (!actor || !t || !oso_rp_bound() || oso_life_wiped()) goto invalid;
    if (e->actor==24) {
        if (s->phase!=OSO_RP_BOARD) return;
        if (actor!=s->vehicle || count!=21 || e->family!=17 || e->model!=22 ||
            g_stEngineStructure.g_hMainActor!=s->ray) goto invalid;
        if (e->from==1 && e->to==21 && !g_stEngineStructure.g_hNextMainActor &&
            oso_rp_vehicle(1,21,0)) return;
        if ((e->from!=1 && e->from!=21) || e->to!=13 ||
            g_stEngineStructure.g_hNextMainActor!=actor || !oso_rp_vehicle(e->from,13,1))
            goto invalid;
        s->queued=t;
        s->phase=OSO_RP_QUEUED;
        return;
    }
    if (count!=9 || e->family!=15 || e->model!=39 || g_stEngineStructure.g_hMainActor!=s->ray ||
        g_stEngineStructure.g_hNextMainActor || oso_outer || oso_final_group || oso_entry_actor ||
        ((oso_cut || oso_scene_id())
#ifdef OSO_RAZOR_MOVIE
         && !(actor==s->controller && s->phase==OSO_RP_MOVIE &&
              e->from==4 && e->to==2 && OSO_RAZOR_MOVIE())
#endif
        )) goto invalid;
    if (e->from==1 && e->to==6 && !s->phase) {
        /* Only sample the linked boss at entry, before C2 hides it.
         * The combat grapple lookup stops at ordinal 19. */
        boss=oso_mine_movie_find(20,16,19,1);
        s->controller=actor;
        s->vehicle=oso_mine_movie_find(24,17,22,0);
        if (!boss || !s->vehicle || !(m=oso_mine_movie_mind(boss,25,0,24,71,359)) ||
            !oso_mine_movie_link(m,60,s->vehicle) ||
            !(m=oso_rp_controller(1,6)) || !oso_mine_movie_rule(m,4) ||
            !oso_mine_movie_link(m,44,boss)) goto invalid;
        s->start=t;
        s->phase=OSO_RP_ARMED;
        return;
    }
    if (actor!=s->controller) goto invalid;
    if (s->phase==OSO_RP_ARMED && e->from==6 && e->to==4 &&
        (m=oso_rp_controller(6,4)) && oso_mine_movie_rule(m,1) &&
        oso_mine_movie_link(m,4,oso_mine_movie_find(37,24,31,0)) &&
        oso_mine_movie_link(m,5,oso_mine_movie_find(49,15,38,0)) &&
        oso_mine_movie_link(m,46,oso_mine_movie_find(25,18,23,0)) &&
        (oso_std(s->ray)->ulCustomBits&0x12000ul)==0x12000ul) {
        s->phase=OSO_RP_MOVIE;
        return;
    }
    /* E104 clears NoAnimPlayer and NoAI. Cleanup still has to place
     * the fixed hero and activate the linked vehicle. */
    if (s->phase==OSO_RP_MOVIE && e->from==4 && e->to==2 &&
        (m=oso_rp_controller(4,2)) && oso_mine_movie_rule(m,3) &&
        !(oso_std(s->ray)->ulCustomBits&0x12000ul)) {
        s->phase=OSO_RP_CLEANUP;
        return;
    }
invalid:
    oso_razor_party_reset();
}

/* After the actual unguarded ActivateObject. #51 can kill itself before
 * #24 runs; don't require the controller to survive its last cleanup rule. */
void oso_razor_party_activate(void *caller,void *target)
{
    OsoRazorParty *s=&oso_razor_party;
    AI_tdstMind *m;
    if (s->phase!=OSO_RP_CLEANUP || caller!=s->controller || target!=s->vehicle) return;
    if (oso_rp_bound() && target==oso_mine_movie_find(24,17,22,0) &&
        g_stEngineStructure.g_hMainActor==s->ray && !g_stEngineStructure.g_hNextMainActor &&
        (m=oso_rp_controller(4,2)) && oso_mine_movie_rule(m,4)) s->phase=OSO_RP_BOARD;
    else oso_razor_party_reset();
}

/* The engine's main never changes here. Never allow a vehicle, even an
 * unrecognized or missed mount, to become the source of a clone batch. */
void *oso_razor_party_template(OsoSeats *n,void *main)
{
    OsoRazorParty *s=&oso_razor_party;
    MS_tdxHandleToStandardGame st;
    if (strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) {
        oso_razor_party_reset();
        return main;
    }
    if (!main || main!=g_stEngineStructure.g_hMainActor || !n ||
        !(st=oso_std((HIE_tdstSuperObject *)main))) return NULL;
    if (s->seats && (s->seats!=n || !oso_rp_bound())) oso_razor_party_reset();
    if (!st->otObjectPersonalType && !st->otObjectFamilyType && !st->otObjectModelType &&
        !(st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll))) {
        if (s->phase>=OSO_RP_QUEUED || (s->ray && s->ray!=main)) oso_razor_party_reset();
        if (!s->seats && n->hero==main && n->ops.context==main && n->local==1 &&
            n->session && n->revision && oso_visit_started && oso_director_host()) {
            s->world=gp_stDynamicWorld;
            s->inactive=gp_stInactiveDynamicWorld;
            s->ray=main;
            s->seats=n;
            s->session=n->session;
            s->revision=n->revision;
        }
        return main;
    }
    if (main==s->vehicle && !g_stEngineStructure.g_hNextMainActor && oso_rp_bound()) {
        if (s->phase==OSO_RP_QUEUED && g_stEngineStructure.stEngineTimer.ulTrameNumber==s->queued+1 &&
            oso_rp_vehicle(0,13,1)) {
            s->phase=OSO_RP_FLIGHT;
            return s->ray;
        }
        if (s->phase==OSO_RP_FLIGHT && oso_rp_vehicle(0,0,1)) return s->ray;
    }
    /* A later true mounted flag alone cannot resurrect a missed swap. */
    oso_razor_party_reset();
    return NULL;
}

int oso_razor_party_active(void)
{
    OsoRazorParty *s=&oso_razor_party;
    if (s->phase<OSO_RP_MOVIE || !oso_rp_bound() || oso_life_wiped()) return 0;
    if (s->phase==OSO_RP_FLIGHT)
        return g_stEngineStructure.g_hMainActor==s->vehicle && oso_rp_vehicle(0,0,1);
    if (g_stEngineStructure.g_hMainActor!=s->ray) return 0;
    if (s->phase==OSO_RP_QUEUED)
        return g_stEngineStructure.stEngineTimer.ulTrameNumber==s->queued &&
               g_stEngineStructure.g_hNextMainActor==s->vehicle && oso_rp_vehicle(0,13,1);
    if (g_stEngineStructure.g_hNextMainActor) return 0;
    if (s->phase==OSO_RP_BOARD)
        return oso_rp_vehicle(0,1,0) || oso_rp_vehicle(0,21,0);
    if (s->phase==OSO_RP_CLEANUP) return !!oso_rp_controller(4,2);
    return (oso_std(s->ray)->ulCustomBits&0x12000ul)==0x12000ul && oso_rp_controller(6,4);
}

/* Test the current seat on every borrow/contact. No saved actor or mask
 * for a disconnected slot, and no authority inherited from a prior lease. */
int oso_razor_party_staged(void *actor)
{
    OsoRazorParty *s=&oso_razor_party;
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    unsigned seat;
    if (!so || s->phase<OSO_RP_MOVIE || !(seat=oso_extra_seat(s->seats,actor)) ||
        seat<2 || seat>4 || actor!=oso_player_actor(seat) || !oso_owner_id(seat-1) ||
        !oso_actor_generation(seat) || oso_actor_generation(seat)!=s->seats->slot[seat-1].lease ||
        !oso_razor_party_active() || !(oso_campaign_live(1)&(1u<<(seat-1)))) return 0;
    st=oso_std(so);
    return st && st->h_SuperObject==so && (st->ucMiscFlags&GAM_C_Always) &&
           st->ucHitPointsMax && so->hFatherDyn==s->world && !HIE_fn_SO_bIsSuperimposed(so) &&
           !oso_has_interaction(so) && oso_life_dyn(so) && !oso_rider_linked(oso_life_dyn(so));
}

/* Return true to suppress generic held-pose refresh. Do not mask the
 * roster, drop actors or erase mailboxes. P1 retains the native controls. */
int oso_razor_party_prepare(OsoSeats *n,OsoSeatFrame *frame)
{
    if (!n || n!=oso_razor_party.seats || !frame || !oso_razor_party_active()) return 0;
    if (frame->session==n->session && frame->revision==n->revision && frame->tick==n->tick+1)
        for (unsigned i=1;i<4;i++)
            if (frame->lease[i]==n->slot[i].lease && oso_razor_party_staged(n->slot[i].actor))
                frame->ready&=~(1u<<i);
    return 1;
}
#endif
