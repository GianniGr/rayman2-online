#ifndef OSO_BAST10_H
#define OSO_BAST10_H
#ifdef RAYMAN2_REGRESS
/* GameEng.c, after the combat and Plum adapters. The array is in #67's
 * d1..4/channel order, not personal-ID or switch-name order. */
static const struct {
    int id,family,model;
    const char *group,*name;
} oso_bast10_sites[]={
    {61,26,35,"interrupteur","STN_SaveSwitch"},
    {62,26,35,"interrupteur","STN_SaveSwitch"},
    {63,26,35,"interrupteur","STN_SaveSwitch"},
    {60,26,35,"interrupteur","STN_SaveSwitch"},
    {67,27,37,"lumiere","JEZ_lumiere"},
    {21,15,20,"porte","CHR_Porte"}
};

static int oso_bast10_id(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st;
    char name[16];
    if (strcmp(g_stEngineStructure.szLevelName,"Bast_10") || !(st=oso_std(so)) ||
        st->otObjectPersonalType<0 || st->otObjectPersonalType>=C_AlwaysObjectType ||
        (st->ucMiscFlags&GAM_C_Always) || st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded ||
        fn_h_StandardGameGetSuperObject(st)!=so) return 0;
    for (int i=0;i<6;i++) {
        if (st->otObjectPersonalType!=oso_bast10_sites[i].id-1 ||
            st->otObjectFamilyType!=oso_bast10_sites[i].family ||
            st->otObjectModelType!=oso_bast10_sites[i].model) continue;
        oso_type_label(name,st->otObjectFamilyType,0);
        if (strcmp(name,oso_bast10_sites[i].group)) return 0;
        oso_type_label(name,st->otObjectModelType,1);
        return strcmp(name,oso_bast10_sites[i].name) ? 0 : oso_bast10_sites[i].id;
    }
    return 0;
}

static int oso_bast10_host(void)
{
    const char *n;
    return !oso_seat() && gp_stDynamicWorld && oso_impact_online() &&
        !strcmp(g_stEngineStructure.szLevelName,"Bast_10") &&
        (n=getenv("OSO_PLAYERS")) && *n>='2' && *n<='4' && !n[1];
}

static int oso_bast10_bit(HIE_tdstSuperObject *so)
{
    return !!(oso_std(so)->ulCustomBits&GAM_C_CustBitAIUser1);
}

static int oso_bast10_bool(AI_tdstMind *m,unsigned count,unsigned i)
{
    const unsigned char *p=oso_key_field(m,count,i,eDsgVarType_Boolean,1);
    return p && *p<=1 ? *p : -1;
}

/* I1 also drains HitByCollider, without operating the switch. Accept a
 * player receipt only from I2; no visibility, range or priority proxy. */
static int oso_bast10_input(HIE_tdstSuperObject *so)
{
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *n;
    int id=oso_bast10_id(so);
    if (id<60 || id>63 || !oso_bast10_host() || so->hFatherDyn!=gp_stDynamicWorld ||
        (oso_std(so)->ucMiscFlags&7)!=6 || !(m=oso_key_mind(so)) ||
        !(ai=m->p_stIntelligence) || oso_barrel_rule(ai)!=2 || !oso_mushroom_table(ai,3) ||
        oso_bast10_bool(m,4,0) || oso_bast10_bit(so) || AI_M_GetNbRules(ai)!=1 ||
        !AI_M_GetRules(ai) || !(n=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0)))) return 0;
    for (int i=0;i<27;i++) if (!n[i].ucDepth) return 0;
    return n[1].eType==1 && n[1].uParam.lValue==66 && n[14].eType==11 &&
        !n[14].uParam.lValue && n[17].eType==12 && n[17].uParam.lValue==28 &&
        n[26].eType==28 && n[26].uParam.pComport==oso_mushroom_table(ai,3)+2 &&
        n[27].eType==8 && !n[27].ucDepth;
}

typedef struct {
    HIE_tdstSuperObject *so[6];
    unsigned set,consumed;
    int signal;
} OsoBast10Graph;

/* Inspect the loaded pointer-width DSG slots. A null link is meaningful
 * only opposite its own latched input. Never follow a DSG-supplied pointer. */
