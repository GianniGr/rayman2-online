/* Standalone fixture for the Always.c eligibility predicate. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

#define RAYMAN2_NO_PROTECTION
enum {
    HIE_C_ulActor=2, C_AlwaysObjectType=0x10000, E_EM_ModePlaying=1,
    GAM_C_DesactivateAtAll=1, GAM_C_Activable=2, GAM_C_Active=4,
    GAM_C_Always=16, GAM_C_AlwaysActive=64, GAM_C_TooFar=128,
    GAM_C_CustBitNoAnimPlayer=0x2000, GAM_C_CustBitNoMechanic=0x8000,
    GAM_C_CustBitOutOfVisibility=0x800, GAM_C_CustBitProtection=0x01000000
};
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    long otObjectFamilyType,otObjectModelType,otObjectPersonalType;
    HIE_tdstSuperObject *h_SuperObject;
    unsigned long ulCustomBits,ulSaveCustomBits;
    unsigned char ucMiscFlags,ucPlatFormType;
} Std,*MS_tdxHandleToStandardGame;
typedef struct tdstEngineObject_ {
    Std *h_StandardGame;
    int *h_Brain,*h_3dData,*h_SectInfo,*h_Dynam,*h_CollSet,*h_Cineinfo,*h_MSMagnet;
} tdstEngineObject;
struct Actor {
    unsigned long ulTypeOfLinkedObject;
    tdstEngineObject *object;
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    long lNumberOfElementsDyn;
    int superimposed,busy;
};
#define HIE_fn_hGetSuperObjectObject(p) ((p)->object)
#define HIE_fn_SO_bIsSuperimposed(p) ((p)->superimposed)
#define oso_has_interaction(p) ((p)->busy)
static struct {
    const char *szLevelName;
    int eEngineMode;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure;
static struct {
    unsigned long ulMaxNumberOfAlways;
    HIE_tdstSuperObject *d_stAlwaysSuperObject,**d_hAlwaysGenerator;
    tdstEngineObject *d_stAlwaysEngineObjectInit;
} g_stAlways;
static struct { int brain; } oso_clones[4];
static struct { void *hero; struct { void *actor; } slot[4]; } oso_native;
static HIE_tdstSuperObject *gp_stDynamicWorld;
#include "oso_inert_helpers.h"

static HIE_tdstSuperObject world,gen,children[40],*slots[40];
static tdstEngineObject backing[40],source,obj;
static Std owner,st;
static int parts[6];

static void setup(unsigned rank,int cks)
{
    HIE_tdstSuperObject *child=children+rank;
    memset(&oso_native,0,sizeof oso_native);
    memset(&g_stEngineStructure,0,sizeof g_stEngineStructure);
    g_stEngineStructure.szLevelName="learn_10";
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    gp_stDynamicWorld=&world;
    world.hFirstElementDyn=&gen;
    world.lNumberOfElementsDyn=2;
    g_stAlways.ulMaxNumberOfAlways=40;
    g_stAlways.d_stAlwaysSuperObject=children;
    g_stAlways.d_hAlwaysGenerator=slots;
    g_stAlways.d_stAlwaysEngineObjectInit=backing;
    slots[rank]=&gen;
    gen=(HIE_tdstSuperObject){HIE_C_ulActor,&source,&world,NULL,child};
    *child=(HIE_tdstSuperObject){HIE_C_ulActor,&obj,&world};
    /* Learn_10 std 0x161bd/0x16635 and 0x2951/0x2c11 after activation. */
    owner=(Std){12,cks?47:45,cks?91:89,&gen,0xa000,0xa000,0x4e};
    st=(Std){12,cks?15:14,C_AlwaysObjectType+(long)rank,child,
             cks?0xa000:0x100a000,0x100a000,0x1e};
    source=(tdstEngineObject){&owner,parts,parts+1,parts+2};
    obj=(tdstEngineObject){&st,parts+3,parts+4,parts+5};
    backing[rank]=obj;
}

#define MATCH(r) oso_inert_helper(&children[r],&obj,&slots[r])
#define REJECT(change) do { setup(3,0); change; assert(!MATCH(3)); } while (0)

static void glob(unsigned rank)
{
    setup(rank,0);
    g_stEngineStructure.szLevelName="GLob_10";
    /* #83 (0x1616d) -> ALW_Gen_PTC_BigFile (0x4915), after activation. */
    owner.otObjectFamilyType=st.otObjectFamilyType=15;
    owner.otObjectModelType=52;
    owner.otObjectPersonalType=82;
    st.otObjectModelType=19;
}

#define REJECT_GLOB(change) do { glob(35); change; assert(!MATCH(35)); } while (0)

