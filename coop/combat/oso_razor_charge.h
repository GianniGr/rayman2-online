#ifndef OSO_RAZOR_CHARGE_H
#define OSO_RAZOR_CHARGE_H
/* Rhop_10 PC. Host pilot provenance and contact eligibility. Always.c includes after
 * oso_razor_rebound.h; director after oso_mine_movie.h and P72. AI callers
 * need only the declarations. All actors are superobjects. */
#include <stdint.h>

#define OSO_CH_READY (1ul<<5)
#define OSO_CH_DOWN  (1ul<<29)
enum { OSO_CH_TYPE=1, OSO_CH_REAL0, OSO_CH_VECTOR0, OSO_CH_VECTOR1,
       OSO_CH_READ, OSO_CH_LATCH, OSO_CH_HAND, OSO_CH_TYPED, OSO_CH_SUB };

#ifdef RAYMAN2_REGRESS
void oso_charge_spawn(void *,void *,void *);
int oso_charge_stale_write(void *,void *,void *,void *);
int oso_charge_stale_read(void *,void *,void *);
void oso_charge_field(void *,void *,void *,unsigned,unsigned,unsigned,int,void *);
void oso_charge_consume(void *,void *,unsigned,int,void *);
void oso_charge_type(void *,void *,int,void *);
void oso_charge_bit(void *,void *,void *,unsigned long,unsigned long);
void oso_charge_phase(void *,void *);
void oso_charge_forget(unsigned long);
void oso_charge_reset(void);

typedef struct {
    void *hero;
    uint64_t session,revision,tick,lease;
    unsigned long owner,generation;
    unsigned seat;
} OsoChargePilot;

int oso_charge_binding(unsigned,OsoChargePilot *);
uint64_t oso_charge_serial(unsigned long,void *,void *,unsigned long);

#ifdef OSO_COMBAT_POOL_H
/* Use the connection actually applied by the host, never a later file
 * sample. A reserved owner and even the actor lease can survive reconnect. */
int oso_charge_binding(unsigned seat,OsoChargePilot *p)
{
    unsigned i;
    if (!seat || seat>4 || !p || oso_native.local!=1 || !oso_native.seen ||
        !oso_native.session || !oso_native.revision || !oso_native.tick) return 0;
    *p=(OsoChargePilot){oso_player_actor((int)seat),oso_native.session,
        oso_native.revision,oso_native.tick,oso_actor_generation((int)seat),
        oso_owner_id(seat-1),oso_socket_generation[seat-1],seat};
    if (!p->hero || !p->owner || !p->lease || p->generation<p->owner) return 0;
    for (i=0;i<4;i++) if (i+1!=seat &&
        (p->owner==oso_owner_id(i) || p->generation==oso_owner_id(i) ||
         p->hero==oso_player_actor((int)i+1) ||
         p->lease==oso_actor_generation((int)i+1) || p->generation==oso_socket_generation[i]))
        return 0;
    return 1;
}

uint64_t oso_charge_serial(unsigned long i,void *shot,void *generator,unsigned long frame)
{
    void *native=NULL;
    uint64_t serial=oso_rebound_serial(shot,i,&native);
    return serial && native==generator && oso_shots[i].allocated==frame ? serial : 0;
}
#endif

#ifdef OSO_MINE_MOVIE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void *oso_razor_vehicle(void);
extern unsigned oso_razor_pilot(void);
extern unsigned oso_razor_projectile_source(void *,uint64_t *,unsigned long *,unsigned long *);
extern int oso_rhop_second_arena(void);

typedef struct {
    uint64_t serial;
    unsigned long allocated;
    unsigned expired;
} OsoChargeShot;
typedef struct {
    OsoChargeShot shot;
    unsigned long index,written,read,held;
    void *collider;
    unsigned stage;
} OsoChargeBox;
/* One continuous pilot per flight segment. On a confirmed handoff, keep
 * only negative evidence for outstanding shots and unread deliveries. */
typedef struct {
    OsoChargePilot pilot;
    HIE_tdstSuperObject *world,*inactive,*vehicle,*energy,*boss,*hand[2];
    unsigned long frame,opened;
    OsoChargeBox box[2],shell;
    unsigned queued;
    OsoChargeShot shots[1024];
} OsoChargeState;
static OsoChargeState oso_ch;

