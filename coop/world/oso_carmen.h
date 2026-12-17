/* PC Whale_05. See python -B -m world.carmen_profiles.
 * The OLD collider/visibility adapter, #19's award, World startup,
 * sector union, pool and swimmer turns remain the native host paths. */
#ifndef OSO_CARMEN_H
#define OSO_CARMEN_H
#ifdef RAYMAN2_REGRESS

/* Whale_00 #92 and Whale_05 #21: I3 starts a fade BEFORE I5 waits for
 * ground/swim and F66. Fix World I2r6 saturates d60 at 195, then clears
 * only d58. Without the later d59 reverse, Fix #5 skips both air arms.
 * Bind a clean onset only; never infer ownership from a dark screen. */
static char *oso_whale_wait_fade(OsoStaged *s,float *amount)
{
    AI_tdstMind *m=oso_staged_mind(s->global);
    AI_tdstComport *a=m ? oso_staged_table(m->p_stIntelligence,2) : NULL;
    char *b;
    const uint32_t fade_hash=0xc6376fb3u;
    if (!a || m->p_stIntelligence->p_stCurrentComport!=a+1 ||
        !oso_whale_tree(oso_whale_root(a+1,7,5),116,fade_hash) ||
        !m->p_stDsgMem || !(b=m->p_stDsgMem->p_cDsgMemBuffer) ||
        b==m->p_stDsgMem->p_cDsgMemBufferInit ||
        !m->p_stDsgMem->p_p_stDsgVar || !*m->p_stDsgMem->p_p_stDsgVar ||
        (*m->p_stDsgMem->p_p_stDsgVar)->ulSize!=770) return NULL;
    for (unsigned i=0;i<3;i++)
        if (oso_key_field(m,68,57+i,eDsgVarType_Boolean,1)!=(unsigned char *)b+745-i ||
            (unsigned char)b[745-i]>1) return NULL;
    if (b[745] || oso_key_field(m,68,60,eDsgVarType_Float,4)!=(unsigned char *)b+352) return NULL;
    memcpy(amount,b+352,4);
    return *amount>=0 && *amount<=195 ? b : NULL;
}

static char *oso_whale_wait_camera(OsoStaged *s)
{
    AI_tdstMind *m=oso_staged_mind(s->camera);
    const unsigned char *p=oso_key_field(m,97,0,eDsgVarType_Boolean,1);
    return p && *p<=1 && p==(unsigned char *)m->p_stDsgMem->p_cDsgMemBuffer+463 &&
        m->p_stDsgMem->p_cDsgMemBuffer!=m->p_stDsgMem->p_cDsgMemBufferInit ? (char *)p : NULL;
}

