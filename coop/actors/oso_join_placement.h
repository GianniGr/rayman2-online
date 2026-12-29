/* Host only, immediately after roster/encounter reconciliation and before
 * the first native character step. Grounded clones normally start at the
 * correct spot from the template matrix, so leave their dynamics alone. */
#ifndef OSO_JOIN_PLACEMENT_H
#define OSO_JOIN_PLACEMENT_H

#if defined(OSO_LANDING_H) || defined(OSO_JOIN_FLOOR_TEST)
static const OsoStand *oso_join_floor(const OsoStand history[90],unsigned long tick,
                                      void *sector,unsigned hp,MTH3D_tdstVector pos)
{
    unsigned long age;
    if (!sector || !hp || !oso_stand_valid(&pos)) return NULL;
    /* A jump can span roughly a second. Only use the latest takeoff
     * in this sector, with three continuous safe samples and no damage.
     * Never reach past a newer landing or a sector change. */
    for (age=1; age<=60 && tick>age+2; ++age) {
        const OsoStand *last=&history[(tick-age)%90];
        unsigned i;
        if (last->tick!=tick-age) continue;
        if (oso_cp_distance(last->pos,pos)>64.) return NULL;
        for (i=0;i<3;i++) {
            const OsoStand *s=&history[(tick-age-i)%90];
            if (s->tick!=tick-age-i || s->sector!=sector || s->hp!=hp ||
                !oso_stand_valid(&s->pos) || oso_cp_distance(s->pos,last->pos)>1.) return NULL;
        }
        return last;
    }
    return NULL;
}
#endif

#ifndef OSO_JOIN_FLOOR_TEST
#ifdef OSO_LANDING_H
/* Only for the host's one-shot ordinary grounded admission. Inspect the
 * current collision tree in place; do not run the collision solver or
 * mutate its global scratch buffers, reports, octrees or actor matrices. */
#include "IPO/IPOProto.h"
#include "PO/POProto.h"
#include "PCS/PCS_Prt.h"

typedef struct {
    MTH3D_tdstVector lo,hi,from,to;
    struct { MTH3D_tdstVector a,b; } edge[48];
    unsigned edges,starts,ends,shared;
} OsoJoinSweep;

static double oso_join_side(MTH3D_tdstVector a,MTH3D_tdstVector b,MTH3D_tdstVector p)
{
    return ((double)b.xX-a.xX)*(p.xY-a.xY)-((double)b.xY-a.xY)*(p.xX-a.xX);
}

/* Bound the entire swept square, including the .8-unit upright Fix ZDM.
 * Every edge meeting it must have an exact reverse in another safe face.
 * An unmatched boundary (even a very narrow crack) vetoes the proposal. */
