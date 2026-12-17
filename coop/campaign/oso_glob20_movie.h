/* GLob_20 PC, THX_Spielberg. The visitor supplies only I3's two predicates.
 * The native cast, camera, fixed Ray, quest and return script stay local. */
#ifndef OSO_GLOB20_MOVIE_H
#define OSO_GLOB20_MOVIE_H
#include "oso_movie_audience.h"

enum { G20_WAIT, G20_RANGE, G20_NEAR, G20_FLOOR, G20_PROXY, G20_PLAY,
       G20_99, G20_SENT, G20_104, G20_I10, G20_I2, G20_TAIL };
typedef struct {
    HIE_tdstSuperObject *root,*inactive,*world,*actor,*ray,*proxy,*speaker,*visitor;
    HIE_tdstSuperObject *cast[3],*boat,*glob,*guard;
    AI_tdstMind *movie,*hero,*reader,*receiver;
    AI_tdstNodeInterpret *gate;
    void *wp;
    unsigned long frame,token,approved,owner[4],connection[4];
    uint64_t lease[4];
    unsigned phase,mask,seat,track,control,landing;
} OsoGlob20;
static OsoGlob20 oso_g20;
static struct {
    unsigned long epoch,tick,scene,start,used_epoch,used_scene;
} oso_g20_view;

extern int oso_g20_supported(void *);
static void oso_g20_reset(void)
{
    memset(&oso_g20,0,sizeof oso_g20);
    memset(&oso_g20_view,0,sizeof oso_g20_view);
}

static unsigned long oso_g20_prompt(void)
{
    return oso_g20.token && oso_cut==oso_g20.token && oso_cut==oso_scene_id() &&
           oso_movie_actor==63 && !oso_cut_group && !oso_scene_destination ? oso_cut : 0;
}

static int oso_g20_connections(unsigned long *voters)
{
    OsoGlob20 *s=&oso_g20;
    return oso_movie_connections(s->ray,s->token,&s->mask,s->owner,s->lease,s->connection,voters);
}

static int oso_g20_free(void)
{
    return !oso_cut && !oso_scene_id() && !oso_movie_actor && !oso_cut_group &&
           !oso_entry_actor && !oso_scene_destination && oso_clark_ready() && !oso_world_preview.active;
}

static int oso_g20_site(void *actor)
{
    MS_tdxHandleToStandardGame st;
    return actor && (st=oso_std((HIE_tdstSuperObject *)actor)) && st->otObjectPersonalType==62 &&
           st->otObjectFamilyType==35 && st->otObjectModelType==47 &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"GLob_20");
}

static int oso_g20_plans(AI_tdstMind *m)
{
    const char *b=m->p_stDsgMem->p_cDsgMemBuffer;
    const tdstArray *normal=(const tdstArray *)oso_poloc_field(m,13,eDsgVarType_TextArray,128);
    const tdstArray *fast=(const tdstArray *)oso_poloc_field(m,17,eDsgVarType_TextArray,28);
    if ((const char *)normal!=b+368 || normal->eType!=eDsgVarType_Text || normal->ucMaxSize!=30 ||
        (const char *)fast!=b+508 || fast->eType!=eDsgVarType_Text || fast->ucMaxSize!=5 ||
        !oso_ly_value(m,12,1545,eDsgVarType_0To255,6)) return 0;
    for (int i=0;i<30;i++) if (normal->d_ArrayElement[i].lValue!=(i<6 ? 20418+i : 0)) return 0;
    for (int i=0;i<5;i++) if (fast->d_ArrayElement[i].lValue!=(i ? 0 : 20417)) return 0;
    return 1;
}

