/* Exercise both previous-level branches using the same native interpreter fixture. */
#define main original_direct_tests
#include "test_direct_teleport.c"
#undef main

static AI_tdstDsgVarInfo global_fields[68];
static AI_tdstDsgVar global_model={global_fields,770,68},*global_schema=&global_model;
static char world_vars[770];
static AI_tdstDsgMem global_mem={&global_schema,NULL,world_vars};

static void forest_setup(int returning)
{
    float radius;
    setup(0);
    oso_direct_reset();
    p=oso_forest_profiles+returning;
    personal=p->name;
    expected_map=g_stEngineStructure.szLevelName=p->level;
    gate.st.otObjectPersonalType=p->uid-1;
    gate.st.otObjectFamilyType=p->family;
    gate.st.otObjectModelType=p->model;
    radius=(float)p->radius;
    memcpy(initial+4,&radius,4);
    initial[164]=(char)p->previous;
    initial[162]=(char)p->selector;
    memcpy(live,initial,sizeof live);
    TREE(choice,oso_direct_select);
    if (returning) TREE(choice+5,oso_forest_return);
    else TREE(choice+5,oso_direct_bast);
    request=choice+(returning ? 31 : 37);
    TREE(request,oso_direct_exit);
    two[p->rule-1].p_stNodeInterpret=choice;
    global_fields[4]=(AI_tdstDsgVarInfo){24,5,0};
    global_fields[5]=(AI_tdstDsgVarInfo){28,5,0};
    global_fields[42]=(AI_tdstDsgVarInfo){144,21,128};
    world_mind.p_stDsgMem=&global_mem;
    memset(world_vars,0,sizeof world_vars);
    /* Each interval includes both endpoints and excludes two adjacent bits. */
    forest_cells[27]=(1u<<21)|(1u<<22)|(1u<<26)|(1u<<27);
    forest_cells[26]=(1u<<8)|(1u<<9)|(1u<<11)|(1u<<15)|(1u<<16);
    forest_cells[31]=returning ? 0x80000001u : 0xc0000001u;
    edge(1,3);
    assert(oso_direct_controller==&gate && oso_direct.request==request);
}

static void counters(int returning)
{
    unsigned total=returning ? 7 : 5, count=returning ? 3 : 2;
    memcpy(world_vars+24,&total,4);
    memcpy(world_vars+28,&count,4);
}

static void selected(int returning)
{
    forest_setup(returning);
    active=10;
    positions[0].x=positions[1].x=positions[3].x=0;
    enter(2);
    dispatch(2);
    assert(heroes[0].st.ucSaveHitPoints==1 && heroes[1].st.ucSaveHitPoints==10);
    assert(oso_direct_step(&gate,choice));
    counters(returning);
}

static int key1023(int returning)
{
    return oso_direct_unlock(&gate,returning ? request : request-6,
                             &world_mind,42,1022,returning);
}

static int key983(void)
{
    return oso_direct_unlock(&gate,request,&world_mind,42,982,1);
}

static void first_write(int returning)
{
    assert(key1023(returning)==1);
    if (returning) forest_cells[31]|=0x40000000u;
    else forest_cells[31]&=~0x40000000u;
    oso_direct_written(1);
    assert(oso_direct.stage==2);
}

static void finish(int returning)
{
    first_write(returning);
    if (!returning) {
        assert(key983()==1);
        world_word|=0x00400000u;
        oso_direct_written(1);
    }
}

static void exercise(int returning)
{
    selected(returning);
    finish(returning);
    assert(forest_cells[31]==(returning ? 0xc0000001u : 0x80000001u));
    assert(world_word==(returning ? 0x80000001u : 0x80400001u));
    assert(ask() && !ask());

    forest_setup(returning);
    positions[0].z=(float)p->radius;
    positions[0].x=0;
    assert(distance()==MTH_C_InfinitPlus);
    positions[0].z-=0.01f;
    enter(1);
    dispatch(1);
    /* Re-entry: requested keys already have the desired values. */
    forest_cells[31]=returning ? 0xc0000001u : 0x80000001u;
    world_word|=0x00400000u;
    assert(oso_direct_step(&gate,choice));
    counters(returning);
    finish(returning);
    assert(ask());

    forest_setup(returning);
    positions[1].x=0;
    choice[8].uParam.lValue=returning ? 10 : 130; /* staged or Bast predecessor */
    assert(distance()==MTH_C_InfinitPlus);
    forest_setup(returning);
    positions[1].x=0;
    choice[21].uParam.p_stEngObjValue=&camera.obj;
    assert(distance()==MTH_C_InfinitPlus);
    forest_setup(returning);
    positions[1].x=0;
    enter(2);
    dispatch(2);
    assert(!oso_direct_step(&gate,choice+10)); /* skipped selector */
    selected(returning);
    assert(!ask()); /* missing writes */
    selected(returning);
    assert(key983()<0 && !ask()); /* out of order or extraneous */
    selected(returning);
    assert(key1023(returning)==1);
    oso_direct_written(1); /* success report without bit update */
    assert(!ask() && !oso_direct.stage);
    selected(returning);
    assert(key1023(returning)==1);
    oso_direct_written(0);
    assert(!ask() && !oso_direct.stage);
    selected(returning);
    first_write(returning);
    assert(key1023(returning)<0 && !ask());
    selected(returning);
    assert(oso_direct_unlock(&gate,request,&world_mind,42,1022,!returning)<0);
    selected(returning);
    assert(oso_direct_unlock(&gate,returning ? request : request-6,&mind,42,1022,returning)<0);
    selected(returning);
    world_vars[24]++;
    assert(key1023(returning)<0);
    selected(returning);
    world_vars[28]++;
    assert(key1023(returning)<0);
    selected(returning);
    global_fields[5].ulOffsetInDsgMem++;
    assert(key1023(returning)<0);
    selected(returning);
    first_write(returning);
    connections[1]++;
    if (!returning) assert(key983()<0);
    assert(!ask());
    selected(returning);
    finish(returning);
    forest_cells[31]^=1;
    assert(!ask());
    selected(returning);
    finish(returning);
    forest_cells[returning ? 26 : 27]^=2;
    assert(!ask());
    selected(returning);
    finish(returning);
    world_word^=1;
    assert(!ask());
    selected(returning);
    finish(returning);
    g_stEngineStructure.ucPreviousLevel=returning ? 10 : 130;
    assert(!ask());
}

int main(void)
{
    assert(!original_direct_tests());
    exercise(0);
    exercise(1);
    selected(0);
    first_write(0);
    assert(!ask()); /* first setter alone cannot authorize Cask */
    selected(0);
    assert(oso_direct_unlock(&gate,request,&world_mind,42,1022,0)<0);
    puts("PASS forest direct selectors and World guards");
    return 0;
}