static int oso_join_face(OsoJoinSweep *s,MTH3D_tdstVector v[3],MTH3D_tdstVector n,
                         GMT_tdxHandleToGameMaterial material,int local)
{
    unsigned i,inside=0;
    MTH3D_tdstVector lo=s->lo,hi=s->hi,contact=s->to;
    int start=1,end=1;
    if (!oso_stand_valid(&v[0]) || !oso_stand_valid(&v[1]) || !oso_stand_valid(&v[2])) return 0;
#define OSO_JOIN_OUT(axis,op,q) (v[0].axis op q.axis && v[1].axis op q.axis && v[2].axis op q.axis)
    if (OSO_JOIN_OUT(xX,<,lo) || OSO_JOIN_OUT(xX,>,hi) ||
        OSO_JOIN_OUT(xY,<,lo) || OSO_JOIN_OUT(xY,>,hi) ||
        OSO_JOIN_OUT(xZ,<,lo) || OSO_JOIN_OUT(xZ,>,hi)) return 1;
#undef OSO_JOIN_OUT
    /* Reject walls, ceilings and backfaces even if only their bounds
     * touch. For upward faces, discard triangles separated in XY. */
    if (!(oso_join_side(v[0],v[1],v[2])>0.00001)) return 0;
    for (i=0;i<3;i++) {
        MTH3D_tdstVector a=v[i],b=v[(i+1)%3],low=lo,high=hi;
        if (b.xY>a.xY) { low.xX=hi.xX; high.xX=lo.xX; }
        if (b.xX<a.xX) { low.xY=hi.xY; high.xY=lo.xY; }
        if (oso_join_side(a,b,high)<-0.00001) return 1;
        if (oso_join_side(a,b,low)<=0.00001 &&
            !(a.xX<lo.xX && b.xX<lo.xX) && !(a.xX>hi.xX && b.xX>hi.xX) &&
            !(a.xY<lo.xY && b.xY<lo.xY) && !(a.xY>hi.xY && b.xY>hi.xY)) inside|=1u<<i;
    }
    if (!material || !GMT_fn_b_ulIsValid(material) || material->hMechanicsMaterial ||
        !material->hCollideMaterial || (material->hCollideMaterial!=GMT_C_InvalidCollideMaterial &&
        (material->hCollideMaterial->wTypeOfZone!=1 ||
         (material->hCollideMaterial->xIdentifier & ~4u))) ||
        !oso_stand_valid(&n) || n.xZ<.995f || n.xZ>1.00001f ||
        !(n.xX*n.xX+n.xY*n.xY<.01f)) return 0;
    contact.xX-=.8f*n.xX;
    contact.xY-=.8f*n.xY;
    for (i=0;i<3;i++) {
        MTH3D_tdstVector a=v[i],b=v[(i+1)%3];
        unsigned j;
        float plane=(b.xX-a.xX)*n.xX+(b.xY-a.xY)*n.xY+(b.xZ-a.xZ)*n.xZ;
        if (plane<-.001f || plane>.001f || a.xZ<s->from.xZ-.20f || a.xZ>s->from.xZ+.20f) return 0;
        if (oso_join_side(a,b,s->from)<=.0001) start=0;
        if (oso_join_side(a,b,s->to)<=.0001 || oso_join_side(a,b,contact)<=.0001) end=0;
        if (!(inside&(1u<<i))) continue;
        for (j=0;j<s->edges;j++) {
            if (!memcmp(&s->edge[j].a,&b,sizeof b) && !memcmp(&s->edge[j].b,&a,sizeof a)) break;
        }
        if (j<s->edges) s->edge[j]=s->edge[--s->edges];
        else {
            if (j>=sizeof s->edge/sizeof s->edge[0]) return 0;
            s->edge[j].a=a; s->edge[j].b=b; s->edges++;
        }
    }
    s->starts+=start;
    s->ends+=end;
    if (start && end && local) {
        /* Both roots must be on the very same convex native floor face.
         * Preserve the measured foot clearance on that plane. */
        float z=v[0].xZ+((v[0].xX-s->from.xX)*n.xX+(v[0].xY-s->from.xY)*n.xY)/n.xZ;
        float dz=((s->from.xX-s->to.xX)*n.xX+(s->from.xY-s->to.xY)*n.xY)/n.xZ;
        if (z<s->from.xZ-.01f || z>s->from.xZ+.01f || dz<-.05f || dz>.05f) return 0;
        s->to.xZ=s->from.xZ+dz;
        s->shared++;
    }
    return 1;
}

/* Bast_20 allocates two zero-channel Gen_PTC models at the player root.
 * GAM/Collisio.c tests a character's CollSet and active physical channels.
 * Require both to be absent on the live pool member. A zero radius alone
 * never certifies an empty obstacle. Leave its AI and lifetime untouched. */
static int oso_join_empty_generator(HIE_tdstSuperObject *so,GEO_tdstBoundingSphere *sphere)
{
    const unsigned long inert=GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitNoMechanic;
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    MS_tdxHandleTo3dData data;
    unsigned long rank;
    if (!st || st->otObjectFamilyType!=13 ||
        (st->otObjectModelType!=17 && st->otObjectModelType!=18) ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        st->otObjectPersonalType<C_AlwaysObjectType || st->h_SuperObject!=so ||
        !(st->ucMiscFlags&GAM_C_Always) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        st->ucPlatFormType || (st->ulCustomBits&inert)!=inert ||
        !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld || so->hFirstElementDyn ||
        HIE_fn_SO_bIsSuperimposed(so) || oso_has_interaction(so)) return 0;
    rank=(unsigned long)(st->otObjectPersonalType-C_AlwaysObjectType);
    if (rank>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        so!=&g_stAlways.d_stAlwaysSuperObject[rank] ||
        !g_stAlways.d_hAlwaysGenerator || !g_stAlways.d_hAlwaysGenerator[rank]) return 0;
    return obj && !obj->h_CollSet && !obj->h_Dynam && !obj->h_Cineinfo && !obj->h_MSMagnet &&
           (data=obj->h_3dData) && data->h_Family && data->h_Family->otObjectFamilyType==13 &&
           data->h_Family->hBoundingSphere==sphere && !data->h_Family->ulNumberOfChannels &&
           !data->hFirstActiveChannel && !data->ulNumberOfChannels &&
           sphere->xRadius==0.f && sphere->stCenterPoint.xX==0.f &&
           sphere->stCenterPoint.xY==0.f && sphere->stCenterPoint.xZ==0.f;
}

