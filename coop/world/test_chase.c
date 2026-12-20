/* python -B -m world.chase_profiles --fixture. Synthetic placement, geometry,
 * effects and WORLD decode. Real node streams, If/Else, loop, Wait and rider. */
#define E_ti_EndTree 8
#define AI_M_GetRules(a) ((a)->p_stCurrentComport->p_stRules)
#define AI_M_GetRuleN(a,i) (AI_M_GetRules(a)+(i))
#define AI_M_GetNodeInterpret(r) ((r)->p_stNodeInterpret)
#define AI_M_GetNbRules(a) ((a)->p_stCurrentComport->ucNbRules)
#define fn_h_StandardGameGetSuperObject(s) ((s)->h_SuperObject)
#include "chase_mock.inc"

static struct { int map,uid,phase,r; Node nodes[160]; } retail[]={
#include "chase_retail.inc"
};
static Rule list[6][4];
static SO aux,*links[10];
static int contacts,writes[4],ownerLoss,visible,hit,displayed,wrong;
static int sockets[4],partial;
static unsigned long netTick,stamp;
static float testRadius,range[4];
static char line[]="WORLD";
typedef struct { int id,flags,hp,maximum,interaction; char family[16],model[16]; } OsoEntity;
static OsoEntity packet[2];
#define OSO_ENTITY_CAP 2
#define eDsgVarType_Float 7
#define eDsgVarType_Integer 5
#define GAM_C_CustBitNoAI 1
#define GAM_C_CustBitDestroyWhenAnimEnded 2
#define fn_ulStandardGameGetCustomBits(st) (pad.d[17]+2*pad.d[18])
#define MTH_C_InfinitPlus 1.e30f
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
#define oso_team_wipe() 0
#define oso_reconnecting() 0
#define oso_scene_active() 0
static int hidden,entry;
static unsigned long lastFrame;
#define oso_scripted_entry() entry
#define HIE_fn_SO_bIsHidden(so) hidden
#define fn_bStandardGameIsTooFar(st) ((st)->ucMiscFlags&128)
#define fn_ulStandardGameGetLastTrame(st) lastFrame
#define oso_party_paused() 0
#define oso_mine_staged(x) 0
#define oso_shell_staged(x) 0
#define oso_ski_staged(x) 0
#define oso_razor_recovery_staged(x) 0
#define oso_impact_online() 1
#define oso_direct_connection(s) sockets[(s)-1]
#define oso_world_line() line
#define oso_snapshot_tick() netTick
#define oso_snapshot_epoch() 7
#define oso_level() g_stEngineStructure.szLevelName
#define oso_key_field(m,c,i,t,n) ((unsigned char *)&testRadius)
#define oso_key_bool(m,c,i) pad.d[i]
#define oso_key_byte(m,c,i) pad.d[i]
#define oso_ly_value(m,i,o,t,v) (pad.d[i]==(v))
#define oso_ly_link(m,i,o,so) ((so)!=NULL && links[i]==(so))
#define oso_ly_rule(m,r) (g_p_stIntelligence==&pad.ai && g_ucNRule==(r))
#define oso_key_mind(so) (&(so)->mind)
#define oso_cs_active(so) ((so)->hFatherDyn==&world && ((so)->st.ucMiscFlags&7)==6)
#define oso_bast10_bit(so) ((so)->d[28]!=0)
#define oso_sync_aiuser1(so,on) ((so)->d[28]=(on))
typedef void *tdxHandleToState;
#define oso_cs_clip(m,p,r,k,f) ((void *)((p)*100+(k)))
#define oso_cs_display(so,a) (displayed=(int)(a))
#define oso_type_label(s,id,m) strcpy(s,(m) ? "STN_planches" : "family")
#define oso_morb_square(so,hero) (range[(hero)-h]*range[(hero)-h])
typedef int MTH3D_tdstVector;
#define MTH3D_M_vSubVector(o,a,b) (*(o)=1)
#define MTH3D_M_xNorm1Vector(d) (*(d))
#define MTH_M_bLess(x,y) ((x)<(y))
#define MTH_M_xLongToReal(x) (x)
#define fn_ucStandardGameGetTooFarLimit(s) 10
static SO *oso_ly_find(int id,int family,int model,const char *name)
{
    if (wrong || !name) return NULL;
    if (id==pad.st.otObjectPersonalType+1 && family==pad.st.otObjectFamilyType &&
        model==pad.st.otObjectModelType) return &pad;
    return id==aux.st.otObjectPersonalType+1 ? &aux : NULL;
}
static int oso_decode_world(const char *s,OsoEntity *rows,long *hp,unsigned long *t,long *n,long *part)
{
    assert(s==line && hp);
    memcpy(rows,packet,sizeof packet);
    *t=stamp; *n=2; *part=partial;
    return 1;
}
#include "oso_chase.h"

