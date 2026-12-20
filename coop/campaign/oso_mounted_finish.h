/* GameEng.c, in the director after oso_direct_teleport.h. Vetoes only.
 * The native interpreter still computes both distances, tests collision,
 * runs THX, reads/saves health, writes the World and asks for the map. */
#ifndef OSO_MOUNTED_FINISH_H
#define OSO_MOUNTED_FINISH_H
#include <stdint.h>
#include <string.h>

typedef struct { unsigned char type,depth; long arg; } OsoFinishNode;
typedef struct { unsigned index,count; OsoFinishNode nodes[24]; } OsoFinishSpan;
typedef struct {
    unsigned uid,behavior,rule,rules;
    OsoFinishSpan spans[7];
} OsoFinishSite;
enum { MF_RANGE, MF_SAVE, MF_UNLOCK, MF_WP, MF_SKIP, MF_SEND, MF_TEXT, MF_RECEIVE, MF_COUNT };
static const OsoFinishSite oso_finish_sites[MF_COUNT]={
#include "finish_sites.inc"
};
enum { MF_IDLE, MF_NEAR, MF_GROUND, MF_ACTIVATED, MF_OFF, MF_MOVIE, MF_SKIPPING,
       MF_EVENT, MF_SENT, MF_READ, MF_CLEARED, MF_PROXY_EXIT, MF_ASTRO_EXIT,
       MF_SKIP_EXIT, MF_SAVING, MF_SAVED, MF_WRITING, MF_WRITTEN, MF_REQUEST, MF_SPENT };
typedef struct {
    HIE_tdstSuperObject *root,*controller,*proxy,*shell,*pilot,*ray,*world;
    AI_tdstNodeInterpret *nodes[MF_COUNT];
    AI_tdstIntelligence *ai[2];
    AI_tdstComport *table[2];
    void *waypoint;
    uint64_t lease,session,revision;
    unsigned long frame,owner,connection;
    unsigned map,phase,seat,refs,hp,word,paired,hidden,skip,cleanup;
    float distance;
} OsoFinish;
static OsoFinish oso_finish;
static int oso_rodeo_control(const OsoFinish *);
static int oso_rodeo_approved(void);
/* Fast paths in the interpreter. No per-node environment reads. */
void *oso_finish_controller,*oso_finish_proxy;

static void oso_finish_reset(void)
{
    memset(&oso_finish,0,sizeof oso_finish);
    oso_finish_controller=oso_finish_proxy=NULL;
}

static int oso_finish_reject(void)
{
    oso_finish.phase=MF_SPENT;
    return 0;
}

/* Scope independently of a successful mount/expected-map check. */
static unsigned oso_finish_scope(void)
{
    const char *map=g_stEngineStructure.szLevelName,*enabled;
    unsigned id=oso_director_map_equal(map,"Astro_00") ? 19u :
                oso_director_map_equal(map,"Rodeo_60") ? 62u : 0;
    if (!id || oso_seat()) return 0;
    enabled=getenv("OSO_CAMPAIGN");
    return enabled && !strcmp(enabled,"1") ? id : 0;
}

static int oso_finish_source(void *actor,unsigned map)
{
    MS_tdxHandleToStandardGame st=actor ? oso_std(actor) : NULL;
    return map && actor && (actor==oso_finish.controller || actor==oso_finish.proxy ||
        (st && (st->otObjectPersonalType==(long)map-1 ||
                (map==62 && st->otObjectPersonalType==60))));
}

static tdstEngineObject *oso_finish_object(HIE_tdstSuperObject *so)
{
    return so ? HIE_fn_hGetSuperObjectObject(so) : NULL;
}

/* Deactivated fixed records can move to the inactive list. Never dereference
 * a retained shell/prop just because its address still equals main or d7. */
static HIE_tdstSuperObject *oso_finish_fixed(long uid,long family,long model,
                                            const char *label,int active)
{
    HIE_tdstSuperObject *found=NULL,*so,*root;
    const char *name=fn_szFindPersonalTypeNameOfPersonalType(uid-1);
    int i;
    if (!name || strcmp(name,label)) return NULL;
    for (i=0;i<2;i++) {
        root=i ? gp_stInactiveDynamicWorld : gp_stDynamicWorld;
        if (!root) continue;
        for (so=root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType!=uid-1) continue;
            if (found || st->otObjectFamilyType!=family || st->otObjectModelType!=model ||
                so->hFatherDyn!=root || st->h_SuperObject!=so || !so->hGlobalMatrix ||
                !oso_finish_object(so) || (st->ucMiscFlags&GAM_C_Always) ||
                (!!(st->ucMiscFlags&GAM_C_DesactivateAtAll)!=(active==-2)) ||
                (active>0 && (i || !(st->ucMiscFlags&GAM_C_Active))) ||
                ((active==0 || active==-2) && (st->ucMiscFlags&GAM_C_Active))) return NULL;
            found=so;
        }
    }
    return found;
}

