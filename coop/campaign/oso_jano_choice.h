/* GameEng.c, after oso_mine_movie.h. PC Vulca_20 only. The native menu
 * owns d3, HP, bit 29 and the plan jump. Never write the global pad. */
#ifndef OSO_JANO_CHOICE_H
#define OSO_JANO_CHOICE_H
#include "oso_driver_binding.h"

typedef struct {
    void *hero;
    uint64_t lease;
    unsigned long owner,connection,floor,last;
    unsigned seat,armed,previous,confirm;
    int axis;
} OsoJanoDriver;

typedef struct {
    HIE_tdstSuperObject *root,*inactive,*ray,*movie,*receiver,*partner,*speaker,*boss,*menu;
    AI_tdstMind *thx,*choice;
    unsigned long token,start,published,frame;
    OsoJanoDriver driver;
    unsigned open,row,selection,fading,result,plan,signal,written,requested;
} OsoJanoChoice;
static OsoJanoChoice oso_jano;

static void oso_jano_reset(void) { oso_jano=(OsoJanoChoice){0}; }

static void oso_jano_log(const char *event,unsigned value)
{
    OsoJanoChoice *s=&oso_jano;
    if (oso_trace) {
        fprintf(oso_trace,"JANO %lu %lu %lu %u %lu %lu %llu %s %u\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,s->token,s->start,
                s->driver.seat,s->driver.owner,s->driver.connection,
                (unsigned long long)s->driver.lease,event,value);
        fflush(oso_trace);
    }
}

static int oso_jano_choice_host(void)
{
    return oso_visit_started && oso_director_map_equal(g_stEngineStructure.szLevelName,"Vulca_20") &&
           oso_director_host();
}

static unsigned long oso_jano_prompt(void)
{
    OsoJanoChoice *s=&oso_jano;
    return s->token && oso_movie_actor==65 && oso_cut==s->token && !oso_cut_group &&
           !oso_scene_destination && oso_scene_id()==s->token && oso_jano_choice_host() &&
           s->root==gp_stDynamicWorld && s->inactive==gp_stInactiveDynamicWorld ? s->token : 0;
}

static int oso_jano_playing(void)
{
    return !oso_outer && !oso_entry_actor && !oso_final_group && oso_stage==OSO_ENCOUNTER_IDLE &&
           !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
           !oso_reconnecting() && !oso_life_wiped() && !g_stEngineStructure.g_hNextMainActor;
}

static int oso_jano_int(AI_tdstMind *m,unsigned i,int expected)
{
    const char *f=oso_poloc_field(m,i,eDsgVarType_Integer,sizeof expected);
    return f && !memcmp(f,&expected,sizeof expected);
}

static const tdstArray *oso_jano_array(AI_tdstMind *m,unsigned i,unsigned type,unsigned item,unsigned n)
{
    const tdstArray *a=(const tdstArray *)oso_poloc_field(m,i,type,
        offsetof(tdstArray,d_ArrayElement)+n*sizeof(C_TypeOfArrayElement));
    return a && a->eType==item && a->ucMaxSize==n ? a : NULL;
}

/* Find across both lists before dereferencing a cached actor. A hidden
 * #41 is a cast link, not the movie receiver. #61 also targets #62. */
