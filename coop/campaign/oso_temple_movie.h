/* PC OLD_THX waypoint departures. Include after the Mine and Clark readers.
 * The controller keeps fixed Ray as the cast, including on a guest visit. */
#ifndef OSO_TEMPLE_MOVIE_H
#define OSO_TEMPLE_MOVIE_H

typedef struct {
    const char *map,*destination,*thx,*dummy;
    long id,family,model,proxy,pfamily,pmodel;
    unsigned fields,bytes,receive,slot,change,mask,key,first,count;
    float radius;
    uint32_t waypoint[4];
} OsoTempleSite;

static const OsoTempleSite oso_temple_sites[]={
    {"Water_20","poloc_10","MOM_OLD_THX","MOM_Ray_Water20",37,16,21,36,15,20,
     4,16,2,0,190,1112,1110,20172,15,10.f,{0x4415a4f6,0xc38a22c9,0xc3d27ba6,0x41000000}},
    {"Plum_10","poloc_20","SDZ_THX","SDZ_RayDum",111,32,45,110,31,44,
     3,12,2,0,108,1113,1111,20318,5,5.f,{0x431782d9,0x43028d6f,0xc303776f,0x40a00000}},
    {"Helic_20","helic_30","SDZ_THX","SDZ_Raydum",66,23,28,68,25,30,
     8,29,1,4,144,1114,1126,20392,10,9.f,{0x3f2d3123,0xc479f0f3,0x434c05b2,0x40c00000}}
};

enum { TM_WAIT, TM_NEAR, TM_ACTIVE, TM_PLAY, TM_EVENT, TM_SENT, TM_READ,
       TM_CLEAR, TM_REQUEST, TM_ACCEPTED, TM_INVALID };
typedef struct {
    const OsoTempleSite *site;
    HIE_tdstSuperObject *root,*inactive,*world,*ray,*controller,*proxy,*visitor;
    tdstEngineObject *world_object,*proxy_object;
    AI_tdstMind *global,*movie,*receiver;
    AI_tdstIntelligence *ai,*pai;
    AI_tdstComport *table,*ptable;
    AI_tdstNodeInterpret *gate,*send,*receive;
    void *wp;
    uint64_t lease;
    unsigned long frame,owner,token,approved;
    unsigned phase,from,skip,cleanup,interaction,paired,seat,proxy_idle;
} OsoTempleMovie;
static OsoTempleMovie oso_tm;

#if defined(OSO_DIRECTOR_H) && defined(RAYMAN2_REGRESS)
static void oso_poloc_forget(void);
static void oso_poloc_write(void *,void *,void *,unsigned);
#endif
static void oso_tm_reset(void) {
#if defined(OSO_DIRECTOR_H) && defined(RAYMAN2_REGRESS)
    oso_poloc_forget();
#endif
    oso_tm=(OsoTempleMovie){0}; }
static unsigned long oso_tm_now(void) { return g_stEngineStructure.stEngineTimer.ulTrameNumber; }

static const OsoTempleSite *oso_tm_site(const char *map)
{
    unsigned i;
    for (i=0;i<sizeof oso_temple_sites/sizeof *oso_temple_sites;i++)
        if (oso_director_map_equal(map,oso_temple_sites[i].map)) return oso_temple_sites+i;
    return NULL;
}

static unsigned long oso_tm_prompt(void)
{
    OsoTempleMovie *s=&oso_tm;
    return s->token && s->token==oso_cut && oso_cut==oso_scene_id() && !oso_cut_group &&
           oso_movie_actor==s->site->id && oso_scene_destination==s->site->destination ? oso_cut : 0;
}

static AI_tdstNodeInterpret *oso_tm_rule(AI_tdstComport *c,unsigned rule,unsigned count)
{
    return c->ucNbRules==count && c->p_stRules ? c->p_stRules[rule-1].p_stNodeInterpret : NULL;
}

static int oso_tm_ref(AI_tdstNodeInterpret *n,HIE_tdstSuperObject *so)
{
    return n->eType==E_ti_PersoRef && n->uParam.p_stEngObjValue &&
           n->uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(so);
}

static int oso_tm_arg(const AI_tdstNodeInterpret *n,int type,long value)
{
    return n->ucDepth && n->eType==type && n->uParam.lValue==value;
}

static int oso_tm_world_arg(AI_tdstNodeInterpret *n,HIE_tdstSuperObject *world,long field)
{
    return oso_tm_arg(n-1,2,12) && oso_tm_ref(n,world) && oso_tm_arg(n+1,11,field);
}

/* A cursor alone cannot distinguish a modified sender, plan or mailbox.
 * Bind both endpoints including the typed self read/clear and 99 branch. */