void oso_charge_reset(void)
{
    memset(&oso_ch,0,sizeof oso_ch);
}

/* Allocation and retirement barriers. The complete native delivery is
 * already the hand's, even if a different object now uses that index. */
void oso_charge_forget(unsigned long index)
{
    unsigned i;
    if (!oso_ch.frame || index>=sizeof oso_ch.shots/sizeof *oso_ch.shots) return;
    oso_ch.shots[index]=(OsoChargeShot){0};
    if (oso_ch.shell.index==index && oso_ch.shell.stage<OSO_CH_VECTOR1)
        oso_ch.shell=(OsoChargeBox){0};
    for (i=0;i<2;i++) {
        OsoChargeBox *h=&oso_ch.box[i];
        if (h->stage && h->stage<OSO_CH_VECTOR1 && h->index==index)
            *h=(OsoChargeBox){0};
    }
}

static int oso_charge_current(OsoChargePilot *p)
{
    return GAM_g_ulEngineTrameNumber && gp_stDynamicWorld && !oso_seat() &&
        !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") && oso_director_host() &&
        oso_visit_started && !oso_scene_active() && !oso_party_paused() &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_control_sequence() &&
        !oso_life_wiped() && !oso_reconnecting() && !oso_encounter_waiting() &&
        !g_stEngineStructure.g_hNextMainActor && oso_rhop_second_arena() &&
        g_stEngineStructure.g_hMainActor &&
        g_stEngineStructure.g_hMainActor==oso_razor_vehicle() &&
        oso_charge_binding(oso_razor_pilot(),p) && (oso_campaign_live(0)&(1u<<(p->seat-1)));
}

static int oso_charge_mount(const OsoChargePilot *p)
{
    const OsoChargePilot *a=&oso_ch.pilot;
    return p->session==a->session && p->revision==a->revision &&
        oso_ch.world==gp_stDynamicWorld && oso_ch.inactive==gp_stInactiveDynamicWorld &&
        oso_ch.vehicle==g_stEngineStructure.g_hMainActor;
}

static int oso_charge_same(const OsoChargePilot *p)
{
    const OsoChargePilot *a=&oso_ch.pilot;
    return oso_charge_mount(p) && p->seat==a->seat && p->hero==a->hero &&
        p->lease==a->lease && p->owner==a->owner && p->generation==a->generation;
}

static int oso_charge_ready(void)
{
    OsoChargePilot p;
    if (!oso_ch.frame) return 0;
    if (oso_ch.frame==GAM_g_ulEngineTrameNumber && oso_charge_current(&p) &&
        oso_charge_same(&p) && p.tick==oso_ch.pilot.tick) return 1;
    oso_charge_reset();
    return 0;
}

static int oso_charge_queued(int tick);

static void oso_charge_tick(void)
{
    OsoChargePilot p;
    unsigned long now=GAM_g_ulEngineTrameNumber;
    unsigned i;
    if (strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || !oso_charge_current(&p)) {
        if (oso_ch.frame) oso_charge_reset();
        return;
    }
    if (oso_ch.frame && (now!=oso_ch.frame+1 || p.tick!=oso_ch.pilot.tick+1 ||
                         !oso_charge_mount(&p))) oso_charge_reset();
    if (oso_ch.frame && (oso_ch.energy!=oso_mine_movie_find(25,18,23,0) ||
        oso_ch.boss!=oso_mine_movie_find(20,16,19,0) ||
        oso_ch.hand[0]!=oso_mine_movie_find(21,14,20,0) ||
        oso_ch.hand[1]!=oso_mine_movie_find(22,14,20,0))) oso_charge_reset();
    if (oso_ch.frame && !oso_charge_same(&p)) {
        /* #25 and its remaining ammunition are shared. Its F66 children
         * have no generic player owner, even after the pilot disappears. */
        for (i=0;i<sizeof oso_ch.shots/sizeof *oso_ch.shots;i++)
            if (oso_ch.shots[i].serial) oso_ch.shots[i].expired=1;
        for (i=0;i<3;i++) {
            OsoChargeBox *h=i==2 ? &oso_ch.shell : &oso_ch.box[i];
            if (h->stage==OSO_CH_VECTOR1) h->shot.expired=1;
            else *h=(OsoChargeBox){0};
        }
    }
    if (!oso_ch.frame) {
        oso_ch.world=gp_stDynamicWorld;
        oso_ch.inactive=gp_stInactiveDynamicWorld;
        oso_ch.vehicle=g_stEngineStructure.g_hMainActor;
        oso_ch.energy=oso_mine_movie_find(25,18,23,0);
        oso_ch.boss=oso_mine_movie_find(20,16,19,0);
        for (i=0;i<2;i++) oso_ch.hand[i]=oso_mine_movie_find(21+i,14,20,0);
        if (!oso_ch.energy || !oso_ch.boss || !oso_ch.hand[0] || !oso_ch.hand[1] ||
            oso_ch.vehicle!=oso_mine_movie_find(24,17,22,1)) {
            oso_charge_reset();
            return;
        }
    }
    oso_ch.frame=now;
    oso_ch.pilot=p;
    if (oso_ch.shell.stage && !oso_charge_queued(1)) oso_ch.shell=(OsoChargeBox){0};
    for (i=0;i<2;i++) {
        OsoChargeBox *h=&oso_ch.box[i];
        if (h->stage && h->stage!=OSO_CH_HAND &&
            (h->stage!=OSO_CH_VECTOR1 || now-h->written>1)) *h=(OsoChargeBox){0};
    }
}

