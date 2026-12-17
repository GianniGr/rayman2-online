/* PC Helic_10 / Batam_20. Included after the Clark and Ly readers.
 * The interpreter owns all timelines, signals, locks, placement and travel. */
#ifndef OSO_OPENING_PROMPTS_H
#define OSO_OPENING_PROMPTS_H

typedef struct {
    const char *map;
    OsoClarkActor controller,speaker,other,partner;
    unsigned behaviors,fields,bytes,entry,skip,first,pages;
    /* Zero-based plan of E120 and E102. Zero in wait means timed. */
    unsigned char request[17],wait[17];
} OsoOpeningSite;

static const OsoOpeningSite oso_openings[]={
    {"Helic_10",{111,30,45,"SDZ_THX"},{115,30,49,"SDZ_BlaBla"},{112,31,46,"SDZ_RayDum"},
     {113,32,47,"SDZ_Ly_Cine"},9,120,4147,6,8,205,10,
     {9,10,11,14,14,15,15,15,15,15},{0,0,0,0,0,15,15,15,15,15}},
    {"Batam_20",{14,12,13,"SDZ_THX"},{18,12,17,"SDZ_BlaBla"},{15,13,14,"SDZ_SpecialFX"},
     {16,14,15,"SDZ_General_Cine"},6,50,1549,5,6,215,17,
     {0,4,5,5,5,5,6,7,9,10,12,12,12,13,14,15,17},
     {0,5,5,5,5,5,6,7,0,10,12,12,12}}
};

#include "oso_movie_audience.h"
enum { OP_IDLE,OP_ANSWERED,OP_SIGNALED,OP_CONSUMED };
typedef struct {
    const OsoOpeningSite *site;
    HIE_tdstSuperObject *world,*inactive,*controller,*speaker,*other,*hero,*partner;
    AI_tdstMind *movie,*reader,*receiver,*ray;
    OsoRule start,return_edge;
    unsigned long token,approved,connection[4],owner[4],signal_frame,request_frame;
    uint64_t lease[4];
    unsigned mask,batam,invalid,skip,issued,page,showing,held,waiting,reply,consumed;
    unsigned signal,retired,end,returned,request,accepted;
} OsoOpening;
static OsoOpening oso_op;

static void oso_opening_reset(void) { oso_op=(OsoOpening){0}; }

static const OsoOpeningSite *oso_op_site(const char *map)
{
    for (unsigned i=0;i<2;++i)
        if (oso_director_map_equal(map,oso_openings[i].map)) return oso_openings+i;
    return NULL;
}

/* Reserve the ordinary keyboard burst for the entire owned token, including
 * timed captions and a skip whose native completion is still pending. */
static unsigned long oso_opening_prompt(void)
{
    OsoOpening *s=&oso_op;
    return s->token && s->token==oso_cut && oso_cut==oso_scene_id() && !oso_cut_group &&
           oso_movie_actor==s->site->controller.id &&
           oso_scene_destination==(s->batam ? s->start.destination : NULL) ? oso_cut : 0;
}

static int oso_op_visit(void)
{
    OsoOpening *s=&oso_op;
    return !s->invalid && oso_visit_started && s->world && s->world==gp_stDynamicWorld &&
           s->inactive==gp_stInactiveDynamicWorld && s->site==oso_op_site(g_stEngineStructure.szLevelName) &&
           s->hero==oso_clark_ray() && s->ray==oso_mine_movie_mind(s->hero,46,0,0,115,523) &&
           (!s->token || oso_opening_prompt());
}

static int oso_op_connections(unsigned long *voters)
{
    OsoOpening *s=&oso_op;
    return oso_movie_connections(s->hero,s->token,&s->mask,s->owner,s->lease,s->connection,voters);
}

/* A just-pressed skip must complete under the same bindings as the poll. */
static int oso_op_approved_audience(void)
{
    unsigned long before[4];
    memcpy(before,oso_op.connection,sizeof before);
    return oso_op.mask==oso_active_roster() && oso_op_connections(NULL) &&
           !memcmp(before,oso_op.connection,sizeof before);
}

