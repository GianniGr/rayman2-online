/* Isolated C11 fixture. Reuse the Morb fixture's private hero, lease,
 * draw and engine types; provide ECO's immediate command interpreter. */
#define main(args) original_fade_tests(args)
#include "test_morb_fade.c"
#undef main

static const char *eco_name(long id);
static void eco_eval(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
static void eco_reinit(AI_tdstIntelligence *);
static void eco_recovery_cases(void);
static void eco_observe(void *actor,unsigned rule,const char *label,int seat)
{
    assert(actor==gates && rule==(unsigned)g_ucNRule && label);
    observed=seat;
}
#define oso_ai_observe eco_observe
#define fn_szFindPersonalTypeNameOfPersonalType eco_name
#define fn_p_stIntelligenceEvalTreeEngine eco_eval
#define fn_vReinitComport eco_reinit
#include "oso_eco_exit.h"
#undef fn_vReinitComport

static AI_tdstNodeInterpret starts[12],outer[22],radial[22],local[37],back[2][18],dispatch[8][12];
static Rule eco_rules[5][12];
static AI_tdstComport behaviors[5];
static AI_tdstScriptAI eco_script={behaviors,5},*eco_table=&eco_script;
static AI_tdstDsgVarInfo eco_fields[]={
    {0,5,0},{4,5,0},{8,7,0},{12,7,0},{16,9,0},{ECO_SPAN,7,0},{ECO_DISTANCE,7,0}
};
static AI_tdstDsgVar schema={eco_fields,ECO_DISTANCE+4,7},*eco_schema=&schema;
static char initial[ECO_DISTANCE+4];
static const OsoEcoProfile *p;
static int if4,bad_name,route,retreats;
enum Extra { NONE, NO_DISPLAY, SKIP_SAMPLE, WRONG_DISPLAY, WRONG_READ, NO_ACK, SWITCH_FLIP,
             SKIP_COPY, BAD_SELECTOR, NO_INNER, BAD_ALPHA, WRONG_SWITCH, LEASE_AT_DISPLAY,
             SOCKET_AT_RANGE };
static enum Extra extra;

static const char *eco_name(long id)
{
    if (bad_name) return "ECO_au_revoir_rayman";
    if (id==66 || id==67) return oso_eco_levers[id-66];
    return p->name;
}

static void build(AI_tdstNodeInterpret *to,const OsoFadeNode *spec,int rule)
{
    for (;;to++,spec++) {
        to->uwNodeToSkip=77;
        to->ucDepth=spec->depth;
        to->eType=spec->type;
        switch (spec->arg) {
        case ECO_I2: case ECO_I3: case ECO_I4: case ECO_I5:
            to->uParam.pComport=behaviors+(-spec->arg-1); break;
        case ECO_HERO: to->uParam.p_stEngObjValue=&heroes[0].obj; break;
        case ECO_KEY: to->uParam.lValue=oso_eco_routes[rule].selector; break;
        case ECO_MAP: to->uParam.szString=oso_eco_routes[rule].literal; break;
        default: to->uParam.lValue=spec->arg;
        }
        if (!spec->depth) return;
    }
}

static void put(char *buf,int offset,float f) { memcpy(buf+offset,&f,4); }
static int key(void)
{
    int32_t k;
    memcpy(&k,gates->vars,4);
    return k;
}

static void start(int index,unsigned mask)
{
    static const unsigned counts[]={1,2,1,12,2};
    int i;
    int32_t keys[2];
    HIE_tdstSuperObject *lever=NULL;
    setup(mask);
    oso_eco_reset();
    p=oso_eco_profiles+index;
    expected=g_stEngineStructure.szLevelName=p->map;
    if4=1;
    extra=NONE;
    route=bad_name=retreats=0;
    for (i=0;i<4;i++) heroes[i].pos.x=100;
    for (i=0;i<5;i++) behaviors[i]=(AI_tdstComport){eco_rules[i],NULL,counts[i]};
    build(starts,oso_eco_init,0);
    build(outer,oso_eco_entry,0);
    build(radial,oso_eco_radial,0);
    build(local,oso_eco_plane,0);
    eco_rules[0][0].p_stNodeInterpret=starts;
    eco_rules[1][0].p_stNodeInterpret=radial;
    eco_rules[2][0].p_stNodeInterpret=outer;
    eco_rules[4][0].p_stNodeInterpret=local;
    for (i=0;i<2;i++) {
        build(back[i],oso_eco_retreat,0);
        eco_rules[i ? 4 : 1][1].p_stNodeInterpret=back[i];
    }
    for (i=0;i<8;i++) {
        build(dispatch[i],oso_eco_dispatch+(i ? 4 : 0),i+1);
        eco_rules[3][i].p_stNodeInterpret=dispatch[i];
    }
    gates->st.otObjectPersonalType=p->uid-1;
    gates->st.otObjectFamilyType=p->family;
    gates->st.otObjectModelType=p->model;
    gates->st.ulCustomBits=p->lever ? (1ul<<28)|GAM_C_CustBitNoAI : 0;
    gates->ai=(AI_tdstIntelligence){&eco_table,behaviors,behaviors+2,NULL};
    gates->mem=(AI_tdstDsgMem){&eco_schema,initial,gates->vars};
    gates->mind.p_stAIModel=&schema;
    if (p->lever) {
        lever=gates+1;
        lever->st.otObjectPersonalType=p->lever-1;
        lever->st.otObjectFamilyType=26;
        lever->st.otObjectModelType=33;
        lever->st.ulCustomBits=0;
    } else gates->hNextBrotherDyn=NULL;
    keys[0]=oso_eco_routes[p->first].selector;
    keys[1]=oso_eco_routes[p->alternate].selector;
    memcpy(initial,keys,8);
    put(initial,8,p->inner);
    put(initial,12,p->outer);
    memcpy(initial+16,&lever,sizeof lever);
    put(initial,ECO_SPAN,100);
    put(initial,ECO_DISTANCE,100);
    memcpy(gates->vars,initial,sizeof initial);
    put(gates->vars,ECO_SPAN,p->outer-p->inner);
}

static void edge(AI_tdstNodeInterpret *ref,AI_tdstGetSetParam *value)
{
    if (fault==NO_EDGE) return;
    gates->ai.p_stPrevComport=gates->ai.p_stCurrentComport;
    gates->ai.p_stCurrentComport=ref->uParam.pComport;
    value->changed=1;
}

static int display(HIE_tdstSuperObject *h,AI_tdstNodeInterpret *next,int procedure,float x)
{
    if (extra==NO_DISPLAY) return 1;
    if (extra==LEASE_AT_DISPLAY) ++leases[h-heroes];
    if (!oso_eco_display(gates,extra==WRONG_DISPLAY ? heroes : h,next,procedure)) return 0;
    if (procedure==11) {
        if (x) h->lDrawModeMask&=~8L;
        else h->lDrawModeMask|=8;
        h->draw.lDrawMask=h->lDrawModeMask;
    } else h->fTransparenceLevel=extra==BAD_ALPHA ? 99 : fminf(255,fmaxf(0,x));
    return 1;
}

/* Deliberately model the two rules separately. Native Y uses the rotated
 * gate (here local Y = world X), including the case of a zero span. */
static void eco_eval(HIE_tdstSuperObject *a,AI_tdstNodeInterpret *n,AI_tdstGetSetParam *value)
{
    HIE_tdstSuperObject *h,*lever;
    int i,phase=(int)(a->ai.p_stCurrentComport-behaviors)+1,k,at,sw;
    float d,span;
    unsigned hp;
    const char *literal;
    char same[32];
    assert(a==gates && oso_eco_running && n!=eco_rules[phase-1][g_ucNRule-1].p_stNodeInterpret);
    for (i=0;n[i].ucDepth;i++) assert(!n[i].uwNodeToSkip);
#define STEP(j) do { if (!oso_eco_step(a,n+(j))) return; } while (0)
    STEP(0);
    if (phase==3) {
        h=body(n+3);
        d=sqrtf(oso_morb_square(a,h));
        oso_eco_sample(a,a,fault==WRONG_RANGE ? heroes : h,n+4,0,d);
        if (extra==SOCKET_AT_RANGE) ++connections[h-heroes];
        if (d>=p->outer) return;
        STEP(6);
        STEP(8);
        assert(body(n+9)==h);
        if (!display(h,n+12,11,1)) return;
        STEP(12);
        k=a->st.ulCustomBits&(1ul<<28) ? 19 : 16;
        STEP(k);
        edge(n+k+1,value);
    } else if (phase==4) {
        k=0;
        if (g_ucNRule==1) {
            h=body(n+1);
            assert(h==body(n+3));
            hp=h->st.ucHitPoints;
            oso_eco_read(a,n+4,extra==WRONG_READ ? &heroes->obj : &h->obj,hp);
            if (fault==LOST_BEFORE_HP) ++connections[h-heroes];
            if (fault!=NO_SETTER && oso_eco_hp(a,n+4,
                fault==WRONG_RECIPIENT ? &heroes->obj : &h->obj,hp)) {
                ++hp_calls;
                h->st.ucSaveHitPoints=hp;
                if (extra!=NO_ACK) oso_eco_saved(a,n+4,&h->obj,hp);
            }
            if (fault==LOST_AFTER_HP) ++identities[h-heroes];
            STEP(4);
            k=4;
        }
        if (n[k+3].uParam.lValue!=key()) return;
        STEP(k+5);
        if (fault==WRONG_HP) heroes[3].st.ucHitPoints--;
        if (fault==LOST_AT_REQUEST) leases[3]+=UINT64_C(1)<<32;
        if (fault==WRONG_BRANCH) a->st.ulCustomBits^=1ul<<28;
        if (extra==SWITCH_FLIP) gates[1].st.ulCustomBits^=1ul<<27;
        if (extra==BAD_SELECTOR) ++a->vars[0];
        literal=n[k+6].uParam.szString;
        strcpy(same,literal);
        ++attempts;
        if (oso_eco_allow(fault==WRONG_ACTOR ? heroes : a,n+k+(fault==WRONG_SITE ? 6 : 7),
                          fault!=WRONG_AUTO,fault==WRONG_LITERAL ? same : literal) && fault!=POLICY_VETO) {
            ++requests;
            route=g_ucNRule;
            if (strchr(literal,'$')) ++g_stEngineStructure.lSubMapNumber;
            else host=0;
        }
    } else if (g_ucNRule==2) {
        d=oso_eco_float(a->vars,ECO_DISTANCE);
        if (!if8 || !(d>p->outer)) return;
        STEP(5);
        h=body(n+6);
        if (!display(h,n+9,12,n[8].uParam.xValue)) return;
        STEP(9);
        assert(body(n+10)==h);
        if (!display(h,n+13,11,0)) return;
        STEP(13);
        STEP(15);
        edge(n+16,value);
        ++retreats;
    } else {
        assert(phase==2 || phase==5);
        h=body(n+(phase==5 ? 4 : 3));
        at=phase==5 ? 7 : 4;
        if (phase==5) {
            d=h->pos.x-a->pos.x;
            assert(n[6].eType==0 && n[6].uParam.lValue==11);
            oso_eco_sample(a,fault==WRONG_ORIGIN ? a : h,a,n+7,1,d);
            d=fabsf(d);
        } else {
            d=sqrtf(oso_morb_square(a,h));
            if (extra!=SKIP_SAMPLE) oso_eco_sample(a,a,h,n+4,0,d);
        }
        if (fault!=OLD_ALPHA) put(a->vars,ECO_DISTANCE,d);
        STEP(at);
        assert(body(n+at+1)==h);
        span=oso_eco_float(a->vars,ECO_SPAN);
        if (!display(h,n+at+10,12,span ? (d-p->inner)/span*255 : 0)) return;
        STEP(at+10);
        if (extra!=NO_INNER && (!if4 || !(d<p->inner))) return;
        if (phase==5) {
            STEP(22);
            memcpy(&lever,a->vars+16,sizeof lever);
            sw=lever && !(lever->st.ucMiscFlags&1) && (lever->st.ulCustomBits&(1ul<<27));
            if (sw || extra==WRONG_SWITCH) {
                STEP(31);
                if (extra!=SKIP_COPY) memcpy(a->vars,a->vars+4,4);
            }
            STEP(34);
            edge(n+35,value);
        } else {
            STEP(19);
            edge(n+20,value);
        }
    }
#undef STEP
}

static int evaluate(int rule)
{
    AI_tdstGetSetParam value={0};
    AI_tdstIntelligence *ai=&gates->ai;
    AI_tdstNodeInterpret *tree=ai->p_stCurrentComport->p_stRules[rule-1].p_stNodeInterpret;
    AI_tdstNodeInterpret before[37];
    int result,count=1;
    while (tree[count-1].ucDepth) ++count;
    memcpy(before,tree,count*sizeof *tree);
    g_ucNRule=rule;
    g_p_stIntelligence=ai;
    result=oso_eco_rule(gates,ai,tree,&value,1);
    assert(!oso_eco_running && !oso_eco_run && !memcmp(before,tree,count*sizeof *tree));
    return result;
}

static int finish(void)
{
    int i;
    assert(gates->ai.p_stCurrentComport==behaviors+3 && !requests);
    for (i=1;i<=8;i++) {
        if (evaluate(i)<0) return 0;
        if (attempts) return requests;
    }
    return 0;
}

#include "eco_recovery_cases.inc"

static void contact(int index)
{
    start(index,10);
    gates->st.ulCustomBits&=~GAM_C_CustBitNoAI;
    heroes[0].pos.x=0; /* vacant template */
    heroes[3].pos.x=(p->inner+p->outer)*.5f;
    if (p->lever==68) heroes[3].pos.x=-4;
    assert(evaluate(1)==1 && observed==4);
    heroes[1].pos.x=0; /* closer after entry */
    if4=0;
    assert(evaluate(1)==1 && evaluate(2)==1 && !hp_calls && !requests);
    assert(heroes[0].fTransparenceLevel==231 && heroes[1].fTransparenceLevel==231 &&
           !(heroes[3].lDrawModeMask&8) && heroes[0].st.ucSaveHitPoints==1);
    if (p->lever!=68) assert(fabsf(heroes[3].fTransparenceLevel-127.5f)<.001f);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_eco_tick();
    if4=1;
    heroes[3].pos.x=-1;
}

int main(void)
{
    int i,j;
    static const enum Fault faults[]={NO_SETTER,WRONG_RECIPIENT,LOST_BEFORE_HP,LOST_AFTER_HP,
        LOST_AT_REQUEST,WRONG_HP,WRONG_SITE,WRONG_LITERAL,WRONG_AUTO,WRONG_BRANCH,WRONG_ACTOR};
    for (i=0;i<ECO_COUNT;i++) {
        start(i,1);
        heroes[0].pos.x=p->outer;
        if (p->lever) {
            assert(evaluate(1)<0 && !observed);
            gates->st.ulCustomBits&=~GAM_C_CustBitNoAI;
        }
        assert(evaluate(1)==1 && !observed); /* strict outer */
        heroes[0].pos.x=p->outer-.1f;
        assert(evaluate(1)==1 && observed==1);
        heroes[0].pos.x=p->inner;
        assert(evaluate(1)==1 && evaluate(2)==1 && !attempts && !retreats);
        heroes[0].pos.x=p->outer;
        assert(evaluate(1)==1 && evaluate(2)==1 && !retreats);
        heroes[0].pos.x=p->outer+1;
        if8=0;
        assert(evaluate(1)==1 && evaluate(2)==1 && !retreats);
        if8=1;
        assert(evaluate(1)==1 && evaluate(2)==1 && retreats==1 && !restores &&
               heroes[0].fTransparenceLevel==255 && heroes[0].lDrawModeMask==0x18 &&
               gates->ai.p_stCurrentComport==behaviors+2);
        heroes[0].pos.x=1;
        assert(evaluate(1)==1 && evaluate(1)==1 && finish()==1 && route==p->first &&
               hp_calls==1 && heroes[0].st.ucSaveHitPoints==10 && !g_stEngineStructure.ucPreviousLevel);
        assert(evaluate(1)<0 && attempts==1 && hp_calls==1);
        for (j=0;j<=(i>=4);j++) {
            contact(i);
            if (p->lever) {
                heroes[3].pos.y=100; /* Y-local, not radial */
                if (j) gates[1].st.ulCustomBits|=1ul<<27;
            }
            assert(evaluate(1)==1 && finish()==1 && route==(j ? p->alternate : p->first) &&
                   observed==4 && hp_calls==1 && heroes[3].st.ucSaveHitPoints==7 &&
                   heroes[0].st.ucSaveHitPoints==1 && heroes[1].st.ucSaveHitPoints==1);
            if (i>=2) assert(restores==1 && heroes[3].fTransparenceLevel==231);
        }
    }
    start(1,15); dead=1; heroes[0].pos.x=0; heroes[1].pos.x=heroes[2].pos.x=1;
    assert(evaluate(1)==1 && observed==2 && evaluate(1)==1 && finish()==1);
    start(0,0); assert(evaluate(1)<0);
    start(0,2); fresh=2; assert(evaluate(1)<0);
    fresh=0; terminal=2; assert(evaluate(1)<0);
    terminal=0; heroes[1].pos.x=2; connections[1]=0; assert(evaluate(1)<0 && !observed);
    start(0,2); heroes[1].pos.x=1; fault=WRONG_RANGE; assert(evaluate(1)<0 && !observed);
    start(0,2); heroes[1].pos.x=1; extra=SOCKET_AT_RANGE;
    assert(evaluate(1)<0 && !observed && heroes[1].lDrawModeMask==0x18);
    start(0,2); heroes[1].pos.x=1; fault=NO_EDGE; assert(evaluate(1)<0 && restores==1);
    start(0,2); heroes[1].pos.x=1; extra=WRONG_DISPLAY; assert(evaluate(1)<0 && !observed);
    start(0,2); heroes[1].pos.x=1; extra=NO_DISPLAY; assert(evaluate(1)<0 && !observed);
    start(0,2); heroes[1].pos.x=1; heroes[1].obj.h_3dData=&heroes[0].draw; assert(evaluate(1)<0);
    start(0,1); gates->ai.p_stCurrentComport=behaviors; assert(evaluate(1)==0);
    start(0,1); client=1; assert(evaluate(1)==0 && oso_eco_allow(gates,NULL,0,NULL));
    client=0; campaign="0"; assert(evaluate(1)==0);
    campaign="1"; g_stEngineStructure.szLevelName="Plum_00"; assert(evaluate(1)==0);
    start(2,1); gates->st.otObjectPersonalType=221; assert(evaluate(1)==0);
    start(1,1); gates->ai.p_stCurrentComport=behaviors+3;
    assert(evaluate(1)<0 && !oso_eco_allow(gates,dispatch[1]+7,1,"astro_00"));
    contact(0); dead=8; oso_eco_tick(); dead=0; assert(evaluate(1)<0 && !restores);
    contact(0); active=2; oso_eco_tick(); active=10; assert(evaluate(1)<0 && !restores);
    contact(0); ++identities[3]; assert(evaluate(1)<0 && !restores);
    contact(0); ++connections[3]; oso_eco_tick(); --connections[3]; assert(evaluate(1)<0 && !restores);
    contact(0); leases[3]+=UINT64_C(1)<<32; assert(evaluate(1)<0 && !restores);
    contact(0); bound[3]=heroes+2; assert(evaluate(1)<0 && !restores);
    contact(0); reconnect=1; oso_eco_tick(); reconnect=0; assert(evaluate(1)<0 && !restores);
    contact(0); paused=1; oso_eco_tick(); assert(evaluate(1)<0 && !restores);
    paused=0; assert(evaluate(1)==1 && finish()==1);
    contact(0); gates->st.ulCustomBits|=GAM_C_CustBitNoAI; oso_eco_tick();
    gates->st.ulCustomBits=0; assert(evaluate(1)<0 && restores==1 && gates->ai.p_stCurrentComport==behaviors+1);
    contact(0); oso_eco_reset(); assert(evaluate(1)<0);
    contact(0); ++g_stEngineStructure.lSubMapNumber; assert(evaluate(1)<0);
    contact(0); ++initial[0]; assert(evaluate(1)<0);
    contact(0); gates->vars[0]=2; assert(evaluate(1)<0);
    contact(0); put(gates->vars,8,1); assert(evaluate(1)<0);
    contact(0); put(gates->vars,ECO_SPAN,0); assert(evaluate(1)<0);
    contact(0); bad_name=1; assert(evaluate(1)<0);
    contact(0); gates->st.otObjectFamilyType++; assert(evaluate(1)<0);
    contact(0); gates->mind.p_stAIModel=&fade; assert(evaluate(1)<0);
    contact(0); radial[14].uParam.lValue=0; assert(evaluate(1)<0);
    contact(0); back[0][1].uParam.lValue=6; assert(evaluate(1)<0);
    contact(0); dispatch[0][3].uParam.p_stEngObjValue=&heroes[3].obj; assert(evaluate(1)<0);
    contact(2); dispatch[6][6].uParam.szString="plum_10$03"; assert(evaluate(1)<0);
    contact(2); assert(evaluate(1)==1 && evaluate(1)==1 && evaluate(7)<0 && !attempts);
    contact(2); assert(evaluate(1)==1); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(evaluate(1)<0 && !hp_calls);
    contact(2); fault=OLD_ALPHA; assert(evaluate(1)<0);
    contact(2); extra=SKIP_SAMPLE; assert(evaluate(1)<0);
    contact(2); extra=BAD_ALPHA; assert(evaluate(1)<0);
    contact(2); extra=LEASE_AT_DISPLAY; assert(evaluate(1)<0 && !restores);
    contact(2); extra=NO_INNER; heroes[3].pos.x=7; assert(evaluate(1)<0);
    contact(4); fault=WRONG_ORIGIN; assert(evaluate(1)<0);
    contact(4); gates[1].st.otObjectPersonalType++; assert(evaluate(1)<0);
    contact(4); gates->vars[16]^=1; assert(evaluate(1)<0);
    contact(4); gates->vars[4]^=1; assert(evaluate(1)<0);
    contact(4); gates[1].st.ulCustomBits|=1ul<<27; gates[1].st.ucMiscFlags|=GAM_C_DesactivateAtAll;
    assert(evaluate(1)==1 && finish()==1 && route==6);
    contact(4); extra=SKIP_COPY; gates[1].st.ulCustomBits|=1ul<<27; assert(evaluate(1)<0 && !hp_calls);
    contact(4); extra=WRONG_SWITCH; assert(evaluate(1)<0);
    contact(4); extra=SWITCH_FLIP; assert(evaluate(1)==1 && !finish());
    contact(4); local[34].ucDepth=3; assert(evaluate(1)<0);
    contact(4); local[4].uParam.p_stEngObjValue=&heroes[3].obj; assert(evaluate(1)<0);
    contact(4); heroes[3].pos.x=-3; assert(evaluate(1)==1 && evaluate(2)==1 && !attempts);
    for (i=0;i<(int)(sizeof faults/sizeof *faults);i++) {
        contact(3);
        assert(evaluate(1)==1);
        fault=faults[i];
        heroes[3].st.ucSaveHitPoints=7;
        assert(!finish() && !requests && evaluate(1)<0);
        if (i<3) assert(!hp_calls);
    }
    contact(1); extra=WRONG_READ; assert(evaluate(1)==1 && !finish() && !hp_calls);
    contact(1); extra=NO_ACK; assert(evaluate(1)==1 && !finish() && !attempts);
    contact(1); extra=BAD_SELECTOR; assert(evaluate(1)==1 && !finish());
    contact(1); fault=POLICY_VETO; assert(evaluate(1)==1 && !finish() && attempts==1 &&
        evaluate(1)<0 && hp_calls==1 && restores==1);
    eco_recovery_cases();
    return 0;
}