static int oso_jano_cast_valid(const OsoJanoChoice *s,int approach)
{
    AI_tdstMind *m,*partner,*proxy;
    const tdstArray *actors,*plans;
    if (!s->root || s->root!=gp_stDynamicWorld || !s->inactive || s->inactive!=gp_stInactiveDynamicWorld ||
        !s->movie || s->movie!=oso_mine_movie_find(65,19,24,1) ||
        !s->ray || s->ray!=g_stEngineStructure.g_hMainActor || s->ray!=oso_mine_movie_find(1,0,0,0) ||
        !s->boss || s->boss!=oso_ly_find(41,15,18,"OLD_jano_boss_I1") ||
        !s->receiver || s->receiver!=oso_mine_movie_find(62,20,25,0) ||
        !s->partner || s->partner!=oso_mine_movie_find(67,21,26,0) ||
        !s->speaker || s->speaker!=oso_mine_movie_find(75,19,27,0) ||
        !s->menu || s->menu!=oso_mine_movie_find(76,23,30,0)) return 0;
    m=oso_mine_movie_mind(s->movie,9,approach ? 1 : 3,approach ? 3 : 4,120,4147);
    partner=oso_mine_movie_mind(s->partner,2,0,0,15,60);
    proxy=oso_mine_movie_mind(s->receiver,2,0,0,6,40);
    if (!m || m!=s->thx || !partner || !proxy ||
        !oso_mine_movie_link(partner,6,s->movie) || !oso_mine_movie_link(partner,7,s->receiver) ||
        !oso_mine_movie_link(partner,8,s->menu) || !oso_mine_movie_link(proxy,5,s->partner) ||
        !oso_mine_movie_link(m,3,s->ray) || !oso_mine_movie_link(m,4,s->receiver) ||
        !oso_mine_movie_link(m,5,s->speaker) || !oso_mine_movie_link(m,44,s->boss) ||
        !oso_jano_int(m,49,1120) || !oso_mine_movie_byte(m,14,eDsgVarType_0To255,4141,15)) return 0;
    actors=oso_jano_array(m,0,eDsgVarType_PersoArray,eDsgVarType_Perso,20);
    plans=oso_jano_array(m,15,eDsgVarType_TextArray,eDsgVarType_Text,40);
    if (!actors || actors->d_ArrayElement[0].hSuperObject!=s->partner ||
        actors->d_ArrayElement[19].hSuperObject!=s->menu || !plans) return 0;
    for (int i=10;i<=14;++i) if (plans->d_ArrayElement[i].lValue!=20193+i) return 0;
    return 1;
}

static int oso_jano_cast(void) { return oso_jano_cast_valid(&oso_jano,0); }

/* The approach check resolves into a local copy. Only the actual I3->I4
 * edge binds the cast for the menu. */
static int oso_jano_resolve(OsoJanoChoice *s,int approach)
{
    s->boss=oso_ly_find(41,15,18,"OLD_jano_boss_I1");
    s->receiver=oso_ly_find(62,20,25,"MOM_Ray_Vulca12");
    s->partner=oso_ly_find(67,21,26,"MOM_JanoC_Vulca14");
    s->speaker=oso_ly_find(75,19,27,"MOM_THX_BlaBla2");
    s->menu=oso_ly_find(76,23,30,"MOM_Choix");
    return oso_jano_cast_valid(s,approach);
}

static int oso_jano_wait(void)
{
    AI_tdstMind *m=oso_jano.thx;
    return oso_jano_prompt() && oso_jano_cast() &&
           oso_mine_movie_byte(m,83,eDsgVarType_0To255,4128,10) &&
           oso_mine_movie_byte(m,84,eDsgVarType_0To255,4127,19) &&
           oso_mine_movie_link(m,65,oso_jano.menu) &&
           oso_mine_movie_byte(m,91,eDsgVarType_Boolean,4120,1);
}

/* Like the Ski speakers, both actors can freeze when unseen. Only let
 * already active cast members think inside their own accepted movie.
 * I1-I3 and I5 need to run too: I4 alone cannot open or return a choice. */
int oso_jano_choice_due(void *actor)
{
    OsoJanoChoice *s=&oso_jano;
    MS_tdxHandleToStandardGame st;
    unsigned long flags=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility|
                        GAM_C_CustBitUsesTransparencyZone;
    if (!actor || (actor!=s->menu && actor!=s->speaker) ||
        !oso_jano_prompt() || !oso_jano_playing() || !oso_campaign_live(0) ||
        !oso_jano_cast() || !(st=oso_std(actor)) || (st->ucMiscFlags&GAM_C_TooFar) ||
        (st->ulCustomBits&flags)!=flags) return 0;
    if (actor==s->menu)
        return actor==oso_mine_movie_find(76,23,30,1) &&
               oso_mine_movie_mind(s->menu,5,0,0,12,160)!=NULL;
    return actor==oso_mine_movie_find(75,19,27,1) &&
           oso_mine_movie_mind(s->speaker,3,0,0,15,1026)!=NULL;
}