static void oso_opening_flush(void)
{
    OsoOpening *s=&oso_op;
    unsigned mask=oso_active_roster();
    if (!s->token) return;
    if (!oso_op_visit() || (mask&~15u) || ((s->mask^mask)&1u) ||
        ((mask&1u) && (s->owner[0]!=oso_owner_id(0) || s->lease[0]!=oso_actor_generation(1) ||
                       s->hero!=oso_player_actor(1)))) s->invalid=1;
    /* Finish an already accepted speaker acknowledgement exactly once.
     * The next input needs unanimous approval from the new audience. */
    s->mask&=mask;
    for (unsigned i=1;i<4;i++)
        if (s->owner[i]!=oso_owner_id(i)) s->mask&=~(1u<<i);
}

static int oso_op_track(unsigned index,unsigned offset,unsigned capacity,unsigned length,int first)
{
    AI_tdstMind *m=oso_op.movie;
    const tdstArray *a=(const tdstArray *)oso_poloc_field(m,index,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+capacity*sizeof(C_TypeOfArrayElement));
    if (!a || (const char *)a!=m->p_stDsgMem->p_cDsgMemBuffer+offset ||
        a->eType!=eDsgVarType_Text || a->ucMaxSize!=capacity) return 0;
    for (unsigned i=0;i<length;++i) if (a->d_ArrayElement[i].lValue!=first+(int)i) return 0;
    return 1;
}

static int oso_op_plan(unsigned plan)
{
    return oso_op.batam ? oso_ly_value(oso_op.movie,41,1536,eDsgVarType_0To255,plan) :
                         oso_ly_value(oso_op.movie,83,4128,eDsgVarType_0To255,plan);
}

static int oso_op_wait(int wait)
{
    return oso_op.batam ? oso_ly_value(oso_op.movie,43,1534,eDsgVarType_Boolean,wait) :
                         oso_ly_value(oso_op.movie,91,4120,eDsgVarType_Boolean,wait);
}

/* At E102 both controllers have selected the dialogue partner. Later
 * commands within the same interpreter loop can change the selection. */
static int oso_op_partner(void)
{
    OsoOpening *s=&oso_op;
    const tdstArray *a=(const tdstArray *)oso_poloc_field(s->movie,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+20*sizeof(C_TypeOfArrayElement));
    return s->partner==oso_clark_find(&s->site->partner) && a &&
           (const char *)a==s->movie->p_stDsgMem->p_cDsgMemBuffer &&
           a->eType==eDsgVarType_Perso && a->ucMaxSize==20 &&
           !memcmp(a->d_ArrayElement+s->batam,&s->partner,sizeof s->partner) &&
           oso_ly_link(s->movie,s->batam ? 30 : 65,s->batam ? 568 : 2444,s->partner);
}

static int oso_op_cast(void)
{
    OsoOpening *s=&oso_op;
    const OsoOpeningSite *p=s->site;
    AI_tdstMind *m=s->movie;
    const tdstArray *cast;
    const char *dest,*proxy;
    void *empty=NULL;
    long text;
    if (!oso_op_visit() || !oso_clark_ready() || oso_entry_actor || !oso_campaign_survivors() ||
        s->controller!=oso_clark_find(&p->controller) ||
        m!=oso_ly_mind(s->controller,p->behaviors,p->fields,p->bytes,
                       s->skip ? 4 : p->entry,s->skip ? p->skip : 4) ||
        s->speaker!=oso_clark_find(&p->speaker) ||
        s->reader!=oso_mine_movie_mind(s->speaker,3,0,0,15,1026) ||
        s->other!=oso_clark_find(&p->other) ||
        (oso_std(s->hero)->ulCustomBits&0x12000ul)!=0x12000ul || !oso_reflex(s->hero,14))
        return 0;
    if (!s->batam)
        return oso_ly_cast_link(m,2,s->controller) && oso_ly_cast_link(m,3,s->hero) &&
               oso_ly_cast_link(m,4,s->other) && oso_ly_cast_link(m,5,s->speaker) &&
               oso_ly_value(m,11,4144,eDsgVarType_Boolean,1) &&
               oso_ly_value(m,14,4141,eDsgVarType_0To255,16) &&
               oso_ly_value(m,47,4139,eDsgVarType_0To255,0) &&
               oso_ly_value(m,49,2384,eDsgVarType_Integer,1125) &&
               oso_ly_value(m,119,4112,eDsgVarType_Boolean,0) &&
               oso_op_track(15,120,40,16,20282) && oso_op_track(48,2356,5,1,20298);
    cast=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+20*sizeof(C_TypeOfArrayElement));
    dest=oso_poloc_field(m,19,eDsgVarType_Text,sizeof text);
    proxy=oso_poloc_field(m,7,eDsgVarType_Perso,sizeof empty);
    if (!dest || dest!=m->p_stDsgMem->p_cDsgMemBuffer+540) return 0;
    memcpy(&text,dest,sizeof text);
    return text==20571 && proxy==m->p_stDsgMem->p_cDsgMemBuffer+360 && !memcmp(proxy,&empty,sizeof empty) &&
           cast && (const char *)cast==m->p_stDsgMem->p_cDsgMemBuffer &&
           cast->eType==eDsgVarType_Perso && cast->ucMaxSize==20 &&
           !memcmp(cast->d_ArrayElement+6,&s->other,sizeof s->other) &&
           oso_ly_link(m,5,352,s->controller) && oso_ly_link(m,6,356,s->hero) &&
           oso_ly_link(m,8,364,s->speaker) && oso_ly_value(m,10,1547,eDsgVarType_Boolean,0) &&
           oso_ly_value(m,12,1545,eDsgVarType_0To255,18) &&
           oso_ly_value(m,18,536,eDsgVarType_Integer,1108) &&
           oso_ly_value(m,49,1532,eDsgVarType_Boolean,0) &&
           oso_op_track(13,368,30,18,20299) && oso_op_track(17,508,5,1,20317);
}

