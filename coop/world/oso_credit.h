#ifndef OSO_CREDIT_H
#define OSO_CREDIT_H
#include "oso_credit_ledger.h"
#include "oso_fixed_alw.h"
#include "oso_cage_lums.h"
#include "oso_pickup_policy.h"
#include "oso_interaction_policy.h"
#include "AI/AI_types.h"
#include "AI/DsgMem.h"

static OsoCredit oso_credit = {0,0,-1,{0}};
static unsigned char oso_awards[65536];
static unsigned oso_award_base;
static unsigned oso_yellow_total(void) { return oso_award_base; }
static void oso_set_yellow_total(unsigned total) { if (total<=127) oso_award_base=total; }
static unsigned oso_yellow_award(unsigned long id)
{
    return id && id<=65536 ? oso_awards[id-1] : 0;
}
static void oso_set_yellow_award(unsigned long id, unsigned weight)
{
    if (id && id<=65536 && (weight==1 || weight==5)) oso_awards[id-1]=(unsigned char)weight;
}
static void oso_reset_awards(void)
{
    oso_cage_lum_reset();
    memset(oso_awards,0,sizeof oso_awards);
    oso_award_base=0;
}
static char oso_credit_level[sizeof g_stEngineStructure.szLevelName];
static void oso_credit_sync_level(void)
{
    const char *level = g_stEngineStructure.szLevelName;
    if (strncmp(oso_credit_level,level,sizeof oso_credit_level)) {
        memset(&oso_credit,0,sizeof oso_credit);
        oso_reset_awards();
        oso_credit.yellow = -1;
        memcpy(oso_credit_level,level,sizeof oso_credit_level);
    }
}
unsigned oso_lum_contacts(void) { oso_credit_sync_level(); return oso_credit.lums; }
unsigned oso_cage_contacts(void) { oso_credit_sync_level(); return oso_credit.cages; }
int oso_yellow_count(void) { oso_credit_sync_level(); return oso_credit.yellow; }
int oso_restore_credit(unsigned lums,unsigned cages,int yellow,const unsigned long *ids,unsigned n)
{
    if (oso_seat()) return 0;
    oso_credit_sync_level();
    if (!oso_credit_load(&oso_credit,lums,cages,yellow,ids,n)) return 0;
    oso_reset_awards();
    return 1;
}
void oso_apply_credit(unsigned lums,unsigned cages,int yellow)
{
    if (!oso_seat() || !oso_snapshot_tick() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !oso_credit_valid(lums,cages,yellow)) return;
    oso_credit_sync_level();
    oso_credit.lums=lums;
    oso_credit.cages=cages;
    oso_credit.yellow=yellow;
}

