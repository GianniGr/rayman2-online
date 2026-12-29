#ifndef OSO_CHECKPOINT_STATE_H
#define OSO_CHECKPOINT_STATE_H
#include <stdint.h>
#include <stddef.h>
#include <windows.h>
#include "oso_flags.h"
#include "oso_health_transfer.h"
#define OSO_HAS_CHECKPOINT_HEALTH 1

/* OSC1 is a Windows little-endian session file. Only scalar fields and stable
 * object identifiers may cross a server restart. Never serialize actor memory. */
#define OSO_SAVED_MAX 512
typedef struct {
    char magic[4], level[32];
    uint32_t key, lums, cages;
    int32_t yellow;
    uint32_t count;
} OsoSavedHeader;
typedef struct { uint32_t id, family, model; } OsoSavedItem;
#define OSO_SCALAR_MAX 8192
typedef struct {
    uint16_t flags;
    uint8_t memory, bit, bytes[8];
} OsoScalar;
typedef struct { uint32_t id, family, model; uint16_t hp, max_hp; } OsoSavedEnemy;
typedef char OsoEnemyLayout[sizeof(OsoSavedEnemy)==16 ? 1 : -1];
/* OSC4 binds a registered scalar ordinal to a fixed actor and DSG field.
 * The ordinal refers to the scalar array in this record, never an address. */
#define OSO_BIND_MAX 2048
#define OSO_REMOVED 256u
typedef struct {
    uint32_t id, family, model;
    uint16_t index, width;
    uint32_t type, ordinal;
} OsoSavedBinding;
typedef char OsoBindingLayout[sizeof(OsoSavedBinding)==24 ? 1 : -1];
/* The engine registers even one-byte designer fields as SAI_eTypeXX.
 * A typed identity is required before considering any such registration. */
typedef struct {
    uint32_t id, family, model;
    uint16_t index, width;
    uint32_t type;
    uint16_t flags;
    uint8_t memory, element, value[4]; /* zero for a scalar, one-based array cell otherwise */
} OsoScriptField;
typedef char OsoScriptLayout[sizeof(OsoScriptField)==28 ? 1 : -1];
typedef struct { unsigned char *live, *table; void *switch_actor; } OsoScriptTarget;
typedef struct {
    OsoSavedHeader h;
    OsoSavedItem items[OSO_SAVED_MAX];
    uint32_t n;
    OsoScalar scalar[OSO_SCALAR_MAX];
    uint32_t enemies;
    OsoSavedEnemy enemy[OSO_SAVED_MAX];
    uint32_t bindings;
    OsoSavedBinding binding[OSO_BIND_MAX];
    uint32_t scripts;
    OsoScriptField script[OSO_BIND_MAX];
    /* OSC7/8 and OSL2 add one award byte per saved item, in item order. */
    uint8_t awards[OSO_SAVED_MAX];
    /* OSC6 added the verified yellow counter. This marker is checked
     * against fixed local metadata and is never used as an address/index. */
    uint8_t yellow_counter[4];
    uint8_t health[OSO_HEALTH_BYTES];
} OsoSaved;
static int oso_generated_snapshot(const OsoSaved *data);
typedef char OsoScalarLayout[sizeof(OsoScalar)==12 ? 1 : -1];
typedef char OsoSavedLayout[(sizeof(OsoSavedHeader)==56 && sizeof(OsoSavedItem)==12) ? 1 : -1];

static int oso_saved_osc8(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSC8",4);
}
static int oso_saved_awards(const OsoSaved *data)
{
    return oso_saved_osc8(data) || !memcmp(data->h.magic,"OSC7",4) || !memcmp(data->h.magic,"OSL2",4);
}
static int oso_saved_revisit(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSL1",4) || !memcmp(data->h.magic,"OSL2",4);
}
static int oso_saved_v5(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSC5",4) || !memcmp(data->h.magic,"OSC6",4) ||
           !memcmp(data->h.magic,"OSC7",4) || oso_saved_osc8(data);
}
static int oso_saved_v4(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSC4",4) || oso_saved_v5(data);
}
static int oso_saved_health(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSP3",4);
}
static int oso_saved_player_world(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSP2",4) || oso_saved_health(data);
}
static int oso_saved_player(const OsoSaved *data)
{
    return !memcmp(data->h.magic,"OSP1",4) || oso_saved_player_world(data);
}
static uint32_t oso_saved_hash(const OsoSaved *data)
{
    const unsigned char *p = (const unsigned char *)data;
    size_t i, n = sizeof data->h + data->h.count * sizeof data->items[0];
    uint32_t hash = 2166136261u;
    for (i=0;i<n;++i) hash = (hash ^ p[i]) * 16777619u;
    if (memcmp(data->h.magic,"OSC1",4) && !oso_saved_revisit(data)) {
        p = (const unsigned char *)data + offsetof(OsoSaved,n);
        n = 4 + data->n * sizeof(OsoScalar);
        for (i=0;i<n;++i) hash = (hash ^ p[i]) * 16777619u;
    }
    if (!memcmp(data->h.magic,"OSC3",4) || oso_saved_v4(data)) {
        p = (const unsigned char *)data + offsetof(OsoSaved,enemies);
        n = 4 + data->enemies * sizeof(OsoSavedEnemy);
        for (i=0;i<n;++i) hash = (hash ^ p[i]) * 16777619u;
    }
    if (oso_saved_v4(data)) {
        p = (const unsigned char *)data + offsetof(OsoSaved,bindings);
        n = 4 + data->bindings * sizeof(OsoSavedBinding);
        for (i=0;i<n;++i) hash = (hash ^ p[i]) * 16777619u;
    }
    if (oso_saved_v5(data) || oso_saved_player_world(data)) {
        p = (const unsigned char *)data + offsetof(OsoSaved,scripts);
        n = 4 + data->scripts * sizeof(OsoScriptField);
        for (i=0;i<n;++i) hash = (hash ^ p[i]) * 16777619u;
    }
    if (oso_saved_awards(data))
        for (i=0;i<data->h.count;++i) hash=(hash^data->awards[i])*16777619u;
    if (oso_saved_awards(data) || !memcmp(data->h.magic,"OSC6",4))
        for (i=0;i<4;++i) hash=(hash^data->yellow_counter[i])*16777619u;
    if (oso_saved_osc8(data) || oso_saved_health(data))
        for (i=0;i<sizeof data->health;++i) hash=(hash^data->health[i])*16777619u;
    return hash;
}
static int oso_write_awards(FILE *file, const OsoSaved *data)
{
    return !oso_saved_awards(data) ||
        (fwrite(data->awards,1,data->h.count,file)==data->h.count &&
         fwrite(data->yellow_counter,4,1,file)==1);
}
static int oso_read_awards(FILE *file, OsoSaved *data)
{
    if (oso_saved_awards(data) && fread(data->awards,1,data->h.count,file)!=data->h.count)
        return 0;
    return (!oso_saved_awards(data) && memcmp(data->h.magic,"OSC6",4)) ||
        fread(data->yellow_counter,4,1,file)==1;
}

/* Collect only damaged, fixed allowlisted enemies. Resolve the whole set
 * before restoring any credit, scalar or health value. */
#if defined(OSO_CHECKPOINT_H) && defined(RAYMAN2_REGRESS)
#include "oso_scale_types.h"
#define OSO_CP_ENEMY 1
#endif
static int oso_saved_enemies(OsoSaved *data, MS_tdxHandleToStandardGame *resolved,
                             tdstEngineObject **removed)
{
#ifdef OSO_CP_ENEMY
    HIE_tdstSuperObject *roots[2], *so;
    unsigned pass,i;
    roots[0]=gp_stDynamicWorld;
    roots[1]=gp_stInactiveDynamicWorld;
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            char family[16], model[16];
            unsigned id, kind;
            OsoSavedEnemy *r;
            if (!s || s->otObjectPersonalType<0 || s->otObjectPersonalType>=65536 ||
                s->otObjectPersonalType>=C_AlwaysObjectType || s->otObjectFamilyType<0 ||
                s->otObjectModelType<0 || (s->ucMiscFlags&GAM_C_Always) ||
                !s->ucHitPointsMax || oso_life_slot(so) || HIE_fn_SO_bIsSuperimposed(so)) continue;
            id=(unsigned)s->otObjectPersonalType+1;
            for (i=0;i<data->enemies && data->enemy[i].id!=id;++i) {}
            if (resolved && i==data->enemies) continue;
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            kind=oso_scale_type(g_stEngineStructure.szLevelName,s->otObjectPersonalType,
                                family,model);
            if (!kind) continue;
            if (!resolved && s->ucHitPoints>=s->ucHitPointsMax) continue;
            if (i>=OSO_SAVED_MAX) return 0;
            r=&data->enemy[i];
            if (resolved) {
                if (resolved[i] || r->family!=(uint32_t)s->otObjectFamilyType ||
                    r->model!=(uint32_t)s->otObjectModelType ||
                    r->hp>=(r->max_hp & 255u) || r->max_hp>511) return 0;
                /* Partial boss health without a script cursor can skip an
                 * entire phase. Accept only a permanent, completed removal. */
                if (kind==2 && !(r->max_hp & OSO_REMOVED)) return 0;
                if (r->max_hp & OSO_REMOVED) {
                    if (!oso_saved_v4(data) || r->hp ||
                        s->eInitFlagWhenDeadOrTaken==OI_Always) return 0;
                    removed[i]=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
                    if (!removed[i] || !removed[i]->h_3dData ||
                        removed[i]->h_StandardGame!=s) return 0;
                }
                resolved[i]=s;
            } else {
                if (i!=data->enemies) return 0;
                r->id=id;
                r->family=s->otObjectFamilyType;
                r->model=s->otObjectModelType;
                r->hp=s->ucHitPoints;
                r->max_hp=s->ucHitPointsMax;
                if (!r->hp && (s->ucMiscFlags&GAM_C_DesactivateAtAll) &&
                    !(s->ucMiscFlags&GAM_C_Active) && s->eInitFlagWhenDeadOrTaken!=OI_Always) {
                    r->max_hp |= OSO_REMOVED;
                    memcpy(data->h.magic,"OSC4",4);
                }
                if (kind==2 && !(r->max_hp & OSO_REMOVED)) return 0;
                ++data->enemies;
            }
        }
    }
    if (resolved) for (i=0;i<data->enemies;++i) if (!resolved[i]) return 0;
    return 1;
#else
    (void)resolved;
    (void)removed;
    return !data->enemies;
#endif
}

/* Preserve the native save table order. Resolve only engine-registered
 * scalar slots. Skip arrays and pointer entries entirely. */
static int oso_scalar_pass(OsoSaved *data, int mode,
                           MS_tdxHandleToStandardGame fixed, const OsoHealth *hp)
{
#ifdef SAI_eAllSaveMask
    SAI_tdxHandleToListEntry e;
    unsigned n = 0,seen=0;
    for (e = SAI_g_stInternalStructure.p_stFirstEntry; e; e=e->p_stNextEntry) {
        OsoScalar *r;
        unsigned width, bit = 0, i, mask = 255;
        unsigned char *table = (unsigned char *)&e->uData;
        unsigned char *live = (unsigned char *)e->p_vDataPointer;
        unsigned init = 0;
        if (!(e->eFlags & SAI_eAllSaveMask)) continue;
        if (oso_saved_player(data) &&
            (e->ucMemoryLevel != 0 || !(e->eFlags & SAI_ePlayerSaveMask) ||
             (e->eFlags & SAI_eLevelSaveMask))) continue;
        switch (e->eFlags & SAI_C_TypesFlags) {
        case SAI_eType1:
            bit = e->uData.stBooleanData.ucBitPosition;
            if (bit > 7) return 0;
            table = &e->uData.stBooleanData.ucCharData;
            mask = 1u << bit;
            width = 1;
            break;
        case SAI_eType8: width = 1; break;
        case SAI_eType16: width = 2; break;
        case SAI_eType32: width = 4; break;
        case SAI_eType64: width = 8; break;
        default: continue;
        }
        if (n >= OSO_SCALAR_MAX || !live || (mode && n >= data->n)) return 0;
        r = &data->scalar[n++];
        if (!mode) {
            r->flags = e->eFlags;
            r->memory = e->ucMemoryLevel;
            r->bit = (uint8_t)bit;
            memcpy(r->bytes,(e->eFlags & (SAI_ePlayerSaveTableValue |
                   SAI_eLevelSaveTableValue)) ? table : live,width);
            r->bytes[0] &= (uint8_t)mask;
        } else {
            if (r->flags != e->eFlags || r->memory != e->ucMemoryLevel ||
                r->bit != bit || (r->bytes[0] & ~mask)) return 0;
            for (i=width;i<8;++i) if (r->bytes[i]) return 0;
            if (fixed) {
                /* Same scalar walk as the writer. An unrelated 0x1084
                 * registration may occur anywhere in the list. */
                unsigned field=live==(void *)&fixed->ucHitPoints ? 1u :
                    live==(void *)&fixed->ucHitPointsMax ? 2u :
                    live==(void *)&fixed->ucHitPointsMaxMax ? 4u : 0u;
                if (field) {
                    if ((seen & field) || r->flags!=0x1084 || r->memory!=1 ||
                        (mode==1 && r->bytes[0]!=(field==1 ? hp->h : field==2 ? hp->c : hp->l)))
                        return 0;
                    seen|=field;
                    continue; /* Only the health plan writes these three. */
                }
            }
            if (mode != 2) continue;
            memcpy(table,r->bytes,width);
            if (e->eFlags & SAI_ePlayerSaveMask) init |= SAI_eInitWhenPlayerGameSavedLoaded;
            if (e->eFlags & SAI_eLevelSaveMask) init |= SAI_eInitWhenLevelGameSavedLoaded;
            if (e->eFlags & init) {
                if (mask != 255) *live = (unsigned char)((*live & ~mask) | r->bytes[0]);
                else memcpy(live,r->bytes,width);
            }
        }
    }
    if (!mode) data->n = n;
    return data->n == n && (!fixed || seen==7);
#else
    (void)mode; (void)hp;
    return !fixed && data->n == 0;
#endif
}