static int oso_op_page(unsigned page)
{
    return page<oso_op.site->pages &&
           oso_ly_value(oso_op.reader,8,1025,eDsgVarType_0To255,page) &&
           oso_ly_text(oso_op.reader,0,0,page,oso_op.site->first+page);
}

static int oso_op_caption(void *actor,const OsoRule *r,unsigned long count)
{
    OsoOpening *s=&oso_op;
    unsigned page=s->page;
    AI_tdstMind *m=s->reader;
    if (actor!=s->speaker || count!=3 || r->family!=s->site->speaker.family ||
        r->model!=s->site->speaker.model || page>=s->issued || !oso_op_cast() ||
        m!=oso_ly_mind(actor,3,15,1026,r->from,r->to) ||
        !oso_ly_value(m,9,1024,eDsgVarType_Boolean,0)) return 0;
    if (r->from==2 && r->to==3 && !s->showing && oso_ly_rule(m,1) &&
        oso_op_page(page) && !(oso_std(s->speaker)->ulCustomBits&(1ul<<28)) &&
        (s->reply==OP_IDLE || s->reply==OP_CONSUMED)) {
        s->reply=OP_IDLE;
        s->showing=1;
        return 1;
    }
    if (r->from==3 && r->to==2 && s->showing && oso_ly_rule(m,2) &&
        oso_ly_value(m,8,1025,eDsgVarType_0To255,page+1) &&
        (!s->site->wait[page] || s->reply>=OP_SIGNALED)) {
        ++s->page;
        s->showing=s->held=0;
        return 1;
    }
    return 0;
}

static AI_tdstNodeInterpret *oso_op_run(void)
{
    return oso_op.skip ? oso_clark_nodes(oso_op.movie,2,5) : oso_clark_nodes(oso_op.movie,3,6);
}

/* TextAffiche result, before the next instruction. The transient event DSG
 * can already be zero (or E110) at the speaker poll. Track E120 independently:
 * caption 216 is requested in 20303 but the first E102 is in 20304. */
