/* GameEng.c. Borrow only local visual data for one SCT dynamic pass.
 * The transport owns freshness, visit and serial validity. No simulation
 * object, animation channel, effect queue or launch history is created. */
#ifndef OSO_FIRE_VIEW_H
#define OSO_FIRE_VIEW_H
#ifndef OSO_FIRE_VIEW_TEST
#include "GEO/GEO_globals.h"
#include "GLI/GLI_types.h"
#endif

typedef struct {
    HIE_tdstSuperObject module, *sector;
    PO_tdstPhysicalObject visual;
    POS_tdstCompletePosition pose;
} OsoFireModule;

/* GLI can remember a module address as a lens flare reference. Never use
 * a stack object for that address. Clear all borrowed pointers at pass end. */
static OsoFireModule oso_fire_modules[16];
static unsigned oso_fire_module_count;

#if defined(OSO_CONTACT_GUEST) && defined(_DLL_COMPILATION_MODE) && defined(RAYMAN2_REGRESS)
/* P573. One camera pass only. The snapshot is non-consuming; the next
 * camera or redraw must qualify again, even if the host tick is unchanged. */
#include "GAM/Family.h"
#include "GEO/GeoSprit.h"
#include "GLI/mater_st.h"
#include "AI/AI_Struc.h"
#include "AI/EnumType.h"
#include <math.h>

typedef struct {
    OsoFireModule parts[2]; /* unlinked visual POs, no actors or collision sets */
    unsigned count;
} OsoPendingVisual;

/* Stable addresses for GLI's module references. No references into the
 * level, the packet or the pool survive the camera pass. */
static OsoPendingVisual oso_pending_visuals[10];
static unsigned oso_pending_visible;

static void oso_pending_view_end(void)
{
    memset(oso_pending_visuals,0,oso_pending_visible*sizeof *oso_pending_visuals);
    oso_pending_visible=0;
}

/* P557 registry walk. Use the template's initial table, independent of
 * child allocation, cage retirement and the I2 pickup effect. */
static tdstEngineObject *oso_pending_template(unsigned model)
{
    ALW_tdxHandleToModelList node,prev=NULL,found=NULL;
    tdstEngineObject *obj;
    MS_tdxHandleToStandardGame st;
    long count=g_stAlways.ALW_h_LstAlwaysModel.lNumberOfElementsDyn;
    char family[16],label[16];
    if (count<7 || count>19) return NULL;
    node=g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn;
    for (long i=0;i<count;++i) {
        if (!node || node->hFatherDyn!=&g_stAlways.ALW_h_LstAlwaysModel ||
            node->hPrevBrotherDyn!=prev) return NULL;
        if ((unsigned)node->otObjectModelType==model) {
            if (found) return NULL;
            found=node;
        }
        prev=node;
        node=node->hNextBrotherDyn;
    }
    if (node || prev!=g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn ||
        !found || !(obj=found->p_stAlwaysObject) || !(st=obj->h_StandardGame) ||
        st->h_SuperObject || st->otObjectFamilyType!=9 ||
        (unsigned)st->otObjectModelType!=model || (unsigned)st->otObjectPersonalType!=model ||
        st->eInitFlagWhenDeadOrTaken ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Always)
        return NULL;
    oso_type_label(family,9,0);
    oso_type_label(label,st->otObjectModelType,1);
    return !strcmp(family,"Lums") && !strcmp(label,"Alw_Lums_Model") ? obj : NULL;
}

/* I1: d0==1, then d4 selects the bundle. Inspect the relocated action
 * references only. Both states loop a single frame with no events. */
static tdxHandleToObjectsTablesList oso_pending_table(tdstEngineObject *obj)
{
    AI_tdstMind *mind;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleTo3dData data;
    tdxHandleToObjectsTablesList table;
    tdxHandleToFamilyList family;
    GEO_tdstBoundingSphere *bv;
    if (!obj || !(data=obj->h_3dData) || !(family=data->h_Family) ||
        family->otObjectFamilyType!=9 || family->ulNumberOfChannels!=62 ||
        !(bv=family->hBoundingSphere) || bv->xRadius!=2.5f || bv->stCenterPoint.xX ||
        bv->stCenterPoint.xY || bv->stCenterPoint.xZ ||
        !(table=data->h_InitialObjectsTable) || table!=family->h_DefaultObjectsTable ||
        table->wNumberOfElement!=15 || !table->d_stObjectsTable ||
        !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || !mind->p_stAIModel ||
        !(script=mind->p_stAIModel->p_stScriptAIIntell) || script->ulNbComport!=6 ||
        !(c=script->p_stComport) || c->ucNbRules!=2 || !c->p_stRules ||
        !(n=c->p_stRules->p_stNodeInterpret)) return NULL;
    for (unsigned i=0;i<=63;++i)
        if (!n[i].ucDepth || n[i].eType==E_ti_EndTree) return NULL;
    if (n[42].eType!=E_ti_DsgVarRef || n[42].uParam.ulValue ||
        n[43].eType!=E_ti_Constant || n[43].uParam.ulValue!=1 ||
        n[55].eType!=E_ti_DsgVarRef || n[55].uParam.ulValue!=4 ||
        n[61].eType!=E_ti_KeyWord || n[61].uParam.ulValue!=9) return NULL;
    for (unsigned bundle=0;bundle<2;++bundle) {
        AI_tdstNodeInterpret *action=n+(bundle ? 60 : 63);
        tdxHandleToState state;
        tdstAnim3d *clip;
        if (action[-1].eType!=E_ti_Procedure || action[-1].uId.eProcedureId!=eProc_ChangeAction ||
            action->eType!=E_ti_ActionRef || !(state=action->uParam.tdxstHandleToState) ||
            state->h_NextState!=state || !(clip=state->p_stAnim) ||
            clip->uwNumOfA3dGENERAL!=(bundle ? 287 : 280) || clip->uwNumberOfFrames!=1 ||
            clip->ucFrameRate!=25 || clip->ucMaxNumberOfElements!=1+bundle ||
            clip->stOffsetMatrix.xX || clip->stOffsetMatrix.xY || clip->stOffsetMatrix.xZ ||
            clip->ucNumberOfEvents ||
            clip->d_stAnimEvent || clip->d_stMorphDataArray) return NULL;
    }
    return table;
}