static Node *fn_p_stEvalOperator(SO *a,Node *n,Value *v)
{
    Node *next=fn_p_stSkipThisArgument(n);
    int op=n->uParam.lValue;
    assert(a==&pad);
    if (op==24 && n[2].eType==1 && n[2].uParam.lValue==104) {
        assert(n[2].uParam.lValue==104);
        v->uParam.lValue=subject(n+1)->dyn.link==a && !veto;
    } else if (op==24 && n[2].uParam.lValue==75) {
        assert(n[1].eType==11 && links[n[1].uParam.lValue]==&aux);
        v->uParam.lValue=aux.d[28];
    } else if (op==24 && n[2].uParam.lValue==174) {
        assert(n[1].uParam.lValue==5);
        aux.d[28]=n[4].uParam.lValue;
    } else if (op==24) {
        SO *hero=subject(n+1);
        int i=(int)(hero-h);
        assert(i>=0 && i<4 && (contacts&(1<<i)));
        assert(n[2].uParam.lValue==232+writes[i]);
        if (n[2].uParam.lValue==233 && n[1].uParam.lValue==4) assert(subject(n+9)==hero);
        writes[i]++;
    } else if (op==11 && n[1].eType==2 && n[1].uParam.lValue==12) {
        subject(n+2)->d[15]=pad.d[8];
    } else if (op==11 && n[1].eType==11 && n[1].uParam.lValue==15) {
        pad.d[15]=1;
        if (ownerLoss) leases[1]++;
    } else if (op==11 && n[1].eType==11 && n[1].uParam.lValue==8 && n[2].uParam.lValue==54) {
        assert(contacts&(1<<(subject(n+5)-h)));
    }
    return next;
}