static AI_tdstMind *oso_finish_mind(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=oso_finish_object(so);
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

static int oso_finish_layout(AI_tdstDsgMem *mem,unsigned count,unsigned size,
                             const unsigned (*spec)[3],unsigned n)
{
    AI_tdstDsgVar *desc;
    unsigned i;
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_cDsgMemBufferInit ||
        !mem->p_p_stDsgVar || !(desc=*mem->p_p_stDsgVar) || !desc->p_stDsgVarInfo ||
        desc->ucNbDsgVar!=count || desc->ulSize!=size) return 0;
    for (i=0;i<n;i++) {
        AI_tdstDsgVarInfo *v=desc->p_stDsgVarInfo+spec[i][0];
        if (v->ulOffsetInDsgMem!=spec[i][1] || v->eDsgVarTypeId!=spec[i][2] ||
            v->eSaveType) return 0;
    }
    return 1;
}

/* PC d3=344,d4=348,d6=356,d7=360. Leave space before d13 when
 * exercising these unaligned records in the widened standalone fixture. */
enum { MF_P=sizeof(void *), MF_D3=356-3*MF_P, MF_D4=MF_D3+MF_P,
       MF_D6=MF_D4+8, MF_D7=MF_D6+MF_P };
static const unsigned mf_astro[][3]={
    {0,0,9},{1,MF_P,7},{2,MF_P+10,2},{3,MF_P+9,2},{4,MF_P+8,2},{5,MF_P+4,7}
};
static const unsigned mf_rodeo[][3]={
    {3,MF_D3,8},{4,MF_D4,7},{6,MF_D6,9},{7,MF_D7,9},{13,368,23},{17,508,23},
    {18,536,5},{19,540,14},{20,1544,2},{21,1543,2},{41,1536,2},{46,604,5}
};
static const unsigned mf_proxy[][3]={{0,0,5}};
static uint32_t oso_finish_u32(const void *p)
{
    uint32_t v;
    memcpy(&v,p,4);
    return v;
}

static int oso_finish_fields(OsoFinish *s,AI_tdstDsgMem *mem,int bind)
{
    static const uint32_t wp[]={0x43acc97e,0x412f8e5f,0x424c2ef2,0x40a00000};
    static const uint32_t play[]={14,30,20124,20125},skip[]={14,5,20123};
    unsigned i;
    if (s->map==19 ? !oso_finish_layout(mem,6,MF_P+11,mf_astro,6) :
                       !oso_finish_layout(mem,50,1549,mf_rodeo,12)) return 0;
    for (i=0;i<2;i++) {
        const unsigned char *b=(const unsigned char *)(i ? mem->p_cDsgMemBuffer :
                                                          mem->p_cDsgMemBufferInit);
        if (s->map==19) {
            float distance;
            memcpy(&distance,b+MF_P+4,4);
            if (memcmp(b,&s->shell,MF_P) || oso_finish_u32(b+MF_P)!=0x41a00000 ||
                b[MF_P+10]!=240 || b[MF_P+9]!=185 || b[MF_P+8]!=1 ||
                (i && !bind && distance!=s->distance)) return 0;
        } else {
            if (bind && !i) memcpy(&s->waypoint,b+MF_D3,MF_P);
            if (!s->waypoint || memcmp(b+MF_D3,&s->waypoint,MF_P) ||
                memcmp(s->waypoint,wp,sizeof wp) || oso_finish_u32(b+MF_D4)!=0x40a00000 ||
                memcmp(b+MF_D6,(i && s->cleanup>=3) ? &s->ray : &s->shell,MF_P) ||
                memcmp(b+MF_D7,&s->proxy,MF_P) ||
                memcmp(b+368,play,sizeof play) || memcmp(b+508,skip,sizeof skip) ||
                oso_finish_u32(b+536)!=1132 || oso_finish_u32(b+540)!=20574 ||
                b[1544]!=65 || b[1543]!=1) return 0;
        }
    }
    return 1;
}