static int oso_g20_bound(OsoGlob20 *s)
{
    return s->root && s->root==gp_stDynamicWorld && s->inactive && s->inactive==gp_stInactiveDynamicWorld &&
           !g_stEngineStructure.xDemoMode && !g_stEngineStructure.g_hNextMainActor &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"GLob_20") &&
           s->actor && s->actor==oso_ly_find(63,35,47,"NIK_THX_Glob20") &&
           s->movie && s->movie==oso_mine_movie_mind(s->actor,6,0,0,50,1549) &&
           s->ray && s->ray==oso_clark_ray() && s->ray==oso_mine_movie_find(1,0,0,0) &&
           s->hero && s->hero==oso_mine_movie_mind(s->ray,46,0,0,115,523) &&
           s->world && s->world==oso_credit_world() && s->world==oso_temple_find(3,2,2) &&
           oso_ly_link(s->movie,5,352,s->world) && oso_ly_link(s->movie,6,356,s->ray) &&
           oso_ly_value(s->movie,18,536,eDsgVarType_Integer,1109);
}

static int oso_g20_cast(OsoGlob20 *s)
{
    static const uint32_t point[]={0x4683837b,0xc553852c,0xc690fa0c,0x3fc66666,0};
    AI_tdstMind *m=s->movie;
    const char *init,*live;
    const tdstArray *cast;
    void *expected[20]={s->cast[0],s->cast[1],s->cast[2]};
    if (!oso_g20_bound(s) || !s->proxy || s->proxy!=oso_ly_find(66,38,50,"NIK_Ray_Glob20") ||
        !s->speaker || s->speaker!=oso_ly_find(67,35,51,"NIK_THX_BlaBla") ||
        !s->guard || s->guard!=oso_ly_find(27,20,26,"ARG_Peur_Sbire_Gauche") ||
        !s->boat || s->boat!=oso_ly_find(45,27,36,"GRP_STN_batokipass_I1") ||
        !s->glob || s->glob!=oso_ly_find(31,23,29,"GRP_Fast_Globox_Sous_Map") ||
        !s->cast[0] || s->cast[0]!=oso_ly_find(62,34,46,"NIK_Globox_Cinema_Glob20") ||
        !s->cast[1] || s->cast[1]!=oso_ly_find(64,36,48,"NIK_Nef_THX_Glob20") ||
        !s->cast[2] || s->cast[2]!=oso_ly_find(65,37,49,"NIK_CamAnim_Glob20") ||
        !s->receiver || s->receiver!=oso_mine_movie_mind(s->proxy,2,0,0,7,25) ||
        !oso_ly_link(s->receiver,6,20,s->guard) ||
        !s->reader || s->reader!=oso_mine_movie_mind(s->speaker,3,0,0,15,1026) ||
        !oso_ly_text(s->reader,0,0,0,297) || !oso_ly_text(s->reader,0,0,1,298) ||
        !oso_ly_link(m,7,360,s->proxy) || !oso_ly_link(m,8,364,s->speaker) ||
        !oso_ly_link(m,14,496,s->boat) || !oso_ly_link(m,15,500,s->glob) || !oso_ly_link(m,16,504,s->ray) ||
        !oso_ly_value(m,9,1548,eDsgVarType_Boolean,1) || !oso_ly_value(m,10,1547,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,11,1546,eDsgVarType_Boolean,1) || !oso_ly_value(m,49,1532,eDsgVarType_Boolean,0) ||
        !oso_g20_plans(m) || !oso_clark_wp(m,3,344,s->wp) || !oso_clark_radius(m,4,348,5.f)) return 0;
    init=m->p_stDsgMem->p_cDsgMemBufferInit;
    live=m->p_stDsgMem->p_cDsgMemBuffer;
    cast=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_PersoArray,88);
    return init && init!=live && !memcmp(init+344,&s->wp,sizeof s->wp) &&
           !memcmp(s->wp,point,sizeof point) && (const char *)cast==live &&
           cast->eType==eDsgVarType_Perso && cast->ucMaxSize==20 &&
           !memcmp(cast->d_ArrayElement,expected,sizeof expected);
}