/* The current texture advances during native drawing. Identify the first
 * frame of the local material so a later blink or wing phase still passes. */
static int oso_pending_texture(GMT_tdxHandleToGameMaterial game,const char *name,long frames)
{
    ACP_tdxHandleOfMaterial mat;
    GLI_tdstTexture *texture;
    if (!game || game==GMT_C_ulInvalidHandle || !(mat=game->hVisualMaterial) ||
        mat->lNumberOfDisplayNode!=frames || !(texture=mat->p_stTexture)) return 0;
    if (frames && (!mat->p_stFistAnimatedTExtureNode || !mat->p_stActualAnimatedTExtureNode ||
                   !(texture=mat->p_stFistAnimatedTExtureNode->p_stTexture))) return 0;
    return !_strnicmp(texture->szFileName,name,sizeof texture->szFileName);
}

static PO_tdstPhysicalObject *oso_pending_part(tdxHandleToObjectsTablesList table,unsigned slot)
{
    tdstObjectsTableElement *e=table->d_stObjectsTable+slot;
    PO_tdstPhysicalObject *po;
    GEO_tdstVisualSet *vs;
    GEO_tdstGeometricObject *mesh;
    if (e->wTypeOfTarget!=C_wTdO_PhysicalObject || e->uwChannelNumber!=255 ||
        e->p_stCustomZoom || !(po=e->h_Target) || !po->_hBoundingVolume ||
        !(vs=po->_hVisualSet) || vs->xNbLodDefinitions!=1 || !vs->d_p_stLodDefinitions ||
        vs->lNumberOfRLI!=1 || !vs->d_hRLI || !(mesh=vs->d_p_stLodDefinitions[0]) ||
        !mesh->d_stListOfPoints || !mesh->d_stListOfPointsNormals ||
        !mesh->d_xListOfElementsTypes || !mesh->d_stListOfElements || mesh->ulType) return NULL;
    if (slot==7) {
        static const char *const names[]={
            "textures_personnages\\divers\\lum_dent_nz.tga",
            "textures_personnages\\divers\\lum_oeil_nz.tga",
            "textures_personnages\\divers\\lum_aile01_ad.tga"};
        static const long frames[]={0,6,4};
        if (mesh->xNbPoints!=22 || mesh->xNbElements!=3) return NULL;
        for (unsigned i=0;i<3;++i) {
            GEO_tdstElementIndexedTriangles *tri=mesh->d_stListOfElements[i];
            if (mesh->d_xListOfElementsTypes[i]!=GEO_C_xElementIndexedTriangles ||
                !tri || tri->xNbFaces!=4 || !oso_pending_texture(tri->hMaterial,names[i],frames[i]))
                return NULL;
        }
    } else {
        GEO_tdstElementSprite *set;
        GEO_tdstSprite *sprite;
        if (mesh->xNbPoints!=1 || mesh->xNbElements!=1 ||
            *mesh->d_xListOfElementsTypes!=GEO_C_xElementSprites ||
            !(set=*mesh->d_stListOfElements) || set->xNbSprites!=1 || !set->d_stListOfSprites ||
            !(sprite=set->d_stListOfSprites->hSprite) || sprite->xNbSprites!=1 ||
            !sprite->d_xSpriteDrawMode || *sprite->d_xSpriteDrawMode!=GEO_C_lSpriteDrawMode2DScaled ||
            !sprite->d_xSizeOfSprite || !sprite->d_hMaterial ||
            !oso_pending_texture(*sprite->d_hMaterial,slot==10 ?
                "textures_personnages\\divers\\gra01j_my_ad.tga" :
                "textures_personnages\\divers\\lums_corps_orange_ad_mxy.tga",slot==10 ? 4 : 2))
            return NULL;
    }
    return po;
}

/* No host rank is comparable with a local rank. A local active copy wins
 * on its own typed Yellow key; an unreadable candidate suppresses the pass. */
static int oso_pending_overlaps(unsigned model,const OsoPendingLum *rows,unsigned count,
                                unsigned *overlap)
{
    *overlap=0;
    for (unsigned long i=0;i<g_stAlways.ulMaxNumberOfAlways;++i) {
        HIE_tdstSuperObject *so=g_stAlways.d_stAlwaysSuperObject+i;
        MS_tdxHandleToStandardGame s=oso_std(so);
        AI_tdstDsgMem *m;
        if (!s || !(s->ucMiscFlags&GAM_C_Active) || s->otObjectFamilyType!=9 ||
            (unsigned)s->otObjectModelType!=model) continue;
        if (s->h_SuperObject!=so || !(m=oso_cage_lum_mem(so)) ||
            !oso_cage_lum_field(m,0,50,eDsgVarType_0To255,0,1) ||
            !oso_cage_lum_field(m,3,8,eDsgVarType_Integer,0,4)) return 0;
        if (m->p_cDsgMemBuffer[50]==1) {
            unsigned key=oso_cage_lum_integer(m,8);
            for (unsigned j=0;j<count;++j)
                if (rows[j].key==key) *overlap|=1u<<j;
        }
    }
    return 1;
}

static int oso_pending_point(const float xyz[3])
{
    uint32_t bits[3];
    memcpy(bits,xyz,sizeof bits);
    for (unsigned i=0;i<3;++i)
        if ((bits[i]&0x7fffffffu)>0x49742400u) return 0;
    return 1;
}

