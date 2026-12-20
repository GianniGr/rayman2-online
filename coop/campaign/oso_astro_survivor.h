/* GameEng.c, after P267. Connected, life-confirmed P1 death only.
 * The ordinary shell edge owns every lease, pilot selection and pad ticket.
 * The extra fields are cleared by the existing idle/reset aggregate writes. */
#ifdef OSO_ASTRO_SURVIVOR
static int oso_astro_macro(AI_tdstMacro *m,unsigned count,uint32_t hash)
{
    return m->p_stInitTree && m->p_stCurrentTree &&
        oso_whale_tree(m->p_stInitTree->p_stNodeInterpret,count,hash);
}

static int oso_astro_mirror(AI_tdstComport *table,AI_tdstMacro *macro,tdstEngineObject *ray)
{
    AI_tdstNodeInterpret *a=oso_whale_root(table+5,3,2);
    AI_tdstNodeInterpret *b=oso_whale_root(table+12,4,3);
    AI_tdstNodeInterpret *n;
    if (!oso_whale_tree(a,5,0xf67ef4d8u) || !oso_whale_tree(b,5,0xf67ef4d8u) ||
        a[3].uParam.p_stMacro!=macro || b[3].uParam.p_stMacro!=macro ||
        !oso_astro_macro(macro,9,0x392b8c16u)) return 0;
    n=macro->p_stInitTree->p_stNodeInterpret;
    return n[3].uParam.p_stEngObjValue==ray && n[7].uParam.p_stEngObjValue==ray;
}

/* RumbleSites inserts a command at the head of I6r1 / I13r1 only.
 * The first two rider commands of M17 also occur inline in I13. */
static AI_tdstNodeInterpret *oso_astro_drive(AI_tdstComport *c,int flying)
{
    AI_tdstNodeInterpret *n=oso_whale_root(c,flying ? 4 : 3,0);
    if (n && n->eType==E_ti_Procedure && n->uParam.lValue==514 &&
        n[1].eType==12 && n[1].uParam.lValue==(flying ? 60 : 30) &&
        n[2].eType==12 && n[2].uParam.lValue==(flying ? 1 : 2) &&
        n[3].eType==12 && !n[3].uParam.lValue) n+=4;
    return n;
}

static int oso_astro_positions(AI_tdstComport *table,AI_tdstMacro *mac,tdstEngineObject *ray)
{
    AI_tdstNodeInterpret *drive=oso_astro_drive(table+5,0),*fly=oso_astro_drive(table+12,1),*pose;
    if (!oso_whale_tree(drive,179,0x1a8af5c0u) || drive[2].uParam.p_stMacro!=mac+16 ||
        !oso_astro_macro(mac+16,131,0x01bf8caeu) || !oso_whale_tree(fly,176,0xab0b5049u)) return 0;
    pose=mac[16].p_stInitTree->p_stNodeInterpret;
    return pose[1].uParam.p_stEngObjValue==ray && pose[4].uParam.p_stEngObjValue==ray &&
           fly[5].uParam.p_stEngObjValue==ray && fly[8].uParam.p_stEngObjValue==ray;
}

/* Preserve the camera and steering in both trees, without dragging the
 * dead adult along. No substitution of the staged guest for an actor write. */
int oso_astro_pose(HIE_tdstSuperObject *so,AI_tdstNodeInterpret *n)
{
    OsoShellRide *s=&oso_ride;
    AI_tdstMind *mind;
    AI_tdstComport *table,*current;
    AI_tdstNodeInterpret *root;
    AI_tdstMacro *macro;
    if (!s->astro || so!=s->shell || so!=oso_shell_vehicle() || g_ucNRule!=1 || ucIsInSchedule ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Astro_00") ||
        !(mind=oso_finish_mind(so)) || mind->p_stIntelligence!=g_p_stIntelligence ||
        !(table=oso_mushroom_table(g_p_stIntelligence,21))) return 0;
    current=g_p_stIntelligence->p_stCurrentComport;
    if (current==table+12 && !g_ucIsInMacro) {
        root=oso_astro_drive(current,1);
        if (!root || n!=root+4 || !oso_whale_tree(root,176,0xab0b5049u)) return 0;
    } else if (!(current==table+5 && g_ucIsInMacro==1 && (root=oso_astro_drive(current,0)) &&
        g_p_stTreeMacro==root+2 && (macro=root[2].uParam.p_stMacro) &&
        macro->p_stInitTree && n==macro->p_stInitTree->p_stNodeInterpret &&
        oso_whale_tree(n,131,0x01bf8caeu))) return 0;
    return n[1].uParam.p_stEngObjValue==oso_finish_object(s->hero) &&
           n[4].uParam.p_stEngObjValue==n[1].uParam.p_stEngObjValue;
}

