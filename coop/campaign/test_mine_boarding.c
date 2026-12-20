/* Share the actual PC waypoint hook, Mine movie adapter and bounded DSG readers.
 * The fixture supplies actors, a 1D engine distance and the eligible body mask. */
#define main clark_tests
#include "test_clark_movie.c"
#undef main
_Static_assert(sizeof(void *)==4,"PC x86");
static AI_tdstNodeInterpret floor_nodes[39];
static Rule floor_rules[2]={{floor_nodes},{NULL}};
static uint32_t dock[]={0xc2f5c668,0x422d54cf,0x420b589e,0x41200000};
static char initial_movie[4147];

static void transition(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={"Mine_10","","",38,20,28,0,from,to,0};
    state(movie,from,to,rule);
    assert(oso_mine_movie_edge(movie,&r,9));
}

static void visit(unsigned mask)
{
    int key=1116;
    memset(a,0,sizeof a);
    memset(approach,0,sizeof approach);
    oso_mine_movie_reset();
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    g_stEngineStructure.szLevelName="Mine_10";
    g_stEngineStructure.g_hMainActor=a+1;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=100;
    starts=ends=guest=fresh=paused=lease_delta=socket_delta=missing_driver=0;
    oso_cut=published=oso_movie_actor=0;
    live=mask;
    mine_ground=mask;
    owner=50;
    actor((OsoClarkActor){1,0,0,"Rayman"},46,115,523);
    actor((OsoClarkActor){19,14,18,"MIC_NefVolee"},8,20,87);
    actor((OsoClarkActor){49,23,34,"MOM_Collision"},3,3,12);
    actor((OsoClarkActor){39,21,29,"MOM_Ray_Mines10"},2,15,57);
    actor((OsoClarkActor){44,20,33,"MOM_THX_BlaBla1"},3,15,1026);
    movie=actor((OsoClarkActor){38,20,28,"MOM_OLD_THX1"},9,120,4147);
    a[19].st.ulCustomBits=GAM_C_CustBitNoAI;
    pointer(a+49,0,0,9,movie); pointer(a+49,1,4,9,a+39); pointer(a+49,2,8,9,a+19);
    a[49].c[1]=(AI_tdstComport){floor_rules,2};
    node(floor_nodes+17,2,24); floor_nodes[17].ucDepth=5;
    node(floor_nodes+18,E_ti_PersoRef,0); floor_nodes[18].ucDepth=6;
    floor_nodes[18].uParam.p_stEngObjValue=&a[1].obj;
    node(floor_nodes+19,1,27); floor_nodes[19].ucDepth=6;
    state(a+49,1,2,1);
    pointer(a+39,1,4,9,a+19);
    pointer(movie,2,92,9,a+49); pointer(movie,3,96,9,a+1);
    pointer(movie,4,100,9,a+39); pointer(movie,5,104,9,a+44);
    pointer(movie,44,2344,9,a+19);
    movie->fields[12]=(AI_tdstDsgVarInfo){4143,0};
    movie->data.bytes[4143]=1;
    movie->fields[14]=(AI_tdstDsgVarInfo){4141,2};
    movie->data.bytes[4141]=7;
    movie->fields[49]=(AI_tdstDsgVarInfo){2384,5};
    memcpy(movie->data.bytes+2384,&key,4);
    node(approach,0,3);
    proximity(movie,approach+1,0);
    movie->c[2]=(AI_tdstComport){&nearby,1};
    memcpy(&waypoint,dock,sizeof waypoint);
    pointer(movie,1,88,8,dock);
    movie->mem.p_cDsgMemBufferInit=memcpy(initial_movie,movie->data.bytes,sizeof initial_movie);
    for (unsigned i=1;i<=4;i++) a[i].x=waypoint+50;
    transition(1,3,4);
    g_ucNRule=1;
}

static float range(void *next)
{
    float d;
    if (!oso_clark_movie_waypoint(movie,a+1,dock,next,&d))
        d=fn_xDistanceBetweenPersoAndWP(a+1,dock);
    return d;
}