static int oso_saved_scalars(OsoSaved *data,int mode)
{
    return oso_scalar_pass(data,mode,NULL,NULL);
}

#define OSO_HAS_ENTRY 1
#ifdef OSO_CREDIT_H
/* Water_10 and Morb_00 export this exact schema in their native OSP2
 * transfers. Re-resolve the live model and save registrations on every
 * call. No pointers survive a scene, wipe, disconnect or level change. */
static const unsigned char oso_flag_width[OSO_FLAG_COUNT]={4,1,1,1,1,1,4};
static const unsigned char oso_flag_index[OSO_FLAG_COUNT]={6,20,45,46,49,50,67};
static const unsigned char oso_flag_kind[OSO_FLAG_COUNT]={5,0,2,2,0,0,5};
/* Only a host that has resolved all live registrations on this map
 * expects the complete schema on its later checkpoint and departure.
 * The campaign launcher starts a fresh process for every visit. */
static char oso_observed_world[16];
static int oso_world_required(void)
{
    return *oso_observed_world && !_stricmp(oso_observed_world,g_stEngineStructure.szLevelName);
}
static int oso_flag_addresses(unsigned char **addr, int departure)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame s;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    SAI_tdxHandleToListEntry e;
    unsigned i,j,seen=0;
    /* Only the host's read-only exit capture runs in ModeChangeLevel.
     * Network writes and entry application still require ModePlaying. */
    if ((g_stEngineStructure.eEngineMode!=E_EM_ModePlaying &&
         !(departure && !oso_seat() && g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel)) ||
        !(so=oso_credit_world()) || !(s=oso_std(so)) || s->otObjectPersonalType!=2 ||
        (s->ucMiscFlags&GAM_C_Always) || HIE_fn_SO_bIsSuperimposed(so)) return 0;
    obj=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        !model->p_stDsgVarInfo || model->ucNbDsgVar<=67 || model->ulSize>65536) return 0;
    for (i=0;i<OSO_FLAG_COUNT;++i) {
        AI_tdstDsgVarInfo *v=&model->p_stDsgVarInfo[oso_flag_index[i]];
        if (v->eSaveType!=SAI_ePlayerSaveCurrentValue || v->eDsgVarTypeId!=oso_flag_kind[i] ||
            model->ulSize<oso_flag_width[i] ||
            v->ulOffsetInDsgMem>model->ulSize-oso_flag_width[i]) return 0;
        addr[i]=(unsigned char *)mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem;
        for (j=0;j<i;++j)
            if (addr[i]<addr[j]+oso_flag_width[j] && addr[j]<addr[i]+oso_flag_width[i]) return 0;
    }
    for (e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
        if (e->eFlags!=(SAI_eTypeXX|SAI_ePlayerSaveCurrentValue|SAI_eInitWhenPlayerGameSavedLoaded)
            || e->ucMemoryLevel!=1) continue;
        for (i=0;i<OSO_FLAG_COUNT;++i) if (e->p_vDataPointer==addr[i]) {
            if (seen & (1u<<i) || !e->uData.stArrayData.p_ucPointer ||
                e->uData.stArrayData.ulArraySize!=oso_flag_width[i]) return 0;
            seen|=1u<<i;
        }
    }
    return seen==(1u<<OSO_FLAG_COUNT)-1;
}

/* AI_fn_vInsertDsgVarInSAI registers IntegerArray cells individually.
 * The serialized ordinal identifies a verified designer element, never a
 * memory offset. These are the only 45 array cells supported. */
static int oso_world_cells(SAI_tdxHandleToListEntry *cells, int departure)
{
    unsigned char *fields[OSO_FLAG_COUNT];
    HIE_tdstSuperObject *so;
    tdstEngineObject *obj;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    tdstArray *array;
    unsigned i,found=0;
    size_t bytes=offsetof(tdstArray,d_ArrayElement)+OSO_WORLD_CELLS*sizeof(array->d_ArrayElement[0]);
    SAI_tdxHandleToListEntry e;
    if (!oso_flag_addresses(fields,departure) || !(so=oso_credit_world())) return 0;
    obj=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
    mem=obj->h_Brain->p_stMind->p_stDsgMem;
    model=*mem->p_p_stDsgVar;
    v=&model->p_stDsgVarInfo[42];
    if (v->eDsgVarTypeId!=eDsgVarType_IntegerArray || v->eSaveType!=SAI_ePlayerSaveCurrentValue ||
        model->ulSize<bytes || v->ulOffsetInDsgMem>model->ulSize-bytes) return 0;
    array=(tdstArray *)(mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem);
    if (M_ARRAY_TYPE(array)!=eDsgVarType_Integer || M_ARRAY_SIZE(array)!=OSO_WORLD_CELLS)
        return 0;
    for (i=0;i<OSO_FLAG_COUNT;++i)
        if (fields[i]<(unsigned char *)array+bytes &&
            (unsigned char *)array<fields[i]+oso_flag_width[i]) return 0;
    memset(cells,0,OSO_WORLD_CELLS*sizeof *cells);
    for (e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
        if (e->eFlags!=(SAI_eTypeXX|SAI_ePlayerSaveCurrentValue|SAI_eInitWhenPlayerGameSavedLoaded)
            || e->ucMemoryLevel!=1) continue;
        for (i=0;i<OSO_WORLD_CELLS;++i) if (e->p_vDataPointer==M_ARRAY_ELEMENT(array,i)) {
            if (cells[i] || !e->uData.stArrayData.p_ucPointer || e->uData.stArrayData.ulArraySize!=4)
                return 0;
            cells[i]=e;
            ++found;
        }
    }
    return found==OSO_WORLD_CELLS;
}

static void oso_emit_cells(FILE *out, unsigned long tick, SAI_tdxHandleToListEntry *cells)
{
    unsigned i;
    OsoCellFrame frame={0};
    frame.tick=tick;
    for (i=0;i<OSO_WORLD_CELLS;++i) memcpy(&frame.value[i],cells[i]->p_vDataPointer,4);
    oso_cells_write(out,&frame);
}

/* Read an observed collectible bit for host-only credit diagnostics. */
int oso_world_cell_value(unsigned index,unsigned *value)
{
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    if (oso_seat() || !value || index>=OSO_WORLD_CELLS || !oso_world_cells(cells,0))
        return 0;
    memcpy(value,cells[index]->p_vDataPointer,4);
    return 1;
}

/* Keep the reward script and the generated pickup intact. Only restore
 * the host's live ordinal when the registered bit and increment agree. */
int oso_restore_cage_ordinal(unsigned key,unsigned old)
{
    unsigned char *fields[OSO_FLAG_COUNT];
    unsigned word,mask=oso_lum_mask(key,1);
    if (oso_seat() || old>255u || !mask ||
        !oso_world_cell_value((key-1u)/32u,&word) || !(word&mask) ||
        !oso_flag_addresses(fields,0) || oso_flag_index[3]!=46 || oso_flag_width[3]!=1 ||
        *fields[3]!=((old+1u)&255u)) return 0;
    *fields[3]=(unsigned char)old;
    return 1;
}

void oso_publish_cells(FILE *out,unsigned long tick)
{
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    if (!oso_seat() && out && tick && oso_world_cells(cells,0)) {
        const char *level=g_stEngineStructure.szLevelName;
        if (!oso_world_required() && *level && strlen(level)<sizeof oso_observed_world)
            strcpy(oso_observed_world,level);
        oso_emit_cells(out,tick,cells);
    }
}

void oso_apply_cells(const char *level, const OsoCellFrame *frame)
{
    static unsigned long logged;
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    unsigned i;
    if (!oso_seat() || !level || _stricmp(level,g_stEngineStructure.szLevelName) ||
        !frame || !frame->tick || !oso_world_cells(cells,0)) {
#if defined(OSO_CONTACT_GUEST) && defined(OSO_PICKUPS_H)
        oso_cage_view.interrupted|=(oso_cage_view.stamp.tick==oso_snapshot_tick() ? 2 : 1);
#endif
#if defined(OSO_PICKUPS_H) && defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
        /* There will be no oso_guest_owned callback on a rejected application. */
        oso_lum_audio.stamp.tick=0;
#endif
        return;
    }
    for (i=0;i<OSO_WORLD_CELLS;++i) memcpy(cells[i]->p_vDataPointer,&frame->value[i],4);
#ifdef OSO_PICKUPS_H
    oso_guest_owned(level,frame->tick,frame->value);
#endif
    if (logged!=frame->tick && getenv("R2_REGRESS_OUT") && getenv("OSO_CLIENT_CELLS_LOG")) {
        FILE *out=fopen(getenv("OSO_CLIENT_CELLS_LOG"),"ab");
        if (out) {
            oso_emit_cells(out,frame->tick,cells);
            fclose(out);
            logged=frame->tick;
        }
    }
}

#ifdef OSO_CONTACT_GUEST
int oso_guest_progress_ready(const char *level)
{
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    /* World cell resolution includes ModePlaying, all seven flag fields
     * and the exact per-word registrations. Retain no engine addresses. */
    if (oso_seat() && level && !_stricmp(level,g_stEngineStructure.szLevelName) &&
        oso_world_cells(cells,0)) return 1;
    oso_apply_cells(level,NULL); /* existing rejection clears the Lum audio stamp */
    return 0;
}
#endif

void oso_publish_flags(FILE *out,unsigned long tick)
{
    unsigned char *addr[OSO_FLAG_COUNT];
    OsoFlagFrame frame={0};
    unsigned i;
    if (oso_seat() || !out || !tick || !oso_flag_addresses(addr,0)) return;
    frame.tick=tick;
    for (i=0;i<OSO_FLAG_COUNT;++i)
        memcpy(&frame.value[i],addr[i],oso_flag_width[i]);
    if (oso_flags_valid(&frame)) oso_flags_write(out,&frame);
}

void oso_apply_flags(const char *level, const OsoFlagFrame *frame)
{
    static unsigned long logged;
    unsigned char *addr[OSO_FLAG_COUNT];
    unsigned i;
    if (!oso_seat() || !level || _stricmp(level,g_stEngineStructure.szLevelName) ||
        !oso_flags_valid(frame) || !oso_flag_addresses(addr,0)) return;
    /* Update only the guest's current runtime values. Never alter the
     * guest save table or stage a host checkpoint from the network. */
    for (i=0;i<OSO_FLAG_COUNT;++i)
        memcpy(addr[i],&frame->value[i],oso_flag_width[i]);
    if (logged!=frame->tick && getenv("R2_REGRESS_OUT") && getenv("OSO_CLIENT_FLAGS_LOG")) {
        FILE *out=fopen(getenv("OSO_CLIENT_FLAGS_LOG"),"ab");
        if (out) {
            OsoFlagFrame readback={0};
            readback.tick=frame->tick;
            for (i=0;i<OSO_FLAG_COUNT;++i)
                memcpy(&readback.value[i],addr[i],oso_flag_width[i]);
            oso_flags_write(out,&readback);
            fclose(out);
            logged=frame->tick;
        }
    }
}
#endif