static int oso_bast10_link(AI_tdstMind *m,unsigned count,unsigned field,
                           HIE_tdstSuperObject *expected)
{
    HIE_tdstSuperObject *link;
    const unsigned char *p=oso_key_field(m,count,field,eDsgVarType_Perso,sizeof link);
    if (!p) return -1;
    memcpy(&link,p,sizeof link);
    return link==expected ? 1 : !link ? 0 : -1;
}

static int oso_bast10_graph(OsoBast10Graph *g)
{
    AI_tdstMind *light;
    int phase,remaining=0;
    *g=(OsoBast10Graph){0};
    if (!gp_stDynamicWorld) return 0;
    for (HIE_tdstSuperObject *s=gp_stDynamicWorld->hFirstElementDyn;s;s=s->hNextBrotherDyn) {
        int id=oso_bast10_id(s);
        if (!id) continue;
        if (s->hFatherDyn!=gp_stDynamicWorld || (oso_std(s)->ucMiscFlags&7)!=6 ||
            !oso_key_mind(s)) return 0;
        for (int i=0;i<6;i++) if (id==oso_bast10_sites[i].id) {
            if (g->so[i]) return 0;
            g->so[i]=s;
        }
    }
    for (int i=0;i<6;i++) if (!g->so[i]) return 0;
    light=oso_key_mind(g->so[4]);
    phase=oso_barrel_rule(light->p_stIntelligence);
    if (phase<1 || phase>7 ||
        oso_bast10_link(oso_key_mind(g->so[5]),8,0,g->so[4])!=1) return 0;
    for (int i=0;i<4;i++) {
        int valid=oso_bast10_link(light,9,i+1,g->so[i]);
        int set=oso_bast10_bool(oso_key_mind(g->so[i]),4,0);
        if (valid<0 || set!=oso_bast10_bit(g->so[i]) || (!valid && !set)) return 0;
        if (set) g->set|=1u<<i;
        if (!valid) g->consumed|=1u<<i;
        remaining+=valid;
    }
    g->signal=oso_bast10_bit(g->so[4]);
    if (phase>=2 && phase<=4 && oso_key_byte(light,9,5)!=remaining) return 0;
    if (phase==6 && oso_key_byte(light,9,6)!=4-remaining) return 0;
    if (g->signal && (remaining || (phase!=3 && phase!=4 &&
        !(phase==6 && oso_key_byte(light,9,6)==4)))) return 0;
    return 1;
}

typedef struct {
    HIE_tdstSuperObject *world,*hero,*light;
    tdstEngineObject *object;
    AI_tdstMind *mind;
    const unsigned char *control;
    unsigned long owner;
    uint64_t lease;
    unsigned seat;
    int locked;
} OsoBast10Pin;
static OsoBast10Pin oso_bast10_pin;
static OsoGuestSwitch oso_bast10_display;
void *oso_bast10_running;
static AI_tdstNodeInterpret *oso_bast10_root;

static int oso_bast10_same(const OsoBast10Pin *p)
{
    return p->seat && gp_stDynamicWorld==p->world && p->hero==oso_player_actor(p->seat) &&
        p->owner==oso_owner_id(p->seat-1) && p->lease==oso_actor_generation(p->seat) &&
        p->object==HIE_fn_hGetSuperObjectObject(p->hero) && p->mind==oso_key_mind(p->hero) &&
        p->control==oso_key_field(p->mind,115,16,eDsgVarType_Boolean,1);
}

/* Drop/death: unwind only the exact body still in our native hold.
 * A freed slot, a replacement, a death behavior or a new scene is never
 * a target for I4's suspended tail. Teardown merely forgets addresses. */
static void oso_bast10_forget(void *hero)
{
    OsoBast10Pin *p=&oso_bast10_pin;
    if (hero && hero!=p->hero) return;
    if (!hero) oso_bast10_display=(OsoGuestSwitch){0};
    if (hero && p->locked && oso_bast10_same(p) &&
        oso_barrel_rule(p->mind->p_stIntelligence)==21 &&
        oso_barrel_rule(p->mind->p_stReflex)==2 && *p->control<=1) {
        AI_tdstIntelligence *ai=p->mind->p_stIntelligence,*r=p->mind->p_stReflex;
        if (ai->p_stActionTable && r->p_stActionTable &&
            oso_mushroom_table(ai,46) && oso_mushroom_table(r,16)) {
            unsigned char one=1;
            memcpy((void *)p->control,&one,1);
            fn_ucChangeComportIntell(ai,oso_mushroom_table(ai,46)+1);
            fn_ucChangeComportIntell(r,oso_mushroom_table(r,16)+3);
        }
    }
    *p=(OsoBast10Pin){0};
}

