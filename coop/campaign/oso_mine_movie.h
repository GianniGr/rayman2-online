/* Mine_10 PC. Include once in the director after oso_dispatch.
 * The native controllers own placement, dialogue, ship activation and exit.
 * No generic OLD_THX/R14 fallback for either of these two instances. */
#ifndef OSO_MINE_MOVIE_H
#define OSO_MINE_MOVIE_H
#include <stddef.h>
#include <string.h>
#ifdef OSO_POLOC_FIXTURE
#include "../actors/oso_driver_binding.h"
#else
#include "oso_driver_binding.h"
#endif

extern int oso_mine_active(void);
extern void *oso_mine_vehicle(void);

typedef struct {
    HIE_tdstSuperObject *world,*inactive,*ray,*ship,*board,*finish,*speaker,*trigger;
    AI_tdstMind *reader;
    void *trigger_object,*kill_cursor;
    unsigned long token;
    void *contact;
    uint64_t lease;
    unsigned long frame,owner,connection;
    unsigned seat;
    unsigned showing,answered;
    int killed,launched,ending;
} OsoMineMovie;
static OsoMineMovie oso_mine_movie;

static void oso_mine_movie_reset(void)
{
    memset(&oso_mine_movie,0,sizeof oso_mine_movie);
}

static int oso_mine_movie_visit(void)
{
    OsoMineMovie *s=&oso_mine_movie;
    return oso_visit_started && oso_director_host() &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Mine_10") &&
           s->world && s->world==gp_stDynamicWorld && s->inactive==gp_stInactiveDynamicWorld;
}

/* Pausing does not give the keyboard back to the movie. Only the exact
 * boarding token suppresses the usual five-frame Enter burst. */
static unsigned long oso_mine_movie_prompt(void)
{
    OsoMineMovie *s=&oso_mine_movie;
    return s->token && !s->ending && oso_movie_actor==38 && oso_cut==s->token &&
           !oso_cut_group && !oso_scene_destination && oso_scene_id()==s->token &&
           oso_mine_movie_visit() ? s->token : 0;
}

static int oso_mine_movie_playing(void)
{
    return oso_mine_movie_visit() && !oso_outer && !oso_entry_actor && !oso_final_group &&
           oso_stage==OSO_ENCOUNTER_IDLE && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu &&
           !oso_party_paused() && !oso_reconnecting() && !oso_life_wiped() &&
           !g_stEngineStructure.g_hNextMainActor;
}

static int oso_mine_movie_bindings(unsigned long generation[4])
{
    extern FILE *oso_open_driver_snapshot(void);
    unsigned long owners[4];
    FILE *f=oso_open_driver_snapshot();
    if (!f) return 0;
    for (unsigned i=0;i<4;i++) owners[i]=oso_owner_id(i);
    int ok=oso_driver_binding(f,oso_active_roster(),owners,generation);
    return !fclose(f) && ok;
}

/* A guest needs the actual #38 distance sample. OLD_THX can suspend
 * for a frame after locking Ray. Never substitute a different survivor. */
static int oso_mine_movie_live(const unsigned long *boarding)
{
    OsoMineMovie *s=&oso_mine_movie;
    unsigned i,eligible=oso_campaign_live(boarding!=NULL);
    if (boarding && s->seat) {
        i=s->seat-1;
        return i>=1 && i<4 && (eligible&(1u<<i)) &&
            g_stEngineStructure.stEngineTimer.ulTrameNumber-s->frame<=1 &&
            s->contact==oso_player_actor(i+1) && s->lease==oso_actor_generation(i+1) &&
            s->owner==oso_owner_id(i) && s->connection && boarding[i]==s->connection;
    }
    for (i=0;i<(boarding ? 1u : 4u);++i) {
        void *hero=oso_player_actor(i+1);
        if ((eligible&(1u<<i)) && hero && (i || hero==oso_mine_movie.ray) &&
            oso_owner_id(i) && oso_actor_generation(i+1)) return 1;
    }
    return 0;
}

/* Fixed actors can move to the inactive list (notably #19 during /e50:).
 * Resolve both roots before following any cached address or Perso field.
 * active: 1 executing, 0 present (possibly hidden), -1 killed by P139. */
