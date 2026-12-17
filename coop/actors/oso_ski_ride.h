/* Host only. Include declarations in Always.c, and define OSO_SKI_IMPLEMENTATION
 * after the shell adapter and oso_comport_id in the director. Integration:
 *
 * - oso_ski_edge(actor,&edge) with the validated director edges; reset on
 *   visit teardown. After SetMainActor queues its target call oso_ski_swap
 *   with the caller, alongside oso_bonus_swap.
 * - Before presence, pass main through oso_ski_main(&oso_native,main) like
 *   oso_shell_main (NULL aborts the tick). Keep the engine main untouched.
 * - Add Ski_10/60 to driver_connections. OR oso_ski_prepare(&oso_native,
 *   &frame) into ride before generic handoff. At the end of a successful
 *   host apply, after oso_applied and HP restore, call oso_ski_applied(
 *   oso_axis_sample(1),oso_applied,oso_socket_generation).
 * - In actor_enter pass the normal route through oso_ski_route(actor,route).
 *   Same pad convention as shell. Include oso_ski_staged in guest contact,
 *   targeting, combat and pickup exclusions, oso_ski_active in the life
 *   clock hold and oso_ski_vehicle in the vacant-main collision exception.
 */
#ifndef OSO_SKI_RIDE_H
#define OSO_SKI_RIDE_H
#include "oso_actor_io.h"

void oso_ski_reset(void);
void oso_ski_swap(void *caller);
void *oso_ski_main(OsoSeats *native,void *main);
int oso_ski_prepare(OsoSeats *native,OsoSeatFrame *frame);
void oso_ski_landing_clones(OsoSeats *native,const OsoSeatFrame *frame,unsigned fresh);
void oso_ski_applied(const OsoInputAge *primary,const OsoInputAge applied[4],
                     const unsigned long generation[4]);
int oso_ski_route(void *actor,int route);
int oso_ski_active(void);
int oso_ski_staged(void *actor);
void *oso_ski_vehicle(void);
unsigned oso_ski_pilot(void);
#ifdef RAYMAN2_REGRESS
void oso_ski_journal_apply(const OsoSeats *n,unsigned long steps,const unsigned long socket[4],
                           unsigned ready,int result,unsigned allocated,unsigned restored);
#endif
#endif

#if defined(OSO_SKI_IMPLEMENTATION) && !defined(OSO_SKI_DEFINED)
#define OSO_SKI_DEFINED

enum { OSO_SKI_IDLE, OSO_SKI_START, OSO_SKI_QUEUED, OSO_SKI_PENDING,
       OSO_SKI_RIDING, OSO_SKI_RETURN, OSO_SKI_LANDING, OSO_SKI_BLOCKED };
typedef struct {
    OsoSeats *native;
    HIE_tdstSuperObject *world,*hero,*serpent,*skier,*expected;
    uint64_t session,revision,ticket,lease[4];
    unsigned long owner[4],connection[4],seq[4],frame,swap;
    unsigned profile,phase,pilot,authorized,vacant,keys[4],armed;
    OsoStand floor;
    unsigned stable,return_rule;
} OsoSkiRide;
static OsoSkiRide oso_ski;

#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H)
/* Collect the existing prepare -> apply -> AI/life -> WORLD observations.
 * Kept outside the ride: a successful batch clears the ride before apply.
 * No mailbox reads, sector searches, support probes or calls into AI. */
typedef struct {
    unsigned long steps,connection[4],contact;
    uint64_t tick,lease[4];
    unsigned pending,phase,sector,stable,refreshed,ready,allocated,restored;
    int batch,applied;
} OsoSkiJournal;
static OsoSkiJournal oso_sj;
static FILE *oso_sj_log;

static void oso_ski_journal_begin(unsigned phase)
{
    static int checked;
    if (!checked) {
        const char *opt=getenv("OSO_SKI_JOURNAL");
        char path[1024];
        checked=1;
        if (opt && !strcmp(opt,"1")) {
            const char *trace=getenv("OSO_EVENT_TRACE");
            if (!trace || !*trace || strlen(trace)+sizeof ".ski.log">sizeof path) return;
            snprintf(path,sizeof path,"%s.ski.log",trace);
            oso_sj_log=fopen(path,"ab");
        }
    }
    if (!oso_sj_log) return;
    oso_sj=(OsoSkiJournal){0};
    oso_sj.pending=1;
    oso_sj.phase=phase;
}