/* POS inverts rotations by transpose. For Complete it also divides by
 * det(transform). Admit only bounded, nearly orthogonal door axes:
 * the normalized Gram matrix is strictly diagonally dominant, keeping
 * even the smallest admitted scale well away from a singular inverse. */
static int oso_join_door_axes(MTH3D_tdstMatrix *a,int rotation)
{
    MTH3D_tdstVector *v[3]={&a->stCol_0,&a->stCol_1,&a->stCol_2};
    float n[3];
    int i,j;
    for (i=0;i<3;i++) {
        MTH3D_tdstVector *p=v[i];
        if (!oso_stand_valid(p)) return 0;
        n[i]=p->xX*p->xX+p->xY*p->xY+p->xZ*p->xZ;
        if (rotation ? !(n[i]>=.999f && n[i]<=1.001f) :
                       !(n[i]>=.015625f && n[i]<=4096.f)) return 0;
        for (j=0;j<i;j++) {
            MTH3D_tdstVector *q=v[j];
            float dot=p->xX*q->xX+p->xY*q->xY+p->xZ*q->xZ;
            if (!(dot*dot<=.000001f*n[i]*n[j])) return 0;
        }
    }
    return 1;
}

static int oso_join_door_matrix(POS_tdstCompletePosition *m)
{
    switch (m->ulType) {
    case POS_C_ulIdentityMatrixFlag:
        return 1;
    case POS_C_ulTranslationMatrixFlag:
        return oso_stand_valid(&m->stTranslationVector);
    case POS_C_ulRotationMatrixFlag:
    case POS_C_ulCompleteMatrixFlag:
        return oso_stand_valid(&m->stTranslationVector) &&
               oso_join_door_axes(&m->stRotationMatrix,1) &&
               (m->ulType==POS_C_ulRotationMatrixFlag ||
                oso_join_door_axes(&m->stTransformMatrix,0));
    default:
        return 0;
    }
}


/* Bast_20 wooden door: family sphere radius 5 scaled by 9.5. Only
 * refine this broad phase if every physical channel proves separation.
 * Mirror GAM/Collisio.c's zoom selection; never call the collision solver. */