static HIE_tdstSuperObject *oso_mine_movie_find(long id,long family,long model,int active)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    HIE_tdstSuperObject *so,*found=NULL;
    int i;
    for (i=0;i<2;++i) {
        if (!roots[i]) continue;
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType!=id-1 || (st->ucMiscFlags&GAM_C_Always)) continue;
            if (found || st->h_SuperObject!=so || so->hFatherDyn!=roots[i] ||
                st->otObjectFamilyType!=family || st->otObjectModelType!=model ||
                !!(st->ucMiscFlags&GAM_C_DesactivateAtAll)!=(active<0) ||
                (active<0 && (st->ucMiscFlags&GAM_C_Active)) ||
                (active>0 && (i || !(st->ucMiscFlags&GAM_C_Active) ||
                              (st->ulCustomBits&GAM_C_CustBitNoAI)))) return NULL;
            found=so;
        }
    }
    return found;
}

static AI_tdstMind *oso_mine_movie_mind(HIE_tdstSuperObject *so,unsigned count,
                                       unsigned from,unsigned to,unsigned fields,unsigned bytes)
{
    tdstEngineObject *obj=so ? HIE_fn_hGetSuperObjectObject(so) : NULL;
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    if (!obj || !obj->h_Brain || !(m=obj->h_Brain->p_stMind) ||
        !(ai=m->p_stIntelligence) || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport!=count || !(c=table->p_stComport) ||
        (from && (from>count || ai->p_stPrevComport!=c+from-1)) ||
        (to && (to>count || ai->p_stCurrentComport!=c+to-1)) ||
        !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=fields || vars->ulSize!=bytes ||
        !vars->p_stDsgVarInfo) return NULL;
    return m;
}

static int oso_mine_movie_rule(AI_tdstMind *m,unsigned rule)
{
    return m && m->p_stIntelligence==g_p_stIntelligence && !ucIsInSchedule &&
           !g_ucIsInMacro && g_ucNRule==rule;
}

/* The Poloc reader already bounds and type-checks individual DSG fields. */
static int oso_mine_movie_link(AI_tdstMind *m,unsigned index,void *expected)
{
    void *target;
    const char *field=oso_poloc_field(m,index,eDsgVarType_Perso,sizeof target);
    if (!field || !expected) return 0;
    memcpy(&target,field,sizeof target);
    return target==expected;
}

static int oso_mine_movie_byte(AI_tdstMind *m,unsigned index,unsigned type,
                              unsigned offset,int value)
{
    const char *field=oso_poloc_field(m,index,type,1);
    return field && field==m->p_stDsgMem->p_cDsgMemBuffer+offset && *field==value;
}

static int oso_mine_movie_installed(void)
{
    HIE_tdstSuperObject *ship=oso_mine_movie.ship;
    return ship && g_stEngineStructure.g_hMainActor==ship && oso_mine_active() &&
           oso_mine_vehicle()==ship && oso_mine_movie_find(19,14,18,1)==ship;
}

static int oso_mine_movie_full(void)
{
    AI_tdstMind *ship;
    if (!oso_mine_movie_installed() || !oso_std(oso_mine_movie.ship)->ucHitPoints) return 0;
    ship=oso_mine_movie_mind(oso_mine_movie.ship,8,0,2,20,87);
    return ship && oso_mine_movie_byte(ship,11,eDsgVarType_0To255,85,4);
}

#ifdef OSO_DEATH_HEALTH
/* Success has no M5. #19 stays main, even when OLD_THX hides it.
 * Bind the passenger ticket to the original adult, never to the pilot. */
static MS_tdxHandleToStandardGame oso_mine_passenger_fixed(void)
{
    OsoMineMovie *s=&oso_mine_movie;
    if (!oso_mine_electing() || !oso_mine_active() || !oso_mine_movie_visit() ||
        !s->ship || s->ship!=oso_mine.ship || s->ray!=oso_mine.hero ||
        s->ship!=g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        s->ship!=oso_mine_movie_find(19,14,18,0) || !oso_std(s->ship)->ucHitPoints) return NULL;
    return oso_std(s->ray);
}

/* After native ChangeMap, ModePlaying predicates are no longer available.
 * Only the accepted #41 outro and its #46 I2r1 signal 10 can export. */