static int oso_g20_gate(OsoGlob20 *s)
{
    AI_tdstNodeInterpret *n=s->gate;
    return oso_g20_cast(s) && s->movie==oso_ly_mind(s->actor,6,50,1549,1,3) &&
           n && n==oso_clark_nodes(s->movie,1,1) && oso_tm_arg(n,0,3) &&
           oso_tm_arg(n+1,1,6) && oso_tm_arg(n+2,2,24) && oso_tm_arg(n+3,11,6) &&
           oso_tm_arg(n+4,3,17) && oso_tm_arg(n+5,11,3) && oso_tm_arg(n+6,11,4) &&
           oso_tm_arg(n+9,2,24) && oso_tm_arg(n+10,11,6) && oso_tm_arg(n+11,1,27) &&
           oso_tm_arg(n+27,4,84) && oso_tm_arg(n+28,11,7) && oso_tm_ref(n+42,s->ray) &&
           oso_tm_ref(n+48,s->ray) && oso_tm_world_arg(n+96,s->world,21) &&
           oso_tm_arg(n+140,4,69) && n[141].eType==28 &&
           n[141].uParam.pComport==(AI_tdstComport *)(*s->movie->p_stIntelligence->p_p_stScriptAI)->p_stComport+3;
}

/* Paired presentation is evidence that the host already passed both
 * predicates. Never install a remote visitor, set DSGs or dispatch locally. */
static int oso_g20_paired(int bind)
{
    unsigned long tick=oso_snapshot_tick(),epoch=oso_snapshot_epoch(),scene=oso_scene_id(),start;
    if (!oso_seat() || !epoch || !tick || !scene || !oso_level() ||
        !oso_director_map_equal(oso_level(),"GLob_20") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        !oso_movie_snapshot(63,&start) || !start || scene>start || tick<start || tick-start>=20 ||
        (epoch==oso_g20_view.used_epoch && scene==oso_g20_view.used_scene)) return 0;
    if (bind) {
        oso_g20_view.epoch=epoch; oso_g20_view.tick=tick;
        oso_g20_view.scene=scene; oso_g20_view.start=start;
    }
    return epoch==oso_g20_view.epoch && tick==oso_g20_view.tick &&
           scene==oso_g20_view.scene && start==oso_g20_view.start;
}

/* Capture the actual F17 operands. Native K3 cadence, C6 comparison and
 * P200 origin are untouched on the host. An airborne seat cannot win. */
float oso_g20_range(void *actor,void *origin,void *wp,void *next,float native)
{
    OsoGlob20 *s=&oso_g20;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    unsigned live;
    float best=MTH_C_InfinitPlus;
    int guest=oso_seat()!=0;
    if (!oso_g20_site(actor) || (!guest && !oso_director_host()) || s->token ||
        !(m=oso_ly_mind(actor,6,50,1549,1,3)) || !(n=oso_clark_nodes(m,1,1)) || next!=n+6)
        return native;
    s->phase=G20_WAIT;
    if (!guest && (s->actor!=actor || s->movie!=m || s->root!=gp_stDynamicWorld ||
        s->inactive!=gp_stInactiveDynamicWorld || s->gate!=n)) return best;
    s->actor=actor; s->movie=m; s->gate=n; s->wp=wp;
    s->root=gp_stDynamicWorld; s->inactive=gp_stInactiveDynamicWorld;
    s->ray=oso_clark_ray(); s->world=oso_credit_world();
    s->hero=oso_mine_movie_mind(s->ray,46,0,0,115,523);
    s->proxy=oso_ly_find(66,38,50,"NIK_Ray_Glob20");
    s->speaker=oso_ly_find(67,35,51,"NIK_THX_BlaBla");
    s->reader=oso_mine_movie_mind(s->speaker,3,0,0,15,1026);
    s->receiver=oso_mine_movie_mind(s->proxy,2,0,0,7,25);
    s->guard=oso_ly_find(27,20,26,"ARG_Peur_Sbire_Gauche");
    s->boat=oso_ly_find(45,27,36,"GRP_STN_batokipass_I1");
    s->glob=oso_ly_find(31,23,29,"GRP_Fast_Globox_Sous_Map");
    s->cast[0]=oso_ly_find(62,34,46,"NIK_Globox_Cinema_Glob20");
    s->cast[1]=oso_ly_find(64,36,48,"NIK_Nef_THX_Glob20");
    s->cast[2]=oso_ly_find(65,37,49,"NIK_CamAnim_Glob20");
    s->frame=oso_tm_now();
    if (origin!=s->ray || !oso_g20_gate(s)) return best;
    if (guest) {
        if (oso_g20_paired(1)) s->phase=G20_RANGE;
        return native;
    }
    if (!oso_g20_free() || oso_clark_bit(1109)<0 || (oso_std(s->ray)->ulCustomBits&0x12000ul)) return best;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    s->seat=0;
    for (unsigned i=1;i<=4;i++) {
        HIE_tdstSuperObject *h=oso_morb_hero(i,live);
        float d;
        if (!h || (oso_std(h)->ulCustomBits&0x12000ul)) continue;
        d=i==1 ? native : fn_xDistanceBetweenPersoAndWP(h,wp);
        if (d>=0 && d<5.f && d<best && oso_g20_supported(h)) {
            best=d; s->seat=i; s->visitor=h;
        }
    }
    if (!s->seat) return best;
    s->mask=oso_active_roster();
    memset(s->connection,0,sizeof s->connection);
    for (unsigned i=0;i<4;i++) {
        s->owner[i]=oso_owner_id(i); s->lease[i]=oso_actor_generation(i+1);
    }
    if (!oso_g20_connections(NULL)) return MTH_C_InfinitPlus;
    s->phase=G20_RANGE;
    return best;
}

