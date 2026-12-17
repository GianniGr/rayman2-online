/* Mounted Spielberg, PC Rodeo_60. The finish ticket owns the native chain;
 * the director adds a group-zero lock, never an encounter or an award. */
#ifndef OSO_RODEO_MOVIE_H
#define OSO_RODEO_MOVIE_H

static const char oso_rodeo_target[]="raycap";
static struct {
    HIE_tdstSuperObject *controller,*inactive;
    unsigned long token,call,approval;
    unsigned request,accepted;
} oso_rodeo;

static void oso_rodeo_reset(void) { memset(&oso_rodeo,0,sizeof oso_rodeo); }

/* Keep generic keyboard bursts reserved even during pause or after a veto.
 * The transport must separately prove liveness at every protected operation. */
static unsigned long oso_rodeo_prompt(void)
{
    return oso_rodeo.token && oso_cut==oso_rodeo.token && oso_scene_id()==oso_cut &&
           oso_movie_actor==62 && !oso_cut_group && oso_scene_destination==oso_rodeo_target
           ? oso_cut : 0;
}

static int oso_rodeo_control(const OsoFinish *s)
{
    if (s!=&oso_finish || s->map!=62 || oso_outer || oso_entry_actor || oso_final_group ||
        oso_kind || oso_stage!=OSO_ENCOUNTER_IDLE) return 0;
    if (s->phase<MF_MOVIE)
        return !oso_rodeo.token && !oso_cut && !oso_movie_actor && !oso_scene_destination &&
               !oso_scene_active() && !oso_control_sequence();
    return s->hidden && s->controller==oso_rodeo.controller && s->controller==oso_finish_controller &&
           s->proxy==oso_finish_proxy && oso_rodeo_prompt() &&
           gp_stInactiveDynamicWorld==oso_rodeo.inactive && oso_scene_active() &&
           oso_control_sequence()==-1;
}

/* #61 moves its linked #62 in the E1 branch. Validate the reciprocal
 * reference as well as the sender's d7 and the initial I2 reactivation link. */
static int oso_rodeo_links(OsoFinish *s)
{
    static const unsigned back[][3]={{3,12,9}},retire[][3]={{14,496,9}};
    AI_tdstDsgMem *p=oso_finish_mind(s->proxy)->p_stDsgMem;
    AI_tdstDsgMem *m=oso_finish_mind(s->controller)->p_stDsgMem;
    return oso_finish_layout(p,9,36,back,1) && oso_finish_layout(m,50,1549,retire,1) &&
           !memcmp(p->p_cDsgMemBufferInit+12,&s->controller,sizeof s->controller) &&
           !memcmp(p->p_cDsgMemBuffer+12,&s->controller,sizeof s->controller) &&
           !memcmp(m->p_cDsgMemBufferInit+496,&s->shell,sizeof s->shell) &&
           (s->cleanup || !memcmp(m->p_cDsgMemBuffer+496,&s->shell,sizeof s->shell));
}

/* d10=0 closes the normal branch even on a revisit. The alternate branch
 * requires World[1188], !d49 and C48(d44,500). Check the installed operands,
 * not just an Enter handle on some rule of the same model. */
static int oso_rodeo_script(OsoFinish *s)
{
    static const unsigned schema[][3]={{10,1547,0},{12,1545,2},{44,596,5},{49,1532,0}};
    static const OsoFinishNode gate[]={
        {0,1,1},{3,2,248},{2,3,12},{23,4,3},{11,4,42},{12,3,1188},{0,1,8},
        {0,2,0},{1,3,0},{1,4,45},{14,5,20},{1,4,48},{11,5,44},{12,5,500},
        {0,2,8},{0,3,0},{1,4,0},{11,5,10},{3,5,248},{2,6,12},{23,7,3},{11,7,42},
        {11,6,18},{0,3,8},
        {0,1,9},{0,2,1},{11,3,49},{0,2,8},{0,3,0},{1,4,0},{1,5,45},{14,6,20},
        {1,5,48},{11,6,44},{12,6,500},{0,3,8}
    };
    AI_tdstDsgMem *mem=oso_finish_mind(s->controller)->p_stDsgMem;
    const char *b=mem->p_cDsgMemBuffer,*init=mem->p_cDsgMemBufferInit;
    unsigned i;
    if (!oso_rodeo_links(s) || !oso_finish_layout(mem,50,1549,schema,4) || b==init ||
        b[1545]!=2 || init[1545]!=2 || init[1547] || init[1532] ||
        !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=20) return 0;
    for (i=0;i<sizeof gate/sizeof *gate;i++) {
        AI_tdstNodeInterpret *at=s->nodes[MF_SKIP]+(i<24 ? i : i+41);
        const OsoFinishNode *spec=gate+i;
        if (at->eType!=spec->type || at->ucDepth!=spec->depth) return 0;
        if (spec->type==23) {
            if (at->uParam.p_stEngObjValue!=oso_finish_object(s->world)) return 0;
        } else if (spec->type==14) {
            if (at->uId.hInputAction!=IPT_g_hInputStructure.d_stEntryElementArray+20) return 0;
        } else if (at->uParam.lValue!=spec->arg) return 0;
    }
    return 1;
}