static MS_tdxHandleToStandardGame oso_mine_finish_fixed(void *caller,void *main_actor)
{
    OsoMineMovie *s=&oso_mine_movie;
    AI_tdstMind *m;
    const char *field;
    int signal;
    if (!s->ending || !s->killed || !s->token || s->token!=oso_cut ||
        oso_scene_id()!=s->token || oso_movie_actor!=41 || oso_cut_group || oso_scene_destination ||
        s->world!=gp_stDynamicWorld || s->inactive!=gp_stInactiveDynamicWorld ||
        !main_actor || main_actor!=s->ship || main_actor!=oso_mine_movie_find(19,14,18,0) ||
        !oso_std(s->ship)->ucHitPoints || !s->ray || s->ray!=oso_mine_movie_find(1,0,0,0) ||
        !caller || caller!=oso_mine_movie_find(46,21,29,1) ||
        !oso_mine_movie_rule(m=oso_mine_movie_mind(caller,2,1,2,15,57),1) ||
        !oso_mine_movie_link(m,1,s->ship) ||
        !(field=oso_poloc_field(m,0,eDsgVarType_Integer,sizeof signal))) return NULL;
    memcpy(&signal,field,sizeof signal);
    return signal==10 ? oso_std(s->ray) : NULL;
}
#endif

/* #42 I2r1 n15..17 is inside BOTH native tests: DistanceToWP < 32
 * and #19.d11 == 4. Observe the actual rising assignment, before KillPerso. */
void oso_mine_movie_bit(void *actor,void *target,void *next,unsigned long before,unsigned long after)
{
    OsoMineMovie *s=&oso_mine_movie;
    HIE_tdstSuperObject *so;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=target || !s->finish || s->trigger || oso_cut || oso_scene_id() ||
        (before&(1ul<<27)) || (before^after)!=(1ul<<27) || !oso_mine_movie_playing() ||
        !(so=oso_mine_movie_find(42,23,31,1)) || actor!=so || oso_std(so)->ulCustomBits!=after ||
        !oso_mine_movie_live(NULL) || !oso_mine_movie_full()) return;
    m=oso_mine_movie_mind(so,2,1,2,4,13);
    if (!oso_mine_movie_rule(m,1) || !oso_mine_movie_link(m,0,s->ship)) return;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=1 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+18 || n[15].eType!=E_ti_Procedure || n[15].uId.eProcedureId!=eProc_ChangeOneCustomBit ||
        n[18].eType!=E_ti_Procedure || n[18].uId.eProcedureId!=eProc_KillPerso) return;
    s->trigger=so;
    s->trigger_object=HIE_fn_hGetSuperObjectObject(so);
    s->kill_cursor=n+20;
}

void oso_mine_movie_killed(void *actor,void *next,void *object)
{
    OsoMineMovie *s=&oso_mine_movie;
    if (actor && actor==s->trigger && object==s->trigger_object && next && next==s->kill_cursor &&
        oso_mine_movie_visit() && actor==oso_mine_movie_find(42,23,31,-1) &&
        HIE_fn_hGetSuperObjectObject(s->trigger)==object &&
        (oso_std(s->trigger)->ulCustomBits&(1ul<<27)) &&
        oso_mine_movie_rule(oso_mine_movie_mind(s->trigger,2,1,2,4,13),1)) {
        s->killed=1;
        s->kill_cursor=NULL;
    }
}

static int oso_mine_movie_cast_ready(AI_tdstMind *thx,int finish,int locked)
{
    OsoMineMovie *s=&oso_mine_movie;
    HIE_tdstSuperObject *partner,*speaker,*gate;
    AI_tdstMind *proxy;
    const char *field;
    int key;
    if (!thx || !s->ray || !s->ship || s->ray!=oso_mine_movie_find(1,0,0,0) ||
        s->ship!=oso_mine_movie_find(19,14,18,0) ||
        (locked && (oso_std(s->ray)->ulCustomBits&0x12000ul)!=0x12000ul) ||
        !oso_mine_movie_byte(thx,12,eDsgVarType_Boolean,4143,1) ||
        !oso_mine_movie_byte(thx,14,eDsgVarType_0To255,4141,finish ? 19 : 7) ||
        !(field=oso_poloc_field(thx,49,eDsgVarType_Integer,sizeof key))) return 0;
    memcpy(&key,field,sizeof key);
    if (key!=(finish ? 1117 : 1116)) return 0;
    gate=finish ? oso_mine_movie_find(42,23,31,-1) : oso_mine_movie_find(49,23,34,0);
    if (finish && (!gate || gate!=s->trigger || !(oso_std(gate)->ulCustomBits&(1ul<<27)))) return 0;
    partner=oso_mine_movie_find(finish ? 46 : 39,21,29,0);
    speaker=oso_mine_movie_find(finish ? 45 : 44,20,33,0);
    proxy=oso_mine_movie_mind(partner,2,0,0,15,57);
    return proxy && oso_mine_movie_link(proxy,1,s->ship) &&
           oso_mine_movie_link(thx,2,gate) && oso_mine_movie_link(thx,3,s->ray) &&
           oso_mine_movie_link(thx,4,partner) && oso_mine_movie_link(thx,5,speaker) &&
           oso_mine_movie_link(thx,44,s->ship) &&
           (finish || ((!s->speaker || speaker==s->speaker) &&
                       g_stEngineStructure.g_hMainActor==s->ray && !oso_mine_active() &&
                       (oso_std(s->ship)->ulCustomBits&GAM_C_CustBitNoAI)));
}