static void oso_bast10_tick(void)
{
    OsoBast10Pin *p=&oso_bast10_pin;
    if (p->seat && (!oso_bast10_host() || !oso_bast10_same(p) ||
        !oso_mushroom_live(p->seat,p->hero))) oso_bast10_forget(p->hero);
}

static void oso_bast10_bind(unsigned seat)
{
    HIE_tdstSuperObject *hero=oso_player_actor(seat);
    AI_tdstMind *m=oso_key_player(seat,hero);
    const unsigned char *d=oso_key_field(m,115,16,eDsgVarType_Boolean,1);
    if (!d || *d>1 || oso_shell_staged(hero) || oso_ski_staged(hero) || oso_mine_staged(hero))
        return;
    oso_bast10_pin=(OsoBast10Pin){gp_stDynamicWorld,hero,NULL,HIE_fn_hGetSuperObjectObject(hero),
        m,d,oso_owner_id(seat-1),oso_actor_generation(seat),seat,0};
}

static void oso_bast10_react(HIE_tdstSuperObject *so)
{
    int id=oso_bast10_id(so);
    if (!id || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) goto ordinary;
    if (oso_seat()) return; /* No local collision, counter, hero lock or door script. */
    if (!oso_bast10_host()) goto ordinary;
    if (oso_bast10_input(so)) {
        OsoImpact *hit=&oso_switch_hit;
        hit->actor=NULL;
        oso_plum_key_react(so);
        if (oso_bast10_id(so)==id && oso_bast10_bool(oso_key_mind(so),4,0)==1 &&
            oso_bast10_bit(so) && oso_barrel_rule(oso_key_mind(so)->p_stIntelligence)==3 &&
            !oso_bast10_pin.locked) {
            /* Keep only the most recent distinct native edge. Never carry
             * an earlier shooter through an unattributed fourth hit. */
            oso_bast10_forget(NULL);
            if (hit->actor==so && hit->frame==GAM_g_ulEngineTrameNumber &&
                oso_impact_matches(hit,so,M_GetMSHandle(so,CollSet),hit->priority) &&
                oso_report_current(hit) && oso_live_shooter(hit->owner))
                oso_bast10_bind(hit->owner);
        }
        if (hit->actor==so) hit->actor=NULL;
        return;
    }
    if (id==21 && (oso_std(so)->ucMiscFlags&GAM_C_TooFar) && oso_key_mind(so) &&
        !oso_party_paused() && !oso_scene_active() && !oso_reconnecting() && !oso_team_wipe() &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu) {
        int phase=oso_barrel_rule(oso_key_mind(so)->p_stIntelligence);
        OsoBast10Graph g;
        if ((phase==5 || phase==6) && oso_bast10_graph(&g) && g.so[5]==so && g.signal) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            fn_vStandardGameSetTooFar(st,FALSE);
            oso_plum_key_react(so);
            if (oso_std(so)==st) fn_vStandardGameSetTooFar(st,TRUE);
            return;
        }
    }
ordinary:
    oso_plum_key_react(so);
}

/* Only these nine literal operands, inside the original #67 rule. Do
 * not copy a yielding script: the native Wait stores its node pointer. */
void *oso_bast10_ref(void *actor,AI_tdstNodeInterpret *n,void *original)
{
    OsoBast10Pin *p=&oso_bast10_pin;
    if (actor && actor==oso_bast10_running && actor==p->light && oso_bast10_root &&
        original && n->eType==23 && n->uParam.p_stEngObjValue==original &&
        (n==oso_bast10_root+2 || n==oso_bast10_root+(p->locked ? 7 : 9) ||
         n==oso_bast10_root+13 || n==oso_bast10_root+16 ||
         (!p->locked && n==oso_bast10_root+19))) return p->object;
    return original;
}