static void oso_pending_view_begin(void)
{
    OsoPendingLum rows[10];
    const char *level=g_stEngineStructure.szLevelName;
    int seat=oso_seat();
    unsigned long tick=oso_snapshot_tick();
    unsigned count,model=0,overlap;
    float hero[3];
    tdxHandleToObjectsTablesList table;
    PO_tdstPhysicalObject *single,*face,*body;
    if (seat<1 || seat>4 || !(oso_roster()&(1u<<(seat-1))) || (oso_dead()&(1u<<(seat-1))) ||
        !tick || !oso_snapshot_epoch() || !oso_world_line() || !oso_cage_lum_level(level,oso_level()) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || !gp_stDynamicWorld || !SECT_hFatherSector ||
        GAM_g_bInGameMenu || GAM_g_bEngineFrozen || oso_party_paused() || oso_team_wipe() ||
        oso_reconnecting() || oso_link_stalled() || oso_encounter_held() || oso_scene_active() ||
        !g_stAlways.d_stAlwaysSuperObject || !g_stAlways.ulMaxNumberOfAlways ||
        g_stAlways.ulMaxNumberOfAlways>OSO_CAGE_LUM_SLOTS) return;
    /* P572 rechecks CELLS (rescue, every key and ownership history),
     * local lease and age on this call, including an eligible first pair.
     * Never depend on prior pickup/audio history for a late join. */
    count=oso_pending_snapshot(rows);
    if (!count || count>10 || !oso_position(seat,hero) || !oso_pending_point(hero)) return;
    for (unsigned i=0;i<count;++i) {
        const OsoPendingLum *r=rows+i;
        const OsoCageLumProfile *p=oso_cage_lum_source(level,r->key);
        if (!p || (i && (p->child_model!=model || rows[i-1].key>=r->key)) ||
            r->weight!=(p->count>=5 ? 5u : 1u) || !oso_pending_point(r->xyz)) return;
        model=p->child_model;
    }
    if (!(table=oso_pending_table(oso_pending_template(model))) ||
        !oso_pending_overlaps(model,rows,count,&overlap)) return;
    single=oso_pending_part(table,10);
    face=oso_pending_part(table,7);
    body=oso_pending_part(table,8);
    for (unsigned i=0;i<count;++i) {
        const OsoPendingLum *r=rows+i;
        OsoPendingVisual *v=oso_pending_visuals+oso_pending_visible;
        MTH3D_tdstVector to={r->xyz[0],r->xyz[1],r->xyz[2]};
        int bundle=r->weight==5;
        if ((overlap&(1u<<i)) || (bundle ? (!face || !body) : !single) ||
            !(v->parts[0].sector=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&to))) continue;
        v->count=bundle ? 2 : 1;
        POS_tdstCompletePosition pose;
        POS_fn_vSetIdentityMatrix(&pose);
        POS_fn_vSetTranslationVector(&pose,&to);
        if (bundle) {
            /* I3/I2 P433: horizontal sighting (-J) toward the viewer's
             * paired hero. The wire has no host rotation or chosen hero. */
            float dx=hero[0]-to.xX,dy=hero[1]-to.xY,len=sqrtf(dx*dx+dy*dy);
            if (len>0.00001f) {
                MTH3D_tdstVector x={-dy/len,dx/len,0},y={-dx/len,-dy/len,0},z={0,0,1};
                POS_fn_vSetRotationMatrix(&pose,&x,&y,&z);
            }
        }
        for (unsigned j=0;j<v->count;++j) {
            OsoFireModule *m=v->parts+j;
            PO_tdstPhysicalObject *po=bundle ? (j ? body : face) : single;
            m->pose=pose;
            if (j) POS_fn_vSetZoomMatrix(&m->pose,1.9453125f); /* Fix 287 channel 58 */
            m->visual._hVisualSet=po->_hVisualSet;
            m->visual._hBoundingVolume=po->_hBoundingVolume;
            m->module.ulTypeOfLinkedObject=HIE_C_ulPO;
            m->module.hLinkedObject.p_Void=&m->visual;
            m->module.hGlobalMatrix=m->module.hLocalMatrix=&m->pose;
            m->module.lDrawModeMask=GLI_C_lAllIsEnable;
            m->module.fTransparenceLevel=255.f;
        }
        ++oso_pending_visible;
    }
}

static void oso_pending_view_send(void *viewport,void *sector,long mask)
{
    for (unsigned i=0;i<oso_pending_visible;++i) {
        OsoPendingVisual *v=oso_pending_visuals+i;
        MTH3D_tdstVector origin={0};
        float saved;
        if (sector!=v->parts[0].sector) continue;
        v->parts[0].sector=NULL;
        saved=GEO_g_xZFarTransparencyLevel;
        /* Native Lums family sphere, once for the complete character. */
        if (GEO_lCullingSphere(viewport,&origin,2.5f,&v->parts[0].pose,GEO_C_lCullingOut)
                !=GEO_C_lCullingOut) {
            for (unsigned j=0;j<v->count;++j) {
                HIE_tdstSuperObject *module=&v->parts[j].module;
                HIE_fn_vValidateGlobalMatrix(module);
                HIE_fn_vSendCharacterModulesToViewPort(viewport,module,mask);
            }
        }
        GEO_g_xZFarTransparencyLevel=saved;
    }
}
#endif
#if defined(OSO_CONTACT_GUEST) && defined(OSO_BAST_PLAYBACK) && OSO_BAST_PLAYBACK == 1
#define OSO_BAST_BODY 1
/* A restored visit can have 1094 from the start, no MOVIE and a local
 * controller still at I6. #103's P85 can remove #53's animation children.
 * The display has no authority to run P84, finish I6 or change either actor. */
extern const uint32_t *oso_lum_pair(unsigned long,unsigned long,unsigned *,unsigned *,int *);
static struct {
    HIE_tdstSuperObject *omit,*sector,*live;
    unsigned long tick,epoch;
    HIE_tdstSuperObject root,part[18];
    tdstEngineObject object;
    struct tdstStandardGame_ st;
    tdst3dData data;
    tdstAChannel channel[33];
    POS_tdstCompletePosition local[19],global[19];
    int dirty;
} oso_bast_body;

static void oso_bast_body_end(void)
{
    if (oso_bast_body.dirty) memset(&oso_bast_body,0,sizeof oso_bast_body);
}

/* Deliberately detached hierarchy: never enter the engine lists or PLA heap. */
static void oso_bast_child(HIE_tdstSuperObject *parent,HIE_tdstSuperObject *child)
{
    child->hFatherDyn=parent;
    child->hPrevBrotherDyn=parent->hLastElementDyn;
    if (parent->hLastElementDyn) parent->hLastElementDyn->hNextBrotherDyn=child;
    else parent->hFirstElementDyn=child;
    parent->hLastElementDyn=child;
    ++parent->lNumberOfElementsDyn;
}

/* PC I13 and I12 select these slots directly. 322 has several aliases
 * sharing the same animation. This lookup never indexes by wire clip. */