static int oso_tm_transport(OsoTempleMovie *s)
{
    const OsoTempleSite *p=s->site;
    AI_tdstNodeInterpret *n=s->receive,*end=n+p->change,*send=s->send+(s->skip ? 782 : 810);
    AI_tdstNodeInterpret *test=end-(p->id==37 ? 4 : p->id==111 ? 11 : 8);
    if (!oso_tm_arg(send,4,6) || !oso_tm_arg(send+1,11,4) || !oso_tm_arg(send+2,11,96) ||
        !oso_tm_arg(n,2,11) || !oso_tm_arg(n+1,11,p->slot) || !oso_tm_arg(n+2,3,46) ||
        !oso_tm_arg(n+3,0,11) || !oso_tm_arg(n+9,4,6) || !oso_tm_arg(n+10,0,11) ||
        !oso_tm_arg(n+11,12,0) || !oso_tm_arg(test,1,4) || !oso_tm_arg(test+1,11,p->slot) ||
        !oso_tm_arg(test+2,12,99) || !oso_tm_arg(test+3,0,8) ||
        !oso_tm_arg(end,4,eProc_ChangeMap) || end[1].eType!=20) return 0;
    if (p->id==111 && (!oso_tm_arg(end-3,4,343) || !oso_tm_arg(end-2,12,90) ||
                       !oso_tm_arg(end-1,12,1))) return 0;
    return p->id==37 || (oso_tm_arg(test+4,4,1) && oso_tm_ref(test+5,s->ray) &&
                         oso_tm_arg(test+6,3,43) && oso_tm_ref(test+7,s->ray));
}

/* Resolve the actual local wrappers before touching any saved mind, table
 * or DSG pointer. PersoRef nodes use engine objects; Perso DSGs use wrappers.
 * The World is the registered Fix #3, never the level World or a preview. */