static unsigned oso_jano_row(void)
{
    AI_tdstMind *m=oso_jano.choice;
    const tdstArray *text=oso_jano_array(m,0,eDsgVarType_TextArray,eDsgVarType_Text,3);
    const tdstArray *values=oso_jano_array(m,2,eDsgVarType_IntegerArray,eDsgVarType_Integer,3);
    if (!text || !values || !oso_jano_int(m,1,2) || text->d_ArrayElement[0].lValue!=137 ||
        text->d_ArrayElement[1].lValue!=138 || values->d_ArrayElement[0].lValue!=12 ||
        values->d_ArrayElement[1].lValue!=14) return 0;
    return oso_jano_int(m,3,0) ? 12 : oso_jano_int(m,3,1) ? 14 : 0;
}

static int oso_jano_open(void)
{
    OsoJanoChoice *s=&oso_jano;
    return s->open && s->choice && !s->selection && oso_jano_wait() &&
           s->menu==oso_mine_movie_find(76,23,30,1) &&
           s->choice==oso_mine_movie_mind(s->menu,5,3,4,12,160) &&
           !(oso_std(s->menu)->ulCustomBits&(1ul<<28)) && oso_jano_row();
}

static void oso_jano_elect(OsoJanoDriver *d);

/* Publish only during this particular I4 wait, including a new start tick
 * after 20205 loops. No SCENE approval is ever read as a control sample. */
static int oso_jano_publish(unsigned long tick,unsigned long *start,unsigned *seat,unsigned *row)
{
    OsoJanoChoice *s=&oso_jano;
    if (!tick || !oso_jano_open() || !oso_jano_playing()) return 0;
    if (!s->start) {
        s->start=tick;
        s->row=oso_jano_row();
        oso_jano_log("OPEN",s->row);
    } else if (s->row!=oso_jano_row()) {
        s->row=oso_jano_row();
        oso_jano_log("ROW",s->row);
    }
    s->published=tick;
    /* The hierarchy and life update run after the input poll. Retire a
     * lost driver before advertising this frame; never pass on its input. */
    if (s->driver.seat) oso_jano_elect(&s->driver);
    *start=s->start;
    *seat=s->driver.seat;
    *row=s->row;
    return 1;
}

static int oso_jano_seat(unsigned seat,void *ray)
{
    const char *local,*expected;
    void *hero=oso_player_actor(seat);
    if (!hero || !oso_owner_id(seat-1) || !oso_actor_generation(seat) ||
        !(oso_campaign_live(0)&(1u<<(seat-1)))) return 0;
    if (seat==1) return hero==ray;
    expected=getenv("OSO_EXPECT_MAP");
    if (!expected || !oso_director_map_equal(expected,"Vulca_20") || hero==ray) return 0;
    /* The movie pauses respawns. A bound, confirmed-dead P1 cannot
     * answer even on a menu host. A hidden hero or a reserved socket
     * alone is not proof of death. */
    if (oso_active_roster()&1u)
        return (oso_dead_mask()&1) && oso_player_actor(1)==ray &&
               oso_owner_id(0) && oso_actor_generation(1);
    local=getenv("OSO_LOCAL_FIRST");
    return (!local || strcmp(local,"1")) && !oso_owner_id(0) && !oso_player_actor(1);
}

static int oso_jano_eligible(unsigned seat) { return oso_jano_seat(seat,oso_jano.ray); }

static int oso_jano_current(OsoJanoDriver *d)
{
    return d->seat && oso_jano_eligible(d->seat) && d->hero==oso_player_actor(d->seat) &&
           d->owner==oso_owner_id(d->seat-1) && d->lease==oso_actor_generation(d->seat);
}

static void oso_jano_elect(OsoJanoDriver *d)
{
    if (oso_jano_current(d)) return;
    *d=(OsoJanoDriver){0};
    for (unsigned seat=1;seat<=4;++seat) if (oso_jano_eligible(seat)) {
        d->seat=seat;
        d->hero=oso_player_actor(seat);
        d->lease=oso_actor_generation(seat);
        d->owner=oso_owner_id(seat-1);
        break;
    }
}

/* Host poll, not the gameplay mailbox: neutral must itself be an acquired
 * foreground sample from the same paired menu and socket. */
