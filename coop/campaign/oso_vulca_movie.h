/* PC Vulca_20, after the OLD_THX readers. Two independent I3s can
 * coexist. Neither the #65 choice nor a proxy's P86 belongs to these. */
#ifndef OSO_VULCA_MOVIE_H
#define OSO_VULCA_MOVIE_H

typedef struct {
    long id,proxy;
    const char *name,*dummy;
    unsigned key,first,plans,signal;
    float radius;
    uint32_t waypoint[4];
} OsoVulcaSite;

static const OsoVulcaSite oso_vulca_sites[]={
    {61,62,"MOM_OLD_THX","MOM_Ray_Vulca12",1119,20188,4,99,15.f,
     {0xc28b49f0,0x4328cd1d,0xc2176e36,0x41300000}},
    {70,71,"DS1_OLD_THX_fin_glisse","DS1_fin_glisse_rm",1118,20855,3,6,20.f,
     {0xc3942ada,0x4353ef26,0xc3f54e56,0x3f800000}}
};

enum { VM_WAIT, VM_NEAR, VM_ACTIVE, VM_PLAY, VM_SIGNAL, VM_SENT,
       VM_CLEAN, VM_I10, VM_R14, VM_CONTROL };
typedef struct {
    const OsoVulcaSite *site;
    HIE_tdstSuperObject *root,*inactive,*actor,*ray,*proxy,*partner,*speaker,*global;
    AI_tdstMind *movie,*hero;
    AI_tdstNodeInterpret *gate;
    void *wp;
    uint64_t lease;
    unsigned long owner,frame,token,approved;
    unsigned phase,playing;
} OsoVulcaMovie;
static OsoVulcaMovie oso_vulca[2],*oso_vulca_live;

static void oso_vulca_reset(void)
{
    memset(oso_vulca,0,sizeof oso_vulca);
    oso_vulca_live=NULL;
}

static unsigned long oso_vulca_prompt(void)
{
    OsoVulcaMovie *s=oso_vulca_live;
    return s && s->token && s->token==oso_cut && oso_cut==oso_scene_id() &&
           oso_movie_actor==s->site->id && !oso_cut_group && !oso_scene_destination ? oso_cut : 0;
}

static int oso_vulca_free(void)
{
    return !oso_vulca_live && !oso_cut && !oso_cut_group && !oso_movie_actor &&
           !oso_scene_id() && !oso_scene_destination && !oso_entry_actor && oso_clark_ready();
}

/* Resolve cached actors in this visit before reading any DSG. E96 can
 * hide Ray and E99 can retire #62; do not require a live proxy after P6. */
static int oso_vulca_bound(OsoVulcaMovie *s)
{
    const OsoVulcaSite *p=s->site;
    return p && s->root && s->root==gp_stDynamicWorld && s->inactive &&
           s->inactive==gp_stInactiveDynamicWorld && oso_visit_started && oso_director_host() &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Vulca_20") &&
           !g_stEngineStructure.g_hNextMainActor && !g_stEngineStructure.xDemoMode &&
           s->global && s->global==oso_credit_world() && s->global==oso_temple_find(3,2,2) &&
           !oso_world_preview.active &&
           s->actor && s->actor==oso_ly_find(p->id,19,24,p->name) &&
           s->movie && s->movie==oso_mine_movie_mind(s->actor,9,0,0,120,4147) &&
           s->ray && s->ray==oso_clark_ray() && s->ray==oso_mine_movie_find(1,0,0,0) &&
           s->hero && s->hero==oso_mine_movie_mind(s->ray,46,0,0,115,523) &&
           oso_ly_cast_link(s->movie,3,s->ray) &&
           oso_ly_value(s->movie,49,2384,eDsgVarType_Integer,p->key) &&
           oso_ly_value(s->movie,47,4139,eDsgVarType_0To255,0);
}