/* Probe only typed script integers. No object pointers are persisted. */
typedef struct {
    unsigned values[256];
    unsigned char width[256];
    unsigned char save[256];
    unsigned char boolean[256];
    unsigned char type[256];
    int basic_schema;
    int alw_schema;
} OsoCreditVars;
extern void *oso_player_actor(int seat);
static OsoCreditVars oso_before[6];
static void oso_credit_vars(HIE_tdstSuperObject *so, OsoCreditVars *out)
{
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    unsigned i;
    memset(out,0,sizeof *out);
    if (!oso_std(so)) return;
    obj = HIE_fn_hGetSuperObjectObject(so);
    if (!obj->h_Brain || !(mind = obj->h_Brain->p_stMind) || !(mem = mind->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(model = *mem->p_p_stDsgVar) ||
        !model->p_stDsgVarInfo || model->ulSize > 65536) return;
    out->basic_schema=oso_basic_shape(model->ulSize,model->ucNbDsgVar);
    out->alw_schema=oso_fixed_alw_shape(model->ulSize,model->ucNbDsgVar);
    for (i=0; i<model->ucNbDsgVar; ++i) {
        AI_tdstDsgVarInfo *v = &model->p_stDsgVarInfo[i];
        unsigned width;
        if (out->basic_schema && !oso_basic_field(i,v->ulOffsetInDsgMem,
            (unsigned)v->eDsgVarTypeId,v->eSaveType,(unsigned)v->eInitType))
            out->basic_schema=0;
        if (out->alw_schema && !oso_fixed_alw_field(i,v->ulOffsetInDsgMem,
            (unsigned)v->eDsgVarTypeId,v->eSaveType,(unsigned)v->eInitType))
            out->alw_schema=0;
        switch (v->eDsgVarTypeId) {
        case eDsgVarType_Boolean: case eDsgVarType__128To127: case eDsgVarType_0To255: width=1; break;
        case eDsgVarType__32768To32767: case eDsgVarType_0To65535: width=2; break;
        case eDsgVarType_Integer: case eDsgVarType_PositiveInteger: width=4; break;
        default: continue;
        }
        if (width > model->ulSize || v->ulOffsetInDsgMem > model->ulSize - width) continue;
        out->width[i]=(unsigned char)width;
        out->type[i]=(unsigned char)v->eDsgVarTypeId;
        out->boolean[i]=(unsigned char)(v->eDsgVarTypeId == eDsgVarType_Boolean);
        out->save[i]=(unsigned char)v->eSaveType;
        memcpy(&out->values[i],mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem,width);
    }
}
static const OsoCageProfile *oso_native_cage(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    const OsoCageProfile *profile;
    OsoCreditVars vars;
    char family[16],model[16];
    if (!s || (s->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerIsDead &&
               s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded) ||
        !oso_fixed_world_id(s->otObjectPersonalType,C_AlwaysObjectType,s->ucMiscFlags&GAM_C_Always))
        return NULL;
    profile=oso_cage_profile(g_stEngineStructure.szLevelName,(unsigned)s->otObjectPersonalType+1u);
    if (!profile || profile->reset!=(unsigned)s->eInitFlagWhenDeadOrTaken ||
        profile->family!=(unsigned)s->otObjectFamilyType ||
        profile->model!=(unsigned)s->otObjectModelType) return NULL;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (oso_collectible_model(family,model)!=2) return NULL;
    oso_credit_vars(so,&vars);
    return vars.type[0]==eDsgVarType_Integer && !vars.save[0] &&
           vars.values[0]==profile->key ? profile : NULL;
}

static HIE_tdstSuperObject *oso_credit_world(void)
{
    HIE_tdstSuperObject *so;
    if (gp_stDynamicWorld) for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame s = oso_std(so);
        char family[16], model[16];
        if (!s || s->otObjectFamilyType < 0 || s->otObjectModelType < 0) continue;
        oso_type_label(family,s->otObjectFamilyType,0);
        if (strcmp(family,"World")) continue;
        oso_type_label(model,s->otObjectModelType,1);
        if (!strcmp(model,"GlobalActorMode")) return so;
    }
    return NULL;
}
/* Revalidate the fixed actor before and after the reaction. The script's
 * collectible key is stable across both samples. No level IDs select the
 * dynamic award; the legacy total below is only a compatibility hint. */
static unsigned oso_lum_weight_for(HIE_tdstSuperObject *lum, OsoLumEvidence *sample)
{
    MS_tdxHandleToStandardGame s = oso_std(lum);
    OsoCreditVars vars;
    char family[16], model[16];
    if (!s || s->otObjectFamilyType<0 || s->otObjectModelType<0 ||
        !oso_fixed_world_id(s->otObjectPersonalType,C_AlwaysObjectType,s->ucMiscFlags & GAM_C_Always))
        return 0;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    unsigned basic = !strcmp(model,"CHR_lums_basic");
    if (strcmp(family,"Lums") || (!basic && strcmp(model,"Alw_Lums_Model")) ||
        s->eInitFlagWhenDeadOrTaken == OI_Always) return 0;
    oso_credit_vars(lum,&vars);
    if (vars.values[0]!=1 || vars.width[3]!=4 || !oso_lum_mask(vars.values[3],vars.values[4]?5:1) ||
        !vars.boolean[4] || vars.save[0] || vars.save[3] || vars.save[4]) return 0;
    if (basic) {
        /* d6 is an idle timer. Only d5 carries the basic grant loop. */
        basic=oso_basic_profile(g_stEngineStructure.szLevelName,
            (unsigned)s->otObjectPersonalType+1u,(unsigned)s->otObjectFamilyType,
            (unsigned)s->otObjectModelType,(unsigned)s->eInitFlagWhenOutOfZone,
            (unsigned)s->eInitFlagWhenDeadOrTaken,vars.basic_schema,vars.values);
        if (!basic) return 0;
    } else if (!oso_fixed_alw_profile(g_stEngineStructure.szLevelName,
        (unsigned)s->otObjectPersonalType+1u,(unsigned)s->otObjectFamilyType,
        (unsigned)s->otObjectModelType,(unsigned)s->eInitFlagWhenOutOfZone,
        (unsigned)s->eInitFlagWhenDeadOrTaken,vars.alw_schema,vars.values)) return 0;
    if (sample) {
        sample->id = (unsigned)s->otObjectPersonalType+1;
        sample->key = vars.values[3];
        sample->basic = (unsigned)basic;
        sample->bundle = vars.values[4];
        sample->granted = vars.values[basic ? 5 : 7];
    }
    return vars.values[4] ? 5u : 1u;
}
static unsigned oso_lum_weight(HIE_tdstSuperObject *lum)
{
    return oso_lum_weight_for(lum,NULL);
}