/* R1 also runs during I21 and I22. The common phase reader stops at 19. */
static AI_tdstMind *oso_charge_boss(int changed)
{
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    AI_tdstComport *base,*phase;
    if (oso_ch.boss!=oso_mine_movie_find(20,16,19,1) ||
        !(m=oso_mine_movie_mind(oso_ch.boss,25,0,changed ? 9 : 0,71,359)) ||
        !oso_mine_movie_link(m,53,oso_ch.hand[1]) || !oso_mine_movie_link(m,54,oso_ch.hand[0]) ||
        !oso_mine_movie_link(m,60,oso_ch.vehicle) || !oso_reflex(oso_ch.boss,changed ? 2 : 1))
        return NULL;
    ai=m->p_stIntelligence;
    base=(*ai->p_p_stScriptAI)->p_stComport;
    phase=changed ? ai->p_stPrevComport : ai->p_stCurrentComport;
    return phase==base+7 || phase==base+20 || phase==base+21 ? m : NULL;
}

static int oso_charge_cursor(AI_tdstMind *m,unsigned rules,void *next,unsigned offset)
{
    AI_tdstComport *c;
    return m && oso_mine_movie_rule(m,1) && (c=m->p_stIntelligence->p_stCurrentComport) &&
        c->ucNbRules==rules && c->p_stRules && c->p_stRules[0].p_stNodeInterpret &&
        next==c->p_stRules[0].p_stNodeInterpret+offset;
}

static int oso_charge_slot(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    unsigned long i;
    if (!st || st->h_SuperObject!=so || so->hFatherDyn!=oso_ch.world ||
        st->otObjectPersonalType<C_AlwaysObjectType || st->otObjectFamilyType!=6 ||
        st->otObjectModelType!=12 || !(st->ucMiscFlags&GAM_C_Always) ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll)) return -1;
    i=st->otObjectPersonalType-C_AlwaysObjectType;
    return i<sizeof oso_ch.shots/sizeof *oso_ch.shots ? (int)i : -1;
}

/* Phase has no seat, owner or damage amount. The last two columns are
 * independent observations of the two hand latches, zero if unproved. */
static void oso_charge_trace(const char *event,unsigned subject,unsigned long index,
                             const OsoChargeShot *shot)
{
    const OsoChargePilot *p=&oso_ch.pilot;
    const char *path=getenv("OSO_CHARGE_LOG");
    FILE *f;
    if (!path || !*path || !(f=fopen(path,"ab"))) return;
    fprintf(f,"CHARGE Rhop_10 %lu %s %u %lu %llu %lu %u %lu %llu %lu %llu %llu\n",
        oso_ch.frame,event,subject,index,(unsigned long long)(shot ? shot->serial : 0),
        shot ? shot->allocated : 0ul,shot ? p->seat : 0u,shot ? p->owner : 0ul,
        (unsigned long long)(shot ? p->lease : 0),shot ? p->generation : 0ul,
        (unsigned long long)(!shot && oso_ch.box[0].stage==OSO_CH_HAND ? oso_ch.box[0].shot.serial : 0),
        (unsigned long long)(!shot && oso_ch.box[1].stage==OSO_CH_HAND ? oso_ch.box[1].shot.serial : 0));
    fclose(f);
}