static int oso_tm_cast(OsoTempleMovie *s,int bind)
{
    const OsoTempleSite *p=s->site;
    AI_tdstMind *m,*receiver;
    AI_tdstComport *c,*pc;
    AI_tdstNodeInterpret *init,*close,*poll,*gate,*receive,*send,*distance,*activate;
    const char *initial,*live;
    void *empty=NULL;
    const tdstArray *skip;
    unsigned i;
    if (!p || !oso_visit_started || !s->root || s->root!=gp_stDynamicWorld ||
        !s->inactive || s->inactive!=gp_stInactiveDynamicWorld ||
        !oso_director_map_equal(p->map,g_stEngineStructure.szLevelName) ||
        !oso_world_required() || oso_world_preview.active || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || !s->world || s->world!=oso_credit_world() ||
        s->world!=oso_temple_find(3,2,2) || !s->global || s->global!=oso_temple_mind(s->world) ||
        s->world_object!=HIE_fn_hGetSuperObjectObject(s->world) ||
        s->world_object->h_StandardGame!=oso_std(s->world) ||
        !s->ray || s->ray!=oso_clark_ray() || s->ray!=oso_mine_movie_find(1,0,0,0) ||
        !s->controller || s->controller!=oso_ly_find(p->id,p->family,p->model,p->thx) ||
        !s->proxy || s->proxy!=oso_ly_find(p->proxy,p->pfamily,p->pmodel,p->dummy) ||
        !s->proxy_object || s->proxy_object!=HIE_fn_hGetSuperObjectObject(s->proxy) ||
        s->proxy_object->h_StandardGame!=oso_std(s->proxy) ||
        (oso_std(s->proxy)->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        (oso_std(s->controller)->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !(m=oso_mine_movie_mind(s->controller,9,0,0,120,4147)) || m!=s->movie ||
        !(receiver=oso_mine_movie_mind(s->proxy,2,0,0,p->fields,p->bytes)) ||
        receiver!=s->receiver || m->p_stIntelligence!=s->ai || receiver->p_stIntelligence!=s->pai ||
        m->p_stIntelligence->p_stCurrentSchedule ||
        receiver->p_stIntelligence->p_stCurrentSchedule) return 0;
    c=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    pc=(*receiver->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    gate=oso_tm_rule(c+s->from-1,1,1);
    receive=oso_tm_rule(pc+p->receive-1,1,p->receive==1 ? 2 : 1);
    send=s->skip ? oso_tm_rule(c+7,2,5) : oso_tm_rule(c+3,3,6);
    if (bind) { s->table=c; s->ptable=pc; s->gate=gate; s->receive=receive; s->send=send; }
    if (s->table!=c || s->ptable!=pc || !gate || s->gate!=gate ||
        !receive || receive!=s->receive || !send || send!=s->send ||
        !(init=oso_tm_rule(c,4,4)) || !(close=oso_tm_rule(c+1,1,6)) ||
        !(poll=oso_tm_rule(c+3,2,6)) || !oso_tm_world_arg(init+8,s->world,42) ||
        !oso_tm_arg(init+10,11,49) || !oso_tm_arg(init+11,11,115) ||
        !oso_tm_world_arg(close+2,s->world,21) || !oso_tm_world_arg(close+7,s->world,59) ||
        !oso_tm_world_arg(close+17,s->world,42) || !oso_tm_arg(close+19,11,49) ||
        !oso_tm_world_arg(poll+3,s->world,42) || !oso_tm_arg(poll+5,12,1188) ||
        !oso_tm_world_arg(poll+15,s->world,42) || !oso_tm_arg(poll+17,11,49) ||
        !oso_tm_world_arg(gate+(s->from==3 ? 265 : 168),s->world,21) ||
        !oso_tm_ref(gate+(s->from==3 ? 180 : 83),s->ray) ||
        gate[s->from==3 ? 284 : 187].eType!=28 ||
        gate[s->from==3 ? 284 : 187].uParam.pComport!=c+3 || !oso_tm_transport(s)) return 0;
    distance=gate+(s->from==3 ? 1 : 2);
    activate=gate+(s->from==3 ? 165 : 68);
    if (!oso_tm_arg(distance,1,6) || !oso_tm_arg(distance+1,2,24) ||
        !oso_tm_arg(distance+2,11,3) || !oso_tm_arg(distance+3,3,17) ||
        !oso_tm_arg(distance+4,11,1) || !oso_tm_arg(distance+5,11,6) ||
        !oso_tm_arg(activate,4,84) || !oso_tm_arg(activate+1,11,4)) return 0;
    initial=m->p_stDsgMem->p_cDsgMemBufferInit;
    live=m->p_stDsgMem->p_cDsgMemBuffer;
    if (!initial || initial==live || !s->wp || memcmp(initial+88,&s->wp,sizeof s->wp) ||
        !oso_clark_wp(m,1,88,s->wp) || memcmp(s->wp,p->waypoint,sizeof p->waypoint) ||
        !oso_ly_cast_link(m,3,s->ray) || !oso_ly_cast_link(m,4,s->proxy) ||
        oso_poloc_field(m,5,eDsgVarType_Perso,sizeof empty)!=live+104 || memcmp(live+104,&empty,sizeof empty) ||
        memcmp(initial+96,live+96,16) || !oso_clark_radius(m,6,108,p->radius) ||
        memcmp(initial+120,live+120,8+4*p->count) || memcmp(initial+2356,live+2356,12) ||
        memcmp(initial+2384,live+2384,4) ||
        !oso_ly_value(m,11,4144,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,12,4143,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,p->count) ||
        !oso_ly_value(m,47,4139,eDsgVarType_0To255,0) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,p->key) ||
        !oso_ly_value(m,119,4112,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,115,4113,eDsgVarType_Boolean,p->id==111)) return 0;
    for (i=0;i<p->count;i++) if (!oso_ly_text(m,15,120,i,p->first+i)) return 0;
    skip=(const tdstArray *)oso_poloc_field(m,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    return skip && (const char *)skip==live+2356 && skip->eType==eDsgVarType_Text &&
           skip->ucMaxSize==5 && skip->d_ArrayElement[0].lValue==20187;
}

/* Mask-owned visits retire this cast and use other exits. Water requires
 * the separate guardian bit, including after reload. Never award it here. */
static int oso_tm_ready(OsoTempleMovie *s)
{
    const char *map=getenv("OSO_EXPECT_MAP");
    const OsoTempleSite *p=s->site;
    unsigned flags;
    if (!oso_clark_ready() || oso_entry_actor || !map || !oso_director_map_equal(map,p->map) ||
        !oso_campaign_survivors() || !oso_world_required() || oso_world_preview.active ||
        !oso_world_cell_value(34,&flags) || (flags&(1u<<((p->mask-1)%32)))) return 0;
    if (!s->token && p->id==111 && (s->from==9)!=!!(flags&(1u<<((p->key-1)%32)))) return 0;
    return p->id!=37 || oso_clark_bit(1158)==1;
}

/* Water, Plum and Helic use the same C78/F43 visitor tests. The intervening
 * d16 handshake, proxy placement and locks belong to the fixed cast.
 * Plum I9 has three extra nodes for AND + JustPressed(Space). */
static int oso_tm_visitor_gate(OsoTempleMovie *s)
{
    AI_tdstNodeInterpret *n=s->gate;
    if (s->from==9) {
        if (s->site->id!=111 || !oso_tm_arg(n,0,0) || !oso_tm_arg(n+1,1,0) ||
            !oso_tm_arg(n+8,1,45) || n[9].eType!=E_ti_Button ||
            !IPT_g_hInputStructure.d_stEntryElementArray ||
            IPT_g_hInputStructure.ulNumberOfEntryElement<=21 ||
            n[9].uId.hInputAction!=IPT_g_hInputStructure.d_stEntryElementArray+21) return 0;
        n+=3;
    } else if (s->from!=3 || !oso_tm_arg(n,0,3)) return 0;
    return oso_tm_arg(n+9,2,24) &&
           oso_tm_ref(n+10,s->ray) && oso_tm_arg(n+11,1,78) && oso_tm_arg(n+12,37,1) &&
           oso_tm_ref(n+17,s->ray) && oso_tm_arg(n+18,11,16) &&
           oso_tm_ref(n+23,s->ray) && oso_tm_arg(n+24,11,16) &&
           oso_tm_arg(n+28,1,6) && oso_tm_arg(n+29,3,43) && oso_tm_ref(n+30,s->ray) &&
           oso_tm_arg(n+31,13,0x3f800000) && oso_tm_arg(n+33,4,85);
}

static int oso_tm_visitor(OsoTempleMovie *s,unsigned live)
{
    return s->seat && s->seat<=4 && s->visitor && (live&(1u<<(s->seat-1))) &&
           s->visitor==oso_player_actor(s->seat) && s->owner==oso_owner_id(s->seat-1) &&
           s->lease==oso_actor_generation(s->seat) &&
           (s->seat==1 ? s->visitor==s->ray :
            (s->site->id==37 || s->site->id==111 || s->site->id==66) &&
            s->visitor==oso_morb_hero(s->seat,live&~oso_fresh_clones()));
}

/* Observe F17, including the native origin and the actual waypoint operand.
 * I9's additional Space edge is observed separately, never borrowed from Enter. */
float oso_tm_range(void *actor,void *origin,void *wp,void *next,float distance)
{
    OsoTempleMovie *s=&oso_tm;
    const OsoTempleSite *p=s->site;
    unsigned live;
    int visitors;
    if (!p || actor!=s->controller || s->token) return distance;
    visitors=p->id==37 || p->id==111 || p->id==66;
    s->phase=TM_WAIT;
    s->interaction=0;
    if (!origin || origin!=g_stEngineStructure.g_hMainActor ||
        (!visitors && !(distance>=0 && distance<p->radius)) ||
        oso_cut || oso_movie_actor || oso_scene_id() || oso_scene_destination ||
        !oso_tm_ready(s)) return distance;
    live=oso_campaign_live(1);
    if (!visitors && (!(live&1u) || origin!=oso_player_actor(1))) return distance;
    s->wp=wp;
    s->ray=origin;
    s->proxy=oso_ly_find(p->proxy,p->pfamily,p->pmodel,p->dummy);
    if (!(s->receiver=oso_mine_movie_mind(s->proxy,2,0,0,p->fields,p->bytes))) return distance;
    s->proxy_object=HIE_fn_hGetSuperObjectObject(s->proxy);
    s->pai=s->receiver->p_stIntelligence;
    if (!oso_tm_cast(s,1) || !oso_ly_mind(s->controller,9,120,4147,1,s->from) ||
        !oso_ly_rule(s->movie,1) || next!=s->gate+(s->from==3 ? 6 : 7)) return distance;
    s->seat=1;
    if (visitors) {
        if (!oso_tm_visitor_gate(s)) return distance;
        /* An absent/dead template in range must not consume the one-shot
         * native gate. Prefer P1 if actually present inside the radius. */
        live&=~oso_fresh_clones();
        if (!(live&1u) || origin!=oso_player_actor(1) || !oso_owner_id(0) ||
            !oso_actor_generation(1)) distance=MTH_C_InfinitPlus;
        if (!(distance>=0 && distance<p->radius)) {
            distance=MTH_C_InfinitPlus;
            for (unsigned seat=2;seat<=4;seat++) {
                HIE_tdstSuperObject *h=oso_morb_hero(seat,live);
                float d;
                if (!h || h->hFatherDyn!=gp_stDynamicWorld ||
                    (oso_std(h)->ulCustomBits&0x12000ul) ||
                    !oso_mine_movie_mind(h,46,0,0,115,523)) continue;
                d=fn_xDistanceBetweenPersoAndWP(h,wp);
                if (d>=0 && d<distance) { distance=d; s->seat=seat; }
            }
        }
    }
    if (!(distance>=0 && distance<p->radius) || !(s->visitor=oso_player_actor(s->seat)) ||
        !(s->owner=oso_owner_id(s->seat-1)) || !(s->lease=oso_actor_generation(s->seat)))
        return distance;
    s->frame=oso_tm_now();
    s->proxy_idle=!(oso_std(s->proxy)->ucMiscFlags&7);
    s->phase=TM_NEAR;
    return distance;
}

/* #23 B3r2 moves along the arena rail. Both origins are ultra-operators:
 * MainActor.DistanceZToPerso(Me) and fixedRay.DistanceToWP(d7).
 * The existing argument retargeter cannot reach either origin. */
static HIE_tdstSuperObject *oso_axel_target(HIE_tdstSuperObject *actor)
{
    unsigned live;
    if (!actor || actor!=oso_enemy.actor || !oso_enemy.spatial_only || !oso_enemy.target ||
        oso_enemy.target==g_stEngineStructure.g_hMainActor ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Water_20") ||
        !oso_clark_ready() || oso_entry_actor || oso_cut || oso_scene_id() ||
        oso_world_preview.active || oso_clark_bit(1158)!=0 ||
        actor!=oso_ly_find(23,13,16,"STN_ouodeugwod")) return NULL;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    for (unsigned i=2;i<=4;i++)
        if (oso_enemy.target==oso_morb_hero(i,live) &&
            oso_mine_movie_mind(oso_enemy.target,46,0,0,115,523)) return oso_enemy.target;
    return NULL;
}

void *oso_axel_origin(void *actor,void *node,void *origin)
{
    HIE_tdstSuperObject *target;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    if (g_ucNRule!=2 || !origin || origin!=g_stEngineStructure.g_hMainActor ||
        !(target=oso_axel_target(actor))) return origin;
    m=oso_ly_mind(actor,9,16,80,8,3);
    if (!m) m=oso_ly_mind(actor,9,16,80,4,3);
    if (!(n=oso_clark_nodes(m,2,3)) || (node!=n+11 && node!=n+17) ||
        !oso_tm_arg(n+7,11,13) || !oso_tm_arg(n+9,2,24) || !oso_tm_arg(n+10,0,12) ||
        !oso_tm_arg(n+11,3,6) || !oso_tm_arg(n+12,0,11) || !oso_tm_arg(n+15,2,24) ||
        !oso_tm_ref(n+16,origin) || !oso_tm_arg(n+17,3,17) || !oso_tm_arg(n+18,11,7))
        return origin;
    ++oso_enemy.reads;
    return target;
}

void *oso_axel_ref(void *actor,void *node,void *original)
{
    OsoTempleMovie *s=&oso_tm;
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor,*target;
    AI_tdstNodeInterpret *n;
    AI_tdstMind *hero;
    if (!actor || (actor!=s->controller && actor!=oso_enemy.actor) ||
        !ray || g_ucNRule!=1 || !original ||
        original!=HIE_fn_hGetSuperObjectObject(ray)) return original;
    if (actor==s->controller && s->site && s->phase==TM_NEAR &&
        s->seat>1 && s->frame==oso_tm_now() &&
        (node==s->gate+(s->from==9 ? 13 : 10) || node==s->gate+(s->from==9 ? 33 : 30)) &&
        oso_tm_ready(s) && oso_tm_cast(s,0) && oso_ly_rule(s->movie,1) &&
        oso_tm_visitor_gate(s) && oso_tm_visitor(s,oso_campaign_live(1)))
        return HIE_fn_hGetSuperObjectObject(s->visitor);
    /* B9 waits for I8 OR ground. A dead Ray can remain airborne forever.
     * Only the two predicates can follow a survivor, never the setters. */
    if ((target=oso_axel_target(actor)) && !(oso_campaign_live(1)&1u) &&
        (n=oso_clark_nodes(oso_ly_mind(actor,9,16,80,3,9),1,1)) &&
        (node==n+3 || node==n+6) && oso_tm_arg(n+1,1,1) && oso_tm_arg(n+2,1,68) &&
        oso_tm_ref(n+3,ray) && n[4].eType==28 &&
        (hero=oso_mine_movie_mind(target,46,0,0,115,523)) &&
        n[4].uParam.pComport==(AI_tdstComport *)(*hero->p_stIntelligence->p_p_stScriptAI)->p_stComport+7 &&
        oso_tm_arg(n+5,2,24) &&
        oso_tm_ref(n+6,ray) && oso_tm_arg(n+7,1,27) && oso_tm_arg(n+8,0,8))
        return HIE_fn_hGetSuperObjectObject(target);
    return original;
}

/* Only the post-call P84(d4) on the d12=1 path. FrozenWait(1) may split
 * the remainder of this rule across two frames. */
void oso_tm_active(void *actor,void *next,void *object)
{
    OsoTempleMovie *s=&oso_tm;
    if (s->phase==TM_NEAR && actor==s->controller && s->frame==oso_tm_now() &&
        (s->from==3 || s->interaction) && next==s->gate+(s->from==3 ? 167 : 70) &&
        oso_tm_cast(s,0) && oso_ly_rule(s->movie,1) && s->proxy->hFatherDyn==s->root &&
        (oso_std(s->proxy)->ucMiscFlags&GAM_C_Active) &&
        object==HIE_fn_hGetSuperObjectObject(s->proxy)) s->phase=TM_ACTIVE;
}

/* Water #37 I2r6 retires itself even if #36's request was denied. Stop
 * the completed I3 wait before Ray's first command. Leave the native
 * predecessor and I3 intact for the next scheduled distance poll. */
void *oso_tm_cancel_wait(void *actor,void *wait,void *next)
{
    OsoTempleMovie *s=&oso_tm;
    AI_tdstNodeInterpret *g=s->gate;
    if (s->phase!=TM_ACTIVE || s->token || s->site!=oso_temple_sites ||
        s->from!=3 || !s->proxy_idle || actor!=s->controller || !g ||
        wait!=g+186 || next!=g+188 || !s->frame || oso_tm_now()-s->frame!=1 ||
        oso_cut || oso_movie_actor || oso_scene_id() || oso_scene_destination ||
        !oso_tm_cast(s,0) || !oso_tm_ready(s) || !oso_tm_visitor_gate(s) ||
        oso_ly_mind(actor,9,120,4147,1,3)!=s->movie || !oso_ly_rule(s->movie,1) ||
        !oso_tm_arg(g+182,0,1) || !oso_tm_arg(g+183,1,56) ||
        !oso_tm_ref(g+184,s->ray) || !oso_tm_arg(g+185,0,8) ||
        !oso_tm_arg(g+186,5,0) || !oso_tm_arg(g+187,12,1) ||
        !oso_tm_arg(g+188,2,24) || !oso_tm_arg(g+189,11,3) || !oso_tm_arg(g+190,4,72) ||
        (oso_std(s->ray)->ulCustomBits&0x12000ul) || s->proxy->hFatherDyn!=s->root ||
        (oso_std(s->proxy)->ucMiscFlags&7)!=6 || oso_std(s->proxy)->ucHitPointsMax ||
        oso_tm_visitor(s,oso_campaign_survivors())) return NULL;
    s->phase=TM_WAIT;
    s->visitor=NULL;
    s->seat=s->owner=s->frame=0;
    s->lease=0;
    return s->proxy_object;
}

static int oso_tm_locked(OsoTempleMovie *s)
{
    return (oso_std(s->ray)->ulCustomBits&0x12000ul)==0x12000ul &&
           (oso_std(s->proxy)->ucMiscFlags&GAM_C_Active) && s->proxy->hFatherDyn==s->root;
}

static int oso_tm_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoTempleMovie *s=&oso_tm;
    const OsoTempleSite *p=oso_tm_site(r->level);
    AI_tdstMind *m;
    if (!p) return 0;
    if (r->reflex) return s->token && r->from==14 && actor==s->ray;
    if (r->actor!=p->id) return 0;
    if (count!=9 || r->family!=p->family || r->model!=p->model || r->event[0] ||
        r->group || r->destination[0] || !actor || actor!=oso_ly_find(p->id,p->family,p->model,p->thx) ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to))) return 1;
    if (!s->token && r->from==1) {
        oso_tm_reset();
        AI_tdstNodeInterpret *init;
        if ((r->to==3 || (p->id==111 && r->to==9)) && oso_ly_rule(m,4) &&
            (s->world=oso_credit_world()) && s->world==oso_temple_find(3,2,2) &&
            (s->global=oso_temple_mind(s->world)) &&
            (init=oso_tm_rule((*m->p_stIntelligence->p_p_stScriptAI)->p_stComport,4,4)) &&
            oso_tm_world_arg(init+8,s->world,42)) {
            s->world_object=HIE_fn_hGetSuperObjectObject(s->world);
            s->site=p; s->root=gp_stDynamicWorld; s->inactive=gp_stInactiveDynamicWorld;
            s->controller=actor; s->movie=m; s->ai=m->p_stIntelligence; s->from=r->to;
        }
        return 1;
    }
    if (s->site!=p || actor!=s->controller || m!=s->movie || s->phase<TM_ACTIVE ||
        !oso_tm_cast(s,0) || !oso_tm_ready(s)) return 1;
    if (!s->token) {
        if (s->phase!=TM_ACTIVE || r->from!=s->from || r->to!=4 || !oso_ly_rule(m,1) ||
            !s->frame || oso_tm_now()-s->frame>1 || !oso_tm_locked(s) ||
            !oso_tm_visitor(s,oso_campaign_survivors()) ||
            oso_cut || oso_movie_actor || oso_scene_id() || oso_scene_destination) return 1;
        oso_movie_actor=p->id;
        strcpy(r->event,"SCENE");
        oso_dispatch(r);
        if (!oso_cut || oso_cut!=oso_scene_id()) { oso_movie_actor=0; oso_tm_reset(); return 1; }
        /* Permanent storage, never the stack edge. Group zero, no credit. */
        oso_scene_destination=p->destination;
        s->token=oso_cut;
        s->phase=TM_PLAY;
    } else if (oso_tm_prompt() && s->phase==TM_PLAY && !s->skip && r->from==4 && r->to==8 &&
               oso_ly_rule(m,2) && s->approved && s->approved==oso_tm_now() && oso_tm_locked(s)) {
        s->skip=1;
        s->send=oso_tm_rule(s->table+7,2,5);
    } else if (oso_tm_prompt() && s->phase==TM_SENT && s->cleanup==1 && r->to==2 &&
               r->from==(s->skip ? 8u : 4u) && oso_ly_rule(m,s->skip ? 2 : 3) &&
               oso_ly_value(m,96,2520,eDsgVarType_Integer,104)) s->cleanup=2;
    else s->phase=TM_INVALID;
    return 1;
}