long oso_g20_compare(void *actor,void *args,void *next,long native)
{
    OsoGlob20 *s=&oso_g20;
    if (!actor || actor!=s->actor || !s->gate || args!=s->gate+2 || next!=s->gate+7) return native;
    if (s->phase!=G20_RANGE || s->frame!=oso_tm_now() || !oso_g20_gate(s) ||
        !(oso_seat() ? oso_g20_paired(0) : native && oso_g20_free())) {
        if (!s->token) s->phase=G20_WAIT;
        return 0;
    }
    s->phase=G20_NEAR;
    return 1;
}

int oso_g20_ground(void *actor,void *origin,void *next,long *out)
{
    OsoGlob20 *s=&oso_g20;
    if (!actor || actor!=s->actor || !s->gate || next!=s->gate+12) return 0;
    *out=0;
    if (s->phase!=G20_NEAR) return 1;
    s->phase=G20_WAIT;
    if (s->frame!=oso_tm_now() || origin!=s->ray || !oso_g20_gate(s)) return 1;
    if (oso_seat()) {
        if (!oso_g20_paired(0)) return 1;
        oso_g20_view.used_epoch=oso_g20_view.epoch;
        oso_g20_view.used_scene=oso_g20_view.scene;
    } else {
        float d;
        if (!oso_g20_free() || !oso_g20_connections(NULL) ||
            s->visitor!=oso_morb_hero(s->seat,oso_campaign_live(1)&~oso_fresh_clones()) ||
            !oso_g20_supported(s->visitor)) return 1;
        d=fn_xDistanceBetweenPersoAndWP(s->visitor,s->wp);
        if (!(d>=0 && d<5.f)) return 1;
        s->phase=G20_FLOOR;
    }
    *out=1;
    return 1;
}

static int oso_g20_locked(OsoGlob20 *s)
{
    return (oso_std(s->ray)->ulCustomBits&0x12000ul)==0x12000ul &&
           oso_ly_value(s->hero,16,515,eDsgVarType_Boolean,0);
}

/* I2r6 activates d16 after the key, proxy cleanup, camera restoration
 * and the two gameplay actors. This is separate from E104's P84(d6). */