static Node *evaluate(SO *a,Node *n,Value *v)
{
    long id=n->uParam.lValue;
    Node *next=fn_p_stSkipThisArgument(n);
    Value x={0},y={0};
    assert(a==&pad && ++attempts<800);
    v->uParam.lValue=0;
    switch (n->eType) {
    case 0:
        if (id==9) return fn_p_stElseKeyWord(a,n+1,v);
        assert(id!=12);
        return fn_p_stIfKeyWord(a,n+1,v);
    case 1:
        if (id==24) {
            SO *hero=subject(n+2);
            ++tests;
            v->uParam.lValue=!!(contacts&(1<<(hero-h)));
            if (ownerLoss && hero==h+1) sockets[1]++;
        } else if (id==6 && n[1].eType==3 && n[1].uParam.lValue==3) {
            assert(fn_p_stEvalTree(a,n+2,&x)==n+3);
            v->uParam.lValue=x.uParam.p_stEngObjValue && range[x.uParam.p_stEngObjValue->so-h]<testRadius;
        } else if (id==6 && n[1].eType==3) {
            assert(subject(n+3)>=h);
            v->uParam.lValue=1;
        } else if (id==75) v->uParam.lValue=n[1].uParam.lValue==12 ? !visible : pad.d[28];
        else if (id==66) v->uParam.lValue=hit;
        else if (id==49) v->uParam.lValue=links[n[1].uParam.lValue]!=NULL;
        else if (id==7) v->uParam.lValue=testRadius>5;
        else if (id==2) {
            fn_p_stEvalTree(a,n+1,&x);
            v->uParam.lValue=!x.uParam.lValue;
        } else if (id==6) v->uParam.lValue=pad.d[0]<6;
        else {
            assert(id==0 || id==1 || id==4);
            assert(fn_p_stEvalTree(a,fn_p_stEvalTree(a,n+1,&x),&y)==next);
            v->uParam.lValue=id==0 ? x.uParam.lValue && y.uParam.lValue :
                id==1 ? x.uParam.lValue || y.uParam.lValue : x.uParam.lValue==y.uParam.lValue;
        }
        break;
    case 2: return fn_p_stEvalOperator(a,n,v);
    case 4:
        if (id==69) changed=1;
        if (id==174) pad.d[n[1].uParam.lValue]=n[2].uParam.lValue;
        if (id==323 || id==327) events=(id==323);
        break;
    case 5:
        if (!waiting) {
            waiting=n;
            assert(fn_p_stFrozenWaitInit(a,n+1)==next);
        }
        assert(waiting==n);
        v->uParam.lValue=fn_ucFrozenWait(a);
        break;
    case 11: v->uParam.lValue=pad.d[id]; break;
    case 12: v->uParam.lValue=id; break;
    default: fprintf(stderr,"unexpected node %u %ld actor %d rule %d\n",n->eType,id,
                     pad.st.otObjectPersonalType+1,g_ucNRule); assert(0);
    }
    return next;
}

static void init(int map,int uid,int peer)
{
    const OsoChaseSite *s=oso_chase_site(map,uid);
    setup(oso_collapse_platforms,uid);
    g_stEngineStructure.szLevelName=map==10 ? "Chase_10" : "Chase_22";
    pad.st.otObjectFamilyType=s->family;
    pad.st.otObjectModelType=s->model;
    pad.st.ucMiscFlags=6;
    platform.ulNbComport=s->behaviors;
    aux=pad;
    aux.st.otObjectPersonalType=peer-1;
    contacts=wrong=displayed=attempts=hit=ownerLoss=partial=0;
    visible=1;
    netTick=stamp=30;
    for (int i=0;i<4;i++) { sockets[i]=10+i; range[i]=100; writes[i]=0; }
    memset(links,0,sizeof links);
    memset(table,0,sizeof table);
    memset(list,0,sizeof list);
    for (unsigned i=0;i<sizeof retail/sizeof *retail;i++) {
        if (retail[i].map!=map || retail[i].uid!=uid) continue;
        int j=retail[i].phase-1,r=retail[i].r;
        table[j].p_stRules=list[j];
        list[j][r-1].p_stNodeInterpret=retail[i].nodes;
        if (table[j].ucNbRules<(unsigned)r) table[j].ucNbRules=r;
    }
    if (uid==86) { links[5]=&aux; testRadius=15; pad.d[0]=4; pad.d[1]=11000; }
    if (uid==98) { links[4]=&aux; testRadius=3; pad.d[0]=4; }
    if (uid==87) { links[0]=h; links[6]=&aux; pad.d[1]=pad.d[2]=pad.d[3]=1; }
    if (map==22 && uid==31) links[4]=h;
    if (map==10 && (uid==111 || uid==112)) pad.d[0]=1;
    if (map==10 && s->family==21) {
        pad.d[2]=2; pad.d[8]=42;
        list[2][0].p_stNodeInterpret[19].uParam.p_stEngObjValue=&h[0].obj;
    }
    packet[0]=(OsoEntity){uid,6,10,10,CH_ON,"family","STN_planches"};
    packet[1]=packet[0]; packet[1].id=peer;
}