static tdxHandleToState oso_bast_state(tdst3dData *d,const OsoPoseClip *spec)
{
    tdxHandleToState s=LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
    tdxHandleToState selected=NULL;
    for (unsigned i=0;i<86;i++) {
        if (!s || (i==46 && s!=d->h_InitialState) ||
            (i==85 && s!=LST2_M_StaticGetLastElement(&d->h_Family->hForStateArray))) return NULL;
        if (i==spec->slot) selected=s;
        s=LST2_M_StaticGetNextElement(s);
    }
    return s ? NULL : selected;
}

/* The generator sits between 357 and 354. Both boundary keys contain
 * the carried object. 354 follows generation. On the final key of 357
 * require overlap with the I12 launch point (module 20 + local Z 0.5).
 * FIRE1 can already have moved. Use its existing 1.5 visual sphere.
 * A distant previous flight must never empty the hand on wind-up. */
static void oso_bast_release(unsigned id,unsigned frame)
{
    OsoFire shots[16];
    HIE_tdstSuperObject *keg;
    MTH3D_tdstVector to={0};
    unsigned n;
    if (!((id==357 && frame==9) || (id==354 && !frame))) return;
    keg=oso_bast_body.channel[20].hSupObject;
    n=oso_fire_snapshot(shots);
    if (!n || n>16 || !keg) return;
    if (id==357) {
        for (HIE_tdstSuperObject *node=keg;node!=&oso_bast_body.root;node=node->hFatherDyn)
            POS_fn_vMulMatrixVertex(&to,node->hLocalMatrix,&to);
        to.xZ+=.5f;
        POS_fn_vMulMatrixVertex(&to,oso_bast_body.root.hLocalMatrix,&to);
    }
    for (unsigned i=0;i<n;i++) {
        const OsoFire *f=shots+i;
        if (!f->serial || f->source!=53 || f->kind!=2) continue;
        if (id==357) {
            double x=to.xX-f->xyz[0],y=to.xY-f->xyz[1],z=to.xZ-f->xyz[2];
            if (!(x*x+y*y+z*z<=1.5*1.5)) continue;
        }
        keg->ulTypeOfLinkedObject=HIE_C_ulSuperObject;
        keg->hLinkedObject.p_Void=NULL;
        return;
    }
}

/* Keep the empty channel in the hierarchy. Its local is animated even
 * when there is no graphic. Object 9 needs a separate mirrored leaf. */
static int oso_bast_parts(tdxHandleToObjectsTablesList objects,const tdstA3dGENERAL *g,
                          const tdstOnlyFrame *f,const tdstA3dChannel *parts,
                          unsigned id,unsigned frame)
{
    static const unsigned char slots[]={0,1,2,3,4,7,8,9,10,11,12,13,14,15,16,17,20};
    static const unsigned char ids[]={0,1,2,3,4,6,6,7,7,8,10,9,11,11,12,12,17};
    HIE_tdstSuperObject *nodes=oso_bast_body.part;
    int carry=(id!=352 || frame==15) && (id!=354 || !frame);
    for (unsigned i=0;i<g->uwNumberOfChannels;i++) {
        HIE_tdstSuperObject *node=nodes+i;
        unsigned index=p_stFrames[parts[i].uwNumOfFirstFrame+f->uwNumOfSavedFrame].uwNumOfNTTO;
        const tdstNTTO *nt;
        const tdstObjectsTableElement *entry;
        const PO_tdstPhysicalObject *po;
        if (index==SEB_Invalid || parts[i].uwChannelNumber!=slots[i] ||
            !oso_pose_inputs(parts+i,frame,g->uwNumberOfFrames)) return 0;
        nt=p_stNTTO+index;
        oso_bast_body.channel[slots[i]].hSupObject=node;
        if (nt->ucTransparency!=255) return 0;
        if (i==16 && !carry) {
            if ((nt->uwTypeOfObject&255)!=TE_EmptyObject) return 0;
            continue;
        }
        if ((nt->uwTypeOfObject&255)!=TE_GraphicObject || nt->ucNumberInTable!=ids[i]) return 0;
        entry=objects->d_stObjectsTable+nt->ucNumberInTable;
        if (entry->wTypeOfTarget!=C_wTdO_PhysicalObject || !(po=entry->h_Target) ||
            !po->_hVisualSet || !po->_hBoundingVolume || !oso_pose_visual(po) ||
            !!entry->p_stCustomZoom!=(ids[i]==9)) return 0;
        if (entry->p_stCustomZoom) {
            const MTH3D_tdstVector *z=entry->p_stCustomZoom;
            MTH3D_tdstVector x={-1,0,0},y={0,1,0},up={0,0,1};
            if (z->xX!=-1 || z->xY!=1 || z->xZ!=1) return 0;
            oso_bast_child(node,nodes+17);
            node=nodes+17;
            POS_fn_vSetScaleMatrix(node->hLocalMatrix,&x,&y,&up);
            node->lDrawModeMask&=~GLI_C_lNotInvertBackfaces;
        }
        node->ulTypeOfLinkedObject=HIE_C_ulPO;
        node->hLinkedObject.p_Void=entry->h_Target;
    }
    return 1;
}

