/* Private working directory, test_boundary.c from the same kit. */
#define main boundary_main
#include "test_boundary.c"
#undef main
#include <stdint.h>
enum { eCond_JustPressedBut=45 };
static unsigned alternate,progress;
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==34 || index==37);
    *value=index==37 ? alternate<<3 : progress<<2; /* 1188, 1091 */
    return 1;
}
#include "shared_types.h"
static unsigned long oso_cut,oso_cut_group,GAM_g_ulAccumulatedTime;
static long oso_movie_actor;
static int oso_count,oso_guide,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static const char *oso_scene_destination;
static OsoRule oso_rules[2];
static int paused;
static AI_tdstNodeInterpret poll[266];
static Rule rules[6]={{NULL},{poll}};
#define oso_director_map_equal(a,b) (!_stricmp(a,b))
#define oso_same_edge(a,b) 0
#define oso_dispatch(r) assert(0)
#define oso_director_host() 1
#define oso_party_paused() paused
#define oso_reconnecting() 0
#define oso_life_wiped() 0
#include "oso_shared_skip.h"
static void vote(const char *text)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fputs(text,f)>=0 && !fclose(f));
}
static long button(unsigned i)
{
    return oso_shared_button(a+15,actions+20,poll+i+2,0);
}
static void begin(unsigned long token,unsigned long tick)
{
    OsoRule edge={"Sample","SCENE","",15,13,14,0,6,4,0};
    scene=oso_cut=token;
    oso_movie_actor=15;
    oso_shared_open(a+15,&edge,9);
    oso_campaign_step(tick);
    assert(oso_shared_prompt()==token);
}
int main(void)
{
    unsigned long then=700,key=1091;
    char *data=a[15].data.bytes;
    assert(sizeof(void *)==4);
    actor(15,13,14,"SUN_THX_Intro",9,120,4147);
    state(15,6,4,2);
    a[15].c[3]=(AI_tdstComport){rules,6};
    a[15].fields[11]=(AI_tdstDsgVarInfo){4144,0};
    a[15].fields[49]=(AI_tdstDsgVarInfo){2384,5};
    a[15].fields[93]=(AI_tdstDsgVarInfo){2512,5};
    a[15].fields[119]=(AI_tdstDsgVarInfo){4112,0};
    for (unsigned i=0;i<266;i++) poll[i].ucDepth=1;
    memcpy(data+2512,&then,4);
    memcpy(data+2384,&key,4);
    data[4144]=1;
    poll[8].eType=poll[106].eType=1;
    poll[8].uId.eCondId=poll[106].uId.eCondId=45;
    poll[9].eType=poll[107].eType=14;
    poll[9].uId.hInputAction=poll[107].uId.hInputAction=actions+20;
    poll[17].eType=11; poll[17].uParam.lValue=49;
    poll[18].eType=11; poll[18].uParam.lValue=11;
    poll[108].eType=1; poll[108].uParam.lValue=48;
    poll[109].eType=11; poll[109].uParam.lValue=93;
    poll[110].eType=12; poll[110].uParam.lValue=1000;
    active=3;
    alternate=1;
    begin(41,100);
    vote("100 41 Sample 3 100 101 0 0\n");
    for (unsigned i=0;i<60;i++) {
        oso_campaign_step(100+i);
        GAM_g_ulAccumulatedTime=then+i*1000/60;
        assert(!button(106) && !oso_skip_pressed);
    }
    GAM_g_ulAccumulatedTime=then+1000;
    paused=1; assert(!button(106)); paused=0;
    assert(!button(8) && !button(105));
    assert(!oso_shared_button(a+16,actions+20,poll+108,0));
    assert(!oso_shared_button(a+15,actions+21,poll+108,0));
    state(15,5,4,2); assert(!button(106)); state(15,6,4,2);
    g_ucIsInMacro=1; assert(!button(106)); g_ucIsInMacro=0;
    a[15].fields[93].ulOffsetInDsgMem++; assert(!button(106)); a[15].fields[93].ulOffsetInDsgMem--;
    data[4112]=1; assert(!button(106)); data[4112]=0;
    inactive.hFirstElementDyn=a+15; assert(!button(106)); inactive.hFirstElementDyn=NULL;
    poll[110].uParam.lValue=1; assert(!button(106)); poll[110].uParam.lValue=1000;
    assert(!oso_skip_pressed && button(106) && oso_skip_pressed==159 && !button(106));
    oso_campaign_step(171);
    assert(!button(106));
    active=1;
    assert(!button(106));
    oso_campaign_step(172);
    assert(!button(106));
    vote("172 41 Sample 1 101 0 0 0\n");
    assert(!button(106));
    vote("172 41 Sample 1 100 101 0 0\n");
    assert(button(106) && !button(106));
    scene=oso_cut=0;
    assert(!oso_shared_prompt() && !button(106));
    begin(42,180);
    assert(!button(106));
    alternate=0;
    vote("180 42 Sample 1 100 101 0 0\n");
    assert(button(8) && !button(8));
    oso_campaign_step(210);
    assert(!button(8));
    progress=1;
    data[4144]=0; assert(!button(8)); data[4144]=1;
    vote("180 41 Sample 1 100 101 0 0\n");
    assert(!button(8));
    vote("180 42 Sample 1 100 101 0 0\n");
    assert(button(8) && !button(8));
    scene=oso_cut=43; /* in-frame replacement, before world publication */
    assert(!button(8) && !oso_shared_prompt());
    begin(43,211);
    assert(!button(8));
    vote("211 43 Sample 1 100 0 0 0\n");
    page=movie=43;
    assert(!button(8) && !oso_skip_pressed);
    assert(oso_campaign_page_vote(43));
    oso_campaign_step(230);
    assert(oso_campaign_page_vote(43));
    page=movie=0;
    active=3;
    progress=0;
    begin(44,231);
    vote("231 44 Sample 3 100 101 0 0\n");
    assert(button(8) && !button(8));
    active=1;
    oso_campaign_step(240);
    vote("231 44 Sample 1 100 101 0 0\n");
    assert(!button(8)); /* pre-disconnect decision with a changed mask */
    vote("240 44 Sample 1 100 101 0 0\n");
    assert(button(8) && !button(8));
    oso_campaign_step(300);
    progress=1;
    remove("skip.txt");
    assert(!button(8));
    vote("240 44 Sample 1 100 101 0 0\n");
    assert(button(8) && !button(8));
    FILE *f=fopen("skip-applied.txt","rt");
    char row[100];
    int rows=0;
    assert(f);
    while (fgets(row,sizeof row,f)) ++rows;
    assert(rows==6 && !fclose(f)); /* one delivery receipt per decision */
    remove("skip.txt");
    remove("skip-applied.txt");
    puts("PASS x86 shared polling: early timer, later progress, scope, revocation, 1/1, new scene and held pages");
    return 0;
}
