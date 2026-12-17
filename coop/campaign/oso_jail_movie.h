/* PC Jail_20. Include in the director after the Mine and Clark readers.
 * The tube belongs to fixed Ray. Neither the grille nor a clone in range
 * starts a scene; only the native waypoint rule can enter playback. */
#ifndef OSO_JAIL_MOVIE_H
#define OSO_JAIL_MOVIE_H

typedef struct {
    HIE_tdstSuperObject *root,*inactive,*actor,*ray,*proxy,*receiver;
    AI_tdstMind *movie,*level;
    void *waypoint;
    unsigned long owner,token;
    uint64_t lease;
    unsigned from;
    OsoRule start; /* oso_dispatch borrows destination until map teardown */
} OsoJailMovie;
static OsoJailMovie oso_jail;

static void oso_jail_reset(void)
{
    oso_jail=(OsoJailMovie){0};
}

/* Reserve Enter even during I8 and any E104 handback. In particular a
 * first-play vote must not spill onto the general keyboard or Learn_10. */
static unsigned long oso_jail_prompt(void)
{
    return oso_jail.token && oso_cut==oso_jail.token && oso_scene_id()==oso_cut &&
           oso_movie_actor==18 && !oso_cut_group &&
           oso_scene_destination==oso_jail.start.destination ? oso_cut : 0;
}

static int oso_jail_bound(void)
{
    return oso_jail.root && oso_jail.root==gp_stDynamicWorld &&
           oso_jail.inactive && oso_jail.inactive==gp_stInactiveDynamicWorld &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Jail_20");
}

static int oso_jail_cast(void)
{
    OsoJailMovie *s=&oso_jail;
    AI_tdstMind *m=s->movie;
    const tdstArray *partners;
    HIE_tdstSuperObject *cast[3];
    if (!oso_jail_bound() || !s->actor || s->actor!=oso_ly_find(18,13,14,"SUN_THX_Tuyo_Fin") ||
        !m || m!=oso_ly_mind(s->actor,9,120,4147,s->from,4) ||
        !s->ray || s->ray!=oso_clark_ray() || (oso_std(s->ray)->ulCustomBits&0x12000ul)!=0x12000ul ||
        !s->proxy || s->proxy!=oso_ly_find(22,16,19,"SUN_RayDummy_Intro_Tuyo") ||
        !s->receiver || s->receiver!=oso_ly_find(13,2,12,"World") ||
        !s->level || s->level!=oso_ly_mind(s->receiver,3,1,1,3,2) ||
        !oso_ly_cast_link(m,3,s->ray) || !oso_ly_cast_link(m,4,s->proxy) ||
        !oso_clark_wp(m,1,88,s->waypoint) || !oso_clark_wp(m,112,2616,s->waypoint) ||
        !oso_clark_radius(m,6,108,6.0f) ||
        !oso_ly_value(m,12,4143,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,7) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1090) ||
        !oso_ly_value(m,115,4113,eDsgVarType_Boolean,1)) return 0;
    cast[0]=oso_ly_find(20,12,13,"SUN_Glob_Cine_Tuyo");
    cast[1]=oso_ly_find(19,15,17,"SUN_CamAnim_THX_Tuyo");
    cast[2]=s->receiver;
    partners=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+sizeof cast);
    if (!cast[0] || !cast[1] || (const char *)partners!=m->p_stDsgMem->p_cDsgMemBuffer ||
        partners->eType!=eDsgVarType_Perso || partners->ucMaxSize!=20 ||
        memcmp(partners->d_ArrayElement,cast,sizeof cast)) return 0;
    for (int i=0;i<7;i++) if (!oso_ly_text(m,15,120,i,20032+i)) return 0;
    return 1;
}

