/* GameEng.c, after oso_director.h. Read-only observations at the native
 * main viewport, independent of oso_view_slot (zero during a shared lock).
 * No actor pointers survive a traversal, even on a same-map reload. */
#ifndef OSO_SCENE_RECEIPT_H
#define OSO_SCENE_RECEIPT_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *level;
    long actor, family, model;
    unsigned long behaviors;
} OsoReceiptMovie;

static const OsoReceiptMovie oso_receipt_movies[] = {
    {"Learn_10",  57,20,29,9},
    {"Bast_20",  102,35,50,9},
    {"End_10",    12,10,11,6},
    {"Staff_10",  17,12,16,9},
    {"Ski_60",    46,27,34,9}
};

static struct {
    FILE *log;
    int checked, open;
    unsigned long frame, count;
} oso_receipt;

/* Use the native behavior table, never an address, pose or network tag.
 * The caller has already checked StandardGame and the actor's identity. */
static unsigned long oso_receipt_rule(HIE_tdstSuperObject *so, int reflex, unsigned long count)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    unsigned long rule=0;
    if (!obj->h_Brain || !(mind=obj->h_Brain->p_stMind)) return 0;
    ai=reflex ? mind->p_stReflex : mind->p_stIntelligence;
    if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        (count && table->ulNbComport!=count) ||
        !oso_comport_id(table,ai->p_stCurrentComport,&rule)) return 0;
    return rule;
}

static unsigned long oso_receipt_controller(const OsoReceiptMovie *movie)
{
    HIE_tdstSuperObject *so, *found=NULL;
    if (!gp_stDynamicWorld) return 0;
    for (so=gp_stDynamicWorld->hFirstElementDyn; so; so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (!st || st->otObjectPersonalType!=movie->actor-1) continue;
        if (found || so->hFatherDyn!=gp_stDynamicWorld ||
            st->otObjectFamilyType!=movie->family || st->otObjectModelType!=movie->model ||
            (st->ucMiscFlags & (GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active)
            return 0;
        found=so;
    }
    return found ? oso_receipt_rule(found,0,movie->behaviors) : 0;
}

#ifdef RAYMAN2_ADVANCED_SETTINGS
/* A brief guest reservation can preserve an already running shot. Query
 * the live viewport and both controllers at loss and again at the menu
 * decision. The old numeric identities are compared, never dereferenced.
 * The receipt log is optional and is neither read nor written here. */
int oso_ending_playback(int remember)
{
    static uintptr_t root,main,cam;
    static unsigned long frame;
    static OsoEntity rows[OSO_ENTITY_CAP];
    unsigned long stamp,now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    long hp[2],count,partial;
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO,*camera;
    MS_tdxHandleToStandardGame ray,st;
    tdxHandleToViewportManagement viewport=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    int staff=!_stricmp(oso_level(),"Staff_10");
    const OsoReceiptMovie *movie=oso_receipt_movies+(staff ? 3 : 2);
    if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_new_camera_visit || now<3 ||
        (remember && oso_watch.mode!=OSO_CAM_SCENE) || g_stEngineStructure.g_hNextMainActor ||
        _stricmp(movie->level,g_stEngineStructure.szLevelName) || !gp_stDynamicWorld ||
        !hero || hero!=g_stEngineStructure.g_hMainActor || hero!=oso_player_actor(oso_seat()) ||
        !oso_actor_generation(oso_seat()) || !hero->hGlobalMatrix || !(ray=oso_std(hero)) ||
        ray->otObjectPersonalType || ray->otObjectFamilyType || ray->otObjectModelType ||
        (ray->ucMiscFlags&GAM_C_Always) || oso_receipt_rule(hero,1,0)!=14 ||
        !viewport || !viewport->bValid || !(camera=viewport->hCamera) ||
        !camera->hGlobalMatrix || !(st=oso_std(camera)) || st->otObjectPersonalType!=1 ||
        st->otObjectFamilyType!=1 || st->otObjectModelType!=1 ||
        (st->ucMiscFlags&GAM_C_Always) || oso_receipt_rule(camera,0,0)!=9 ||
        oso_receipt_controller(movie)!=4 ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&count,&partial) ||
        partial || stamp!=oso_snapshot_tick()) return 0;
    for (long i=0;i<count;++i) if (rows[i].id==movie->actor) {
        if (strcmp(rows[i].family,"Gen_Cinematique") ||
            strcmp(rows[i].model,staff ? "OLD_THX" : "THX_Spielberg") ||
            (rows[i].flags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active)
            return 0;
        if (remember) {
            root=(uintptr_t)gp_stDynamicWorld;
            main=(uintptr_t)hero;
            cam=(uintptr_t)camera;
            frame=now;
            return 1;
        }
        return root==(uintptr_t)gp_stDynamicWorld && main==(uintptr_t)hero &&
               cam==(uintptr_t)camera && now>=frame && now-frame<=30;
    }
    return 0;
}
#endif

static void oso_scene_receipt_begin(HIE_tdstSuperObject *camera, const MTH3D_tdstVector *sector_pos)
{
    const OsoReceiptMovie *movie=NULL;
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO;
    MS_tdxHandleToStandardGame cam, ray;
    MS_tdxHandleToCineinfo binding;
    GLI_tdstSpecificAttributesFor3D *viewport;
    POS_tdstCompletePosition pose;
    const MTH3D_tdstVector *p,*pos;
    MTH3D_tdstVector x,y,z;
    unsigned long epoch,tick,camera_i=0;
    int seat, target=-1;
    oso_receipt.open=0;
    seat=oso_seat();
    if (seat<1 || seat>4) return;
    if (!oso_receipt.checked) {
        const char *path=getenv("OSO_SCENE_RECEIPT");
        oso_receipt.checked=1;
        if (path && *path) oso_receipt.log=fopen(path,"ab");
    }
    if (!oso_receipt.log) return;
#ifdef RAYMAN2_HIGH_FRAMERATE
    if (GAM_g_ucEnginePass & GAM_C_ucEnginePassHidden) return;
#endif
    if (!(tick=oso_snapshot_tick()) || !(epoch=oso_snapshot_epoch()) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName)) return;
    for (unsigned i=0;i<sizeof oso_receipt_movies/sizeof oso_receipt_movies[0];++i)
        if (!_stricmp(oso_level(),oso_receipt_movies[i].level)) movie=oso_receipt_movies+i;
    if (!movie || !sector_pos || !(cam=oso_std(camera)) || !camera->hGlobalMatrix ||
        !(ray=oso_std(hero)) || !hero->hGlobalMatrix || ray->otObjectPersonalType ||
        ray->otObjectFamilyType || ray->otObjectModelType) return;
    /* Confirm which camera selected the sector. The actual GLI view may
     * already be interpolated by HieBlend; do not report the step pose. */
    p=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(camera));
    if (p->xX!=sector_pos->xX || p->xY!=sector_pos->xY || p->xZ!=sector_pos->xZ) return;
    viewport=(GLI_tdstSpecificAttributesFor3D *)g_stEngineStructure.stViewportAttr.p_vSpecificToXD;
    if (!viewport || !viewport->p_stCam) return;
    POS_fn_vInvertIsoMatrix(&pose,&viewport->p_stCam->stMatrix);
    pos=POS_fn_p_stGetTranslationVector(&pose);
    /* Reverse CAM_fn_vActualizeAViewport's (I,K,-J) basis conversion. */
    POS_fn_vGetRotationMatrix(&pose,&x,&z,&y);
    binding=M_GetMSHandle(camera,Cineinfo);
    if (binding && binding->hCurrent && binding->hCurrent->hSuperObjectTargeted)
        target=binding->hCurrent->hSuperObjectTargeted==hero;
    if (cam->otObjectPersonalType==1 && cam->otObjectFamilyType==1 && cam->otObjectModelType==1)
        camera_i=oso_receipt_rule(camera,0,0);
    p=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero));
    oso_receipt.count=0;
    oso_receipt.open=fprintf(oso_receipt.log,
        "PLAY %lu %lu %lu %d %s %lu %lu %ld %lu %lu %ld %d"
        " %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %lu\n",
        ++oso_receipt.frame,epoch,tick,seat,movie->level,
        (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,oso_scene_id(),
        movie->actor,oso_receipt_controller(movie),oso_receipt_rule(hero,1,0),
        (long)cam->otObjectPersonalType+1,target,pos->xX,pos->xY,pos->xZ,
        -y.xX,-y.xY,-y.xZ,z.xX,z.xY,z.xZ,p->xX,p->xY,p->xZ,camera_i)>0;
}