static int oso_vulca_plans(OsoVulcaMovie *s)
{
    AI_tdstMind *m=s->movie;
    const OsoVulcaSite *p=s->site;
    const tdstArray *skip=(const tdstArray *)oso_poloc_field(m,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    for (unsigned i=0;i<p->plans;i++) if (!oso_ly_text(m,15,120,i,p->first+i)) return 0;
    return oso_ly_value(m,14,4141,eDsgVarType_0To255,p->plans) &&
           (const char *)skip==m->p_stDsgMem->p_cDsgMemBuffer+2356 &&
           skip->eType==eDsgVarType_Text && skip->ucMaxSize==5 &&
           skip->d_ArrayElement[0].lValue==(long)(p->first+p->plans);
}

static int oso_vulca_cast(OsoVulcaMovie *s)
{
    const OsoVulcaSite *p=s->site;
    AI_tdstMind *m=s->movie;
    const tdstArray *cast;
    const char *initial,*live;
    void *expected[20]={0},*empty=NULL;
    if (!oso_vulca_bound(s) || !s->proxy || s->proxy!=oso_ly_find(p->proxy,20,25,p->dummy) ||
        !oso_ly_cast_link(m,4,s->proxy) || !s->partner ||
        !oso_clark_wp(m,1,88,s->wp) || !oso_clark_radius(m,6,108,p->radius) ||
        !oso_ly_value(m,11,4144,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,12,4143,eDsgVarType_Boolean,1) ||
        !oso_vulca_plans(s) ||
        !oso_ly_value(m,115,4113,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,119,4112,eDsgVarType_Boolean,0)) return 0;
    initial=m->p_stDsgMem->p_cDsgMemBufferInit;
    live=m->p_stDsgMem->p_cDsgMemBuffer;
    if (!initial || initial==live || memcmp(initial+88,&s->wp,sizeof s->wp) ||
        memcmp(s->wp,p->waypoint,sizeof p->waypoint)) return 0;
    if (p->id==61) {
        AI_tdstMind *speaker;
        if (s->partner!=oso_ly_find(63,21,26,"MOM_JanoC_Vulca12") ||
            !s->speaker || s->speaker!=oso_ly_find(66,19,27,"MOM_THX_BlaBla") ||
            !oso_ly_cast_link(m,5,s->speaker) ||
            !(speaker=oso_mine_movie_mind(s->speaker,3,0,0,15,1026)) ||
            !oso_ly_text(speaker,0,0,0,129)) return 0;
        expected[0]=s->proxy; expected[1]=s->partner;
    } else {
        if (s->partner!=oso_ly_find(72,22,29,"OLD_CamAnim_THX_Glisse") ||
            oso_poloc_field(m,5,eDsgVarType_Perso,sizeof empty)!=live+104 ||
            memcmp(live+104,&empty,sizeof empty)) return 0;
        expected[2]=s->partner;
    }
    cast=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+sizeof expected);
    return (const char *)cast==live && cast->eType==eDsgVarType_Perso && cast->ucMaxSize==20 &&
           !memcmp(cast->d_ArrayElement,expected,sizeof expected);
}

/* F17's actual origin and result. Leave the comparison, cadence, state
 * checks, proxy placement and possible one-frame FrozenWait to I3r1. */