long oso_tm_button(void *actor,void *entry,void *next,long native)
{
    OsoTempleMovie *s=&oso_tm;
    const OsoTempleSite *p;
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (!actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=21) return native;
    if (s->phase==TM_NEAR && s->from==9 && actor==s->controller &&
        entry==IPT_g_hInputStructure.d_stEntryElementArray+21 && next==s->gate+10) {
        /* Don't combine a guest's approach with the main keyboard edge.
         * The seat pad reports 1 only on its own first applied down frame. */
        if (!oso_tm_ready(s) || !oso_tm_cast(s,0) || !oso_tm_visitor_gate(s) ||
            !oso_ly_rule(s->movie,1) || s->frame!=oso_tm_now() ||
            !oso_tm_visitor(s,oso_campaign_live(1))) return 0;
        if (s->seat>1)
            native=oso_bound_key(entry)==32u && oso_actor_key_state(s->seat,32u)==1;
        s->interaction=!!native;
        return native;
    }
    if (entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 || !oso_scene_id() ||
        !(p=oso_tm_site(g_stEngineStructure.szLevelName)) ||
        actor!=oso_ly_find(p->id,p->family,p->model,p->thx)) return native;
    if (oso_seat()) return 0;
    if (s->site!=p || actor!=s->controller || s->phase!=TM_PLAY || s->skip ||
        !oso_tm_prompt() || !oso_tm_cast(s,0) || !oso_tm_ready(s) || !oso_tm_locked(s) ||
        s->ai->p_stCurrentComport!=s->table+3 ||
        !(n=oso_clark_nodes(s->movie,2,6)) || n!=oso_tm_rule(s->table+3,2,6)) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        oso_clark_bit(1188)!=(i==106) || (i==8 && oso_clark_bit(p->key)!=1) ||
        !oso_campaign_page_vote(s->token)) return 0;
    s->approved=oso_tm_now();
    return 1; /* Native d119, timer and transition still decide. */
}