static void oso_apply_scripts(const OsoSaved *data, OsoScriptTarget *targets,const uint32_t *charge)
{
    unsigned j;
    for (j=0;j<data->scripts;++j) {
        const OsoScriptField *field=&data->script[j];
        const void *value=field->value;
        if (charge && field->id==3 && field->index==42 && field->element==31 &&
            field->width==4 && field->type==21 && field->flags==0x5084 && field->memory==1)
            value=charge;
        /* A reviewed local switch has no SAI entry. Its model and live
         * Boolean were resolved alongside the native registrations. */
        if (targets[j].table) memcpy(targets[j].table,value,field->width);
        memcpy(targets[j].live,value,field->width);
#ifdef OSO_CP_ENEMY
        if (targets[j].switch_actor) {
            extern void oso_cp_switch_restored(void *,unsigned);
            oso_cp_switch_restored(targets[j].switch_actor,field->index);
        }
#endif
    }
}
#ifdef OSO_CP_ENEMY
extern int oso_cp_switch_allowed(void *, unsigned);
extern int oso_cp_switch_bound(void *);
static int oso_saved_script(OsoSaved *data, OsoScriptTarget *targets,
                            OsoScriptField *field, SAI_tdxHandleToListEntry e, void *switch_actor)
{
    unsigned j,i;
    unsigned char *live=(unsigned char *)e->p_vDataPointer;
    unsigned char *table=e->uData.stArrayData.p_ucPointer;
    if (!live || !table || e->uData.stArrayData.ulArraySize!=field->width ||
        e->ucMemoryLevel>1) return 0;
    field->flags=e->eFlags;
    field->memory=e->ucMemoryLevel;
    /* Match the host and guest FLAGS contract. A corrupt Boolean must
     * not make every subsequent progress frame unpublishable. */
    if (field->id==3 && field->type==eDsgVarType_Boolean &&
        (field->index==20 || field->index==49 || field->index==50) &&
        field->flags==0x5084 && field->memory==1 && field->width==1) {
        if (!targets && *live>1) return 0;
        if (targets) for (i=0;i<data->scripts;++i)
            if (data->script[i].id==3 && data->script[i].index==field->index &&
                data->script[i].value[0]>1) return 0;
    }
    for (j=0;j<data->scripts;++j)
        if (data->script[j].id==field->id && data->script[j].index==field->index &&
            data->script[j].element==field->element) break;
    if (!targets) {
        if (j!=data->scripts || j>=OSO_BIND_MAX) return 0;
        if (switch_actor && (field->width!=1 || *live>1)) return 0;
        memcpy(field->value,live,field->width);
        data->script[data->scripts++]=*field;
    } else if (j<data->scripts) {
        const OsoScriptField *saved=&data->script[j];
        if (targets[j].live || memcmp(saved,field,offsetof(OsoScriptField,value))) return 0;
        if (switch_actor && (field->width!=1 || saved->value[0]>1)) return 0;
        for (i=field->width;i<4;++i) if (saved->value[i]) return 0;
        targets[j].live=live;
        targets[j].table=table;
        targets[j].switch_actor=switch_actor;
    }
    return 1;
}
static int oso_save_cells(OsoSaved *data, OsoScriptTarget *targets, MS_tdxHandleToStandardGame s)
{
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    OsoScriptField field={0};
    unsigned i,n=0;
    if (targets) {
        for (i=0;i<data->scripts;++i) if (data->script[i].element) ++n;
        if (!n) return 1; /* legacy checkpoint */
        if (n!=OSO_WORLD_CELLS) return 0;
    }
    if (!oso_world_cells(cells,!targets && oso_saved_player(data))) return 0;
    field.id=3;
    if (!oso_saved_player(data)) {
        field.family=s->otObjectFamilyType;
        field.model=s->otObjectModelType;
    }
    field.index=42;
    field.type=eDsgVarType_IntegerArray;
    field.width=4;
    for (i=0;i<OSO_WORLD_CELLS;++i) {
        field.element=(uint8_t)(i+1);
        if (!oso_saved_script(data,targets,&field,cells[i],NULL)) return 0;
    }
    return 1;
}
/* Morb_20 has no native save registration for the first switch. A zero
 * registration tag is reserved for this exact, activated, level-local
 * Boolean. Store neither AIUser1 nor a door/fan script cursor. Legacy
 * records lack this field and must leave the switch alone. */
static int oso_saved_linked_switch(OsoSaved *data,OsoScriptTarget *targets,
                                   HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,
                                   AI_tdstDsgVar *model,AI_tdstDsgMem *mem)
{
    const OsoScriptField active={28,20,22,6,1,eDsgVarType_Boolean,0,0,0,{1,0,0,0}};
    AI_tdstDsgVarInfo *v;
    unsigned char *live;
    unsigned j;
    if (oso_saved_player(data) || st->otObjectPersonalType!=27 ||
        st->otObjectFamilyType!=20 || st->otObjectModelType!=22 ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20") ||
        !oso_linked_button(so,6) || !oso_cp_switch_allowed(so,6)) return 1;
    if (model->ucNbDsgVar<=6) return 0;
    v=&model->p_stDsgVarInfo[6];
    if (v->eSaveType & SAI_eAllSaveMask) return 1; /* native path */
    if (v->eDsgVarTypeId!=eDsgVarType_Boolean || v->ulOffsetInDsgMem>=model->ulSize)
        return 0;
    live=(unsigned char *)mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem;
    for (j=0;j<data->scripts;j++)
        if (data->script[j].id==active.id && data->script[j].index==active.index) break;
    if (!targets) {
        int value=oso_switch_report(*live,fn_ulStandardGameGetCustomBits(st),GAM_C_CustBitAIUser1);
        if (j!=data->scripts || value<0) return 0;
        if (!value) return 1;
        if (j>=OSO_BIND_MAX) return 0;
        data->script[data->scripts++]=active;
    } else if (j<data->scripts) {
        if (targets[j].live || *live>1 || memcmp(&data->script[j],&active,sizeof active)) return 0;
        targets[j].live=live;
        targets[j].switch_actor=so;
    }
    return 1;
}

#ifdef OSO_CREDIT_H
static int oso_world_shape(const OsoSaved *data,unsigned expected_cells)
{
    unsigned i,j,seen=0,cells=0;
    for (i=0;i<data->scripts;++i) {
        const OsoScriptField *field=&data->script[i];
        if (field->id!=3 || field->memory!=1 || field->flags!=0x5084) continue;
        if (field->index==42 && field->type==eDsgVarType_IntegerArray && field->element)
            ++cells;
        for (j=0;j<OSO_FLAG_COUNT;++j)
            if (field->index==oso_flag_index[j] && field->type==oso_flag_kind[j] &&
                field->width==oso_flag_width[j]) seen|=1u<<j;
    }
    return seen==(1u<<OSO_FLAG_COUNT)-1 && cells==expected_cells;
}

static int oso_captured_world(const OsoSaved *data)
{
    return oso_world_shape(data,OSO_WORLD_CELLS);
}
#endif

/* Resolve all native registrations and the reviewed switch before
 * applying credit, health, script or interaction state. */
static int oso_saved_bindings(OsoSaved *data, unsigned char **dest, OsoScriptTarget *targets)
{
    HIE_tdstSuperObject *roots[2], *so;
    unsigned pass,i,j;
    roots[0]=gp_stDynamicWorld;
    roots[1]=gp_stInactiveDynamicWorld;
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            tdstEngineObject *obj;
            AI_tdstMind *mind;
            AI_tdstDsgMem *mem;
            AI_tdstDsgVar *model;
            OsoCreditVars vars;
            char family[16], label[16];
            unsigned id, known;
            if (!s || s->otObjectPersonalType<0 || s->otObjectPersonalType>=65536 ||
                s->otObjectPersonalType>=C_AlwaysObjectType || s->otObjectFamilyType<0 ||
                s->otObjectModelType<0 || (s->ucMiscFlags&GAM_C_Always) ||
                oso_life_slot(so) || HIE_fn_SO_bIsSuperimposed(so)) continue;
            obj=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
                !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
                !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
                !model->p_stDsgVarInfo || model->ulSize>65536) continue;
            id=(unsigned)s->otObjectPersonalType+1;
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(label,s->otObjectModelType,1);
            if (oso_saved_player(data) && (id!=3 || strcmp(family,"World") ||
                                          strcmp(label,"GlobalActorMode"))) continue;
            known=!strcmp(family,"World") ||
                  oso_scale_type(g_stEngineStructure.szLevelName,id-1,family,label)>0;
            if (!known && !oso_cp_switch_bound(so)) continue;
            if (!known && !oso_saved_linked_switch(data,targets,so,s,model,mem)) return 0;
            oso_credit_vars(so,&vars);
            for (i=0;i<model->ucNbDsgVar;++i) {
                AI_tdstDsgVarInfo *v=&model->p_stDsgVarInfo[i];
                SAI_tdxHandleToListEntry e;
                unsigned width=vars.width[i], ordinal=0, type;
                unsigned mask=SAI_ePlayerSaveCurrentValue | SAI_eLevelSaveCurrentValue;
                unsigned char *addr;
                OsoSavedBinding b;
                if (id==3 && i==42 && !strcmp(family,"World") && !strcmp(label,"GlobalActorMode") &&
                    v->eDsgVarTypeId==eDsgVarType_IntegerArray && v->eSaveType==SAI_ePlayerSaveCurrentValue) {
                    if (oso_credit_world()!=so || !oso_save_cells(data,targets,s)) return 0;
                    continue;
                }
                if (oso_saved_player(data) && (v->eSaveType & SAI_eAllSaveMask)
                                              != SAI_ePlayerSaveCurrentValue) continue;
                if (!width || !(v->eSaveType & mask) ||
                    (!known && (v->eDsgVarTypeId!=eDsgVarType_Boolean ||
                     !oso_cp_switch_allowed(so,i)))) continue;
                type=width==1 ? SAI_eType8 : width==2 ? SAI_eType16 : SAI_eType32;
                addr=(unsigned char *)mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem;
                for (e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
                    unsigned k=e->eFlags & SAI_C_TypesFlags;
                    if (k==SAI_eTypeXX && e->p_vDataPointer==addr &&
                        (e->eFlags & SAI_eAllSaveMask)==(v->eSaveType & mask)) {
                        OsoScriptField field={0};
                        field.id=id;
                        if (!oso_saved_player(data)) {
                            field.family=s->otObjectFamilyType;
                            field.model=s->otObjectModelType;
                        }
                        field.index=(uint16_t)i;
                        field.width=(uint16_t)width;
                        field.type=(uint32_t)v->eDsgVarTypeId;
                        if (!oso_saved_script(data,targets,&field,e,known ? NULL : so)) return 0;
                        break;
                    }
                    if (!(e->eFlags & SAI_eAllSaveMask) ||
                        (k!=SAI_eType1 && k!=SAI_eType8 && k!=SAI_eType16 &&
                         k!=SAI_eType32 && k!=SAI_eType64)) continue;
                    if (e->p_vDataPointer==addr && k==type &&
                        (e->eFlags & SAI_eAllSaveMask)==(v->eSaveType & mask)) break;
                    ++ordinal;
                }
                if (!e || oso_saved_player(data) || (e->eFlags & SAI_C_TypesFlags)==SAI_eTypeXX ||
                    ordinal>=data->n) continue;
                b.id=id; b.family=s->otObjectFamilyType; b.model=s->otObjectModelType;
                b.index=(uint16_t)i; b.width=(uint16_t)width;
                b.type=(uint32_t)v->eDsgVarTypeId; b.ordinal=ordinal;
                for (j=0;j<data->bindings;++j)
                    if (data->binding[j].id==id && data->binding[j].index==i) break;
                if (!dest) {
                    if (j!=data->bindings || j>=OSO_BIND_MAX) return 0;
                    data->binding[data->bindings++]=b;
                } else if (j<data->bindings) {
                    if (dest[j] || memcmp(&b,&data->binding[j],sizeof b)) return 0;
                    dest[j]=addr;
                }
            }
        }
    }
    if (dest) for (i=0;i<data->bindings;++i) if (!dest[i]) return 0;
    if (targets) for (i=0;i<data->scripts;++i) if (!targets[i].live) return 0;