/* HieDraw.c at the existing oso_view_drawn hook. Ignore mirror-only
 * submissions and retain the whole draw list, including unexpected clones. */
void oso_scene_receipt_draw(void *actor)
{
    extern ACP_tdxBool bViewingInMirror;
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    tdstAnim3d *anim;
    const MTH3D_tdstVector *p;
    int slot=0, clip=-1, frame=-1;
    if (!oso_receipt.open || bViewingInMirror || !(st=oso_std(so)) || !so->hGlobalMatrix) return;
    for (int i=1;i<=4;++i)
        if (actor==oso_player_actor(i)) slot=i;
    data=M_GetMSHandle(so,3dData);
    if (data && (state=fn_h3dDataGetCurrentState(data)) && (anim=fn_p_stGetAnimInState(state))) {
        clip=anim->uwNumOfA3dGENERAL;
        frame=fn_uw3dDataGetCurrentFrame(data);
    }
#ifdef OSO_TEENSIE_ANIMATION_H
    /* A mirrored pose updates the rendered hierarchy only. The guest's
     * local state and next-frame cursor can still point at the cage idle. */
    if (data && (oso_teensie_cast_site(so) ||
        (st->otObjectPersonalType==49 && st->otObjectFamilyType==21 && st->otObjectModelType==30 &&
         !_stricmp(g_stEngineStructure.szLevelName,"Learn_10"))) && (anim=data->stFrame3d.p_stAnim)) {
        clip=anim->uwNumOfA3dGENERAL;
        frame=data->stFrame3d.uwFrameNumber;
    }
#endif
    p=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    if (oso_guide_drawing==2 && so==&oso_guide_draw.root && data && (anim=data->stFrame3d.p_stAnim)) {
        clip=anim->uwNumOfA3dGENERAL;
        frame=data->stFrame3d.uwFrameNumber;
    }
#endif
    fprintf(oso_receipt.log,"CAST %lu %ld %ld %ld %d %d %d %.9g %.9g %.9g\n",
            oso_receipt.frame,(long)st->otObjectPersonalType+1,(long)st->otObjectFamilyType,
            (long)st->otObjectModelType,slot,clip,frame,p->xX,p->xY,p->xZ);
    ++oso_receipt.count;
}

static void oso_scene_receipt_end(void)
{
    if (!oso_receipt.open) return;
    oso_receipt.open=0;
    fprintf(oso_receipt.log,"DONE %lu %lu\n",oso_receipt.frame,oso_receipt.count);
    fflush(oso_receipt.log);
}
#endif