/* F66 has returned. d2 and the new projectile's d0 have NOT been written. */
void oso_charge_spawn(void *generator,void *shot,void *next)
{
    AI_tdstMind *m;
    OsoChargePilot *p=&oso_ch.pilot;
    uint64_t serial,lease=0;
    unsigned long owner=0,generation=0;
    int i;
    if (!generator || generator!=oso_ch.energy || !shot || !oso_charge_ready() ||
        generator!=oso_mine_movie_find(25,18,23,1) ||
        !(m=oso_mine_movie_mind(generator,4,0,3,13,57)) ||
        !oso_charge_cursor(m,1,next,22) || !oso_mine_movie_link(m,0,oso_ch.vehicle) ||
        (i=oso_charge_slot(shot))<0 ||
        !(serial=oso_charge_serial(i,shot,generator,oso_ch.frame)) ||
        oso_ch.shots[i].serial==serial ||
        oso_razor_projectile_source(generator,&lease,&owner,&generation)!=p->seat ||
        lease!=p->lease || owner!=p->owner || generation!=p->generation) return;
    oso_ch.shots[i]=(OsoChargeShot){serial,oso_ch.frame,0};
    oso_charge_trace("ALLOC",25,i,&oso_ch.shots[i]);
}

static AI_tdstMind *oso_charge_hand(unsigned i,void *collider,unsigned long bits)
{
    HIE_tdstSuperObject *so=oso_ch.hand[i];
    HIE_tdstSuperObject *other=oso_ch.hand[1-i];
    tdstEngineObject *obj,*peer;
    if (so!=oso_mine_movie_find(21+i,14,20,1) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !collider || obj->h_CollSet!=collider ||
        other!=oso_mine_movie_find(22-i,14,20,0) ||
        !(peer=HIE_fn_hGetSuperObjectObject(other)) || peer->h_CollSet==collider ||
        (oso_std(so)->ulCustomBits&(OSO_CH_READY|OSO_CH_DOWN))!=bits) return NULL;
    return oso_mine_movie_mind(so,2,0,2,4,13);
}

static int oso_charge_mailbox(void *collider,unsigned step)
{
    return fn_ucCollSetGetColliderPriority(collider)==100 &&
        !fn_ucCollSetGetColliderType(collider) && (step==OSO_CH_TYPE ||
        fn_xCollSetGetColliderReal(collider,0)==MTH_M_xLongToReal(3));
}

/* R4 polls every other frame. A shot arriving after the native R4->R2
 * close can also survive one hand/fall cycle. Require the exact unread
 * mailbox on every intervening tick, not a time-based shooter lookup. */
static AI_tdstMind *oso_charge_body(void *collider)
{
    tdstEngineObject *obj;
    AI_tdstMind *m;
    if (!collider || !oso_ch.boss || oso_ch.boss!=oso_mine_movie_find(20,16,19,1) ||
        !(obj=HIE_fn_hGetSuperObjectObject(oso_ch.boss)) || obj->h_CollSet!=collider ||
        !(m=oso_mine_movie_mind(oso_ch.boss,25,0,0,71,359)) ||
        !oso_mine_movie_link(m,60,oso_ch.vehicle)) return NULL;
    return m;
}

static unsigned oso_charge_window(AI_tdstMind *m)
{
    /* Chronological edges: closed I15/R2, I10/R2, I8/R1, I9/R2,
     * open I15/R4. An ordinary shot begins in the last window. */
    AI_tdstIntelligence *ai=m->p_stIntelligence;
    AI_tdstComport *base=(*ai->p_p_stScriptAI)->p_stComport;
    if (ai->p_stCurrentComport==base+14 && oso_reflex(oso_ch.boss,2)) return 1;
    if (ai->p_stCurrentComport==base+9 && oso_reflex(oso_ch.boss,2)) return 2;
    if (ai->p_stCurrentComport==base+7 && oso_reflex(oso_ch.boss,1)) return 3;
    if (ai->p_stCurrentComport==base+8 && oso_reflex(oso_ch.boss,2)) return 4;
    return ai->p_stCurrentComport==base+14 && oso_reflex(oso_ch.boss,4) ? 5 : 0;
}