/* check.py compiles the installed C27 dispatch in both comparisons. */
#ifdef OSO_MINE_DISPATCH
int oso_g20_ground(void *a,void *b,void *c,long *d) { return 0; }
#endif
static void *surface(void *p_SuperObjPerso,void *hNewSuperObjPerso,void *p_stTree,long *p_lValue)
{
#ifdef OSO_MINE_DISPATCH
#include "mine_dispatch.inc"
#else
    if (oso_mine_board_ground(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,p_lValue)) return p_stTree;
#endif
    *p_lValue=oso_g20_supported(hNewSuperObjPerso);
    return p_stTree;
}

static int enabled(int cursor)
{
    long result=-1;
    AI_tdstIntelligence *prior=g_p_stIntelligence;
    state(a+49,1,2,1);
    surface(a+49,a+1,floor_nodes+cursor,&result);
    g_p_stIntelligence=prior;
    assert(result==0 || result==1);
    return (int)result;
}

static unsigned enter_movie(void)
{
    a[1].st.ulCustomBits=0x12000;
    transition(3,4,1);
    return starts && oso_mine_movie_prompt() && oso_movie_actor==38;
}

int main(void)
{
    unsigned near=0,accepted=0,phantom=0,parked=0,unsupported=0,borrowed=0;
    for (unsigned i=2;i<=4;i++) {
        visit(1u<<(i-1));
        a[i].x=waypoint+3;
        if (range(approach+6)<15) ++near;
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        /* Also isolate the director's edge check from the native predicate. */
        accepted+=enter_movie();
        visit(1u<<(i-1));
        a[1].x=waypoint;
        phantom+=range(approach+6)<15;
        visit(1u|(1u<<(i-1)));
        a[i].x=waypoint+3;
        if (enabled(20) && range(approach+6)==3 && oso_mine_movie.seat==i && enter_movie()) ++parked;
        visit(1u|(1u<<(i-1)));
        a[i].x=waypoint+3;
        mine_ground&=~1u;
        movie->st.ulCustomBits=GAM_C_CustBitNoAI;
        if (enabled(20)) {
            movie->st.ulCustomBits=0; /* Native #49 n29. */
            if (range(approach+6)==3 && enter_movie()) ++unsupported;
        }
        visit(1u<<(i-1)); a[i].x=waypoint+2; mine_ground=1;
        borrowed+=enabled(20) && range(approach+6)<15;
    }
    printf("No live P1: guest ranges %u/3, boarding scenes %u/3, phantom contacts %u/3\n",
           near,accepted,phantom);
    printf("Distant live P1: grounded %u/3, no P1 support %u/3; airborne guest borrowed ground %u/3\n",
           parked,unsupported,borrowed);
    visit(1); a[1].x=waypoint+4;
    assert(enabled(20) && range(approach+6)==4 && !oso_mine_movie.seat && enter_movie());
    visit(3); a[1].x=a[2].x=waypoint+4;
    assert(enabled(20) && range(approach+6)==4 && !oso_mine_movie.seat && enter_movie());
    puts("P1 solo and P1 tie retained");
    if (near!=3 || accepted!=3 || phantom || parked!=3 || unsupported!=3 || borrowed) return 1;
    /* #41 initialized the visit but #49 disabled #38 before its first step. */
    visit(2);
    oso_mine_movie_reset();
    struct Actor *finish=actor((OsoClarkActor){41,20,28,"MOM_OLD_THX2"},9,120,4147);
    OsoRule init={"Mine_10","","",41,20,28,0,1,6,0};
    state(finish,1,6,4);
    assert(oso_mine_movie_edge(finish,&init,9));
    state(movie,1,1,1);
    movie->st.ulCustomBits=GAM_C_CustBitNoAI;
    a[2].x=waypoint+1;
    assert(enabled(20) && !oso_mine_movie.board && !oso_mine_movie.seat && !starts);
    movie->st.ulCustomBits=0;
    transition(1,3,4);
    g_ucNRule=1;
    assert(range(approach+6)==1 && enter_movie());
    visit(15); a[2].x=waypoint+1; a[3].x=a[4].x=waypoint+2;
    mine_ground=13;
    assert(range(approach+6)==2 && oso_mine_movie.seat==3 && enter_movie());
    visit(3); a[1].x=waypoint+15; a[2].x=waypoint+2;
    assert(range(approach+6)==2 && oso_mine_movie.seat==2 && enter_movie());
    visit(3); a[1].x=waypoint+4; a[2].x=waypoint+1;
    assert(range(approach+6)==4 && !oso_mine_movie.seat && enter_movie());
    visit(3); a[1].x=waypoint; a[2].x=waypoint+2; mine_ground=2;
    assert(enabled(20) && range(approach+6)==2 && oso_mine_movie.seat==2 && enter_movie());
    visit(3); a[2].x=waypoint+1; mine_ground=2;
    assert(!enabled(19) && enabled(20));
    mine_ground=1;
    assert(range(approach+6)>=15); /* Ground changed between controllers. */
    for (unsigned i=0;i<18;i++) {
        visit(3); a[2].x=waypoint+1; mine_ground=2;
        switch (i) {
        case 0: a[2].x=waypoint+15; break;
        case 1: fresh=2; break;
        case 2: paused=1; break;
        case 3: pointer(a+49,0,0,9,a+41); break;
        case 4: pointer(a+49,1,4,9,a+46); break;
        case 5: pointer(a+49,2,8,9,a+1); break;
        case 6: initial_movie[88]^=1; break;
        case 7: missing_driver=1; break;
        case 8: live=1; break;
        case 9: a[19].st.ulCustomBits=0; break;
        case 10: a[2].st.ulCustomBits=GAM_C_CustBitNoAI; break;
        case 11: dock[1]^=1; break;
        case 12: movie->data.bytes[4143]=0; break;
        case 13: g_stEngineStructure.g_hNextMainActor=a+19; break;
        case 14: a[49].st.ucMiscFlags=0; break;
        case 15: g_stEngineStructure.szLevelName="Ski_10"; break;
        case 16: guest=1; break;
        case 17: oso_cut=1; break;
        }
        assert(!enabled(20) && range(approach+6)>=15);
        if (i==11) dock[1]^=1;
    }
    visit(3); a[2].x=waypoint+1; mine_ground=2;
    floor_nodes[18].uParam.p_stEngObjValue=&a[2].obj;
    assert(!enabled(20));
    visit(3); a[2].x=waypoint+1; mine_ground=2;
    floor_nodes[19].uParam.lValue=28;
    assert(!enabled(20));
    for (int i=0;i<15;i++) {
        visit(i>=9 ? 3 : 2);
        a[2].x=waypoint+1;
        switch (i) {
        case 0: a[2].x=waypoint+15; break;
        case 1: fresh=2; break;
        case 2: paused=1; break;
        case 3: guest=1; break;
        case 4: approach[5].uParam.lValue=2; break;
        case 5: pointer(movie,3,96,9,a+2); break;
        case 6: movie->data.bytes[4143]=0; break;
        case 7: movie->fields[6].ulOffsetInDsgMem=109; break;
        }
        float d=range(approach+(i==8 ? 7 : 6));
        if (i<9) assert(d>=15);
        else assert(d==1 && oso_mine_movie.seat==2);
        if (i==9) ++lease_delta;
        if (i==10) ++owner;
        if (i==11) g_stEngineStructure.stEngineTimer.ulTrameNumber+=2;
        if (i==12) ++socket_delta;
        if (i==13) missing_driver=1;
        if (i==14) live=5;
        assert(!enter_movie());
    }
    puts("PASS Mine boarding selectors, guest tie, split contacts, stale owner/lease/socket/frame/live");
    return 0;
}