static int oso_bast10_script(AI_tdstNodeInterpret *n,int lock,OsoBast10Pin *p)
{
    AI_tdstComport *a=oso_mushroom_table(p->mind->p_stIntelligence,46);
    AI_tdstComport *r=oso_mushroom_table(p->mind->p_stReflex,16);
    void *main=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor);
    int end=lock ? 26 : 21;
    const char *depth=lock ? "12331232344323323323342323" : "123312344323233233233";
    if (!a || !r || !main) return 0;
    for (int i=0;i<end;i++) if (n[i].ucDepth!=depth[i]-'0') return 0;
#define B10_OP(i,k,v) (n[i].eType==(k) && n[i].uParam.lValue==(v))
#define B10_HERO(i) (n[i].eType==23 && n[i].uParam.p_stEngObjValue==main)
#define B10_AI(i,t) (n[i].eType==28 && n[i].uParam.pComport==(t))
    return !n[end].ucDepth && n[end].eType==8 && B10_OP(0,0,0) && B10_HERO(2) &&
        B10_OP(4,0,8) && B10_OP(12,4,67) && B10_HERO(13) && B10_AI(14,a+(lock ? 20 : 1)) &&
        B10_OP(15,4,68) && B10_HERO(16) && B10_AI(17,r+(lock ? 1 : 3)) &&
        (lock ? (B10_OP(1,1,69) && B10_AI(3,r+3) && B10_OP(5,4,115) && n[6].eType==30 &&
                 B10_OP(7,2,11) && B10_OP(8,2,12) &&
                 B10_HERO(9) && B10_OP(10,11,16) && B10_OP(11,12,0) &&
                 B10_OP(18,2,24) && B10_HERO(19) && B10_OP(20,4,72) &&
                 n[21].eType==24 && n[21].uParam.tdxstHandleToState &&
                 n[21].uParam.tdxstHandleToState->p_stAnim &&
                 n[21].uParam.tdxstHandleToState->p_stAnim->uwNumOfA3dGENERAL==163 &&
                 n[21].uParam.tdxstHandleToState->p_stAnim->uwNumberOfFrames==50 &&
                 B10_OP(22,4,88) && B10_OP(23,12,1) &&
                 B10_OP(24,4,69) && B10_AI(25,oso_mushroom_table(oso_key_mind(p->light)->p_stIntelligence,7)+3))
              : (B10_OP(1,2,24) && B10_OP(3,1,106) && B10_OP(5,2,11) && B10_OP(6,2,12) &&
                 B10_HERO(7) && B10_OP(8,11,16) && B10_OP(9,12,1) &&
                 B10_OP(10,5,0) && B10_OP(11,12,100) && B10_OP(18,4,174) &&
                 B10_OP(19,12,17) && B10_OP(20,12,1)));
#undef B10_AI
#undef B10_HERO
#undef B10_OP
}

int oso_bast10_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int start)
{
    OsoBast10Pin *p=&oso_bast10_pin;
    OsoBast10Graph g;
    AI_tdstNodeInterpret *root;
    int phase,lock;
    if (oso_bast10_id(so)!=67 || !oso_bast10_host() || !oso_key_mind(so) ||
        ai!=oso_key_mind(so)->p_stIntelligence) return 0;
    phase=oso_barrel_rule(ai);
    if (phase!=3 && phase!=4) return 0; /* I1/5/6 startup, M0..4 and I2/7 are entirely native. */
    lock=phase==3;
    if (oso_bast10_running || !oso_mushroom_table(ai,7) || AI_M_GetNbRules(ai)!=1 ||
        !AI_M_GetRules(ai) || !(root=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0))) ||
        (start ? tree!=root : lock || tree!=root+10) || !g_stEngineStructure.g_hMainActor ||
        !oso_bast10_graph(&g) || !g.signal || so!=g.so[4] ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_scene_active() ||
        oso_reconnecting() || oso_team_wipe()) return -1;
    oso_bast10_tick();
    if (lock) {
        /* Missing or expired proof leaves the already-raised native door
         * signal alone. Never borrow P1 for an unattributed last contact. */
        if (!p->seat || p->locked || *p->control!=1 ||
            (oso_std(p->hero)->ulCustomBits&GAM_C_CustBitNoAI))
            return -1;
        p->light=so;
    } else if (!p->locked || p->light!=so || *p->control!=(unsigned)!start ||
               oso_barrel_rule(p->mind->p_stIntelligence)!=21 ||
               oso_barrel_rule(p->mind->p_stReflex)!=2) return -1;
    if (!oso_bast10_same(p) || oso_key_player(p->seat,p->hero)!=p->mind ||
        !oso_bast10_script(root,lock,p)) return -1;
    oso_bast10_running=so;
    oso_bast10_root=root;
    fn_p_stIntelligenceEvalTreeEngine(so,tree,value);
    oso_bast10_root=NULL;
    oso_bast10_running=NULL;
    if (lock && oso_bast10_same(p) && !*p->control) {
        p->locked=1;
        if (oso_barrel_rule(ai)!=4) oso_bast10_forget(p->hero);
    } else if (!lock && (oso_std(so)->ulCustomBits&GAM_C_CustBitNoAI))
        oso_bast10_forget(NULL);
    return 1;
}

