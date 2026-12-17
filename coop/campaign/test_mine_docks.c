/* Isolated C11 fixture. Reuse the Mine host, real visit/actor checks and
 * bounded DSG reader. Run in an empty scratch directory. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#define main movie_fixture_main
#include "test_mine_movie.c"
#undef main

/* The movie fixture's node only names condition/procedure union members. */
enum { E_ti_Operator=2, E_ti_DsgVarRef=11, eOperator_PlusPlusAffect=9 };
static unsigned long tick;
#define OSO_MINE_DOCK_TICK tick
#define eOperatorId eCondId
#define uParam uId
#define lValue eProcedureId
#define OSO_MINE_DOCKS_IMPLEMENTATION
#include "oso_mine_docks.h"
#undef OSO_MINE_DOCKS_IMPLEMENTATION
#undef lValue
#undef uParam
#undef eOperatorId

static AI_tdstNodeInterpret release[26];
static Rule rules[2]={{release},{NULL}};
static const char file[]="mine.log";

static void enable(const char *path)
{
#ifdef _WIN32
    assert(!_putenv_s("OSO_MINE_LOG",path));
#else
    assert(!setenv("OSO_MINE_LOG",path,1));
#endif
}

static void prepare(int uid)
{
    setup();
    install_ship();
    actor(uid,16,22,7,17,70);
    link(19,3,uid);
    link(uid,0,19);
    state(uid,4,7,2);
    state(19,3,4,1);
    a[19].c[3]=(AI_tdstComport){rules,2};
    release[17].eType=E_ti_Operator;
    release[17].uId.eCondId=eOperator_PlusPlusAffect;
    release[18].eType=E_ti_DsgVarRef;
    release[18].uId.eProcedureId=11;
    release[19].eType=E_ti_Procedure;
    release[19].uId.eProcedureId=117;
}

static void reject(void)
{
    OsoMineDockSample s;
    assert(!oso_mine_dock_begin(&s,&a[19],release+19));
}

static void store(unsigned before,unsigned after)
{
    static struct Actor copy[50];
    OsoMineDockSample s;
    a[19].data.bytes[85]=(char)before;
    memcpy(copy,a,sizeof a);
    assert(oso_mine_dock_begin(&s,&a[19],release+19));
    assert(!memcmp(copy,a,sizeof a));
    /* Only the stand-in for the original native setter changes the byte. */
    a[19].data.bytes[85]=(char)after;
    copy[19].data.bytes[85]=(char)after;
    oso_mine_dock_end(&s);
    assert(!memcmp(copy,a,sizeof a));
    assert(g_p_stIntelligence==&a[19].ai && g_ucNRule==1 && !starts && !ends);
}

static void expect(const char *text)
{
    char buf[256];
    FILE *f=fopen(file,"rb");
    assert(f && fread(buf,1,sizeof buf,f)==strlen(text) && !memcmp(buf,text,strlen(text)));
    assert(feof(f) && !fclose(f));
}

int main(int argc,char **argv)
{
    static const int route[]={23,27,26,25};
    OsoMineDockSample s;
    struct Actor *ship=&a[19],*dock=&a[23],*stale=(struct Actor *)(size_t)1;
    unsigned i;
    assert(argc==1 || (argc==2 && !strcmp(argv[1],"--keep")));
    /* Refuse to append to, or remove, an existing capture. */
    assert(!fopen(file,"rb"));
    prepare(23);
    enable(""); reject();
    enable(file);
    host=0; reject(); host=1;
    oso_visit_started=0; reject(); oso_visit_started=1;
    g_stEngineStructure.szLevelName="Poloc_40"; reject();
    g_stEngineStructure.szLevelName="Mine_10";
    gp_stDynamicWorld=&inactive; reject(); gp_stDynamicWorld=&world;
    gp_stInactiveDynamicWorld=NULL; reject(); gp_stInactiveDynamicWorld=&inactive;
    ride=0; reject(); ride=1;
    installed=0; reject(); installed=1;
    g_stEngineStructure.g_hMainActor=&a[1]; reject();
    g_stEngineStructure.g_hMainActor=ship;
    g_stEngineStructure.g_hNextMainActor=&a[1]; reject();
    g_stEngineStructure.g_hNextMainActor=NULL;
    assert(!oso_mine_dock_begin(&s,dock,release+19));
    assert(!oso_mine_dock_begin(&s,ship,release+18));
    assert(!oso_mine_dock_begin(&s,ship,goal+19));
    g_ucNRule=2; reject(); g_ucNRule=1;
    ucIsInSchedule=1; reject(); ucIsInSchedule=0;
    g_ucIsInMacro=1; reject(); g_ucIsInMacro=0;
    g_p_stIntelligence=&dock->ai; reject();
    state(19,2,7,1); reject();
    state(19,4,2,1); reject();
    state(19,3,4,1);
    release[17].uId.eCondId=10; reject();
    prepare(23); release[18].uId.eProcedureId=10; reject();
    prepare(23); release[19].uId.eProcedureId=69; reject();
    prepare(23); ship->c[3].ucNbRules=1; reject();
    prepare(23); ship->brain.p_stMind=&dock->mind; reject();
    prepare(23); ship->st.otObjectFamilyType=13; reject();
    prepare(23); ship->st.ucHitPoints=0; reject();
    prepare(23); ship->vars.ucNbDsgVar=19; reject();
    prepare(23); ship->vars.ulSize=86; reject();
    prepare(23); ship->mem.p_cDsgMemBuffer=NULL; reject();
    prepare(23); ship->fields[11].ulOffsetInDsgMem=86; reject();
    prepare(23); ship->fields[11].eDsgVarTypeId=eDsgVarType_Boolean; reject();
    prepare(23); ship->fields[3].ulOffsetInDsgMem=85; reject();
    prepare(23); ship->fields[3].eDsgVarTypeId=eDsgVarType_Integer; reject();
    prepare(23); memcpy(ship->data.bytes+12,&stale,sizeof stale); reject();
    prepare(33); reject(); /* Even a turnaround with forged dock layout. */
    prepare(24); reject();
    prepare(23); dock->st.otObjectModelType=25; reject();
    prepare(23); dock->st.ucMiscFlags|=GAM_C_Always; reject();
    prepare(23); dock->hFatherDyn=&inactive; reject();
    prepare(23); dock->ai.p_stCurrentComport=dock->c+3; reject();
    prepare(23); dock->vars.ulSize=69; reject();
    prepare(23); dock->fields[0].ulOffsetInDsgMem=4; reject();
    prepare(23); link(23,0,1); reject();
    prepare(23); actor(25,16,22,7,17,70); a[25].st.otObjectPersonalType=22; reject();
    assert(!fopen(file,"rb"));

    /* No predicted increments, deduplication or suppression of anomalies. */
    prepare(23);
    tick=99;
    store(2,2);
    store(2,200);
    expect("DOCK1 Mine_10 99 19 23 2 2\nDOCK1 Mine_10 99 19 23 2 200\n");
    assert(!remove(file));
    for (i=0;i<4;++i) {
        prepare(route[i]);
        tick=1251+300*i;
        store(i,i+1);
    }
    expect("DOCK1 Mine_10 1251 19 23 0 1\nDOCK1 Mine_10 1551 19 27 1 2\n"
           "DOCK1 Mine_10 1851 19 26 2 3\nDOCK1 Mine_10 2151 19 25 3 4\n");
    if (argc==1) assert(!remove(file));
    return 0;
}