static int oso_join_door_clear(const OsoJoinSweep *s,HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    MS_tdxHandleTo3dData d;
    CHN_tdxHandleToChannel ch;
    unsigned seen=0,physical=0;
    if (st->otObjectPersonalType!=23 || st->otObjectFamilyType!=15 || st->otObjectModelType!=21 ||
        st->h_SuperObject!=so || st->ucPlatFormType || so->ulFlags!=8 ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") || oso_has_interaction(so) ||
        obj->h_CollSet || obj->h_Dynam || !(d=obj->h_3dData) || !d->h_Family ||
        d->h_Family->otObjectFamilyType!=15 || d->h_Family->ulNumberOfChannels!=3 ||
        d->h_Family->hBoundingSphere!=so->hBoundingVolume || d->ulNumberOfChannels>3) return 0;
    for (ch=d->hFirstActiveChannel;ch;ch=ch->p_stNextActiveChannel) {
        HIE_tdstSuperObject *m=ch->hZoomSupObject ? ch->hZoomSupObject : ch->hSupObject;
        GEO_tdstGeometricObject *g;
        GEO_tdstElementIndexedTriangles *el;
        void *set;
        unsigned i,j;
        if (++seen>3 || !m) return 0;
        if (m->ulTypeOfLinkedObject!=HIE_C_ulPO) continue;
        if (++physical>1 || !m->hGlobalMatrix || (m->ulFlags&HIE_C_Flag_ulNoTransformationMatrix) ||
            !HIE_fn_hGetSuperObjectObject(m) || !(set=PO_fn_hGetCollideSet(HIE_fn_hGetSuperObjectObject(m))) ||
            !(g=PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(set)) || g->xNbPoints!=10 || g->xNbElements!=1 ||
            !g->d_stListOfPoints || !g->d_xListOfElementsTypes || !g->d_stListOfElements ||
            g->d_xListOfElementsTypes[0]!=GEO_C_xElementIndexedTriangles ||
            !(el=g->d_stListOfElements[0]) || el->xNbFaces!=16 || !el->d_stListOfFacesTripled ||
            !el->d_stListOfFacesNormals) return 0;
        for (i=0;i<16;i++) for (j=0;j<3;j++)
            if ((unsigned)el->d_stListOfFacesTripled[i].a3_xIndex[j]>=10) return 0;
        if (!oso_join_door_matrix(m->hGlobalMatrix)) return 0;
        /* Entire triangle mesh must lie beyond the padded sweep on +X. */
        for (i=0;i<10;i++) {
            MTH3D_tdstVector v=g->d_stListOfPoints[i],p;
            if (!oso_stand_valid(&v)) return 0;
            POS_fn_vMulMatrixVertex(&p,m->hGlobalMatrix,&v);
            if (!oso_stand_valid(&p) || !(p.xX>s->hi.xX+1.f)) return 0;
        }
    }
    return physical==1;
}

static int oso_join_sector(OsoJoinSweep *s,HIE_tdstSuperObject *sector,int local)
{
    HIE_tdstSuperObject *so;
    SECT_tdxHandleOfElementLstCharacter link;
    unsigned count=0;
    if (!sector || sector->ulTypeOfLinkedObject!=HIE_C_ulSector ||
        !HIE_fn_hGetSuperObjectObject(sector) || SECT_fn_bIsThisSectorVirtual(sector) ||
        (sector->ulFlags&HIE_C_Flag_NotPickable) ||
        !(sector->ulFlags&HIE_C_Flag_ulNoTransformationMatrix)) return 0;
    /* Veto moving obstacles using the complete actor bounds, including
     * animated modules. Roster positions are tested separately below. */
    for (link=SECT_fn_hGetFirstCharListInSector(sector);link;link=SECT_fn_hGetNextCharListInSector(link)) {
        GEO_tdstBoundingSphere *sphere;
        POS_tdstCompletePosition *m;
        MTH3D_tdstVector p;
        float r,scale;
        unsigned j;
        so=SECT_GetCharacterInList(link);
        if (!so || ++count>512 || so->ulTypeOfLinkedObject!=HIE_C_ulActor) return 0;
        for (j=1;j<=4;j++) if (so==oso_player_actor(j)) break;
        if (j<=4 || (so->ulFlags&HIE_C_Flag_NotPickable)) continue;
        if (!HIE_fn_hGetSuperObjectObject(so) || !oso_std(so)) return 0;
        if (!fn_bf1StandardGameGetIsActive(oso_std(so))) continue;
        if ((so->ulFlags&HIE_C_Flag_ulTypeOfBoundingVolume) ||
            !(m=so->hGlobalMatrix) || !(sphere=so->hBoundingVolume)) return 0;
        scale=POS_fn_xGetMaxScale(m);
        POS_fn_vMulMatrixVertex(&p,m,&sphere->stCenterPoint);
        r=sphere->xRadius*(scale>1.f ? scale : 1.f);
        if (r==0.f && oso_stand_valid(&p) && scale>0 && scale<100 &&
            oso_join_empty_generator(so,sphere)) continue;
        if (!oso_stand_valid(&p) || !(scale>0 && scale<100) || !(r>0 && r<10000) ||
            (!(p.xX+r<s->lo.xX || p.xX-r>s->hi.xX || p.xY+r<s->lo.xY ||
              p.xY-r>s->hi.xY || p.xZ+r<s->lo.xZ || p.xZ-r>s->hi.xZ) && !oso_join_door_clear(s,so))) return 0;
    }
    for (so=sector->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        struct PO_tdstPhysicalObject_ *po;
        void *set;
        GEO_tdstGeometricObject *mesh;
        unsigned e;
        if (++count>1024 || so->hFirstElementDyn || so->hFatherDyn!=sector) return 0;
        if (so->ulFlags&HIE_C_Flag_NotPickable) continue;
        if ((so->ulTypeOfLinkedObject!=HIE_C_ulIPO && so->ulTypeOfLinkedObject!=HIE_C_ulIPO_Mirror) ||
            !(so->ulFlags&HIE_C_Flag_ulNoTransformationMatrix) || !HIE_fn_hGetSuperObjectObject(so) ||
            !(po=IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(so)))) return 0;
        set=PO_fn_hGetCollideSet(po);
        if (!set || !(mesh=PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(set))) continue;
        if (!mesh->d_stListOfPoints || !mesh->d_xListOfElementsTypes || !mesh->d_stListOfElements ||
            mesh->xNbElements<=0 || mesh->xNbElements>256 || mesh->xNbPoints<=0) return 0;
        for (e=0;e<(unsigned)mesh->xNbElements;e++) {
            GEO_tdstElementIndexedTriangles *el=mesh->d_stListOfElements[e];
            unsigned j;
            if (mesh->d_xListOfElementsTypes[e]!=GEO_C_xElementIndexedTriangles || !el ||
                !el->d_stListOfFacesTripled || !el->d_stListOfFacesNormals || el->xNbFaces<=0 ||
                el->xNbFaces>4096) return 0;
            for (j=0;j<(unsigned)el->xNbFaces;j++) {
                MTH3D_tdstVector v[3];
                unsigned k;
                for (k=0;k<3;k++) {
                    unsigned index=el->d_stListOfFacesTripled[j].a3_xIndex[k];
                    if (index>=(unsigned)mesh->xNbPoints) return 0;
                    v[k]=mesh->d_stListOfPoints[index];
                }
                if (!oso_join_face(s,v,el->d_stListOfFacesNormals[j],el->hMaterial,local)) return 0;
            }
        }
    }
    return 1;
}