static int oso_charge_queued(int tick)
{
    OsoChargeBox *h=&oso_ch.shell;
    AI_tdstMind *m;
    unsigned window;
    if (h->stage!=OSO_CH_VECTOR1 || oso_ch.frame<h->written ||
        !(m=oso_charge_body(h->collider)) || !oso_charge_mailbox(h->collider,h->stage)) return 0;
    window=oso_charge_window(m);
    if (!window || (window!=oso_ch.queued && window!=oso_ch.queued+1)) return 0;
    /* A closed I15/R2 delivery can spend a full hand cycle in I8/R1.
     * Only that continuously witnessed interval can pause the 512-step
     * budget. The monotone windows above rule out a second visit. */
    if (tick && window==3 && !h->shot.expired && h->held<1024) ++h->held;
    if (oso_ch.frame-h->written>512+(h->shot.expired ? 0 : h->held)) return 0;
    if (window==5) {
        if (oso_ch.queued!=5) oso_ch.opened=oso_ch.frame;
        if (oso_ch.frame-oso_ch.opened>2) return 0;
    }
    oso_ch.queued=window;
    return 1;
}

static int oso_charge_reflex(void *collider,void *next,unsigned offset)
{
    AI_tdstMind *m=oso_charge_body(collider);
    AI_tdstIntelligence *r;
    AI_tdstComport *c;
    return m && oso_charge_window(m)==5 && (r=m->p_stReflex) && r==g_p_stIntelligence &&
        r->p_p_stScriptAI && *r->p_p_stScriptAI && (*r->p_p_stScriptAI)->ulNbComport==4 &&
        g_ucNRule==1 && !ucIsInSchedule && !g_ucIsInMacro &&
        (c=r->p_stCurrentComport) && c->ucNbRules==1 && c->p_stRules &&
        c->p_stRules[0].p_stNodeInterpret && next==c->p_stRules[0].p_stNodeInterpret+offset;
}

/* Only the verified I4r1 mode-6 delivery. A mode-7 pursuit has the same
 * model, and a new F66 can already be using the same pool address. */
static int oso_charge_writer(void *source,void *target,void *next,unsigned step)
{
    static const unsigned offsets[]={0,24,30,39,45};
    AI_tdstMind *m;
    const char *field;
    int mode;
    if (oso_ch.energy!=oso_mine_movie_find(25,18,23,1) ||
        !(m=oso_mine_movie_mind(source,6,0,4,18,130)) ||
        !oso_mine_movie_link(m,1,target) ||
        !(field=oso_poloc_field(m,0,eDsgVarType_Integer,sizeof mode)) ||
        field!=m->p_stDsgMem->p_cDsgMemBuffer) return 0;
    memcpy(&mode,field,sizeof mode);
    if (mode!=6) return 0;
    if (step) return oso_charge_cursor(m,2,next,offsets[step]);
    for (step=OSO_CH_TYPE;step<=OSO_CH_VECTOR1;step++)
        if (oso_charge_cursor(m,2,next,offsets[step])) return 1;
    return 0;
}

/* Before native priority or payload changes. Never erase a newer hit. */
int oso_charge_stale_write(void *source,void *target,void *collider,void *next)
{
    int i;
    OsoChargeShot shot;
    tdstEngineObject *obj;
    if (!target || (target!=oso_ch.boss && target!=oso_ch.hand[0] && target!=oso_ch.hand[1]) ||
        (i=oso_charge_slot(source))<0 || !oso_ch.shots[i].expired || !oso_charge_ready()) return 0;
    shot=oso_ch.shots[i];
    obj=HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)target);
    return obj && collider && obj->h_CollSet==collider && shot.allocated &&
        oso_ch.frame-shot.allocated<=256 &&
        shot.serial==oso_charge_serial(i,source,oso_ch.energy,shot.allocated) &&
        oso_charge_writer(source,target,next,0);
}

/* C66 still drains priority on rejection. Require the exact unread copy,
 * not a live projectile: I4 has normally already killed its own actor. */
