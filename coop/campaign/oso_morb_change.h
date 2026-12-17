/* GameEng.c via oso_director.h. Morb_10's three DS1_Change_Map instances
 * share TWO behaviors. The suffix in a personal name is not a behavior.
 * See campaign/morb_profiles.py for the retail records and rule offsets. */
#ifndef OSO_MORB_CHANGE_H
#define OSO_MORB_CHANGE_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    int32_t selector;
    unsigned rule;
    const char *literal;
} OsoMorbProfile;

/* Validation only. Never supply a destination or write a selector. */
static const OsoMorbProfile oso_morb_profiles[]={
    {"DS1_Change_Map_I1",20,4,"morb_10$02$00"},
    {"DS1_Change_Map_I2",31,7,"morb_10$03$01"},
    {"DS1_Change_Map_I3",30,6,"morb_10$03$00"}
};

typedef struct {
    HIE_tdstSuperObject *actor,*world,*primary,*hero;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *approach,*dispatch;
    unsigned long frame,owner;
    uint64_t lease;
    long submap;
    unsigned seat,armed;
    float distance;
} OsoMorbContact;
static OsoMorbContact oso_morb_contacts[3];

/* A request is not an arrival. Basic consumes this ticket only after the
 * native link lookup and main-character move, in the same interpreter turn. */
typedef struct {
    HIE_tdstSuperObject *hero,*deck;
    unsigned long owner;
    uint64_t lease;
} OsoMorbRider;
typedef struct {
    const char *literal;
    HIE_tdstSuperObject *world,*primary,*sector;
    unsigned long frame;
    unsigned index;
    OsoMorbRider rider[3];
} OsoMorbLink;
static OsoMorbLink oso_morb_link;

static void oso_morb_reset(void)
{
    memset(oso_morb_contacts,0,sizeof oso_morb_contacts);
    oso_morb_link=(OsoMorbLink){0};
}

/* Reserve only these personal IDs on the campaign host. A malformed record
 * there must not fall through to generic controller authorization. */
static int oso_morb_index(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st;
    const char *enabled,*dir;
    if (!actor || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Morb_10") ||
        oso_seat() || !(st=oso_std(actor)) || st->otObjectPersonalType<127 ||
        st->otObjectPersonalType>129) return -1;
    enabled=getenv("OSO_CAMPAIGN");
    dir=getenv("OSO_DIR");
    return enabled && !strcmp(enabled,"1") && dir && *dir ? (int)st->otObjectPersonalType-127 : -1;
}