static int oso_join_clear(OsoStand *spot,const OsoStand *now)
{
    OsoJoinSweep s={0};
    SECT_tdxHandleOfElementLstCollisionInteraction node;
    HIE_tdstSuperObject *sector=now->sector;
    int count;
    MTH3D_tdstVector probe;
    s.from=now->pos; s.to=spot->pos;
    s.lo.xX=(s.from.xX<s.to.xX?s.from.xX:s.to.xX)-.81f;
    s.lo.xY=(s.from.xY<s.to.xY?s.from.xY:s.to.xY)-.81f;
    s.hi.xX=(s.from.xX>s.to.xX?s.from.xX:s.to.xX)+.81f;
    s.hi.xY=(s.from.xY>s.to.xY?s.from.xY:s.to.xY)+.81f;
    s.lo.xZ=s.from.xZ-.25f; s.hi.xZ=s.from.xZ+2.5f;
    if (!oso_join_sector(&s,sector,1)) return 0;
    count=SECT_fn_iGetNumberOfNodesInCollisionList(sector);
    if (count<0 || count>32) return 0;
    node=SECT_fn_hGetFirstCollisionNodeInCollisionList(sector);
    for (;count;--count) {
        if (!node || !oso_join_sector(&s,SECT_GetSectorInCollisionList(node),0)) return 0;
        node=SECT_fn_hGetNextCollisionNodeInCollisionList(node);
    }
    if (node || s.edges || s.starts!=1 || s.ends!=1 || s.shared!=1 || !oso_stand_valid(&s.to)) return 0;
    probe=s.to;
    if (SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&probe)!=sector) return 0;
    probe=s.to; probe.xZ+=.2f;
    if (SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&probe)!=sector) return 0;
    spot->pos=s.to;
    return 1;
}