int oso_charge_stale_read(void *target,void *collider,void *next)
{
    unsigned i=target==oso_ch.hand[0] ? 0u : 1u;
    OsoChargeBox *h=target==oso_ch.boss ? &oso_ch.shell : &oso_ch.box[i];
    if (!target || (target!=oso_ch.boss && target!=oso_ch.hand[i]) ||
        h->stage!=OSO_CH_VECTOR1 || !h->shot.expired || !collider ||
        h->collider!=collider || !oso_charge_ready()) return 0;
    if (target==oso_ch.boss)
        return oso_charge_queued(0) && oso_charge_reflex(collider,next,13);
    return oso_ch.frame-h->written<=1 && oso_charge_boss(0) &&
        oso_charge_cursor(oso_charge_hand(i,collider,OSO_CH_READY),1,next,6) &&
        oso_charge_mailbox(collider,OSO_CH_READ);
}

/* Every accepted setter, even an unrelated or malformed write, replaces
 * the evidence for that mailbox. A complete copy alone survives KillPerso. */
void oso_charge_field(void *source,void *target,void *collider,unsigned previous,
                      unsigned priority,unsigned kind,int value,void *next)
{
    unsigned i=target==oso_ch.hand[0] ? 0u : 1u;
    unsigned step;
    int shell=target==oso_ch.boss;
    OsoChargeBox *h=shell ? &oso_ch.shell : &oso_ch.box[i],old;
    AI_tdstMind *m;
    OsoChargeShot shot;
    int index;
    if (!shell && collider && collider==oso_ch.shell.collider)
        oso_ch.shell=(OsoChargeBox){0};
    if (!target || (!shell && target!=oso_ch.hand[i]) || !oso_charge_ready()) return;
    old=*h;
    *h=(OsoChargeBox){0};
    if (kind==OSO_RB_TYPE && !value) step=OSO_CH_TYPE;
    else if (kind==OSO_RB_REAL && !value) step=OSO_CH_REAL0;
    else if (kind==OSO_RB_VECTOR && (value==0 || value==1))
        step=value ? OSO_CH_VECTOR1 : OSO_CH_VECTOR0;
    else return;
    if (shell) {
        unsigned window;
        if (!(m=oso_charge_body(collider))) return;
        window=oso_charge_window(m);
        if (window!=1 && window!=5) return;
        if (step==OSO_CH_TYPE) {
            oso_ch.queued=window;
            oso_ch.opened=oso_ch.frame;
        }
        else if (oso_ch.queued!=window) return;
    } else if (!oso_charge_hand(i,collider,OSO_CH_READY) || !oso_charge_boss(0)) return;
    if (priority!=100 || (index=oso_charge_slot(source))<0 ||
        !oso_charge_mailbox(collider,step) || !oso_charge_writer(source,target,next,step)) return;
    shot=step==OSO_CH_TYPE ? oso_ch.shots[index] : old.shot;
    if (shot.expired || !shot.serial || !shot.allocated || oso_ch.frame-shot.allocated>256 ||
        shot.serial!=oso_charge_serial(index,source,oso_ch.energy,shot.allocated)) return;
    if (step==OSO_CH_TYPE) {
        /* One attempt per serial. A broken sequence cannot start over,
         * even on the other hand or on a second same-frame F66 callback. */
        oso_ch.shots[index].allocated=0;
        /* A fresh full report may replace a known stale one at 100. */
        if ((previous || old.stage) && !(previous==100 && old.stage==OSO_CH_VECTOR1 &&
            old.shot.expired && old.collider==collider)) return;
        h->index=index;
        h->shot=shot;
        h->written=oso_ch.frame;
        h->collider=collider;
    } else {
        if (previous!=100 || old.stage+1!=step || old.written!=oso_ch.frame ||
            old.collider!=collider || old.index!=(unsigned long)index) return;
        *h=old;
    }
    h->stage=step;
    /* Bind the complete closed-window copy before the projectile retires.
     * This optional trace never feeds back into the native decision. */
    if (shell && step==OSO_CH_VECTOR1 && oso_ch.queued==1) {
        const char *path=getenv("OSO_IMPACT_LOG");
        const OsoChargePilot *p=&oso_ch.pilot;
        FILE *f;
        if (path && *path && (f=fopen(path,"ab"))!=NULL) {
            fprintf(f,"QWRITE Rhop_10 %lu 20 %u %lu %llu %lu %lu %llu %lu\n",
                    h->written,p->seat,p->owner,(unsigned long long)p->lease,p->generation,
                    h->index,(unsigned long long)h->shot.serial,h->shot.allocated);
            fclose(f);
        }
    }

    if (!shell && step==OSO_CH_VECTOR1)
        oso_charge_trace("WRITE",21+i,h->index,&h->shot);
}