void oso_g20_active(void *actor,void *next,void *object)
{
    OsoGlob20 *s=&oso_g20;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=s->actor || oso_seat()) return;
    if (s->phase==G20_FLOOR && s->frame==oso_tm_now() && next==s->gate+29 &&
        oso_g20_gate(s) && object==HIE_fn_hGetSuperObjectObject(s->proxy) &&
        s->proxy->hFatherDyn==s->root && (oso_std(s->proxy)->ucMiscFlags&GAM_C_Active))
        s->phase=G20_PROXY;
    if (s->phase==G20_I2 && oso_g20_prompt() && oso_g20_bound(s) &&
        s->movie==oso_ly_mind(actor,6,50,1549,s->track,2) &&
        (n=oso_clark_nodes(s->movie,6,7)) && next==n+6 && oso_tm_arg(n+4,4,84) &&
        oso_tm_arg(n+5,11,16) && oso_ly_link(s->movie,16,504,s->ray) &&
        object==HIE_fn_hGetSuperObjectObject(s->ray) && oso_clark_bit(1109)==1 &&
        s->boat==oso_ly_find(45,27,36,"GRP_STN_batokipass_I1") &&
        s->glob==oso_ly_find(31,23,29,"GRP_Fast_Globox_Sous_Map") &&
        oso_ly_link(s->movie,14,496,s->boat) && oso_ly_link(s->movie,15,500,s->glob) &&
        (oso_std(s->boat)->ucMiscFlags&GAM_C_Active) && (oso_std(s->glob)->ucMiscFlags&GAM_C_Active) &&
        s->proxy==oso_ly_find(66,38,50,"NIK_Ray_Glob20") &&
        !(oso_std(s->proxy)->ucMiscFlags&GAM_C_Active)) s->phase=G20_TAIL;
}

/* d10=0: even a replay with key 1109 cannot take the first poll. Only
 * the alternate !d49 branch after the native 500 ms interval can skip. */
long oso_g20_button(void *actor,void *entry,void *next,long native)
{
    extern int oso_campaign_bound_vote(unsigned long,int (*)(unsigned long *));
    OsoGlob20 *s=&oso_g20;
    AI_tdstNodeInterpret *n;
    const char *time;
    unsigned long then,now=GAM_g_ulAccumulatedTime;
    if (!entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 || !oso_g20_site(actor)) return native;
    if (oso_seat()) return 0;
    if (!oso_director_host()) return native;
    if (actor!=s->actor || !oso_g20_prompt() || s->phase!=G20_PLAY || s->track!=4 ||
        !oso_clark_ready() || !oso_campaign_survivors() || !oso_g20_cast(s) || !oso_g20_locked(s) ||
        s->movie!=oso_ly_mind(actor,6,50,1549,3,4) || !(n=oso_clark_nodes(s->movie,2,6)) ||
        next!=n+73 || !oso_tm_world_arg(n+3,s->world,42) || !oso_tm_arg(n+5,12,1188) ||
        !oso_tm_arg(n+66,0,1) || !oso_tm_arg(n+67,11,49) ||
        !oso_tm_arg(n+71,1,45) || n[72].eType!=E_ti_Button || n[72].uId.hInputAction!=entry ||
        !oso_tm_arg(n+73,1,48) || !oso_tm_arg(n+74,11,44) || !oso_tm_arg(n+75,12,500) ||
        !oso_tm_arg(n+116,4,69) || n[117].eType!=28 ||
        n[117].uParam.pComport!=(AI_tdstComport *)(*s->movie->p_stIntelligence->p_p_stScriptAI)->p_stComport+5 ||
        oso_clark_bit(1188)!=1 || (s->approved && s->approved==oso_tm_now())) return 0;
    time=oso_poloc_field(s->movie,44,eDsgVarType_Integer,sizeof then);
    if (time!=s->movie->p_stDsgMem->p_cDsgMemBuffer+596) return 0;
    memcpy(&then,time,sizeof then);
    if ((now>=then ? now-then : then-now)<500 ||
        !oso_campaign_bound_vote(s->token,oso_g20_connections)) return 0;
    s->approved=oso_tm_now();
    return 1;
}

static AI_tdstNodeInterpret *oso_g20_final(OsoGlob20 *s)
{
    int skip=s->track==6;
    if (!oso_g20_prompt() || !oso_g20_bound(s) || !oso_g20_locked(s) ||
        s->movie!=oso_ly_mind(s->actor,6,50,1549,skip ? 4 : 3,s->track) ||
        !oso_g20_plans(s->movie) || !oso_ly_value(s->movie,41,1536,eDsgVarType_0To255,skip ? 0 : 5))
        return NULL;
    return oso_clark_nodes(s->movie,skip ? 2 : 3,skip ? 5 : 6);
}