static int oso_mine_movie_cast(AI_tdstMind *thx,int finish)
{
    return oso_mine_movie_cast_ready(thx,finish,1);
}

static void oso_mine_movie_caption(void *actor,const OsoRule *r,unsigned long count)
{
    OsoMineMovie *s=&oso_mine_movie;
    AI_tdstMind *m;
    const char *index;
    if (!actor || r->family!=20 || r->model!=33 || count!=3 ||
        actor!=oso_mine_movie_find(44,20,33,1)) goto invalid;
    m=oso_mine_movie_mind(actor,3,r->from,r->to,15,1026);
    if (!m) goto invalid;
    if (r->from==1 && r->to==2 && !s->reader && oso_mine_movie_rule(m,1) &&
        (!oso_cut || oso_mine_movie_prompt())) {
        s->speaker=actor;
        s->reader=m;
        return;
    }
    if (actor!=s->speaker || m!=s->reader || !oso_mine_movie_prompt()) goto invalid;
    if (r->from==3 && r->to==2) {
        s->showing=0;
        return;
    }
    if (r->from==2 && r->to==3 && !s->showing && oso_mine_movie_rule(m,1) &&
        (index=oso_poloc_field(m,8,eDsgVarType_0To255,1)) && *index>=0 && *index<=8) {
        s->showing=1u+(unsigned)*index; /* zero is the first timed caption */
        return;
    }
invalid:
    s->speaker=NULL;
    s->reader=NULL;
    s->showing=0;
}

/* Return true to keep these instances out of reviewed rows and shared_edge.
 * Initialisation, entry, an arbitrary Ray reflex and a ship swap are not starts. */
static int oso_mine_movie_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoMineMovie *s=&oso_mine_movie;
    HIE_tdstSuperObject **slot;
    AI_tdstMind *m;
    unsigned from;
    unsigned long generation[4];
    int finish;
    if (!oso_director_map_equal(r->level,"Mine_10")) return 0;
    if (r->reflex || (r->actor!=38 && r->actor!=41 && r->actor!=44))
        return s->token && r->reflex && actor==g_stEngineStructure.g_hMainActor && r->from==14;
    if (!s->world && oso_visit_started && oso_director_host() && gp_stDynamicWorld) {
        s->world=gp_stDynamicWorld;
        s->inactive=gp_stInactiveDynamicWorld;
        s->ray=g_stEngineStructure.g_hMainActor;
        s->ship=oso_mine_movie_find(19,14,18,0);
    }
    if (!oso_mine_movie_visit()) return 1;
    if (r->actor==44) {
        oso_mine_movie_caption(actor,r,count);
        return 1;
    }
    finish=r->actor==41;
    slot=finish ? &s->finish : &s->board;
    from=finish ? 6 : 3;
    if (!actor || r->family!=20 || r->model!=28 || count!=9 ||
        actor!=oso_mine_movie_find(r->actor,20,28,1) ||
        !(m=oso_mine_movie_mind(actor,9,r->from,r->to,120,4147))) {
        *slot=NULL;
        return 1;
    }
    if (s->token && !finish && actor==s->board && (r->from==4 || r->from==8) && r->to==2)
        s->launched=1;
    if (r->from==1 && r->to==from && !s->token && oso_mine_movie_rule(m,4)) {
        if (!finish) s->seat=0;
        *slot=actor;
        return 1;
    }
    if (s->token) return 1;
    /* One complete relay read for both the contact and the passenger list.
     * A missing snapshot cannot authorize a guest or reserve an occupant. */
    if (!finish && !oso_mine_movie_bindings(generation)) memset(generation,0,sizeof generation);
    if (actor!=*slot || r->from!=from || r->to!=4 || r->group || r->event[0] ||
        r->destination[0] || oso_cut || oso_movie_actor || oso_scene_id() || oso_scene_destination ||
        !oso_mine_movie_playing() || !oso_mine_movie_rule(m,1) ||
        !oso_mine_movie_live(finish ? NULL : generation) ||
        (finish && (!s->killed || !oso_mine_movie_full())) || !oso_mine_movie_cast(m,finish)) {
        *slot=NULL;
        return 1;
    }
    oso_movie_actor=r->actor;
    memcpy(r->event,"SCENE",sizeof "SCENE");
    oso_dispatch(r);
    if (oso_cut && oso_cut==oso_scene_id()) {
        s->token=oso_cut;
        s->ending=finish;
#ifdef OSO_MINE_DEFINED
        if (!finish) oso_mine_boarding(generation);
#endif
    } else {
        oso_movie_actor=0;
        *slot=NULL;
    }
    return 1;
}