static int oso_jano_sample(FILE *f,unsigned long connection,unsigned long *tick,unsigned *keys)
{
    unsigned long a[5]={0};
    int c;
    if (!f || !connection) return 0;
    for (unsigned i=0;i<5;i++) {
        unsigned digits=0;
        while ((c=fgetc(f))>='0' && c<='9') {
            unsigned x=(unsigned)(c-'0');
            if (++digits>10 || a[i]>(UINT32_MAX-x)/10u) return 0;
            a[i]=10*a[i]+x;
        }
        if (!digits || (i<4 && c!=' ')) return 0;
    }
    if (c!='\n' || fgetc(f)!=EOF || ferror(f) || a[0]!=oso_jano.token ||
        a[1]!=oso_jano.start || a[2]!=connection || a[3]<a[1] ||
        a[3]>oso_jano.published || oso_jano.published-a[3]>=15 || (a[4]&~35ul)) return 0;
    *tick=a[3];
    *keys=(unsigned)a[4];
    return 1;
}

static void oso_jano_disarm(OsoJanoDriver *d)
{
    d->armed=d->confirm=0;
    d->axis=0;
    d->floor=oso_jano.published;
}

static unsigned long oso_jano_connection(unsigned seat)
{
    unsigned long generation[4],owners[4];
    int valid;
    extern FILE *oso_open_driver_snapshot(void);
    FILE *f=oso_open_driver_snapshot();
    if (!f) return 0;
    for (unsigned i=0;i<4;i++) owners[i]=oso_owner_id(i);
    valid=oso_driver_binding(f,oso_active_roster(),owners,generation);
    fclose(f);
    return valid ? generation[seat-1] : 0;
}

static void oso_jano_tick(void)
{
    OsoJanoChoice *s=&oso_jano;
    OsoJanoDriver *d=&s->driver;
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    unsigned long connection,tick;
    const char *dir;
    char path[4096];
    FILE *f;
    unsigned keys;
    int valid;
    if (!s->open || !s->start || s->selection || s->frame==frame) return;
    if (frame!=s->frame+1) oso_jano_disarm(d);
    s->frame=frame;
    d->axis=d->confirm=0;
    if (!oso_jano_playing() || !oso_jano_open()) goto invalid;
    oso_jano_elect(d);
    if (!d->seat || !(connection=oso_jano_connection(d->seat))) goto invalid;
    if (d->connection!=connection) {
        d->connection=connection;
        oso_jano_log("DRIVER",d->seat);
        goto invalid;
    }
    dir=getenv("OSO_DIR");
    if (!dir || !*dir || strlen(dir)+sizeof "/jano1.txt">sizeof path) goto invalid;
    snprintf(path,sizeof path,"%s/jano%u.txt",dir,d->seat);
    if (!(f=fopen(path,"rb"))) goto invalid;
    valid=oso_jano_sample(f,d->connection,&tick,&keys);
    fclose(f);
    if (!valid || tick<d->last || (tick==d->last && keys!=d->previous)) goto invalid;
    if (tick<=d->floor || tick==d->last) return;
    d->last=tick;
    if (!keys) d->armed=1;
    if (d->armed) {
        if (keys==1 || keys==2) d->axis=keys==1 ? -100 : 100;
        d->confirm=keys==32 && !(d->previous&32);
    }
    d->previous=keys;
    return;
invalid:
    oso_jano_disarm(d);
}

static AI_tdstNodeInterpret *oso_jano_rule_nodes(AI_tdstMind *m,unsigned rule,unsigned count)
{
    AI_tdstComport *c;
    if (!oso_mine_movie_rule(m,rule) || !rule || rule>count ||
        !(c=m->p_stIntelligence->p_stCurrentComport) || c->ucNbRules!=count || !c->p_stRules)
        return NULL;
    return c->p_stRules[rule-1].p_stNodeInterpret;
}

static int oso_jano_input(void)
{
    OsoJanoChoice *s=&oso_jano;
    OsoJanoDriver *d=&s->driver;
    if (!d->armed || s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        (!d->axis && !d->confirm)) return 0;
    if (oso_jano_playing() && oso_jano_open() && oso_jano_current(d) &&
        d->connection==oso_jano_connection(d->seat)) return 1;
    oso_jano_disarm(d);
    return 0;
}