void oso_vulca_range(void *actor,void *origin,void *wp,void *next,float distance)
{
    OsoVulcaMovie *s;
    AI_tdstNodeInterpret *n;
    const OsoVulcaSite *p;
    if (!actor || oso_vulca_live) return;
    s=actor==oso_vulca[0].actor ? oso_vulca : oso_vulca+1;
    if (actor!=s->actor || !(p=s->site)) return;
    s->phase=VM_WAIT;
    if (!(distance>=0 && distance<p->radius) || !oso_vulca_free() ||
        !origin || origin!=oso_player_actor(1) || !(oso_campaign_live(1)&1u) ||
        !(s->owner=oso_owner_id(0)) || !(s->lease=oso_actor_generation(1)) ||
        oso_clark_bit(p->key)<0) return;
    s->wp=wp; s->ray=origin;
    s->hero=oso_mine_movie_mind(s->ray,46,0,0,115,523);
    s->proxy=oso_ly_find(p->proxy,20,25,p->dummy);
    s->partner=p->id==61 ? oso_ly_find(63,21,26,"MOM_JanoC_Vulca12") :
                            oso_ly_find(72,22,29,"OLD_CamAnim_THX_Glisse");
    s->speaker=p->id==61 ? oso_ly_find(66,19,27,"MOM_THX_BlaBla") : NULL;
    if (!oso_vulca_cast(s) || s->movie!=oso_ly_mind(s->actor,9,120,4147,1,3) ||
        !(n=oso_clark_nodes(s->movie,1,1)) || next!=n+6 ||
        !oso_tm_arg(n+1,1,6) || !oso_tm_arg(n+2,2,24) || !oso_tm_arg(n+3,11,3) ||
        !oso_tm_arg(n+4,3,17) || !oso_tm_arg(n+5,11,1) || !oso_tm_arg(n+6,11,6) ||
        !oso_tm_arg(n+165,4,84) || !oso_tm_arg(n+166,11,4) || !oso_tm_ref(n+180,s->ray) ||
        !oso_tm_world_arg(n+265,s->global,21) || !oso_tm_arg(n+283,4,69) ||
        n[284].eType!=28 || n[284].uParam.pComport!=
            (AI_tdstComport *)(*s->movie->p_stIntelligence->p_p_stScriptAI)->p_stComport+3) return;
    s->gate=n;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    s->phase=VM_NEAR;
}

void oso_vulca_active(void *actor,void *next,void *object)
{
    OsoVulcaMovie *s=actor==oso_vulca[0].actor ? oso_vulca : oso_vulca+1;
    if (s->phase==VM_NEAR && actor==s->actor && next==s->gate+167 &&
        s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber && oso_vulca_cast(s) &&
        oso_clark_nodes(s->movie,1,1)==s->gate && object==HIE_fn_hGetSuperObjectObject(s->proxy) &&
        s->proxy->hFatherDyn==s->root && (oso_std(s->proxy)->ucMiscFlags&GAM_C_Active))
        s->phase=VM_ACTIVE;
}

static int oso_vulca_locked(OsoVulcaMovie *s)
{
    return (oso_std(s->ray)->ulCustomBits&0x12000ul)==0x12000ul;
}

/* Reserve Enter for this token. Only revalidate unanimity at an eligible
 * I4r2 poll. The engine still tests the original key or elapsed time. */
long oso_vulca_button(void *actor,void *entry,void *next,long native)
{
    OsoVulcaMovie *s=oso_vulca_live;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    unsigned i;
    if (!actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Vulca_20") ||
        !(st=oso_std((HIE_tdstSuperObject *)actor)) ||
        (st->otObjectPersonalType!=60 && st->otObjectPersonalType!=69) ||
        st->otObjectFamilyType!=19 || st->otObjectModelType!=24) return native;
    if (oso_seat()) return 0;
    if (!s && !oso_director_host()) return native;
    if (!oso_vulca_prompt() || actor!=s->actor || s->playing!=4 || s->phase!=VM_PLAY ||
        !oso_clark_ready() || !oso_campaign_survivors() || !oso_vulca_cast(s) ||
        !oso_vulca_locked(s) || s->movie!=oso_ly_mind(s->actor,9,120,4147,3,4) ||
        !(n=oso_clark_nodes(s->movie,2,6))) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        !oso_tm_world_arg(n+3,s->global,42) || !oso_tm_arg(n+5,12,1188) ||
        !oso_tm_world_arg(n+15,s->global,42) || !oso_tm_arg(n+17,11,49) ||
        !oso_tm_arg(n+18,11,11) || !oso_tm_arg(n+102,11,119) ||
        !oso_tm_arg(n+108,1,48) || !oso_tm_arg(n+109,11,93) || !oso_tm_arg(n+110,12,1000) ||
        oso_clark_bit(1188)!=(i==106)) return 0;
    if (i==8) {
        if (oso_clark_bit(s->site->key)!=1) return 0;
    } else {
        unsigned long then,now=GAM_g_ulAccumulatedTime;
        const char *time=oso_poloc_field(s->movie,93,eDsgVarType_Integer,sizeof then);
        if (time!=s->movie->p_stDsgMem->p_cDsgMemBuffer+2512) return 0;
        memcpy(&then,time,sizeof then);
        if ((now>=then ? now-then : then-now)<1000) return 0;
    }
    if (!oso_campaign_page_vote(s->token)) return 0;
    s->approved=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