int main(void)
{
    unsigned i;
    for (i=0;i<40;i++) {
        setup(i,0);
        assert(MATCH(i));
        setup(i,1); /* immediate reuse of same addresses; saved bit is insufficient */
        assert(!MATCH(i));
        st.ulCustomBits|=GAM_C_CustBitProtection|GAM_C_CustBitOutOfVisibility;
        st.ucMiscFlags|=GAM_C_TooFar;
        owner.ulCustomBits|=GAM_C_CustBitOutOfVisibility;
        assert(MATCH(i));
        slots[i]=NULL;
        assert(!MATCH(i));
    }

    REJECT(g_stEngineStructure.szLevelName="Learn_11");
    REJECT(g_stEngineStructure.eEngineMode=0);
    REJECT(gp_stDynamicWorld=NULL);
    REJECT(g_stAlways.ulMaxNumberOfAlways=3);
    REJECT(g_stAlways.d_stAlwaysSuperObject=NULL);
    REJECT(g_stAlways.d_stAlwaysEngineObjectInit=NULL);
    REJECT(g_stAlways.d_hAlwaysGenerator=NULL);
    REJECT(st.otObjectPersonalType=89);
    REJECT(st.otObjectPersonalType=C_AlwaysObjectType+4);
    REJECT(st.otObjectPersonalType=C_AlwaysObjectType+40);
    REJECT(backing[3].h_StandardGame=&owner);
    REJECT(obj.h_3dData=NULL);
    REJECT(obj.h_SectInfo=NULL);
    REJECT(obj.h_Brain=source.h_Brain);
    REJECT(obj.h_StandardGame=NULL);
    REJECT(children[3].object=&source);
    REJECT(st.h_SuperObject=&children[4]);
    REJECT(children[3].ulTypeOfLinkedObject=1);
    REJECT(children[3].hFatherDyn=&gen);
    REJECT(gen.hNextBrotherDyn=NULL);
    REJECT(slots[3]=&children[3]);
    REJECT(slots[3]=(HIE_tdstSuperObject *)1); /* never follow an unlinked pointer */
    REJECT(world.hFirstElementDyn=&children[3]);
    REJECT(gen.object=NULL);
    REJECT(gen.hFatherDyn=NULL);
    REJECT(owner.h_SuperObject=&children[3]);
    REJECT(source.h_StandardGame=NULL);
    REJECT(owner.otObjectPersonalType=91);
    REJECT(owner.otObjectModelType=47);
    REJECT(owner.otObjectFamilyType=11);
    REJECT(st.otObjectFamilyType=11);
    REJECT(st.otObjectModelType=15);
    REJECT(st.otObjectModelType=16);
    REJECT(st.ulCustomBits=0xa000);
    REJECT(st.ulCustomBits=GAM_C_CustBitProtection);
    REJECT(st.ulCustomBits|=0x80); /* protected collectable */
    REJECT(st.ucMiscFlags^=GAM_C_Always);
    REJECT(st.ucMiscFlags^=GAM_C_Active);
    REJECT(st.ucMiscFlags^=GAM_C_Activable);
    REJECT(st.ucMiscFlags|=GAM_C_DesactivateAtAll);
    REJECT(owner.ucMiscFlags|=GAM_C_Always);
    REJECT(owner.ucMiscFlags^=GAM_C_Active);
    REJECT(owner.ucMiscFlags^=GAM_C_AlwaysActive);
    REJECT(st.ucPlatFormType=1);
    REJECT(obj.h_CollSet=parts);
    REJECT(obj.h_Dynam=parts);
    REJECT(children[3].superimposed=1);
    REJECT(children[3].busy=1);
    REJECT(g_stEngineStructure.g_hMainActor=&children[3]);
    REJECT(oso_native.hero=&children[3]);
    for (i=0;i<4;i++) {
        REJECT(oso_native.slot[i].actor=&children[3]);
        REJECT(obj.h_Brain=backing[3].h_Brain=&oso_clones[i].brain);
    }
    setup(3,0);
    assert(!oso_inert_helper(&children[4],&obj,&slots[3]));
    assert(!oso_inert_helper(&children[3],&obj,&slots[4]));
    assert(!oso_inert_helper(&children[3],&source,&slots[3]));
    for (i=3;i<40;i++) {
        glob(i);
        assert(MATCH(i));
        st.ulCustomBits|=GAM_C_CustBitOutOfVisibility;
        owner.ulCustomBits|=GAM_C_CustBitOutOfVisibility;
        assert(MATCH(i));
        /* Reusing the same backing store for text invalidates eligibility. */
        st.otObjectFamilyType=1;
        assert(!MATCH(i));
    }
    REJECT(g_stEngineStructure.szLevelName="GLob_10");
    REJECT_GLOB(g_stEngineStructure.szLevelName="Learn_10");
    REJECT_GLOB(g_stEngineStructure.szLevelName="GLob_20");
    REJECT_GLOB(owner.otObjectFamilyType=12);
    REJECT_GLOB(owner.otObjectPersonalType=83);
    REJECT_GLOB(owner.otObjectModelType=54);
    REJECT_GLOB(owner.otObjectPersonalType=84; owner.otObjectModelType=54; st.otObjectModelType=20);
    REJECT_GLOB(st.ulCustomBits=0xa000);
    REJECT_GLOB(st.ulCustomBits|=0x80);
    REJECT_GLOB(st.otObjectModelType=15);
    REJECT_GLOB(st.ucMiscFlags^=GAM_C_Active);
    REJECT_GLOB(st.ucPlatFormType=1);
    REJECT_GLOB(obj.h_Dynam=parts);
    REJECT_GLOB(obj.h_CollSet=parts);
    REJECT_GLOB(children[35].busy=1);
    REJECT_GLOB(children[35].superimposed=1);
    REJECT_GLOB(oso_native.slot[1].actor=&children[35]);
    REJECT_GLOB(slots[35]=(HIE_tdstSuperObject *)1);
    puts("Learn_10 BigFile/CKS and GLob_10 #83 BigFile guards passed");
    return 0;
}