/* Process-local equality tokens, never addresses. Unknown/overflow is
 * unprovable (zero); never recycle a token during a trace. */
static unsigned oso_ski_journal_sector(const void *sector)
{
    static const void *seen[128];
    if (sector) for (unsigned i=0;i<128;i++) {
        if (!seen[i]) seen[i]=sector;
        if (seen[i]==sector) return i+1;
    }
    return 0;
}

static void oso_ski_journal_refresh(unsigned i)
{
    if (oso_sj.pending && oso_sj.phase==OSO_SKI_LANDING) oso_sj.refreshed|=1u<<i;
}

void oso_ski_journal_apply(const OsoSeats *n,unsigned long steps,const unsigned long socket[4],
                           unsigned ready,int result,unsigned allocated,unsigned restored)
{
    OsoSkiJournal *j=&oso_sj;
    if (!j->pending) return;
    j->steps=steps;
    j->tick=n->tick;
    j->ready=ready;
    j->applied=result;
    j->allocated=allocated;
    j->restored=restored;
    for (unsigned i=0;i<4;i++) {
        j->connection[i]=socket[i]; /* validated drivers, not pilot history */
        j->lease[i]=n->slot[i].lease; /* includes the reserved P1 template */
    }
}

static void oso_ski_journal_world(unsigned long tick)
{
    OsoSkiJournal *j=&oso_sj;
    FILE *f=oso_sj_log;
    if (!f || !j->pending) return;
    j->pending=0;
    fprintf(f,"SKI1 %lu %s %lu %lu %llu %u %u %u %u %u %lu %u %u %d %u %d %u %u %u",
            tick,g_stEngineStructure.szLevelName,j->steps,oso_sim,(unsigned long long)j->tick,
            j->phase,oso_ski.phase,oso_ski.pilot,oso_active_roster(),j->ready,
            j->contact,j->sector,j->stable,j->batch,j->refreshed,j->applied,
            j->allocated,j->restored,(unsigned)oso_life.clock_paused);
    for (unsigned i=0;i<4;i++) {
        HIE_tdstSuperObject *actor=oso_player_actor(i+1);
        const OsoStand *stand=&oso_stands[i][oso_sim%90];
        unsigned support=oso_sim && stand->tick==oso_sim ?
            oso_ski_journal_sector(stand->sector) : 0;
        /* Cached sector membership is observable even when life is paused.
         * It is NOT a grounded contact. Keep it separate from OsoStand. */
        unsigned location=actor && HIE_fn_hGetSuperObjectObject(actor) ?
            oso_ski_journal_sector(GAM_fn_hGetCurrentSector(actor)) : 0;
        fprintf(f," %lu %lu %llu %llu %lu %llu %u %u",oso_owner_id(i),j->connection[i],
                (unsigned long long)j->lease[i],(unsigned long long)oso_actor_generation(i+1),
                oso_ski.owner[i],(unsigned long long)oso_ski.lease[i],support,location);
    }
    fputc('\n',f);
    fflush(f);
}
#endif

void oso_ski_reset(void)
{
    oso_ski=(OsoSkiRide){0};
}

static unsigned oso_ski_map(void)
{
    const char *level=g_stEngineStructure.szLevelName;
    if (oso_director_map_equal(level,"Ski_10")) return 10;
    if (oso_director_map_equal(level,"Ski_60")) return 60;
    return 0;
}

static int oso_ski_fixed(HIE_tdstSuperObject *so,long uid,long family,long model)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    return st && st->h_SuperObject==so && st->otObjectPersonalType==uid-1 &&
        st->otObjectFamilyType==family && st->otObjectModelType==model &&
        !(st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll));
}

static int oso_ski_bound(void)
{
    OsoSkiRide *s=&oso_ski;
    OsoSeats *n=s->native;
    return n && s->world && gp_stDynamicWorld==s->world && s->profile==oso_ski_map() &&
        oso_director_host() && n->local==1 && n->hero==s->hero && n->ops.context==s->hero &&
        s->session==n->session && s->revision==n->revision && oso_ski_fixed(s->hero,1,0,0);
}

int oso_ski_active(void)
{
    return oso_ski.phase && oso_ski_bound();
}