static int oso_bast_body_build(HIE_tdstSuperObject *source,OsoEntity *row,const double v[9])
{
    HIE_tdstSuperObject *root=&oso_bast_body.root,*nodes=oso_bast_body.part;
    tdst3dData *d=M_GetMSHandle(source,3dData),*copy=&oso_bast_body.data;
    tdxHandleToObjectsTablesList objects;
    tdxHandleToState state;
    tdstAnim3d *clip;
    const tdstA3dGENERAL *g;
    const tdstOnlyFrame *f;
    const tdstA3dChannel *parts;
    unsigned short frame=(unsigned short)(row->pose_site ? row->pose_number-1 : 0);
    MTH3D_tdstVector axis[3];
    unsigned id=row->pose_site ? row->pose_clip : 322;
    const OsoPoseClip *spec=oso_pose_clip(oso_pose_sites+5,id,frame+1u);
    if (!spec || (id!=322 && spec->elements!=17)) return 0;
    if (!d || !d->h_Family || d->h_Family->otObjectFamilyType!=18 ||
        d->h_Family->ulNumberOfChannels!=33 || d->ulNumberOfChannels!=33 ||
        !d->h_Family->hBoundingSphere || source->hBoundingVolume!=d->h_Family->hBoundingSphere ||
        !(objects=d->h_CurrentObjectsTable) || objects!=d->h_InitialObjectsTable ||
        objects!=d->h_Family->h_DefaultObjectsTable || objects->wNumberOfElement!=50 ||
        !objects->d_stObjectsTable || LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=86 ||
        !(state=oso_bast_state(d,spec)) || !(clip=state->p_stAnim) ||
        clip->uwNumOfA3dGENERAL!=id || clip->uwNumberOfFrames!=spec->frames ||
        clip->ucFrameRate!=spec->rate || clip->ucMaxNumberOfElements!=spec->elements ||
        clip->ucNumberOfEvents!=spec->events || clip->d_stMorphDataArray ||
        !oso_pose_layout(oso_pose_sites+5,clip,frame)) return 0;
    g=fn_p_GetA3dGENERAL((unsigned short)id,frame);
    f=p_stOnlyFrames+g->uwNumOfFirstOnlyFrame+frame;
    parts=p_stChannels+g->uwNumOfFirstChannel;
    root->ulTypeOfLinkedObject=HIE_C_ulActor;
    root->hLinkedObject.p_stCharacter=&oso_bast_body.object;
    root->hBoundingVolume=source->hBoundingVolume;
    root->lDrawModeMask=source->lDrawModeMask;
    root->fTransparenceLevel=255.f;
    root->hLocalMatrix=oso_bast_body.local;
    root->hGlobalMatrix=oso_bast_body.global;
    oso_bast_body.object.h_3dData=copy;
    oso_bast_body.object.h_StandardGame=&oso_bast_body.st;
    oso_bast_body.st=*oso_std(source);
    oso_bast_body.st.h_SuperObject=root;
    /* HIE's active test and visibility writes operate on this private copy. */
    oso_bast_body.st.ucMiscFlags=GAM_C_Active;
    copy->h_CurrentState=state;
    copy->uwCurrentFrame=frame;
    copy->stFrame3d.p_stAnim=clip;
    copy->stFrame3d.uwFrameNumber=frame;
    for (unsigned i=0;i<3;i++)
        axis[i]=(MTH3D_tdstVector){(float)v[i*3],(float)v[i*3+1],(float)v[i*3+2]};
    POS_fn_vSetIdentityMatrix(root->hGlobalMatrix);
    POS_fn_vSetRotationMatrix(root->hGlobalMatrix,axis,axis+1,axis+2);
    POS_fn_vSetTranslationVector(root->hGlobalMatrix,&row->pos);
    oso_bast_body.local[0]=oso_bast_body.global[0];
    HIE_fn_vValidateGlobalMatrix(root);
    for (unsigned i=0;i<18;i++) {
        HIE_tdstSuperObject *node=nodes+i;
        node->hLocalMatrix=oso_bast_body.local+i+1;
        node->hGlobalMatrix=oso_bast_body.global+i+1;
        node->lLastComputeFrame=HIE_gs_lCurrentFrame ? 0 : 1;
        node->lDrawModeMask=GLI_C_lAllIsEnable;
        node->fTransparenceLevel=255.f;
        node->ulTypeOfLinkedObject=HIE_C_ulSuperObject;
        POS_fn_vSetIdentityMatrix(node->hLocalMatrix);
    }
    if (!oso_bast_parts(objects,g,f,parts,id,frame)) return 0;
    /* oso_pose_layout checks channel slots, parent membership and cycles. */
    for (unsigned i=0;i<f->uwHierarchyNbCouples;i++) {
        const tdstCouple *edge=p_stHierarchies+f->uwNumOfFirstHierarchyCouple+i;
        oso_bast_child(oso_bast_body.channel[edge->wFather].hSupObject,
                       oso_bast_body.channel[edge->wChild].hSupObject);
    }
    for (unsigned i=0;i<g->uwNumberOfChannels;i++) if (!nodes[i].hFatherDyn) oso_bast_child(root,nodes+i);
    fn_vUpdateFrameMatrix(NULL,&copy->stFrame3d,clip,frame,1,oso_bast_body.channel);
    if (!copy->stFrame3d.ucMatrixUpdated || root->lNumberOfElementsDyn<=0) return 0;
    oso_bast_release(id,frame);
    return 1;
}

