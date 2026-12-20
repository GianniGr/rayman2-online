/* Native decision fixture. Reuse real Morb seat/socket checks and ECO
 * identity checks. Supply an immediate interpreter and physical samples. */
#define main(args) original_fade_tests(args)
#include "test_morb_fade.c"
#undef main
#include "oso_eco_exit.h"

typedef Vector MTH3D_tdstVector;
typedef struct { int linked,rider,carry; } DNM_tdstDynamics;
typedef struct { unsigned long tick; Vector pos; int sector; } OsoStand;
static DNM_tdstDynamics dynamics[4];
static unsigned long oso_sim;
static FILE *oso_trace;
static HIE_tdstSuperObject *gp_stInactiveDynamicWorld;
static int grounded,stable,sector,walking,return_fault;
static unsigned placed,moves,aligned,appeared;
#define hLocalMatrix hGlobalMatrix
#define HIE_fn_SO_bIsSuperimposed(h) 0
#define POS_fn_p_stGetTranslationVector(m) (m)
#define HIE_fn_hGetSuperObjectGlobalMatrix(h) ((h)->hGlobalMatrix)
#define SECT_hFatherSector 1
#define SECT_fn_hResearchInWhatSectorIAm(root,p) sector
static int oso_col_ready(void)
{
    return oso_director_host() && oso_visit_started && !oso_collect && !oso_reconnecting() &&
        !oso_world_preview.active && !g_stEngineStructure.g_hNextMainActor &&
        !strcmp(expected,"Plum_10") && !strcmp(g_stEngineStructure.szLevelName,expected);
}
static AI_tdstComport *oso_col_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *s;
    return ai && ai->p_p_stScriptAI && (s=*ai->p_p_stScriptAI) &&
        s->ulNbComport==count ? s->p_stComport : NULL;
}
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *h) { return dynamics+(h-heroes); }
static int oso_rider_linked(DNM_tdstDynamics *d) { return d->linked; }
static int oso_has_interaction(HIE_tdstSuperObject *h) { return oso_life_dyn(h)->carry; }
static void *oso_live_support(unsigned seat)
{
    return dynamics[seat-1].rider ? heroes[seat-1].hFatherDyn : NULL;
}
static int oso_reflex(HIE_tdstSuperObject *h,int r) { (void)h; return r==4 && walking; }
static int oso_stand_valid(Vector *v) { return isfinite(v->x)&&isfinite(v->y)&&isfinite(v->z); }
static double oso_cp_distance(Vector a,Vector b)
{
    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return x*x+y*y+z*z;
}
static int oso_life_floor(HIE_tdstSuperObject *h,OsoStand *s)
{
    *s=(OsoStand){oso_sim,h->pos,7};
    return grounded;
}
static OsoStand *oso_last_support(unsigned i,OsoStand *s)
{
    static OsoStand sample;
    assert(i<4 && s->tick==oso_sim);
    if (!stable) return NULL;
    sample=*s;
    if (stable<0) sample.tick=101;
    return &sample;
}
static int oso_return_to_support(HIE_tdstSuperObject *h,OsoStand *s)
{
    unsigned bit=1u<<(h-heroes);
    assert(grounded && walking && stable && sector==7 && s->tick==oso_sim && !(placed&bit));
    if (h==heroes && return_fault==1) return 0;
    if (h!=heroes || return_fault!=2) {
        h->hFatherDyn=&root;
        oso_life_dyn(h)->rider=oso_life_dyn(h)->linked=0;
    }
    if (h==heroes && return_fault==3) ++leases[0];
    h->pos=s->pos;
    placed|=bit;
    return 1;
}
static void pr_eval(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
static const char *pr_name(long id);
#define fn_p_stIntelligenceEvalTreeEngine pr_eval
#define fn_szFindPersonalTypeNameOfPersonalType pr_name
#define oso_ai_observe(actor,rule,label,seat) (observed=(seat))
/* Stand in for the fruit's last-step stamp on the small Std fixture. */
#define ulLastTrame ucSaveHitPoints
#define GAM_g_ulEngineTrameNumber g_stEngineStructure.stEngineTimer.ulTrameNumber
#include "oso_plum_relocation.h"
#undef ulLastTrame

static HIE_tdstSuperObject sites[255];
static AI_tdstIntelligence reactions[4];
static AI_tdstComport intel[46],reflex[16],ctrl[6];
static AI_tdstScriptAI scripts[7],*tabs[7];
static Rule commands[6];
static AI_tdstNodeInterpret trees[6][32];
static AI_tdstDsgVarInfo flag={0,0,0},sensor[]={{0,9,0},{sizeof(void *),0,0}};
static AI_tdstDsgVar latch={&flag,1,1},*lp=&latch,link={sensor,sizeof(void *)+1,2},*sp=&link;
static const char *pr_name(long id)
{
    if (id==142) return "YAL_BNT_ThePrune_I4";
    for (unsigned i=0;i<sizeof oso_pr_actors/sizeof *oso_pr_actors;i++)
        if (oso_pr_actors[i].uid==id+1) return oso_pr_actors[i].name;
    return NULL;
}

static void prepare(unsigned mask)
{
    const OsoFadeNode *specs[]={oso_pr_back,oso_pr_out,oso_pr_upper,oso_pr_lower,
                                oso_pr_appear,oso_pr_switch};
    setup(mask);
    oso_pr_reset();
    expected=g_stEngineStructure.szLevelName="Plum_10";
    oso_sim=100;
    placed=moves=aligned=appeared=0;
    sector=7;
    grounded=walking=stable=1;
    return_fault=0;
    memset(dynamics,0,sizeof dynamics);
    memset(sites,0,sizeof sites);
    fields[8]=(AI_tdstDsgVarInfo){28,5,0};
    for (int i=0;i<7;i++) tabs[i]=scripts+i;
    scripts[0]=(AI_tdstScriptAI){intel,46};
    scripts[1]=(AI_tdstScriptAI){reflex,16};
    for (int i=0;i<4;i++) {
        heroes[i].ai.p_p_stScriptAI=tabs;
        reactions[i].p_p_stScriptAI=tabs+1;
        heroes[i].mind.p_stReflex=reactions+i;
    }
    for (int i=0;i<6;i++) {
        const OsoFadeNode *s=specs[i];
        commands[i].p_stNodeInterpret=trees[i];
        for (int j=0;;j++,s++) {
            AI_tdstNodeInterpret *n=trees[i]+j;
            n->ucDepth=s->depth; n->eType=s->type; n->uwNodeToSkip=77;
            if (s->type==23) n->uParam.p_stEngObjValue=s->arg==PR_RAY ? &heroes->obj : &sites[s->arg].obj;
            else if (s->type==28) n->uParam.pComport=s->arg==PR_I10 ? intel+9 : reflex+13;
            else n->uParam.lValue=s->arg;
            if (!s->depth) break;
        }
    }
    root.hFirstElementDyn=NULL;
    for (unsigned i=0;i<sizeof oso_pr_actors/sizeof *oso_pr_actors;i++) {
        const OsoPrActor *p=oso_pr_actors+i;
        HIE_tdstSuperObject *h=sites+p->uid;
        int k=p->uid==69 ? 4 : p->model==61 ? 0 : p->model==62 ? 1 : p->model==63 ? 2 : 3;
        scripts[k+2]=(AI_tdstScriptAI){ctrl+k,k==4 ? 2 : 1};
        ctrl[k+(k==4)]=(AI_tdstComport){commands+k+(k!=0),NULL,k ? 1 : 2};
        h->ai.p_p_stScriptAI=tabs+k+2;
        h->ai.p_stCurrentComport=ctrl+k+(k==4);
        h->st.h_SuperObject=h;
        h->st.otObjectPersonalType=p->uid-1;
        h->st.otObjectFamilyType=p->family;
        h->st.otObjectModelType=p->model;
        h->st.ucMiscFlags=GAM_C_Active;
        h->obj=(tdstEngineObject){&h->brain,&h->st,&h->draw};
        h->brain.p_stMind=&h->mind;
        h->mind.p_stIntelligence=&h->ai;
        h->mind.p_stDsgMem=&h->mem;
        h->mem=(AI_tdstDsgMem){&lp,NULL,h->vars};
        h->hGlobalMatrix=&h->pos;
        h->hFatherDyn=&root;
        h->hNextBrotherDyn=root.hFirstElementDyn;
        root.hFirstElementDyn=h;
    }
    sites[69].mem=(AI_tdstDsgMem){&sp,sites[69].vars+32,sites[69].vars};
    memcpy(sites[69].vars,&g_stEngineStructure.g_hMainActor,sizeof(void *));
    memcpy(sites[69].vars+32,sites[69].vars,sizeof(void *));
    sites[247].pos.x=120; sites[248].pos.x=8; sites[69].pos.x=80;
    sites[249].pos.x=91.107f;
}

/* The stub, not the policy, chooses the native condition, writes d0,
 * changes orientation/behavior, invokes P200 and finally sets NoAI. */
static void pr_eval(HIE_tdstSuperObject *a,AI_tdstNodeInterpret *n,AI_tdstGetSetParam *value)
{
    int uid=(int)a->st.otObjectPersonalType+1,pair=uid==250 || uid==251,at=pair ? 4 : 3;
    HIE_tdstSuperObject *h=body(n+at),*anchor;
    float distance=sqrtf(oso_morb_square(a,h));
    Vector v;
    (void)value;
#define STEP(k) do { if (!oso_pr_step(a,n+(k))) return; } while (0)
    STEP(0);
    assert(!n[at].uwNodeToSkip);
    if (fault!=NO_EDGE) oso_pr_sample(a,a,fault==WRONG_RANGE ? heroes : h,n+at+1,distance);
    if (!(distance<n[at+1].uParam.xValue)) return;
    if (fault==LOST_BEFORE_DSG) leases[h-heroes]+=UINT64_C(1)<<32;
    if (uid<=249) {
        STEP(6); assert(body(n+8)==h); h->vars[28]=2;
        STEP(11); assert(body(n+12)==h && n[13].uParam.pComport==intel+9);
        STEP(14); assert(body(n+15)==h && n[16].uParam.pComport==reflex+13);
        STEP(17); appeared=1u<<(h-heroes);
        return;
    }
    if (pair) {
        if (!!body(n+(g_ucNRule==1 ? 7 : 8))->vars[0]!=(g_ucNRule==1)) return;
        if (g_ucNRule==2) { STEP(11); body(n+13)->vars[0]=1; }
        at=g_ucNRule==1 ? 10 : 16;
    } else {
        if (uid==254) {
            STEP(6); assert(body(n+7)==h && body(n+11)==sites+214);
            aligned=1u<<(h-heroes);
        }
        at=uid==254 ? 13 : 6;
    }
    STEP(at);
    assert(body(n+at+1)==h);
    anchor=body(n+at+3); v=anchor->pos;
    if (fault==WRONG_BYTES) v.x++;
    if (fault==LOST_BEFORE_HP) ++connections[h-heroes];
    if (!oso_pr_move(a,fault==WRONG_RECIPIENT ? heroes : h,n+at+5,oso_life_dyn(h),&v,0)) return;
    if (fault!=NO_SETTER) { h->pos=v; ++moves; }
    if (fault!=WRONG_SITE) oso_pr_move(a,h,n+at+5,oso_life_dyn(h),&v,1);
    if (pair) {
        if (g_ucNRule==2) { STEP(21); assert(body(n+22)==h); aligned=1u<<(h-heroes); }
        STEP(g_ucNRule==1 ? 15 : 28);
        a->st.ulCustomBits|=GAM_C_CustBitNoAI;
    }
#undef STEP
}

static int invoke(int uid,int index)
{
    HIE_tdstSuperObject *a=sites+uid;
    AI_tdstNodeInterpret *n=a->ai.p_stCurrentComport->p_stRules[index-1].p_stNodeInterpret;
    AI_tdstGetSetParam value={0};
    g_ucNRule=index; g_p_stIntelligence=&a->ai;
    return oso_pr_rule(a,&a->ai,n,&value,1);
}
static void tick(void) { ++oso_sim; oso_pr_flush(); }

static void arrive(unsigned mask,unsigned placed_mask,int gate,long before,long after)
{
    OsoEcoRun run={0};
    OsoEco pin={0};
    prepare(mask);
    g_stEngineStructure.lSubMapNumber=after;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=4243;
    for (int i=0;i<4;i++) heroes[i].pos=(Vector){126.330688f,-133.98584f,-100.250053f};
    heroes->ai.p_stCurrentComport=intel;
    reactions->p_stCurrentComport=reflex+13;
    pin.profile=oso_eco_profiles+(gate==223 ? 3 : 2);
    pin.who.main=heroes;
    pin.who.submap=before;
    run.pin=&pin;
    run.phase=4;
    run.rule=3;
    run.consumed=gate!=0;
    oso_eco_run=&run;
    oso_pr_link(heroes);
    oso_eco_run=NULL;
    oso_pr_placed(placed_mask);
}

static void link_party(unsigned mask,unsigned placed_mask,int gate)
{
    /* R7 cold entry: native $02 lookup succeeds but the number stays zero. */
    arrive(mask,placed_mask,gate,0,0);
}

static unsigned held_at(unsigned long frame)
{
    unsigned held=0;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=frame;
    oso_pr_descent_tick();
    for (unsigned i=0;i<4;i++) if (oso_pr_held(heroes+i)) held|=1u<<i;
    assert(!oso_pr_held(sites+143));
    return held;
}

static void descent(void)
{
    /* 2xait2es: #143 disabled 4246..4392. P2 was already on lava at
     * 4309 while the primary had not yet begun its native descent. */
    link_party(15,15,223);
    for (unsigned t=4244;t<=4371;t++) {
        if (t==4250) heroes->ai.p_stCurrentComport=intel+45;
        assert(held_at(t)==14);
        assert(!moves && !placed && !appeared && !sites[251].vars[0]);
    }
    heroes->ai.p_stCurrentComport=intel+2;
    reactions->p_stCurrentComport=reflex+2;
    assert(!held_at(4372));
    heroes->ai.p_stCurrentComport=intel+45;
    reactions->p_stCurrentComport=reflex+13;
    assert(!held_at(4373));
    link_party(15,11,223); assert(held_at(4244)==10);
    link_party(9,9,223); assert(held_at(4244)==8);
    link_party(15,15,221); assert(!held_at(4244));
    link_party(15,15,0); assert(!held_at(4244));
    link_party(15,14,223); assert(!held_at(4244));
    arrive(15,15,223,0x10000,0); assert(!held_at(4244));
    arrive(15,15,223,0,0x20000); assert(!held_at(4244));
    arrive(15,15,223,0x10000,0x20000); assert(held_at(4244)==14);
    assert(!held_at(4274)); /* never entered I46 */
    for (int k=0;k<15;k++) {
        link_party(15,15,223);
        assert(held_at(4244)==14);
        switch (k) {
        case 0: connections[1]+=10; break;
        case 1: leases[1]+=UINT64_C(1)<<32; break;
        case 2: identities[1]+=10; break;
        case 3: terminal=2; break;
        case 4: heroes[1].pos.z-=.1f; break;
        case 5: dynamics[1].linked=1; break;
        case 6: fresh=2; break;
        case 7: dead=2; break;
        case 8: ++g_stEngineStructure.lSubMapNumber; break;
        case 9: reactions->p_stCurrentComport=reflex+3; break;
        case 10: client=1; break;
        case 11: oso_pr_reset(); break;
        case 12: ++leases[0]; break;
        case 13: heroes->ai.p_stCurrentComport=intel+45; break;
        case 14: reconnect=1; break;
        }
        assert(held_at(k==13 ? 4424 : 4245)==(k<8 ? 12u : 0u));
        assert(!oso_pr_held(heroes+1));
    }
}

static void prune_exit(void)
{
    AI_tdstComport fi[10]={0},fr[8]={0};
    AI_tdstScriptAI is={fi,10},rs={fr,8},*ip=&is,*rp=&rs;
    AI_tdstIntelligence reaction={0};
    AI_tdstDsgVarInfo info[34]={0};
    AI_tdstDsgVar schema={info,143,34},*fp=&schema;
    char initial[523]={0},copy[4][523];
    HIE_tdstSuperObject *f=sites+143;
    initial[518]=1;
    for (int k=0;k<=15;k++) {
        prepare(15);
        fields[10]=(AI_tdstDsgVarInfo){518,0,0};
        info[22]=(AI_tdstDsgVarInfo){139,0,0};
        heroes->mem.p_cDsgMemBufferInit=initial;
        heroes[1].pos.x=1;
        heroes->hFatherDyn=f;
        dynamics->linked=dynamics->rider=1;
        f->hFatherDyn=&root;
        f->st.h_SuperObject=f;
        f->st.ucSaveHitPoints=GAM_g_ulEngineTrameNumber;
        f->st.otObjectPersonalType=142;
        f->st.otObjectFamilyType=14;
        f->st.otObjectModelType=15;
        f->st.ucMiscFlags=GAM_C_Active;
        f->obj.h_Brain=&f->brain;
        f->brain.p_stMind=&f->mind;
        f->mind=(AI_tdstMind){&schema,&f->ai,&reaction,&f->mem};
        f->mem=(AI_tdstDsgMem){&fp,NULL,f->vars};
        f->vars[139]=1;
        f->ai.p_p_stScriptAI=&ip;
        f->ai.p_stCurrentComport=fi+4;
        reaction.p_p_stScriptAI=&rp;
        reaction.p_stCurrentComport=fr+4;
        assert(invoke(k==12 ? 254 : 250,k==12 ? 1 : 2)==1 && oso_pr.seat==2);
        tick(); assert(!placed && !heroes->vars[518]);
        switch (k) {
        case 1: f->st.otObjectPersonalType=118; break;
        case 2: f->vars[139]=0; break;
        case 3: f->ai.p_stCurrentComport=fi+3; break;
        case 4: --f->st.ucSaveHitPoints; break;
        case 5: info[22].ulOffsetInDsgMem=138; break;
        case 6: fields[10].eSaveType=1; break;
        case 7: dynamics->rider=0; break;
        case 8: dynamics->carry=1; break;
        case 9: case 10: case 11: return_fault=k-8; break;
        case 13: connections[0]+=10; break;
        case 14: heroes->vars[518]=2; break;
        case 15: f->mem.p_cDsgMemBufferInit=f->vars; break;
        }
        for (int i=0;i<4;i++) memcpy(copy[i],heroes[i].vars,523);
        tick();
        assert(placed==((k==7 || k==8 || k==9 || k==13) ? 12 : 13));
        if (!k) {
            printf("P2 #250 -> #247, placed=%u, P1 d10=%d d16=%d\n",
                   placed,heroes->vars[518],heroes->vars[515]);
#ifndef PR_BEFORE
            copy[0][518]=1;
#endif
        }
        for (int i=0;i<4;i++) assert(!memcmp(copy[i],heroes[i].vars,523));
        assert(initial[518]==1 && f->vars[139]==(k!=2));
    }
}

int main(void)
{
    prune_exit();
    descent();
    for (unsigned mask=1;mask<16;mask++) for (unsigned i=0;i<4;i++) if (mask&(1u<<i)) {
        prepare(mask);
        heroes[i].pos.x=1;
        assert(invoke(250,1)==1 && !moves && !oso_pr.seat);
        assert(invoke(250,2)==1 && moves==1 && sites[251].vars[0]==1 && !sites[250].vars[0]);
        assert(oso_pr.seat==i+1 && oso_pr.to==247 && aligned==(1u<<i));
        assert(body(trees[1]+4)==heroes && trees[1][4].uwNodeToSkip==77);
        assert(invoke(247,1)==1 && appeared==(1u<<i));
        tick(); assert(!placed);
        walking=0; tick(); assert(!placed);
        walking=1; grounded=0; tick(); assert(!placed);
        grounded=1; stable=0; tick(); assert(!placed);
        stable=-1; tick(); assert(!placed);
        stable=1; sector=6; tick(); assert(!placed);
        sector=7; tick(); tick(); assert(placed==(mask&~(1u<<i)) && !oso_pr.seat);
    }
    prepare(15); heroes[3].pos.x=1; sites[251].vars[0]=1;
    assert(invoke(251,1)==1 && oso_pr.to==248 && !aligned);
    heroes[0].pos.x=8; heroes[3].pos.x=8.5f;
    assert(invoke(248,1)==1 && appeared==8 && !heroes[0].vars[28]);
    prepare(15); heroes[1].pos.x=1;
    assert(invoke(254,1)==1 && oso_pr.to==247 && aligned==2 && !sites[251].vars[0]);
    assert(!sites[254].st.ulCustomBits);
    dynamics[0].linked=dynamics[0].rider=dynamics[2].linked=dynamics[3].carry=1;
    tick(); tick(); assert(placed==1);
    prepare(15); heroes[1].pos.x=heroes[2].pos.x=1;
    assert(invoke(253,1)==1 && oso_pr.to==69 && oso_pr.seat==2);
    assert(!sites[253].st.ulCustomBits && !sites[69].st.ulCustomBits);
    g_p_stIntelligence=&sites[69].ai;
    assert(oso_pr_zone(sites+69,sites+69,heroes,1,trees[5]+5)==heroes+1);
    assert(!oso_pr_zone(sites+69,sites+69,heroes,2,trees[5]+5));
    assert(!oso_pr_zone(sites+69,sites+69,heroes,1,trees[5]+4));
    assert(invoke(249,1)<0 && !appeared);
    heroes[1].pos.x+=1.5f;
    assert(invoke(249,1)==1 && appeared==2);
    tick(); connections[0]+=10; dead=4; tick(); assert(placed==8);
    prepare(3); heroes[1].pos.x=1; assert(invoke(253,1)==1);
    grounded=0;
    for (int k=0;k<11;k++) { heroes[1].pos.x++; tick(); }
    assert(!placed && oso_pr.seat==2);
    paused=1; grounded=1; tick(); assert(!placed);
    paused=0; tick(); assert(placed==1 && heroes[0].pos.x==91);
    prepare(3); heroes[1].pos.x=1; assert(invoke(254,1)==1);
    grounded=0;
    for (int k=0;k<11;k++) { heroes[1].pos.x++; tick(); }
    grounded=1; tick(); assert(!placed && !oso_pr.seat);
    for (int k=0;k<12;k++) {
        prepare(15); heroes[1].pos.x=1;
        assert(invoke(253,1)==1 && oso_pr.seat==2);
        tick();
        switch (k) {
        case 0: connections[1]+=10; break;
        case 1: leases[1]+=UINT64_C(1)<<32; break;
        case 2: identities[1]+=10; break;
        case 3: terminal=2; break;
        case 4: ++g_stEngineStructure.lSubMapNumber; break;
        case 5: reconnect=1; break;
        case 6: oso_collect=2; break;
        case 7: oso_pr_reset(); break;
        case 8: heroes[1].pos.x+=3; break;
        case 9: oso_sim+=301; break;
        case 10: fresh=2; break;
        case 11: dead=2; break;
        }
        tick(); assert(!placed && !oso_pr.seat);
    }
    { enum Fault cases[]={WRONG_RANGE,NO_EDGE,WRONG_RECIPIENT,LOST_BEFORE_HP,LOST_BEFORE_DSG,
                          WRONG_BYTES,NO_SETTER,WRONG_SITE};
      for (unsigned i=0;i<sizeof cases/sizeof *cases;i++) {
          prepare(15); heroes[1].pos.x=1; fault=cases[i];
          invoke(253,1); tick(); tick();
          assert(!oso_pr.seat && !placed && moves==(fault==WRONG_SITE));
      }
    }
    prepare(15); heroes[1].pos.x=4;
    invoke(253,1); assert(!moves);
    heroes[1].pos.x=3; invoke(250,2); assert(!moves && !sites[251].vars[0]);
    heroes[1].pos.x=1;
    assert(!invoke(249,1));
    client=1; assert(!invoke(253,1)); client=0;
    g_stEngineStructure.szLevelName="Plum_00"; assert(!invoke(253,1));
    g_stEngineStructure.szLevelName="Plum_10";
    row="invalid"; assert(invoke(253,1)<0); row=NULL;
    trees[2][9].uParam.p_stEngObjValue=&sites[249].obj;
    assert(invoke(253,1)<0 && !moves);
    prepare(3); heroes[1].pos.x=1; heroes[1].mem.p_cDsgMemBuffer=heroes->vars;
    assert(invoke(253,1)<0 && !moves);
    puts("Plum: all 32 live mask/owner pairs; DS1, XAP, apparition, motion, loss and floor checks passed");
    return 0;
}