void oso_charge_consume(void *target,void *collider,unsigned priority,int accepted,void *next)
{
    unsigned i=target==oso_ch.hand[0] ? 0u : 1u;
    OsoChargeBox *h=&oso_ch.box[i];
    if (target!=oso_ch.boss && collider && collider==oso_ch.shell.collider)
        oso_ch.shell=(OsoChargeBox){0};
    if (target && target==oso_ch.boss) {
        h=&oso_ch.shell;
        if (oso_charge_ready() && accepted && !h->shot.expired && priority==100 && collider==h->collider &&
            oso_charge_queued(0) && oso_charge_reflex(collider,next,13)) {
            h->read=oso_ch.frame;
            h->stage=OSO_CH_READ;
        } else *h=(OsoChargeBox){0};
        return;
    }
    if (!target || target!=oso_ch.hand[i] || !oso_charge_ready()) return;
    if (!accepted || h->shot.expired || priority!=100 || h->stage!=OSO_CH_VECTOR1 || h->collider!=collider ||
        oso_ch.frame-h->written>1 || !oso_charge_boss(0) ||
        !oso_charge_cursor(oso_charge_hand(i,collider,OSO_CH_READY),1,next,6) ||
        !oso_charge_mailbox(collider,OSO_CH_READ)) {
        *h=(OsoChargeBox){0};
        return;
    }
    h->read=oso_ch.frame;
    h->stage=OSO_CH_READ;
    oso_charge_trace("READ",21+i,h->index,&h->shot);
}

/* The condition cleared priority. R4r1 reads type ZERO, then F45(Me,1).
 * No player is attached to the generic pool entry or the raw impact. */
void oso_charge_type(void *target,void *collider,int type,void *next)
{
    OsoChargeBox *h=&oso_ch.shell;
    if (!target || target!=oso_ch.boss || !h->stage) return;
    if (oso_charge_ready() && h->stage==OSO_CH_READ && h->read==oso_ch.frame &&
        !type && collider==h->collider && oso_charge_reflex(collider,next,17) &&
        !fn_ucCollSetGetColliderPriority(collider)) h->stage=OSO_CH_TYPED;
    else *h=(OsoChargeBox){0};
}

static int oso_charge_sub_site(void *next)
{
    OsoChargeBox *h=&oso_ch.shell;
    return oso_charge_ready() && h->read==oso_ch.frame &&
        oso_charge_reflex(h->collider,next,100) && !fn_ucCollSetGetColliderPriority(h->collider) &&
        !fn_ucCollSetGetColliderType(h->collider) &&
        fn_xCollSetGetColliderReal(h->collider,0)==MTH_M_xLongToReal(3);
}

unsigned oso_charge_damage(void *target,void *next,uint64_t *serial)
{
    OsoChargeBox *h=&oso_ch.shell;
    if (target!=oso_ch.boss || h->stage<OSO_CH_READ) return 0;
    if (h->stage!=OSO_CH_TYPED || !oso_charge_sub_site(next)) {
        *h=(OsoChargeBox){0};
        return 0;
    }
    h->stage=OSO_CH_SUB;
    *serial=h->shot.serial;
    return oso_ch.pilot.seat;
}