static void oso_bast_body_begin(void)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    OsoEntity *a=NULL,*b=NULL,*c=NULL;
    OsoRotation turns[OSO_PLATFORM_CAP];
    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    HIE_tdstSuperObject *pirate=NULL,*movie=NULL,*controller=NULL;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleTo3dData d;
    unsigned contacts,ordinal;
    unsigned long stamp,t=oso_snapshot_tick();
    int count,yellow,seat=oso_seat();
    long hp[2],n,partial;
    double v[9];
    const uint32_t *bits;
    if (seat<1 || seat>4 || strcmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        !oso_level() || strcmp(oso_level(),"Bast_20") || bViewingInMirror ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || GAM_g_bInGameMenu || GAM_g_bEngineFrozen ||
        !roots[0] || !roots[1] || roots[0]==roots[1] || !SECT_hFatherSector ||
        !t || !oso_snapshot_epoch() || !oso_actor_generation(seat) || oso_control_sequence() ||
        oso_world_transition_pending() || !oso_guest_return_pair(t) || oso_hatch_epoch(t)!=oso_snapshot_epoch() ||
        !(bits=oso_lum_pair(t,t,&contacts,&ordinal,&yellow)) ||
        !(bits[34]&32u) || (bits[37]&8u) || !oso_decode_world(oso_world_line(),rows,hp,&stamp,&n,&partial) ||
        partial || stamp!=t) return;
    for (long i=0;i<n;i++) {
        if (rows[i].id==53) a=rows+i;
        if (rows[i].id==103) b=rows+i;
        if (rows[i].id==102) c=rows+i;
    }
    if (!b || !c ||
        strcmp(b->family,"pirate_sbire_ci") || strcmp(b->model,"MOM_pirate_sbir") ||
        strcmp(c->family,"Gen_Cinematique") || strcmp(c->model,"OLD_THX") ||
        b->flags!=107 || c->flags!=107 || b->hp || b->maximum || c->hp || c->maximum ||
        b->interaction || c->interaction || b->cast_pose || c->cast_pose || b->pose_site || c->pose_site)
        return;
    for (int r=0;r<2;r++) {
        long left=roots[r]->lNumberOfElementsDyn;
        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            if (left--<=0 || so->hFatherDyn!=roots[r]) return;
            st=oso_std(so);
            if (!st || (st->otObjectPersonalType!=52 && st->otObjectPersonalType!=101 &&
                        st->otObjectPersonalType!=102)) continue;
            if (st->h_SuperObject!=so || !oso_world_actor(so,oso_actor2()) ||
                st->ucPlatFormType || !so->hGlobalMatrix || !so->hLocalMatrix) return;
            if (st->otObjectPersonalType==52) {
                if (pirate || st->otObjectFamilyType!=18 || st->otObjectModelType!=38 ||
                    st->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerGoOutOfActionZone) return;
                pirate=so;
            } else if (st->otObjectPersonalType==101) {
                if (controller || st->otObjectFamilyType!=35 || st->otObjectModelType!=50 ||
                    (st->ucMiscFlags&GAM_C_Always)) return;
                controller=so;
            } else {
                if (movie || st->otObjectFamilyType!=36 || st->otObjectModelType!=51 ||
                    (st->ucMiscFlags&GAM_C_Always)) return;
                movie=so;
            }
        }
        if (left) return;
    }
    /* A fresh join can have the original I6 pair, or an already completed
     * local handback. In either case require both explicit host retirements. */
    if (!pirate || !movie || !controller) return;
    if ((oso_std(movie)->ucMiscFlags&7)==6 && (oso_std(controller)->ucMiscFlags&7)==6) {
        if (movie->hFatherDyn!=roots[0] || controller->hFatherDyn!=roots[0] ||
            oso_receipt_rule(controller,0,9)!=6 || !(d=M_GetMSHandle(movie,3dData)) ||
            !d->h_CurrentState || !d->h_CurrentState->p_stAnim ||
            d->h_CurrentState->p_stAnim->uwNumOfA3dGENERAL!=418 || d->uwCurrentFrame) return;
        oso_bast_body.omit=movie;
    } else if ((oso_std(movie)->ucMiscFlags&7)!=3 || (oso_std(controller)->ucMiscFlags&7)!=3) return;
    oso_bast_body.dirty=1;
    /* No last-seen body. Even on a dead, missing or culled #53, a confirmed
     * retirement of the movie double above stands on its own. */
    if (!a || !oso_pose_row(oso_pose_sites+5,a) ||
        (a->flags!=14 && a->flags!=46) ||
        (a->maximum!=9 && a->maximum!=14 && a->maximum!=18 && a->maximum!=23) ||
        fabs(a->pos.xX-52.8431)>.01 || fabs(a->pos.xY-32.1346)>.01 || fabs(a->pos.xZ+44.2993)>.01 ||
        (a->pose_site && a->pose_site!=6) || HIE_fn_SO_bIsHidden(pirate)) return;
    st=oso_std(pirate);
    if (st->ucMiscFlags&GAM_C_Active) {
        /* Already placed by combat: retain its normal sector, visibility
         * writes, light state, stack, culling and live collision modules. */
        if (!a->pose_site || a->pose_clip==322 || !oso_enemy_driven(pirate) ||
            !oso_pose_identity(pirate,a,oso_pose_sites+5) ||
            !(d=M_GetMSHandle(pirate,3dData)) || d->bAnimMatrixChanged ||
            !oso_pose_mesh(pirate,d)) return;
    } else {
        unsigned flags=st->ucMiscFlags&~GAM_C_UselessCulling;
        if ((flags!=GAM_C_AllSecondPassDone &&
             !(flags==(GAM_C_AllSecondPassDone|GAM_C_Activable) && pirate->hFatherDyn==roots[1])) ||
            pirate->lNumberOfElementsDyn || pirate->hFirstElementDyn || pirate->hLastElementDyn) return;
    }
    count=oso_rotation_frame(oso_platform_frame(t),t,turns);
    for (int j=0;j<count;j++) if (turns[j].id==53 && turns[j].riders==-1 &&
        oso_rotation_unpack(v,turns[j].v) && oso_bast_body_build(pirate,a,v)) {
        oso_bast_body.tick=t;
        oso_bast_body.epoch=oso_snapshot_epoch();
        if (st->ucMiscFlags&GAM_C_Active) oso_bast_body.live=pirate;
        else oso_bast_body.sector=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&a->pos);
        return;
    }
}

static int oso_bast_body_current(void)
{
    return oso_bast_body.tick==oso_snapshot_tick() && oso_bast_body.epoch==oso_snapshot_epoch() &&
        oso_bast_body.epoch==oso_hatch_epoch(oso_bast_body.tick) && !oso_world_transition_pending();
}

static void oso_bast_body_send(void *viewport,void *sector,long mask)
{
    HIE_tdstSuperObject *root=&oso_bast_body.root;
    if (!sector || sector!=oso_bast_body.sector || !oso_bast_body_current()) return;
    oso_bast_body.sector=NULL;
    if ((root->lDrawModeMask&GLI_C_lDrawNothing) &&
        HIE_g_lNbMatrixInCameraStack>0 && HIE_g_lNbMatrixInCameraStack<=HIE_C_lMaxMatrixInStack-19 &&
        HIE_g_lNbMatrixInStack>0 && HIE_g_lNbMatrixInStack<=HIE_C_lMaxMatrixInStack-19) {
        float saved=GEO_g_xZFarTransparencyLevel;
        HIE_fn_vSendCharacterToViewport(viewport,root,mask&root->lDrawModeMask,GEO_C_lCullingOut);
        GEO_g_xZFarTransparencyLevel=saved;
    }
}
#endif
#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_REGRESS)
/* Only substitute the child list after native culling of a positioned proxy. */
HIE_tdstSuperObject *oso_bast_modules(HIE_tdstSuperObject *so)
{
#ifdef OSO_BAST_BODY
    if (so && so==oso_bast_body.live && oso_bast_body_current() && oso_enemy_driven(so))
        return &oso_bast_body.root;
#endif
    return so;
}
#endif