int oso_ski_staged(void *actor)
{
    return actor && oso_ski_active() && !!oso_extra_seat(oso_ski.native,actor);
}

/* PC Perso DSG fields contain hierarchy wrappers. Compare against actors
 * observed independently, never follow an untrusted DSG pointer. */
static unsigned long oso_ski_behavior(HIE_tdstSuperObject *so,unsigned count,
                                       HIE_tdstSuperObject **initial)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    unsigned long id;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=count ||
        !oso_comport_id(table,ai->p_stCurrentComport,&id) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || !vars->p_stDsgVarInfo) return 0;
    if (count==46) {
        /* Serpent macro 3 sets fixed Rayman DSG8=9 and sends him to I10.
         * Fix.sna I10 then enters the I11/R2 hold with DSG9=100. */
        return vars->ucNbDsgVar==115 && vars->ulSize==523 &&
            vars->p_stDsgVarInfo[9].ulOffsetInDsgMem==519 &&
            vars->p_stDsgVarInfo[9].eDsgVarTypeId==eDsgVarType_0To255 &&
            mem->p_cDsgMemBuffer[519]==100 && oso_reflex(so,2) ? id : 0;
    }
    {
        int serpent=count==6;
        AI_tdstDsgVarInfo *f;
        HIE_tdstSuperObject *target;
        if (vars->ucNbDsgVar!=(serpent ? 17 : 15) ||
            vars->ulSize!=(serpent ? 83u : 59u)) return 0;
        f=vars->p_stDsgVarInfo+(serpent ? 3 : 0);
        if (f->eDsgVarTypeId!=eDsgVarType_Perso ||
            f->ulOffsetInDsgMem!=(serpent ? 4u : 0u)) return 0;
        memcpy(&target,mem->p_cDsgMemBuffer+f->ulOffsetInDsgMem,sizeof target);
        if (initial) {
            *initial=target;
            return target ? id : 0;
        }
        return target && target==(serpent ? oso_ski.expected : oso_ski.serpent) ? id : 0;
    }
}

static unsigned long oso_ski_rule(HIE_tdstSuperObject *so,unsigned count)
{
    return oso_ski_behavior(so,count,NULL);
}

static unsigned long oso_ski_link(void)
{
    OsoSkiRide *s=&oso_ski;
    int first=s->profile==10;
    if (s->skier!=s->expected ||
        !oso_ski_fixed(s->serpent,first ? 21 : 37,first ? 12 : 21,first ? 15 : 27) ||
        !oso_ski_fixed(s->skier,first ? 27 : 36,first ? 14 : 20,first ? 18 : 26) ||
        !oso_ski_rule(s->serpent,6)) return 0;
    return oso_ski_rule(s->skier,14);
}

static int oso_ski_alive(unsigned i,unsigned live)
{
    OsoSkiRide *s=&oso_ski;
    HIE_tdstSuperObject *actor=oso_player_actor(i+1);
    MS_tdxHandleToStandardGame st;
    return (live&(1u<<i)) && actor && s->owner[i] && s->owner[i]==oso_owner_id(i) &&
        s->lease[i] && s->lease[i]==oso_actor_generation(i+1) &&
        actor==s->native->slot[i].actor && (st=oso_std(actor)) &&
        st->ucHitPointsMax && st->ucHitPoints<=st->ucHitPointsMax &&
        (i ? !!(st->ucMiscFlags&GAM_C_Always) : actor==s->hero);
}

/* Ski_10 reaches I2 from I3 only after its native collider/visibility,
 * height and signed distance tests. Ski_60 also has DSG0 auto-start.
 * Snapshot participants at that edge, not after a possible seat change. */
