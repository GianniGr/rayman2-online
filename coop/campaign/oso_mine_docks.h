/* Mine_10 PC. One stack sample around the native scalar setter in
 * fn_p_stAffectOperator. Never retain a DSG address across interpreter calls. */
#ifndef OSO_MINE_DOCKS_H
#define OSO_MINE_DOCKS_H
typedef struct {
    const unsigned char *field;
    unsigned before,uid;
} OsoMineDockSample;

int oso_mine_dock_begin(OsoMineDockSample *sample,void *actor,void *next);
void oso_mine_dock_end(const OsoMineDockSample *sample);
#endif

#if defined(OSO_MINE_DOCKS_IMPLEMENTATION) && !defined(OSO_MINE_DOCKS_DEFINED)
#define OSO_MINE_DOCKS_DEFINED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef OSO_MINE_DOCK_TICK
#define OSO_MINE_DOCK_TICK (g_stEngineStructure.stEngineTimer.ulTrameNumber)
#endif

/* Include after oso_mine_movie.h. Its visit, installed-ride and mind checks
 * only read the host. next is the already consumed operand's successor. */
int oso_mine_dock_begin(OsoMineDockSample *sample,void *actor,void *next)
{
    static const unsigned docks[]={23,25,26,27};
    const char *path=getenv("OSO_MINE_LOG"),*counter,*link;
    HIE_tdstSuperObject *dock;
    AI_tdstMind *ship,*quay;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (!path || !*path || !actor || actor!=oso_mine_movie.ship ||
        !oso_mine_movie_visit() || g_stEngineStructure.g_hNextMainActor ||
        !oso_mine_movie_installed() || !oso_std(oso_mine_movie.ship)->ucHitPoints) return 0;
    ship=oso_mine_movie_mind(actor,8,3,4,20,87);
    if (!oso_mine_movie_rule(ship,1)) return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+19 || n[17].eType!=E_ti_Operator || n[17].uId.eOperatorId!=eOperator_PlusPlusAffect ||
        n[18].eType!=E_ti_DsgVarRef || n[18].uParam.lValue!=11 ||
        n[19].eType!=E_ti_Procedure || n[19].uId.eProcedureId!=117) return 0;
    counter=oso_poloc_field(ship,11,eDsgVarType_0To255,1);
    link=oso_poloc_field(ship,3,eDsgVarType_Perso,sizeof dock);
    if (counter!=ship->p_stDsgMem->p_cDsgMemBuffer+85 ||
        link!=ship->p_stDsgMem->p_cDsgMemBuffer+12) return 0;

    /* Resolve the fixed wrapper before following d3. Dock I4r2 signals
     * the ship then enters I7; #33's turnaround also uses ship.d3. */
    memcpy(&dock,link,sizeof dock);
    if (!dock) return 0;
    for (i=0;i<sizeof docks/sizeof docks[0];++i) {
        if (dock!=oso_mine_movie_find(docks[i],16,22,1)) continue;
        quay=oso_mine_movie_mind(dock,7,4,7,17,70);
        if (!quay || oso_poloc_field(quay,0,eDsgVarType_Perso,sizeof actor)!=
                     quay->p_stDsgMem->p_cDsgMemBuffer || !oso_mine_movie_link(quay,0,actor)) return 0;
        sample->uid=docks[i];
        sample->field=(const unsigned char *)counter;
        sample->before=*sample->field;
        return 1;
    }
    return 0;
}

/* Called immediately after the non-yielding byte store. Record even a
 * surprising result: progression, uniqueness and release matching are QA's. */
void oso_mine_dock_end(const OsoMineDockSample *sample)
{
    unsigned after=*sample->field;
    const char *path=getenv("OSO_MINE_LOG");
    FILE *log;
    if (!path || !*path || !(log=fopen(path,"ab"))) return;
    fprintf(log,"DOCK1 Mine_10 %lu 19 %u %u %u\n",
            (unsigned long)OSO_MINE_DOCK_TICK,
            sample->uid,sample->before,after);
    fclose(log);
}
#endif