void oso_fire_view_end(void)
{
#ifdef OSO_BAST_BODY
    oso_bast_body_end();
#endif
#if defined(OSO_CONTACT_GUEST) && defined(_DLL_COMPILATION_MODE) && defined(RAYMAN2_REGRESS)
    oso_pending_view_end();
#endif
    memset(oso_fire_modules,0,oso_fire_module_count*sizeof *oso_fire_modules);
    oso_fire_module_count=0;
}

/* The model number is level-local. Find a unique loaded Always template
 * by the same label pair as the pool trace, then verify its visual layout.
 * No wire value is ever used as an object-table index. */
static tdstEngineObject *oso_fire_view_template(unsigned kind)
{
    ALW_tdxHandleToModelList node;
    tdstEngineObject *result=NULL;
    unsigned budget=1024;
    for (node=g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn;node;node=node->hNextBrotherDyn) {
        tdstEngineObject *obj=node->p_stAlwaysObject;
        MS_tdxHandleToStandardGame s;
        char family[16],model[16];
        if (!budget--) return NULL;
        if (!obj || !(s=obj->h_StandardGame) || !(s->ucMiscFlags&GAM_C_Always) ||
            s->otObjectFamilyType<0 || s->otObjectModelType<0 ||
            s->otObjectModelType!=node->otObjectModelType) continue;
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        if (strcmp(family,kind==1 ? "faisceau" : "tonneau_boum") ||
            strcmp(model,kind==1 ? "SUN_basic" : "OLD_alw_tonneau")) continue;
        if (result) return NULL;
        result=obj;
    }
    return result;
}

static PO_tdstPhysicalObject *oso_fire_view_visual(tdstEngineObject *obj,unsigned kind)
{
    tdxHandleToObjectsTablesList table;
    tdstObjectsTableElement *entry;
    PO_tdstPhysicalObject *po;
    GEO_tdstVisualSet *vs;
    GEO_tdstGeometricObject *mesh;
    int beam=kind==1;
    if (!obj || !obj->h_3dData || !(table=obj->h_3dData->h_InitialObjectsTable) ||
        table->wNumberOfElement!=(beam ? 13 : 16) || !table->d_stObjectsTable) return NULL;
    entry=&table->d_stObjectsTable[beam ? 7 : 0];
    if (entry->wTypeOfTarget!=C_wTdO_PhysicalObject || entry->uwChannelNumber!=255 ||
        entry->p_stCustomZoom || !(po=entry->h_Target) || !po->_hBoundingVolume ||
        !(vs=po->_hVisualSet) || vs->xNbLodDefinitions!=1 || !vs->d_p_stLodDefinitions ||
        (vs->lNumberOfRLI>0 && !vs->d_hRLI) ||
        !(mesh=vs->d_p_stLodDefinitions[0]) || mesh->ulType!=(unsigned long)beam ||
        mesh->xNbPoints!=(beam ? 4 : 30) || mesh->xNbElements!=(beam ? 1 : 4) ||
        !mesh->d_stListOfPoints || !mesh->d_stListOfPointsNormals ||
        !mesh->d_xListOfElementsTypes || !mesh->d_stListOfElements) return NULL;
    for (int i=0;i<mesh->xNbElements;++i)
        if (mesh->d_xListOfElementsTypes[i]!=1 || !mesh->d_stListOfElements[i]) return NULL;
    return po;
}

/* Both processes allocate independent serials. Only distinguish positions
 * that can be compared exactly after the publisher and decoder conversions. */
static int oso_fire_view_axis(double v,float received)
{
    if (!(v>=-10000.0 && v<=10000.0)) return 0;
    return (float)(long)(v*1000.0+(v<0 ? -0.5 : 0.5))/1000.f==received;
}

/* A bit represents a row in this pass only. Require an unambiguous match
 * for every local flight in the group. Never resolve a tie by pool order. */
static unsigned oso_fire_view_match(HIE_tdstSuperObject *child,unsigned long slot,
                                    const OsoFire *rows,unsigned n,unsigned group)
{
    MS_tdxHandleToStandardGame s=oso_std(child);
    const MTH3D_tdstVector *pos;
    unsigned match=0;
    if (!s || s->h_SuperObject!=child || s->otObjectPersonalType!=(long)(C_AlwaysObjectType+slot) ||
        (s->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=
            (GAM_C_Always|GAM_C_Active) || !child->hGlobalMatrix ||
        /* HIE_fn_vPushMatrix may replace a stale global after this pass
         * chooses its rows. Preserve HIE's always-valid sentinel. */
        (child->lLastComputeFrame!=HIE_gs_lCurrentFrame &&
         child->lLastComputeFrame!=HIE_C_lCounterNotValid) ||
        !(pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(child)))) return 0;
    for (unsigned j=0;j<n;++j) if (group&(1u<<j)) {
        const float *p=rows[j].xyz;
        if (oso_fire_view_axis(pos->xX,p[0]) && oso_fire_view_axis(pos->xY,p[1]) &&
            oso_fire_view_axis(pos->xZ,p[2])) {
            if (match) return 0;
            match=1u<<j;
        }
    }
    return match;
}

/* Preserve the old whole-group guard on unresolved ownership, missing
 * positions, drift or ambiguity. Never edit or suppress a native actor. */
static unsigned oso_fire_view_overlap(MS_tdxHandleToStandardGame model,unsigned source,
                                      const OsoFire *rows,unsigned n,unsigned group)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    unsigned budget=8192,matched=0;
    for (unsigned long i=0;i<g_stAlways.ulMaxNumberOfAlways;++i) {
        HIE_tdstSuperObject *child=&g_stAlways.d_stAlwaysSuperObject[i];
        MS_tdxHandleToStandardGame s;
        void *generator=NULL;
        int known=0;
        if (!g_stAlways.d_hAlwaysGenerator[i] || !(s=oso_std(child)) ||
            s->otObjectFamilyType!=model->otObjectFamilyType ||
            s->otObjectModelType!=model->otObjectModelType ||
            !oso_rebound_serial(child,i,&generator)) continue;
        for (int r=0;r<2 && !known;++r) if (roots[r]) {
            HIE_tdstSuperObject *so;
            for (so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
                if (!budget--) return group;
                if (so!=generator) continue;
                s=oso_std(so);
                if (!s || s->h_SuperObject!=so) return group;
                if (!(s->ucMiscFlags&GAM_C_Always) && s->otObjectPersonalType==(long)source-1) {
                    unsigned match;
                    if (!(group&(group-1u))) return group;
                    match=oso_fire_view_match(child,i,rows,n,group);
                    if (!match || (matched&match)) return group;
                    matched|=match;
                    if (matched==group) return group;
                }
                known=1;
                break;
            }
        }
        if (!known) return group;
    }
    return matched;
}