static int oso_finish_scripts(OsoFinish *s,int bind)
{
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    HIE_tdstSuperObject *camera=NULL;
    unsigned i,j,k,which;
    if (s->map==19 && !(camera=oso_finish_fixed(2,1,1,"StdCamer",-1))) return 0;
    for (which=0;which<=(unsigned)(s->map==62);which++) {
        mind=oso_finish_mind(which ? s->proxy : s->controller);
        if (!mind || !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI ||
            !(script=*ai->p_p_stScriptAI) || !(c=script->p_stComport) ||
            script->ulNbComport!=(which ? 2u : s->map==19 ? 3u : 6u) ||
            (which ? !oso_finish_layout(mind->p_stDsgMem,9,36,mf_proxy,1) :
                     !oso_finish_fields(s,mind->p_stDsgMem,bind))) return 0;
        if (bind) { s->ai[which]=ai; s->table[which]=c; }
        if (ai!=s->ai[which] || c!=s->table[which]) return 0;
        for (i=0;i<MF_COUNT;i++) {
            const OsoFinishSite *site=oso_finish_sites+i;
            AI_tdstComport *behavior;
            AI_tdstNodeInterpret *n;
            if (site->uid!=(which ? 61u : s->map)) continue;
            behavior=c+site->behavior-1;
            if (!behavior->p_stRules || behavior->ucNbRules!=site->rules ||
                !(n=behavior->p_stRules[site->rule-1].p_stNodeInterpret)) return 0;
            if (bind) s->nodes[i]=n;
            if (s->nodes[i]!=n) return 0;
            for (j=0;j<7;j++) {
                const OsoFinishSpan *span=site->spans+j;
                for (k=0;k<span->count;k++) {
                    const OsoFinishNode *spec=span->nodes+k;
                    AI_tdstNodeInterpret *at=n+span->index+k;
                    if (at->eType!=spec->type || at->ucDepth!=spec->depth) return 0;
                    if (spec->type==23) {
                        HIE_tdstSuperObject *ref=spec->arg==1 ? s->ray : spec->arg==2 ? camera :
                                                spec->arg==3 ? s->world : s->shell;
                        if (at->uParam.p_stEngObjValue!=oso_finish_object(ref)) return 0;
                    } else if (spec->type==28) {
                        if (at->uParam.pComport!=c+spec->arg-1) return 0;
                    } else if (spec->type==20) {
                        if (!at->uParam.szString ||
                            strcmp(at->uParam.szString,s->map==19 ? "astro_10" : "raycap")) return 0;
                    } else if (at->uParam.lValue!=spec->arg) return 0;
                }
            }
        }
    }
    return 1;
}

/* P92 supplies the ride. Only the exact native P85 of #15 retires the
 * active-pad requirement. The installed main, ride and seat never change. */