/* PC I4r1 has no wait. Keep its actual d9, distance and I8 predicates.
 * Drop the dead rider's d99 assignment and the disallowed d9=100 arm.
 * Only M10's shell commands survive: P83(Me), d32/d24, P0 and P6. Neither
 * adult is a target of an AI change, relocation, visibility or HP setter. */
static void oso_astro_mount(OsoDirectPin *p,AI_tdstNodeInterpret *n,
                            AI_tdstNodeInterpret *m,AI_tdstGetSetParam *value)
{
    AI_tdstNodeInterpret rule[36],body[17];
    AI_tdstTreeInterpret init={body},cursor={body};
    AI_tdstMacro mount={&init,&cursor};
    memcpy(rule,n,17*sizeof *n);
    memcpy(rule+17,n+30,19*sizeof *n);
    memcpy(body,m+11,2*sizeof *m);
    memcpy(body+2,m+22,6*sizeof *m);
    memcpy(body+8,m+35,9*sizeof *m);
    for (unsigned i=0;i<36;i++) {
        rule[i].uwNodeToSkip=0;
        if (rule[i].eType==E_ti_PersoRef) rule[i].uParam.p_stEngObjValue=p->recipient;
    }
    for (unsigned i=0;i<17;i++) body[i].uwNodeToSkip=0;
    body[11].uParam.p_stEngObjValue=body[15].uParam.p_stEngObjValue=p->recipient;
    rule[22].uParam.p_stMacro=&mount;
    fn_p_stIntelligenceEvalTreeEngine(p->controller,rule,value);
}

/* After seats_apply, a real pilot loss has both a vacancy and an empty
 * slot. A reservation retains only the original lease. An explicit leave
 * or expiry retires that too. Never dereference the retired pilot. */
static int oso_astro_vacancy(const OsoShellRide *s,unsigned i)
{
    unsigned long owner=oso_owner_id(i);
    return s->phase==OSO_SHELL_RIDING && i+1==s->astro && s->lease[i] &&
        (s->vacant&(1u<<i)) && !s->native->slot[i].actor && !s->native->slot[i].lease &&
        (owner ? owner==s->owner[i] && s->native->reserved[i]==s->lease[i] &&
                 !oso_returns[i].dead : !s->native->reserved[i]);
}

/* Only P1 is dead. The contacting pilot is the only permitted absence.
 * The remaining guests must all be live, original owners and leases. */
static int oso_astro_party(const OsoShellRide *s)
{
    unsigned mask=oso_active_roster();
    if (!(mask&1u) || !(mask&14u) || (mask&~15u) || mask!=oso_life.roster ||
        oso_life.dead!=1 || oso_new_deaths || oso_life.token || oso_life.recovery.id ||
        oso_life.pending!=OSO_CONTINUE || (oso_fresh_clones()&mask)) return 0;
    for (unsigned i=1;i<4;i++) {
        unsigned bit=1u<<i;
        if (!(mask&bit)) {
            if (s->owner[i] && !oso_astro_vacancy(s,i)) return 0;
            continue;
        }
        if (s->phase!=OSO_SHELL_IDLE && ((s->vacant&bit) || !oso_shell_alive(i))) return 0;
        if (!oso_health_clone(i,s->hero,NULL)) return 0;
    }
    return 1;
}

/* P283 priority: first eligible contact in seat order, not first ready
 * passenger. Read the one complete driver snapshot only for the winner;
 * a failed binding never passes priority to another guest. */
