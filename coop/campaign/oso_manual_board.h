/* GameEng.c after oso_whale.h. PC MIC_Obus_Comple, on-foot starts only.
 * The existing shell adapter owns leases, pilot succession and input. */
#ifdef OSO_MANUAL_BOARD
typedef struct {
    unsigned behavior,rules,count,hash,range,mount;
} OsoManualSite;
static const OsoManualSite oso_manual_sites[]={
    {3,2,43,0x3ac67b7au,9,0},    /* wake, d3 */
    {4,2,49,0x20d2a7a9u,9,35},   /* stopped */
    {7,4,57,0x3a6884fau,16,44},  /* runner, If4 and elapsed 500 */
    {11,5,48,0x2527d045u,12,35}  /* slowing */
};

static int oso_manual_shell(HIE_tdstSuperObject *so)
{
    const OsoShellProfile *p=oso_ride.profile;
    MS_tdxHandleToStandardGame st;
    return p && !p->automatic && (p->id==19 || p->id==34 || p->id==15 || p->id==23 || p->id==17) &&
        so && (st=oso_std(so)) && st->otObjectPersonalType==p->id-1 &&
        oso_shell_bound() && oso_director_host();
}

static const OsoManualSite *oso_manual_site(HIE_tdstSuperObject *so,AI_tdstMind *m,
                                            AI_tdstNodeInterpret **root)
{
    AI_tdstComport *table;
    unsigned b;
    if (!oso_ly_rule(m,1) || !(b=oso_shell_behavior(so,oso_ride.profile,0)) ||
        !(table=oso_mushroom_table(m->p_stIntelligence,21)) ||
        m->p_stDsgMem->p_cDsgMemBuffer[183]) return NULL;
    for (unsigned i=0;i<sizeof oso_manual_sites/sizeof *oso_manual_sites;i++) {
        const OsoManualSite *s=oso_manual_sites+i;
        if (b==s->behavior && (*root=oso_whale_root(table+b-1,s->rules,0))) return s;
    }
    return NULL;
}

/* Preserve an already captured P81 zero through a proved guest mount.
 * The caller still checks epoch, world, owner and lease. Never infer a
 * death or a restart value from the shell or a terminal pose. */
static int oso_manual_zero(void *actor)
{
    OsoShellRide *s=&oso_ride;
    OsoDeathProof *d=oso_deaths;
    if (!s->manual_zero || !s->manual_guest || !actor || actor!=s->hero ||
        actor!=oso_player_actor(1) || s->owner[0] || !(oso_life.dead&1u) ||
        oso_new_deaths || oso_life.token || !d->captured || d->finale ||
        d->actor!=actor || d->world!=gp_stDynamicWorld || d->st!=oso_std(actor) ||
        d->row.owner!=oso_owner_id(0) || d->lease!=oso_actor_generation(1) ||
        !oso_death_unchanged(d) || s->crash || !oso_manual_shell(s->shell)) return 0;
    if (s->handback)
        return s->handback==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            oso_shell_vehicle()==s->shell && g_stEngineStructure.g_hNextMainActor==actor &&
            !oso_shell_behavior(s->shell,s->profile,1);
    if (!oso_shell_behavior(s->shell,s->profile,1)) return 0;
    if (s->phase==OSO_SHELL_PENDING)
        return s->edge==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            g_stEngineStructure.g_hMainActor==actor && g_stEngineStructure.g_hNextMainActor==s->shell;
    return oso_shell_vehicle()==s->shell && !g_stEngineStructure.g_hNextMainActor &&
        s->pilot>1 && s->pilot<=4 && oso_shell_alive(s->pilot-1);
}

/* A living player one wins a simultaneous contact. Otherwise choose the
 * first eligible *touching* guest, not the lowest connected passenger. */
static int oso_manual_primary(OsoDirectPin *p,float radius)
{
    float d;
    return oso_player_actor(1)==p->primary &&
        oso_direct_measure(p,1,&d,radius,0)==1;
}