void oso_opening_event(void *actor,void *next,long event)
{
    OsoOpening *s=&oso_op;
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (!s->token || s->invalid || s->accepted || s->returned) return;
    if (actor==s->speaker && !s->skip && event==5) {
        if (!s->showing || s->held || !s->site->wait[s->page] || !oso_op_cast() ||
            !oso_op_page(s->page) || s->reader!=oso_ly_mind(s->speaker,3,15,1026,2,3) ||
            !(n=oso_clark_nodes(s->reader,1,2)) || (next!=n+22 && next!=n+35))
            goto invalid;
        s->held=1;
        return;
    }
    if (actor!=s->controller || (event!=120 && event!=102 && event!=104 &&
        event!=109 && event!=75 && event!=99)) return;
    if (!oso_op_cast() || !(n=oso_op_run())) goto invalid;
    i=s->skip ? 10 : s->batam ? 13 : next==n+35 ? 25 : 38;
    if (next!=n+i+(s->batam ? 11 : 10) || n[i].eType!=3 || n[i].uParam.lValue!=158)
        goto invalid;
    if (event==120 && !s->skip && s->issued<s->site->pages &&
        oso_op_plan(s->site->request[s->issued])) {
        ++s->issued;
        return;
    }
    if (event==102 && !s->skip && !s->waiting && s->page<s->issued &&
        s->site->wait[s->page] && oso_op_plan(s->site->wait[s->page]) &&
        oso_op_wait(0) && oso_op_partner()) {
        s->waiting=s->page+1;
        return;
    }
    if (!oso_op_plan(s->skip ? 0 : s->batam ? 17 : 15) ||
        (!s->skip && (s->issued!=s->site->pages || s->waiting || !oso_op_wait(0) ||
                      s->consumed!=(s->batam ? 11u : 5u)))) goto invalid;
    if (s->batam && event==109 && !s->end) s->end=1;
    else if (!s->batam && !s->signal && event==(s->skip ? 75 : 99) &&
             (s->skip || s->page==10)) s->signal=(unsigned)event;
    else if (!s->batam && event==104 && s->signal && !s->end) s->end=1;
    else goto invalid;
    return;
invalid:
    s->invalid=1;
}

/* Native C48 uses an absolute delta. Do not spend a vote before the
 * installed gate opens. Spielberg d10=0 excludes even an owned 1108. */
static int oso_op_enter(void *entry,void *next)
{
    OsoOpening *s=&oso_op;
    AI_tdstNodeInterpret *n=oso_clark_nodes(s->movie,2,6);
    int alternate=oso_clark_bit(1188);
    unsigned i=s->batam ? (alternate ? 71 : 9) : (alternate ? 106 : 8);
    unsigned long then,now=GAM_g_ulAccumulatedTime;
    const char *time;
    if (!n || alternate<0 || next!=n+i+2 || n[i].eType!=E_ti_Condition ||
        n[i].uId.eCondId!=eCond_JustPressedBut || n[i+1].eType!=E_ti_Button ||
        n[i+1].uId.hInputAction!=entry) return 0;
    if (!alternate) return !s->batam && oso_clark_bit(1125)==1;
    time=oso_poloc_field(s->movie,s->batam ? 44 : 93,eDsgVarType_Integer,sizeof then);
    if (!time || time!=s->movie->p_stDsgMem->p_cDsgMemBuffer+(s->batam ? 596 : 2512)) return 0;
    memcpy(&then,time,sizeof then);
    return (now>=then ? now-then : then-now)>=(s->batam ? 500ul : 1000ul);
}

long oso_opening_button(void *actor,void *entry,void *next,int just,long native)
{
    OsoOpening *s=&oso_op;
    extern int oso_campaign_bound_vote(unsigned long,int (*)(unsigned long *));
    const OsoOpeningSite *p;
    const OsoClarkActor *id;
    AI_tdstNodeInterpret *n;
    unsigned index=just ? 20 : 21;
    if (!actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=index ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+index ||
        !(p=oso_op_site(g_stEngineStructure.szLevelName))) return native;
    id=just ? &p->controller : &p->speaker;
    if (actor!=(just ? s->controller : s->speaker) &&
        !oso_ski_fixed(actor,id->id,id->family,id->model)) return native;
    if (!s->token && !oso_director_host()) return native;
    if (s->site!=p || !s->token || s->skip || s->end || !oso_op_cast()) return 0;
    if (just) {
        if (actor!=s->controller || !oso_op_enter(entry,next)) return 0;
    } else if (actor!=s->speaker || !s->held || !s->showing || s->reply ||
               s->waiting!=s->page+1 || !oso_op_page(s->page) ||
               !oso_op_plan(p->wait[s->page]) || !oso_op_wait(1) ||
               (oso_std(s->speaker)->ulCustomBits&(1ul<<28)) ||
               s->reader!=oso_ly_mind(s->speaker,3,15,1026,2,3) ||
               !oso_ly_value(s->reader,9,1024,eDsgVarType_Boolean,1) ||
               !(n=oso_clark_nodes(s->reader,1,2)) || next!=n+39 ||
               n[37].eType!=E_ti_Condition || n[37].uId.eCondId!=eCond_PressedBut ||
               n[38].eType!=E_ti_Button || n[38].uId.hInputAction!=entry) return 0;
    if (!oso_campaign_bound_vote(s->token,oso_op_connections)) return 0;
    if (just) s->approved=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    else s->reply=OP_ANSWERED;
    return 1;
}