static int turn(int phase,int r)
{
    Value v={0};
    Node *n=waiting ? waiting : list[phase-1][r-1].p_stNodeInterpret;
    assert(n);
    g_ucNRule=r;
    pad.ai.p_stCurrentComport=table+phase-1;
    attempts=0;
    int routed=oso_chase_rule(&pad,&pad.ai,n,&v,waiting!=NULL);
    assert(!oso_chase_running && !oso_chase_run);
    if (!routed && !client && pad.st.otObjectPersonalType==85 &&
        (phase==4 || (phase==6 && r==2)))
        fn_p_stIntelligenceEvalTreeEngine(&pad,n,&v);
    return routed;
}

int main(void)
{
    for (int i=0;i<40;i++) a_stTypeTable[i].p_fn_p_stEvalTypePtr=evaluate;
    init(22,86,31);
    live=14;
    range[1]=15; assert(turn(6,1)==1 && !events);
    range[1]=14; dead=2; assert(turn(6,1)==1 && !events);
    dead=0; assert(turn(6,1)==1 && events && !pad.d[28]);
    assert(!turn(6,2) && !pad.d[28]); /* near is not a hit */
    hit=1; visible=0; assert(!turn(6,2) && !pad.d[28]);
    visible=1; assert(!turn(6,2) && pad.d[28] && aux.d[28] && changed);
    assert(!turn(4,1) && waiting && deadline==8100);
    assert(oso_chase_detail(&pad,0)==CH_ON && !pad.d[6]);
    AI_g_ulCurrentTimerCount=8099; assert(!turn(4,1) && waitStarts==1);
    AI_g_ulCurrentTimerCount=8100; assert(!turn(4,1) && waitStarts==2 && deadline==11100);
    AI_g_ulCurrentTimerCount=11099; assert(!turn(4,1) && pad.d[28] && aux.d[28]);
    AI_g_ulCurrentTimerCount=11100; assert(!turn(4,1) && !waiting && !pad.d[28] && !aux.d[28]);
    pad.ai.p_stCurrentComport=table+1;
    assert(oso_chase_detail(&pad,0)==CH_OFF && !pad.d[6]);
    puts("P2 radius, native contact/visibility, 8000 + 3000, two edges, I2 rearm OK");
    for (int laser=0;laser<=1;laser++) {
        init(22,laser ? 87 : 31,86);
        contacts=14; dead=4; range[0]=1;
        assert(turn(laser ? 3 : 2,laser ? 3 : 1)==-1 && tests==3);
        assert(!writes[0] && writes[1]==3 && !writes[2] && writes[3]==3);
        init(22,laser ? 87 : 31,86);
        live=2; contacts=2; ownerLoss=1;
        assert(turn(laser ? 3 : 2,laser ? 3 : 1)==-1 && tests==1 && !writes[1]);
        wrong=1; assert(!turn(laser ? 3 : 2,laser ? 3 : 1));
    }
    puts("Laser + Damocles actual per-seat test, all recipients, lost socket OK");
    for (int i=0;i<4;i++) {
        const int ids[]={31,33,53,136};
        init(10,ids[i],0);
        support(1,&pad); support(2,&pad);
        assert(turn(3,1)==1 && pad.d[15] && h[1].d[15]==42 && h[0].d[15]==9 && h[2].d[15]==9);
        init(10,ids[i],0);
        pad.d[28]=1; assert(turn(3,1)==1 && pad.d[15] && h[0].d[15]==9);
        init(10,ids[i],0);
        support(1,&pad); ownerLoss=1;
        assert(turn(3,1)==1 && h[1].d[15]==9);
    }
    for (int uid=111;uid<=112;uid++) {
        init(10,uid,0);
        h[1].dyn.link=&pad;
        assert(turn(2,1)==-1 && !changed);
        support(1,&pad); veto=1; assert(turn(2,1)==1 && !changed && oso_chase_detail(&pad,0)==CH_OFF);
        veto=0; assert(turn(2,1)==1 && !changed && pad.d[17] && pad.d[18]);
        assert(oso_chase_detail(&pad,0)==CH_ON);
    }
    puts("Four fixed barrels, loss, alternate bit, ponton retail/rumble support OK");
    for (int i=1;i<4;i++) {
        init(10,33,0);
        pad.ai.p_stCurrentComport=table+2;
        table[2].ucNbRules=2; /* fixture imports I3r1 only */
        lastFrame=GAM_g_ulEngineTrameNumber;
        pad.d[28]=1; support(0,&pad);
        assert(!oso_chase_ridden_motion(&pad));
        support(i,&pad);
        assert(oso_chase_ridden_motion(&pad));
        h[i].dyn.link=&other; assert(!oso_chase_ridden_motion(&pad));
        support(i,&pad); h[i].hFatherDyn=&other; assert(!oso_chase_ridden_motion(&pad));
        support(i,&pad); dead=1u<<i; assert(!oso_chase_ridden_motion(&pad));
        dead=0; fresh=1u<<i; assert(!oso_chase_ridden_motion(&pad));
        fresh=0; client=i+1; assert(!oso_chase_ridden_motion(&pad));
        client=0; hidden=1; assert(!oso_chase_ridden_motion(&pad));
        hidden=0; entry=1; assert(!oso_chase_ridden_motion(&pad));
        entry=0; lastFrame++; assert(!oso_chase_ridden_motion(&pad));
        lastFrame--; pad.st.ucMiscFlags|=128; assert(!oso_chase_ridden_motion(&pad));
        pad.st.ucMiscFlags=6; pad.ai.p_stCurrentComport=table+4;
        assert(!oso_chase_ridden_motion(&pad));
    }
    puts("Chase_10 #33 I3 guest support, stale/partial links, host and visibility guards OK");
    init(22,98,22);
    assert(!turn(5,1));
    Value v={0};
    fn_p_stIntelligenceEvalTreeEngine(&pad,list[4][0].p_stNodeInterpret,&v);
    assert(!changed && !pad.d[28]);
    aux.d[28]=1;
    fn_p_stIntelligenceEvalTreeEngine(&pad,list[4][0].p_stNodeInterpret,&v);
    assert(changed && !pad.d[28]);
    puts("Native #98 I5: live unset #22 blocks arming, linked signal permits polling only");
    init(22,87,86);
    client=2;
    assert(turn(3,3)==-1 && !tests);
    packet[0].interaction=CH_OFF;
    oso_chase_apply(line,packet,1,29); assert(!displayed);
    oso_chase_apply(line,packet,1,30); assert(displayed==314);
    packet[0].interaction=CH_ON;
    oso_chase_apply(line,packet,1,30); assert(displayed==315);
    init(22,86,31); client=3;
    assert(turn(6,2)==-1 && turn(4,1)==-1 && !waiting);
    oso_chase_apply(line,packet,1,30); assert(pad.d[28] && !pad.d[6]);
    packet[0].interaction=CH_OFF;
    oso_chase_apply(line,packet,1,30); assert(!pad.d[28] && !pad.d[6]);
    for (int i=0;i<2;i++) {
        init(22,i ? 32 : 26,98+i);
        links[0]=&aux;
        client=4; aux.d[28]=1;
        assert(!turn(5,1));
        fn_p_stIntelligenceEvalTreeEngine(&pad,list[4][0].p_stNodeInterpret,&v);
        assert(changed);
        stamp=29; assert(turn(5,1)==-1); stamp=30;
        partial=1; assert(turn(5,1)==-1); partial=0;
        packet[1].flags=2; assert(turn(5,1)==-1); packet[1].flags=6;
        packet[1].interaction=CH_OFF; assert(turn(5,1)==-1);
        aux.d[28]=0; packet[0].interaction=CH_RETURN; assert(!turn(4,1));
        links[0]=h; assert(turn(4,1)==-1);
    }
    puts("Guest authority, current complete pair, wrong link, stale and dormant rows OK");
    return 0;
}