static int oso_astro_contact(OsoDirectPin *p,AI_tdstComport *actions,unsigned long sockets[4])
{
    float distance;
    for (unsigned seat=2;seat<=4;seat++) {
        AI_tdstMind *guest;
        int activity;
        if (oso_direct_measure(p,seat,&distance,1.f,0)!=1 ||
            !oso_mushroom_private(p->recipient,p->fixed[0]) ||
            !(guest=oso_finish_mind(p->hero)) || (activity=oso_key_byte(guest,115,9))<0 ||
            activity==28 || activity==100 || !guest->p_stIntelligence->p_stCurrentComport ||
            guest->p_stIntelligence->p_stCurrentComport==actions+7) continue;
        extern FILE *oso_open_driver_snapshot(void);
        unsigned long owners[4];
        FILE *f=oso_open_driver_snapshot();
        if (!f) return 0;
        for (unsigned i=0;i<4;i++) owners[i]=oso_owner_id(i);
        int ok=oso_driver_binding(f,oso_active_roster(),owners,sockets);
        if (fclose(f) || !ok) return 0;
        p->connection=sockets[seat-1];
        return p->connection!=0;
    }
    return 0;
}

/* Intell.c, fresh rules only. Negative means finish just this rule. */
int oso_astro_dead_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                        AI_tdstNodeInterpret *n,AI_tdstGetSetParam *value)
{
    OsoShellRide *s=&oso_ride;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind,*r;
    AI_tdstComport *table,*actions;
    AI_tdstListOfMacro *list;
    AI_tdstMacro *mac;
    AI_tdstNodeInterpret *m;
    HIE_tdstSuperObject *ray=s->hero;
    OsoHealthRow recovery;
    unsigned long sockets[4];
    unsigned i;
    int zero;
    if (!ray || !so || !(st=oso_std(so)) || st->otObjectPersonalType!=13 ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Astro_00") ||
        !oso_director_host() || !oso_shell_bound() ||
        !(mind=oso_finish_mind(so)) || mind->p_stIntelligence!=ai ||
        !oso_ly_rule(mind,g_ucNRule) || !(table=oso_mushroom_table(ai,21))) return 0;

    /* I6r3 and I13r4 are exclusively K5(1) -> M11. Recopying the
     * pilot would repair damage; recopying Ray would zero the hull.
     * Block the copy even if the original driver has since disconnected. */
    if (s->astro && so==s->shell && s->phase==OSO_SHELL_RIDING &&
        ((g_ucNRule==3 && ai->p_stCurrentComport==table+5 && n==oso_whale_root(table+5,3,2)) ||
         (g_ucNRule==4 && ai->p_stCurrentComport==table+12 && n==oso_whale_root(table+12,4,3))) &&
        oso_whale_tree(n,5,0xf67ef4d8u))
        return -1;

    if (g_ucNRule!=1 || s->phase!=OSO_SHELL_IDLE || g_stEngineStructure.g_hMainActor!=ray ||
        !(oso_campaign_deaths()&1u) || !(oso_active_roster()&1u) ||
        oso_shell_behavior(so,s->profile,0)!=4 || n!=oso_whale_root(table+3,2,0)) return 0;
    /* Never fall back to physical contact by the dead body. No speculative
     * boarding on zero HP, a pending death, spectator, or held identity. */
    if (!oso_whale_host() || oso_control_sequence() || !so->hGlobalMatrix ||
        st->ucHitPoints || st->ucHitPointsMax || mind->p_stDsgMem->p_cDsgMemBuffer[183] ||
        oso_player_actor(1)!=ray || !oso_astro_party(s) || !oso_whale_tree(n,49,0x20d2a7a9u) ||
        !(r=oso_finish_mind(ray)) || !(actions=oso_mushroom_table(r->p_stIntelligence,46)) ||
        n[15].uParam.pComport!=actions+7 || n[47].uParam.pComport!=table+17 ||
        !mind->p_stAIModel || !(list=mind->p_stAIModel->p_stListOfMacro) ||
        list->ucNbMacro!=24 || !(mac=list->p_stMacro) ||
        n[30].uParam.p_stMacro!=mac+3 || n[31].uParam.p_stMacro!=mac+4 ||
        n[35].uParam.p_stMacro!=mac+9 || n[36].uParam.p_stMacro!=mac+1 ||
        !oso_astro_macro(mac+3,20,0x469693d7u) || !oso_astro_macro(mac+4,67,0x6af7d889u) ||
        !oso_astro_macro(mac+1,7,0xa5ca07d4u) || !oso_astro_macro(mac+9,44,0x31ac5667u)) return -1;
    OsoDirectPin p={0};
    p.controller=so;
    p.primary=ray;
    p.fixed[0]=oso_finish_object(ray);
    m=mac[9].p_stInitTree->p_stNodeInterpret;
    for (i=0;i<49;i++) if (n[i].eType==E_ti_PersoRef &&
        n[i].uParam.p_stEngObjValue!=p.fixed[0]) return -1;
    for (i=0;i<44;i++) if (m[i].eType==E_ti_PersoRef &&
        m[i].uParam.p_stEngObjValue!=p.fixed[0]) return -1;
    if (!oso_astro_contact(&p,actions,sockets) ||
        !oso_astro_mirror(table,mac+10,p.fixed[0]) || !oso_astro_positions(table,mac,p.fixed[0]) ||
        oso_finish_fixed(14,11,13,"MIC_ObusViolent",1)!=so ||
        !oso_death_project(0,&recovery,&zero,0) || oso_deaths[0].actor!=ray ||
        !oso_health_valid(&recovery.health)) return -1;
    unsigned char *live[3];
    if (oso_health_registered(live)!=oso_deaths[0].st) return -1;
    oso_astro_mount(&p,n,m,value);
    i=p.seat-1;
    if (s->phase==OSO_SHELL_PENDING && s->boarding && s->shell==so && s->edge==p.frame &&
        !s->owner[0] && s->owner[i]==p.owner && s->lease[i]==p.lease &&
        g_stEngineStructure.g_hNextMainActor==so && oso_shell_alive(i) &&
        st->ucHitPoints==p.standard->ucHitPoints && st->ucHitPointsMax==p.standard->ucHitPointsMax) {
        /* Preference only. Prepare and inputs still require the regular
         * lease, readiness, socket and committed sample after I18. */
        s->pilot=s->astro=p.seat;
        s->astro_driver=p.hero;
        s->generation[i]=s->astro_socket=p.connection;
        s->astro_cap=st->ucHitPointsMax;
        /* Witness the first remaining passenger from the same atomic
         * snapshot. Only the normal ride election can make them pilot. */
        for (unsigned j=1;j<4;j++) if (j!=i && s->owner[j]) {
            MS_tdxHandleToStandardGame guest=oso_health_clone(j,ray,NULL);
            if (guest && sockets[j] && oso_shell_alive(j)) {
                s->astro_relief=j+1;
                s->astro_relief_driver=oso_player_actor(j+1);
                s->astro_relief_socket=sockets[j];
                s->astro_relief_cap=guest->ucHitPointsMax;
            }
            break;
        }
    }
    return 1;
}