static AI_tdstNodeInterpret *oso_vulca_final(OsoVulcaMovie *s)
{
    int skip=s->playing==8;
    if (!oso_vulca_prompt() || !oso_vulca_bound(s) || !oso_vulca_locked(s) ||
        s->movie!=oso_ly_mind(s->actor,9,120,4147,skip ? 4 : 3,s->playing) ||
        !oso_ly_value(s->movie,83,4128,eDsgVarType_0To255,skip ? 0 : s->site->plans-1) ||
        !oso_vulca_plans(s))
        return NULL;
    return oso_clark_nodes(s->movie,skip ? 2 : 3,skip ? 5 : 6);
}

/* Observe TextAffiche and the actual P6(d4,d96). The slide skip has
 * E2100 between 6 and 104. No synthetic signal or time-based release. */
void oso_vulca_event(void *actor,void *next,long value)
{
    OsoVulcaMovie *s=oso_vulca_live;
    AI_tdstNodeInterpret *n,*f;
    if (!s || actor!=s->actor || (value!=104 && value!=s->site->signal) ||
        !(n=oso_vulca_final(s))) return;
    f=n+(s->playing==8 ? 10 : next==n+35 ? 25 : 38);
    if (next!=f+10 || !oso_tm_arg(f,3,158) || !oso_tm_arg(f+6,2,26) ||
        !oso_tm_arg(f+7,11,s->playing==8 ? 48 : 15) || !oso_tm_arg(f+8,11,83)) return;
    if (value==s->site->signal && s->phase==VM_PLAY && oso_vulca_cast(s)) {
        s->phase=VM_SIGNAL;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    } else if (value==104 && s->phase==VM_SENT) {
        s->phase=VM_CLEAN;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    }
}

void oso_vulca_signal(void *actor,void *next,void *object,unsigned value)
{
    OsoVulcaMovie *s=oso_vulca_live;
    AI_tdstNodeInterpret *n;
    if (s && s->phase==VM_SIGNAL && actor==s->actor && value==s->site->signal &&
        s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber && (n=oso_vulca_final(s)) &&
        next==n+(s->playing==8 ? 785 : 813) && oso_vulca_cast(s) &&
        oso_tm_arg((AI_tdstNodeInterpret *)next-3,4,6) &&
        oso_tm_arg((AI_tdstNodeInterpret *)next-2,11,4) &&
        oso_tm_arg((AI_tdstNodeInterpret *)next-1,11,96) &&
        object==HIE_fn_hGetSuperObjectObject(s->proxy) && oso_std(s->proxy)->ucHitPointsMax==value &&
        oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,value)) s->phase=VM_SENT;
}

static int oso_vulca_released(OsoVulcaMovie *s,unsigned from,unsigned to,unsigned reflex)
{
    return s->hero==oso_mine_movie_mind(s->ray,46,from,to,115,523) && oso_reflex(s->ray,reflex) &&
           oso_ly_value(s->hero,8,28,eDsgVarType_Integer,0) &&
           (oso_std(s->ray)->ucMiscFlags&GAM_C_Active) && !(oso_std(s->ray)->ulCustomBits&0x12000ul);
}

