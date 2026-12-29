/* Ordinary PC OLD_THX. Specialized dialogue, choice and departure adapters
 * run first. Keep a controller only for this director occurrence. */
#ifndef OSO_SHARED_SKIP_H
#define OSO_SHARED_SKIP_H
static struct {
    void *actor;
    OsoRule start;
    unsigned long token,phase;
} oso_shared;

unsigned long oso_shared_prompt(void)
{
    return oso_cut && oso_cut==oso_shared.token && oso_cut_group==oso_shared.start.group &&
           (oso_cut_group || oso_movie_actor==oso_shared.start.actor) ? oso_cut : 0;
}

static int oso_reviewed_intro(const OsoRule *r)
{
    return (r->actor==30 && r->family==16 && r->model==20 && oso_director_map_equal(r->level,"Helic_30")) ||
           (r->actor==49 && r->family==20 && r->model==29 && oso_director_map_equal(r->level,"Learn_10")) ||
           (r->actor==32 && r->family==22 && r->model==29 && oso_director_map_equal(r->level,"Rodeo_10"));
}

static void oso_shared_open(void *actor,const OsoRule *r,unsigned long count)
{
    if (!actor || !oso_cut || r->reflex || count!=9 || oso_cut_group!=r->group ||
        oso_rescue_prompt() || oso_guide) return;
    if (r->group) {
        if (r->from!=1 || r->to!=6) return;
        if (strcmp(r->event,"SCENE") || !oso_reviewed_intro(r)) {
            if (strcmp(r->event,"SCENE_TO_EXIT") || !oso_director_map_equal(r->level,"Bast_09") ||
                r->actor!=19 || r->family!=14 || r->model!=17) return;
        }
    } else {
        /* Leave Learn's companion scenes with their own handlers. Jail's
         * World shortcut and the credits still need real keyboard input. */
        if (r->from!=6 || r->to!=4 || r->actor!=oso_movie_actor ||
            oso_director_map_equal(r->level,"Learn_10") ||
            oso_director_map_equal(r->level,"Jail_10") ||
            oso_director_map_equal(r->level,"Staff_10")) return;
    }
    oso_shared.actor=actor;
    oso_shared.start=*r;
    oso_shared.token=oso_cut;
    oso_shared.phase=r->to;
}

/* A reviewed intro starts before playback. The same I4r2 can enter I8
 * instead of I4r3 finishing normally. Require the actual 6->4->8->2
 * chain and its configured normal handback. Never end a SCENE_TO_EXIT. */
static int oso_shared_return(void *actor,const OsoRule *edge,unsigned long count)
{
    const OsoRule *r=&oso_shared.start;
    if (!oso_shared_prompt() || edge->reflex || edge->actor!=r->actor) return 0;
    /* A second object carrying the same ID must not fall through to the
     * ID-only normal END_SCENE rule or AUTO's generic departure test. */
    if (actor!=oso_shared.actor || edge->family!=r->family || edge->model!=r->model ||
        count!=9 || !oso_director_map_equal(edge->level,r->level)) return 1;
    if (!oso_shared.phase || edge->from!=oso_shared.phase) { oso_shared.phase=0; return 0; }
    if ((edge->from==6 && edge->to==4) || (edge->from==4 && edge->to==8)) {
        oso_shared.phase=edge->to;
        /* Automatic movies otherwise release on any departure from I4.
         * I8 still runs the alternate track. Keep the hero handback and
         * teardown paths active while the controller finishes it. */
        return !r->group && edge->to==8;
    }
    oso_shared.phase=0;
    if (edge->from==8 && edge->to==2 && !oso_scene_destination) {
        OsoRule normal=*edge;
        /* An explicit alternative in a custom rule file takes precedence. */
        for (int i=0;i<oso_count;++i) if (oso_same_edge(edge,oso_rules+i)) return 0;
        if (!r->group) {
            strcpy(normal.event,"END_SCENE");
            oso_dispatch(&normal);
            if (!oso_cut) oso_movie_actor=0;
            return 1;
        }
        normal.from=4;
        for (int i=0;i<oso_count;++i) {
            const OsoRule *end=oso_rules+i;
            if (end->group==r->group && !strcmp(end->event,"END_SCENE") && oso_same_edge(&normal,end)) {
                oso_dispatch(end);
                return 1;
            }
        }
    }
    return 0;
}

#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_SHARED_FIXTURE)
long oso_shared_button(void *actor,void *entry,void *next,long native)
{
    extern int oso_campaign_controller_vote(unsigned long,int);
    unsigned long token=oso_shared_prompt();
    const OsoRule *r=&oso_shared.start;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    const char *field;
    unsigned long then,now=GAM_g_ulAccumulatedTime;
    unsigned i,key;
    int eligible;
#ifdef OSO_B115_GUEST
    native=oso_b115_button(actor,entry,next,native);
#endif
#if defined(OSO_CONTACT_GUEST) && defined(OSO_BAST_PLAYBACK) && OSO_BAST_PLAYBACK == 1
    if (!token) {
        extern long oso_bast_button(void *,void *,void *,long);
        return oso_bast_button(actor,entry,next,native);
    }
#endif
    if (!token || actor!=oso_shared.actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20) return native;
    if (oso_shared.phase!=4 || !oso_director_host() || oso_scene_id()!=token ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,r->level) ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_reconnecting() ||
        oso_life_wiped() || actor!=oso_mine_movie_find(r->actor,r->family,r->model,1) ||
        !(m=oso_ly_mind(actor,9,120,4147,6,4)) || !(n=oso_clark_nodes(m,2,6))) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        oso_clark_bit(1188)!=(i==106)) return 0;
    if (i==8) {
        field=oso_poloc_field(m,49,eDsgVarType_Integer,sizeof key);
        if (field!=m->p_stDsgMem->p_cDsgMemBuffer+2384 ||
            !oso_tm_arg(n+17,11,49) || !oso_tm_arg(n+18,11,11)) return 0;
        memcpy(&key,field,sizeof key);
        eligible=key && key<=1440 && oso_clark_bit(key)==1 &&
                 oso_ly_value(m,11,4144,eDsgVarType_Boolean,1);
    } else {
        /* JustPressed precedes the script's C48 elapsed-time test.
         * A key held from an earlier frame is no longer JustPressed. */
        field=oso_poloc_field(m,93,eDsgVarType_Integer,sizeof then);
        if (field!=m->p_stDsgMem->p_cDsgMemBuffer+2512 ||
            !oso_ly_value(m,119,4112,eDsgVarType_Boolean,0) ||
            !oso_tm_arg(n+108,1,48) || !oso_tm_arg(n+109,11,93) || !oso_tm_arg(n+110,12,1000)) return 0;
        memcpy(&then,field,sizeof then);
        if ((now>=then ? now-then : then-now)<1000) return 0;
        eligible=1;
    }
    return oso_campaign_controller_vote(token,eligible);
}
#endif
#endif