static void oso_ski_edge(void *actor,const OsoRule *r)
{
    OsoSkiRide *s=&oso_ski;
    int first=s->profile==10;
    unsigned live;
    if (!r || r->reflex || !actor || !s->native || !oso_ski_bound() ||
        !oso_director_map_equal(r->level,g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.g_hMainActor!=s->hero) return;
    if (s->phase==OSO_SKI_QUEUED && actor==s->skier && r->from==1 && r->to==2 &&
        r->actor==(first ? 27 : 36) && r->family==(first ? 14 : 20) &&
        r->model==(first ? 18 : 26) && g_stEngineStructure.g_hNextMainActor==actor &&
        s->swap==g_stEngineStructure.stEngineTimer.ulTrameNumber && oso_ski_link()==2) {
        s->phase=OSO_SKI_PENDING;
        return;
    }
    if (r->actor!=(first ? 21 : 37) || r->family!=(first ? 12 : 21) ||
        r->model!=(first ? 15 : 27) || !oso_ski_fixed(actor,r->actor,r->family,r->model) ||
        !(oso_std(actor)->ucMiscFlags&GAM_C_Active)) return;
    if (s->phase==OSO_SKI_START && actor==s->serpent && r->from==2 && r->to==4 &&
        oso_ski_rule(actor,6)==4) {
        s->phase=OSO_SKI_QUEUED;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        return;
    }
    if (s->phase || r->to!=2 || (r->from!=3 && (first || r->from!=1)) ||
        g_stEngineStructure.g_hNextMainActor || oso_scene_active() ||
        oso_control_sequence() || oso_life_wiped() ||
        oso_ski_behavior(actor,6,&s->expected)!=2) return;
    s->serpent=actor;
    s->phase=OSO_SKI_START;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    live=oso_campaign_live(0);
    for (unsigned i=0;i<4;i++) {
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
        if (!oso_ski_alive(i,live)) s->owner[i]=0;
    }
}

/* The procedure queues a pointer. Only the following actor tick can
 * establish a committed switch. I9 calls macro 14; I11/I14 return inline. */
void oso_ski_swap(void *caller)
{
    OsoSkiRide *s=&oso_ski;
    void *main=g_stEngineStructure.g_hMainActor,*next=g_stEngineStructure.g_hNextMainActor;
    unsigned long rule;
    if (!caller || !oso_ski_active()) return;
    if (s->phase==OSO_SKI_QUEUED && !s->skier && main==s->hero && caller==next) {
        s->skier=caller;
        if (oso_ski_link()==1 && oso_ski_rule(s->serpent,6)==4 &&
            (oso_std(s->skier)->ucMiscFlags&GAM_C_Active)) {
            s->swap=g_stEngineStructure.stEngineTimer.ulTrameNumber;
            return;
        }
    } else if (s->phase==OSO_SKI_RIDING && caller==s->skier && main==caller && next==s->hero) {
        rule=oso_ski_link();
        if (rule==9 || rule==11 || rule==14) {
            s->phase=OSO_SKI_RETURN;
            s->return_rule=rule;
            s->swap=g_stEngineStructure.stEngineTimer.ulTrameNumber;
            /* Preserve the occupant only for the last installed-main
             * snapshot. OSO_SKI_RETURN cannot borrow the controls. */
            s->authorized=0;
            return;
        }
    }
    s->phase=OSO_SKI_BLOCKED;
    s->authorized=s->pilot=0;
}

void *oso_ski_main(OsoSeats *native,void *main)
{
    OsoSkiRide *s=&oso_ski;
    unsigned profile=oso_ski_map();
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!profile || !oso_director_host() || !gp_stDynamicWorld || !native) {
        oso_ski_reset();
        return profile && !oso_ski_fixed(main,1,0,0) ? NULL : main;
    }
    s->authorized=0;
    s->ticket=0;
    if (native!=s->native || !oso_ski_bound()) oso_ski_reset();
    if (!main || main!=g_stEngineStructure.g_hMainActor) return NULL;
    if (!s->native) {
        if (!oso_ski_fixed(main,1,0,0)) return NULL;
        s->native=native;
        s->hero=main;
        s->profile=profile;
        s->world=gp_stDynamicWorld;
    }
    if (main==s->hero) {
        if (s->phase==OSO_SKI_RETURN && now-s->swap==1)
            s->phase=OSO_SKI_LANDING;
        else if (s->phase==OSO_SKI_PENDING || s->phase==OSO_SKI_RIDING ||
                 s->phase==OSO_SKI_RETURN || s->phase==OSO_SKI_BLOCKED ||
                 (s->phase==OSO_SKI_QUEUED && s->skier) ||
                 ((s->phase==OSO_SKI_START || s->phase==OSO_SKI_QUEUED) && now-s->frame>1)) {
            /* A missed or overwritten swap grants no driver authority. */
            oso_ski_reset();
        }
        return main;
    }
    if (main!=s->skier || g_stEngineStructure.g_hNextMainActor ||
        (s->phase!=OSO_SKI_RIDING && !(s->phase==OSO_SKI_PENDING &&
         now-s->swap==1 && oso_ski_link()==2 && oso_ski_rule(s->hero,46)==11))) {
        s->phase=OSO_SKI_BLOCKED;
        s->pilot=0;
    } else s->phase=OSO_SKI_RIDING;
    return s->hero;
}