static int oso_tm_playing(OsoTempleMovie *s)
{
    return oso_tm_prompt() && oso_tm_cast(s,0) && oso_tm_ready(s) && oso_tm_locked(s) &&
           oso_ly_mind(s->controller,9,120,4147,s->skip ? 4 : s->from,s->skip ? 8 : 4) &&
           oso_clark_nodes(s->movie,s->skip ? 2 : 3,s->skip ? 5 : 6)==s->send &&
           oso_ly_value(s->movie,83,4128,eDsgVarType_0To255,s->skip ? 0 : s->site->count-1);
}

/* Only an actual TextAffiche result on the final plan. E104 can follow
 * E99 in the same interpreter pass, or the proxy can depart before I2. */
void oso_tm_event(void *actor,void *next,long value)
{
    OsoTempleMovie *s=&oso_tm;
    AI_tdstNodeInterpret *f;
    if (!s->token || s->phase>=TM_REQUEST || actor!=s->controller || (value!=99 && value!=104)) return;
    if (!oso_tm_playing(s)) { s->phase=TM_INVALID; return; }
    f=s->send+(s->skip ? 10 : next==s->send+35 ? 25 : 38);
    if (next==f+10 && oso_tm_arg(f,3,158) && oso_tm_arg(f+6,2,26) &&
        oso_tm_arg(f+7,11,s->skip ? 48 : 15) && oso_tm_arg(f+8,11,83)) {
        if (value==99 && s->phase==TM_PLAY) {
            s->frame=oso_tm_now(); s->phase=TM_EVENT; return;
        }
        if (value==104 && s->phase==TM_SENT && !s->cleanup && oso_tm_now()-s->frame<=1) {
            s->cleanup=1; return;
        }
    }
    s->phase=TM_INVALID;
}

