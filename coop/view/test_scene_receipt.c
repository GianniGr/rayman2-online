/* Standalone viewport fixture. Optional first argument: write the synthetic
 * stream to a NEW file for an offline reader round trip. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

#define RAYMAN2_HIGH_FRAMERATE 1
enum { GAM_C_ucEnginePassHidden=4, E_EM_ModePlaying=1, GAM_C_Active=4,
       GAM_C_Always=16, GAM_C_DesactivateAtAll=1 };
typedef int ACP_tdxBool;
ACP_tdxBool bViewingInMirror;
static int GAM_g_ucEnginePass;
typedef struct Actor HIE_tdstSuperObject;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos,x,y,z; } Matrix;
typedef Matrix POS_tdstCompletePosition;
typedef struct { Matrix stMatrix; } ViewCamera;
typedef struct { ViewCamera *p_stCam; } GLI_tdstSpecificAttributesFor3D;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags;
} Standard, *MS_tdxHandleToStandardGame;
typedef struct { unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    unsigned long p_stCurrentComport;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence,*p_stReflex; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { HIE_tdstSuperObject *hSuperObjectTargeted; } Target;
typedef struct { Target *hCurrent; } Cine, *MS_tdxHandleToCineinfo;
typedef struct { int uwNumOfA3dGENERAL; } tdstAnim3d, *tdxHandleToState;
typedef struct { tdxHandleToState state; int frame; } Data, *MS_tdxHandleTo3dData;
typedef struct { Brain *h_Brain; Cine *h_Cineinfo; Data *h_3dData; } tdstEngineObject;
struct Actor {
    Standard st;
    tdstEngineObject obj;
    Matrix *hGlobalMatrix;
    struct Actor *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
};
static struct {
    const char *szLevelName;
    int eEngineMode;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    struct { void *p_vSpecificToXD; } stViewportAttr;
} g_stEngineStructure={"learn_10",E_EM_ModePlaying,{400}};
static HIE_tdstSuperObject world,*gp_stDynamicWorld=&world,rayman,clone;
static int local_seat=2;
static unsigned long wire_tick=42, token=12024;
static const char *level="Learn_10";
#define GAM_g_hMainCharacterSO (&rayman)
static int oso_seat(void) { return local_seat; }
static const char *oso_level(void) { return level; }
static unsigned long oso_snapshot_tick(void) { return wire_tick; }
static unsigned long oso_snapshot_epoch(void) { return 3; }
static unsigned long oso_scene_id(void) { return token; }
#define HIE_fn_hGetSuperObjectObject(a) (&(a)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) ((a)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(m) (&(m)->pos)
/* Fixture stores the already inverted camera pose, in GLI's (I,K,-J). */
#define POS_fn_vInvertIsoMatrix(d,s) (*(d)=*(s))
#define POS_fn_vGetRotationMatrix(m,i,j,k) (*(i)=(m)->x,*(j)=(m)->y,*(k)=(m)->z)
#define M_GetMSHandle(a,t) ((a)->obj.h_##t)
#define fn_h3dDataGetCurrentState(d) ((d)->state)
#define fn_p_stGetAnimInState(s) (s)
#define fn_uw3dDataGetCurrentFrame(d) ((d)->frame)
static void *oso_player_actor(int i) { return i==1 ? &clone : i==2 ? &rayman : NULL; }
static Standard *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static int oso_comport_id(AI_tdstScriptAI *table,unsigned long value,unsigned long *id)
{
    if (value>table->ulNbComport) return 0;
    *id=value;
    return 1;
}
#include "oso_scene_receipt.h"

