/* Share the actual PC waypoint hook, Mine movie adapter and bounded DSG readers.
 * The fixture supplies actors, a 1D engine distance and the eligible body mask. */
#define main clark_tests
#include "test_clark_movie.c"
#undef main
_Static_assert(sizeof(void *)==4,"PC x86");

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
    owner=50;
    actor((OsoClarkActor){1,0,0,"Rayman"},46,115,523);
    actor((OsoClarkActor){19,14,18,"MIC_NefVolee"},8,20,87);
    actor((OsoClarkActor){49,23,34,"MOM_Collision"},3,3,12);
    actor((OsoClarkActor){39,21,29,"MOM_Ray_Mines10"},2,15,57);
    actor((OsoClarkActor){44,20,33,"MOM_THX_BlaBla1"},3,15,1026);
    movie=actor((OsoClarkActor){38,20,28,"MOM_OLD_THX1"},9,120,4147);
    a[19].st.ulCustomBits=GAM_C_CustBitNoAI;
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
    waypoint=-122.89f;
    for (unsigned i=1;i<=4;i++) a[i].x=waypoint+50;
    transition(1,3,4);
    g_ucNRule=1;
}

static float range(void *next)
{
    float d;
    if (!oso_clark_movie_waypoint(movie,a+1,&waypoint,next,&d))
        d=fn_xDistanceBetweenPersoAndWP(a+1,&waypoint);
    return d;
}

static unsigned enter_movie(void)
{
    a[1].st.ulCustomBits=0x12000;
    transition(3,4,1);
    return starts && oso_mine_movie_prompt() && oso_movie_actor==38;
}

int main(void)
{
    unsigned near=0,accepted=0,phantom=0;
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
    }
    printf("No live P1: guest ranges %u/3, boarding scenes %u/3, phantom contacts %u/3\n",
           near,accepted,phantom);
    visit(3); a[1].x=waypoint+4;
    assert(range(approach+6)<15 && enter_movie());
    visit(3); a[2].x=waypoint;
    assert(range(approach+6)>=15); /* P1 still owns normal boarding. */
    for (int i=0;i<15;i++) {
        visit(2);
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
        if (i==9) ++lease_delta;
        if (i==10) ++owner;
        if (i==11) g_stEngineStructure.stEngineTimer.ulTrameNumber+=2;
        if (i==12) ++socket_delta;
        if (i==13) missing_driver=1;
        if (i==14) live=4;
        assert(!enter_movie());
    }
    return near!=3 || accepted!=3 || phantom;
}