static int oso_tm_proxy(OsoTempleMovie *s)
{
    const OsoTempleSite *p=s->site;
    return oso_tm_prompt() && oso_tm_cast(s,0) && oso_tm_ready(s) &&
           (s->cleanup==2 ? s->movie->p_stIntelligence->p_stCurrentComport==s->table+1 :
            !s->cleanup && s->movie->p_stIntelligence->p_stCurrentComport==s->table+(s->skip ? 7 : 3)) &&
           /* Helic #68 boots in I2 and enters its mailbox in I1.
            * Water and Plum boot in I1 and receive in I2. */
           oso_ly_mind(s->proxy,2,p->fields,p->bytes,p->id==66 ? 2 : 1,p->receive) &&
           oso_clark_nodes(s->receiver,1,p->receive==1 ? 2 : 1)==s->receive;
}

/* P6/F46 transport uses maximum HP. Plum's proxy I1 even initializes d0
 * to 99; a matching field alone is never evidence of receipt. */
void oso_tm_max(void *actor,void *next,void *object,unsigned value,int read)
{
#if defined(OSO_DIRECTOR_H) && defined(RAYMAN2_REGRESS)
    if (!read) oso_poloc_write(actor,next,object,value);
#endif
    OsoTempleMovie *s=&oso_tm;
    if (!s->token || s->phase<TM_EVENT || s->phase>TM_CLEAR) return;
    if (actor!=s->controller && actor!=s->proxy) {
        if (!read && object==s->proxy_object) s->phase=TM_INVALID;
        return;
    }
    if (s->phase==TM_EVENT && !read && value==99 && actor==s->controller &&
        s->frame==oso_tm_now() && oso_tm_playing(s) && next==s->send+(s->skip ? 785 : 813) &&
        oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,99) &&
        object==HIE_fn_hGetSuperObjectObject(s->proxy) && oso_std(s->proxy)->ucHitPointsMax==99) {
        s->phase=TM_SENT; return;
    }
    if (actor==s->proxy && oso_tm_proxy(s) && object==HIE_fn_hGetSuperObjectObject(s->proxy) &&
        oso_std(s->proxy)->ucHitPointsMax==value) {
        if (read && value==99 && s->phase==TM_SENT && next==s->receive+4 && oso_tm_now()-s->frame<=1) {
            s->phase=TM_READ; s->frame=oso_tm_now(); return;
        }
        if (!read && !value && s->phase==TM_READ && next==s->receive+12 && s->frame==oso_tm_now() &&
            oso_ly_value(s->receiver,s->site->slot,4*s->site->slot,eDsgVarType_Integer,99)) {
            s->phase=TM_CLEAR; return;
        }
    }
    s->phase=TM_INVALID;
}