/* A native main swap normally retires P81. Keep only the already captured
 * unchanged zero for the same dead seat across one native pilot loss.
 * No new death proof, health row, input ticket or eligibility is issued. */
static int oso_astro_zero(void *actor)
{
    OsoShellRide *s=&oso_ride;
    OsoDeathProof *d=oso_deaths;
    unsigned i=s->astro-1;
    if (i>=4 || !i || actor!=s->hero || actor!=oso_player_actor(1) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Astro_00") ||
        !oso_shell_bound() || s->crash || s->handback || s->owner[0] || !s->owner[i] ||
        !oso_astro_party(s) || s->generation[i]!=s->astro_socket ||
        !d->captured || d->finale || d->actor!=actor || d->st!=oso_std(actor) ||
        !oso_health_shape(d->actor,d->st) || d->actor->hFatherDyn!=gp_stDynamicWorld ||
        !(d->st->ucMiscFlags&GAM_C_Active) || (d->st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        d->world!=gp_stDynamicWorld || d->row.owner!=oso_owner_id(0) ||
        d->lease!=oso_actor_generation(1) || !oso_death_unchanged(d) ||
        !oso_shell_behavior(s->shell,s->profile,1)) return 0;
    if (oso_active_roster()&(1u<<i)) {
        if (s->pilot!=s->astro || s->astro_driver!=oso_player_actor(i+1)) return 0;
    } else {
        unsigned j=s->astro_relief-1;
        if (!j || j>=4 || s->pilot!=j+1 || !s->astro_relief_socket ||
            s->generation[j]!=s->astro_relief_socket ||
            s->astro_relief_driver!=oso_player_actor(j+1)) return 0;
    }
    if (s->phase==OSO_SHELL_PENDING)
        return s->edge==oso_finish_now() && g_stEngineStructure.g_hMainActor==actor &&
               g_stEngineStructure.g_hNextMainActor==s->shell;
    return oso_shell_vehicle()==s->shell && !g_stEngineStructure.g_hNextMainActor;
}

/* Do not enter #19 with an unexportable P81 or a stale held P78 sample.
 * No held cache is created here: late arrivals without a row stay absent
 * from the transfer, just as in the ordinary survivor exporter. */
static int oso_astro_relief_rows(const OsoShellRide *s)
{
    unsigned i=s->astro-1;
    const OsoHealthGuest *held=oso_health_visit.guest+i;
    const OsoExitParty *party=&oso_exit_party;
    const OsoDeathProof *d=oso_deaths;
    unsigned char *live[3];
    if (!d->epoch || d->epoch!=oso_health_context(1) || d->epoch!=party->epoch ||
        party->active!=oso_active_roster() || party->dead!=1 || party->step!=oso_sim ||
        party->main!=s->shell || party->seat[0].spectator || !oso_exit_same(party->seat,0) ||
        party->seat[0].recovery.owner!=d->row.owner || !oso_health_valid(&d->row.health) ||
        memcmp(&party->seat[0].recovery.health,&d->row.health,sizeof d->row.health) ||
        oso_health_registered(live)!=d->st) return 0;
    if (oso_owner_id(i) && held->row.owner &&
        (held->row.owner!=s->owner[i] || held->lease!=s->lease[i] || !held->observed ||
         held->row.health.c!=s->astro_cap || !oso_health_valid(&held->row.health))) return 0;
    for (unsigned j=1;j<4;j++) {
        const OsoHealthGuest *guest=oso_health_visit.guest+j;
        if (!oso_exit_same(party->seat+j,j) || ((party->active&(1u<<j)) &&
            guest->row.owner==s->owner[j] && guest->lease!=s->lease[j])) return 0;
    }
    return 1;
}

/* #19 range (0), first authenticated save operand (1), subsequent
 * read/dispatch/export checks (2). Charge the lesser H exactly once. */
static int oso_astro_finish(int stage)
{
    OsoShellRide *s=&oso_ride;
    OsoFinish *f=&oso_finish;
    MS_tdxHandleToStandardGame hull,pilot;
    unsigned i=f->seat-1,relief=f->seat!=s->astro;
    if (!s->astro) return 1;
    if (!i || i>=4 || f->map!=19 || f->shell!=s->shell || f->seat!=s->pilot ||
        f->pilot!=oso_player_actor(f->seat) || f->connection!=s->generation[i] ||
        f->owner!=s->owner[i] || f->lease!=s->lease[i] ||
        !oso_astro_zero(s->hero) || s->boarding ||
        (relief && !oso_astro_relief_rows(s)) ||
        !(hull=oso_std(s->shell)) || !hull->ucHitPoints ||
        !(pilot=oso_health_clone(i,s->hero,NULL)) ||
        hull->ucHitPointsMax!=s->astro_cap ||
        pilot->ucHitPointsMax!=(relief ? s->astro_relief_cap : s->astro_cap) ||
        hull->ucHitPoints>hull->ucHitPointsMax) return 0;
    if (stage==1) {
        if (oso_direct_connection(f->seat)!=f->connection) return 0;
        if (pilot->ucHitPoints>hull->ucHitPoints)
            fn_vStandardGameSetHitPoints(pilot,hull->ucHitPoints);
    }
    return !stage || pilot->ucHitPoints<=hull->ucHitPoints;
}

static int oso_astro_caller(void *caller)
{
    OsoShellRide *s=&oso_ride;
    if (!s->astro) return 1;
    if (s->astro_request!=1 || caller!=oso_finish.controller || oso_finish.frame!=oso_finish_now()) {
        s->astro_request=0;
        return 0;
    }
    s->astro_request=2;
    return 1;
}

/* Only the authenticated #19 request may explain a vehicle main to the
 * existing survivor exporter. Its normal registered adult, death row,
 * participants, clock and live clone checks still run. */
static int oso_astro_departure(void *main,void *adult,const char *target)
{
    OsoShellRide *s=&oso_ride;
    OsoFinish *f=&oso_finish;
    return s->astro && s->astro_request==2 && main==s->shell && adult==s->hero &&
        target && oso_director_map_equal(target,"Astro_10") && f->phase==MF_SPENT &&
        f->frame==oso_finish_now() && oso_astro_finish(2) &&
        oso_direct_connection(f->seat)==f->connection &&
        f->hp==oso_std(f->pilot)->ucHitPoints && f->hp==oso_std(f->pilot)->ucSaveHitPoints;
}
#endif