#ifdef OSO_CREDIT_H
    /* Keep legacy reads and maps with other layouts compatible. This
     * protects only a new publication on a verified, complete visit. */
    if (!targets && oso_world_required() && !oso_captured_world(data)) return 0;
#endif
    return 1;
}
#endif

static int oso_write_scripts(FILE *file, const OsoSaved *data)
{
    return !data->scripts || (fwrite(&data->scripts,4,1,file)==1 &&
        fwrite(data->script,sizeof(OsoScriptField),data->scripts,file)==data->scripts);
}
static int oso_read_scripts(FILE *file, OsoSaved *data)
{
    if (!oso_saved_v5(data) && !oso_saved_player_world(data)) return 1;
    return fread(&data->scripts,4,1,file)==1 && data->scripts && data->scripts<=OSO_BIND_MAX &&
        fread(data->script,sizeof(OsoScriptField),data->scripts,file)==data->scripts;
}

/* Diagnostic only. Identify discarded registrations by local provenance,
 * without logging pointers, untyped memory or opaque arrays. */
static void oso_save_survey(const char *phase)
{
#if defined(RAYMAN2_REGRESS) && defined(OSO_CP_ENEMY)
    const char *path=getenv("OSO_SAVE_SURVEY");
    HIE_tdstSuperObject *roots[2], *so;
    SAI_tdxHandleToListEntry e;
    unsigned pass,i,ordinal;
    FILE *out;
    if (!path || !*path || oso_seat() || !getenv("R2_REGRESS_OUT") ||
        !getenv("OSO_DIR") || !(out=fopen(path,"ab"))) return;
    roots[0]=gp_stDynamicWorld;
    roots[1]=gp_stInactiveDynamicWorld;
    fprintf(out,"SURVEY %s %s\n",g_stEngineStructure.szLevelName,phase);
    {
        SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
        if (oso_world_cells(cells,!strcmp(phase,"DEPARTURE"))) {
            for (i=0;i<OSO_WORLD_CELLS;++i) {
                uint32_t value=0;
                memcpy(&value,cells[i]->p_vDataPointer,4);
                fprintf(out,"CELL %u %u\n",i,(unsigned)value);
            }
        }
    }
    for (ordinal=0,e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
        unsigned kind=e->eFlags & SAI_C_TypesFlags;
        if (!(e->eFlags & SAI_eAllSaveMask)) continue;
        fprintf(out,"REG %u %u %u %lu\n",++ordinal,(unsigned)e->eFlags,
                (unsigned)e->ucMemoryLevel,kind==SAI_eTypeXX ? e->uData.stArrayData.ulArraySize : 0ul);
    }
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            tdstEngineObject *obj;
            AI_tdstMind *mind;
            AI_tdstDsgMem *mem;
            AI_tdstDsgVar *model;
            char family[16],label[16];
            unsigned seat,id;
            if (!s || s->otObjectFamilyType<0 || s->otObjectModelType<0) continue;
            seat=oso_life_slot(so);
            id=(unsigned)s->otObjectPersonalType+1;
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(label,s->otObjectModelType,1);
            if (seat) {
                for (ordinal=0,e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
                    if (!(e->eFlags & SAI_eAllSaveMask)) continue;
                    ++ordinal;
                    if (e->p_vDataPointer==&s->ucHitPoints || e->p_vDataPointer==&s->ucHitPointsMax ||
                        e->p_vDataPointer==&s->ucHitPointsMaxMax)
                        fprintf(out,"HEALTH %u %u %u %u %u %u\n",ordinal,seat,
                          e->p_vDataPointer==&s->ucHitPoints ? 0u : e->p_vDataPointer==&s->ucHitPointsMax ? 1u : 2u,
                          (unsigned)s->ucHitPoints,(unsigned)s->ucHitPointsMax,(unsigned)s->ucHitPointsMaxMax);
                }
            }
            obj=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
                !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
                !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
                !model->p_stDsgVarInfo || model->ulSize>65536) continue;
            for (i=0;i<model->ucNbDsgVar;++i) {
                AI_tdstDsgVarInfo *v=&model->p_stDsgVarInfo[i];
                unsigned char *addr;
                unsigned kind=(unsigned)v->eDsgVarTypeId;
                unsigned width=kind<=2 ? 1 : kind<=4 ? 2 : (kind<=6 || kind==16) ? 4 : 0;
                uint32_t value=0;
                if (!(v->eSaveType & SAI_eAllSaveMask) || v->ulOffsetInDsgMem>=model->ulSize) continue;
                addr=(unsigned char *)mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem;
                if (width && width<=model->ulSize-v->ulOffsetInDsgMem) memcpy(&value,addr,width);
                for (ordinal=0,e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
                    if (!(e->eFlags & SAI_eAllSaveMask)) continue;
                    ++ordinal;
                    if (e->p_vDataPointer==addr) break;
                }
                fprintf(out,"FIELD %u %u %u %s %s %u %u %lu %u\n",e ? ordinal : 0,
                        seat,id,family,label,i,kind,v->eSaveType,(unsigned)value);
            }
        }
    }
    fclose(out);
#else
    (void)phase;
#endif
}

/* Only a complete registered World tuple may be visible before actor logic.
 * A checkpoint preview touches live values until the hero is released, never the SAI
 * tables. Store the original values by field order, never by actor address. */
static struct {
    int active;
    int death;
    uint32_t hash;
    uint32_t original[OSO_FLAG_COUNT + OSO_WORLD_CELLS];
} oso_world_preview;
static uint32_t oso_restored_hash;

static int oso_world_tuple(const OsoSaved *data, const OsoScriptTarget *targets, int preview)
{
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    unsigned char *fields[OSO_FLAG_COUNT];
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    unsigned i,j;
    if (oso_world_preview.active ||
        ((preview || !oso_saved_osc8(data)) && data->scripts!=OSO_FLAG_COUNT+OSO_WORLD_CELLS) ||
        !oso_flag_addresses(fields,0) || !oso_world_cells(cells,0)) return 0;
    /* Each native target is resolved once by oso_saved_bindings. Require
     * exact coverage even if this map registers extra World variables. */
    for (i=0;i<OSO_FLAG_COUNT+OSO_WORLD_CELLS;++i) {
        const void *addr=i<OSO_FLAG_COUNT ? fields[i] : cells[i-OSO_FLAG_COUNT]->p_vDataPointer;
        for (j=0;j<data->scripts;++j) if (targets[j].live==addr) break;
        if (j==data->scripts || data->script[j].id!=3 ||
            data->script[j].width!=(i<OSO_FLAG_COUNT ? oso_flag_width[i] : 4) ||
            (!data->script[j].type && data->script[j].value[0]>1))
            return 0;
        if (preview) memcpy(&oso_world_preview.original[i],addr,data->script[j].width);
    }
    if (preview) {
        for (i=0;i<data->scripts;++i)
            memcpy(targets[i].live,data->script[i].value,data->script[i].width);
        oso_world_preview.active=1;
    }
    return 1;
#else
    (void)data; (void)targets; (void)preview;
    return 0;
#endif
}

static int oso_end_world_preview(void)
{
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    unsigned char *fields[OSO_FLAG_COUNT];
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    unsigned i;
    if (!oso_world_preview.active) return 1;
    oso_world_preview.active=0;
    if (!oso_flag_addresses(fields,0) || !oso_world_cells(cells,0)) return 0;
    for (i=0;i<OSO_FLAG_COUNT;++i)
        memcpy(fields[i],&oso_world_preview.original[i],oso_flag_width[i]);
    for (i=0;i<OSO_WORLD_CELLS;++i)
        memcpy(cells[i]->p_vDataPointer,&oso_world_preview.original[OSO_FLAG_COUNT+i],4);
#endif
    return 1;
}

#include "oso_rescue_replay.h"

static int oso_first_world_entry(const OsoSaved *data, const OsoScriptTarget *targets,
                                 const char *base)
{
    char boundary[16];
    snprintf(boundary,sizeof boundary,"%lu",(unsigned long)data->h.key);
    return oso_saved_player_world(data) && !data->n && !data->h.lums && !data->h.cages &&
           !data->h.yellow && (!*base || !strcmp(boundary,base)) && oso_world_tuple(data,targets,0);
}

#if defined(OSO_CHECKPOINT_H) && defined(RAYMAN2_REGRESS)
#define OSO_HEALTH_RUNTIME 1
#include "oso_health_actors.h"
#ifdef OSO_DEATH_HEALTH
#include "oso_death_health.h"
#include "oso_survivors.h"
#include "oso_wipe_runtime.h"
#endif
#endif

static int oso_health_requested(void)
{
    const char *opt=getenv("OSO_HEALTH_TRANSFER");
    return opt && !strcmp(opt,"1");
}

/* No downgrade if the host requests health but cannot prove either the
 * complete registered World or the post-script adult and seat snapshot. */
static int oso_capture_entry_health(OsoSaved *data)
{
#if defined(OSO_HEALTH_RUNTIME) && defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    OsoHealthTransfer health={0};
    if (data->n || data->scripts!=OSO_FLAG_COUNT+OSO_WORLD_CELLS ||
        !oso_captured_world(data) ||
#ifdef OSO_SURVIVORS_H
        !oso_survivor_capture(&health,data->h.level,data->h.key) ||
#else
        !oso_health_capture(&health) ||
#endif
        !oso_health_encode(data->health,sizeof data->health,&health)) return 0;
    memcpy(data->h.magic,"OSP3",4);
    return 1;
#else
    (void)data;
    return 0;
#endif
}

/* Called only after checksum, EOF, exact early World and scalar validation.
 * No falling through to the late OSP1/2 player path. */
static int oso_commit_entry_health(const OsoSaved *data, OsoScriptTarget *targets)
{
#ifdef OSO_HEALTH_RUNTIME
    OsoHealthTransfer health;
    const uint32_t *charge=NULL;
    if (!oso_health_decode(&health,data->health,sizeof data->health)) return 0;
#ifdef OSO_WIPE_RUNTIME_H
    uint32_t effective;
    if (getenv("OSO_WIPE_DELTA")) {
        if (!oso_wipe_resolve(&oso_health_plan,&effective,0)) return 0;
        charge=&effective;
    } else
#endif
    if (!oso_health_prepare(&health)) return 0;
    oso_apply_scripts(data,targets,charge);
    oso_health_commit();
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_commit();
#endif
    return 1;
#else
    (void)data; (void)targets;
    return 0;
#endif
}

/* The host validates the committed destination and transition tick before
 * staging. A non-null base requests the stricter first-update validation. */