static int oso_morb_fields(AI_tdstDsgMem *mem,int32_t selector,const float *sample)
{
    static const unsigned offsets[]={0,4,8,20};
    static const unsigned types[]={eDsgVarType_Integer,eDsgVarType_Integer,
                                   eDsgVarType_Vector,eDsgVarType_Float};
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    float stored;
    if (!mem || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=4 || model->ulSize!=24 || !(v=model->p_stDsgVarInfo)) return 0;
    for (i=0;i<4;i++)
        if (v[i].eSaveType || v[i].eDsgVarTypeId!=types[i] ||
            v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    for (i=0;i<2;i++) {
        const char *buf=i ? mem->p_cDsgMemBuffer : mem->p_cDsgMemBufferInit;
        int32_t fields[2];
        if (!buf) return 0;
        memcpy(fields,buf,sizeof fields);
        if (fields[0]!=selector || fields[1]!=5) return 0;
    }
    if (!sample) return 1;
    memcpy(&stored,mem->p_cDsgMemBuffer+20,sizeof stored);
    return stored==*sample && stored>=0 && stored<5;
}

/* Check relocated nodes, ignoring the interpreter's mutable skip cache. */
static int oso_morb_nodes(AI_tdstComport *c,AI_tdstNodeInterpret *a,
                          AI_tdstNodeInterpret *r,const OsoMorbProfile *p)
{
#define OSO_MORB_NODE(n,t,d,v) ((n).eType==(t) && (n).ucDepth==(d) && (n).uParam.lValue==(v))
    return OSO_MORB_NODE(a[0],E_ti_Operator,1,eOperator_Affect) &&
           OSO_MORB_NODE(a[1],E_ti_DsgVarRef,2,3) &&
           OSO_MORB_NODE(a[2],E_ti_Function,2,eFunc_DistanceToPerso) &&
           OSO_MORB_NODE(a[3],E_ti_KeyWord,3,eKeyWord_MainActor) &&
           OSO_MORB_NODE(a[4],E_ti_KeyWord,1,eKeyWord_If) &&
           OSO_MORB_NODE(a[5],E_ti_Condition,2,eCond_Lesser) &&
           OSO_MORB_NODE(a[6],E_ti_DsgVarRef,3,3) &&
           OSO_MORB_NODE(a[7],E_ti_DsgVarRef,3,1) &&
           OSO_MORB_NODE(a[8],E_ti_KeyWord,1,eKeyWord_Then) &&
           OSO_MORB_NODE(a[9],E_ti_Procedure,2,eProc_ChangeMyComport) &&
           a[10].eType==E_ti_ComportRef && a[10].ucDepth==3 && a[10].uParam.pComport==c+1 &&
           a[11].eType==E_ti_EndTree && !a[11].ucDepth &&
           OSO_MORB_NODE(r[0],E_ti_KeyWord,1,eKeyWord_If) &&
           OSO_MORB_NODE(r[1],E_ti_Condition,2,eCond_Equal) &&
           OSO_MORB_NODE(r[2],E_ti_DsgVarRef,3,0) &&
           OSO_MORB_NODE(r[3],E_ti_Constant,3,p->selector) &&
           OSO_MORB_NODE(r[4],E_ti_KeyWord,1,eKeyWord_Then) &&
           OSO_MORB_NODE(r[5],E_ti_Procedure,2,eProc_ChangeMap) &&
           r[6].eType==E_ti_String && r[6].ucDepth==3 && r[6].uParam.szString &&
           !strcmp(r[6].uParam.szString,p->literal) &&
           r[7].eType==E_ti_EndTree && !r[7].ucDepth;
#undef OSO_MORB_NODE
}

/* Re-resolve the fixed controller and running script on each hook. I1's
 * comparison and I2's dispatch run synchronously in one rules-engine call. */
static int oso_morb_script(HIE_tdstSuperObject *actor,int index,void *after_distance)
{
    const OsoMorbProfile *p=oso_morb_profiles+index;
    OsoMorbContact *s=oso_morb_contacts+index;
    const char *expected,*name;
    HIE_tdstSuperObject *so,*main=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *a,*r;
    int found=0;
    obj=HIE_fn_hGetSuperObjectObject(actor);
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || ai!=g_p_stIntelligence || g_ucIsInMacro ||
        ucIsInSchedule) return after_distance ? -1 : 0;
    if (!ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport!=2 || !(c=table->p_stComport) ||
        c[0].ucNbRules!=1 || !c[0].p_stRules ||
        !(a=c[0].p_stRules[0].p_stNodeInterpret)) return 0;
    /* A different read is outside the hook, even on this controller. */
    if (after_distance && (ai->p_stCurrentComport!=c || after_distance!=a+4)) return -1;
    if (!after_distance && (ai->p_stCurrentComport!=c+1 || ai->p_stPrevComport!=c)) return 0;
    expected=getenv("OSO_EXPECT_MAP");
    if (!expected || !oso_director_map_equal(expected,"Morb_10") || !oso_director_host() ||
        !gp_stDynamicWorld || oso_collect==2 || oso_stage==OSO_ENCOUNTER_DEFEATED ||
        oso_life_wiped() || oso_reconnecting() || oso_party_paused() || oso_scene_active() ||
        oso_control_sequence() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        !main || !(st=oso_std(main)) || st->h_SuperObject!=main || st->otObjectPersonalType ||
        st->otObjectFamilyType || st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always) ||
        !main->hGlobalMatrix || !actor->hGlobalMatrix || actor->hFatherDyn!=gp_stDynamicWorld ||
        !(st=oso_std(actor)) || st->h_SuperObject!=actor || st->otObjectFamilyType!=35 ||
        st->otObjectModelType!=51 || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(name=fn_szFindPersonalTypeNameOfPersonalType(127+index)) || strcmp(name,p->name)) return 0;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        st=oso_std(so);
        if (!st || st->otObjectPersonalType!=127+index) continue;
        if (found || so!=actor) return 0;
        found=1;
    }
    if (!found || c[1].ucNbRules!=7 || !c[1].p_stRules ||
        !(r=c[1].p_stRules[p->rule-1].p_stNodeInterpret) || !oso_morb_nodes(c,a,r,p) ||
        !oso_morb_fields(mind->p_stDsgMem,p->selector,after_distance ? NULL : &s->distance)) return 0;
    if (after_distance) {
        *s=(OsoMorbContact){0};
        s->actor=actor;
        s->world=gp_stDynamicWorld;
        s->primary=main;
        s->ai=ai;
        s->approach=a;
        s->dispatch=r;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->submap=g_stEngineStructure.lSubMapNumber;
    }
    return s->actor==actor && s->world==gp_stDynamicWorld && s->primary==main &&
           s->ai==ai && s->approach==a && s->dispatch==r &&
           s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
           s->submap==g_stEngineStructure.lSubMapNumber;
}