/* DETAILS uses two present Booleans on these six unbound actors. The
 * first is a contact, the second is native consumption. On the door
 * they describe the observed clip, never an instruction to run I6. */
enum { B10_OFF=5, B10_HIT=7, B10_USED=15, B10_CLOSED=5, B10_EARLY=7,
       B10_LATE=13, B10_OPEN=15 };

static int oso_bast10_door(HIE_tdstSuperObject *so)
{
    AI_tdstMind *m=oso_key_mind(so);
    MS_tdxHandleTo3dData data=M_GetMSHandle(so,3dData);
    int phase=oso_barrel_rule(m->p_stIntelligence),d=oso_bast10_bool(m,8,2);
    tdxHandleToState s;
    if ((phase!=5 && phase!=6) || !data || !(s=data->h_CurrentState) || !s->p_stAnim) return 0;
    if (s->p_stAnim->uwNumOfA3dGENERAL==356 && d==1) return B10_CLOSED;
    /* d2 goes to zero BEFORE the 20-frame ExecuteAction. */
    if (phase!=6 || d || oso_bast10_bit(so)) return 0;
    if (s->p_stAnim->uwNumOfA3dGENERAL==359 && data->uwCurrentFrame<20)
        return data->uwCurrentFrame<10 ? B10_EARLY : B10_LATE;
    return s->p_stAnim->uwNumOfA3dGENERAL==358 ? B10_OPEN : 0;
}

static int oso_bast10_tags(const OsoBast10Graph *g,int t[6])
{
    for (int i=0;i<4;i++) t[i]=(g->consumed&(1u<<i)) ? B10_USED :
        (g->set&(1u<<i)) ? B10_HIT : B10_OFF;
    t[4]=g->signal ? B10_HIT : B10_OFF;
    t[5]=oso_bast10_door(g->so[5]);
    return t[5] && (t[5]==B10_CLOSED || g->signal);
}

/* Resolve local assets through their own actions. Validate all six
 * before rendering any. No event dispatch, AI, gameplay bits or DSG. */