void oso_g20_event(void *actor,void *next,long value)
{
    OsoGlob20 *s=&oso_g20;
    AI_tdstNodeInterpret *n;
    int fast=s->track==6;
    if (actor!=s->actor || (value!=99 && value!=104) || !(n=oso_g20_final(s))) return;
    n+=fast ? 10 : 13;
    if (next!=n+11 || !oso_tm_arg(n,3,158) || !oso_tm_arg(n+1,11,47) ||
        !oso_tm_arg(n+7,2,26) || !oso_tm_arg(n+8,11,fast ? 17 : 13) ||
        !oso_tm_arg(n+9,11,41) || !oso_tm_arg(n+10,11,45)) return;
    if (value==99 && s->phase==G20_PLAY && oso_g20_cast(s)) {
        s->phase=G20_99; s->frame=oso_tm_now();
    } else if (value==104 && s->phase==G20_SENT) {
        s->phase=G20_104; s->frame=oso_tm_now();
    }
}

void oso_g20_signal(void *actor,void *next,void *object,unsigned value)
{
    OsoGlob20 *s=&oso_g20;
    AI_tdstNodeInterpret *n;
    if (actor!=s->actor || s->phase!=G20_99 || value!=99 ||
        s->frame!=oso_tm_now() || !(n=oso_g20_final(s))) return;
    n+=s->track==6 ? 359 : 362;
    if (next==n+3 && oso_tm_arg(n,4,6) && oso_tm_arg(n+1,11,7) && oso_tm_arg(n+2,11,46) &&
        oso_g20_cast(s) && object==HIE_fn_hGetSuperObjectObject(s->proxy) &&
        oso_std(s->proxy)->ucHitPointsMax==99 && oso_ly_value(s->movie,46,604,eDsgVarType_Integer,99))
        s->phase=G20_SENT;
}

/* The scripted approach can leave Ray just above the floor on E104.
 * The native landing crosses two passes. Do not release at I3, on a
 * coincidental later I2, or before the final reflex has also returned. */
static void oso_g20_land(OsoGlob20 *s,const OsoRule *r,unsigned long count)
{
    static const unsigned char steps[][4]={
        {0,10,3,0},{1,4,3,0},{0,3,41,1},{1,3,1,1},{0,41,2,1},{1,1,4,1}
    };
    unsigned i=s->landing;
    if (i>=6 || s->phase<G20_I2 || s->control ||
        oso_tm_now()-s->frame!=steps[i][3] || r->reflex!=steps[i][0] ||
        r->from!=steps[i][1] || r->to!=steps[i][2] ||
        (r->reflex ? count!=16 || !oso_reflex(s->ray,r->to) :
         count!=46 || s->hero!=oso_mine_movie_mind(s->ray,46,r->from,r->to,115,523))) {
        s->landing=7; s->control=0;
        return;
    }
    if (++s->landing==6) s->control=2;
}