/* Only the speaker's own E4 and the controller's speaker branch count.
 * The OLD_THX d65 bit-29 branch is a different mailbox. */
void oso_opening_bit(void *actor,void *target,void *next,unsigned long before,unsigned long after)
{
    OsoOpening *s=&oso_op;
    AI_tdstNodeInterpret *n;
    int up=!!(after&(1ul<<28));
    unsigned i=up ? 126 : s->batam ? 587 : 1069;
    if (!s->token || s->skip || target!=s->speaker) return;
    if (!s->waiting || !oso_op_cast() || !oso_op_wait(1) ||
        !oso_op_plan(s->site->wait[s->waiting-1]) || (before^after)!=(1ul<<28) ||
        oso_std(s->speaker)->ulCustomBits!=after ||
        !oso_ly_value(s->reader,9,1024,eDsgVarType_Boolean,0) ||
        (up ? actor!=s->speaker || s->reply!=OP_ANSWERED || !s->showing ||
              s->reader!=oso_ly_mind(s->speaker,3,15,1026,2,3) :
              actor!=s->controller || s->reply!=OP_SIGNALED) ||
        !(n=up ? oso_clark_nodes(s->reader,2,2) : oso_op_run()) || next!=n+i+3 ||
        n[i].eType!=E_ti_Procedure || n[i].uId.eProcedureId!=eProc_ChangeOneCustomBit ||
        n[i+1].eType!=12 || n[i+1].uParam.lValue!=29 ||
        n[i+2].eType!=12 || n[i+2].uParam.lValue!=up) s->invalid=1;
    else if (up) s->reply=OP_SIGNALED;
    else { s->reply=OP_CONSUMED; ++s->consumed; s->waiting=0; }
}

static int oso_op_unlocked(unsigned intel,unsigned reflex)
{
    OsoOpening *s=&oso_op;
    return oso_op_visit() && oso_clark_ready() && oso_campaign_survivors() &&
           s->controller==oso_clark_find(&s->site->controller) &&
           s->movie==oso_mine_movie_mind(s->controller,9,s->skip ? 8 : 4,2,120,4147) &&
           oso_ly_cast_link(s->movie,3,s->hero) && oso_ly_value(s->movie,49,2384,eDsgVarType_Integer,1125) &&
           s->ray==oso_mine_movie_mind(s->hero,46,intel==2 ? 10 : 0,intel,115,523) &&
           oso_reflex(s->hero,reflex) && oso_ly_value(s->ray,8,28,eDsgVarType_Integer,0) &&
           (oso_std(s->hero)->ucMiscFlags&GAM_C_Active) && !(oso_std(s->hero)->ulCustomBits&0x12000ul);
}

/* Either native actor may run last. Never manufacture a handback from a
 * timer, the signal alone, or the controller leaving I4. */
static void oso_op_finish(void)
{
    OsoOpening *s=&oso_op;
    if (!s->retired || !s->return_edge.reflex || !oso_op_unlocked(2,4) ||
        s->other!=oso_mine_movie_find(112,31,46,-1)) return;
    strcpy(s->return_edge.event,"END_SCENE");
    oso_dispatch(&s->return_edge);
    if (!oso_cut) {
        oso_movie_actor=0;
        oso_opening_reset();
    }
}