static int oso_bast10_pose(const OsoBast10Graph *g,const int t[6])
{
    tdstAnim3d *clip[6];
    unsigned short frame[6]={0};
    int used=0;
    for (int i=0;i<6;i++) {
        MS_tdxHandleTo3dData d=M_GetMSHandle(g->so[i],3dData);
        tdxHandleToState s;
        int num,frames=1;
        if (!d || !(s=d->h_InitialState) || !g->so[i]->hGlobalMatrix ||
            !d->stFrame3d.p_stArrayOfElts3d || !d->h_CurrentObjectsTable ||
            d->h_CurrentObjectsTable!=d->h_InitialObjectsTable) return 0;
        if (i<4) {
            AI_tdstComport *a=oso_mushroom_table(oso_key_mind(g->so[i])->p_stIntelligence,3);
            AI_tdstNodeInterpret *n;
            if (d->ulNumberOfChannels!=10 || !a || a[1].ucNbRules!=1 || !a[1].p_stRules ||
                !(n=AI_M_GetNodeInterpret(a[1].p_stRules))) return 0;
            for (int j=0;j<25;j++) if (!n[j].ucDepth) return 0;
            if (n[24].eType!=24 || (t[i]!=B10_OFF && t[i]!=B10_HIT && t[i]!=B10_USED)) return 0;
            if (t[i]==B10_USED) ++used;
            if (t[i]!=B10_OFF) s=n[24].uParam.tdxstHandleToState;
            if (!s || !(s=s->h_NextState)) return 0;
            num=t[i]==B10_OFF ? 392 : 391;
            frames=t[i]==B10_OFF ? 1 : 3;
        } else if (i==4) {
            if (d->ulNumberOfChannels!=4 || !fn_h3dDataGetChannelSOList(d) ||
                (t[4]!=B10_OFF && !(t[4]==B10_HIT && used==4))) return 0;
            num=398;
        } else {
            int steps;
            if (d->ulNumberOfChannels!=3 || (t[5]!=B10_CLOSED && t[4]!=B10_HIT)) return 0;
            if (t[5]==B10_CLOSED) { steps=0; num=356; }
            else if (t[5]==B10_OPEN) { steps=2; num=358; }
            else if (t[5]==B10_EARLY || t[5]==B10_LATE) {
                steps=3; num=359; frames=20; frame[5]=t[5]==B10_EARLY ? 5 : 15;
            } else return 0;
            while (steps--) if (!(s=LST2_M_StaticGetNextElement(s))) return 0;
        }
        clip[i]=s->p_stAnim;
        if (!clip[i] || clip[i]->uwNumOfA3dGENERAL!=num || clip[i]->uwNumberOfFrames!=frames ||
            clip[i]->d_stMorphDataArray || clip[i]->ucMaxNumberOfElements>d->wSizeOfArrayOfElts3d)
            return 0;
    }
    for (int i=0;i<6;i++) {
        PLA_fn_vInitAllChildInHeapNewAnim(g->so[i],clip[i],frame[i]);
        PLA_fn_vDoFrame(clip[i],frame[i],g->so[i]);
    }
    for (int i=0;i<4;i++) fn_vActivateChannel(g->so[4],i,t[i]==B10_USED);
    return 1;
}

static int oso_bast10_owns(HIE_tdstSuperObject *s)
{
    return oso_seat() && oso_bast10_display.tick && oso_bast10_display.seat==oso_seat() &&
        oso_bast10_display.epoch==oso_snapshot_epoch() && oso_level() &&
        !strcmp(oso_level(),"Bast_10") && oso_bast10_id(s);
}

static void oso_bast10_world(OsoEntity *rows,long count,unsigned long tick,const char *line)
{
    OsoEntity *row[6]={0};
    OsoBast10Graph g;
    int tags[6],seat=oso_seat();
    unsigned long epoch=oso_snapshot_epoch();
    if (!gp_stDynamicWorld || strcmp(g_stEngineStructure.szLevelName,"Bast_10") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || !tick) return;
    if (line) {
        if (seat<1 || seat>4 || !epoch || line!=oso_world_line() || tick!=oso_snapshot_tick() ||
            oso_reconnecting() || oso_scene_active() || !oso_level() || strcmp(oso_level(),"Bast_10") ||
            (oso_bast10_display.seat==seat && oso_bast10_display.epoch==epoch &&
             tick<oso_bast10_display.tick)) return;
    } else if (!oso_bast10_host()) return;
    for (int i=0;i<6;i++) {
        for (long j=0;j<count;j++) if (rows[j].id==oso_bast10_sites[i].id) {
            if (row[i] || (rows[j].flags&(7|GAM_C_Always))!=6 ||
                strcmp(rows[j].family,oso_bast10_sites[i].group) ||
                strcmp(rows[j].model,oso_bast10_sites[i].name)) return;
            row[i]=rows+j;
        }
        if (!row[i] || (!line && row[i]->interaction)) return;
        tags[i]=row[i]->interaction;
    }
    if (!oso_bast10_graph(&g)) return;
    if (!line) {
        if (oso_bast10_tags(&g,tags)) for (int i=0;i<6;i++) {
            row[i]->interaction=tags[i];
            if (!row[i]->priority) row[i]->priority=1;
        }
    } else if (oso_bast10_pose(&g,tags))
        oso_bast10_display=(OsoGuestSwitch){tick,epoch,seat};
}

#else
#define oso_bast10_react oso_plum_key_react
#endif
#endif