static int oso_vulca_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoVulcaMovie *s=oso_vulca_live;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    AI_tdstMind *m;
    unsigned index;
    if (!oso_director_map_equal(r->level,"Vulca_20")) return 0;
    if (s && actor==s->ray && r->actor==1 && !r->family && !r->model &&
        s->frame==now && (s->phase==VM_CLEAN || s->phase==VM_I10) &&
        oso_vulca_prompt() && oso_vulca_bound(s) &&
        oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,104)) {
        if (s->phase==VM_CLEAN && !r->reflex && count==46 && r->to==10 &&
            s->hero==oso_mine_movie_mind(s->ray,46,r->from,10,115,523)) s->phase=VM_I10;
        else if (s->phase==VM_I10 && r->reflex && count==16 && r->to==14 &&
                 oso_reflex(s->ray,14)) s->phase=VM_R14;
    }
    if (s && r->reflex && r->from==14 && actor==g_stEngineStructure.g_hMainActor) {
        /* Fix I10 d8=0 calls the native material selector. Consume even
         * rejected returns so generic R14 cannot release this movie. */
        if (s->phase==VM_CONTROL && actor==s->ray && r->actor==1 && !r->family && !r->model &&
            count==16 && !r->group && !r->event[0] && !r->destination[0] &&
            oso_vulca_prompt() && oso_vulca_bound(s) &&
            s->movie==oso_mine_movie_mind(s->actor,9,s->playing,2,120,4147) &&
            ((r->to==4 && oso_vulca_released(s,10,2,4)) ||
             (r->to==15 && oso_vulca_released(s,10,39,15)))) {
            strcpy(r->event,"END_SCENE");
            oso_dispatch(r);
            if (!oso_cut) { oso_movie_actor=0; *s=(OsoVulcaMovie){0}; oso_vulca_live=NULL; }
        }
        return 1;
    }
    if (r->reflex || (r->actor!=61 && r->actor!=70)) return 0;
    index=r->actor==70;
    s=oso_vulca+index;
    if (!actor || r->family!=19 || r->model!=24 || count!=9 || r->event[0] || r->group ||
        r->destination[0] || actor!=oso_ly_find(r->actor,19,24,oso_vulca_sites[index].name) ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to))) return 1;
    if (!s->token && r->from==1) {
        *s=(OsoVulcaMovie){0};
        if (r->to==3 && oso_ly_rule(m,4) && oso_director_host()) {
            s->site=oso_vulca_sites+index; s->actor=actor; s->movie=m;
            s->root=gp_stDynamicWorld; s->inactive=gp_stInactiveDynamicWorld;
            s->global=oso_credit_world();
        }
        return 1;
    }
    if (s->actor!=actor || m!=s->movie || !oso_vulca_bound(s)) return 1;
    if (!s->token) {
        if (s->phase!=VM_ACTIVE || r->from!=3 || r->to!=4 || !oso_ly_rule(m,1) ||
            !s->frame || now-s->frame>1 || !oso_vulca_free() || !oso_vulca_cast(s) ||
            oso_tm_rule((AI_tdstComport *)m->p_stIntelligence->p_stPrevComport,1,1)!=s->gate ||
            !oso_vulca_locked(s) || s->ray!=oso_player_actor(1) || !(oso_campaign_survivors()&1u) ||
            s->owner!=oso_owner_id(0) || s->lease!=oso_actor_generation(1) ||
            !(oso_std(s->proxy)->ucMiscFlags&GAM_C_Active)) return 1;
        s->phase=VM_WAIT;
        oso_movie_actor=r->actor;
        strcpy(r->event,"SCENE");
        oso_dispatch(r);
        if (oso_cut && oso_cut==oso_scene_id()) {
            s->token=oso_cut; s->playing=4; s->phase=VM_PLAY; oso_vulca_live=s;
        } else oso_movie_actor=0;
    } else if (s==oso_vulca_live && oso_vulca_prompt() && r->from==s->playing) {
        if (s->phase==VM_PLAY && r->from==4 && r->to==8 && oso_ly_rule(m,2) &&
            s->approved && s->approved==now && oso_vulca_locked(s) && oso_vulca_cast(s))
            s->playing=8;
        else if (s->phase==VM_R14 && r->to==2 && now==s->frame && oso_ly_rule(m,s->playing==8 ? 2 : 3) &&
                 oso_ly_value(m,96,2520,eDsgVarType_Integer,104) &&
                 oso_ly_value(m,110,2608,eDsgVarType_Integer,1) && oso_vulca_released(s,0,10,14))
            s->phase=VM_CONTROL;
    }
    return 1;
}
#endif