static void oso_whale_wait_begin(OsoStaged *s)
{
    AI_tdstIntelligence *ai=s->mind->p_stIntelligence;
    char *world,*camera;
    float amount;
    if (s->seat<2 || !s->connection ||
        !((s->profile->uid==92 && !strcmp(s->profile->level,"Whale_00")) ||
          (s->profile->uid==21 && !strcmp(s->profile->level,"Whale_05"))) ||
        !oso_fr_permitted() || !oso_fr_idle(ai) ||
        (oso_std(s->controller)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        !(world=oso_whale_wait_fade(s,&amount)) || amount!=0 || world[744] || world[743])
        return;
    oso_whale_wait.ai=ai;
    oso_whale_wait.actions=ai->p_stActionTable;
    oso_whale_wait.entries=ai->p_stActionTable->p_stEntry;
    oso_whale_wait.vars=s->mind->p_stDsgMem->p_cDsgMemBuffer;
    oso_whale_wait.world=world;
    oso_whale_wait.camera=camera=oso_whale_wait_camera(s);
    oso_whale_wait.camera0=camera ? (unsigned char)*camera : 0;
}

/* I3's final P69 is after both assignments. A skipped World write cannot
 * give this controller a claim on a later fade from another source. */
static void oso_whale_wait_confirm(OsoStaged *s)
{
    float amount;
    char *world=oso_whale_wait_fade(s,&amount);
    if (!world || world!=oso_whale_wait.world || !world[744] || world[743] || amount!=0)
        oso_whale_wait.ai=NULL;
}

/* drivers.txt precedes presence.txt. Accept only the prospective removal
 * of this seat (reserved or released), and only to BLOCK the current turn.
 * The following post-sync turn needs a new, matching full snapshot. */
static int oso_whale_wait_closing(OsoStaged *s)
{
    unsigned long owners[4],gen[4];
    unsigned next=oso_active_roster()&~(1u<<(s->seat-1));
    extern FILE *oso_open_driver_snapshot(void);
    FILE *f=oso_open_driver_snapshot();
    int ok;
    if (!f) return 0;
    for (unsigned i=0;i<4;i++) owners[i]=oso_owner_id(i);
    ok=oso_driver_binding(f,next,owners,gen);
    if (!ok && !ferror(f) && !fseek(f,0,SEEK_SET)) {
        owners[s->seat-1]=0;
        ok=oso_driver_binding(f,next,owners,gen);
    }
    if (fclose(f) || !ok) return 0;
    s->hero=NULL;
    s->object=NULL;
    oso_whale_wait.closing=1;
    oso_whale_wait.deadline=g_stEngineStructure.stEngineTimer.ulTrameNumber+1;
    return 1;
}

/* Abort only a witnessed I3 -> I5 before any allocation attempt, with a
 * confirmed lost guest and another authenticated survivor. No replacement
 * hero, HP write, change-map call, child retirement or oxygen setter. */
static int oso_whale_wait_cancel(OsoStaged *s)
{
    AI_tdstIntelligence *ai=oso_whale_wait.ai;
    OsoFadeRecovery view={0};
    HIE_tdstSuperObject *link,*so;
    unsigned long gen[4];
    unsigned seat=s->seat,bit,live;
    char *world,*camera;
    float amount;
    if (!ai || oso_staged_run || s->phase!=5 || s->prefix || s->consumed || s->hp ||
        s->child || s->reused || seat<2 || seat>4 || !s->owner || !s->lease || !s->connection ||
        !oso_fr_permitted() || !oso_staged_controller(s) ||
        s->profile!=oso_staged_profile(s->controller) || ai!=s->mind->p_stIntelligence ||
        ai->p_stPrevComport!=s->table+2 || ai->p_stCurrentComport!=s->table+4 ||
        (uintptr_t)ai->ulNoComportInit!=(uintptr_t)s->table || !oso_fr_idle(ai) ||
        ai->p_stActionTable!=oso_whale_wait.actions ||
        ai->p_stActionTable->p_stEntry!=oso_whale_wait.entries ||
        !oso_staged_fields(s,&link) || link || !oso_staged_script(s) ||
        s->mind->p_stDsgMem->p_cDsgMemBuffer!=oso_whale_wait.vars ||
        !(oso_std(s->controller)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        !(world=oso_whale_wait_fade(s,&amount)) || world!=oso_whale_wait.world ||
        !oso_fr_snapshot(gen)) return 0;
    bit=1u<<(seat-1);
    if (oso_whale_wait.closing && ((oso_active_roster()&bit) ||
        oso_whale_wait.deadline!=g_stEngineStructure.stEngineTimer.ulTrameNumber)) return 0;
    if (oso_active_roster()&bit) {
        if (gen[seat-1]!=s->connection || oso_owner_id(seat-1)!=s->owner ||
            oso_actor_generation(seat)!=s->lease || oso_player_actor(seat)!=s->hero ||
            (oso_fresh_clones()&bit) || !oso_std(s->hero) ||
            HIE_fn_hGetSuperObjectObject(s->hero)!=s->object ||
            (!(oso_campaign_deaths()&bit) && oso_std(s->hero)->ucHitPoints)) return 0;
    } else if (gen[seat-1] || oso_player_actor(seat) || oso_actor_generation(seat) ||
               (oso_owner_id(seat-1) && oso_owner_id(seat-1)!=s->owner)) return 0;
    live=oso_campaign_live(1)&~oso_fresh_clones()&~bit;
    if (!live) return 0;
    view.gate.actor=s->controller;
    view.gate.ai=ai;
    view.gate.alpha=oso_whale_wait.vars;
    view.mind=s->mind;
    view.actions=ai->p_stActionTable;
    view.entries=view.actions->p_stEntry;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn)
        if (!oso_fr_other(&view,so)) return 0;
    for (unsigned i=1;i<=4;i++) {
        so=i==1 ? s->primary : oso_player_actor(i);
        if (!oso_fr_other(&view,so) || (i!=seat && ((so && so==s->hero) ||
            oso_actor_generation(i)==s->lease || oso_owner_id(i-1)==s->owner ||
            gen[i-1]==s->connection))) return 0;
    }
    camera=oso_whale_wait_camera(s);
    if (camera && camera==oso_whale_wait.camera && *camera==1)
        *camera=(char)oso_whale_wait.camera0;
    /* Request the same reverse as the I2r34 tail. World owns the actual
     * decrement, saturation, P314 display and clearing both latches. */
    if (world[744] || amount>0) world[743]=1;
    oso_sync_aiuser1(s->controller,0);
    oso_staged_reset();
    fn_vReinitComport(ai); /* I1 -> I3; fresh native If2 and strict radius */
    return 1;
}

enum { CAR_BUTTON, CAR_WHALE, CAR_FIRST, CAR_COUNT=7 };
static const struct {
    int id,family,model,reset;
    const char *name;
} oso_carmen_sites[CAR_COUNT]={
    {58,31,42,3,"XAP_interrupteur_baleine"},
    {19,13,18,2,"IVP_Baleine_a_bulles_I1"},
    {20,6,19,3,"XAP_SUN_Barriere_Laser_I2"},
    {22,6,19,3,"XAP_SUN_Barriere_laser_I3"},
    {45,6,19,3,"XAP_NoExit2"},
    {46,6,19,3,"XAP_NoExit1"},
    {47,6,19,3,"XAP_NoExit3"}
};

static int oso_carmen_id(MS_tdxHandleToStandardGame s)
{
    if (!s || strcmp(g_stEngineStructure.szLevelName,"Whale_05") ||
        (s->ucMiscFlags&GAM_C_Always) || s->eInitFlagWhenOutOfZone!=5) return 0;
    for (int i=0;i<CAR_COUNT;i++)
        if (s->otObjectPersonalType==oso_carmen_sites[i].id-1 &&
            s->otObjectFamilyType==oso_carmen_sites[i].family &&
            s->otObjectModelType==oso_carmen_sites[i].model &&
            s->eInitFlagWhenDeadOrTaken==oso_carmen_sites[i].reset) return oso_carmen_sites[i].id;
    return 0;
}

typedef struct {
    HIE_tdstSuperObject *so;
    AI_tdstMind *mind;
    AI_tdstComport *table;
    int flags,phase;
} OsoCarmen;

/* Find across BOTH lists. A dead, activable PC object is 3, not 2
 * (sector sleep). Never follow an unverified Perso supplied by a DSG. */
static int oso_carmen_find(int i,OsoCarmen *c)
{
    int count=i==CAR_BUTTON ? 6 : i==CAR_WHALE ? 4 : 3;
    HIE_tdstSuperObject *so=oso_ly_find(oso_carmen_sites[i].id,oso_carmen_sites[i].family,
                                      oso_carmen_sites[i].model,oso_carmen_sites[i].name);
    MS_tdxHandleToStandardGame s=oso_std(so);
    AI_tdstMind *m;
    AI_tdstComport *a;
    int f;
    if (!oso_carmen_id(s) || !oso_world_actor(so,oso_actor2()) ||
        !(m=oso_key_mind(so)) || !(a=oso_mushroom_table(m->p_stIntelligence,count)) ||
        (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=(unsigned)count) return 0;
    f=s->ucMiscFlags&7;
    /* M_UnactivateObject clears Active before the list transfer. */
    if (f!=3 && f!=(so->hFatherDyn==gp_stDynamicWorld ? 6 : 2)) return 0;
    *c=(OsoCarmen){so,m,a,f,oso_barrel_rule(m->p_stIntelligence)};
    return f==3 || c->phase!=0;
}

static int oso_carmen_button(OsoCarmen *b,OsoCarmen *w)
{
    AI_tdstComport *a;
    HIE_tdstSuperObject *world;
    AI_tdstNodeInterpret *release;
    const float radius=30.f;
    const unsigned char *p;
    if (!oso_carmen_find(CAR_BUTTON,b) || !oso_carmen_find(CAR_WHALE,w) || b->flags==3 ||
        !oso_ly_value(b->mind,0,0,eDsgVarType_Integer,0) ||
        !oso_ly_value(b->mind,1,4,eDsgVarType_Integer,0) ||
        !oso_ly_value(b->mind,2,21,eDsgVarType_Boolean,1) ||
        !(p=oso_key_field(b->mind,7,3,eDsgVarType_Float,4)) || memcmp(p,&radius,4) ||
        oso_bast10_link(b->mind,7,4,w->so)!=0 || !oso_ly_link(b->mind,5,16,w->so) ||
        oso_bast10_bool(b->mind,7,6)<0 ||
        oso_key_field(b->mind,7,6,eDsgVarType_Boolean,1)!=
            (unsigned char *)b->mind->p_stDsgMem->p_cDsgMemBuffer+20) return 0;
    a=b->table;
    release=oso_whale_root(w->table+1,1,0);
    return oso_whale_tree(oso_whale_root(a,4,1),47,0x279cfe42u) &&
        oso_whale_tree(oso_whale_root(a+4,1,0),39,0x4d6b999eu) &&
        oso_whale_tree(oso_whale_root(a+5,2,0),24,0x59c93754u) &&
        oso_whale_tree(oso_whale_root(a+5,2,1),149,0x89ea9349u) &&
        oso_whale_tree(release,56,0x3eb24791u) && (world=oso_credit_world()) &&
        release[8].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(world);
}

static int oso_carmen_laser(int i,OsoCarmen *l,const OsoCarmen *b)
{
    if (!oso_carmen_find(i,l) || !oso_ly_link(l->mind,6,20,b->so) ||
        !oso_ly_link(l->mind,0,0,g_stEngineStructure.g_hMainActor) ||
        !oso_ly_value(l->mind,1,4,eDsgVarType_Integer,1) ||
        !oso_ly_value(l->mind,3,8,eDsgVarType_Integer,1) ||
        oso_bast10_bool(l->mind,9,2)<0 ||
        oso_key_field(l->mind,9,2,eDsgVarType_Boolean,1)!=
            (unsigned char *)l->mind->p_stDsgMem->p_cDsgMemBuffer+40 ||
        oso_key_field(l->mind,9,8,eDsgVarType_Vector,12)!=
            (unsigned char *)l->mind->p_stDsgMem->p_cDsgMemBuffer+28) return 0;
    return oso_whale_tree(oso_whale_root(l->table+2,3,0),22,0xc56418dcu) &&
        oso_whale_tree(oso_whale_root(l->table+2,3,1),21,0x0f85c316u) &&
        oso_whale_tree(oso_whale_root(l->table+2,3,2),54,0xc7a6080au);
}

/* P118's identity reader is independent of tank creation and swim mode.
 * In particular, approaching from dry ground is legal. */
static OsoAirKey oso_carmen_player(unsigned seat)
{
    OsoAirKey k=oso_air_key(seat);
    if (k.seat && (oso_combat_roster()&(1u<<(seat-1))) && oso_key_player(seat,k.hero) &&
        oso_living_hero(k.hero,1u<<(seat-1)) && !HIE_fn_SO_bIsSuperimposed(k.hero) &&
        !oso_shell_staged(k.hero) && !oso_ski_staged(k.hero) && !oso_mine_staged(k.hero) &&
        !oso_razor_recovery_staged(k.hero)) {
        for (int i=1;i<=4;i++) {
            HIE_tdstSuperObject *other=oso_player_actor(i);
            if (i!=(int)seat && other && M_GetMSHandle(other,CollSet)==k.object->h_CollSet)
                return (OsoAirKey){0};
        }
        return k;
    }
    return (OsoAirKey){0};
}

static OsoAirKey oso_carmen_nearest(HIE_tdstSuperObject *button,const OsoAirKey players[4])
{
    OsoAirKey pick={0};
    float best=0;
    for (unsigned i=0;i<4;i++) {
        OsoAirKey k=players[i];
        MTH3D_tdstVector v={0};
        if (!k.seat) continue;
        MTH3D_M_vSubVector(&v,POS_fn_vGetTranslationVectorReadOnly(k.hero->hGlobalMatrix),
            POS_fn_vGetTranslationVectorReadOnly(button->hGlobalMatrix));
        float d=MTH3D_M_xSqrVector(&v);
        if (d>=0 && d<=1.e14f && (!pick.seat || d<best)) { pick=k; best=d; }
    }
    return pick;
}

/* Only F3(MAIN) in I6r1. Keep the actual comparison, both ZDD branches,
 * I6r2's independent HitByCollider and the existing one-use sight proof.
 * The closest player is NOT the shooter. No turn or impact is fabricated. */
void *oso_carmen_range(void *actor,void *origin,void *target,void *next)
{
    OsoCarmen b,w;
    OsoAirKey players[4],pick;
    if (actor!=origin || target!=g_stEngineStructure.g_hMainActor ||
        oso_carmen_id(oso_std(actor))!=58 || !oso_whale_host() ||
        !oso_carmen_button(&b,&w) || b.so!=actor || !b.so->hGlobalMatrix ||
        b.flags!=6 || b.phase!=6 || !oso_ly_rule(b.mind,1) ||
        next!=oso_whale_root(b.table+5,2,0)+4 || oso_key_bool(b.mind,7,6) ||
        (oso_std(b.so)->ulCustomBits&(GAM_C_CustBitAIUser1|GAM_C_CustBitNoAI))) return target;
    for (unsigned i=0;i<4;i++) players[i]=oso_carmen_player(i+1);
    pick=oso_carmen_nearest(b.so,players);
    /* A disconnected P1's template is still MAIN. Never fall back to it. */
    return pick.seat && oso_air_same(pick,oso_carmen_player(pick.seat)) ? pick.hero : NULL;
}

/* I3r3 is a separate, immediate test of laser vs fixed Ray (d0).
 * Project it once per other private collider. C24, not proximity or d2,
 * decides contact, including on the action-change frame. */
static struct {
    OsoAirKey key;
    HIE_tdstSuperObject *world;
    AI_tdstNodeInterpret *copy;
    AI_tdstMind *mind;
    unsigned long frame;
} oso_carmen_pin;
void *oso_carmen_running;

int oso_carmen_step(AI_tdstNodeInterpret *node)
{
    OsoAirKey k=oso_carmen_pin.key;
    HIE_tdstSuperObject *so=oso_carmen_running;
    return so && (uintptr_t)node-(uintptr_t)oso_carmen_pin.copy<54*sizeof *node &&
        oso_whale_host() && oso_carmen_pin.world==gp_stDynamicWorld &&
        oso_carmen_pin.frame==GAM_g_ulEngineTrameNumber && so->hFatherDyn==gp_stDynamicWorld &&
        oso_key_mind(so)==oso_carmen_pin.mind && oso_ly_rule(oso_carmen_pin.mind,3) &&
        oso_carmen_id(oso_std(so)) && (oso_std(so)->ucMiscFlags&7)==6 &&
        oso_air_same(k,oso_carmen_player(k.seat));
}

static void oso_carmen_project(AI_tdstNodeInterpret *copy,const AI_tdstNodeInterpret *root,
                               tdstEngineObject *recipient)
{
    for (int j=0;j<54;j++) {
        copy[j]=root[j];
        copy[j].uwNodeToSkip=0;
        if (copy[j].eType==E_ti_DsgVarRef && !copy[j].uParam.lValue) {
            copy[j].eType=E_ti_PersoRef;
            copy[j].uParam.p_stEngObjValue=recipient;
        }
    }
}

void oso_carmen_contact(HIE_tdstSuperObject *so,AI_tdstNodeInterpret *root)
{
    OsoCarmen b,l;
    int id=oso_carmen_id(oso_std(so)),i;
    const unsigned char *scratch;
    unsigned char saved[12],action,use,proc;
    if (!id || id==58 || id==19 || oso_carmen_running || !oso_whale_host()) return;
    for (i=CAR_FIRST;i<CAR_COUNT && oso_carmen_sites[i].id!=id;i++) {}
    if (i==CAR_COUNT || !oso_carmen_find(CAR_BUTTON,&b) || !oso_carmen_laser(i,&l,&b) ||
        l.so!=so || l.flags!=6 || l.phase!=3 || !oso_ly_rule(l.mind,3) ||
        root!=oso_whale_root(l.table+2,3,2) ||
        !(scratch=oso_key_field(l.mind,9,8,eDsgVarType_Vector,12))) return;
    memcpy(saved,scratch,12);
    action=g_ucNewActionReturn;
    use=g_ucUseDefaultActionReturn;
    proc=AI_g_ucProcedureActionReturn;
    for (unsigned seat=2;seat<=4;seat++) {
        AI_tdstNodeInterpret copy[54];
        AI_tdstGetSetParam result={0};
        OsoAirKey k=oso_carmen_player(seat);
        if (!k.seat) continue;
        oso_carmen_project(copy,root,k.object);
        oso_carmen_pin.key=k;
        oso_carmen_pin.world=gp_stDynamicWorld;
        oso_carmen_pin.frame=GAM_g_ulEngineTrameNumber;
        oso_carmen_pin.copy=copy;
        oso_carmen_pin.mind=l.mind;
        oso_carmen_running=so;
        fn_p_stIntelligenceEvalTreeEngine(so,copy,&result);
        oso_carmen_running=NULL;
        memset(&oso_carmen_pin,0,sizeof oso_carmen_pin);
        g_ucNewActionReturn=action;
        g_ucUseDefaultActionReturn=use;
        AI_g_ucProcedureActionReturn=proc;
        if (oso_key_mind(so)!=l.mind || oso_key_field(l.mind,9,8,eDsgVarType_Vector,12)!=scratch)
            return;
        memcpy((void *)scratch,saved,12);
    }
    /* The original P1 rule follows normally, exactly once. */
}

/* Existing WORLD detail field. The three roles carry DIFFERENT states.
 * An open beam is still alive. Only the return visit retires all five. */
enum { CAR_IDLE=5, CAR_ON=7, CAR_PENDING=12, CAR_ALT=13, CAR_GONE=15 };

static int oso_carmen_graph(OsoCarmen g[CAR_COUNT])
{
    if (!oso_carmen_button(g,g+1)) return 0;
    for (int i=CAR_FIRST;i<CAR_COUNT;i++)
        if (!oso_carmen_laser(i,g+i,g)) return 0;
    return 1;
}

static void oso_carmen_publish(int *out)
{
    OsoCarmen g[CAR_COUNT];
    int t[CAR_COUNT],pressed;
    if (strcmp(g_stEngineStructure.szLevelName,"Whale_05") || oso_seat() ||
        !oso_impact_online() || !oso_carmen_graph(g)) return;
    pressed=oso_key_bool(g[0].mind,7,6);
    if (pressed!=oso_bast10_bit(g[0].so)) return;
    t[0]=pressed ? CAR_ON : CAR_IDLE;
    /* P174 may precede the recipient's I2 turn and the CELLS award. */
    t[1]=oso_bast10_bit(g[1].so) ? CAR_PENDING : CAR_IDLE;
    if (g[1].flags==3) t[1]=CAR_GONE;
    else if (g[1].phase==3 || g[1].phase==4) {
        MS_tdxHandleTo3dData d=M_GetMSHandle(g[1].so,3dData);
        AI_tdstNodeInterpret *r=oso_whale_root(g[1].table+2,2,0);
        if (!oso_bast10_bit(g[1].so) || !d || !oso_whale_tree(r,163,0xe648c1c8u)) return;
        t[1]=fn_h3dDataGetFirstStateOfAction(d)==r[152].uParam.tdxstHandleToState ?
            CAR_ALT : CAR_ON;
    }
    for (int i=CAR_FIRST;i<CAR_COUNT;i++) {
        int d2=oso_key_bool(g[i].mind,9,2);
        t[i]=g[i].flags==3 ? CAR_GONE : d2 ? CAR_ON : CAR_IDLE;
    }
    for (int i=0;i<CAR_COUNT;i++) out[oso_carmen_sites[i].id]=t[i];
}

/* d2 can lag the switch until a sleeping beam polls. Similarly, a
 * returning World can release #19 without ever operating #58. */
static int oso_carmen_sample(const OsoEntity *const e[CAR_COUNT],int owned)
{
    int retired=0;
    for (int i=0;i<CAR_COUNT;i++) {
        if (!e[i] || (e[i]->flags&GAM_C_Always)) return 0;
        int f=e[i]->flags&7,t=e[i]->interaction;
        if (t==CAR_GONE) {
            if (i==CAR_BUTTON || f!=3 || !owned) return 0;
            if (i>=CAR_FIRST) ++retired;
        } else {
            if (f!=2 && f!=6) return 0;
            if (i==CAR_WHALE && t==CAR_PENDING) continue;
            if (t!=CAR_IDLE && t!=CAR_ON && !(i==CAR_WHALE && t==CAR_ALT)) return 0;
            if (i==CAR_WHALE && t!=CAR_IDLE && !owned) return 0;
        }
    }
    return !retired || retired==CAR_COUNT-CAR_FIRST;
}

/* Called after the guest's registered World accepted same-tick CELLS.
 * Re-read the complete current pair, never stage across epochs. A key
 * alone is neither a switch operation nor a retirement instruction. */
static void oso_carmen_owned(unsigned long tick,const uint32_t *cells)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    OsoCarmen g[CAR_COUNT];
    const OsoEntity *e[CAR_COUNT]={0};
    tdxHandleToState clip[CAR_COUNT]={0};
    long hp[2],n,partial;
    unsigned long stamp;
    if (strcmp(g_stEngineStructure.szLevelName,"Whale_05") || !oso_seat() ||
        !oso_snapshot_epoch() || !tick || tick!=oso_snapshot_tick() || oso_reconnecting() ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&n,&partial) ||
        partial || stamp!=tick || !oso_carmen_graph(g)) return;
    for (int i=0;i<CAR_COUNT;i++) {
        char family[16],model[16];
        for (long j=0;j<n;j++)
            if (rows[j].id==oso_carmen_sites[i].id) e[i]=rows+j;
        if (!e[i]) return;
        oso_type_label(family,oso_carmen_sites[i].family,0);
        oso_type_label(model,oso_carmen_sites[i].model,1);
        if (strcmp(e[i]->family,family) || strcmp(e[i]->model,model)) return;
    }
    if (!oso_carmen_sample(e,oso_owned_key(cells,954,1))) return;
    for (int i=0;i<CAR_COUNT;i++) {
        MS_tdxHandleTo3dData d=M_GetMSHandle(g[i].so,3dData);
        int t=e[i]->interaction;
        if (!d) return;
        if (t==CAR_GONE) {
            if (g[i].so->hFirstElementDyn) return;
            continue;
        }
        if (g[i].flags==3) return;
        if (i==CAR_BUTTON) {
            clip[i]=t==CAR_ON ? oso_whale_root(g[i].table+5,2,1)[49].uParam.tdxstHandleToState :
                d->h_InitialState;
        } else if (i==CAR_WHALE) {
            AI_tdstNodeInterpret *r=oso_whale_root(g[i].table+2,2,0);
            if (!oso_whale_tree(r,163,0xe648c1c8u)) return;
            clip[i]=t==CAR_IDLE || t==CAR_PENDING ? d->h_InitialState :
                r[t==CAR_ALT ? 152 : 47].uParam.tdxstHandleToState;
        } else {
            clip[i]=t==CAR_ON ? oso_whale_root(g[i].table+2,3,0)[15].uParam.tdxstHandleToState :
                                oso_whale_root(g[i].table+2,3,1)[14].uParam.tdxstHandleToState;
        }
        if (!clip[i]) return;
    }
    for (int i=0;i<CAR_COUNT;i++) {
        HIE_tdstSuperObject *so=g[i].so;
        int t=e[i]->interaction;
        if (t==CAR_GONE) {
            if (g[i].flags!=3) fn_vKillEngineObjectNotAlways(HIE_fn_hGetSuperObjectObject(so));
            continue;
        }
        if (i==CAR_BUTTON) {
            oso_sync_aiuser1(so,t==CAR_ON);
            *(unsigned char *)oso_key_field(g[i].mind,7,6,eDsgVarType_Boolean,1)=(t==CAR_ON);
        } else if (i==CAR_WHALE) {
            oso_sync_aiuser1(so,t!=CAR_IDLE);
        } else {
            *(unsigned char *)oso_key_field(g[i].mind,9,2,eDsgVarType_Boolean,1)=(t==CAR_ON);
        }
        if (g[i].flags!=6) continue;
        oso_cs_display(so,clip[i]);
    }
}
#endif
#endif