static unsigned oso_lum_key(HIE_tdstSuperObject *lum)
{
    OsoLumEvidence sample;
    return oso_lum_weight_for(lum,&sample) ? sample.key : 0;
}

static unsigned oso_lum_observation(HIE_tdstSuperObject *lum, unsigned *total,
                                     long *world_id, OsoLumEvidence *evidence)
{
    OsoCreditVars vars;
    HIE_tdstSuperObject *world;
    MS_tdxHandleToStandardGame s;
    char record[256];
    const char *level = g_stEngineStructure.szLevelName;
    int initial;
    *total = 0;
    *world_id = 0;
    if (!oso_lum_weight_for(lum,evidence)) return 256;
    world=oso_credit_world();
    s=oso_std(world);
    if (!s || s->otObjectPersonalType!=2 || (s->ucMiscFlags & GAM_C_Always)) return 256;
    oso_credit_vars(world,&vars);
    if (vars.type[43]!=eDsgVarType__128To127 || vars.save[43]!=0 || vars.values[43]>127 ||
        vars.type[45]!=eDsgVarType_0To255 || vars.save[45]!=128) return 256;
    if (evidence) evidence->ordinal = vars.values[45];
    *world_id = 3;
    snprintf(record,sizeof record,"%s:3",level);
    initial = oso_binding_index(getenv("OSO_YELLOW_RULES"),record);
    *total = initial>0 ? (unsigned)initial : 0;
    return vars.values[43];
}

static unsigned oso_native_lum_count(HIE_tdstSuperObject *lum, unsigned *total, long *world_id)
{
    OsoLumEvidence sample;
    unsigned count=oso_lum_observation(lum,total,world_id,&sample);
    const char *level=g_stEngineStructure.szLevelName;
    /* Old saves recorded a configured cap, not the measured entry value. */
    if (count<=255 && (!_stricmp(level,"Water_10") ||
        (!_stricmp(level,"Nave_10") && sample.id==169) || oso_yellow_weight(level,sample.id)==5))
        *total=50;
    return count;
}

extern int oso_world_cell_value(unsigned index,unsigned *value);
static int oso_read_lum_bits(unsigned key,unsigned weight,OsoLumBits *bits)
{
    unsigned index=(key-1)/32;
    bits->next=0;
    return oso_lum_mask(key,weight) && oso_world_cell_value(index,&bits->word) &&
           (!oso_lum_next_mask(key,weight) || oso_world_cell_value(index+1,&bits->next));
}

static void oso_credit_trace(HIE_tdstSuperObject *so,FILE *out)
{
    HIE_tdstSuperObject *actors[6];
    int i,j;
    /* Preserve legacy trace indices 0=object, 1=P1, 2=P2, 3=world. */
    actors[0]=so; actors[1]=(HIE_tdstSuperObject *)oso_player_actor(1);
    actors[2]=(HIE_tdstSuperObject *)oso_player_actor(2); actors[3]=oso_credit_world();
    actors[4]=(HIE_tdstSuperObject *)oso_player_actor(3);
    actors[5]=(HIE_tdstSuperObject *)oso_player_actor(4);
    for(i=0;i<6;i++) {
        OsoCreditVars now;
        OsoCreditVars *old=&oso_before[i];
        if (!out) { oso_credit_vars(actors[i],old); continue; }
        oso_credit_vars(actors[i],&now);
        if (i==0 || i==3)
            fprintf(out,"TYPES %d %u %u %u %u %u\n",i,old->type[0],old->type[4],
                    old->type[7],old->type[43],old->type[45]);
        for(j=0;j<256;j++) if (old->width[j] && (i==0 || old->values[j]!=now.values[j]))
            fprintf(out,"VAR %d %d %u %u %u %u\n",i,j,old->width[j],old->save[j],
                    old->values[j],now.values[j]);
    }
}
#endif