void *oso_ski_vehicle(void)
{
    OsoSkiRide *s=&oso_ski;
    return s->phase==OSO_SKI_RIDING && oso_ski_bound() &&
        g_stEngineStructure.g_hMainActor==s->skier && !g_stEngineStructure.g_hNextMainActor &&
        oso_ski_link() && oso_ski_rule(s->hero,46)==11 ? s->skier : NULL;
}

unsigned oso_ski_pilot(void)
{
    OsoSkiRide *s=&oso_ski;
    unsigned long rule;
    if (!s->pilot || !oso_ski_vehicle() || oso_scene_active() || oso_control_sequence() ||
        oso_life_wiped() || !(oso_std(s->skier)->ucMiscFlags&GAM_C_Active) ||
        !oso_ski_alive(s->pilot-1,oso_campaign_live(0))) return 0;
    rule=oso_ski_rule(s->skier,14);
    return (rule>=2 && rule<=8) || rule==10 ? s->pilot : 0;
}

/* A handback is queued by AI but installed by GameEng on the next step.
 * The last image belongs to the rider; it is not an input authorization. */
static unsigned oso_ski_snapshot_pilot(void)
{
    OsoSkiRide *s=&oso_ski;
    if (!s->pilot || !oso_ski_active() || !s->skier ||
        s->skier!=g_stEngineStructure.g_hMainActor || oso_life_wiped() ||
        !oso_ski_alive(s->pilot-1,oso_campaign_live(0))) return 0;
    if (s->phase==OSO_SKI_RETURN)
        return s->swap==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
               g_stEngineStructure.g_hNextMainActor==s->hero && oso_ski_link() ? s->pilot : 0;
    return oso_ski_vehicle() ? s->pilot : 0;
}

int oso_ski_prepare(OsoSeats *native,OsoSeatFrame *frame)
{
    OsoSkiRide *s=&oso_ski;
    unsigned eligible=0,live;
    if (!native || native!=s->native) return 0;
#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H)
    oso_ski_journal_begin(s->phase);
#endif
    if (!s->phase) {
        s->session=native->session;
        s->revision=native->revision;
        return 0;
    }
    if (!oso_ski_bound() || !frame || frame->session!=s->session ||
        frame->revision!=s->revision || frame->tick!=native->tick+1) return 1;
    if (s->phase==OSO_SKI_LANDING) {
        /* Reuse the shell's grounded I2/R4, stable sector and whole-batch
         * HP/lease validation. No shared shell session or vehicle state. */
        OsoShellRide landing={0};
        landing.hero=s->hero;
        landing.stable=s->stable;
        landing.floor=s->floor;
        int supported=oso_shell_floor(&landing);
        int released=supported && oso_shell_release(native,frame);
#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H)
        if (oso_sj.pending) {
            oso_sj.stable=landing.stable;
            if (landing.stable) {
                oso_sj.contact=landing.floor.tick;
                oso_sj.sector=oso_ski_journal_sector(landing.floor.sector);
            }
            oso_sj.batch=!supported ? 0 : released ? 1 : -1;
        }
#endif
        if (released) {
            oso_ski_reset();
            return 0;
        }
        s->stable=landing.stable;
        s->floor=landing.floor;
    }
    s->vacant|=~oso_active_roster()&15u;
    if (s->phase==OSO_SKI_RIDING) {
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->ticket=frame->tick;
        live=oso_campaign_live(0)&frame->ready&~frame->dead;
        for (unsigned i=0;i<4;i++) if (frame->lease[i]==s->lease[i] &&
            oso_ski_alive(i,live)) eligible|=1u<<i;
        if (!(eligible&oso_seat_bit(s->pilot))) {
            s->pilot=s->armed=0;
            for (unsigned i=0;i<4;i++) if (eligible&(1u<<i)) { s->pilot=i+1; break; }
        }
    }
    frame->ready&=1u|oso_seat_bit(s->pilot);
    return 1;
}