static int oso_tm_target(const OsoTempleSite *p,const char *name)
{
    size_t n=strlen(p->destination);
    return name && !_strnicmp(name,p->destination,n) && (!name[n] || name[n]=='$');
}

/* Plum must execute P343 here, not inherit the same pair from an entry. */
void oso_tm_pair(void *actor,void *next)
{
    OsoTempleMovie *s=&oso_tm;
    if (s->phase!=TM_CLEAR || actor!=s->proxy || s->site->id!=111) return;
    if (s->paired || !oso_tm_proxy(s) || next!=s->receive+108 || s->frame!=oso_tm_now() ||
        g_stEngineStructure.ucPreviousLevel!=90 || g_stEngineStructure.ucExitIdToQuitPrevLevel!=1)
        s->phase=TM_INVALID;
    else s->paired=1;
}

/* Last veto, after existing script/life and online-save guards. Never
 * accept an alias, text handle or another caller on the protected route. */
int oso_tm_request(void *actor,void *next,int autosave,const char *literal,const char *resolved)
{
    OsoTempleMovie *s=&oso_tm;
    const OsoTempleSite *p=oso_tm_site(g_stEngineStructure.szLevelName);
    MS_tdxHandleToStandardGame st;
    const char *campaign;
    if (!p || oso_seat() || !(campaign=getenv("OSO_CAMPAIGN")) || strcmp(campaign,"1")) return 1;
    st=actor ? oso_std(actor) : NULL;
    if (!s->token && !oso_tm_target(p,resolved) && !oso_tm_target(p,literal) &&
        (!st || (st->otObjectPersonalType!=p->proxy-1 && st->otObjectPersonalType!=p->id-1))) return 1;
    if (s->site!=p || s->phase!=TM_CLEAR || actor!=s->proxy || s->frame!=oso_tm_now() ||
        autosave!=1 || !literal || literal!=resolved || strcmp(literal,p->destination) ||
        !oso_tm_proxy(s) || next!=s->receive+p->change+2 || s->receive[p->change].eType!=4 ||
        s->receive[p->change].uId.eProcedureId!=eProc_ChangeMap ||
        s->receive[p->change+1].eType!=20 || literal!=s->receive[p->change+1].uParam.szString ||
        oso_std(s->proxy)->ucHitPointsMax ||
        !oso_ly_value(s->receiver,p->slot,4*p->slot,eDsgVarType_Integer,99) ||
        (p->id==111 && (!s->paired || g_stEngineStructure.ucPreviousLevel!=90 ||
                       g_stEngineStructure.ucExitIdToQuitPrevLevel!=1))) return 0;
    s->phase=TM_REQUEST;
    return 1;
}