/* Never inject a key. Even a held local key cannot answer a revoked vote,
 * or turn a boarding decision into OLD_THX's separate I4r2 skip action. */
long oso_mine_movie_button(void *actor,void *entry,void *next,int just,long native)
{
    OsoMineMovie *s=&oso_mine_movie;
    AI_tdstMind *m,*thx;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    const tdstArray *text;
    unsigned page=s->showing-1;
    unsigned long token;
    if (!actor || !s->token || s->ending || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=(just ? 20u : 21u) ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+(just ? 20 : 21) ||
        !oso_mine_movie_visit()) return native;
    if (just) return actor==s->board ? 0 : native;
    if (actor!=s->speaker && actor!=oso_mine_movie_find(44,20,33,0)) return native;
    if (!(token=oso_mine_movie_prompt()) || !oso_mine_movie_playing() || !oso_mine_movie_live(NULL) ||
        actor!=s->speaker || actor!=oso_mine_movie_find(44,20,33,1) ||
        !s->board || s->board!=oso_mine_movie_find(38,20,28,1) ||
        page<1 || page>4 || (s->answered&(1u<<page))) return 0;
    thx=oso_mine_movie_mind(s->board,9,3,4,120,4147);
    m=oso_mine_movie_mind(actor,3,2,3,15,1026);
    if (!oso_mine_movie_rule(m,1) || m!=s->reader || !oso_mine_movie_cast(thx,0) ||
        !oso_mine_movie_byte(m,8,eDsgVarType_0To255,1025,page) ||
        !oso_mine_movie_byte(m,9,eDsgVarType_Boolean,1024,1)) return 0;
    text=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+40*sizeof(C_TypeOfArrayElement));
    if (!text || text->eType!=eDsgVarType_Text || text->ucMaxSize!=40 ||
        text->d_ArrayElement[page].lValue!=149+(int)page) return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+39 || n[37].eType!=E_ti_Condition || n[37].uId.eCondId!=eCond_PressedBut ||
        n[38].eType!=E_ti_Button || n[38].uId.hInputAction!=entry ||
        !oso_campaign_page_vote(token)) return 0;
    s->answered|=1u<<page;
    return 1;
}

/* After actor/life processing. #49 can remove #38 before an end edge.
 * Release the whole boarding group only on installed ship, never queued
 * main, a dialogue return or a Ray reflex. Finish stays held to teardown. */
static void oso_mine_movie_flush(void)
{
    OsoMineMovie *s=&oso_mine_movie;
    OsoRule end={0};
    if (!s->world) return;
    if (s->token && (s->token!=oso_cut || oso_cut_group || oso_scene_destination ||
                     oso_movie_actor!=(s->ending ? 41 : 38))) {
        oso_mine_movie_reset(); /* Never release another director's group. */
        return;
    }
    if (!oso_mine_movie_visit() || oso_life_wiped()) {
        if (!oso_director_host()) return; /* ModeChangeLevel: director reset owns teardown. */
    } else {
        if (!s->token || s->ending || !oso_mine_movie_playing() || !oso_mine_movie_installed() ||
            (!s->launched && s->board && s->board==oso_mine_movie_find(38,20,28,0))) return;
    }
    if (s->token) {
        memcpy(end.event,"END_SCENE",sizeof "END_SCENE");
        oso_dispatch(&end);
        if (oso_cut) return;
        oso_movie_actor=0;
    }
    if (!oso_mine_movie_visit() || oso_life_wiped()) oso_mine_movie_reset();
    else {
        s->token=0;
        s->launched=0;
        s->board=s->speaker=NULL;
        s->reader=NULL;
        s->showing=s->answered=0;
    }
}
#endif