static int oso_finish_live(OsoFinish *s,int bind,int fresh)
{
    const char *expected=getenv("OSO_EXPECT_MAP");
    void *vehicle=NULL;
    unsigned seat=s->seat,i=seat-1;
    MS_tdxHandleToStandardGame st;
    /* #61 I1 deactivates itself. THX may reactivate it immediately before
     * sending a plan event. Demand Active at the initial P84 and real P6,
     * not while the controller is only advancing text or taking its skip. */
    int proxy_active=s->phase==MF_ACTIVATED || s->phase==MF_OFF ||
                     (!s->skip && s->phase>=MF_EVENT);
    if (!s->map || s->map!=oso_finish_scope() || !oso_director_host() || !expected ||
        !oso_director_map_equal(expected,g_stEngineStructure.szLevelName) ||
        !oso_visit_started || !gp_stDynamicWorld || s->root!=gp_stDynamicWorld ||
        oso_stage==OSO_ENCOUNTER_DEFEATED || oso_life_wiped() || oso_reconnecting() ||
        oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        (s->map==62 ? !oso_rodeo_control(s) : oso_scene_active() || oso_control_sequence()) ||
        !oso_world_required() ||
        oso_world_preview.active || g_stEngineStructure.g_hNextMainActor ||
        g_stEngineStructure.xDemoMode || !s->shell || s->shell!=g_stEngineStructure.g_hMainActor ||
        !seat || seat>4 || !s->owner || !s->lease || !s->connection || !s->pilot ||
        s->pilot!=oso_player_actor(seat) || s->owner!=oso_owner_id(i) ||
        s->lease!=oso_actor_generation(seat) || !(oso_campaign_survivors()&(1u<<i)) ||
        !(st=oso_std(s->pilot)) || st->h_SuperObject!=s->pilot ||
        !st->ucHitPointsMax || st->ucHitPoints>st->ucHitPointsMax ||
        (i ? !(st->ucMiscFlags&GAM_C_Always) : s->pilot!=s->ray) ||
        !oso_finish_object(s->pilot) || !s->ray || s->ray!=oso_ride.hero ||
        !s->world || s->world!=oso_credit_world() || !oso_finish_mind(s->world) ||
        !(st=oso_std(s->world)) || st->otObjectPersonalType!=2 ||
        st->otObjectFamilyType!=2 || st->otObjectModelType!=2 || st->h_SuperObject!=s->world ||
        oso_ride.pilot!=seat || oso_ride.crash || oso_ride.boarding ||
        oso_ride.session!=s->session || oso_ride.revision!=s->revision ||
        oso_ride.lease[i]!=s->lease || oso_ride.owner[i]!=s->owner ||
        oso_ride.generation[i]!=s->connection || (oso_ride.vacant&(1u<<i)) ||
        (fresh && oso_direct_connection(seat)!=s->connection)) return 0;
    if (s->map==19) {
        if (oso_finish_fixed(19,13,16,"MIC_FinDeLaMap",1)!=s->controller ||
            oso_finish_fixed(14,11,13,"MIC_ObusViolent",1)!=s->shell) return 0;
    } else if (oso_finish_fixed(62,22,29,"THX_cine",1)!=s->controller ||
               oso_finish_fixed(15,11,14,"OLP_Obus_1",s->cleanup>=2 ? -2 : !s->hidden)!=s->shell ||
               !s->proxy || oso_finish_fixed(61,21,28,"ObusR60_Cine",
                   proxy_active ? 1 : -1)!=s->proxy) return 0;
    st=oso_std(s->shell);
    return st->ucHitPoints && st->ucHitPoints<=st->ucHitPointsMax &&
        oso_shell_vehicle()==s->shell && oso_shell_behavior(s->shell,oso_ride.profile,1) &&
        (s->hidden || (oso_shell_exit_mounted(&vehicle)==seat && vehicle==s->shell)) &&
        oso_finish_scripts(s,bind);
}

static int oso_finish_at(OsoFinish *s,unsigned site,unsigned prev)
{
    const OsoFinishSite *p=oso_finish_sites+site;
    int proxy=p->uid==61;
    AI_tdstIntelligence *ai=s->ai[proxy];
    AI_tdstComport *c=s->table[proxy];
    return ai && ai==g_p_stIntelligence && g_ucNRule==p->rule && !ucIsInSchedule &&
           !g_ucIsInMacro && ai->p_stCurrentComport==c+p->behavior-1 &&
           ai->p_stPrevComport==c+prev-1;
}