static int oso_manual_candidate(OsoDirectPin *p,float radius,int boarding)
{
    const OsoShellProfile *profile=oso_ride.profile;
    unsigned active=oso_active_roster();
    AI_tdstMind *m=oso_finish_mind(p->primary);
    AI_tdstComport *actions;
    float d;
    if (!(active&14u) || !(active&1u ? oso_player_actor(1)==p->primary && oso_actor_generation(1) :
          !!oso_reserved_main_generation(p->primary)) ||
        !oso_whale_host() || oso_control_sequence() || oso_life_wiped() ||
        !m || !(actions=oso_mushroom_table(m->p_stIntelligence,46))) return 0;
    for (unsigned seat=2;seat<=4;seat++) {
        AI_tdstMind *guest;
        int activity;
        if (!(active&oso_seat_bit(seat)) || oso_direct_measure(p,seat,&d,radius,0)!=1 ||
            !oso_mushroom_private(p->recipient,p->fixed[0])) continue;
        guest=oso_finish_mind(p->hero);
        if (boarding && ((activity=oso_key_byte(guest,115,9))<0 || activity==28 || activity==100 ||
            !guest->p_stIntelligence->p_stCurrentComport ||
            guest->p_stIntelligence->p_stCurrentComport==actions+7 ||
            oso_health_clone(seat-1,p->primary,NULL)!=p->standard)) continue;
        return oso_finish_fixed(profile->id,profile->family,profile->model,profile->personal,1)==p->controller &&
            (p->connection=oso_direct_connection(seat))!=0;
    }
    return 0;
}

/* P267's F3 operand hook. I3 is not a mount. Only substitute at the
 * d3 comparison; leave I2/I5 detonation and AI steering entirely native.
 * I4/7/11 guest contacts use a private rule below. If none qualified,
 * the original range must not admit a corpse or an unoccupied template. */
void *oso_manual_range(void *actor,void *origin,void *target,void *next)
{
    HIE_tdstSuperObject *so=actor;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    const OsoManualSite *s;
    OsoDirectPin p={0};
    float radius;
    if (!target || target!=oso_ride.hero || actor!=origin ||
        g_stEngineStructure.g_hMainActor!=target || !oso_manual_shell(so) ||
        !(m=oso_finish_mind(so)) || !(s=oso_manual_site(so,m,&n)) ||
        next!=n+s->range+1) return target;
    int player=(oso_campaign_live(1)&1u) && oso_player_actor(1)==target;
    if (s->mount || oso_ride.phase!=OSO_SHELL_IDLE || !so->hGlobalMatrix || !oso_finish_object(target) ||
        !oso_whale_tree(n,s->count,s->hash) || n[9].uParam.p_stEngObjValue!=oso_finish_object(target) ||
        n[41].uParam.pComport!=oso_mushroom_table(m->p_stIntelligence,21)+4)
        return player ? target : NULL;
    const unsigned char *field=oso_key_field(m,46,3,7,4);
    if (field!=(unsigned char *)m->p_stDsgMem->p_cDsgMemBuffer+12) return player ? target : NULL;
    memcpy(&radius,field,4);
    p.controller=so; p.primary=target; p.fixed[0]=oso_finish_object(target);
    if (radius>0 && radius<=70 && !oso_manual_primary(&p,radius) && oso_manual_candidate(&p,radius,0))
        return p.hero;
    return player ? target : NULL;
}

static AI_tdstNodeInterpret *oso_manual_macro(AI_tdstMacro *mac,unsigned count,unsigned hash)
{
    AI_tdstNodeInterpret *n;
    return mac->p_stInitTree && mac->p_stCurrentTree &&
        oso_whale_tree(n=mac->p_stInitTree->p_stNodeInterpret,count,hash) ? n : NULL;
}