static int oso_g20_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoGlob20 *s=&oso_g20;
    AI_tdstMind *m;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *init;
    if (!oso_director_map_equal(r->level,"GLob_20")) return 0;
    if (s->token && actor==g_stEngineStructure.g_hMainActor) {
        if (actor!=s->ray || r->actor!=1 || r->family || r->model ||
            !oso_g20_prompt() || !oso_g20_bound(s)) return 1;
        if (s->landing || (s->phase>=G20_I10 && !r->reflex && r->from==10 && r->to==3)) {
            oso_g20_land(s,r,count);
            return 1;
        }
        if (r->reflex || count!=46 ||
            s->hero!=oso_mine_movie_mind(s->ray,46,r->from,r->to,115,523)) return 1;
        if (s->phase==G20_104 && s->frame==oso_tm_now() && r->to==10 && oso_g20_final(s) &&
            oso_ly_value(s->movie,46,604,eDsgVarType_Integer,104) &&
            oso_ly_value(s->hero,8,28,eDsgVarType_Integer,0)) s->phase=G20_I10;
        else if (s->phase>=G20_I10 && r->from==10 && (r->to==2 || r->to==39))
            s->control=(unsigned)r->to;
        return 1; /* R14 is neither required nor sufficient for this Spielberg. */
    }
    if (r->actor!=63 || r->reflex) return 0;
    if (!actor || count!=6 || r->family!=35 || r->model!=47 || r->group || r->event[0] ||
        r->destination[0] || actor!=oso_ly_find(63,35,47,"NIK_THX_Glob20") ||
        !(m=oso_ly_mind(actor,6,50,1549,r->from,r->to))) return 1;
    table=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    if (!s->token && r->from==1) {
        *s=(OsoGlob20){0};
        if (r->to==3 && oso_ly_rule(m,5) && (init=oso_tm_rule(table,5,5)) &&
            oso_tm_arg(init+1,1,50) && oso_tm_arg(init+2,11,3) && oso_tm_arg(init+4,4,69) &&
            init[5].eType==28 && init[5].uParam.pComport==table+2) {
            s->actor=actor; s->movie=m; s->gate=oso_tm_rule(table+2,1,1);
            s->root=gp_stDynamicWorld; s->inactive=gp_stInactiveDynamicWorld;
        }
        return 1;
    }
    if (actor!=s->actor || m!=s->movie || !oso_g20_bound(s)) return 1;
    if (!s->token) {
        if (r->from!=3 || r->to!=4 || s->phase!=G20_PROXY || !oso_ly_rule(m,1) ||
            oso_tm_rule(table+2,1,1)!=s->gate || oso_tm_now()-s->frame>1 ||
            !oso_g20_free() || !oso_g20_cast(s) || !oso_g20_locked(s) ||
            !(oso_std(s->proxy)->ucMiscFlags&GAM_C_Active) ||
            !oso_ly_value(m,41,1536,eDsgVarType_0To255,0) ||
            !oso_g20_connections(NULL) || s->visitor!=oso_morb_hero(s->seat,
                oso_campaign_survivors()&~oso_fresh_clones())) return 1;
        s->phase=G20_WAIT;
        oso_movie_actor=63;
        strcpy(r->event,"SCENE");
        oso_dispatch(r);
        if (oso_cut && oso_cut==oso_scene_id()) {
            s->token=oso_cut; s->phase=G20_PLAY; s->track=4;
        } else oso_movie_actor=0;
    } else if (oso_g20_prompt() && r->from==s->track) {
        if (r->from==4 && r->to==6 && s->phase==G20_PLAY && oso_ly_rule(m,2) &&
            s->approved && s->approved==oso_tm_now() && oso_g20_locked(s) && oso_g20_cast(s))
            s->track=6;
        else if (r->to==2 && s->phase==G20_I10 && oso_ly_rule(m,s->track==6 ? 2 : 3) &&
                 oso_ly_value(m,48,1533,eDsgVarType_Boolean,1) &&
                 oso_ly_value(s->hero,16,515,eDsgVarType_Boolean,1) &&
                 !(oso_std(s->ray)->ulCustomBits&0x12000ul)) s->phase=G20_I2;
    }
    return 1;
}

/* P67 at E104 changes only intelligence. P71 may leave an already correct
 * reflex unchanged. Verify the pair after both scripts have run, in either
 * order. Receipt avoids borrowing an unrelated actor's last EDGE. */
static void oso_g20_flush(void)
{
    OsoGlob20 *s=&oso_g20;
    OsoRule end={0};
    if (!oso_g20_prompt() || s->phase!=G20_TAIL || !s->control || !oso_director_host() ||
        !oso_g20_bound(s) || s->hero!=oso_mine_movie_mind(s->ray,46,s->landing==6 ? 41 : 10,s->control,115,523) ||
        !oso_reflex(s->ray,s->control==2 ? 4 : 15) ||
        !(oso_std(s->ray)->ucMiscFlags&GAM_C_Active) || (oso_std(s->ray)->ulCustomBits&0x12000ul) ||
        !oso_ly_value(s->hero,8,28,eDsgVarType_Integer,0) ||
        !oso_ly_value(s->hero,16,515,eDsgVarType_Boolean,1)) return;
    strcpy(end.event,"END_SCENE");
    if (oso_trace) fprintf(oso_trace,"G20_RETURN %lu %lu %u %u\n",oso_tm_now(),s->token,s->track,s->control);
    oso_dispatch(&end);
    if (!oso_cut) { oso_movie_actor=0; oso_g20_reset(); }
}
#endif