static unsigned long oso_finish_now(void)
{
    return g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

static unsigned oso_finish_signal(OsoFinish *s,int receiver)
{
    AI_tdstMind *mind=oso_finish_mind(receiver ? s->proxy : s->controller);
    return oso_finish_u32(mind->p_stDsgMem->p_cDsgMemBuffer+(receiver ? 0 : 604));
}

/* Called after the actual distance evaluation. Out-of-range is untouched;
 * an in-range sample without a valid pilot must not start native side effects. */
int oso_finish_distance(void *actor,void *origin,void *target,void *next,float distance,int wp)
{
    OsoFinish *s=&oso_finish;
    unsigned seat;
    void *vehicle=NULL;
    if (!actor || actor!=oso_finish_controller || wp!=(s->map==62)) return 1;
    if (s->phase>MF_NEAR) return 0;
    s->phase=MF_IDLE;
    if (distance>=(wp ? 5.f : 20.f)) return 1;
    if (!(distance>=0) || !(seat=oso_shell_exit_mounted(&vehicle)) || seat>4) return 0;
    s->shell=vehicle;
    s->seat=seat;
    s->owner=oso_owner_id(seat-1);
    s->lease=oso_actor_generation(seat);
    s->connection=oso_ride.generation[seat-1];
    s->session=oso_ride.session;
    s->revision=oso_ride.revision;
    s->pilot=oso_player_actor(seat);
    s->ray=oso_ride.hero;
    s->world=oso_credit_world();
    s->distance=distance;
    s->frame=oso_finish_now();
    if (wp) s->proxy=oso_finish_fixed(61,21,28,"ObusR60_Cine",-1);
    if (!oso_finish_live(s,1,1) || !oso_finish_at(s,wp ? MF_WP : MF_RANGE,1) ||
        next!=s->nodes[wp ? MF_WP : MF_RANGE]+(wp ? 6 : 4) ||
        origin!=(wp ? s->shell : s->controller) || target!=(wp ? s->waypoint : s->shell)) return 0;
    oso_finish_proxy=s->proxy;
#ifdef OSO_ASTRO_SURVIVOR
    if (!wp && !oso_astro_finish(0)) return 0;
#endif
    s->phase=MF_NEAR;
    return 1;
}

int oso_finish_ground(void *actor,void *origin,void *next,int grounded)
{
    OsoFinish *s=&oso_finish;
    if (!actor || actor!=oso_finish_controller || s->map!=62) return grounded;
    if (!grounded || s->phase!=MF_NEAR || s->frame!=oso_finish_now() ||
        origin!=s->shell || next!=s->nodes[MF_WP]+12 || !oso_finish_live(s,0,0) ||
        !oso_finish_at(s,MF_WP,1)) { s->phase=MF_IDLE; return 0; }
    s->phase=MF_GROUND;
    return 1;
}

/* Observe the engine's successful activation/deactivation, not a queued
 * behavior or the proxy being nearby. #61 deactivates #15 again on 99. */
void oso_finish_action(void *actor,void *next,void *obj,int active)
{
    OsoFinish *s=&oso_finish;
    if (!actor || s->map!=62 || s->phase==MF_SPENT) return;
    if (actor==s->controller && (s->phase==MF_GROUND || s->phase==MF_ACTIVATED)) {
        if (active && s->phase==MF_GROUND && next==s->nodes[MF_WP]+29 &&
            obj==oso_finish_object(s->proxy)) s->phase=MF_ACTIVATED;
        else if (!active && s->phase==MF_ACTIVATED && next==s->nodes[MF_WP]+63 &&
                 obj==oso_finish_object(s->shell)) { s->phase=MF_OFF; s->hidden=1; }
        else return;
        if (s->frame!=oso_finish_now() || !oso_finish_live(s,0,0) ||
            !oso_finish_at(s,MF_WP,1)) oso_finish_reject();
    } else if (actor==s->controller && s->phase==MF_SENT && s->cleanup==2 && active &&
               next==s->nodes[MF_SEND]+128 && obj==oso_finish_object(s->ray)) {
        s->cleanup=3;
        if (s->frame!=oso_finish_now() || !oso_finish_live(s,0,0) ||
            !oso_finish_at(s,MF_SEND,3) || !(oso_std(s->ray)->ucMiscFlags&GAM_C_Active))
            oso_finish_reject();
    } else if (actor==s->proxy && s->phase==MF_CLEARED && !active &&
               next==s->nodes[MF_RECEIVE]+91 && obj==oso_finish_object(s->shell) &&
               s->frame==oso_finish_now() && oso_finish_live(s,0,1) &&
               oso_finish_at(s,MF_RECEIVE,1)) s->phase=MF_PROXY_EXIT;
}

/* 20125 can pump /e99:/e104: in the same THX loop. After sending 99,
 * P139 retires the inactive shell, d6 becomes Ray, P84 activates Ray and
 * P88(1) stops on I4->2. This does not install Ray as the engine main. */
void oso_finish_killed(void *actor,void *next,void *obj)
{
    OsoFinish *s=&oso_finish;
    if (actor!=s->controller || s->phase!=MF_SENT || s->cleanup!=1 ||
        next!=s->nodes[MF_SEND]+118 || obj!=oso_finish_object(s->shell)) return;
    s->cleanup=2;
    if (s->frame!=oso_finish_now() || !oso_finish_live(s,0,0) ||
        !oso_finish_at(s,MF_SEND,3) || oso_finish_signal(s,0)!=104) oso_finish_reject();
}

static void oso_finish_edge(void *actor,const OsoRule *r)
{
    OsoFinish *s=&oso_finish;
    unsigned map;
    if (r->reflex || (r->actor!=19 && r->actor!=62) ||
        !(map=oso_finish_scope()) || (long)map!=r->actor ||
        !oso_director_map_equal(r->level,g_stEngineStructure.szLevelName)) return;
    if (actor && r->from==1 && r->to==3 && !s->map &&
        (map==19 ? r->family==13 && r->model==16 : r->family==22 && r->model==29)) {
        s->map=map;
        s->root=gp_stDynamicWorld;
        oso_finish_controller=s->controller=actor;
        return;
    }
    if (actor!=s->controller || s->phase==MF_SPENT || !oso_finish_live(s,0,0) ||
        s->ai[0]!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule) {
        oso_finish_reject();
        return;
    }
    if (r->from==3 && s->frame==oso_finish_now() && g_ucNRule==1 &&
        s->ai[0]->p_stPrevComport==s->table[0]+2) {
        if (map==19 && r->to==2 && s->phase==MF_NEAR &&
            s->ai[0]->p_stCurrentComport==s->table[0]+1) { s->phase=MF_ASTRO_EXIT; return; }
        if (map==62 && r->to==4 && s->phase==MF_OFF &&
            s->ai[0]->p_stCurrentComport==s->table[0]+3) { s->phase=MF_MOVIE; return; }
    }
    if (map==62 && r->from==4 && r->to==6 && g_ucNRule==2 &&
        s->phase==MF_MOVIE && s->ai[0]->p_stPrevComport==s->table[0]+3 &&
        s->ai[0]->p_stCurrentComport==s->table[0]+5 && oso_rodeo_approved()) {
        s->phase=MF_SKIPPING;
        s->skip=1;
        return;
    }
    if (map==62 && r->from==4 && r->to==2 && g_ucNRule==3 &&
        s->phase==MF_SENT && s->cleanup==3 && s->frame==oso_finish_now() &&
        s->ai[0]->p_stPrevComport==s->table[0]+3 && s->ai[0]->p_stCurrentComport==s->table[0]+1 &&
        oso_finish_signal(s,0)==104) {
        s->cleanup=4;
        return;
    }
    oso_finish_reject();
}

/* After shell_prepare: a single disconnect, loss, rebind or change of main
 * burns the movie ticket even if the old roster later reappears. */
void oso_finish_tick(void)
{
    OsoFinish *s=&oso_finish;
    if (s->hidden && s->phase!=MF_SPENT &&
        (!oso_finish_live(s,0,0) || (s->phase==MF_SENT && oso_finish_now()-s->frame>1)))
        oso_finish_reject();
}

/* Observe F158's native events, then P6 -> F46 -> P6 on the real #61.
 * The cinematic transports signals in max HP, not in the hero's health. */
void oso_finish_event(void *actor,void *next,long value)
{
    OsoFinish *s=&oso_finish;
    const unsigned char *b;
    if (actor!=s->controller || s->map!=62 ||
        !((value==99 && s->phase==MF_MOVIE) || (value==109 && s->phase==MF_SKIPPING) ||
          (value==104 && s->phase==MF_SENT))) return;
    if (!oso_finish_live(s,0,1) || !oso_finish_at(s,s->skip ? MF_TEXT : MF_SEND,s->skip ? 4 : 3) ||
        next!=s->nodes[s->skip ? MF_TEXT : MF_SEND]+(s->skip ? 21 : 24)) {
        oso_finish_reject();
        return;
    }
    b=(const unsigned char *)oso_finish_mind(s->controller)->p_stDsgMem->p_cDsgMemBuffer;
    if (b[1536]!=(s->skip ? 0 : 1)) { oso_finish_reject(); return; }
    if (value==104) {
        if (s->cleanup || s->frame!=oso_finish_now() || oso_finish_signal(s,0)!=99)
            oso_finish_reject();
        else s->cleanup=1;
        return;
    }
    s->frame=oso_finish_now();
    s->phase=s->skip ? MF_SKIP_EXIT : MF_EVENT;
}

static int oso_finish_sender(OsoFinish *s)
{
    if (!s->cleanup) return s->ai[0]->p_stCurrentComport==s->table[0]+3 &&
                            s->ai[0]->p_stPrevComport==s->table[0]+2;
    return s->cleanup==4 && s->ai[0]->p_stCurrentComport==s->table[0]+1 &&
           s->ai[0]->p_stPrevComport==s->table[0]+3 && oso_finish_signal(s,0)==104;
}

void oso_finish_max(void *actor,void *next,void *obj,unsigned value,int read)
{
    OsoFinish *s=&oso_finish;
    if (!actor || s->map!=62 || s->phase<MF_EVENT || s->phase>MF_READ ||
        (actor!=s->controller && actor!=s->proxy) || obj!=oso_finish_object(s->proxy)) return;
    if (oso_finish_live(s,0,0) && oso_std(s->proxy)->ucHitPointsMax==value) {
        if (!read && actor==s->controller && value==99 && s->phase==MF_EVENT &&
            next==s->nodes[MF_SEND]+365 && s->frame==oso_finish_now() &&
            oso_finish_at(s,MF_SEND,3) && oso_finish_signal(s,0)==99) {
            s->phase=MF_SENT;
            return;
        }
        if (actor==s->proxy && oso_finish_at(s,MF_RECEIVE,1) && oso_finish_sender(s)) {
            if (read && value==99 && s->phase==MF_SENT && next==s->nodes[MF_RECEIVE]+4 &&
                oso_finish_now()-s->frame<=1) {
                s->frame=oso_finish_now();
                s->phase=MF_READ;
                return;
            }
            if (!read && !value && s->phase==MF_READ && next==s->nodes[MF_RECEIVE]+12 &&
                s->frame==oso_finish_now() && oso_finish_signal(s,1)==99) {
                s->phase=MF_CLEARED;
                return;
            }
        }
    }
    oso_finish_reject();
}

static int oso_finish_current(OsoFinish *s,void *actor,int unlock)
{
    if (!s->seat || s->phase==MF_SPENT || s->frame!=oso_finish_now() ||
        !oso_finish_live(s,0,0)) return 0;
    if (s->map==19)
        return actor==s->controller && oso_finish_at(s,unlock ? MF_UNLOCK : MF_SAVE,3);
    if (s->skip) return actor==s->controller && oso_finish_at(s,MF_TEXT,4) &&
                        oso_finish_signal(s,0)==109;
    return actor==s->proxy && oso_finish_at(s,MF_RECEIVE,1) &&
           oso_finish_sender(s) && oso_finish_signal(s,1)==99;
}

static AI_tdstNodeInterpret *oso_finish_save(OsoFinish *s)
{
    if (s->map==19) return s->nodes[MF_SAVE];
    return s->skip ? s->nodes[MF_TEXT]+249 : s->nodes[MF_RECEIVE]+99;
}

static int oso_finish_pair_ok(OsoFinish *s)
{
    return s->paired && g_stEngineStructure.ucPreviousLevel==(s->map==19 ? 185 : 65) &&
           g_stEngineStructure.ucExitIdToQuitPrevLevel==1;
}

/* P343: check both evaluated bytes before committing either one. */
int oso_finish_pair(void *actor,void *next,unsigned previous,unsigned exit_id)
{
    OsoFinish *s=&oso_finish;
    if (!oso_finish_source(actor,oso_finish_scope())) return 1;
    if (s->paired || !oso_finish_current(s,actor,0) || exit_id!=1 ||
        previous!=(s->map==19 ? 185u : 65u) ||
        (s->map==19 ? s->phase!=MF_SAVED || next!=s->nodes[MF_SAVE]+7 :
         s->skip ? s->phase!=MF_SAVED || next!=s->nodes[MF_TEXT]+256 :
         s->phase!=MF_PROXY_EXIT || next!=s->nodes[MF_RECEIVE]+99)) return oso_finish_reject();
    s->paired=1;
    return 1;
}

/* Both operands of P1(Ray, F43(Ray)) follow the same pilot. Preserve the
 * engine read, combat veto and actual setter. No other Ray reference moves. */
void *oso_finish_ref(void *actor,void *node,void *obj)
{
    OsoFinish *s=&oso_finish;
    AI_tdstNodeInterpret *save;
    if (!actor || (actor!=s->controller && actor!=s->proxy) ||
        s->phase<MF_PROXY_EXIT || s->phase>MF_SKIP_EXIT) return obj;
    save=oso_finish_save(s);
    if (node!=save+1 && node!=save+3) return obj;
    if (s->refs>=2 || node!=save+1+s->refs*2 || !oso_finish_current(s,actor,0) ||
        obj!=oso_finish_object(s->ray) || (s->phase==MF_PROXY_EXIT && !oso_finish_pair_ok(s))) {
        oso_finish_reject();
        return obj;
    }
#ifdef OSO_ASTRO_SURVIVOR
    if (s->map==19 && !oso_astro_finish(s->refs ? 2 : 1)) {
        oso_finish_reject();
        return obj;
    }
#endif
    s->refs++;
    return oso_finish_object(s->pilot);
}

int oso_finish_hp(void *actor,void *next,void *obj,long hp,int saved)
{
    OsoFinish *s=&oso_finish;
    if (!oso_finish_source(actor,oso_finish_scope())) return 1;
    if (s->refs!=2 || (saved ? s->phase!=MF_SAVING :
        s->phase<MF_PROXY_EXIT || s->phase>MF_SKIP_EXIT) || !oso_finish_current(s,actor,0) ||
        next!=oso_finish_save(s)+4 || obj!=oso_finish_object(s->pilot) ||
        hp!=(long)oso_std(s->pilot)->ucHitPoints ||
        (saved && (s->hp!=(unsigned)hp || oso_std(s->pilot)->ucSaveHitPoints!=s->hp)))
        return oso_finish_reject();
    s->hp=(unsigned)hp;
    s->phase=saved ? MF_SAVED : MF_SAVING;
    return 1;
}

static int oso_finish_dispatch(OsoFinish *s,void *actor)
{
#ifdef OSO_ASTRO_SURVIVOR
    if (s->map==19 && !oso_astro_finish(2)) return 0;
#endif
    return oso_finish_current(s,actor,1) && oso_finish_pair_ok(s) &&
           oso_direct_connection(s->seat)==s->connection && s->hp &&
           oso_std(s->pilot)->ucHitPoints==s->hp && oso_std(s->pilot)->ucSaveHitPoints==s->hp;
}

/* Tri-state, like oso_shell_exit_before. index has already been decremented. */
int oso_finish_unlock(void *actor,void *next,void *target,unsigned array,unsigned long index,int state)
{
    OsoFinish *s=&oso_finish;
    if (oso_finish_scope()!=19 || (!oso_finish_source(actor,19) && !(array==42 && index==1003)))
        return 0;
    if (s->map!=19 || s->phase!=MF_SAVED || !oso_finish_dispatch(s,actor) ||
        next!=s->nodes[MF_UNLOCK]+11 || target!=oso_finish_mind(s->world) ||
        array!=42 || index!=1003 || state!=1 || !oso_world_cell_value(31,&s->word)) {
        oso_finish_reject();
        return -1;
    }
    s->phase=MF_WRITING;
    return 1;
}

void oso_finish_written(int success)
{
    oso_finish.phase=success && oso_finish.phase==MF_WRITING ? MF_WRITTEN : MF_SPENT;
}

/* Additional veto before oso_script_exit_map. Literal identity matters.
 * THX's retail I6 skip is text 20574; verify handle AND resolved name. */
int oso_finish_map(void *actor,void *next,int autosave,const char *literal,long text,
                   const char *resolved)
{
    OsoFinish *s=&oso_finish;
    unsigned map=oso_finish_scope(),word;
    const char *dest=map==19 ? "astro_10" : "raycap";
    int ok;
    if (!map || (!oso_finish_source(actor,map) &&
        !(s->nodes[MF_UNLOCK] && next==s->nodes[MF_UNLOCK]+13) &&
        !(s->nodes[MF_RECEIVE] && next==s->nodes[MF_RECEIVE]+105) &&
        !(s->nodes[MF_TEXT] && next==s->nodes[MF_TEXT]+258) &&
        !(resolved && oso_director_map_equal(resolved,dest)) &&
        !(literal && oso_director_map_equal(literal,dest)))) return 1;
    ok=map==s->map && autosave==1 && resolved && oso_director_map_equal(resolved,dest) &&
       s->phase==(map==19 ? MF_WRITTEN : MF_SAVED) && oso_finish_dispatch(s,actor);
    if (ok && map==19) {
        ok=next==s->nodes[MF_UNLOCK]+13 && literal==s->nodes[MF_UNLOCK][12].uParam.szString &&
           resolved==literal && oso_world_cell_value(31,&word) && word==(s->word|(1u<<11));
    } else if (ok && s->skip) {
        ok=next==s->nodes[MF_TEXT]+258 && !literal && text==20574;
    } else if (ok) {
        ok=next==s->nodes[MF_RECEIVE]+105 && literal==s->nodes[MF_RECEIVE][104].uParam.szString &&
           resolved==literal;
    }
    /* Only the same native call can consume this proof inside the save lock. */
    s->phase=ok && map==62 ? MF_REQUEST : MF_SPENT;
#ifdef OSO_ASTRO_SURVIVOR
    if (map==19 && oso_ride.astro) oso_ride.astro_request=ok;
#endif
    return ok;
}
#endif