static int oso_saved_transfer_mode(FILE *file, const char *target, unsigned long tick,
                                   const char *base)
{
    static OsoSaved data;
    OsoScriptTarget targets[OSO_BIND_MAX] = {0};
    uint32_t hash;
#ifdef OSO_HEALTH_RUNTIME
    char boundary[16];
#endif
    if (oso_seat() || !file || !target || !*target || strlen(target)>15) return 0;
    memset(&data,0,sizeof data);
    if (tick) {
        oso_save_survey("DEPARTURE");
        memcpy(data.h.magic,"OSP1",4);
        strcpy(data.h.level,target);
        data.h.key=tick;
        if (!oso_saved_scalars(&data,0)) return 0;
#ifdef OSO_CP_ENEMY
        if (!oso_saved_bindings(&data,NULL,NULL)) return 0;
#endif
        if (data.scripts) memcpy(data.h.magic,"OSP2",4);
        else if (!data.n) return 0;
        if (!oso_generated_snapshot(&data)) return 0;
        if (oso_health_requested() && !oso_capture_entry_health(&data)) return 0;
        hash=oso_saved_hash(&data);
        return fwrite(&data.h,sizeof data.h,1,file)==1 &&
               fwrite(&data.n,4,1,file)==1 &&
               fwrite(data.scalar,sizeof(OsoScalar),data.n,file)==data.n &&
               oso_write_scripts(file,&data) &&
               (!oso_saved_health(&data) || fwrite(data.health,sizeof data.health,1,file)==1) &&
               fwrite(&hash,4,1,file)==1;
    }
    if (fread(&data.h,sizeof data.h,1,file)!=1 || !oso_saved_player(&data) ||
        data.h.level[31] || _stricmp(data.h.level,target) || data.h.count ||
        !data.h.key || fread(&data.n,4,1,file)!=1 || data.n>OSO_SCALAR_MAX) return 0;
    if (oso_saved_health(&data)) {
        size_t i;
        if (!base || !oso_health_requested() || data.n) return 0;
        for (i=strlen(target);i<sizeof data.h.level;i++) if (data.h.level[i]) return 0;
    }
    if (fread(data.scalar,sizeof(OsoScalar),data.n,file)!=data.n ||
        !oso_read_scripts(file,&data) || (!data.n && !data.scripts) ||
        (oso_saved_health(&data) && fread(data.health,sizeof data.health,1,file)!=1) ||
        fread(&hash,4,1,file)!=1 || hash!=oso_saved_hash(&data) ||
        fgetc(file)!=EOF || ferror(file)) return 0;
#if defined(OSO_HEALTH_RUNTIME) && defined(RAYMAN2_REGRESS)
    /* A wipe advances the transport clock, not the original entry clock.
     * Require the supervisor's validated entry identity before any writes. */
    if (oso_saved_health(&data) || getenv("OSO_HEALTH_ENTRY")) {
        const char *pin=getenv("OSO_HEALTH_ENTRY");
        char expected[32];
        snprintf(expected,sizeof expected,"%lu:%08lx",(unsigned long)data.h.key,(unsigned long)hash);
        if (!oso_saved_health(&data) || !pin || strcmp(pin,expected)) return 0;
        snprintf(boundary,sizeof boundary,"%lu",(unsigned long)data.h.key);
        base=boundary;
    }
#endif
#ifdef OSO_CP_ENEMY
    if (data.scripts && !oso_saved_bindings(&data,NULL,targets)) return 0;
#else
    if (data.scripts) return 0;
#endif
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    if (!oso_replay_check(&data,0,NULL)) return 0;
#endif
    if (base && !oso_first_world_entry(&data,targets,base)) return 0;
    if (!oso_saved_scalars(&data,1)) return 0;
#ifdef OSO_WIPE_RUNTIME_H
    if (oso_saved_health(&data)) oso_wipe_anchor(&oso_wipe_candidate,&data,hash);
    else if (getenv("OSO_WIPE_DELTA")) return 0;
#endif
    if (oso_saved_health(&data)) return oso_commit_entry_health(&data,targets);
    if (!oso_saved_scalars(&data,2)) return 0;
    oso_apply_scripts(&data,targets,NULL);
    return 1;
}

static int oso_saved_transfer(FILE *file, const char *target, unsigned long tick)
{
    return oso_saved_transfer_mode(file,target,tick,NULL);
}

static int oso_saved_path(char *path, const char *name)
{
    const char *dir = getenv("OSO_DIR");
    const char *level = g_stEngineStructure.szLevelName;
    int n;
    if (!dir || !*dir || oso_seat() || g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        !*level || strlen(level) >= 32 || !_stricmp(level,"Menu")) return 0;
    n = snprintf(path,4096,"%s/checkpoint-state.%s",dir,name);
    return n > 0 && n < 4096;
}

static void oso_saved_log(const OsoSaved *data, int restored)
{
    const OsoSavedHeader *h = &data->h;
    char path[4096];
    FILE *log;
    unsigned i;
    if (!oso_saved_path(path,"log") || !(log=fopen(path,"ab"))) return;
    fprintf(log,"%s %s %u %u %u %u %d\n",restored?"RESTORE":"CAPTURE",h->level,h->key,
            h->count,h->lums,h->cages,h->yellow);
    fprintf(log,"%s %s %u %.4s %u %u %u %u %08x\n",restored?"APPLIED":"SAVED",
            h->level,h->key,h->magic,data->n,data->enemies,data->bindings,
            data->scripts,oso_saved_hash(data));
    for (i=0;i<h->count;++i)
        fprintf(log,"%s %s %u %u\n",restored?"ITEM":"SAVED_ITEM",
                h->level,h->key,data->items[i].id);
    fclose(log);
}

/* Only the reviewed native counter signature can make an otherwise
 * map-resetting yellow collectible persistent. Healing Lums stay local. */