static HIE_tdstSuperObject *oso_morb_hero(unsigned seat,unsigned live)
{
    HIE_tdstSuperObject *hero=oso_player_actor(seat);
    MS_tdxHandleToStandardGame st;
    unsigned long owner=oso_owner_id(seat-1);
    uint64_t lease=oso_actor_generation(seat);
    unsigned i;
    if (!(live&(1u<<(seat-1))) || !owner || !lease || !hero ||
        !(st=oso_std(hero)) || st->h_SuperObject!=hero || !st->ucHitPointsMax ||
        st->ucHitPoints>st->ucHitPointsMax ||
        ((hero==g_stEngineStructure.g_hMainActor)!=(seat==1)) ||
        (seat!=1 && (!(st->ucMiscFlags&GAM_C_Always) ||
                     st->otObjectPersonalType<C_AlwaysObjectType))) return NULL;
    for (i=1;i<=4;i++) if (i!=seat && (hero==oso_player_actor(i) ||
        owner==oso_owner_id(i-1) || lease==oso_actor_generation(i))) return NULL;
    return hero;
}

static float oso_morb_square(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *hero)
{
    MTH3D_tdstVector delta;
    MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix),
                        POS_fn_vGetTranslationVectorReadOnly(actor->hGlobalMatrix));
    return MTH3D_M_xSqrVector(&delta);
}

/* Function.c, DistanceToPerso only, after evaluating its argument once.
 * Return the actual nearest distance even outside the radius. Ties go to
 * the lowest occupied seat. No live body means native positive infinity. */
int oso_morb_distance(void *actor,void *origin,void *target,void *next,float *distance)
{
    int index=oso_morb_index(actor),site;
    OsoMorbContact *s;
    float best=MTH_C_InfinitPlus;
    unsigned seat,live;
    if (index<0 || !next || origin!=actor || target!=g_stEngineStructure.g_hMainActor ||
        g_ucNRule!=1) return 0;
    s=oso_morb_contacts+index;
    site=oso_morb_script(actor,index,next);
    if (site<0) return 0;
    if (!site) {
        *s=(OsoMorbContact){0};
        *distance=MTH_C_InfinitPlus;
        return 1;
    }
    live=oso_campaign_live(1)&~oso_fresh_clones();
    for (seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
        float square;
        if (!hero) continue;
        square=oso_morb_square(actor,hero);
        if (!(square>=0 && square<best)) continue;
        best=square;
        s->seat=seat;
        s->hero=hero;
    }
    *distance=s->seat ? MTH_fn_fSquareRootOpt(best) : MTH_C_InfinitPlus;
    if (best<25 && *distance>=0 && *distance<5) {
        s->distance=*distance;
        s->owner=oso_owner_id(s->seat-1);
        s->lease=oso_actor_generation(s->seat);
    } else *s=(OsoMorbContact){0};
    oso_ai_observe(actor,1,"MORB_RANGE_SEAT",(int)s->seat);
    return 1;
}