static int oso_rodeo_locked(OsoFinish *s)
{
    return (oso_std(s->shell)->ulCustomBits&0x12000ul)==0x12000ul;
}

long oso_rodeo_button(void *actor,void *entry,void *next,long native)
{
    OsoFinish *s=&oso_finish;
    MS_tdxHandleToStandardGame st;
    const char *b;
    unsigned long now=GAM_g_ulAccumulatedTime,then;
    if (!actor || !entry || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_60") ||
        !IPT_g_hInputStructure.d_stEntryElementArray || IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        !(st=oso_std(actor)) || st->otObjectPersonalType!=61 ||
        st->otObjectFamilyType!=22 || st->otObjectModelType!=29) return native;
    if (oso_seat()) return 0;
    if (oso_finish_scope()!=62) return native;
    if (actor!=s->controller || s->phase!=MF_MOVIE || !oso_rodeo_prompt() ||
        next!=s->nodes[MF_SKIP]+73 || oso_rodeo.approval==oso_finish_now() ||
        !oso_finish_live(s,0,0) || !oso_finish_at(s,MF_SKIP,3) ||
        !oso_rodeo_locked(s) || !oso_rodeo_script(s) || oso_clark_bit(1188)!=1) return 0;
    b=oso_finish_mind(s->controller)->p_stDsgMem->p_cDsgMemBuffer;
    then=oso_finish_u32(b+596);
    if (b[1547] || b[1532] || (now>=then ? now-then : then-now)<500 ||
        oso_direct_connection(s->seat)!=s->connection || !oso_campaign_page_vote(oso_rodeo.token)) return 0;
    oso_rodeo.approval=oso_finish_now();
    return 1;
}

/* Before native P69. The approval is not a transition: require the actual
 * branch's call cursor and then the successful change in this traversal. */
void oso_rodeo_change(void *actor,void *next)
{
    OsoFinish *s=&oso_finish;
    if (!actor || actor!=s->controller || s->map!=62) return;
    oso_rodeo.call=0;
    if (s->phase==MF_OFF && next==s->nodes[MF_WP]+142 && oso_finish_at(s,MF_WP,1) &&
        s->frame==oso_finish_now() && oso_finish_live(s,0,1) && oso_rodeo_locked(s) &&
        oso_rodeo_script(s)) oso_rodeo.call=oso_finish_now();
    if (s->phase==MF_MOVIE && oso_rodeo.approval && oso_rodeo.approval==oso_finish_now() &&
        next==s->nodes[MF_SKIP]+118 && oso_finish_at(s,MF_SKIP,3) && oso_finish_live(s,0,1) &&
        oso_rodeo_locked(s) && oso_rodeo_script(s) && oso_clark_bit(1188)==1 &&
        !oso_finish_mind(s->controller)->p_stDsgMem->p_cDsgMemBuffer[1536])
        oso_rodeo.call=oso_finish_now();
}

static int oso_rodeo_approved(void)
{
    return oso_rodeo_prompt() && oso_rodeo.call && oso_rodeo.call==oso_finish_now() &&
           oso_rodeo.approval==oso_rodeo.call;
}

/* After EDGE logging and oso_finish_edge. Only a verified MF_OFF -> MF_MOVIE
 * may dispatch. Consume #62 cleanup and skip before generic I4 handback. */
static int oso_rodeo_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoFinish *s=&oso_finish;
    char family[16],model[16];
    if (r->actor!=62 || !oso_director_map_equal(r->level,"Rodeo_60")) return 0;
    if (r->reflex || r->from!=3 || r->to!=4 || s->phase!=MF_MOVIE) return 1;
    oso_type_label(family,r->family,0);
    oso_type_label(model,r->model,1);
    if (actor!=s->controller || count!=6 || r->family!=22 || r->model!=29 ||
        strcmp(family,"Gen_Cinematique") || strcmp(model,"THX_Spielberg") ||
        r->group || r->event[0] || r->destination[0] || s->map!=62 || !s->hidden ||
        !s->frame || oso_rodeo.call!=s->frame || s->frame!=oso_finish_now() ||
        !gp_stInactiveDynamicWorld || oso_rodeo.token || oso_cut || oso_movie_actor ||
        oso_scene_destination || oso_scene_id() || oso_control_sequence()) goto invalid;
    oso_movie_actor=62;
    strcpy(r->event,"SCENE");
    oso_dispatch(r);
    if (!oso_cut) { oso_movie_actor=0; goto invalid; }
    oso_scene_destination=oso_rodeo_target;
    oso_rodeo.token=oso_cut;
    oso_rodeo.controller=actor;
    oso_rodeo.inactive=gp_stInactiveDynamicWorld;
    oso_rodeo.call=0;
    return 1;