static int oso_jano_subject(void *actor,long id)
{
    MS_tdxHandleToStandardGame st;
    return actor && oso_jano_choice_host() && (st=oso_std(actor)) && st->otObjectPersonalType==id-1 &&
           !(st->ucMiscFlags&GAM_C_Always) && st->otObjectFamilyType==(id==76 ? 23 : 19) &&
           st->otObjectModelType==(id==76 ? 30 : 24);
}

long oso_jano_axis(void *actor,void *node,long native)
{
    AI_tdstNodeInterpret *n;
    unsigned index;
    if (!oso_jano_subject(actor,76)) return native;
    if (actor!=oso_jano.menu || !oso_jano_input() || (g_ucNRule!=1 && g_ucNRule!=2)) return 0;
    n=oso_jano_rule_nodes(oso_jano.choice,g_ucNRule,5);
    index=g_ucNRule==1 ? 21 : 3;
    return n && node==n+index && n[index].eType==E_ti_Field && n[index].uId.eFieldId==13 ?
           oso_jano.driver.axis : 0;
}

long oso_jano_button(void *actor,void *entry,void *next,long native)
{
    OsoJanoChoice *s=&oso_jano;
    AI_tdstNodeInterpret *n;
    if (!entry || !IPT_g_hInputStructure.d_stEntryElementArray) return native;
    if (IPT_g_hInputStructure.ulNumberOfEntryElement>20 &&
        entry==IPT_g_hInputStructure.d_stEntryElementArray+20 && oso_jano_subject(actor,65))
        return 0; /* Both I4r2 skip paths can bypass the menu via 20209. */
    if (IPT_g_hInputStructure.ulNumberOfEntryElement<=9 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+9 || !oso_jano_subject(actor,76)) return native;
    if (actor!=s->menu || !oso_jano_input() || !s->driver.confirm ||
        !(n=oso_jano_rule_nodes(s->choice,4,5)) || next!=n+3 ||
        n[1].eType!=E_ti_Condition || n[1].uId.eCondId!=eCond_JustPressedBut ||
        n[2].eType!=E_ti_Button || n[2].uId.hInputAction!=entry) return 0;
    s->driver.confirm=0;
    s->selection=oso_jano_row();
    oso_jano_log("CONFIRM",s->selection);
    return 1;
}

static int oso_jano_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoJanoChoice *s=&oso_jano;
    AI_tdstMind *m;
    if (!oso_director_map_equal(r->level,"Vulca_20")) return 0;
    if (r->reflex) return s->token && actor==s->ray && r->from==14;
    if (r->actor==65) {
        if (!actor || count!=9 || !oso_jano_choice_host() || actor!=oso_mine_movie_find(65,19,24,1) ||
            actor!=oso_ly_find(65,19,24,"MOM_OLD_THX2") ||
            !(m=oso_mine_movie_mind(actor,9,r->from,r->to,120,4147))) return 1;
        if (r->from==1 && r->to==3 && !s->token && oso_mine_movie_rule(m,4)) {
            oso_jano_reset();
            s->root=gp_stDynamicWorld;
            s->inactive=gp_stInactiveDynamicWorld;
            s->movie=actor;
            s->ray=g_stEngineStructure.g_hMainActor;
            s->thx=m;
        } else if (r->from==3 && r->to==4 && !s->token && !oso_cut && !oso_scene_id() &&
                   !oso_movie_actor && !oso_scene_destination && !r->group && !r->event[0] &&
                   !r->destination[0] && actor==s->movie && m==s->thx && oso_mine_movie_rule(m,1) &&
                   oso_jano_playing() && oso_campaign_live(0)) {
            if (!oso_jano_resolve(s,0) || (oso_std(s->ray)->ulCustomBits&0x12000ul)!=0x12000ul) return 1;
            oso_movie_actor=65;
            strcpy(r->event,"SCENE");
            oso_dispatch(r);
            if (oso_cut && oso_cut==oso_scene_id()) s->token=oso_cut;
            else oso_movie_actor=0;
        } else if (r->from==4 && actor==s->movie && m==s->thx && oso_jano_prompt()) {
            strcpy(r->event,"END_SCENE");
            oso_dispatch(r);
            if (!oso_cut) { oso_movie_actor=0; oso_jano_reset(); }
        }
        return 1;
    }
    if (r->actor!=76 || !oso_jano_prompt()) return 0;
    if (actor!=s->menu || count!=5 || actor!=oso_mine_movie_find(76,23,30,1) ||
        !(m=oso_mine_movie_mind(actor,5,r->from,r->to,12,160))) return 1;
    if (r->from==3 && r->to==4 && oso_mine_movie_rule(m,1)) {
        s->choice=m;
        s->open=1;
        s->start=s->published=s->frame=0;
        s->selection=s->fading=s->result=s->plan=s->signal=s->written=s->requested=0;
        s->driver=(OsoJanoDriver){0};
    } else {
        s->open=0;
        if (r->from==5 && r->to==2 && s->fading && m==s->choice &&
            oso_mine_movie_rule(m,1) && oso_jano_wait() && oso_jano_row()==s->selection &&
            oso_std(s->menu)->ucHitPoints==s->selection &&
            (oso_std(s->menu)->ulCustomBits&(1ul<<28))) {
            s->result=s->selection;
            oso_jano_log("RESULT",s->result);
        }
        s->fading=r->from==4 && r->to==5 && s->selection && m==s->choice &&
                  oso_mine_movie_rule(m,4) && oso_jano_wait() && oso_jano_row()==s->selection &&
                  !(oso_std(s->menu)->ulCustomBits&(1ul<<28));
    }
    return 1;
}