static int oso_join_spread(HIE_tdstSuperObject *guest,const OsoStand *now,OsoStand *spot)
{
    static const float proposals[][2]={
        {0,1.65f},{0,-1.65f},{1.65f,0},{-1.65f,0},
        {.5f,.9f},{.5f,-.9f},{-.5f,.9f},{-.5f,-.9f},
        {.9f,.5f},{-.9f,.5f},{.9f,-.5f},{-.9f,-.5f}
    };
    unsigned i,j,active=oso_active_roster()&15u;
    HIE_tdstSuperObject *host=oso_player_actor(1);
    POS_tdstCompletePosition *matrix=guest->hGlobalMatrix;
    DNM_tdstDynamics *dyn=oso_life_dyn(guest);
    MS_tdxHandleToCollSet set=M_GetMSHandle(guest,CollSet);
    if (!(active&1) || !guest->hLocalMatrix || !matrix ||
        !set || fn_bCollSetGetCharacterNoCollisionWithMap(set) ||
        fn_bCollSetGetCharacterNoCollisionWithOtherSectors(set) ||
        !dyn || !DNM_M_bDynamicsIsOnGround(dyn) || DNM_M_bDynamicsIsSlidingGround(dyn) ||
        DNM_M_bDynamicsIsPlatformCrash(dyn) || oso_support_hazard(dyn) ||
        GAM_fn_hGetCurrentSector(guest)!=now->sector ||
        oso_cp_distance(matrix->stTranslationVector,now->pos)!=0 ||
        dyn==oso_life_dyn(host) || oso_party_paused() ||
        oso_life.encounter!=OSO_FREE_PLAY || oso_life.pending!=OSO_CONTINUE ||
        oso_life.recovery.id || oso_life.dead || oso_new_deaths ||
        g_stEngineStructure.g_hNextMainActor || g_stEngineStructure.xDemoMode ||
        oso_arrival_input_hold() || oso_chair_active() || oso_departure_seat() ||
        oso_razor_party_active() || oso_tp_template_busy() || oso_teensie_template_busy() ||
        oso_shell_active() || oso_ski_active() || oso_mine_active() ||
        oso_std(guest)->otObjectFamilyType || oso_std(guest)->otObjectModelType ||
        !(POS_fn_xGetMaxScale(matrix)>.999f && POS_fn_xGetMaxScale(matrix)<1.001f) ||
        (matrix->ulType>=POS_C_ulRotationMatrixFlag &&
         !(matrix->stRotationMatrix.stCol_2.xZ>.999f))) return 0;
    for (i=0;i<sizeof proposals/sizeof proposals[0];i++) {
        *spot=*now;
        spot->pos.xX+=proposals[i][0]; spot->pos.xY+=proposals[i][1];
        /* Read back the live transforms every time. A successful move
         * reserves its location for every later arrival in this batch. */
        for (j=0;j<4;j++) if (active&(1u<<j)) {
            HIE_tdstSuperObject *other=oso_player_actor(j+1);
            MTH3D_tdstVector p;
            float x,y;
            if (!other || !other->hGlobalMatrix) return 0;
            if (other==guest) continue;
            if (other->hGlobalMatrix==matrix || other->hLocalMatrix==guest->hLocalMatrix ||
                oso_life_dyn(other)==dyn) return 0;
            p=HIE_fn_hGetSuperObjectGlobalMatrix(other)->stTranslationVector;
            if (!oso_stand_valid(&p)) return 0;
            x=spot->pos.xX-p.xX; y=spot->pos.xY-p.xY;
            if (x*x+y*y<1.f) break;
        }
        if (j==4 && oso_join_clear(spot,now)) return 1;
    }
    return 0;
}

/* A clone allocated during P1's jump inherits the airborne controller.
 * Match the same four native jump phases on the private brain before
 * returning only this new guest to ordinary standing control. */
static int oso_join_jump(HIE_tdstSuperObject *so,OsoRecovery *jump)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai,*reflex;
    AI_tdstScriptAI *scripts,*reactions;
    AI_tdstComport *actions,*responses;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !(reflex=mind->p_stReflex) ||
        !ai->p_p_stScriptAI || !(scripts=*ai->p_p_stScriptAI) ||
        !reflex->p_p_stScriptAI || !(reactions=*reflex->p_p_stScriptAI) ||
        scripts->ulNbComport<27 || reactions->ulNbComport<16 ||
        !(actions=scripts->p_stComport) || !(responses=reactions->p_stComport)) return 0;
    *jump=(OsoRecovery){mind,actions,responses};
    return (ai->p_stCurrentComport==actions+24 && oso_reflex(so,16)) ||
           ((ai->p_stCurrentComport==actions+3 || ai->p_stCurrentComport==actions+26) &&
            oso_reflex(so,5)) ||
           (ai->p_stCurrentComport==actions+2 && oso_reflex(so,3));
}
#endif