/* After the ordinary one-shot token, shooter and lease checks. */
int oso_charge_finish(void *target,uint64_t serial,unsigned owner,unsigned before,unsigned after)
{
    OsoChargeBox h=oso_ch.shell;
    const OsoChargePilot *p=&oso_ch.pilot;
    const char *path;
    FILE *f;
    if (!serial || h.shot.serial!=serial || h.stage!=OSO_CH_SUB) return 0;
    oso_ch.shell=(OsoChargeBox){0};
    if (!oso_charge_ready() || target!=oso_ch.boss || owner!=p->seat || before!=after+1 ||
        h.read!=oso_ch.frame || !oso_charge_body(h.collider) || !oso_reflex(oso_ch.boss,4)) return 0;
    path=getenv("OSO_IMPACT_LOG");
    if (path && *path && (f=fopen(path,"ab"))!=NULL) {
        fprintf(f,"BEAM Rhop_10 %lu 20 %u %lu %llu %lu %lu %llu %lu %lu %u %u\n",
                h.read,owner,p->owner,(unsigned long long)p->lease,p->generation,h.index,
                (unsigned long long)serial,h.shot.allocated,h.written,before,after);
        fclose(f);
    }
    return 1;
}

void oso_charge_bit(void *caller,void *target,void *next,unsigned long before,unsigned long after)
{
    unsigned i=target==oso_ch.hand[0] ? 0u : 1u;
    OsoChargeBox *h=&oso_ch.box[i];
    int latch=h->stage==OSO_CH_READ;
    if (!target || target!=oso_ch.hand[i] || !oso_charge_ready()) return;
    if (caller!=target || (!latch && h->stage!=OSO_CH_LATCH) || h->read!=oso_ch.frame ||
        (before^after)!=(latch ? OSO_CH_DOWN : OSO_CH_READY) ||
        (after&(OSO_CH_READY|OSO_CH_DOWN))!=(latch ? OSO_CH_READY|OSO_CH_DOWN : OSO_CH_DOWN) ||
        !oso_charge_boss(0) || !oso_charge_cursor(oso_charge_hand(i,h->collider,
            latch ? OSO_CH_READY|OSO_CH_DOWN : OSO_CH_DOWN),1,next,latch ? 12 : 15)) {
        *h=(OsoChargeBox){0};
        return;
    }
    h->stage=latch ? OSO_CH_LATCH : OSO_CH_HAND;
    if (!latch) oso_charge_trace("HAND",21+i,h->index,&h->shot);
}

/* After BOTH native changes of P71. R1r3 includes an ExecuteAction wait;
 * neither the tests nor either hand contact need be on this frame. */
void oso_charge_phase(void *actor,void *next)
{
    AI_tdstMind *m;
    AI_tdstIntelligence *r;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    unsigned i;
    if (!actor || actor!=oso_ch.boss || !oso_charge_ready()) return;
    if (!(m=oso_charge_boss(1)) || !(r=m->p_stReflex) || r!=g_p_stIntelligence ||
        g_ucNRule!=3 || g_ucIsInMacro || ucIsInSchedule || !r->p_p_stScriptAI ||
        !(table=*r->p_p_stScriptAI) || table->ulNbComport!=4 || !(c=table->p_stComport) ||
        r->p_stPrevComport!=c || c->ucNbRules!=3 || !c->p_stRules ||
        !c->p_stRules[2].p_stNodeInterpret || next!=c->p_stRules[2].p_stNodeInterpret+124)
        goto clear;
    for (i=0;i<2;i++) {
        HIE_tdstSuperObject *so=oso_ch.hand[i];
        if (so!=oso_mine_movie_find(21+i,14,20,1) ||
            (oso_std(so)->ulCustomBits&(OSO_CH_DOWN|OSO_CH_READY))!=OSO_CH_DOWN) goto clear;
        if (oso_ch.box[i].stage==OSO_CH_HAND &&
            !oso_charge_hand(i,oso_ch.box[i].collider,OSO_CH_DOWN)) goto clear;
    }
    oso_charge_trace("I9_R2",20,0,NULL);
clear:
    memset(oso_ch.box,0,sizeof oso_ch.box);
}
#endif
#else
#define oso_charge_spawn(a,b,c) ((void)0)
#define oso_charge_stale_write(a,b,c,d) 0
#define oso_charge_stale_read(a,b,c) 0
#define oso_charge_field(a,b,c,d,e,f,g,h) ((void)0)
#define oso_charge_consume(a,b,c,d,e) ((void)0)
#define oso_charge_type(a,b,c,d) ((void)0)
#define oso_charge_bit(a,b,c,d,e) ((void)0)
#define oso_charge_phase(a,b) ((void)0)
#define oso_charge_forget(i) ((void)0)
#define oso_charge_reset() ((void)0)
#define oso_charge_tick() ((void)0)
#endif
#endif