invalid:
    oso_finish_reject();
    return 1;
}

static int oso_rodeo_raycap(const char *name)
{
    return name && !_strnicmp(name,"raycap",6) && (!name[6] || name[6]=='$');
}

/* A third writer cannot substitute the same 99 between the sender's P6
 * and the receiver's F46, or replace its cleared mailbox before dispatch. */
void oso_rodeo_interference(void *object)
{
    OsoFinish *s=&oso_finish;
    if (s->map==62 && !s->skip && s->phase>=MF_EVENT && s->phase<MF_SPENT &&
        object==oso_finish_object(s->proxy)) oso_finish_reject();
}

/* Consume the mounted validator's one-call proof AFTER the other guards
 * and online-save lock. Inspect exactly what GAM will receive. */
int oso_rodeo_request(void *actor,void *next,int autosave,const char *literal,long text,
                      const char *destination)
{
    OsoFinish *s=&oso_finish;
    if (!oso_rodeo.token && (oso_finish_scope()!=62 ||
        (!oso_rodeo_raycap(destination) && !oso_rodeo_raycap(literal)))) return 1;
    if (s->phase!=MF_REQUEST || !oso_rodeo_prompt() || oso_rodeo.request ||
        !autosave || !destination || !oso_director_map_equal(destination,oso_rodeo_target) ||
        !oso_finish_dispatch(s,actor) || !oso_rodeo_links(s) ||
        (s->skip ? literal || text!=20574 || next!=s->nodes[MF_TEXT]+258 :
         !literal || literal!=destination || literal!=s->nodes[MF_RECEIVE][104].uParam.szString ||
         next!=s->nodes[MF_RECEIVE]+105 || oso_std(s->proxy)->ucHitPointsMax))
        return oso_finish_reject();
    s->phase=MF_SPENT;
    oso_rodeo.request=1;
    return 1;
}

void oso_rodeo_return(void *actor)
{
    OsoFinish *s=&oso_finish;
    if (!oso_rodeo.request || oso_rodeo.accepted) return;
    oso_rodeo.request=0;
    oso_rodeo.accepted=actor==(s->skip ? s->controller : s->proxy) &&
        oso_finish_now()==s->frame && oso_rodeo_prompt() && oso_finish_pair_ok(s) &&
        g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel &&
        oso_director_map_equal(g_stEngineStructure.szNextLevelName,oso_rodeo_target);
}

/* ModeChangeLevel may already have reinitialized AI or run E104. Do not
 * dereference retired actors. Revalidate the session and pilot at publication. */
int oso_rodeo_departure(const char *name,int forced)
{
    OsoFinish *s=&oso_finish;
    unsigned i=s->seat-1;
    if (!oso_rodeo.token) return oso_finish_scope()!=62 || !oso_rodeo_raycap(name);
    return !forced && oso_rodeo.accepted && oso_finish_scope()==62 && oso_visit_started &&
        oso_rodeo_control(s) && s->frame==oso_finish_now() && oso_finish_pair_ok(s) &&
        s->root==gp_stDynamicWorld && g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel &&
        name && oso_director_map_equal(name,oso_rodeo_target) &&
        oso_director_map_equal(g_stEngineStructure.szNextLevelName,oso_rodeo_target) &&
        !g_stEngineStructure.g_hNextMainActor && s->shell==oso_shell_vehicle() &&
        i<4 && (oso_campaign_survivors()&(1u<<i)) && s->pilot==oso_player_actor(s->seat) &&
        s->lease==oso_actor_generation(s->seat) && s->owner==oso_owner_id(i) &&
        s->session==oso_ride.session && s->revision==oso_ride.revision &&
        s->seat==oso_ride.pilot && !oso_ride.crash && !oso_ride.boarding &&
        !(oso_ride.vacant&(1u<<i)) && s->lease==oso_ride.lease[i] &&
        s->owner==oso_ride.owner[i] && s->connection==oso_ride.generation[i] &&
        s->connection==oso_direct_connection(s->seat);
}

static void oso_rodeo_trace(unsigned long tick)
{
    if (oso_rodeo.accepted && oso_rodeo_prompt())
        fprintf(oso_trace,"RODEO_EXIT %lu %u %lu %u %u\n",tick,oso_finish.skip ? 62u : 61u,
                oso_rodeo.token,oso_finish.skip ? 20123u : 20125u,oso_finish.seat);
}
#endif