void oso_opening_killed(void *actor,void *next,void *object)
{
    OsoOpening *s=&oso_op;
    AI_tdstNodeInterpret *n;
    unsigned i=s->skip ? 167 : 177;
    if (!s->token || s->batam || actor!=s->other || !s->signal) return;
    if (s->retired || !s->signal_frame || s->signal_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_op_visit() || actor!=oso_mine_movie_find(112,31,46,-1) ||
        object!=HIE_fn_hGetSuperObjectObject(s->other) ||
        s->receiver!=oso_mine_movie_mind(s->other,2,1,2,7,44) ||
        !(n=oso_clark_nodes(s->receiver,1,2)) || next!=n+i+2 ||
        n[i].eType!=E_ti_Procedure || n[i].uId.eProcedureId!=eProc_KillPerso ||
        !oso_ly_value(s->receiver,0,0,eDsgVarType_Integer,s->signal)) {
        s->invalid=1;
        return;
    }
    s->retired=1;
    oso_op_finish();
}

static void oso_op_start(const OsoOpeningSite *p,HIE_tdstSuperObject *actor,const OsoRule *r)
{
    OsoOpening *s=&oso_op;
    if (!actor || r->from!=p->entry || r->to!=4 || oso_cut || oso_scene_id() ||
        oso_movie_actor || oso_cut_group || oso_scene_destination || !oso_clark_ready() ||
        actor!=oso_clark_find(&p->controller) || !(oso_std(actor)->ulCustomBits&GAM_C_CustBitAIUser1))
        return;
    s->site=p;
    s->batam=p==oso_openings+1;
    s->world=gp_stDynamicWorld;
    s->inactive=gp_stInactiveDynamicWorld;
    s->controller=actor;
    s->speaker=oso_clark_find(&p->speaker);
    s->other=oso_clark_find(&p->other);
    s->partner=oso_clark_find(&p->partner);
    s->hero=oso_clark_ray();
    s->mask=oso_active_roster();
    for (unsigned i=0;i<4;i++) if (s->mask&(1u<<i)) {
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
    }
    if (s->hero && s->speaker && s->other && s->partner &&
        (s->ray=oso_mine_movie_mind(s->hero,46,0,0,115,523)) &&
        (s->movie=oso_ly_mind(actor,p->behaviors,p->fields,p->bytes,p->entry,4)) &&
        oso_ly_rule(s->movie,1) && (s->reader=oso_ly_mind(s->speaker,3,15,1026,1,2)) &&
        (s->receiver=s->batam ? oso_ly_mind(s->other,3,10,34,1,2) :
                               oso_ly_mind(s->other,2,7,44,1,2)) &&
        oso_op_cast() && oso_op_plan(0) && oso_op_wait(0) && oso_op_page(0) && oso_op_connections(NULL)) {
        s->start=*r;
        strcpy(s->start.event,"SCENE");
        /* Dispatch borrows destination until the director resets the visit. */
        if (s->batam) strcpy(s->start.destination,"Boat01");
        oso_movie_actor=r->actor;
        oso_dispatch(&s->start);
        if (oso_cut && oso_cut==oso_scene_id()) {
            s->token=oso_cut;
            return;
        }
        oso_movie_actor=0;
    }
    oso_opening_reset();
}

static int oso_opening_edge(void *actor,const OsoRule *r,unsigned long count)
{
    OsoOpening *s=&oso_op;
    const OsoOpeningSite *p=oso_op_site(r->level);
    if (!p) return 0;
    if (r->reflex) {
        if (!s->token || r->from!=14 || actor!=g_stEngineStructure.g_hMainActor) return 0;
        if (!s->batam) {
            if (s->returned && actor==s->hero && r->actor==1 && !r->family && !r->model &&
                r->to==4 && oso_op_unlocked(2,4)) {
                s->return_edge=*r;
                oso_op_finish();
            } else s->invalid=1;
        }
        return 1;
    }
    if (s->token && r->actor==p->speaker.id) {
        if (!s->skip && !s->end && !oso_op_caption(actor,r,count)) s->invalid=1;
        return 1;
    }
    if (r->actor!=p->controller.id) return 0;
    if (r->family!=p->controller.family || r->model!=p->controller.model ||
        count!=p->behaviors || r->group || r->event[0] || r->destination[0]) return 1;
    if (!s->token) {
        oso_op_start(p,actor,r);
        return 1;
    }
    if (p!=s->site || actor!=s->controller || !oso_op_visit() || s->returned) return 1;
    if (!s->skip && r->from==4 && r->to==p->skip && oso_ly_rule(s->movie,2) &&
        s->approved && s->approved==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        !s->end && oso_op_approved_audience()) {
        s->skip=1;
        s->signal=0;
        if (!oso_op_cast() || !oso_op_plan(0)) s->invalid=1;
    } else if (!s->batam && s->end && r->from==(s->skip ? 8u : 4u) && r->to==2 &&
               oso_op_unlocked(10,14) && oso_ly_rule(s->movie,s->skip ? 2 : 3) &&
               oso_op_plan(s->skip ? 0 : 15) && oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,104) &&
               oso_ly_value(s->movie,110,2608,eDsgVarType_Integer,1)) s->returned=1;
    else s->invalid=1;
    return 1;
}