static unsigned char *oso_saved_yellow(HIE_tdstSuperObject *so, unsigned *total)
{
#ifdef OSO_CREDIT_H
    HIE_tdstSuperObject *world;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    long id;
    if (oso_native_lum_count(so,total,&id)>255 || *total>255 || id!=3 ||
        !(world=oso_credit_world()) || id!=oso_std(world)->otObjectPersonalType+1) return NULL;
    /* oso_native_lum_count verified the World model, slot 43, width,
     * bounds and save flags via oso_credit_vars on this same object. */
    mem=((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(world))->h_Brain->p_stMind->p_stDsgMem;
    model=*mem->p_p_stDsgVar;
    return (unsigned char *)mem->p_cDsgMemBuffer+model->p_stDsgVarInfo[43].ulOffsetInDsgMem;
#else
    (void)so; (void)total; return NULL;
#endif
}

/* A confirmed pickup sets bits in the registered World array. A revisit
 * ledger does not itself contain that array. Reconstruct only validated
 * ownership bits, preserving every unrelated value. */
typedef struct {
    uint32_t mask[OSO_WORLD_CELLS];
    SAI_tdxHandleToListEntry cell[OSO_WORLD_CELLS];
    int present, merge;
} OsoAwardBits;

static int oso_award_key(OsoAwardBits *bits, unsigned key, unsigned weight)
{
    unsigned word;
    uint32_t mask=oso_lum_mask(key,weight);
    uint32_t next=oso_lum_next_mask(key,weight);
    if (!mask || key>OSO_WORLD_CELLS*32u) return 0;
    word=(key-1)/32;
    if ((bits->mask[word] & mask) ||
        (next && (word+1>=OSO_WORLD_CELLS || (bits->mask[word+1] & next)))) return 0;
    bits->mask[word]|=mask;
    if (next) bits->mask[word+1]|=next;
    bits->present=1;
    return 1;
}

static int oso_validate_award_bits(OsoAwardBits *bits, const OsoSaved *data, int restore)
{
    uint32_t saved[OSO_WORLD_CELLS]={0};
    unsigned i,count=0;
    if (!bits->present) return 1;
    if (!oso_world_cells(bits->cell,!restore && oso_saved_revisit(data))) return 0;
    if (restore) {
        for (i=0;i<data->scripts;++i) {
            const OsoScriptField *field=&data->script[i];
            if (!field->element) continue;
            if (field->id!=3 || field->index!=42 || field->type!=eDsgVarType_IntegerArray ||
                field->width!=4 || field->element>OSO_WORLD_CELLS) return 0;
            memcpy(&saved[field->element-1],field->value,4);
            ++count;
        }
        /* Pre-array checkpoints and revisit ledgers carry only item IDs. */
        if (!count) { bits->merge=1; return 1; }
        if (count!=OSO_WORLD_CELLS) return 0;
    }
    for (i=0;i<OSO_WORLD_CELLS;++i) if (bits->mask[i]) {
        uint32_t value=saved[i];
        if (!restore) memcpy(&value,bits->cell[i]->p_vDataPointer,4);
        if ((value & bits->mask[i])!=bits->mask[i]) return 0;
    }
    return 1;
}

#include "oso_generated_lums.h"

/* Retail World I1 initializes W43 from this inclusive W42 range. Different
 * submaps of a stage share the range, even when their fixed UIDs differ.
 * See world.lum_inventory.stage_range and the Mapmonde marker bounds. */
static unsigned oso_stage_yellows(const char *level,unsigned *first)
{
    static const struct { const char *level; unsigned first; } stages[]={
        {"Jail_20",1396},{"Learn_10",1396},
        {"Bast_20",1},{"Bast_22",1},{"Learn_30",1},{"Learn_31",1},{"Learn_60",1},
        {"Ski_10",51},{"Ski_60",51},{"Chase_10",101},{"Chase_22",101},
        {"Water_10",151},{"Water_20",151},
        {"Rodeo_10",201},{"Rodeo_40",201},{"Rodeo_60",201},
        {"GLob_10",251},{"GLob_20",251},{"GLob_30",251},
        {"Whale_00",301},{"Whale_05",301},{"Whale_10",301},
        {"Plum_00",351},{"Plum_10",351},{"Plum_20",351},
        {"Bast_09",401},{"Bast_10",401},{"Cask_10",401},{"Cask_30",401},
        {"Nave_10",451},{"Nave_15",451},{"Nave_20",451},
        {"Seat_10",501},{"Seat_11",501},{"Earth_10",551},{"Earth_20",551},{"Earth_30",551},
        {"Helic_10",601},{"Helic_20",601},{"Helic_30",601},
        {"Morb_00",651},{"Morb_10",651},{"Morb_20",651},
        {"Ile_10",701},{"Learn_40",701},{"Mine_10",701},{"Vulca_10",751},{"Vulca_20",751},
        {"Ly_10",1201},{"Ly_20",1251},
        {"Astro_00",1301},{"Astro_10",1301},{"Boat01",1301},{"Boat02",1301}
    };
    unsigned i;
    for (i=0;i<sizeof stages/sizeof stages[0];++i) if (!_stricmp(level,stages[i].level)) {
        *first=stages[i].first;
        return *first==1396 ? 5 : *first==1301 ? 94 : 50;
    }
    return 0;
}

static unsigned oso_stage_remaining(const OsoAwardBits *bits,unsigned first,unsigned count)
{
    unsigned left=count,key;
    for (key=first;key<first+count;++key) {
        uint32_t word;
        memcpy(&word,bits->cell[(key-1)/32]->p_vDataPointer,4);
        if (word & (1u<<((key-1)%32))) --left;
    }
    return left;
}

/* Only inspect the live cells validated by oso_validate_award_bits, before
 * merging the ledger. A five-Lum award may cross a word boundary. */
static int oso_awards_already_owned(const OsoAwardBits *bits)
{
    unsigned i;
    if (!bits->present || !bits->merge) return 0;
    for (i=0;i<OSO_WORLD_CELLS;++i) if (bits->mask[i]) {
        uint32_t value;
        memcpy(&value,bits->cell[i]->p_vDataPointer,4);
        if ((value & bits->mask[i])!=bits->mask[i]) return 0;
    }
    return 1;
}

static void oso_merge_award_bits(const OsoAwardBits *bits)
{
    unsigned i;
    if (!bits->merge) return;
    for (i=0;i<OSO_WORLD_CELLS;++i) if (bits->mask[i]) {
        uint32_t value;
        SAI_tdxHandleToListEntry e=bits->cell[i];
        memcpy(&value,e->p_vDataPointer,4);
        value|=bits->mask[i];
        memcpy(e->p_vDataPointer,&value,4);
        memcpy(&value,e->uData.stArrayData.p_ucPointer,4);
        value|=bits->mask[i];
        memcpy(e->uData.stArrayData.p_ucPointer,&value,4);
    }
}

static int oso_saved_cage_identity(const char *level,unsigned id,HIE_tdstSuperObject *so)
{
#ifdef OSO_CREDIT_H
    MS_tdxHandleToStandardGame st;
    OsoCreditVars vars;
    const OsoCageProfile *p=oso_cage_profile(level,id);
    if (!p || !(st=oso_std(so)) || (unsigned)st->otObjectPersonalType+1u!=id ||
        (unsigned)st->eInitFlagWhenDeadOrTaken!=p->reset ||
        (unsigned)st->otObjectFamilyType!=p->family ||
        (unsigned)st->otObjectModelType!=p->model) return 0;
    oso_credit_vars(so,&vars);
    return vars.type[0]==eDsgVarType_Integer && !vars.save[0] && vars.values[0]==p->key;
#else
    (void)level; (void)id; (void)so; return 0;
#endif
}

/* Older snapshots outside Learn_10 recorded retirement only. Match the
 * exact seven-scalar layout too, but never downgrade a partial array. */
static int oso_legacy_cage_snapshot(const OsoSaved *data)
{
    if (oso_saved_revisit(data) || !_stricmp(data->h.level,"Learn_10")) return 0;
    if (!oso_saved_v5(data)) return 1;
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    return data->scripts==OSO_FLAG_COUNT && oso_world_shape(data,0);
#else
    return 0;
#endif
}

/* The initialization script can retire an already-owned cage. A revisit
 * needs the ownership bits in the live transfer, while a full restore
 * needs them in its own World array. Never set bits from actor removal. */
static int oso_saved_cage_owned(const OsoSaved *data,int persisted)
{
    unsigned i,word,mask[OSO_WORLD_CELLS]={0};
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    int loaded=0;
    for (i=0;i<data->h.count;i++) {
        const OsoSavedItem *item=&data->items[i];
        const OsoCageProfile *p=oso_cage_profile(data->h.level,item->id);
        if (!p) continue;
        if (item->family!=p->family || item->model!=p->model || data->awards[i] ||
            !oso_lum_mask(p->key,1)) return 0;
        mask[(p->key-1u)/32u]|=oso_lum_mask(p->key,1);
    }
    for (i=0;i<OSO_WORLD_CELLS;i++) if (mask[i]) {
        if (!persisted || oso_saved_revisit(data)) {
            /* The outgoing host still owns the registered array in
             * ModeChangeLevel. Entry and checkpoint reads stay play-only. */
            if (oso_seat()) return 0;
            if (!loaded && !oso_world_cells(cells,!persisted && oso_saved_revisit(data))) return 0;
            loaded=1;
            memcpy(&word,cells[i]->p_vDataPointer,4);
        } else {
            unsigned j;
            int found=0;
            for (j=0;j<data->scripts;j++) {
                const OsoScriptField *field=&data->script[j];
                if (field->id!=3 || field->index!=42 || field->element!=i+1) continue;
                if (found || field->type!=eDsgVarType_IntegerArray || field->width!=4 ||
                    field->flags!=0x5084 || field->memory!=1) return 0;
                memcpy(&word,field->value,4);
                found=1;
            }
            if (!found) return 0;
        }
        if ((word & mask[i])!=mask[i]) return 0;
    }
    return 1;
}

#if defined(OSO_HEALTH_ACTORS_H) && defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
#define OSO_OSC8_RUNTIME 1
#endif

/* Preserve the OSC7 suffix width even on a visit with no yellow credit.
 * The absent counter is canonical zero, never a synthetic W43 value. */
static int oso_osc8_awards(const OsoSaved *data)
{
    unsigned i,contacts=0,total=0;
    for (i=0;i<data->h.count;i++) {
        unsigned value=data->awards[i];
        if (!value) continue;
        if (value!=1 && value!=5) return 0;
        contacts++;
        total+=value;
    }
    if (data->h.yellow<=0)
        return data->h.yellow>=-1 && !contacts && !memcmp(data->yellow_counter,"\0\0\0\0",4);
    return contacts<=data->h.lums && total==(unsigned)data->h.yellow &&
           data->yellow_counter[0]==3 && data->yellow_counter[1]==43 &&
           data->yellow_counter[2]<=127 && data->yellow_counter[2]==data->yellow_counter[3]+total;
}

static int oso_capture_checkpoint_health(OsoSaved *data)
{
#ifdef OSO_OSC8_RUNTIME
    OsoHealthTransfer hp;
    unsigned char *table[3];
    MS_tdxHandleToStandardGame fixed;
    unsigned active=oso_active_roster();
    if (!active || oso_health_hub() || oso_health_bonus() || !oso_captured_world(data) ||
        !oso_osc8_awards(data) || !oso_health_capture(&hp) ||
        (hp.presence & active)!=active || !(fixed=oso_health_fixed(table)) ||
        !oso_scalar_pass(data,1,fixed,&hp.fixed) ||
        !oso_health_encode(data->health,sizeof data->health,&hp)) return 0;
    memcpy(data->h.magic,"OSC8",4);
    return 1;
#else
    (void)data;
    return 0;
#endif
}

/* Resolve every target before changing the ledger or moving actors between
 * hierarchy lists. A stale level, missing actor or ambiguous ID fails closed. */
static int oso_saved_actors(OsoSaved *data, int restore, int early_player)
{
    HIE_tdstSuperObject *roots[2], *so;
    tdstEngineObject *targets[OSO_SAVED_MAX] = {0};
    MS_tdxHandleToStandardGame enemies[OSO_SAVED_MAX] = {0};
    tdstEngineObject *removed[OSO_SAVED_MAX] = {0};
#ifdef OSO_CP_ENEMY
    unsigned char *dest[OSO_BIND_MAX] = {0};
    OsoScriptTarget scripts[OSO_BIND_MAX] = {0};
#endif
    unsigned long ids[OSO_SAVED_MAX];
    unsigned i, pass, lums=0, cages=0;
    OsoSavedHeader *h = &data->h;
    int revisit = oso_saved_revisit(data);
    int weighted = !restore || oso_saved_awards(data);
    unsigned first=0, capacity=(weighted || (revisit && early_player)) && h->yellow>0 ?
        oso_stage_yellows(h->level,&first) : 0;
    int reapplied = revisit && restore && h->yellow>0 && oso_yellow_count()==h->yellow;
    OsoAwardBits bits={0};
    OsoGeneratedPlan generated;
    const uint32_t *charge=NULL;
#ifdef OSO_WIPE_RUNTIME_H
    OsoHealthPlan recovered={0};
    uint32_t effective;
#endif
#ifdef OSO_OSC8_RUNTIME
    OsoHealthPlan plan={0};
#endif
    unsigned char keep[OSO_SAVED_MAX]={0};
    unsigned yellows=0, total=0, restored_counter=0, baseline=0;
    unsigned char *remaining=NULL;
    roots[0] = gp_stDynamicWorld;
    roots[1] = gp_stInactiveDynamicWorld;
    for (pass=0; pass<2; ++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn; so; so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s = oso_std(so);
            char family[16];
            uint32_t id;
            OsoSavedItem *entry;
            if (!s || s->otObjectPersonalType<0 || s->otObjectPersonalType>=65536 ||
                s->otObjectPersonalType>=C_AlwaysObjectType || s->otObjectFamilyType<0 ||
                s->otObjectModelType<0 || (s->ucMiscFlags&GAM_C_Always) ||
                s->eInitFlagWhenDeadOrTaken==OI_Always || HIE_fn_SO_bIsSuperimposed(so)) continue;
            id = (uint32_t)s->otObjectPersonalType+1;
            if (!restore && (!(s->ucMiscFlags&GAM_C_DesactivateAtAll) ||
                             (s->ucMiscFlags&GAM_C_Active)) && !oso_replay_carry(so,id)) continue;
            for (i=0; i<h->count && data->items[i].id!=id; ++i) {}
            if (restore && i==h->count) continue;
            oso_type_label(family,s->otObjectFamilyType,0);
            if (revisit || h->yellow>0) {
                unsigned initial=0, award=0;
                unsigned char *counter=NULL;
                if (revisit && !restore && !(oso_credit.taken[(id-1)>>3] & (1u<<((id-1)&7)))) continue;
                if (weighted)
                    award=restore ? data->awards[i] : oso_yellow_award(id);
                if (!strcmp(family,"Lums") && h->yellow>0 && (!weighted || award)) {
                    counter=oso_saved_yellow(so,&initial);
                    if (!weighted && counter) {
                        /* Pre-weight saves cannot identify a basic five as a unit. */
                        char model[16];
                        oso_type_label(model,s->otObjectModelType,1);
                        if (!initial || (!strcmp(model,"CHR_lums_basic") &&
                                         oso_lum_weight(so)!=1)) counter=NULL;
                    }
                }
                if (award && (!counter || (award!=1 && award!=5) || oso_lum_weight(so)!=award))
                    return 0;
                if (counter) {
                    unsigned key=oso_lum_key(so);
                    if (!weighted) award=oso_yellow_weight(h->level,id);
                    /* Legacy cap hints are actor-specific. A weighted save
                     * instead carries the actual visit baseline for all IDs. */
                    if (capacity) {
                        if (key<first || key>=first+capacity || award>first+capacity-key) return 0;
                        initial=capacity;
                    }
                    if (i>=OSO_SAVED_MAX || (remaining && (counter!=remaining || initial!=total))) return 0;
                    remaining=counter;
                    total=initial;
                    if (!oso_award_key(&bits,key,award)) return 0;
                    if (reapplied && (oso_yellow_award(id)!=award ||
                        !(s->ucMiscFlags&GAM_C_DesactivateAtAll) || (s->ucMiscFlags&GAM_C_Active)))
                        reapplied=0;
                    data->awards[i]=(uint8_t)award;
                    yellows+=award;
                } else if (revisit && s->eInitFlagWhenDeadOrTaken!=OI_NeverBackWhenTaken &&
                           !oso_saved_cage_identity(h->level,id,so)) continue;
            }
            /* A full checkpoint bypasses the entry ledger. Verify the live
             * rescue key before accepting even an exact family/model match. */
            if (oso_cage_profile(h->level,id) &&
                !oso_saved_cage_identity(h->level,id,so)) return 0;
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
            if (restore && !revisit && oso_cage_profile(h->level,id) &&
                !oso_legacy_cage_snapshot(data) && !oso_captured_world(data)) return 0;
#endif
            if (!strcmp(family,"Lums")) ++lums;
            else if (!strcmp(family,"Cage")) ++cages;
            else continue;
            if (i>=OSO_SAVED_MAX || targets[i]) return 0;
            targets[i] = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (!targets[i] || !targets[i]->h_3dData || targets[i]->h_StandardGame!=s)
                return 0;
            if (restore && oso_cage_profile(h->level,id))
                keep[i]=(unsigned char)oso_replay_fresh(so);
            ids[i] = id;
            entry = &data->items[i];
            if (restore) {
                if (entry->family!=(uint32_t)s->otObjectFamilyType ||
                    entry->model!=(uint32_t)s->otObjectModelType) return 0;
            } else {
                entry->id=id;
                entry->family=s->otObjectFamilyType;
                entry->model=s->otObjectModelType;
                ++h->count;
            }
        }
    }
    if (!oso_generated_prepare(data,restore,&generated,&bits,&lums,&yellows,
                               &total,&remaining)) return 0;
    if (oso_saved_osc8(data) && !oso_osc8_awards(data)) return 0;
    if ((oso_saved_awards(data) || !memcmp(h->magic,"OSC6",4)) &&
        (oso_saved_osc8(data) ? h->yellow>0 && !remaining : !remaining || h->yellow<=0))
        return 0;
    /* Pre-array full checkpoints on newly supported maps saved retirement
     * only. Preserve that read path without manufacturing ownership. */
    if ((!restore || !oso_legacy_cage_snapshot(data)) &&
        !oso_saved_cage_owned(data,restore)) return 0;
    if ((weighted || revisit || remaining) && h->yellow>0) {
        if (yellows!=(unsigned)h->yellow || !remaining || yellows>255 ||
            (total && (yellows>total || *remaining>total)))
            return 0;
        if (restore && weighted) {
            baseline=data->yellow_counter[2];
            if (data->yellow_counter[0]!=3 || data->yellow_counter[1]!=43 ||
                baseline>127 || baseline!=data->yellow_counter[3]+yellows || (total && baseline>total))
                return 0;
        }
        if (!restore) {
            baseline=oso_yellow_total();
            if (!baseline || baseline>127 || (total && baseline>total) ||
                baseline!=*remaining+yellows) return 0;
            data->yellow_counter[0]=3;
            data->yellow_counter[1]=43;
            data->yellow_counter[2]=(uint8_t)baseline;
            data->yellow_counter[3]=*remaining;
        } else if (revisit && early_player && capacity && !generated.count) {
            /* I1 counts all owned stage keys, including other submaps and
             * legacy OSL1 awards. Never debit a transferred bundle twice. */
            if (!oso_awards_already_owned(&bits)) return 0;
            restored_counter=oso_stage_remaining(&bits,first,capacity);
            if (restored_counter>*remaining || (weighted && restored_counter>data->yellow_counter[3])) return 0;
            bits.merge=0;
        } else if (weighted) {
            if (generated.count) restored_counter=generated.remaining;
            else {
                /* The entry can already include awards from a different submap.
                 * Never replace a smaller live entry with a larger saved baseline. */
                if (reapplied && oso_yellow_total()==*remaining+yellows) baseline=oso_yellow_total();
                /* With the player loaded before native map initialization, the
                 * map may already have counted these exact transferred awards.
                 * Keep the validated saved baseline only when both proofs agree. */
                else if (revisit && *remaining<baseline &&
                         !(early_player && *remaining==data->yellow_counter[3] &&
                           oso_awards_already_owned(&bits))) baseline=*remaining;
                if (baseline<yellows) return 0;
                restored_counter=baseline-yellows;
            }
        } else if (!memcmp(h->magic,"OSC6",4)) {
            if (data->yellow_counter[0]!=3 || data->yellow_counter[1]!=43 ||
                data->yellow_counter[2]!=total || data->yellow_counter[3]>total-yellows) return 0;
            restored_counter=data->yellow_counter[3];
        } else {
            /* Legacy saves and map revisits use the native entry baseline,
             * which can already include credit from an earlier submap. */
            if (reapplied && oso_yellow_total()==*remaining+yellows) restored_counter=*remaining;
            else {
                if (*remaining<yellows) return 0;
                restored_counter=*remaining-yellows;
            }
        }
    }
    if (revisit) {
        if (!h->count || h->yellow < -1) return 0;
        if (!restore) {
            /* A full checkpoint can include deactivated objects outside
             * the contact counters. Never turn those into new credit. */
            if (lums>oso_lum_contacts()) return 0;
            if (cages>oso_cage_contacts()) {
                /* A scripted rescue can retire the cage without a contact.
                 * Only a fully identified set with every rescue bit already
                 * present may supply the ledger count. No new bit is set. */
                unsigned verified=0;
                for (i=0;i<h->count;++i)
                    if (oso_cage_profile(h->level,data->items[i].id)) ++verified;
                if (verified!=cages) return 0;
            }
            h->lums=lums;
            h->cages=cages;
            return 1;
        }
        if (h->lums!=lums || h->cages!=cages) return 0;
    }
    if (h->lums>lums || h->cages>cages || h->count!=lums+cages) return 0;
    if (!restore) return oso_saved_enemies(data,NULL,NULL);
    if (data->enemies && !oso_saved_enemies(data,enemies,removed)) return 0;
#ifdef OSO_CP_ENEMY
    if ((data->bindings || data->scripts) && !oso_saved_bindings(data,dest,scripts)) return 0;
#else
    if (data->bindings || data->scripts) return 0;
#endif
    for (i=0;i<generated.fixed;++i) if (!targets[i]) return 0;
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    if (!oso_replay_check(data,generated.fixed,keep)) return 0;
#endif
    if (oso_saved_osc8(data)) {
#ifdef OSO_OSC8_RUNTIME
        OsoHealthTransfer hp;
        if (!oso_captured_world(data) || !oso_world_tuple(data,scripts,0) ||
            !oso_health_decode(&hp,data->health,sizeof data->health) ||
            !oso_health_resolve(&hp,&plan,1) ||
            !oso_scalar_pass(data,1,plan.target[0],&plan.fixed)) return 0;
#else
        return 0;
#endif
    }
#ifdef OSO_CP_ENEMY
    if (restore==2) return oso_world_tuple(data,scripts,1);
#endif
#ifdef OSO_WIPE_RUNTIME_H
    if (oso_saved_osc8(data) && getenv("OSO_WIPE_DELTA")) {
        if (!oso_wipe_resolve(&recovered,&effective,1)) return 0;
        charge=&effective;
    }
#endif
    if (!oso_generated_restore_credit(h,&generated,ids)) return 0;
    oso_merge_award_bits(&bits);
    if (remaining) {
        *remaining=(unsigned char)restored_counter;
        oso_set_yellow_total(restored_counter+yellows);
        for (i=0;i<generated.fixed;++i)
            if (data->awards[i]) oso_set_yellow_award(ids[i],data->awards[i]);
    }
#ifdef OSO_OSC8_RUNTIME
    if (oso_saved_osc8(data)) {
        /* No callback or allocation since validation. Publish only this
         * candidate's local plan, never the one from preview or rejection. */
        oso_scalar_pass(data,2,plan.target[0],&plan.fixed);
#ifdef OSO_WIPE_RUNTIME_H
        if (charge) plan=recovered;
#endif
        oso_health_plan=plan;
        oso_health_commit();
    } else
#endif
    if (data->n) oso_saved_scalars(data,2);
#ifdef OSO_CP_ENEMY
    oso_apply_scripts(data,scripts,charge);
    for (i=0;i<data->bindings;++i) {
        const OsoSavedBinding *b=&data->binding[i];
        memcpy(dest[i],data->scalar[b->ordinal].bytes,b->width);
    }
    for (i=0;i<data->enemies;++i) {
        extern void oso_restore_enemy_fraction(void *,unsigned,unsigned);
        const OsoSavedEnemy *r=&data->enemy[i];
        unsigned maximum=r->max_hp & 255u;
        unsigned hp=((unsigned)r->hp*enemies[i]->ucHitPointsMax+maximum-1)/maximum;
        fn_vStandardGameSetHitPoints(enemies[i],hp);
        oso_restore_enemy_fraction(enemies[i],r->hp,maximum);
    }
    for (i=0;i<data->enemies;++i)
        if (removed[i] && !(enemies[i]->ucMiscFlags&GAM_C_DesactivateAtAll))
            fn_vKillEngineObjectNotAlways(removed[i]);
#endif
    for (i=0;i<generated.fixed;++i)
        if (!keep[i] && !(targets[i]->h_StandardGame->ucMiscFlags&GAM_C_DesactivateAtAll))
            fn_vKillEngineObjectNotAlways(targets[i]);
    return 1;
}