static AI_tdstNodeInterpret *oso_manual_program(const OsoManualSite *s,AI_tdstMind *m,
                                               AI_tdstNodeInterpret *n,OsoDirectPin *p)
{
    AI_tdstListOfMacro *list;
    AI_tdstMacro *mac;
    AI_tdstNodeInterpret *body,*mirror,*ground,*air;
    AI_tdstComport *table=oso_mushroom_table(m->p_stIntelligence,21);
    AI_tdstMind *ray=oso_finish_mind(p->primary);
    AI_tdstComport *actions=oso_mushroom_table(ray->p_stIntelligence,46);
    AI_tdstComport *responses=oso_mushroom_table(ray->p_stReflex,16);
    unsigned runner=s->behavior==7;
    if (!oso_whale_tree(n,s->count,s->hash) || !m->p_stAIModel ||
        !(list=m->p_stAIModel->p_stListOfMacro) || list->ucNbMacro!=24 || !(mac=list->p_stMacro) ||
        n[s->range+6].uParam.pComport!=actions+7 ||
        n[s->count-2].uParam.pComport!=table+(runner ? 5 : 17) ||
        n[s->mount].uParam.p_stMacro!=mac+9 ||
        !(body=oso_manual_macro(mac+9,44,0x31ac5667u)) || !responses ||
        body[7].uParam.pComport!=responses+1 || body[10].uParam.pComport!=actions+9 ||
        !(mirror=oso_manual_macro(mac+10,9,0x392b8c16u)) ||
        !oso_whale_tree(ground=oso_whale_root(table+5,3,2),5,0xf67ef4d8u) ||
        !oso_whale_tree(air=oso_whale_root(table+12,4,3),5,0xf67ef4d8u) ||
        ground[3].uParam.p_stMacro!=mac+10 || air[3].uParam.p_stMacro!=mac+10 ||
        mirror[3].uParam.p_stEngObjValue!=p->fixed[0] || mirror[7].uParam.p_stEngObjValue!=p->fixed[0])
        return NULL;
    if (runner) {
        if (n[32].uParam.pComport!=actions+7 || !oso_credit_world() ||
            n[41].uParam.p_stEngObjValue!=oso_finish_object(oso_credit_world())) return NULL;
    } else if (n[s->range+20].uParam.p_stMacro!=mac+13 ||
        n[s->range+21].uParam.p_stMacro!=mac+3 || n[s->range+22].uParam.p_stMacro!=mac+4 ||
        !oso_manual_macro(mac+3,20,0x469693d7u) || !oso_manual_macro(mac+4,67,0x6af7d889u) ||
        (s->behavior==4 && (n[36].uParam.p_stMacro!=mac+1 || !oso_manual_macro(mac+1,7,0xa5ca07d4u))))
        return NULL;
    for (unsigned i=0;i<s->count;i++)
        if (n[i].eType==E_ti_PersoRef && !(runner && i==41) && n[i].uParam.p_stEngObjValue!=p->fixed[0])
            return NULL;
    for (unsigned i=0;i<44;i++)
        if (body[i].eType==E_ti_PersoRef && body[i].uParam.p_stEngObjValue!=p->fixed[0]) return NULL;
    return body;
}

/* These exact trees have no wait. Re-evaluate the PC predicates, including
 * I7's cadence and timer. Only reads follow the guest. Keep the native
 * template as the hidden rider when alive. Never run M10's Ray commands or
 * the d99 assignments on a dead P1. World.d15 remains a World write. */
static void oso_manual_eval(const OsoManualSite *s,OsoDirectPin *p,AI_tdstNodeInterpret *n,
                            AI_tdstNodeInterpret *body,int dead,AI_tdstGetSetParam *value)
{
    AI_tdstNodeInterpret copy[57],mount[44];
    AI_tdstTreeInterpret init={mount},cursor={mount};
    AI_tdstMacro local={&init,&cursor};
    unsigned count=0,length=0,k=s->range;
    for (unsigned i=0;i<44;i++) {
        if (dead && !(i==11 || i==12 || (i>=22 && i<28) || i>=35)) continue;
        mount[length]=body[i];
        mount[length].uwNodeToSkip=0;
        if (i==38 || i==42) mount[length].uParam.p_stEngObjValue=p->recipient;
        length++;
    }
    for (unsigned i=0;i<s->count;i++) {
        if (dead && ((i>=k+8 && i<k+13) || (s->behavior==7 && i>=34 && i<39))) continue;
        copy[count]=n[i];
        copy[count].uwNodeToSkip=0;
        if (i==k-5 || i==k || i==k+5 || i==(s->behavior==7 ? 31 : k+16))
            copy[count].uParam.p_stEngObjValue=p->recipient;
        if (i==s->mount) copy[count].uParam.p_stMacro=&local;
        count++;
    }
    fn_p_stIntelligenceEvalTreeEngine(p->controller,copy,value);
}