#ifdef OSO_DIRECTOR_H
/* Only the verified I9 recovery or I14 finish, after main promotion.
 * The skier can already be retired. I11 has its own delayed loss path.
 * A real template link interrupts the floor streak; never advance it here. */
void oso_ski_landing_clones(OsoSeats *native,const OsoSeatFrame *frame,unsigned fresh)
{
    OsoSkiRide *s=&oso_ski;
    if (s->phase!=OSO_SKI_LANDING || (s->return_rule!=9 && s->return_rule!=14) ||
        s->stable || native!=s->native || !oso_ski_bound() || oso_scene_active() ||
        oso_control_sequence() || oso_life_wiped() || (oso_campaign_deaths()&1u) ||
        !oso_std(s->hero)->ucHitPoints || oso_hero_terminal(s->hero)) return;
    oso_landing_clones(native,frame,fresh);
}
#endif

/* A stale mail file is neutral, never a reason to elect another driver.
 * Only a validated drivers.txt binding may rotate a reserved connection.
 * Require a released guest A/Ctrl before accepting fresh button edges. */
void oso_ski_applied(const OsoInputAge *primary,const OsoInputAge applied[4],
                     const unsigned long generation[4])
{
    OsoSkiRide *s=&oso_ski;
    unsigned pilot=oso_ski_pilot(),i=pilot-1;
    const OsoInputAge *a;
    unsigned long gen;
    s->authorized=0;
    if (!generation || !s->ticket || s->ticket!=s->native->tick ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber) goto neutral;
    /* A passenger can rotate sockets more than once before taking over.
     * Remember each boarding lease's last binding, even while staged. */
    for (unsigned j=0;j<4;j++) {
        gen=generation[j];
        if (!s->owner[j] || s->owner[j]!=oso_owner_id(j) ||
            s->lease[j]!=oso_actor_generation(j+1) || gen<s->owner[j] ||
            gen<=s->connection[j] || ((s->vacant&(1u<<j)) && gen==s->owner[j])) continue;
        s->connection[j]=gen;
        s->vacant&=~(1u<<j);
        s->seq[j]=0;
        if (j==i) s->armed=0;
    }
    if (!pilot || !(gen=generation[i]) || gen!=s->connection[i] ||
        (s->vacant&(1u<<i))) goto neutral;
    a=i ? (applied ? applied+i : NULL) : primary;
    /* Only the original P1 keyboard can supply the two-field legacy
     * mailbox. Never use an unsigned sample to rearm a rotated socket. */
    if (!a || !a->seen || !a->valid || a->age>=15 || !a->seq ||
        ((i || a->generation || gen!=s->owner[i]) && (!a->sampled || a->generation!=gen)) ||
        a->seq<s->seq[i] || a->raw>OSO_BUTTONS ||
        (a->seq==s->seq[i] && s->keys[i]!=a->raw) ||
        (i && a->raw!=s->native->slot[i].current)) goto neutral;
    if (i && !s->armed && (a->age || a->seq==s->seq[i])) return;
    s->seq[i]=a->seq;
    s->keys[i]=a->raw;
    if (i && !s->armed) {
        if (a->raw&(16u|64u)) return;
        /* A fresh release arms the next press. Don't pass the inherited
         * JustReleased to the skier or require a second neutral step. */
        s->armed=1;
        if (s->native->slot[i].previous&(16u|64u)) return;
    }
    s->authorized=pilot;
    return;
neutral:
    s->armed=0;
}

int oso_ski_route(void *actor,int route)
{
    OsoSkiRide *s=&oso_ski;
    if (!actor || route<0) return route;
    if (route && oso_ski_staged(actor)) return -1;
    /* The retired skier may still step after Ray is installed. Route zero
     * would expose the primary keyboard to both actors during landing. */
    if (actor==s->skier && actor!=g_stEngineStructure.g_hMainActor && oso_ski_active()) return 1;
    if (actor!=g_stEngineStructure.g_hMainActor || !oso_ski_map() ||
        !oso_director_host() || oso_ski_fixed(actor,1,0,0)) return route;
    if (!s->authorized || actor!=s->skier || s->authorized!=oso_ski_pilot() ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        s->native->tick!=s->ticket) return 1;
    return s->authorized==1 ? 0 : (int)s->authorized;
}
#endif