void oso_tm_return(void *actor)
{
    OsoTempleMovie *s=&oso_tm;
    if (s->phase!=TM_REQUEST) return;
    s->phase=actor==s->proxy && s->frame==oso_tm_now() && oso_tm_prompt() &&
             g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel &&
             oso_director_map_equal(g_stEngineStructure.szNextLevelName,s->site->destination)
             ? TM_ACCEPTED : TM_INVALID;
}

/* Before publication, after wipe priority. ModePlaying-only helpers cannot
 * read the final World. Re-resolve the registered live cells in exit mode. */
int oso_tm_departure(const char *name,int forced)
{
    OsoTempleMovie *s=&oso_tm;
    const OsoTempleSite *p=oso_tm_site(g_stEngineStructure.szLevelName);
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    unsigned mask,guardian;
    if (!s->token) return !p || !oso_tm_target(p,name);
    if (forced || !p || p!=s->site || s->phase!=TM_ACCEPTED || !oso_tm_prompt() ||
        !name || !oso_director_map_equal(name,p->destination) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel || !oso_tm_cast(s,0) ||
        (p->id==111 && (g_stEngineStructure.ucPreviousLevel!=90 ||
                       g_stEngineStructure.ucExitIdToQuitPrevLevel!=1)) ||
        !oso_world_cells(cells,1)) return 0;
    memcpy(&mask,cells[34]->p_vDataPointer,4);
    memcpy(&guardian,cells[36]->p_vDataPointer,4);
    return !(mask&(1u<<((p->mask-1)%32))) && (p->id!=37 || (guardian&0x20u));
}

/* Paired with the committed EXIT only. Wire tick, not local AI frame. */
static void oso_tm_trace(unsigned long tick)
{
    OsoTempleMovie *s=&oso_tm;
    const OsoTempleSite *p=s->site;
    if (s->phase==TM_ACCEPTED && oso_tm_prompt())
        fprintf(oso_trace,"TEMPLE_EXIT %lu %ld %ld %lu %u\n",tick,p->id,p->proxy,s->token,
                s->skip ? 20187u : p->first+p->count-1);
}
#endif