int oso_manual_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value)
{
    OsoShellRide *ride=&oso_ride;
    HIE_tdstSuperObject *ray=ride->hero;
    AI_tdstMind *m,*r;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *n,*body;
    const OsoManualSite *s;
    MS_tdxHandleToStandardGame st;
    OsoDirectPin p={0};
    int dead;
    if (!ray || !oso_manual_shell(so) || !(m=oso_finish_mind(so)) || m->p_stIntelligence!=ai ||
        !oso_ly_rule(m,g_ucNRule) || !(table=oso_mushroom_table(ai,21))) return 0;
    /* If16 -> M11 would replace damage with a parked player's HP, or
     * kill the vehicle outright. Includes same-traversal I7 -> I6. */
    if (ride->manual_guest && so==ride->shell &&
        (ride->phase==OSO_SHELL_PENDING || ride->phase==OSO_SHELL_RIDING) &&
        ((g_ucNRule==3 && ai->p_stCurrentComport==table+5 && tree==oso_whale_root(table+5,3,2)) ||
         (g_ucNRule==4 && ai->p_stCurrentComport==table+12 && tree==oso_whale_root(table+12,4,3))) &&
        oso_whale_tree(tree,5,0xf67ef4d8u)) return -1;
    if (ride->phase!=OSO_SHELL_IDLE || g_stEngineStructure.g_hMainActor!=ray ||
        !(s=oso_manual_site(so,m,&n)) || !s->mount || tree!=n || !so->hGlobalMatrix ||
        !(r=oso_finish_mind(ray))) return 0;
    p.primary=ray; p.fixed[0]=oso_finish_object(ray); p.controller=so;
    if (oso_manual_primary(&p,1.f) || !oso_manual_candidate(&p,1.f,1) ||
        !(body=oso_manual_program(s,m,n,&p))) return 0;
    dead=!!(oso_campaign_deaths()&1u);
    if (dead) {
        OsoHealthRow recovery;
        unsigned char *live[3];
        int zero;
        if (oso_player_actor(1)!=ray || oso_new_deaths || oso_life.token ||
            oso_life.pending!=OSO_CONTINUE || oso_life.recovery.id ||
            !oso_death_project(0,&recovery,&zero,0) || !oso_health_valid(&recovery.health) ||
            oso_health_registered(live)!=oso_deaths[0].st) return 0;
    } else {
        int activity=oso_key_byte(r,115,9);
        if (activity<0 || activity==28 || activity==100 ||
            r->p_stIntelligence->p_stCurrentComport==oso_mushroom_table(r->p_stIntelligence,46)+7 ||
            !oso_health_adult(ray,oso_std(ray),NULL)) return 0;
    }
    oso_manual_eval(s,&p,n,body,dead,value);
    /* The synchronous director edge must already have queued this mount.
     * Set preference only; prepare still requires a live, ready lease. */
    unsigned i=p.seat-1;
    st=oso_std(so);
    if (ride->phase==OSO_SHELL_PENDING && ride->shell==so && ride->edge==p.frame &&
        ride->boarding==(s->behavior!=7) && ride->owner[i]==p.owner && ride->lease[i]==p.lease &&
        g_stEngineStructure.g_hNextMainActor==so && st->ucHitPoints==p.standard->ucHitPoints &&
        st->ucHitPointsMax==p.standard->ucHitPointsMax && oso_shell_alive(i)) {
        ride->pilot=ride->manual_guest=p.seat;
        ride->manual_zero=dead;
        ride->generation[i]=p.connection;
    }
    return 1;
}
#endif