int main(int argc,char **argv)
{
    AI_tdstScriptAI table={9}, *script=&table;
    AI_tdstIntelligence play={&script,6}, view={&script,1}, reflex={&script,4};
    AI_tdstMind minds[]={{&play,NULL},{&view,NULL},{NULL,&reflex}};
    Brain brains[]={{minds},{minds+1},{minds+2}};
    Target target={&rayman};
    Cine cine={&target};
    tdstAnim3d anim={114};
    Data data={&anim,7};
    Matrix m={{90,0,1},{1,0,0},{0,1,0},{0,0,1}};
    ViewCamera viewport={{{10,1,2},{1,0,0},{0,0,1},{-0.f,-1,-0.f}}};
    GLI_tdstSpecificAttributesFor3D attrs={&viewport};
    MTH3D_tdstVector pos=m.pos;
    HIE_tdstSuperObject movie={{56,20,29,78},{brains},&m,&world};
    HIE_tdstSuperObject camera={{1,1,1,6},{brains+1,&cine},&m};
    HIE_tdstSuperObject extra={{55,25,34,6},{NULL,NULL,&data},&m};
    HIE_tdstSuperObject duplicate=movie;
    char buf[1024]={0};
    FILE *log=argc==2 ? fopen(argv[1],"w+bx") : tmpfile();
    assert(log);
    oso_receipt.checked=1;
    oso_receipt.log=log;
    g_stEngineStructure.stViewportAttr.p_vSpecificToXD=&attrs;
    rayman.hGlobalMatrix=clone.hGlobalMatrix=&m;
    rayman.obj.h_Brain=brains+2;
    world.hFirstElementDyn=&movie;
    oso_scene_receipt_draw(&extra);
    local_seat=0;
    oso_scene_receipt_begin(&camera,&pos);
    local_seat=2;
    level="End_10";
    oso_scene_receipt_begin(&camera,&pos);
    level="Learn_10";
    GAM_g_ucEnginePass=GAM_C_ucEnginePassHidden;
    oso_scene_receipt_begin(&camera,&pos);
    GAM_g_ucEnginePass=0;
    oso_scene_receipt_begin(&camera,&viewport.stMatrix.pos);
    assert(!oso_receipt.frame);

    /* A real token, local gameplay camera and waiting controller. */
    oso_scene_receipt_begin(&camera,&pos);
    bViewingInMirror=1;
    oso_scene_receipt_draw(&extra);
    bViewingInMirror=0;
    oso_scene_receipt_draw(&rayman);
    oso_scene_receipt_end();
    oso_scene_receipt_draw(&extra);
    oso_scene_receipt_end();
    assert(play.p_stCurrentComport==6 && view.p_stCurrentComport==1 && target.hSuperObjectTargeted==&rayman);

    /* Native scene arrives on a later draw of the same host snapshot. */
    view.p_stCurrentComport=9;
    play.p_stCurrentComport=4;
    target.hSuperObjectTargeted=&extra;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_scene_receipt_begin(&camera,&pos);
    oso_scene_receipt_draw(&extra);
    oso_scene_receipt_draw(&clone);
    oso_scene_receipt_end();
    assert(data.frame==7 && m.pos.xX==90 && target.hSuperObjectTargeted==&extra);
    assert(play.p_stCurrentComport==4 && reflex.p_stCurrentComport==4);
    /* Host release does not prove local release. */
    token=0;
    ++wire_tick;
    oso_scene_receipt_begin(&camera,&pos);
    oso_scene_receipt_end();
    rewind(log);
    assert(fread(buf,1,sizeof buf-1,log)>0);
    assert(!strcmp(buf,
        "PLAY 1 3 42 2 Learn_10 400 12024 57 6 4 2 1 10 1 2 0 1 0 0 0 1 90 0 1 1\n"
        "CAST 1 1 0 0 2 -1 -1 90 0 1\nDONE 1 1\n"
        "PLAY 2 3 42 2 Learn_10 401 12024 57 4 4 2 0 10 1 2 0 1 0 0 0 1 90 0 1 9\n"
        "CAST 2 56 25 34 0 114 7 90 0 1\nCAST 2 1 0 0 1 -1 -1 90 0 1\nDONE 2 2\n"
        "PLAY 3 3 43 2 Learn_10 401 0 57 4 4 2 0 10 1 2 0 1 0 0 0 1 90 0 1 9\nDONE 3 0\n"));
    fclose(log);

    /* A shared script is insufficient: require the exact active controller. */
    movie.hNextBrotherDyn=&duplicate;
    assert(!oso_receipt_controller(oso_receipt_movies));
    movie.hNextBrotherDyn=NULL;
    movie.st.ucMiscFlags|=GAM_C_Always;
    assert(!oso_receipt_controller(oso_receipt_movies));
    movie.st=(Standard){66,20,29,78};
    assert(!oso_receipt_controller(oso_receipt_movies));
    movie.st=(Standard){101,35,50,78};
    assert(oso_receipt_controller(oso_receipt_movies+1)==4);
    movie.st=(Standard){11,10,11,78};
    assert(!oso_receipt_controller(oso_receipt_movies+2));
    table.ulNbComport=6;
    assert(oso_receipt_controller(oso_receipt_movies+2)==4);
    movie.st=(Standard){16,12,16,78};
    table.ulNbComport=9;
    assert(oso_receipt_controller(oso_receipt_movies+3)==4);
    movie.st=(Standard){45,27,34,46};
    assert(oso_receipt_controller(oso_receipt_movies+4)==4);
    play.p_stCurrentComport=8;
    assert(oso_receipt_controller(oso_receipt_movies+4)==8);
    movie.st.ucMiscFlags=43;
    assert(!oso_receipt_controller(oso_receipt_movies+4));
    world.hFirstElementDyn=NULL;
    assert(!oso_receipt_controller(oso_receipt_movies+3));
    return 0;
}