static int oso_morb_current(void *actor,int index)
{
    OsoMorbContact *s=oso_morb_contacts+index;
    unsigned seat=s->seat;
    return seat && actor==s->actor && oso_morb_script(actor,index,NULL) &&
           oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones())==s->hero &&
           oso_owner_id(seat-1)==s->owner && oso_actor_generation(seat)==s->lease &&
           oso_morb_square(actor,s->hero)<25;
}

static void oso_morb_edge(void *actor,const OsoRule *r)
{
    int index;
    OsoMorbContact *s;
    if (r->reflex || (index=oso_morb_index(actor))<0) return;
    s=oso_morb_contacts+index;
    if (!s->armed && r->actor==128+index && r->family==35 && r->model==51 &&
        r->from==1 && r->to==2 && g_ucNRule==1 && oso_morb_current(actor,index))
        s->armed=1;
    else *s=(OsoMorbContact){0};
}

/* Only ordinary #22 passengers. A scripted parent, a lock without ground,
 * or a passenger carrying another actor is not a free barrel rider. */
static HIE_tdstSuperObject *oso_morb_deck(unsigned seat,HIE_tdstSuperObject *hero)
{
    HIE_tdstSuperObject *deck=oso_live_support(seat);
    MS_tdxHandleToStandardGame st;
    DNM_tdstDynamics *dyn;
    if (!deck || deck->hFatherDyn!=gp_stDynamicWorld || !(st=oso_std(deck)) ||
        st->h_SuperObject!=deck || st->otObjectPersonalType!=21 ||
        st->otObjectFamilyType!=15 || st->otObjectModelType!=19 ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        !hero->hLocalMatrix || !GAM_fn_hGetCurrentSector(hero) || oso_has_interaction(hero) ||
        !(dyn=oso_life_dyn(hero)) || !MEC_fn_bIsBaseMechanic(dyn) ||
        DNM_M_bDynamicsIsLockPlatform(dyn) || DNM_M_bDynamicsIsPlatformCrash(dyn) ||
        !DNM_M_bDynamicsIsOnGround(dyn) || DNM_M_bDynamicsIsSwim(dyn) ||
        DNM_M_bDynamicsIsHanging(dyn)) return NULL;
    return deck;
}

static void oso_morb_pending(OsoMorbContact *s,unsigned index,const char *literal)
{
    unsigned seat,live;
    oso_morb_link=(OsoMorbLink){literal,s->world,s->primary,NULL,s->frame,index};
    if (index) return;
    /* Basic already reparents and reinitializes the fixed main actor. */
    live=oso_campaign_live(1)&~oso_fresh_clones();
    for (seat=2;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,live),*deck;
        if (hero && seat!=s->seat && (deck=oso_morb_deck(seat,hero)))
            oso_morb_link.rider[seat-2]=(OsoMorbRider){hero,deck,oso_owner_id(seat-1),
                                                     oso_actor_generation(seat)};
    }
}

static int oso_morb_same_turn(const OsoMorbLink *link)
{
    return link->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
           link->world==gp_stDynamicWorld && link->primary==g_stEngineStructure.g_hMainActor &&
           oso_director_host() && oso_director_map_equal(g_stEngineStructure.szLevelName,"Morb_10");
}

/* Validation only: #128's retail $02$00 is ~30 units above support.
 * Never supply this point as a destination or as a grounded stand. */
static int oso_morb_air_point(const MTH3D_tdstVector *point)
{
    return point && point->xX==-13594.4921875f && point->xY==5031.49609375f &&
           point->xZ==13347.072265625f;
}