static void oso_place_late_joiners(void)
{
#ifdef OSO_LANDING_H
    unsigned guests=oso_new_guests() & 14u, i;
    HIE_tdstSuperObject *host;
    OsoStand now;
    const OsoStand *target;
    int grounded;
    OsoRecovery source;
    extern int oso_control_sequence(void);
    if (!guests || oso_seat() || oso_razor_recovery_active() || !oso_sim || !oso_cp_read_restore ||
        oso_cp_opening.stage || oso_life.token || oso_life.clock_paused ||
        oso_scene_active() || oso_control_sequence() || oso_life_wiped() ||
        ((oso_life.dead|oso_new_deaths)&1u) || !(host=oso_player_actor(1)) ||
        host!=g_stEngineStructure.g_hMainActor || !host->hGlobalMatrix ||
        !oso_cp_mobile(host) || !SECT_hFatherSector) return;
    guests &= ~(oso_life.dead|oso_new_deaths);
    grounded=oso_life_floor(host,&now);
    target=&now;
    if (grounded) {
        if (!oso_reflex(host,4)) return;
    } else {
        DNM_tdstDynamics *dyn=oso_life_dyn(host);
        if (!oso_join_jump(host,&source) || DNM_M_bDynamicsIsOnGround(dyn) ||
            DNM_M_bDynamicsIsSlidingGround(dyn) ||
            DNM_M_bDynamicsIsPlatformCrash(dyn) || oso_support_hazard(dyn)) return;
        target=oso_join_floor(oso_stands[0],oso_sim,GAM_fn_hGetCurrentSector(host),
            oso_std(host)->ucHitPoints,
            *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(host)));
    }
    if (!target) return;
    /* Sector lookup takes a mutable vector. Keep support history immutable. */
    MTH3D_tdstVector check=target->pos;
    if (SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&check)!=target->sector) return;
    for (i=1;i<4;i++) if (guests&(1u<<i)) {
        HIE_tdstSuperObject *guest=oso_player_actor(i+1);
        OsoRecovery jump;
        OsoStand separate;
        if (grounded) target=&now;
        if (!guest || guest==host || !guest->hGlobalMatrix || !oso_cp_mobile(guest)) continue;
        if (!grounded && (!oso_join_jump(guest,&jump) || source.mind==jump.mind ||
            source.mind->p_stIntelligence==jump.mind->p_stIntelligence ||
            source.mind->p_stReflex==jump.mind->p_stReflex ||
            oso_life_dyn(host)==oso_life_dyn(guest))) continue;
        if (grounded && oso_join_spread(guest,&now,&separate) &&
            oso_return_to_support(guest,&separate)) {
            oso_discard_old_contacts(guest,oso_life_dyn(guest));
            target=&separate;
        } else
        if (GAM_fn_hGetCurrentSector(guest)!=target->sector || oso_cp_distance(
            *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(guest)),target->pos)!=0) {
            if (!oso_return_to_support(guest,target)) continue;
            oso_discard_old_contacts(guest,oso_life_dyn(guest));
        }
        if (!grounded) {
            DNM_tdstDynamics *dyn=oso_life_dyn(guest);
            DNM_M_vDynamicsSetOnGround(dyn,1);
            fn_ucChangeComportIntell(jump.mind->p_stIntelligence,jump.actions+1);
            fn_ucChangeComportIntell(jump.mind->p_stReflex,jump.responses+3);
        }
        if (oso_life_log)
            fprintf(oso_life_log,"JOINPLACE %lu %u %llu %s %.9g %.9g %.9g\n",oso_sim+1,i+1,
                    (unsigned long long)oso_actor_generation(i+1),target==&separate?"CLEAR":grounded?"CURRENT":"FLOOR",
                    target->pos.xX,target->pos.xY,target->pos.xZ);
    }
#endif
}
#endif
#endif