static void oso_fire_view_pose(POS_tdstCompletePosition *pose,MTH3D_tdstVector *to,unsigned kind)
{
    POS_fn_vSetIdentityMatrix(pose);
    POS_fn_vSetTranslationVector(pose,to);
    if (kind==1) {
        /* Fix 255, first key. GLI turns the local look-at quad toward the camera. */
        MTH3D_tdstVector x={0.6484375f,0,0},y={0,0.6484375f,0},z={0,0,0.8046875f};
        POS_fn_vSetScaleMatrix(pose,&x,&y,&z);
    } else {
        /* Bast_20 297, channel 3. FIRE1 has no actor rotation or spin. */
        MTH3D_tdstMatrix rot;
        POS_fn_vQuatToMat(&rot,-23941.f/32767.f,-974.f/32767.f,1045.f/32767.f,22325.f/32767.f);
        POS_fn_vSetRotationMatrix(pose,&rot.stCol_0,&rot.stCol_1,&rot.stCol_2);
    }
}

/* Once per camera pass, including reflections. No poll or draw-time clock. */
void oso_fire_view_begin(void)
{
    OsoFire rows[16];
    tdstEngineObject *models[3]={0};
    PO_tdstPhysicalObject *visuals[3]={0};
    unsigned n,needed=0,checked=0,suppressed=0;
    int seat=oso_seat();
    oso_fire_view_end();
#ifdef OSO_BAST_BODY
    oso_bast_body_begin();
#endif
#if defined(OSO_CONTACT_GUEST) && defined(_DLL_COMPILATION_MODE) && defined(RAYMAN2_REGRESS)
    oso_pending_view_begin();
#endif
    if (seat<1 || seat>4 || !(oso_roster()&(1u<<(seat-1))) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || !gp_stDynamicWorld || !SECT_hFatherSector ||
        GAM_g_bInGameMenu || GAM_g_bEngineFrozen || oso_party_paused() || oso_team_wipe() ||
        oso_reconnecting() || oso_link_stalled() || oso_encounter_held() || oso_scene_active() ||
        !oso_snapshot_tick() || !oso_snapshot_epoch() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        !g_stAlways.d_stAlwaysSuperObject || !g_stAlways.d_hAlwaysGenerator ||
        !g_stAlways.ulMaxNumberOfAlways || g_stAlways.ulMaxNumberOfAlways>1024) return;
    n=oso_fire_snapshot(rows);
    if (!n || n>16) return;
    for (unsigned i=0;i<n;++i) {
        const OsoFire *f=&rows[i];
        if (!f->serial || !f->source || f->source>C_AlwaysObjectType ||
            (f->kind!=1 && f->kind!=2) || !oso_coord(f->xyz[0]) ||
            !oso_coord(f->xyz[1]) || !oso_coord(f->xyz[2])) return;
        for (unsigned j=0;j<i;++j) if (rows[j].serial==f->serial) return;
        needed|=1u<<f->kind;
    }
    for (unsigned k=1;k<=2;++k) if (needed&(1u<<k)) {
        models[k]=oso_fire_view_template(k);
        visuals[k]=oso_fire_view_visual(models[k],k);
    }
    for (unsigned i=0;i<n;++i) {
        const OsoFire *f=&rows[i];
        PO_tdstPhysicalObject *po=visuals[f->kind];
        OsoFireModule *m=&oso_fire_modules[oso_fire_module_count];
        MTH3D_tdstVector to={f->xyz[0],f->xyz[1],f->xyz[2]};
        if (!po) continue;
        if (!(checked&(1u<<i))) {
            unsigned group=1u<<i;
            for (unsigned j=i+1;j<n;++j)
                if (rows[j].source==f->source && rows[j].kind==f->kind) group|=1u<<j;
            checked|=group;
            suppressed|=oso_fire_view_overlap(models[f->kind]->h_StandardGame,f->source,rows,n,group);
        }
        if ((suppressed&(1u<<i)) ||
            !(m->sector=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&to))) continue;
        oso_fire_view_pose(&m->pose,&to,f->kind);
        m->visual._hVisualSet=po->_hVisualSet;
        m->visual._hBoundingVolume=po->_hBoundingVolume;
        m->module.ulTypeOfLinkedObject=HIE_C_ulPO;
        m->module.hLinkedObject.p_Void=&m->visual;
        m->module.hGlobalMatrix=m->module.hLocalMatrix=&m->pose;
        m->module.lDrawModeMask=GLI_C_lAllIsEnable;
        m->module.fTransparenceLevel=255.f;
        ++oso_fire_module_count;
    }
}

/* Exactly once in the shot's visible sector, with its normal fog, lights,
 * depth and draw mask. HIE's module path skips the actor visibility writes. */
void oso_fire_view_send(void *viewport,void *sector,long mask)
{
    if (!viewport || !sector) return;
#ifdef OSO_BAST_BODY
    oso_bast_body_send(viewport,sector,mask);
#endif
#if defined(OSO_CONTACT_GUEST) && defined(_DLL_COMPILATION_MODE) && defined(RAYMAN2_REGRESS)
    oso_pending_view_send(viewport,sector,mask);
#endif
    for (unsigned i=0;i<oso_fire_module_count;++i) {
        OsoFireModule *m=&oso_fire_modules[i];
        MTH3D_tdstVector origin={0};
        float saved;
        if (sector!=m->sector) continue;
        m->sector=NULL;
        saved=GEO_g_xZFarTransparencyLevel;
        if (GEO_lCullingSphere(viewport,&origin,1.5f,&m->pose,GEO_C_lCullingOut)!=GEO_C_lCullingOut) {
            HIE_fn_vValidateGlobalMatrix(&m->module);
            HIE_fn_vSendCharacterModulesToViewPort(viewport,&m->module,mask);
        }
        GEO_g_xZFarTransparencyLevel=saved;
    }
}
#endif