int oso_morb_resolved(void *source,const char *literal,const MTH3D_tdstVector *target)
{
    OsoMorbLink *link=&oso_morb_link;
    const char *expected=link->literal;
    MTH3D_tdstVector point;
    HIE_tdstSuperObject *sector;
    link->literal=NULL;
    link->sector=NULL;
    if (!expected || expected!=literal || !target || !source || source!=link->primary ||
        !oso_morb_same_turn(link) || strcmp(literal,oso_morb_profiles[link->index].literal)) return 0;
    point=*target;
    if (!link->index && oso_morb_air_point(&point) &&
        (sector=GAM_fn_hGetCurrentSector(link->primary)) &&
        SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&point)==sector)
        link->sector=sector;
    return 1;
}

/* Sample before the ordinary P1 placement can overwrite a displaced main. */
static int oso_morb_air_arrival(const float xyz[3])
{
    OsoMorbLink *link=&oso_morb_link;
    MTH3D_tdstVector *point;
    if (!link->sector || !oso_morb_same_turn(link) ||
        g_stEngineStructure.lSubMapNumber!=0x20000 || oso_reconnecting() || oso_party_paused() ||
        oso_life_wiped() || oso_scene_active() || oso_control_sequence() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || !link->primary->hGlobalMatrix ||
        !gp_stDynamicWorld->hGlobalMatrix || link->primary->hFatherDyn!=gp_stDynamicWorld ||
        GAM_fn_hGetCurrentSector(link->primary)!=link->sector) return 0;
    point=POS_fn_p_stGetTranslationVector(link->primary->hGlobalMatrix);
    return oso_morb_air_point(point) && point->xX==xyz[0] && point->xY==xyz[1] && point->xZ==xyz[2] &&
           SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,point)==link->sector;
}

/* Director flush only, after traversal and the death update. Recheck the
 * rider, full lease and support before detaching. */
static int oso_morb_air_rider(unsigned seat,HIE_tdstSuperObject *hero,const float xyz[3])
{
    OsoMorbLink *link=&oso_morb_link;
    OsoMorbRider r;
    if (seat<2 || seat>4 || !link->sector) return 0;
    r=link->rider[seat-2];
    link->rider[seat-2]=(OsoMorbRider){0};
    if (!r.hero || hero!=r.hero ||
        oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones())!=hero ||
        oso_owner_id(seat-1)!=r.owner || oso_actor_generation(seat)!=r.lease ||
        oso_morb_deck(seat,hero)!=r.deck) return 0;
    return oso_release_rider(hero,oso_life_dyn(hero)) && oso_view_place(hero,xyz) &&
           GAM_fn_hGetCurrentSector(hero)==link->sector;
}

/* Additional veto at oso_script_exit_map, before the existing authorization
 * and online save lock. I2 can repeat: consume even a rejected proof once.
 * Only Basic.c may resolve a link, move the main body and announce arrival. */
static int oso_morb_request(void *actor,void *next,int autosave,const char *literal)
{
    int index=oso_morb_index(actor),ok,i;
    OsoMorbContact *s;
    oso_morb_link.literal=NULL;
    for (i=0;i<3;i++) if (actor && actor==oso_morb_contacts[i].actor && i!=index) {
        oso_morb_contacts[i]=(OsoMorbContact){0};
        return 0;
    }
    if (index<0) return 1;
    s=oso_morb_contacts+index;
    ok=s->armed && autosave==1 && g_ucNRule==oso_morb_profiles[index].rule &&
       oso_morb_current(actor,index) && next==s->dispatch+7 &&
       literal==s->dispatch[6].uParam.szString;
    oso_ai_observe(actor,g_ucNRule,"MORB_REQUEST_SEAT",ok ? (int)s->seat : 0);
    if (ok) oso_morb_pending(s,index,literal);
    *s=(OsoMorbContact){0};
    return ok;
}
#endif