/* A departure is not a checkpoint. Only persistent credited objects may
 * follow a campaign back to this map. The supervisor binds map and tick. */
static int oso_saved_ledger_mode(FILE *file, unsigned long tick, int early_player)
{
    static OsoSaved data;
    uint32_t hash;
    const char *level=g_stEngineStructure.szLevelName;
    if (!file || oso_seat() || !*level || strlen(level)>15) return 0;
    memset(&data,0,sizeof data);
    if (tick) {
        memcpy(data.h.magic,"OSL1",4);
        strcpy(data.h.level,level);
        data.h.key=tick;
        data.h.yellow=oso_yellow_count();
        if (!oso_saved_actors(&data,0,0)) return 0;
        if (data.yellow_counter[0]) memcpy(data.h.magic,"OSL2",4);
        hash=oso_saved_hash(&data);
        return fwrite(&data.h,sizeof data.h,1,file)==1 &&
               fwrite(data.items,sizeof(OsoSavedItem),data.h.count,file)==data.h.count &&
               oso_write_awards(file,&data) &&
               fwrite(&hash,4,1,file)==1;
    }
    if (fread(&data.h,sizeof data.h,1,file)!=1 || !oso_saved_revisit(&data) ||
        data.h.level[31] || _stricmp(data.h.level,level) || !data.h.key ||
        !data.h.count || data.h.count>OSO_SAVED_MAX ||
        fread(data.items,sizeof(OsoSavedItem),data.h.count,file)!=data.h.count ||
        !oso_read_awards(file,&data) ||
        fread(&hash,4,1,file)!=1 || hash!=oso_saved_hash(&data) ||
        fgetc(file)!=EOF || ferror(file)) return 0;
    return oso_saved_actors(&data,1,early_player);
}

static int oso_saved_ledger(FILE *file, unsigned long tick)
{
    return oso_saved_ledger_mode(file,tick,0);
}

/* Synchronous GLob_10 capture only. Never change active wipe bytes
 * until the one sibling replacement has succeeded. */
static char oso_glob_row[512];
static int oso_glob_seal(FILE *out,uint32_t hash)
{
    uint32_t seal=2166136261u;
    size_t i,n=strlen(oso_glob_row);
    for (i=0;i<4;i++) seal=(seal^((hash>>(8*i))&255u))*16777619u;
    for (i=0;i<n;i++) seal=(seal^(unsigned char)oso_glob_row[i])*16777619u;
    seal=(seal^10u)*16777619u;
    return fwrite(&seal,4,1,out)==1;
}

static int oso_checkpoint_map(const char saved[32],const char level[32]);

/* Eligible OSC8 maps. Bytes 24..29 of the 32-byte map field are
 * outside the NUL-terminated name and the 16-byte wipe identity.
 * The complete header remains in the original FNV and pair digest. */
#ifndef OSO_CONTACT_GUEST
extern unsigned oso_marker_hidden_mask(void);
extern void oso_marker_restore_hidden(unsigned mask);
#endif

/* Bit order: ascending eligible numeric ID within the engine map. */
static unsigned oso_marker_allowed(const char level[32])
{
    static const struct { char name[32]; unsigned bits; } maps[]={
        {"bast_10",7u}, /* 36, 40, 54 */
        {"bast_20",7u}, /* 75, 76, 99 */
        {"bast_22",1u}, /* 30 */
        {"cask_10",3u}, /* 46, 74 */
        {"cask_30",3u}, /* 55, 56 */
        {"chase_10",31u}, /* 59, 85, 114, 115, 124 */
        {"chase_22",7u}, /* 40, 65, 84 */
        {"earth_10",15u}, /* 19, 36, 37, 38 */
        {"earth_20",7u}, /* 80, 81, 82 */
        {"earth_30",7u}, /* 58, 59, 60 */
        {"glob_10",3u}, /* 56, 76 */
        {"glob_20",1u}, /* 58 */
        {"helic_10",31u}, /* 55, 65, 66, 67, 77 */
        {"helic_20",1u}, /* 40 */
        {"ile_10",1u}, /* 34 */
        {"learn_30",3u}, /* 47, 48 */
        {"learn_31",3u}, /* 38, 77 */
        {"learn_40",15u}, /* 37, 50, 51, 78 */
        {"learn_60",1u}, /* 48 */
        {"mine_10",1u}, /* 34 */
        {"morb_00",127u}, /* 43, 46, 59, 60, 61, 62, 73 */
        {"morb_10",511u}, /* 62, 64, 68, 79, 92, 110, 135, 136, 137 */
        {"morb_20",1u}, /* 41 */
        {"nave_10",7u}, /* 146, 147, 161 */
        {"nave_15",7u}, /* 83, 84, 103 */
        {"nave_20",7u}, /* 102, 103, 104 */
        {"plum_00",63u}, /* 64, 65, 66, 72, 134, 143 */
        {"plum_10",15u}, /* 93, 94, 112, 205 */
        {"plum_20",127u}, /* 33, 34, 35, 51, 52, 53, 109 */
        {"rodeo_10",1u}, /* 45 */
        {"seat_10",1u}, /* 41 */
        {"seat_11",1u}, /* 53 */
        {"ski_10",1u}, /* 50 */
        {"vulca_10",511u}, /* 64, 65, 71, 72, 73, 74, 78, 88, 92 */
        {"vulca_20",31u}, /* 42, 56, 57, 58, 64 */
        {"water_10",1u}, /* 26 */
        {"water_20",1u}, /* 30 */
        {"whale_00",3u}, /* 87, 88 */
        {"whale_05",1u}, /* 54 */
        {"whale_10",1u}, /* 28 */
    };
    unsigned i;
    for (i=0;i<sizeof maps/sizeof maps[0];++i)
        if (oso_checkpoint_map(maps[i].name,level)) return maps[i].bits;
    return 0;
}

static const char *oso_marker_version(const char *level)
{
    return !_stricmp(level,"Learn_30") ? "LM01" : "LM02";
}

static int oso_marker_save_header(OsoSaved *data)
{
#ifndef OSO_CONTACT_GUEST
    char *name=data->h.level;
    unsigned allowed=oso_marker_allowed(name);
    if (allowed && oso_saved_osc8(data)) {
        unsigned mask=oso_marker_hidden_mask();
        if (mask & ~allowed) return 0;
        if (mask) {
            memcpy(name+24,oso_marker_version(name),4);
            name[28]=(char)(mask & 255u);
            name[29]=(char)(mask >> 8);
        }
    }
#endif
    return 1;
}

static int oso_marker_read_header(const OsoSaved *data,const char level[32],unsigned *mask)
{
    const unsigned char *p=(const unsigned char *)data->h.level;
    unsigned allowed,value;
    *mask=0;
    if (oso_checkpoint_map(data->h.level,level)) return 1;
    allowed=oso_marker_allowed(level);
    if (!allowed || !oso_saved_osc8(data) || memcmp(p+24,oso_marker_version(level),4) ||
        p[30] || p[31]) return 0;
    value=p[28]+256u*p[29];
    if (!value || (value & ~allowed)) return 0;
    {
        char name[32]={0};
        memcpy(name,p,24);
        if (!oso_checkpoint_map(name,level)) return 0;
    }
    *mask=value;
    return 1;
}

static void oso_marker_commit_header(const char *level,unsigned mask)
{
#ifndef OSO_CONTACT_GUEST
    /* Replace even with zero on rollback. No inherited facts from a
     * rejected primary or another live allocation. */
    char selected[32]={0};
    if (level && strlen(level)<sizeof selected && !_stricmp(level,g_stEngineStructure.szLevelName)) {
        strcpy(selected,level);
        if (oso_marker_allowed(selected)) oso_marker_restore_hidden(mask);
    }
#endif
}