/* Observe the native mailbox, not just a matching leftover DSG. #112 saves
 * F46 in d0 before placement/retirement. Batam's alternate #15 caller saves
 * F46 in d3 and commits 1108 before its literal P86, independently of E109. */
void oso_opening_read(void *actor,void *next,void *object,unsigned value)
{
    OsoOpening *s=&oso_op;
    AI_tdstNodeInterpret *n;
    unsigned i=s->batam ? 14 : 2;
    if (!s->token || actor!=s->other || !value || value!=(s->batam ? 99 : s->signal)) return;
    if (oso_op_visit() && actor==oso_clark_find(&s->site->other) &&
        object==HIE_fn_hGetSuperObjectObject(s->other) && oso_std(s->other)->ucHitPointsMax==value &&
        s->receiver==(s->batam ? oso_ly_mind(s->other,3,10,34,1,2) : oso_ly_mind(s->other,2,7,44,1,2)) &&
        (n=oso_clark_nodes(s->receiver,s->batam ? 2 : 1,2)) && next==n+i+2 &&
        n[i].eType==3 && n[i].uParam.lValue==46)
        s->signal_frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

/* Last veto inside the existing save/life guards, never an exit request.
 * A conditional I5->6 bypass without a movie belongs to the native script. */
int oso_opening_request(void *actor,void *next,int autosave,const char *literal,long text,
                        const char *resolved)
{
    OsoOpening *s=&oso_op;
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (!s->token || !s->batam) return 1;
    if (!autosave || s->request || !resolved || !oso_director_map_equal(resolved,"Boat01") ||
        !oso_op_cast() || !oso_op_plan(s->skip ? 0 : 17) ||
        (!s->skip && (s->issued!=17 || s->consumed!=11 || !oso_op_wait(0)))) return 0;
    if (actor==s->controller) {
        i=s->skip ? 256 : 259;
        if (!s->end || text!=20571 || literal || !(n=oso_op_run()) ||
            n[i+1].eType!=11 || n[i+1].uParam.lValue!=19 ||
            !oso_ly_value(s->movie,46,604,eDsgVarType_Integer,109)) return 0;
    } else {
        i=63;
        if (actor!=s->other || !s->signal_frame ||
            s->signal_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
            s->receiver!=oso_ly_mind(s->other,3,10,34,1,2) ||
            !(n=oso_clark_nodes(s->receiver,2,2)) || literal!=resolved || strcmp(literal,"boat01") ||
            n[64].eType!=E_ti_String || n[64].uParam.szString!=literal ||
            oso_std(s->other)->ucHitPointsMax || oso_clark_bit(1108)!=1 ||
            !oso_ly_value(s->receiver,3,4,eDsgVarType_Integer,99)) return 0;
    }
    if (next!=n+i+2 || n[i].eType!=E_ti_Procedure || n[i].uId.eProcedureId!=eProc_ChangeMap)
        return 0;
    s->request=actor==s->controller ? 14 : 15;
    s->request_frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

void oso_opening_return(void *actor)
{
    OsoOpening *s=&oso_op;
    if (!s->request || s->accepted) return;
    s->accepted=actor==(s->request==14 ? s->controller : s->other) && oso_opening_prompt() &&
                s->request_frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
                g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel &&
                oso_director_map_equal(g_stEngineStructure.szNextLevelName,"Boat01");
}

int oso_opening_departure(const char *target,int forced)
{
    if (!oso_op.token) return 1;
    return oso_op.batam && !forced && oso_op.accepted && oso_op_visit() && target &&
           g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel && oso_director_map_equal(target,"Boat01");
}
#endif