/* Passive proof after confirmation. A 12 or 14 is the menu's HP, not
 * evidence the film actually consumed it. Observe the actual TextAffiche
 * fetch of 20204/5 or 20206/7 after /e113: and the native index increment. */
void oso_jano_plan(void *actor,void *node)
{
    OsoJanoChoice *s=&oso_jano;
    AI_tdstNodeInterpret *n;
    unsigned plan;
    if (!s->result || actor!=s->movie || !oso_jano_prompt() || !oso_jano_cast() ||
        !(n=oso_jano_rule_nodes(s->thx,3,6)) || (node!=n+25 && node!=n+38)) return;
    plan=s->plan ? s->plan+1 : 20192+s->result;
    if (plan>20193+s->result || !oso_mine_movie_byte(s->thx,83,eDsgVarType_0To255,4128,plan-20193))
        return;
    s->plan=plan;
    oso_jano_log("PLAN",plan);
}

void oso_jano_signal(void *actor,void *target,void *next,unsigned value)
{
    OsoJanoChoice *s=&oso_jano;
    AI_tdstNodeInterpret *n;
    if (value!=97 || s->signal || s->plan!=20207 || s->result!=14 || actor!=s->movie ||
        target!=s->receiver || !oso_jano_prompt() || !oso_jano_cast() ||
        !(n=oso_jano_rule_nodes(s->thx,3,6)) || next!=n+813 ||
        !oso_mine_movie_byte(s->thx,83,eDsgVarType_0To255,4128,14) ||
        !oso_jano_int(s->thx,96,97) || oso_std(s->receiver)->ucHitPointsMax!=97) return;
    s->signal=1;
    oso_jano_log("SIGNAL",97);
}

static int oso_jano_receiver(void *actor,void *next,unsigned index)
{
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    OsoJanoChoice *s=&oso_jano;
    return s->signal && actor==s->receiver && oso_jano_prompt() && oso_jano_cast() &&
           actor==oso_mine_movie_find(62,20,25,1) &&
           (m=oso_mine_movie_mind(actor,2,1,2,6,40)) && oso_jano_int(m,0,97) &&
           (n=oso_jano_rule_nodes(m,1,2)) && next==n+index;
}

void oso_jano_written(void *actor,void *next,void *mind,unsigned array,unsigned long index,int state)
{
    unsigned word;
    if (array==42 && index==1119 && state && !oso_jano.written && oso_jano_receiver(actor,next,154) &&
        mind && mind==oso_temple_mind(oso_credit_world()) &&
        oso_world_cell_value(34,&word) && (word&0x80000000u)) {
        oso_jano.written=1;
        oso_jano_log("WRITE",1120);
    }
}

void oso_jano_request(void *actor,void *next,const char *map)
{
    if (oso_jano.written && !oso_jano.requested && map && oso_director_map_equal(map,"ski_10") &&
        oso_jano_receiver(actor,next,171)) {
        oso_jano.requested=1;
        oso_jano_log("SKI_REQUEST",62);
    }
}
#endif