static int oso_jail_edge(void *actor,const OsoRule *r,unsigned long count)
{
    OsoJailMovie *s=&oso_jail;
    AI_tdstMind *m;
    const char *field;
    if (r->reflex || r->actor!=18 || !oso_director_map_equal(r->level,"Jail_20")) return 0;
    /* No controller edge (including I4->8, I8->2) releases this token.
     * The destination also excludes the generic hero-reflex release. */
    if (s->token) return 1;
    if (r->from==1) oso_jail_reset();
    if (!actor || r->family!=13 || r->model!=14 || count!=9 || r->group || r->event[0] ||
        r->destination[0] || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Jail_20") ||
        !oso_clark_free() || oso_scene_destination || actor!=oso_ly_find(18,13,14,"SUN_THX_Tuyo_Fin") ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to))) return 1;
    if (r->from==1 && (r->to==3 || r->to==9) && oso_ly_rule(m,4) &&
        (field=oso_poloc_field(m,1,eDsgVarType_WayPoint,sizeof s->waypoint))) {
        s->root=gp_stDynamicWorld;
        s->inactive=gp_stInactiveDynamicWorld;
        s->actor=actor;
        s->movie=m;
        s->from=r->to;
        s->ray=oso_clark_ray();
        s->owner=oso_owner_id(0);
        s->lease=oso_actor_generation(1);
        /* I1 runs only once and can fall inside P1's reconnect hold.
         * I3/I9 still require this exact lease back in live play. */
        if (!s->lease) s->lease=oso_reserved_main_generation(s->ray);
        memcpy(&s->waypoint,field,sizeof s->waypoint);
        return 1;
    }
    if (actor!=s->actor || m!=s->movie || r->from!=s->from || r->to!=4 ||
        !oso_ly_rule(m,1) || !oso_jail_bound() || oso_clark_bit(1090)!=(s->from==9) ||
        !s->owner || s->owner!=oso_owner_id(0) || !s->lease || s->lease!=oso_actor_generation(1) ||
        s->ray!=oso_player_actor(1) || !(oso_campaign_live(1)&1u) ||
        !oso_reflex(s->ray,15) || !oso_mine_movie_mind(s->ray,46,0,39,115,523)) return 1;
    s->proxy=oso_ly_find(22,16,19,"SUN_RayDummy_Intro_Tuyo");
    s->receiver=oso_ly_find(13,2,12,"World");
    if (!s->receiver || !(s->level=oso_ly_mind(s->receiver,3,1,1,3,2)) || !oso_jail_cast()) return 1;
    /* I3r1 uses If4; I9r1 also requires Ray's own JustPressed(21).
     * The interpreter has already tested distance, HP and taken the lock.
     * Only the proxy has moved at this point. */
    if (!(fn_xDistanceBetweenPersoAndWP(s->ray,s->waypoint)<6.0f)) return 1;
    s->start=*r;
    strcpy(s->start.event,"SCENE");
    strcpy(s->start.destination,"learn_10");
    oso_movie_actor=18;
    oso_dispatch(&s->start);
    if (oso_cut && oso_cut==oso_scene_id()) s->token=oso_cut;
    else { oso_movie_actor=0; oso_jail_reset(); }
    return 1;
}

/* I4r2. A vote supplies only JustPressed(20), never the script's progress
 * check or elapsed-time result. Don't log an application at a closed gate. */
long oso_jail_button(void *actor,void *entry,void *next,long native)
{
    OsoJailMovie *s=&oso_jail;
    AI_tdstNodeInterpret *n;
    const tdstArray *plan;
    unsigned i;
    if (!entry || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Jail_20") ||
        !IPT_g_hInputStructure.d_stEntryElementArray || IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        !oso_ski_fixed(actor,18,13,14)) return native;
    if (oso_seat()) return 0;
    if (!s->token && !oso_director_host()) return native;
    if (actor!=s->actor || !oso_jail_prompt() || !oso_clark_ready() || !oso_campaign_survivors() ||
        !oso_jail_cast() || !(n=oso_clark_nodes(s->movie,2,6))) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        oso_clark_bit(1188)!=(i==106)) return 0;
    plan=(const tdstArray *)oso_poloc_field(s->movie,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    if ((const char *)plan!=s->movie->p_stDsgMem->p_cDsgMemBuffer+2356 ||
        plan->eType!=eDsgVarType_Text || plan->ucMaxSize!=5 || plan->d_ArrayElement[0].lValue!=20039)
        return 0;
    if (i==8) {
        if (oso_clark_bit(1090)!=1 || !oso_ly_value(s->movie,11,4144,eDsgVarType_Boolean,1)) return 0;
    } else {
        unsigned long then,now=GAM_g_ulAccumulatedTime;
        const char *time=oso_poloc_field(s->movie,93,eDsgVarType_Integer,sizeof then);
        if (!oso_ly_value(s->movie,119,4112,eDsgVarType_Boolean,0) ||
            time!=s->movie->p_stDsgMem->p_cDsgMemBuffer+2512) return 0;
        memcpy(&then,time,sizeof then);
        if ((now>=then ? now-then : then-now)<1000) return 0;
    }
    return oso_campaign_page_vote(s->token);
}

/* Additional veto only during this exact departure. Both 20038 and 20039
 * address partner 3 with signal 2. Leveljail_20 also accepts command 99.
 * Its I2r1 saves the command in d0 BEFORE clearing the signal. Don't gate
 * travel on the original voter still being present, or #18 still in I4. */
static int oso_jail_request(void *actor,void *next,int autosave,const char *literal)
{
    OsoJailMovie *s=&oso_jail;
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (!s->token || oso_seat() || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Jail_20"))
        return 1;
    if (!oso_director_host() || !oso_jail_prompt() || !oso_jail_bound() || actor!=s->receiver ||
        actor!=oso_ly_find(13,2,12,"World") || !autosave || !literal || strcmp(literal,"learn_10") ||
        s->level!=oso_ly_mind(s->receiver,3,1,1,3,2) || !(n=oso_clark_nodes(s->level,1,2))) return 0;
    i=next==n+35 ? 33 : 41;
    return next==n+i+2 && n[i].eType==E_ti_Procedure && n[i].uId.eProcedureId==eProc_ChangeMap &&
           n[i+1].eType==E_ti_String && n[i+1].uParam.szString==literal &&
           oso_ly_value(s->level,0,0,eDsgVarType_0To255,i==33 ? 2 : 99);
}

#endif