static int oso_checkpoint_capture_checked(unsigned long key,unsigned marker,
    int (*check)(const OsoSaved *,unsigned))
{
    static OsoSaved data;
    uint32_t hash;
    char path[4096], tmp[4096];
    FILE *out;
    int ok;
    int bundle=!_stricmp(g_stEngineStructure.szLevelName,"GLob_10");
    if (!key || !oso_saved_path(path,bundle?"pair":"bin") ||
        !oso_saved_path(tmp,bundle?"pending":"tmp")) return 0;
    if (!bundle) oso_save_survey("CAPTURE");
    memset(&data,0,sizeof data);
    memcpy(data.h.magic,"OSC1",4);
    strcpy(data.h.level,g_stEngineStructure.szLevelName);
    data.h.key=key;
    data.h.lums=oso_lum_contacts();
    data.h.cages=oso_cage_contacts();
    data.h.yellow=oso_yellow_count();
    if (!oso_saved_actors(&data,0,0) || !oso_saved_scalars(&data,0)) return 0;
#ifdef OSO_CP_ENEMY
    if (!oso_saved_bindings(&data,NULL,NULL)) return 0;
#endif
    if (!oso_saved_cage_owned(&data,1) || (data.yellow_counter[0] && !data.scripts)) return 0;
    if (data.yellow_counter[0]) memcpy(data.h.magic,"OSC7",4);
    else if (data.scripts) memcpy(data.h.magic,"OSC5",4);
    else if (data.bindings) memcpy(data.h.magic,"OSC4",4);
    else if (memcmp(data.h.magic,"OSC4",4)) {
        if (data.n) memcpy(data.h.magic,"OSC2",4);
        if (data.enemies) memcpy(data.h.magic,"OSC3",4);
    }
    if (!oso_generated_snapshot(&data)) return 0;
    if (oso_health_requested() && !oso_capture_checkpoint_health(&data)) return 0;
    if (!oso_marker_save_header(&data)) return 0;
    if (check && !check(&data,marker)) return 0;
    hash=oso_saved_hash(&data);
    out=fopen(tmp,"wb");
    if (!out) return 0;
    ok=(!bundle || fprintf(out,"%s\n",oso_glob_row)==(int)strlen(oso_glob_row)+1) &&
       fwrite(&data.h,sizeof data.h,1,out)==1 &&
       fwrite(data.items,sizeof data.items[0],data.h.count,out)==data.h.count &&
       (!(data.n || data.enemies || data.scripts) || (fwrite(&data.n,4,1,out)==1 &&
        fwrite(data.scalar,sizeof(OsoScalar),data.n,out)==data.n)) &&
       (!(data.enemies || data.bindings || data.scripts) || (fwrite(&data.enemies,4,1,out)==1 &&
        fwrite(data.enemy,sizeof(OsoSavedEnemy),data.enemies,out)==data.enemies)) &&
       (!oso_saved_v4(&data) || (fwrite(&data.bindings,4,1,out)==1 &&
        fwrite(data.binding,sizeof(OsoSavedBinding),data.bindings,out)==data.bindings)) &&
       oso_write_scripts(out,&data) &&
       oso_write_awards(out,&data) &&
       (!oso_saved_osc8(&data) || fwrite(data.health,sizeof data.health,1,out)==1) &&
       fwrite(&hash,sizeof hash,1,out)==1 && (!bundle || oso_glob_seal(out,hash));
    if (fclose(out) || !ok ||
        !MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        remove(tmp);
        return 0;
    }
#ifdef OSO_WIPE_RUNTIME_H
    if (bundle) {
        oso_wipe_row_size=strlen(oso_glob_row)+1;
        memcpy(oso_wipe_row,oso_glob_row,oso_wipe_row_size);
        oso_wipe_row[oso_wipe_row_size-1]='\n';
    }
    oso_wipe_anchor(&oso_wipe_candidate,&data,hash);
#endif
    if (bundle) oso_save_survey("CAPTURE");
    oso_saved_log(&data,0);
    return 1;
}

static int oso_checkpoint_capture(unsigned long key)
{
    return oso_checkpoint_capture_checked(key,0,NULL);
}

/* An early read is eligible only for a simple full snapshot with exactly
 * the native protagonist's three registered health bytes. Zero current HP
 * is legal on PlayerIsDeadWithPlacement. Never preview those health bytes. */
static int oso_preview_eligible(const OsoSaved *data, MS_tdxHandleToStandardGame hero)
{
#if defined(OSO_CP_ENEMY) && defined(OSO_CREDIT_H)
    SAI_tdxHandleToListEntry e;
    const void *hp[3];
    unsigned i=0;
    if (oso_saved_osc8(data)) {
#ifdef OSO_OSC8_RUNTIME
        unsigned char *table[3];
        return hero && hero==oso_health_fixed(table) && !oso_sim &&
               !data->h.count && !data->h.lums && !data->h.cages &&
               data->h.yellow==-1 && !data->enemies && !data->bindings && data->n==3;
#else
        return 0;
#endif
    }
    if (!hero || memcmp(data->h.magic,"OSC5",4) || data->h.count || data->h.lums ||
        data->h.cages || data->h.yellow!=-1 || data->enemies || data->bindings ||
        data->n!=3 || !data->scalar[1].bytes[0] ||
        data->scalar[1].bytes[0]>data->scalar[0].bytes[0] ||
        data->scalar[2].bytes[0]>data->scalar[1].bytes[0]) return 0;
    hp[0]=&hero->ucHitPointsMaxMax;
    hp[1]=&hero->ucHitPointsMax;
    hp[2]=&hero->ucHitPoints;
    for (e=SAI_g_stInternalStructure.p_stFirstEntry;e;e=e->p_stNextEntry) {
        if (!(e->eFlags & SAI_eAllSaveMask) || (e->eFlags & SAI_C_TypesFlags)==SAI_eTypeXX)
            continue;
        if (i>=3 || e->ucMemoryLevel!=1 || e->p_vDataPointer!=hp[i++] ||
            e->eFlags!=(SAI_eType8|SAI_ePlayerSaveCurrentValue|SAI_eInitWhenPlayerGameSavedLoaded))
            return 0;
    }
    return i==3;
#else
    (void)data; (void)hero;
    return 0;
#endif
}

/* The link target can spell the same map in lowercase. Compare all
 * bytes, including zero padding, without changing the saved hash input. */
static int oso_checkpoint_map(const char saved[32],const char level[32])
{
    unsigned i;
    for (i=0;i<32;i++) {
        unsigned a=(unsigned char)saved[i], b=(unsigned char)level[i];
        if (a>='A' && a<='Z') a+='a'-'A';
        if (b>='A' && b<='Z') b+='a'-'A';
        if (a!=b) return 0;
    }
    return 1;
}

static int oso_checkpoint_failure(const char *phase)
{
    if (getenv("OSO_SAVE_SURVEY")) oso_save_survey(phase);
    return 0;
}

/* Only oso_cp_restore supplies placed_health, after validating CP1/CP2,
 * every occupied actor, position, sector and landing. Never store an
 * ambient "restored OSC8" bit across generations. */
typedef struct OsoEscortPlan OsoEscortPlan;
static int oso_checkpoint_restore_pair(unsigned long key, const char *suffix,
                                       MS_tdxHandleToStandardGame preview_hero,int *placed_health,
                                       int (*validate)(const OsoSaved *,OsoEscortPlan *),
                                       OsoEscortPlan *plan)
{
    static OsoSaved data;
    uint32_t hash;
    char path[4096], level[32] = {0};
    FILE *in;
    int ok;
    unsigned hidden_mask=0;
    if (!key || !oso_saved_path(path,suffix) || !(in=fopen(path,"rb"))) return 0;
    strcpy(level,g_stEngineStructure.szLevelName);
    memset(&data,0,sizeof data);
    ok=fread(&data.h,sizeof data.h,1,in)==1 &&
       (!memcmp(data.h.magic,"OSC1",4) || !memcmp(data.h.magic,"OSC2",4) ||
        !memcmp(data.h.magic,"OSC3",4) || oso_saved_v4(&data)) &&
       oso_marker_read_header(&data,level,&hidden_mask) && data.h.key==key &&
       data.h.count<=OSO_SAVED_MAX &&
       fread(data.items,sizeof data.items[0],data.h.count,in)==data.h.count &&
       (!memcmp(data.h.magic,"OSC1",4) || (fread(&data.n,4,1,in)==1 &&
        (data.n || memcmp(data.h.magic,"OSC2",4)) && data.n<=OSO_SCALAR_MAX &&
        fread(data.scalar,sizeof(OsoScalar),data.n,in)==data.n)) &&
       ((memcmp(data.h.magic,"OSC3",4) && !oso_saved_v4(&data)) ||
        (fread(&data.enemies,4,1,in)==1 &&
        (data.enemies || oso_saved_v4(&data)) && data.enemies<=OSO_SAVED_MAX &&
        fread(data.enemy,sizeof(OsoSavedEnemy),data.enemies,in)==data.enemies)) &&
       (!oso_saved_v4(&data) || (fread(&data.bindings,4,1,in)==1 &&
        (data.bindings || data.enemies || oso_saved_v5(&data)) &&
        data.bindings<=OSO_BIND_MAX &&
        fread(data.binding,sizeof(OsoSavedBinding),data.bindings,in)==data.bindings)) &&
       oso_read_scripts(in,&data) &&
       oso_read_awards(in,&data) &&
       (!oso_saved_osc8(&data) || fread(data.health,sizeof data.health,1,in)==1) &&
       fread(&hash,sizeof hash,1,in)==1 && hash==oso_saved_hash(&data) &&
       fgetc(in)==EOF && !ferror(in);
    if (fclose(in) || !ok) return oso_checkpoint_failure("INVALID_PAYLOAD");
#ifdef OSO_WIPE_RUNTIME_H
    if (getenv("OSO_WIPE_DELTA") &&
        (!oso_saved_osc8(&data) || preview_hero || strcmp(suffix,"bin"))) return 0;
#endif
    if (oso_saved_osc8(&data)) {
#ifdef OSO_OSC8_RUNTIME
        const char *restart=getenv("OSO_RESTART");
        uint64_t base=oso_health_epoch(getenv("OSO_TICK_BASE"));
#ifndef OSO_WIPE_RUNTIME_H
        if (getenv("OSO_WIPE_DELTA")) return 0;
#endif
        if (!oso_health_requested() || !restart || strcmp(restart,"1") ||
            base>UINT32_MAX || base<key || (!preview_hero && !placed_health) ||
            (preview_hero && (strcmp(suffix,"bin") ||
             (base!=key && !oso_health_observer_preview(data.health,sizeof data.health,base,key)))) ||
            (strcmp(suffix,"bin") && (strcmp(suffix,"previous") || base==key))) return 0;
#else
        return 0;
#endif
    } else if (data.n && !oso_saved_scalars(&data,1)) return oso_checkpoint_failure("INVALID_SCALARS");
    if (validate && !validate(&data,plan)) return oso_checkpoint_failure("INVALID_ESCORT");
    if (preview_hero) {
        if (!oso_preview_eligible(&data,preview_hero) || !oso_saved_actors(&data,2,0)) return 0;
        oso_world_preview.death=!oso_saved_osc8(&data) && !data.scalar[2].bytes[0];
        oso_world_preview.hash=hash;
        return 1;
    }
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_anchor(&oso_wipe_candidate,&data,hash);
#endif
    if (!oso_saved_actors(&data,1,0)) return oso_checkpoint_failure("INVALID_ACTORS");
    if (placed_health) *placed_health=oso_saved_osc8(&data);
    if (placed_health && validate && plan) oso_marker_commit_header(level,hidden_mask);
    oso_restored_hash=hash;
    oso_save_survey("RESTORED");
    oso_saved_log(&data,1);
    return 1;
}
static int oso_checkpoint_restore_mode(unsigned long key, const char *suffix,
                                       MS_tdxHandleToStandardGame preview_hero)
{
    return oso_checkpoint_restore_pair(key,suffix,preview_hero,NULL,NULL,NULL);
}
static int oso_checkpoint_restore_from(unsigned long key, const char *suffix)
{
    return oso_checkpoint_restore_mode(key,suffix,NULL);
}
static int oso_checkpoint_restore(unsigned long key)
{
    return oso_checkpoint_restore_from(key,"bin");
}
#endif
