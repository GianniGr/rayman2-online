/* Included once in GameEng.c. Engine owns all data. No addresses cross the wire. */
#ifndef OSO_ENTITIES_H
#define OSO_ENTITIES_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "GAM/ObjType.h"
#include "GAM/Objinit.h"
#include "GAM/Family.h"
#include "GAM/Actions/Dynam.h"
#include "MEC/MecBase.h"
#include "MEC/MEC.h"
#include "MEC/MECTools.h"
#include "oso_net.h"
#include "oso_interaction_policy.h"
#include "oso_fixed_alw.h"

extern void *oso_actor2(void);
extern void *oso_player_actor(int seat);
extern int oso_player_position(int seat, double *x, double *y, double *z);
extern int oso_health(int slot, int *maximum);
extern int oso_bound_interaction(void *actor);
extern int oso_world_interaction(void *actor, unsigned carrier);
extern void oso_apply_interaction(void *actor, unsigned bits);
extern int oso_replicated_enemy(void *actor);
extern int oso_enemy_facing(void *actor);
extern void oso_enemy_positioned(void *actor, unsigned long tick);
extern int oso_seat(void);
extern unsigned long oso_snapshot_tick(void);
extern unsigned long oso_snapshot_epoch(void);
extern const char *oso_level(void);
static int oso_linked_button(void *actor,unsigned index);
static OsoGuestSwitch oso_guest_switch;
static OsoGuestSwitch oso_ly_applied;
#if defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
static OsoGuestSwitch oso_lum_world;
#endif
/* Learn_30's Boolean and persistent gate bit travel in WORLD and CELLS,
 * respectively. Stage the host's actual gate pose until CELLS commits. */
static struct {
    OsoGuestSwitch frame;
    unsigned tag;
    int active;
    MTH3D_tdstVector pos;
} oso_learn_switch;
static unsigned oso_learn_gate_frame(unsigned long tick,int seat,unsigned tag,int open);
static void oso_settle_barrel(void);
static unsigned char oso_script_actions[65536];

static int oso_has_script_action(MS_tdxHandleToStandardGame s)
{
    return s && s->otObjectPersonalType >= 0 && s->otObjectPersonalType < 65536 &&
           oso_script_action_tag(oso_script_actions[s->otObjectPersonalType],s->ucMiscFlags);
}
static void oso_pool_sample(unsigned long tick);
static void oso_probe_lum(void);
extern unsigned long oso_scene_id(void);

extern uint64_t oso_actor_generation(int seat);
extern int oso_control_sequence(void);
#define OSO_PLATFORM_ENGINE
#include "oso_platform.h"
#undef OSO_PLATFORM_ENGINE
extern const char *oso_platform_frame(unsigned long);
extern void *oso_live_support(unsigned seat);
static OsoPassengerFrame oso_passengers;

static int oso_read_basis(POS_tdstCompletePosition *m,short q[6])
{
    MTH3D_tdstVector x,y,z;
    POS_fn_vGetRotationMatrix(m,&x,&y,&z);
    double v[9]={x.xX,x.xY,x.xZ,y.xX,y.xY,y.xZ,z.xX,z.xY,z.xZ};
    return oso_rotation_pack(q,v);
}

#define OSO_ENTITY_CAP 192
#define OSO_WORLD_BYTES 8192
#define OSO_COORD_LIMIT 1000000.0
typedef struct {
    long id;
    char family[16], model[16];
    int flags, hp, maximum, interaction, priority, platform, facing;
    unsigned riders,cast_pose;
    unsigned pose_site,pose_clip,pose_number;
    short rotation[6];
    MTH3D_tdstVector pos;
} OsoEntity;
#ifdef RAYMAN2_REGRESS
static int oso_plum_mirror_detail(HIE_tdstSuperObject *,int);
#define OSO_OLD_TIMERS
static void oso_old_reset(void);
static void oso_old_begin(void);
#define OSO_OLD_PLATES
static void oso_old_sample(HIE_tdstSuperObject *,OsoEntity *);
static void oso_old_linked(HIE_tdstSuperObject *,int);
static void oso_old_apply(const char *,const OsoEntity *,long,unsigned long);
static void oso_cs_publish(int *);
static int oso_chase_id(MS_tdxHandleToStandardGame);
#ifdef OSO_BAST_FALL_VIEW
static int oso_fall_stored(HIE_tdstSuperObject *,MS_tdxHandleToStandardGame);
#endif
static int oso_chase_detail(HIE_tdstSuperObject *,int);
static void oso_chase_apply(const char *,const OsoEntity *,long,unsigned long);
static int oso_cs_reserved(MS_tdxHandleToStandardGame);
static int oso_cs_role(MS_tdxHandleToStandardGame);
static int oso_cs_due(HIE_tdstSuperObject *);
static int oso_cs_kill_guard(HIE_tdstSuperObject *);
static int oso_cs_hazard(HIE_tdstSuperObject *);
static unsigned oso_cs_live(HIE_tdstSuperObject **,unsigned);
static void oso_cs_apply(const char *,const OsoEntity *,long,unsigned long,long);
static void oso_cs_reset(void);
static void oso_cs_owned(unsigned long,const uint32_t *);
static int oso_plum_mirror_apply(HIE_tdstSuperObject *,OsoEntity *,
                                 const char *,unsigned long,long);
#endif

#ifdef RAYMAN2_REGRESS
#define OSO_BAST10_ENABLED
static int oso_bast10_id(HIE_tdstSuperObject *);
static int oso_bast10_input(HIE_tdstSuperObject *);
static void oso_bast10_forget(void *);
static void oso_bast10_world(OsoEntity *,long,unsigned long,const char *);
static int oso_carmen_id(MS_tdxHandleToStandardGame);
static void oso_carmen_publish(int *);
static void oso_carmen_owned(unsigned long,const uint32_t *);
static int oso_island_id(HIE_tdstSuperObject *);
static void oso_island_reset(void);
static void oso_island_world(OsoEntity *,long,unsigned long,const char *);
#endif

static MS_tdxHandleToStandardGame oso_std(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj;
    if (!so || so->ulTypeOfLinkedObject != HIE_C_ulActor) return NULL;
    obj = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
    return obj ? obj->h_StandardGame : NULL;
}

static int oso_name_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static void oso_type_label(char *label, long index, int model)
{
    tdhHandleToObjectTypeElement type = model
        ? LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hModelType)
        : LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hFamilyType);
    int n = 0;
    while (type && index > 0) {
        type = LST2_M_DynamicGetNextElement(type);
        --index;
    }
    if (type && index == 0 && type->szName) {
        while (n < 15 && type->szName[n]) {
            char c = type->szName[n];
            label[n++] = oso_name_char(c) ? c : '_';
        }
    }
    if (!n) label[n++] = '_';
    label[n] = 0;
}

static int oso_coord(double v)
{
    /* Comparisons reject NaNs and infinities as well. */
    return v >= -OSO_COORD_LIMIT && v <= OSO_COORD_LIMIT;
}

static int oso_shell_proxy_guard(HIE_tdstSuperObject *so);
static int oso_ski_view_guard(HIE_tdstSuperObject *so);
static int oso_mine_view_guard(HIE_tdstSuperObject *so);
static int oso_razor_view_guard(HIE_tdstSuperObject *so);
static int oso_world_actor(HIE_tdstSuperObject *so, HIE_tdstSuperObject *second)
{
    MS_tdxHandleToStandardGame s;
    if (so == g_stEngineStructure.g_hMainActor || so == second ||
        oso_shell_proxy_guard(so) || oso_ski_view_guard(so) || oso_mine_view_guard(so) ||
        oso_razor_view_guard(so) ||
        so == oso_player_actor(1) || so == oso_player_actor(2) ||
        so == oso_player_actor(3) || so == oso_player_actor(4)) return 0;
    s = oso_std(so);
    return s && oso_fixed_world_id(s->otObjectPersonalType, C_AlwaysObjectType,
                                   s->ucMiscFlags & GAM_C_Always) &&
           s->otObjectFamilyType >= 0 && s->otObjectModelType >= 0 &&
           !HIE_fn_SO_bIsSuperimposed(so) && !CAM_fn_bSuperObjectIsACamera(so);
}

#include "oso_teensie_animation.h"

static int oso_learn_pair_id(MS_tdxHandleToStandardGame s)
{
    if (!s || (s->otObjectPersonalType!=30 && s->otObjectPersonalType!=31) ||
        strcmp(g_stEngineStructure.szLevelName,"Learn_30") ||
        s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded || (s->ucMiscFlags&GAM_C_Always))
        return 0;
    if (s->otObjectPersonalType==30)
        return s->otObjectFamilyType==17 && s->otObjectModelType==24 ? 31 : 0;
    return s->otObjectFamilyType==19 && s->otObjectModelType==25 ? 32 : 0;
}

static int oso_local_puzzle(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    if (s && oso_cask_id(g_stEngineStructure.szLevelName,s->otObjectPersonalType+1)) {
        char family[16],model[16];
        if (!oso_cask_type(s->otObjectPersonalType+1,s->otObjectFamilyType,s->otObjectModelType) ||
            fn_h_StandardGameGetSuperObject(s)!=so ||
            !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
            s->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
            s->eInitFlagWhenDeadOrTaken!=(s->otObjectPersonalType==39 ||
                s->otObjectPersonalType==70 || s->otObjectPersonalType==82 ?
                OI_WhenMapJustLoaded : OI_WhenPlayerIsDead)) return OSO_PUZZLE_NONE;
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        return oso_module_item(family,model) ? OSO_PUZZLE_BARREL : OSO_PUZZLE_NONE;
    }
    char family[16], model[16];
    if (!s) return OSO_PUZZLE_NONE;
    if (s->otObjectPersonalType>22) {
        int kind;
        int tomb=s->otObjectPersonalType==80 || s->otObjectPersonalType==81;
        if (tomb) {
            long offset=s->otObjectPersonalType-80;
            if (strcmp(g_stEngineStructure.szLevelName,"Morb_10") ||
                s->otObjectFamilyType!=27+offset || s->otObjectModelType!=39+offset)
                return OSO_PUZZLE_NONE;
            kind=OSO_PUZZLE_PANEL;
        } else if (s->otObjectPersonalType<29 || s->otObjectPersonalType>35) return OSO_PUZZLE_NONE;
        else if (!strcmp(g_stEngineStructure.szLevelName,"Water_10"))
            kind=oso_water_piece(s->otObjectPersonalType+1,s->otObjectFamilyType,s->otObjectModelType);
        else if (!strcmp(g_stEngineStructure.szLevelName,"Cask_10") &&
                 ((s->otObjectPersonalType==29 && s->otObjectFamilyType==14 && s->otObjectModelType==20) ||
                  (s->otObjectPersonalType==30 && s->otObjectFamilyType==15 && s->otObjectModelType==21)))
            kind=OSO_PUZZLE_PANEL;
        else return OSO_PUZZLE_NONE;
        if (!kind || fn_h_StandardGameGetSuperObject(s)!=so ||
            s->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
            s->eInitFlagWhenDeadOrTaken!=(tomb || kind==OSO_PUZZLE_BARREL ?
                OI_WhenPlayerIsDead : OI_WhenMapJustLoaded)) return OSO_PUZZLE_NONE;
    }
    if (s->otObjectPersonalType<18 ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2())) return OSO_PUZZLE_NONE;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    return oso_puzzle_kind(g_stEngineStructure.szLevelName,(long)s->otObjectPersonalType+1,family,model);
}

#include "oso_actor_pose.h"

static void oso_puzzle_log(const char *event, unsigned long tick, long id, unsigned seat, unsigned flags)
{
    const char *path=getenv("OSO_PUZZLE_LOG");
    FILE *out=path && *path ? fopen(path,"ab") : NULL;
    if (!out) return;
    fprintf(out,"PUZZLE %s %lu %ld %s %u %u\n",g_stEngineStructure.szLevelName,tick,id,event,seat,flags);
    fclose(out);
}

static int oso_entity_priority(const OsoEntity *e)
{
    if (e->priority==2) return -1;
    /* Active host-driven movement must not queue behind old tombstones. */
    if (e->priority || e->interaction) return 0;
    if (e->flags & GAM_C_DesactivateAtAll) return 1;
    if (strstr(e->family, "Lum") || strstr(e->model, "Lum") ||
        strstr(e->family, "pir") || strstr(e->model, "Pir") ||
        strstr(e->family, "Cage") || e->hp != e->maximum) return 1;
    return 2;
}

/* The skier's own HP belongs to VEHICLE. Do not copy it onto a hidden
 * adult or let a vacant P1's native stand-in supply a guest's health. */
static MS_tdxHandleToStandardGame oso_primary_health(void)
{
    extern int oso_ski_active(void);
    extern int oso_mine_active(void);
    extern int oso_razor_recovery_active(void);
    return oso_std((oso_ski_active() || oso_mine_active() || oso_razor_recovery_active()) ?
                   (HIE_tdstSuperObject *)oso_player_actor(1) :
                   g_stEngineStructure.g_hMainActor);
}

void oso_health_limits(FILE *out, unsigned long tick)
{
    MS_tdxHandleToStandardGame one = oso_primary_health();
    MS_tdxHandleToStandardGame two = oso_std((HIE_tdstSuperObject *)oso_actor2());
    if (getenv("OSO_PLAYERS") && atoi(getenv("OSO_PLAYERS")) > 2) {
        double p[2][3] = {{0}};
        unsigned mask=0, health[2]={0}, limit[2]={0};
        int i;
        for (i=0;i<2;++i) {
            double x,y,z;
            MS_tdxHandleToStandardGame st = oso_std((HIE_tdstSuperObject *)oso_player_actor(i+3));
            if (!st || !oso_player_position(i+3,&x,&y,&z) ||
                !oso_coord(x) || !oso_coord(y) || !oso_coord(z)) continue;
            p[i][0]=x; p[i][1]=y; p[i][2]=z;
            mask |= 4u<<i;
            health[i]=st->ucHitPoints;
            limit[i]=st->ucHitPointsMax < health[i] ? health[i] : st->ucHitPointsMax;
        }
        fprintf(out,"EXTRA %lu %u %.9g %.9g %.9g %u %u %.9g %.9g %.9g %u %u\n",tick,mask,
            p[0][0],p[0][1],p[0][2],health[0],limit[0],p[1][0],p[1][1],p[1][2],health[1],limit[1]);
    }
    fprintf(out,"SCENE %lu %lu\n",tick,oso_scene_id());
    fprintf(out,"MAXHP %lu %u %u\n",tick,
            one ? (unsigned)one->ucHitPointsMax : 0u,
            two ? (unsigned)two->ucHitPointsMax : 0u);
}

#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
static void oso_guide_display_publish(FILE *,unsigned long,const OsoEntity *,int);
#endif
#if defined(RAYMAN2_REGRESS) && defined(_DLL_COMPILATION_MODE) && \
    !defined(OSO_CONTACT_GUEST) && !defined(OSO_SCENE_AUDIO_GUEST)
static void oso_drop_publish(FILE *,unsigned long);
#endif
#if defined(RAYMAN2_REGRESS) && defined(_DLL_COMPILATION_MODE) && \
    !defined(OSO_CONTACT_GUEST) && !defined(OSO_SCENE_AUDIO_GUEST)
static void oso_pending_publish(FILE *,unsigned long);
#endif
/* Only canonical fixed-parent WORLD rows may carry an M1 suffix. No
 * interaction bits, pose IDs, inferred credit or pool identifiers. */
/* Fixed parents, sorted by map and numeric personal ID. The local index
 * is also the save bit. No pool slot or saved WORLD timestamp is a site ID. */
#define P666_CAP 9
typedef struct {
    const char *level;
    int count,uid,family,model,reset,prototype,child;
    float x,y,z;
    const char *prefix,*row[4];
} P666Site;
static const P666Site p666_sites[]={
    {"Bast_10",3,36,21,28,0,13,12,50.1046906f,85.3295975f,-12.3591013f," 36,",
     {" 36,GenCheckpoint,CHR_CheckP,14,0,0,50.1047,85.3296,-12.3591",
      " 36,GenCheckpoint,CHR_CheckP,46,0,0,50.1047,85.3296,-12.3591",
      " 36,GenCheckpoint,CHR_CheckP,10,0,0,50.1047,85.3296,-12.3591",
      " 36,GenCheckpoint,CHR_CheckP,42,0,0,50.1047,85.3296,-12.3591"}},
    {"Bast_10",3,40,21,28,0,13,12,27.4492989f,-26.5800018f,-25.5739288f," 40,",
     {" 40,GenCheckpoint,CHR_CheckP,14,0,0,27.4493,-26.58,-25.5739",
      " 40,GenCheckpoint,CHR_CheckP,46,0,0,27.4493,-26.58,-25.5739",
      " 40,GenCheckpoint,CHR_CheckP,10,0,0,27.4493,-26.58,-25.5739",
      " 40,GenCheckpoint,CHR_CheckP,42,0,0,27.4493,-26.58,-25.5739"}},
    {"Bast_10",3,54,21,28,0,13,12,98.3021698f,42.0925789f,-40.8808174f," 54,",
     {" 54,GenCheckpoint,CHR_CheckP,14,0,0,98.3022,42.0926,-40.8808",
      " 54,GenCheckpoint,CHR_CheckP,46,0,0,98.3022,42.0926,-40.8808",
      " 54,GenCheckpoint,CHR_CheckP,10,0,0,98.3022,42.0926,-40.8808",
      " 54,GenCheckpoint,CHR_CheckP,42,0,0,98.3022,42.0926,-40.8808"}},
    {"Bast_20",3,75,30,43,3,13,12,48.3275566f,43.2070236f,-79.8624725f," 75,",
     {" 75,GenCheckpoint,CHR_CheckP,14,0,0,48.3276,43.207,-79.8625",
      " 75,GenCheckpoint,CHR_CheckP,46,0,0,48.3276,43.207,-79.8625",
      " 75,GenCheckpoint,CHR_CheckP,10,0,0,48.3276,43.207,-79.8625",
      " 75,GenCheckpoint,CHR_CheckP,42,0,0,48.3276,43.207,-79.8625"}},
    {"Bast_20",3,76,30,43,3,13,12,97.3340454f,-23.6226273f,2.64831305f," 76,",
     {" 76,GenCheckpoint,CHR_CheckP,14,0,0,97.334,-23.6226,2.64831",
      " 76,GenCheckpoint,CHR_CheckP,46,0,0,97.334,-23.6226,2.64831",
      " 76,GenCheckpoint,CHR_CheckP,10,0,0,97.334,-23.6226,2.64831",
      " 76,GenCheckpoint,CHR_CheckP,42,0,0,97.334,-23.6226,2.64831"}},
    {"Bast_20",3,99,30,43,3,13,12,60.4402924f,-32.9494438f,-79.5152283f," 99,",
     {" 99,GenCheckpoint,CHR_CheckP,14,0,0,60.4403,-32.9494,-79.5152",
      " 99,GenCheckpoint,CHR_CheckP,46,0,0,60.4403,-32.9494,-79.5152",
      " 99,GenCheckpoint,CHR_CheckP,10,0,0,60.4403,-32.9494,-79.5152",
      " 99,GenCheckpoint,CHR_CheckP,42,0,0,60.4403,-32.9494,-79.5152"}},
    {"Bast_22",1,30,19,23,3,12,11,183.856262f,-59.7910995f,-47.6557808f," 30,",
     {" 30,GenCheckpoint,CHR_CheckP,14,0,0,183.856,-59.7911,-47.6558",
      " 30,GenCheckpoint,CHR_CheckP,46,0,0,183.856,-59.7911,-47.6558",
      " 30,GenCheckpoint,CHR_CheckP,10,0,0,183.856,-59.7911,-47.6558",
      " 30,GenCheckpoint,CHR_CheckP,42,0,0,183.856,-59.7911,-47.6558"}},
    {"Cask_10",2,46,21,30,3,13,12,79.6576767f,-2.73745203f,-2.17379189f," 46,",
     {" 46,GenCheckpoint,CHR_CheckP,14,0,0,79.6577,-2.73745,-2.17379",
      " 46,GenCheckpoint,CHR_CheckP,46,0,0,79.6577,-2.73745,-2.17379",
      " 46,GenCheckpoint,CHR_CheckP,10,0,0,79.6577,-2.73745,-2.17379",
      " 46,GenCheckpoint,CHR_CheckP,42,0,0,79.6577,-2.73745,-2.17379"}},
    {"Cask_10",2,74,21,30,3,13,12,267.533173f,-35.0114059f,-7.80187893f," 74,",
     {" 74,GenCheckpoint,CHR_CheckP,14,0,0,267.533,-35.0114,-7.80188",
      " 74,GenCheckpoint,CHR_CheckP,46,0,0,267.533,-35.0114,-7.80188",
      " 74,GenCheckpoint,CHR_CheckP,10,0,0,267.533,-35.0114,-7.80188",
      " 74,GenCheckpoint,CHR_CheckP,42,0,0,267.533,-35.0114,-7.80188"}},
    {"Cask_30",2,55,28,37,0,17,16,-39.7015076f,54.951992f,20.5494003f," 55,",
     {" 55,GenCheckpoint,CHR_CheckP,14,0,0,-39.7015,54.952,20.5494",
      " 55,GenCheckpoint,CHR_CheckP,46,0,0,-39.7015,54.952,20.5494",
      " 55,GenCheckpoint,CHR_CheckP,10,0,0,-39.7015,54.952,20.5494",
      " 55,GenCheckpoint,CHR_CheckP,42,0,0,-39.7015,54.952,20.5494"}},
    {"Cask_30",2,56,28,37,0,17,16,-18.5147495f,-257.334106f,14.4727507f," 56,",
     {" 56,GenCheckpoint,CHR_CheckP,14,0,0,-18.5147,-257.334,14.4728",
      " 56,GenCheckpoint,CHR_CheckP,46,0,0,-18.5147,-257.334,14.4728",
      " 56,GenCheckpoint,CHR_CheckP,10,0,0,-18.5147,-257.334,14.4728",
      " 56,GenCheckpoint,CHR_CheckP,42,0,0,-18.5147,-257.334,14.4728"}},
    {"Chase_10",5,59,25,34,0,16,15,-34.4082603f,123.307549f,39.9847183f," 59,",
     {" 59,GenCheckpoint,CHR_CheckP,14,0,0,-34.4083,123.308,39.9847",
      " 59,GenCheckpoint,CHR_CheckP,46,0,0,-34.4083,123.308,39.9847",
      " 59,GenCheckpoint,CHR_CheckP,10,0,0,-34.4083,123.308,39.9847",
      " 59,GenCheckpoint,CHR_CheckP,42,0,0,-34.4083,123.308,39.9847"}},
    {"Chase_10",5,85,25,34,0,16,15,-35.8940125f,-49.8100052f,24.8934364f," 85,",
     {" 85,GenCheckpoint,CHR_CheckP,14,0,0,-35.894,-49.81,24.8934",
      " 85,GenCheckpoint,CHR_CheckP,46,0,0,-35.894,-49.81,24.8934",
      " 85,GenCheckpoint,CHR_CheckP,10,0,0,-35.894,-49.81,24.8934",
      " 85,GenCheckpoint,CHR_CheckP,42,0,0,-35.894,-49.81,24.8934"}},
    {"Chase_10",5,114,25,34,0,16,15,105.729202f,72.0089798f,20.8553772f," 114,",
     {" 114,GenCheckpoint,CHR_CheckP,14,0,0,105.729,72.009,20.8554",
      " 114,GenCheckpoint,CHR_CheckP,46,0,0,105.729,72.009,20.8554",
      " 114,GenCheckpoint,CHR_CheckP,10,0,0,105.729,72.009,20.8554",
      " 114,GenCheckpoint,CHR_CheckP,42,0,0,105.729,72.009,20.8554"}},
    {"Chase_10",5,115,25,34,0,16,15,107.763405f,103.865593f,32.5157585f," 115,",
     {" 115,GenCheckpoint,CHR_CheckP,14,0,0,107.763,103.866,32.5158",
      " 115,GenCheckpoint,CHR_CheckP,46,0,0,107.763,103.866,32.5158",
      " 115,GenCheckpoint,CHR_CheckP,10,0,0,107.763,103.866,32.5158",
      " 115,GenCheckpoint,CHR_CheckP,42,0,0,107.763,103.866,32.5158"}},
    {"Chase_10",5,124,25,34,0,16,15,-52.4706612f,28.258482f,41.2365723f," 124,",
     {" 124,GenCheckpoint,CHR_CheckP,14,0,0,-52.4707,28.2585,41.2366",
      " 124,GenCheckpoint,CHR_CheckP,46,0,0,-52.4707,28.2585,41.2366",
      " 124,GenCheckpoint,CHR_CheckP,10,0,0,-52.4707,28.2585,41.2366",
      " 124,GenCheckpoint,CHR_CheckP,42,0,0,-52.4707,28.2585,41.2366"}},
    {"Chase_22",3,40,19,26,0,15,14,-70.7100754f,131.384827f,-14.8307285f," 40,",
     {" 40,GenCheckpoint,CHR_CheckP,14,0,0,-70.7101,131.385,-14.8307",
      " 40,GenCheckpoint,CHR_CheckP,46,0,0,-70.7101,131.385,-14.8307",
      " 40,GenCheckpoint,CHR_CheckP,10,0,0,-70.7101,131.385,-14.8307",
      " 40,GenCheckpoint,CHR_CheckP,42,0,0,-70.7101,131.385,-14.8307"}},
    {"Chase_22",3,65,19,26,0,15,14,14.9972973f,167.430695f,-16.0911484f," 65,",
     {" 65,GenCheckpoint,CHR_CheckP,14,0,0,14.9973,167.431,-16.0911",
      " 65,GenCheckpoint,CHR_CheckP,46,0,0,14.9973,167.431,-16.0911",
      " 65,GenCheckpoint,CHR_CheckP,10,0,0,14.9973,167.431,-16.0911",
      " 65,GenCheckpoint,CHR_CheckP,42,0,0,14.9973,167.431,-16.0911"}},
    {"Chase_22",3,84,19,26,0,15,14,-20.6112747f,97.2009125f,-13.8021116f," 84,",
     {" 84,GenCheckpoint,CHR_CheckP,14,0,0,-20.6113,97.2009,-13.8021",
      " 84,GenCheckpoint,CHR_CheckP,46,0,0,-20.6113,97.2009,-13.8021",
      " 84,GenCheckpoint,CHR_CheckP,10,0,0,-20.6113,97.2009,-13.8021",
      " 84,GenCheckpoint,CHR_CheckP,42,0,0,-20.6113,97.2009,-13.8021"}},
    {"Earth_10",4,19,14,18,0,13,12,-15407.4365f,3403.11377f,-7295.42969f," 19,",
     {" 19,GenCheckpoint,CHR_CheckP,14,0,0,-15407.4,3403.11,-7295.43",
      " 19,GenCheckpoint,CHR_CheckP,46,0,0,-15407.4,3403.11,-7295.43",
      " 19,GenCheckpoint,CHR_CheckP,10,0,0,-15407.4,3403.11,-7295.43",
      " 19,GenCheckpoint,CHR_CheckP,42,0,0,-15407.4,3403.11,-7295.43"}},
    {"Earth_10",4,36,14,18,0,13,12,-15799.7402f,3410.14526f,-7283.13867f," 36,",
     {" 36,GenCheckpoint,CHR_CheckP,14,0,0,-15799.7,3410.15,-7283.14",
      " 36,GenCheckpoint,CHR_CheckP,46,0,0,-15799.7,3410.15,-7283.14",
      " 36,GenCheckpoint,CHR_CheckP,10,0,0,-15799.7,3410.15,-7283.14",
      " 36,GenCheckpoint,CHR_CheckP,42,0,0,-15799.7,3410.15,-7283.14"}},
    {"Earth_10",4,37,14,18,0,13,12,-15781.1758f,3428.09497f,-7259.48535f," 37,",
     {" 37,GenCheckpoint,CHR_CheckP,14,0,0,-15781.2,3428.09,-7259.49",
      " 37,GenCheckpoint,CHR_CheckP,46,0,0,-15781.2,3428.09,-7259.49",
      " 37,GenCheckpoint,CHR_CheckP,10,0,0,-15781.2,3428.09,-7259.49",
      " 37,GenCheckpoint,CHR_CheckP,42,0,0,-15781.2,3428.09,-7259.49"}},
    {"Earth_10",4,38,14,18,0,13,12,-15517.7002f,3436.30884f,-7300.77588f," 38,",
     {" 38,GenCheckpoint,CHR_CheckP,14,0,0,-15517.7,3436.31,-7300.78",
      " 38,GenCheckpoint,CHR_CheckP,46,0,0,-15517.7,3436.31,-7300.78",
      " 38,GenCheckpoint,CHR_CheckP,10,0,0,-15517.7,3436.31,-7300.78",
      " 38,GenCheckpoint,CHR_CheckP,42,0,0,-15517.7,3436.31,-7300.78"}},
    {"Earth_20",3,80,22,34,0,14,13,-15579.6729f,3382.32446f,-7294.67773f," 80,",
     {" 80,GenCheckpoint,CHR_CheckP,14,0,0,-15579.7,3382.32,-7294.68",
      " 80,GenCheckpoint,CHR_CheckP,46,0,0,-15579.7,3382.32,-7294.68",
      " 80,GenCheckpoint,CHR_CheckP,10,0,0,-15579.7,3382.32,-7294.68",
      " 80,GenCheckpoint,CHR_CheckP,42,0,0,-15579.7,3382.32,-7294.68"}},
    {"Earth_20",3,81,22,34,0,14,13,-15513.0889f,3443.91187f,-7331.76367f," 81,",
     {" 81,GenCheckpoint,CHR_CheckP,14,0,0,-15513.1,3443.91,-7331.76",
      " 81,GenCheckpoint,CHR_CheckP,46,0,0,-15513.1,3443.91,-7331.76",
      " 81,GenCheckpoint,CHR_CheckP,10,0,0,-15513.1,3443.91,-7331.76",
      " 81,GenCheckpoint,CHR_CheckP,42,0,0,-15513.1,3443.91,-7331.76"}},
    {"Earth_20",3,82,22,34,0,14,13,-15363.2061f,3474.19556f,-7421.76025f," 82,",
     {" 82,GenCheckpoint,CHR_CheckP,14,0,0,-15363.2,3474.2,-7421.76",
      " 82,GenCheckpoint,CHR_CheckP,46,0,0,-15363.2,3474.2,-7421.76",
      " 82,GenCheckpoint,CHR_CheckP,10,0,0,-15363.2,3474.2,-7421.76",
      " 82,GenCheckpoint,CHR_CheckP,42,0,0,-15363.2,3474.2,-7421.76"}},
    {"Earth_30",3,58,23,30,0,16,15,-15319.9502f,3361.00806f,-7411.57275f," 58,",
     {" 58,GenCheckpoint,CHR_CheckP,14,0,0,-15320,3361.01,-7411.57",
      " 58,GenCheckpoint,CHR_CheckP,46,0,0,-15320,3361.01,-7411.57",
      " 58,GenCheckpoint,CHR_CheckP,10,0,0,-15320,3361.01,-7411.57",
      " 58,GenCheckpoint,CHR_CheckP,42,0,0,-15320,3361.01,-7411.57"}},
    {"Earth_30",3,59,23,30,0,16,15,-15297.4463f,3405.76147f,-7407.62207f," 59,",
     {" 59,GenCheckpoint,CHR_CheckP,14,0,0,-15297.4,3405.76,-7407.62",
      " 59,GenCheckpoint,CHR_CheckP,46,0,0,-15297.4,3405.76,-7407.62",
      " 59,GenCheckpoint,CHR_CheckP,10,0,0,-15297.4,3405.76,-7407.62",
      " 59,GenCheckpoint,CHR_CheckP,42,0,0,-15297.4,3405.76,-7407.62"}},
    {"Earth_30",3,60,23,30,0,16,15,-15239.9473f,3346.24292f,-7426.18945f," 60,",
     {" 60,GenCheckpoint,CHR_CheckP,14,0,0,-15239.9,3346.24,-7426.19",
      " 60,GenCheckpoint,CHR_CheckP,46,0,0,-15239.9,3346.24,-7426.19",
      " 60,GenCheckpoint,CHR_CheckP,10,0,0,-15239.9,3346.24,-7426.19",
      " 60,GenCheckpoint,CHR_CheckP,42,0,0,-15239.9,3346.24,-7426.19"}},
    {"GLob_10",2,56,29,41,0,14,13,16730.6211f,-3356.79907f,-18582.457f," 56,",
     {" 56,GenCheckpoint,CHR_CheckP,14,0,0,16730.6,-3356.8,-18582.5",
      " 56,GenCheckpoint,CHR_CheckP,46,0,0,16730.6,-3356.8,-18582.5",
      " 56,GenCheckpoint,CHR_CheckP,10,0,0,16730.6,-3356.8,-18582.5",
      " 56,GenCheckpoint,CHR_CheckP,42,0,0,16730.6,-3356.8,-18582.5"}},
    {"GLob_10",2,76,29,41,0,14,13,16807.25f,-3390.75195f,-18568.5234f," 76,",
     {" 76,GenCheckpoint,CHR_CheckP,14,0,0,16807.2,-3390.75,-18568.5",
      " 76,GenCheckpoint,CHR_CheckP,46,0,0,16807.2,-3390.75,-18568.5",
      " 76,GenCheckpoint,CHR_CheckP,10,0,0,16807.2,-3390.75,-18568.5",
      " 76,GenCheckpoint,CHR_CheckP,42,0,0,16807.2,-3390.75,-18568.5"}},
    {"GLob_20",1,58,33,43,0,13,12,16819.3398f,-3311.48364f,-18556.375f," 58,",
     {" 58,GenCheckpoint,CHR_CheckP,14,0,0,16819.3,-3311.48,-18556.4",
      " 58,GenCheckpoint,CHR_CheckP,46,0,0,16819.3,-3311.48,-18556.4",
      " 58,GenCheckpoint,CHR_CheckP,10,0,0,16819.3,-3311.48,-18556.4",
      " 58,GenCheckpoint,CHR_CheckP,42,0,0,16819.3,-3311.48,-18556.4"}},
    {"Helic_10",5,55,22,31,0,11,10,15.8664284f,55.5169678f,56.8950653f," 55,",
     {" 55,GenCheckpoint,CHR_CheckP,14,0,0,15.8664,55.517,56.8951",
      " 55,GenCheckpoint,CHR_CheckP,46,0,0,15.8664,55.517,56.8951",
      " 55,GenCheckpoint,CHR_CheckP,10,0,0,15.8664,55.517,56.8951",
      " 55,GenCheckpoint,CHR_CheckP,42,0,0,15.8664,55.517,56.8951"}},
    {"Helic_10",5,65,22,31,0,11,10,178.596588f,72.8838348f,54.040062f," 65,",
     {" 65,GenCheckpoint,CHR_CheckP,14,0,0,178.597,72.8838,54.0401",
      " 65,GenCheckpoint,CHR_CheckP,46,0,0,178.597,72.8838,54.0401",
      " 65,GenCheckpoint,CHR_CheckP,10,0,0,178.597,72.8838,54.0401",
      " 65,GenCheckpoint,CHR_CheckP,42,0,0,178.597,72.8838,54.0401"}},
    {"Helic_10",5,66,22,31,0,11,10,409.7883f,113.214363f,50.0817337f," 66,",
     {" 66,GenCheckpoint,CHR_CheckP,14,0,0,409.788,113.214,50.0817",
      " 66,GenCheckpoint,CHR_CheckP,46,0,0,409.788,113.214,50.0817",
      " 66,GenCheckpoint,CHR_CheckP,10,0,0,409.788,113.214,50.0817",
      " 66,GenCheckpoint,CHR_CheckP,42,0,0,409.788,113.214,50.0817"}},
    {"Helic_10",5,67,22,31,0,11,10,712.631958f,193.2211f,-25.2408905f," 67,",
     {" 67,GenCheckpoint,CHR_CheckP,14,0,0,712.632,193.221,-25.2409",
      " 67,GenCheckpoint,CHR_CheckP,46,0,0,712.632,193.221,-25.2409",
      " 67,GenCheckpoint,CHR_CheckP,10,0,0,712.632,193.221,-25.2409",
      " 67,GenCheckpoint,CHR_CheckP,42,0,0,712.632,193.221,-25.2409"}},
    {"Helic_10",5,77,22,31,0,11,10,2.30134797f,-1.30314696f,3.99326992f," 77,",
     {" 77,GenCheckpoint,CHR_CheckP,14,0,0,2.30135,-1.30315,3.99327",
      " 77,GenCheckpoint,CHR_CheckP,46,0,0,2.30135,-1.30315,3.99327",
      " 77,GenCheckpoint,CHR_CheckP,10,0,0,2.30135,-1.30315,3.99327",
      " 77,GenCheckpoint,CHR_CheckP,42,0,0,2.30135,-1.30315,3.99327"}},
    {"Helic_20",1,40,19,22,0,13,12,1.18698096f,-483.713348f,203.599442f," 40,",
     {" 40,GenCheckpoint,CHR_CheckP,14,0,0,1.18698,-483.713,203.599",
      " 40,GenCheckpoint,CHR_CheckP,46,0,0,1.18698,-483.713,203.599",
      " 40,GenCheckpoint,CHR_CheckP,10,0,0,1.18698,-483.713,203.599",
      " 40,GenCheckpoint,CHR_CheckP,42,0,0,1.18698,-483.713,203.599"}},
    {"Ile_10",1,34,19,25,0,12,11,172.370316f,283.908813f,-1.07110095f," 34,",
     {" 34,GenCheckpoint,CHR_CheckP,14,0,0,172.37,283.909,-1.0711",
      " 34,GenCheckpoint,CHR_CheckP,46,0,0,172.37,283.909,-1.0711",
      " 34,GenCheckpoint,CHR_CheckP,10,0,0,172.37,283.909,-1.0711",
      " 34,GenCheckpoint,CHR_CheckP,42,0,0,172.37,283.909,-1.0711"}},
    {"Learn_30",2,47,23,29,0,11,10,-28.011198f,224.184601f,-2.82645893f," 47,",
     {" 47,GenCheckpoint,CHR_CheckP,14,0,0,-28.0112,224.185,-2.82646",
      " 47,GenCheckpoint,CHR_CheckP,46,0,0,-28.0112,224.185,-2.82646",
      " 47,GenCheckpoint,CHR_CheckP,10,0,0,-28.0112,224.185,-2.82646",
      " 47,GenCheckpoint,CHR_CheckP,42,0,0,-28.0112,224.185,-2.82646"}},
    {"Learn_30",2,48,23,29,0,11,10,-97.0533905f,270.091553f,1.94842696f," 48,",
     {" 48,GenCheckpoint,CHR_CheckP,14,0,0,-97.0534,270.092,1.94843",
      " 48,GenCheckpoint,CHR_CheckP,46,0,0,-97.0534,270.092,1.94843",
      " 48,GenCheckpoint,CHR_CheckP,10,0,0,-97.0534,270.092,1.94843",
      " 48,GenCheckpoint,CHR_CheckP,42,0,0,-97.0534,270.092,1.94843"}},
    {"Learn_31",2,38,23,30,2,11,10,-177.333969f,498.389923f,12.4136629f," 38,",
     {" 38,GenCheckpoint,CHR_CheckP,14,0,0,-177.334,498.39,12.4137",
      " 38,GenCheckpoint,CHR_CheckP,46,0,0,-177.334,498.39,12.4137",
      " 38,GenCheckpoint,CHR_CheckP,10,0,0,-177.334,498.39,12.4137",
      " 38,GenCheckpoint,CHR_CheckP,42,0,0,-177.334,498.39,12.4137"}},
    {"Learn_31",2,77,23,30,0,11,10,-163.903931f,632.174438f,9.7565937f," 77,",
     {" 77,GenCheckpoint,CHR_CheckP,14,0,0,-163.904,632.174,9.75659",
      " 77,GenCheckpoint,CHR_CheckP,46,0,0,-163.904,632.174,9.75659",
      " 77,GenCheckpoint,CHR_CheckP,10,0,0,-163.904,632.174,9.75659",
      " 77,GenCheckpoint,CHR_CheckP,42,0,0,-163.904,632.174,9.75659"}},
    {"Learn_40",4,37,19,27,2,12,11,117.165298f,218.391525f,15.6294413f," 37,",
     {" 37,GenCheckpoint,CHR_CheckP,14,0,0,117.165,218.392,15.6294",
      " 37,GenCheckpoint,CHR_CheckP,46,0,0,117.165,218.392,15.6294",
      " 37,GenCheckpoint,CHR_CheckP,10,0,0,117.165,218.392,15.6294",
      " 37,GenCheckpoint,CHR_CheckP,42,0,0,117.165,218.392,15.6294"}},
    {"Learn_40",4,50,19,27,2,12,11,8.56655121f,175.369339f,-0.014498f," 50,",
     {" 50,GenCheckpoint,CHR_CheckP,14,0,0,8.56655,175.369,-0.014498",
      " 50,GenCheckpoint,CHR_CheckP,46,0,0,8.56655,175.369,-0.014498",
      " 50,GenCheckpoint,CHR_CheckP,10,0,0,8.56655,175.369,-0.014498",
      " 50,GenCheckpoint,CHR_CheckP,42,0,0,8.56655,175.369,-0.014498"}},
    {"Learn_40",4,51,19,27,2,12,11,38.4576988f,48.7545509f,24.7946301f," 51,",
     {" 51,GenCheckpoint,CHR_CheckP,14,0,0,38.4577,48.7546,24.7946",
      " 51,GenCheckpoint,CHR_CheckP,46,0,0,38.4577,48.7546,24.7946",
      " 51,GenCheckpoint,CHR_CheckP,10,0,0,38.4577,48.7546,24.7946",
      " 51,GenCheckpoint,CHR_CheckP,42,0,0,38.4577,48.7546,24.7946"}},
    {"Learn_40",4,78,19,27,0,12,11,109.266159f,211.746735f,66.5856018f," 78,",
     {" 78,GenCheckpoint,CHR_CheckP,14,0,0,109.266,211.747,66.5856",
      " 78,GenCheckpoint,CHR_CheckP,46,0,0,109.266,211.747,66.5856",
      " 78,GenCheckpoint,CHR_CheckP,10,0,0,109.266,211.747,66.5856",
      " 78,GenCheckpoint,CHR_CheckP,42,0,0,109.266,211.747,66.5856"}},
    {"Learn_60",1,48,19,25,3,14,13,-45.5012817f,179.568497f,-29.6951084f," 48,",
     {" 48,GenCheckpoint,CHR_CheckP,14,0,0,-45.5013,179.568,-29.6951",
      " 48,GenCheckpoint,CHR_CheckP,46,0,0,-45.5013,179.568,-29.6951",
      " 48,GenCheckpoint,CHR_CheckP,10,0,0,-45.5013,179.568,-29.6951",
      " 48,GenCheckpoint,CHR_CheckP,42,0,0,-45.5013,179.568,-29.6951"}},
    {"Mine_10",1,34,18,26,0,16,15,-124.403809f,6.4975481f,37.3088989f," 34,",
     {" 34,GenCheckpoint,CHR_CheckP,14,0,0,-124.404,6.49755,37.3089",
      " 34,GenCheckpoint,CHR_CheckP,46,0,0,-124.404,6.49755,37.3089",
      " 34,GenCheckpoint,CHR_CheckP,10,0,0,-124.404,6.49755,37.3089",
      " 34,GenCheckpoint,CHR_CheckP,42,0,0,-124.404,6.49755,37.3089"}},
    {"Morb_00",7,43,23,29,0,11,10,19.9518814f,-266.126434f,-114.217392f," 43,",
     {" 43,GenCheckpoint,CHR_CheckP,14,0,0,19.9519,-266.126,-114.217",
      " 43,GenCheckpoint,CHR_CheckP,46,0,0,19.9519,-266.126,-114.217",
      " 43,GenCheckpoint,CHR_CheckP,10,0,0,19.9519,-266.126,-114.217",
      " 43,GenCheckpoint,CHR_CheckP,42,0,0,19.9519,-266.126,-114.217"}},
    {"Morb_00",7,46,23,29,0,11,10,23.348896f,-446.397675f,-132.321823f," 46,",
     {" 46,GenCheckpoint,CHR_CheckP,14,0,0,23.3489,-446.398,-132.322",
      " 46,GenCheckpoint,CHR_CheckP,46,0,0,23.3489,-446.398,-132.322",
      " 46,GenCheckpoint,CHR_CheckP,10,0,0,23.3489,-446.398,-132.322",
      " 46,GenCheckpoint,CHR_CheckP,42,0,0,23.3489,-446.398,-132.322"}},
    {"Morb_00",7,59,23,29,0,11,10,-58.946701f,-129.633301f,-65.7496033f," 59,",
     {" 59,GenCheckpoint,CHR_CheckP,14,0,0,-58.9467,-129.633,-65.7496",
      " 59,GenCheckpoint,CHR_CheckP,46,0,0,-58.9467,-129.633,-65.7496",
      " 59,GenCheckpoint,CHR_CheckP,10,0,0,-58.9467,-129.633,-65.7496",
      " 59,GenCheckpoint,CHR_CheckP,42,0,0,-58.9467,-129.633,-65.7496"}},
    {"Morb_00",7,60,23,29,0,11,10,114.728699f,-161.610596f,-93.5098038f," 60,",
     {" 60,GenCheckpoint,CHR_CheckP,14,0,0,114.729,-161.611,-93.5098",
      " 60,GenCheckpoint,CHR_CheckP,46,0,0,114.729,-161.611,-93.5098",
      " 60,GenCheckpoint,CHR_CheckP,10,0,0,114.729,-161.611,-93.5098",
      " 60,GenCheckpoint,CHR_CheckP,42,0,0,114.729,-161.611,-93.5098"}},
    {"Morb_00",7,61,23,29,0,11,10,19.3234005f,-107.913002f,-66.2154007f," 61,",
     {" 61,GenCheckpoint,CHR_CheckP,14,0,0,19.3234,-107.913,-66.2154",
      " 61,GenCheckpoint,CHR_CheckP,46,0,0,19.3234,-107.913,-66.2154",
      " 61,GenCheckpoint,CHR_CheckP,10,0,0,19.3234,-107.913,-66.2154",
      " 61,GenCheckpoint,CHR_CheckP,42,0,0,19.3234,-107.913,-66.2154"}},
    {"Morb_00",7,62,23,29,0,11,10,18.9198875f,-185.799408f,-94.8800812f," 62,",
     {" 62,GenCheckpoint,CHR_CheckP,14,0,0,18.9199,-185.799,-94.8801",
      " 62,GenCheckpoint,CHR_CheckP,46,0,0,18.9199,-185.799,-94.8801",
      " 62,GenCheckpoint,CHR_CheckP,10,0,0,18.9199,-185.799,-94.8801",
      " 62,GenCheckpoint,CHR_CheckP,42,0,0,18.9199,-185.799,-94.8801"}},
    {"Morb_00",7,73,23,29,0,11,10,-2.62582994f,51.2961426f,-96.4291229f," 73,",
     {" 73,GenCheckpoint,CHR_CheckP,14,0,0,-2.62583,51.2961,-96.4291",
      " 73,GenCheckpoint,CHR_CheckP,46,0,0,-2.62583,51.2961,-96.4291",
      " 73,GenCheckpoint,CHR_CheckP,10,0,0,-2.62583,51.2961,-96.4291",
      " 73,GenCheckpoint,CHR_CheckP,42,0,0,-2.62583,51.2961,-96.4291"}},
    {"Morb_10",9,62,25,33,2,17,16,-13581.9053f,4856.27246f,13325.0977f," 62,",
     {" 62,GenCheckpoint,CHR_CheckP,14,0,0,-13581.9,4856.27,13325.1",
      " 62,GenCheckpoint,CHR_CheckP,46,0,0,-13581.9,4856.27,13325.1",
      " 62,GenCheckpoint,CHR_CheckP,10,0,0,-13581.9,4856.27,13325.1",
      " 62,GenCheckpoint,CHR_CheckP,42,0,0,-13581.9,4856.27,13325.1"}},
    {"Morb_10",9,64,25,33,2,17,16,-13714.7207f,4933.00488f,13347.6562f," 64,",
     {" 64,GenCheckpoint,CHR_CheckP,14,0,0,-13714.7,4933,13347.7",
      " 64,GenCheckpoint,CHR_CheckP,46,0,0,-13714.7,4933,13347.7",
      " 64,GenCheckpoint,CHR_CheckP,10,0,0,-13714.7,4933,13347.7",
      " 64,GenCheckpoint,CHR_CheckP,42,0,0,-13714.7,4933,13347.7"}},
    {"Morb_10",9,68,25,33,2,17,16,-13516.5576f,5011.42822f,13287.624f," 68,",
     {" 68,GenCheckpoint,CHR_CheckP,14,0,0,-13516.6,5011.43,13287.6",
      " 68,GenCheckpoint,CHR_CheckP,46,0,0,-13516.6,5011.43,13287.6",
      " 68,GenCheckpoint,CHR_CheckP,10,0,0,-13516.6,5011.43,13287.6",
      " 68,GenCheckpoint,CHR_CheckP,42,0,0,-13516.6,5011.43,13287.6"}},
    {"Morb_10",9,79,25,33,2,17,16,-13159.2832f,4873.95898f,13293.9316f," 79,",
     {" 79,GenCheckpoint,CHR_CheckP,14,0,0,-13159.3,4873.96,13293.9",
      " 79,GenCheckpoint,CHR_CheckP,46,0,0,-13159.3,4873.96,13293.9",
      " 79,GenCheckpoint,CHR_CheckP,10,0,0,-13159.3,4873.96,13293.9",
      " 79,GenCheckpoint,CHR_CheckP,42,0,0,-13159.3,4873.96,13293.9"}},
    {"Morb_10",9,92,25,33,2,17,16,-13712.2061f,5177.22461f,13319.3496f," 92,",
     {" 92,GenCheckpoint,CHR_CheckP,14,0,0,-13712.2,5177.22,13319.3",
      " 92,GenCheckpoint,CHR_CheckP,46,0,0,-13712.2,5177.22,13319.3",
      " 92,GenCheckpoint,CHR_CheckP,10,0,0,-13712.2,5177.22,13319.3",
      " 92,GenCheckpoint,CHR_CheckP,42,0,0,-13712.2,5177.22,13319.3"}},
    {"Morb_10",9,110,25,33,2,17,16,-13487.2754f,4940.11084f,13322.5371f," 110,",
     {" 110,GenCheckpoint,CHR_CheckP,14,0,0,-13487.3,4940.11,13322.5",
      " 110,GenCheckpoint,CHR_CheckP,46,0,0,-13487.3,4940.11,13322.5",
      " 110,GenCheckpoint,CHR_CheckP,10,0,0,-13487.3,4940.11,13322.5",
      " 110,GenCheckpoint,CHR_CheckP,42,0,0,-13487.3,4940.11,13322.5"}},
    {"Morb_10",9,135,25,33,3,17,16,-13975.2979f,4821.26318f,13356.1182f," 135,",
     {" 135,GenCheckpoint,CHR_CheckP,14,0,0,-13975.3,4821.26,13356.1",
      " 135,GenCheckpoint,CHR_CheckP,46,0,0,-13975.3,4821.26,13356.1",
      " 135,GenCheckpoint,CHR_CheckP,10,0,0,-13975.3,4821.26,13356.1",
      " 135,GenCheckpoint,CHR_CheckP,42,0,0,-13975.3,4821.26,13356.1"}},
    {"Morb_10",9,136,25,33,2,17,16,-13594.9492f,5032.62939f,13317.2109f," 136,",
     {" 136,GenCheckpoint,CHR_CheckP,14,0,0,-13594.9,5032.63,13317.2",
      " 136,GenCheckpoint,CHR_CheckP,46,0,0,-13594.9,5032.63,13317.2",
      " 136,GenCheckpoint,CHR_CheckP,10,0,0,-13594.9,5032.63,13317.2",
      " 136,GenCheckpoint,CHR_CheckP,42,0,0,-13594.9,5032.63,13317.2"}},
    {"Morb_10",9,137,25,33,2,17,16,-13164.5664f,4865.10596f,13308.2197f," 137,",
     {" 137,GenCheckpoint,CHR_CheckP,14,0,0,-13164.6,4865.11,13308.2",
      " 137,GenCheckpoint,CHR_CheckP,46,0,0,-13164.6,4865.11,13308.2",
      " 137,GenCheckpoint,CHR_CheckP,10,0,0,-13164.6,4865.11,13308.2",
      " 137,GenCheckpoint,CHR_CheckP,42,0,0,-13164.6,4865.11,13308.2"}},
    {"Morb_20",1,41,27,30,0,12,11,-19340.5312f,3793.50708f,12646.5107f," 41,",
     {" 41,GenCheckpoint,CHR_CheckP,14,0,0,-19340.5,3793.51,12646.5",
      " 41,GenCheckpoint,CHR_CheckP,46,0,0,-19340.5,3793.51,12646.5",
      " 41,GenCheckpoint,CHR_CheckP,10,0,0,-19340.5,3793.51,12646.5",
      " 41,GenCheckpoint,CHR_CheckP,42,0,0,-19340.5,3793.51,12646.5"}},
    {"Nave_10",3,146,27,33,2,15,14,-73.966507f,59.9967537f,2.2538929f," 146,",
     {" 146,GenCheckpoint,CHR_CheckP,14,0,0,-73.9665,59.9968,2.25389",
      " 146,GenCheckpoint,CHR_CheckP,46,0,0,-73.9665,59.9968,2.25389",
      " 146,GenCheckpoint,CHR_CheckP,10,0,0,-73.9665,59.9968,2.25389",
      " 146,GenCheckpoint,CHR_CheckP,42,0,0,-73.9665,59.9968,2.25389"}},
    {"Nave_10",3,147,27,33,2,15,14,-134.496597f,162.334564f,-0.169613004f," 147,",
     {" 147,GenCheckpoint,CHR_CheckP,14,0,0,-134.497,162.335,-0.169613",
      " 147,GenCheckpoint,CHR_CheckP,46,0,0,-134.497,162.335,-0.169613",
      " 147,GenCheckpoint,CHR_CheckP,10,0,0,-134.497,162.335,-0.169613",
      " 147,GenCheckpoint,CHR_CheckP,42,0,0,-134.497,162.335,-0.169613"}},
    {"Nave_10",3,161,27,33,2,15,14,-170.22287f,79.9901962f,-2.38267112f," 161,",
     {" 161,GenCheckpoint,CHR_CheckP,14,0,0,-170.223,79.9902,-2.38267",
      " 161,GenCheckpoint,CHR_CheckP,46,0,0,-170.223,79.9902,-2.38267",
      " 161,GenCheckpoint,CHR_CheckP,10,0,0,-170.223,79.9902,-2.38267",
      " 161,GenCheckpoint,CHR_CheckP,42,0,0,-170.223,79.9902,-2.38267"}},
    {"Nave_15",3,83,26,34,2,16,15,-3.59852505f,3.7366159f,55.875927f," 83,",
     {" 83,GenCheckpoint,CHR_CheckP,14,0,0,-3.59853,3.73662,55.8759",
      " 83,GenCheckpoint,CHR_CheckP,46,0,0,-3.59853,3.73662,55.8759",
      " 83,GenCheckpoint,CHR_CheckP,10,0,0,-3.59853,3.73662,55.8759",
      " 83,GenCheckpoint,CHR_CheckP,42,0,0,-3.59853,3.73662,55.8759"}},
    {"Nave_15",3,84,26,34,2,16,15,-11.1003189f,-0.302946001f,120.86261f," 84,",
     {" 84,GenCheckpoint,CHR_CheckP,14,0,0,-11.1003,-0.302946,120.863",
      " 84,GenCheckpoint,CHR_CheckP,46,0,0,-11.1003,-0.302946,120.863",
      " 84,GenCheckpoint,CHR_CheckP,10,0,0,-11.1003,-0.302946,120.863",
      " 84,GenCheckpoint,CHR_CheckP,42,0,0,-11.1003,-0.302946,120.863"}},
    {"Nave_15",3,103,26,34,2,16,15,-19.2592888f,-8.27579212f,18.6220932f," 103,",
     {" 103,GenCheckpoint,CHR_CheckP,14,0,0,-19.2593,-8.27579,18.6221",
      " 103,GenCheckpoint,CHR_CheckP,46,0,0,-19.2593,-8.27579,18.6221",
      " 103,GenCheckpoint,CHR_CheckP,10,0,0,-19.2593,-8.27579,18.6221",
      " 103,GenCheckpoint,CHR_CheckP,42,0,0,-19.2593,-8.27579,18.6221"}},
    {"Nave_20",3,102,23,31,2,16,15,-88.3827057f,-276.877258f,-294.995911f," 102,",
     {" 102,GenCheckpoint,CHR_CheckP,14,0,0,-88.3827,-276.877,-294.996",
      " 102,GenCheckpoint,CHR_CheckP,46,0,0,-88.3827,-276.877,-294.996",
      " 102,GenCheckpoint,CHR_CheckP,10,0,0,-88.3827,-276.877,-294.996",
      " 102,GenCheckpoint,CHR_CheckP,42,0,0,-88.3827,-276.877,-294.996"}},
    {"Nave_20",3,103,23,31,2,16,15,35.8745155f,-486.83432f,-360.941864f," 103,",
     {" 103,GenCheckpoint,CHR_CheckP,14,0,0,35.8745,-486.834,-360.942",
      " 103,GenCheckpoint,CHR_CheckP,46,0,0,35.8745,-486.834,-360.942",
      " 103,GenCheckpoint,CHR_CheckP,10,0,0,35.8745,-486.834,-360.942",
      " 103,GenCheckpoint,CHR_CheckP,42,0,0,35.8745,-486.834,-360.942"}},
    {"Nave_20",3,104,23,31,2,16,15,-194.348129f,-89.0553589f,-38.3917084f," 104,",
     {" 104,GenCheckpoint,CHR_CheckP,14,0,0,-194.348,-89.0554,-38.3917",
      " 104,GenCheckpoint,CHR_CheckP,46,0,0,-194.348,-89.0554,-38.3917",
      " 104,GenCheckpoint,CHR_CheckP,10,0,0,-194.348,-89.0554,-38.3917",
      " 104,GenCheckpoint,CHR_CheckP,42,0,0,-194.348,-89.0554,-38.3917"}},
    {"Plum_00",6,64,28,36,2,16,15,-196.698288f,52.2742004f,-28.7549629f," 64,",
     {" 64,GenCheckpoint,CHR_CheckP,14,0,0,-196.698,52.2742,-28.755",
      " 64,GenCheckpoint,CHR_CheckP,46,0,0,-196.698,52.2742,-28.755",
      " 64,GenCheckpoint,CHR_CheckP,10,0,0,-196.698,52.2742,-28.755",
      " 64,GenCheckpoint,CHR_CheckP,42,0,0,-196.698,52.2742,-28.755"}},
    {"Plum_00",6,65,28,36,2,16,15,-93.732048f,-12.932415f,-22.819025f," 65,",
     {" 65,GenCheckpoint,CHR_CheckP,14,0,0,-93.732,-12.9324,-22.819",
      " 65,GenCheckpoint,CHR_CheckP,46,0,0,-93.732,-12.9324,-22.819",
      " 65,GenCheckpoint,CHR_CheckP,10,0,0,-93.732,-12.9324,-22.819",
      " 65,GenCheckpoint,CHR_CheckP,42,0,0,-93.732,-12.9324,-22.819"}},
    {"Plum_00",6,66,28,36,2,16,15,-119.653099f,143.797745f,-43.9936256f," 66,",
     {" 66,GenCheckpoint,CHR_CheckP,14,0,0,-119.653,143.798,-43.9936",
      " 66,GenCheckpoint,CHR_CheckP,46,0,0,-119.653,143.798,-43.9936",
      " 66,GenCheckpoint,CHR_CheckP,10,0,0,-119.653,143.798,-43.9936",
      " 66,GenCheckpoint,CHR_CheckP,42,0,0,-119.653,143.798,-43.9936"}},
    {"Plum_00",6,72,28,36,2,16,15,93.6885452f,-31.2283077f,-32.2522049f," 72,",
     {" 72,GenCheckpoint,CHR_CheckP,14,0,0,93.6885,-31.2283,-32.2522",
      " 72,GenCheckpoint,CHR_CheckP,46,0,0,93.6885,-31.2283,-32.2522",
      " 72,GenCheckpoint,CHR_CheckP,10,0,0,93.6885,-31.2283,-32.2522",
      " 72,GenCheckpoint,CHR_CheckP,42,0,0,93.6885,-31.2283,-32.2522"}},
    {"Plum_00",6,134,28,36,2,16,15,-278.799316f,210.986511f,18.8606129f," 134,",
     {" 134,GenCheckpoint,CHR_CheckP,14,0,0,-278.799,210.987,18.8606",
      " 134,GenCheckpoint,CHR_CheckP,46,0,0,-278.799,210.987,18.8606",
      " 134,GenCheckpoint,CHR_CheckP,10,0,0,-278.799,210.987,18.8606",
      " 134,GenCheckpoint,CHR_CheckP,42,0,0,-278.799,210.987,18.8606"}},
    {"Plum_00",6,143,28,36,2,16,15,-208.120972f,118.742622f,-15.3766069f," 143,",
     {" 143,GenCheckpoint,CHR_CheckP,14,0,0,-208.121,118.743,-15.3766",
      " 143,GenCheckpoint,CHR_CheckP,46,0,0,-208.121,118.743,-15.3766",
      " 143,GenCheckpoint,CHR_CheckP,10,0,0,-208.121,118.743,-15.3766",
      " 143,GenCheckpoint,CHR_CheckP,42,0,0,-208.121,118.743,-15.3766"}},
    {"Plum_10",4,93,30,39,3,11,10,-1.709741f,-212.549927f,-194.223038f," 93,",
     {" 93,GenCheckpoint,CHR_CheckP,14,0,0,-1.70974,-212.55,-194.223",
      " 93,GenCheckpoint,CHR_CheckP,46,0,0,-1.70974,-212.55,-194.223",
      " 93,GenCheckpoint,CHR_CheckP,10,0,0,-1.70974,-212.55,-194.223",
      " 93,GenCheckpoint,CHR_CheckP,42,0,0,-1.70974,-212.55,-194.223"}},
    {"Plum_10",4,94,30,39,2,11,10,227.990234f,-112.468742f,-145.387527f," 94,",
     {" 94,GenCheckpoint,CHR_CheckP,14,0,0,227.99,-112.469,-145.388",
      " 94,GenCheckpoint,CHR_CheckP,46,0,0,227.99,-112.469,-145.388",
      " 94,GenCheckpoint,CHR_CheckP,10,0,0,227.99,-112.469,-145.388",
      " 94,GenCheckpoint,CHR_CheckP,42,0,0,227.99,-112.469,-145.388"}},
    {"Plum_10",4,112,30,39,2,11,10,160.093109f,-112.15271f,-122.721848f," 112,",
     {" 112,GenCheckpoint,CHR_CheckP,14,0,0,160.093,-112.153,-122.722",
      " 112,GenCheckpoint,CHR_CheckP,46,0,0,160.093,-112.153,-122.722",
      " 112,GenCheckpoint,CHR_CheckP,10,0,0,160.093,-112.153,-122.722",
      " 112,GenCheckpoint,CHR_CheckP,42,0,0,160.093,-112.153,-122.722"}},
    {"Plum_10",4,205,30,39,0,11,10,6.72073698f,-32.0f,-190.11441f," 205,",
     {" 205,GenCheckpoint,CHR_CheckP,14,0,0,6.72074,-32,-190.114",
      " 205,GenCheckpoint,CHR_CheckP,46,0,0,6.72074,-32,-190.114",
      " 205,GenCheckpoint,CHR_CheckP,10,0,0,6.72074,-32,-190.114",
      " 205,GenCheckpoint,CHR_CheckP,42,0,0,6.72074,-32,-190.114"}},
    {"Plum_20",7,33,23,28,0,16,15,-154.696686f,221.487152f,-13.500083f," 33,",
     {" 33,GenCheckpoint,CHR_CheckP,14,0,0,-154.697,221.487,-13.5001",
      " 33,GenCheckpoint,CHR_CheckP,46,0,0,-154.697,221.487,-13.5001",
      " 33,GenCheckpoint,CHR_CheckP,10,0,0,-154.697,221.487,-13.5001",
      " 33,GenCheckpoint,CHR_CheckP,42,0,0,-154.697,221.487,-13.5001"}},
    {"Plum_20",7,34,23,28,0,16,15,-207.204681f,192.96759f,0.45935601f," 34,",
     {" 34,GenCheckpoint,CHR_CheckP,14,0,0,-207.205,192.968,0.459356",
      " 34,GenCheckpoint,CHR_CheckP,46,0,0,-207.205,192.968,0.459356",
      " 34,GenCheckpoint,CHR_CheckP,10,0,0,-207.205,192.968,0.459356",
      " 34,GenCheckpoint,CHR_CheckP,42,0,0,-207.205,192.968,0.459356"}},
    {"Plum_20",7,35,23,28,0,16,15,-200.425995f,110.075172f,-2.22808194f," 35,",
     {" 35,GenCheckpoint,CHR_CheckP,14,0,0,-200.426,110.075,-2.22808",
      " 35,GenCheckpoint,CHR_CheckP,46,0,0,-200.426,110.075,-2.22808",
      " 35,GenCheckpoint,CHR_CheckP,10,0,0,-200.426,110.075,-2.22808",
      " 35,GenCheckpoint,CHR_CheckP,42,0,0,-200.426,110.075,-2.22808"}},
    {"Plum_20",7,51,23,28,0,16,15,-33.4363518f,164.401337f,-13.2674274f," 51,",
     {" 51,GenCheckpoint,CHR_CheckP,14,0,0,-33.4364,164.401,-13.2674",
      " 51,GenCheckpoint,CHR_CheckP,46,0,0,-33.4364,164.401,-13.2674",
      " 51,GenCheckpoint,CHR_CheckP,10,0,0,-33.4364,164.401,-13.2674",
      " 51,GenCheckpoint,CHR_CheckP,42,0,0,-33.4364,164.401,-13.2674"}},
    {"Plum_20",7,52,23,28,0,16,15,-9.44190693f,39.4253197f,-32.0738716f," 52,",
     {" 52,GenCheckpoint,CHR_CheckP,14,0,0,-9.44191,39.4253,-32.0739",
      " 52,GenCheckpoint,CHR_CheckP,46,0,0,-9.44191,39.4253,-32.0739",
      " 52,GenCheckpoint,CHR_CheckP,10,0,0,-9.44191,39.4253,-32.0739",
      " 52,GenCheckpoint,CHR_CheckP,42,0,0,-9.44191,39.4253,-32.0739"}},
    {"Plum_20",7,53,23,28,0,16,15,-51.9219971f,191.492874f,-26.0518856f," 53,",
     {" 53,GenCheckpoint,CHR_CheckP,14,0,0,-51.922,191.493,-26.0519",
      " 53,GenCheckpoint,CHR_CheckP,46,0,0,-51.922,191.493,-26.0519",
      " 53,GenCheckpoint,CHR_CheckP,10,0,0,-51.922,191.493,-26.0519",
      " 53,GenCheckpoint,CHR_CheckP,42,0,0,-51.922,191.493,-26.0519"}},
    {"Plum_20",7,109,23,28,0,16,15,16.9595108f,-0.762897015f,-41.6384735f," 109,",
     {" 109,GenCheckpoint,CHR_CheckP,14,0,0,16.9595,-0.762897,-41.6385",
      " 109,GenCheckpoint,CHR_CheckP,46,0,0,16.9595,-0.762897,-41.6385",
      " 109,GenCheckpoint,CHR_CheckP,10,0,0,16.9595,-0.762897,-41.6385",
      " 109,GenCheckpoint,CHR_CheckP,42,0,0,16.9595,-0.762897,-41.6385"}},
    {"Rodeo_10",1,45,28,38,3,12,11,130.92807f,-19.457716f,-6.85202789f," 45,",
     {" 45,GenCheckpoint,CHR_CheckP,14,0,0,130.928,-19.4577,-6.85203",
      " 45,GenCheckpoint,CHR_CheckP,46,0,0,130.928,-19.4577,-6.85203",
      " 45,GenCheckpoint,CHR_CheckP,10,0,0,130.928,-19.4577,-6.85203",
      " 45,GenCheckpoint,CHR_CheckP,42,0,0,130.928,-19.4577,-6.85203"}},
    {"Seat_10",1,41,26,32,3,15,14,65.3454819f,-103.89769f,14.869236f," 41,",
     {" 41,GenCheckpoint,CHR_CheckP,14,0,0,65.3455,-103.898,14.8692",
      " 41,GenCheckpoint,CHR_CheckP,46,0,0,65.3455,-103.898,14.8692",
      " 41,GenCheckpoint,CHR_CheckP,10,0,0,65.3455,-103.898,14.8692",
      " 41,GenCheckpoint,CHR_CheckP,42,0,0,65.3455,-103.898,14.8692"}},
    {"Seat_11",1,53,31,41,2,14,13,236.997314f,-401.446869f,-199.045532f," 53,",
     {" 53,GenCheckpoint,CHR_CheckP,14,0,0,236.997,-401.447,-199.046",
      " 53,GenCheckpoint,CHR_CheckP,46,0,0,236.997,-401.447,-199.046",
      " 53,GenCheckpoint,CHR_CheckP,10,0,0,236.997,-401.447,-199.046",
      " 53,GenCheckpoint,CHR_CheckP,42,0,0,236.997,-401.447,-199.046"}},
    {"Ski_10",1,50,21,28,0,12,11,4.12974024f,-21.8817177f,-27.7487812f," 50,",
     {" 50,GenCheckpoint,CHR_CheckP,14,0,0,4.12974,-21.8817,-27.7488",
      " 50,GenCheckpoint,CHR_CheckP,46,0,0,4.12974,-21.8817,-27.7488",
      " 50,GenCheckpoint,CHR_CheckP,10,0,0,4.12974,-21.8817,-27.7488",
      " 50,GenCheckpoint,CHR_CheckP,42,0,0,4.12974,-21.8817,-27.7488"}},
    {"Vulca_10",9,64,22,35,0,16,15,-246.985367f,-39.7919235f,-92.6462631f," 64,",
     {" 64,GenCheckpoint,CHR_CheckP,14,0,0,-246.985,-39.7919,-92.6463",
      " 64,GenCheckpoint,CHR_CheckP,46,0,0,-246.985,-39.7919,-92.6463",
      " 64,GenCheckpoint,CHR_CheckP,10,0,0,-246.985,-39.7919,-92.6463",
      " 64,GenCheckpoint,CHR_CheckP,42,0,0,-246.985,-39.7919,-92.6463"}},
    {"Vulca_10",9,65,22,35,0,16,15,-224.257278f,7.30328321f,-211.292038f," 65,",
     {" 65,GenCheckpoint,CHR_CheckP,14,0,0,-224.257,7.30328,-211.292",
      " 65,GenCheckpoint,CHR_CheckP,46,0,0,-224.257,7.30328,-211.292",
      " 65,GenCheckpoint,CHR_CheckP,10,0,0,-224.257,7.30328,-211.292",
      " 65,GenCheckpoint,CHR_CheckP,42,0,0,-224.257,7.30328,-211.292"}},
    {"Vulca_10",9,71,22,35,0,16,15,-29.1234188f,-136.231445f,-92.9434357f," 71,",
     {" 71,GenCheckpoint,CHR_CheckP,14,0,0,-29.1234,-136.231,-92.9434",
      " 71,GenCheckpoint,CHR_CheckP,46,0,0,-29.1234,-136.231,-92.9434",
      " 71,GenCheckpoint,CHR_CheckP,10,0,0,-29.1234,-136.231,-92.9434",
      " 71,GenCheckpoint,CHR_CheckP,42,0,0,-29.1234,-136.231,-92.9434"}},
    {"Vulca_10",9,72,22,35,0,16,15,-260.6698f,87.1882858f,-208.248901f," 72,",
     {" 72,GenCheckpoint,CHR_CheckP,14,0,0,-260.67,87.1883,-208.249",
      " 72,GenCheckpoint,CHR_CheckP,46,0,0,-260.67,87.1883,-208.249",
      " 72,GenCheckpoint,CHR_CheckP,10,0,0,-260.67,87.1883,-208.249",
      " 72,GenCheckpoint,CHR_CheckP,42,0,0,-260.67,87.1883,-208.249"}},
    {"Vulca_10",9,73,22,35,0,16,15,-404.192963f,171.411163f,-206.489563f," 73,",
     {" 73,GenCheckpoint,CHR_CheckP,14,0,0,-404.193,171.411,-206.49",
      " 73,GenCheckpoint,CHR_CheckP,46,0,0,-404.193,171.411,-206.49",
      " 73,GenCheckpoint,CHR_CheckP,10,0,0,-404.193,171.411,-206.49",
      " 73,GenCheckpoint,CHR_CheckP,42,0,0,-404.193,171.411,-206.49"}},
    {"Vulca_10",9,74,22,35,0,16,15,-317.286926f,-46.5716286f,-191.924408f," 74,",
     {" 74,GenCheckpoint,CHR_CheckP,14,0,0,-317.287,-46.5716,-191.924",
      " 74,GenCheckpoint,CHR_CheckP,46,0,0,-317.287,-46.5716,-191.924",
      " 74,GenCheckpoint,CHR_CheckP,10,0,0,-317.287,-46.5716,-191.924",
      " 74,GenCheckpoint,CHR_CheckP,42,0,0,-317.287,-46.5716,-191.924"}},
    {"Vulca_10",9,78,22,35,0,16,15,-184.229187f,-43.3432388f,-96.6994781f," 78,",
     {" 78,GenCheckpoint,CHR_CheckP,14,0,0,-184.229,-43.3432,-96.6995",
      " 78,GenCheckpoint,CHR_CheckP,46,0,0,-184.229,-43.3432,-96.6995",
      " 78,GenCheckpoint,CHR_CheckP,10,0,0,-184.229,-43.3432,-96.6995",
      " 78,GenCheckpoint,CHR_CheckP,42,0,0,-184.229,-43.3432,-96.6995"}},
    {"Vulca_10",9,88,22,35,0,16,15,-308.603149f,155.192429f,-194.405212f," 88,",
     {" 88,GenCheckpoint,CHR_CheckP,14,0,0,-308.603,155.192,-194.405",
      " 88,GenCheckpoint,CHR_CheckP,46,0,0,-308.603,155.192,-194.405",
      " 88,GenCheckpoint,CHR_CheckP,10,0,0,-308.603,155.192,-194.405",
      " 88,GenCheckpoint,CHR_CheckP,42,0,0,-308.603,155.192,-194.405"}},
    {"Vulca_10",9,92,22,35,0,16,15,21.6172581f,-16.299448f,-96.9924316f," 92,",
     {" 92,GenCheckpoint,CHR_CheckP,14,0,0,21.6173,-16.2994,-96.9924",
      " 92,GenCheckpoint,CHR_CheckP,46,0,0,21.6173,-16.2994,-96.9924",
      " 92,GenCheckpoint,CHR_CheckP,10,0,0,21.6173,-16.2994,-96.9924",
      " 92,GenCheckpoint,CHR_CheckP,42,0,0,21.6173,-16.2994,-96.9924"}},
    {"Vulca_20",5,42,16,19,0,15,14,-70.0125809f,132.29216f,-28.235918f," 42,",
     {" 42,GenCheckpoint,CHR_CheckP,14,0,0,-70.0126,132.292,-28.2359",
      " 42,GenCheckpoint,CHR_CheckP,46,0,0,-70.0126,132.292,-28.2359",
      " 42,GenCheckpoint,CHR_CheckP,10,0,0,-70.0126,132.292,-28.2359",
      " 42,GenCheckpoint,CHR_CheckP,42,0,0,-70.0126,132.292,-28.2359"}},
    {"Vulca_20",5,56,16,19,0,15,14,-404.598969f,377.219788f,-536.601562f," 56,",
     {" 56,GenCheckpoint,CHR_CheckP,14,0,0,-404.599,377.22,-536.602",
      " 56,GenCheckpoint,CHR_CheckP,46,0,0,-404.599,377.22,-536.602",
      " 56,GenCheckpoint,CHR_CheckP,10,0,0,-404.599,377.22,-536.602",
      " 56,GenCheckpoint,CHR_CheckP,42,0,0,-404.599,377.22,-536.602"}},
    {"Vulca_20",5,57,16,19,0,15,14,-580.237244f,365.339111f,-536.553223f," 57,",
     {" 57,GenCheckpoint,CHR_CheckP,14,0,0,-580.237,365.339,-536.553",
      " 57,GenCheckpoint,CHR_CheckP,46,0,0,-580.237,365.339,-536.553",
      " 57,GenCheckpoint,CHR_CheckP,10,0,0,-580.237,365.339,-536.553",
      " 57,GenCheckpoint,CHR_CheckP,42,0,0,-580.237,365.339,-536.553"}},
    {"Vulca_20",5,58,16,19,0,15,14,-374.793091f,336.673065f,-536.674133f," 58,",
     {" 58,GenCheckpoint,CHR_CheckP,14,0,0,-374.793,336.673,-536.674",
      " 58,GenCheckpoint,CHR_CheckP,46,0,0,-374.793,336.673,-536.674",
      " 58,GenCheckpoint,CHR_CheckP,10,0,0,-374.793,336.673,-536.674",
      " 58,GenCheckpoint,CHR_CheckP,42,0,0,-374.793,336.673,-536.674"}},
    {"Vulca_20",5,64,16,19,0,15,14,-338.877289f,298.668121f,-536.719177f," 64,",
     {" 64,GenCheckpoint,CHR_CheckP,14,0,0,-338.877,298.668,-536.719",
      " 64,GenCheckpoint,CHR_CheckP,46,0,0,-338.877,298.668,-536.719",
      " 64,GenCheckpoint,CHR_CheckP,10,0,0,-338.877,298.668,-536.719",
      " 64,GenCheckpoint,CHR_CheckP,42,0,0,-338.877,298.668,-536.719"}},
    {"Water_10",1,26,18,24,2,11,10,-55.6239738f,-199.858932f,-21.8571053f," 26,",
     {" 26,GenCheckpoint,CHR_CheckP,14,0,0,-55.624,-199.859,-21.8571",
      " 26,GenCheckpoint,CHR_CheckP,46,0,0,-55.624,-199.859,-21.8571",
      " 26,GenCheckpoint,CHR_CheckP,10,0,0,-55.624,-199.859,-21.8571",
      " 26,GenCheckpoint,CHR_CheckP,42,0,0,-55.624,-199.859,-21.8571"}},
    {"Water_20",1,30,14,18,2,11,10,368.935486f,-276.584106f,-475.056488f," 30,",
     {" 30,GenCheckpoint,CHR_CheckP,14,0,0,368.935,-276.584,-475.056",
      " 30,GenCheckpoint,CHR_CheckP,46,0,0,368.935,-276.584,-475.056",
      " 30,GenCheckpoint,CHR_CheckP,10,0,0,368.935,-276.584,-475.056",
      " 30,GenCheckpoint,CHR_CheckP,42,0,0,368.935,-276.584,-475.056"}},
    {"Whale_00",2,87,28,47,2,14,13,23.8005886f,-492.075409f,-0.384445012f," 87,",
     {" 87,GenCheckpoint,CHR_CheckP,14,0,0,23.8006,-492.075,-0.384445",
      " 87,GenCheckpoint,CHR_CheckP,46,0,0,23.8006,-492.075,-0.384445",
      " 87,GenCheckpoint,CHR_CheckP,10,0,0,23.8006,-492.075,-0.384445",
      " 87,GenCheckpoint,CHR_CheckP,42,0,0,23.8006,-492.075,-0.384445"}},
    {"Whale_00",2,88,28,47,2,14,13,68.8942947f,-485.407837f,-2.75874901f," 88,",
     {" 88,GenCheckpoint,CHR_CheckP,14,0,0,68.8943,-485.408,-2.75875",
      " 88,GenCheckpoint,CHR_CheckP,46,0,0,68.8943,-485.408,-2.75875",
      " 88,GenCheckpoint,CHR_CheckP,10,0,0,68.8943,-485.408,-2.75875",
      " 88,GenCheckpoint,CHR_CheckP,42,0,0,68.8943,-485.408,-2.75875"}},
    {"Whale_05",1,54,29,39,2,15,14,32.0213356f,-259.434906f,-16.8876076f," 54,",
     {" 54,GenCheckpoint,CHR_CheckP,14,0,0,32.0213,-259.435,-16.8876",
      " 54,GenCheckpoint,CHR_CheckP,46,0,0,32.0213,-259.435,-16.8876",
      " 54,GenCheckpoint,CHR_CheckP,10,0,0,32.0213,-259.435,-16.8876",
      " 54,GenCheckpoint,CHR_CheckP,42,0,0,32.0213,-259.435,-16.8876"}},
    {"Whale_10",1,28,19,25,2,14,13,15937.1963f,-13132.2764f,-3658.90405f," 28,",
     {" 28,GenCheckpoint,CHR_CheckP,14,0,0,15937.2,-13132.3,-3658.9",
      " 28,GenCheckpoint,CHR_CheckP,46,0,0,15937.2,-13132.3,-3658.9",
      " 28,GenCheckpoint,CHR_CheckP,10,0,0,15937.2,-13132.3,-3658.9",
      " 28,GenCheckpoint,CHR_CheckP,42,0,0,15937.2,-13132.3,-3658.9"}}
};
#define P666_COUNT ((int)(sizeof p666_sites/sizeof p666_sites[0]))
typedef struct { unsigned long hidden,axis[3]; } P666Sample;

static int p666_number(const char **at,unsigned long limit,unsigned long *out)
{
    const char *p=*at;
    unsigned long n=0;
    if (*p<'1' || *p>'9') return 0;
    do {
        unsigned d=(unsigned)(*p++-'0');
        if (n>limit/10 || (n==limit/10 && d>limit%10)) return 0;
        n=n*10+d;
    } while (*p>='0' && *p<='9');
    *at=p;
    *out=n;
    return 1;
}

static int p666_parse(const char **at,const char *item,unsigned long tick,
                      long id,int flags,const char **level,P666Sample *out)
{
    const char *p=*at,*base;
    P666Sample sample={0};
    const P666Site *site=NULL;
    if (flags!=14 && flags!=46 && flags!=10 && flags!=42) return 0;
    for (int i=0;i<P666_COUNT;i++) {
        const P666Site *r=p666_sites+i;
        if (r->uid!=id || (*level && strcmp(*level,r->level))) continue;
        base=r->row[(flags&32 ? 1 : 0)+(flags&4 ? 0 : 2)];
        if ((size_t)(p-item)==strlen(base) && !memcmp(item,base,strlen(base))) {
            if (site) return 0;
            site=r;
        }
    }
    if (!site) return 0;
    if (!strncmp(p,",M1:H:",6)) {
        p+=6;
        if (!p666_number(&p,tick,&sample.hidden)) return 0;
    } else if ((flags&4) && !strncmp(p,",M1:V:",6)) {
        p+=5;
        for (int j=0;j<3;j++)
            if (*p++!=':' || !p666_number(&p,65535ul,&sample.axis[j])) return 0;
        if (sample.axis[0]==32768 && sample.axis[1]==32768 && sample.axis[2]==32768) return 0;
    } else return 0;
    if (*p && *p!=' ' && *p!='\r' && *p!='\n') return 0;
    *level=site->level;
    *at=p;
    if (out) *out=sample;
    return 1;
}
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
static void p666_publish(char *,unsigned long,int,int *);
#endif
#if defined(OSO_GUIDE_DISPLAY_TRANSPORT) && defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
static void p660_add(unsigned long,OsoEntity *,int,int,int,OsoPoseInsert *,int *,char *,int *,int *);
#endif
static void p542_sample(HIE_tdstSuperObject *,OsoEntity *);
void oso_entities(FILE *out, unsigned long tick)
{
    extern void oso_temple_fight_snapshot(unsigned long,int,int,int);
    int temple_boss=-1,temple_ice=-1;
    HIE_tdstSuperObject *second = (HIE_tdstSuperObject *)oso_actor2();
    MS_tdxHandleToStandardGame one = oso_primary_health();
    MS_tdxHandleToStandardGame two = oso_std(second);
    HIE_tdstSuperObject *roots[6], *so;
    void *supports[4];
    int first_group=0;
    const char *opt = getenv("OSO_INTERACTION_WIRE");
    int details = !opt || strcmp(opt,"0");
    static OsoEntity candidates[512];
    const char *request=getenv("OSO_ACTOR_POSES");
    int poses=details && request && !strcmp(request,"1"), pose_count=0;
#if defined(OSO_GUIDE_DISPLAY_TRANSPORT) && defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
    /* Water_10 can serialize both siblings, in either priority order.
     * Keep offsets until p660_add can check the validated lesson actor. */
    struct { OsoEntity *row; int end,width; } guides[2];
    int guide_count=0;
#endif
    OsoPoseInsert inserts[OSO_POSE_CAP];
    OsoEntity *facing[OSO_ENTITY_CAP];
    int facing_count=0;
    char body[OSO_WORLD_BYTES], item[128];
    static char turns[OSO_WORLD_BYTES];
    int turn_len=0, turn_count=0;
    int n = 0, used = 0, count = 0, truncated = 0, pass, i, j, group;
    const char *capture = getenv("OSO_INTERACTION_LOG");
    if (capture && *capture && !oso_seat() && *g_stEngineStructure.szLevelName) {
        FILE *file = fopen(capture,"ab");
        if (file) {
            fprintf(file,"LEVEL %lu %lu %s\n",tick,
                    (unsigned long)GAM_g_ulEngineTrameNumber,g_stEngineStructure.szLevelName);
            fclose(file);
        }
    }
    /* A departed carrier may have taken the barrel out of the active
     * hierarchy before it could run another reaction. Settle that loss
     * after the life step and before constructing this frame. */
    oso_settle_barrel();
#ifdef RAYMAN2_REGRESS
    int oso_cs_tags[43]={0};
    if (details) oso_cs_publish(oso_cs_tags);
    int carmen[59]={0};
    if (details) oso_carmen_publish(carmen);
#endif
    oso_pool_sample(tick);
    roots[0] = gp_stDynamicWorld;
    roots[1] = gp_stInactiveDynamicWorld;
    for (i=0;i<4;++i) {
        roots[2+i]=(HIE_tdstSuperObject *)oso_player_actor(i+1);
        supports[i]=oso_live_support(i+1);
        if (supports[i]) first_group=-1;
    }
    body[0] = 0;
    /* Consider active enemies, platforms and carried objects before filling
     * the bounded staging array with scenery. Never send pool identities. */
    for (group=first_group; group<2; ++group) for (pass = 0; pass < 6; ++pass) {
        if (group<0 && pass) continue;
        if (!roots[pass]) continue;
        for (so = roots[pass]->hFirstElementDyn; so; so = so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s;
            POS_tdstCompletePosition *m;
            OsoEntity *e;
            int priority, puzzle, dormant_switch, learn, serpent;
            unsigned riders=first_group<0 && !pass ? oso_platform_passengers(supports,so) : 0;
            if (!!riders!=(group<0)) continue;
            if (!oso_world_actor(so, second)) continue;
            s = oso_std(so);
            if (s->otObjectPersonalType==0) {
                extern int oso_mine_parked_primary(void *);
                if (oso_mine_parked_primary(so)) continue;
            }
            /* The serpent is the other half of a mounted VEHICLE. Reserve
             * space ahead of rotating scenery, even in a partial WORLD. */
            serpent=!pass && ((s->otObjectPersonalType==20 &&
                    !_stricmp(g_stEngineStructure.szLevelName,"Ski_10")) ||
                    (s->otObjectPersonalType==36 &&
                    !_stricmp(g_stEngineStructure.szLevelName,"Ski_60")));
            puzzle=details ? oso_local_puzzle(so) : OSO_PUZZLE_NONE;
            learn=details && pass<2 && (s->ucMiscFlags&7u)==(pass ? 2u : 6u)
                ? oso_learn_pair_id(s) : 0;
            dormant_switch=details && pass==1 && (learn || (s->otObjectPersonalType==27 &&
                (s->ucMiscFlags & 7u)==2u && oso_linked_button(so,6)));
#ifdef RAYMAN2_REGRESS
            int tag=pass<2 && s->otObjectPersonalType>=0 && s->otObjectPersonalType<58 ?
                carmen[s->otObjectPersonalType+1] : 0;
            if (tag && pass==1) dormant_switch=1;
            if (details && pass==1 && oso_island_id(so)) dormant_switch=1;
#ifdef OSO_BAST_FALL_VIEW
            if (pass==1 && oso_fall_stored(so,s)) dormant_switch=1;
#endif
#endif
            if (pass == 1 && !(s->ucMiscFlags & GAM_C_DesactivateAtAll) &&
                !dormant_switch &&
                !(puzzle==OSO_PUZZLE_BARREL && !(s->ucMiscFlags & 7u)) &&
                !(details && oso_has_script_action(s))) continue;
            priority = serpent || learn || puzzle || dormant_switch || pass >= 2 || (details && oso_has_script_action(s)) || (!pass && (s->ucMiscFlags & GAM_C_Active) &&
                        (oso_replicated_enemy(so) || fn_ucStandardGameGetPlatFormType(s) ||
                         oso_bound_interaction(so)));
#ifdef RAYMAN2_REGRESS
            if (s->otObjectPersonalType>=0 && s->otObjectPersonalType<42 &&
                oso_cs_tags[s->otObjectPersonalType+1]) priority=1;
            if (tag) priority=1;
            if (details && !pass && oso_chase_id(s)) priority=1;
#endif
            if (riders) priority=2;
            else if (priority != (group == 0)) continue;
            if (n >= 512) { truncated = 1; break; }
            for (j = 0; j < n; ++j)
                if (candidates[j].id == s->otObjectPersonalType + 1) break;
            if (j != n) { truncated = 1; continue; }
            m = HIE_fn_hGetSuperObjectGlobalMatrix(so);
            if (!m) { truncated = 1; continue; }
            e = &candidates[n];
            e->priority = serpent ? 2 : priority;
            e->riders = riders;
            e->platform = !pass && (s->ucMiscFlags & GAM_C_Active) &&
                fn_ucStandardGameGetPlatFormType(s) && oso_read_basis(m,e->rotation);
            e->facing = !pass && !riders && !fn_ucStandardGameGetPlatFormType(s) &&
                priority && oso_enemy_facing(so) && oso_read_basis(m,e->rotation);
            e->pos = *POS_fn_p_stGetTranslationVector(m);
            if (!oso_coord(e->pos.xX) || !oso_coord(e->pos.xY) || !oso_coord(e->pos.xZ)) {
                truncated = 1;
                continue;
            }
            e->id = s->otObjectPersonalType + 1;
            oso_type_label(e->family, s->otObjectFamilyType, 0);
            oso_type_label(e->model, s->otObjectModelType, 1);
            e->flags = s->ucMiscFlags;
            e->hp = s->ucHitPoints;
            e->maximum = s->ucHitPointsMax;
            if (learn) e->interaction=learn==32 ? (int)oso_learn_gate_frame(tick,0,0,0) : 0;
            else e->interaction = details ? oso_world_interaction(so,pass >= 2 ? pass-1 : 0) : 0;
#ifdef RAYMAN2_REGRESS
#ifdef OSO_BAST_GUNNER
            /* I15 -> I16 sets bit 28. #80 reads it independently of HP. */
            if (details && !pass && !e->interaction && e->id==81 &&
                s->otObjectFamilyType==18 && s->otObjectModelType==25 &&
                (e->flags&(7|GAM_C_Always))==6 && e->maximum==3 && e->hp<=3 &&
                oso_bast_guard(g_stEngineStructure.szLevelName,80,e->family,e->model))
                e->interaction=(s->ulCustomBits&GAM_C_CustBitAIUser1) ? 3 : 1;
#endif
            if (details && !pass) e->interaction=oso_plum_mirror_detail(so,e->interaction);
            if (details && !pass) e->interaction=oso_chase_detail(so,e->interaction);
            if (e->id>0 && e->id<=42 && oso_cs_tags[e->id]) e->interaction=oso_cs_tags[e->id];
            if (tag) {
                e->interaction=tag;
                if (!pass && e->id==19 && !e->platform) e->facing=oso_read_basis(m,e->rotation);
            }
#endif
            e->cast_pose=0;
            e->pose_site=e->pose_clip=e->pose_number=0;
            if (poses && !pass) {
                oso_pose_sample(so,e);
                if (!e->pose_site && e->id==56) p542_sample(so,e);
            }
#ifdef OSO_OLD_PLATES
            if (poses && !pass) oso_old_sample(so,e);
#endif
            if (details && !pass && !e->interaction && !strncmp(e->family,"ptizetre",8)) {
                unsigned pose=oso_teensie_sample(so);
                if (pose && oso_teensie_wire(e,pose)) {
                    e->cast_pose=pose;
                    if (!e->priority) e->priority=1;
                    if (!e->platform) e->facing=oso_read_basis(m,e->rotation);
                }
            }
            ++n;
        }
    }
#ifdef RAYMAN2_REGRESS
    if (details) oso_bast10_world(candidates,n,tick,NULL);
    if (details) oso_island_world(candidates,n,tick,NULL);
#endif
    /* Rotate within priority classes. Omission does not imply destruction. */
    for (pass = -1; pass < 3; ++pass) {
        for (i = 0; i < n; ++i) {
            OsoEntity *e = &candidates[(i + tick % n) % n];
            int len;
            if (oso_entity_priority(e) != pass) continue;
            len = snprintf(item, sizeof(item), " %ld,%s,%s,%d,%d,%d,%.6g,%.6g,%.6g",
                e->id, e->family, e->model, e->flags, e->hp, e->maximum,
                e->pos.xX, e->pos.xY, e->pos.xZ);
            if ((e->interaction || e->cast_pose) && len > 0 && len < (int)sizeof item) {
                int extra = snprintf(item+len,sizeof item-len,",%u",
                    e->interaction ? (unsigned)e->interaction : e->cast_pose);
                if (extra <= 0 || extra >= (int)sizeof item-len) { truncated = 1; continue; }
                len += extra;
            }
            if (len <= 0 || len >= (int)sizeof(item) || used + len > OSO_WORLD_BYTES - 64 ||
                count == OSO_ENTITY_CAP) { truncated = 1; continue; }
            memcpy(body + used, item, len + 1);
            if (e->id==23) temple_boss=e->flags;
            if (e->id==38) temple_ice=e->flags;
            used += len;
            if (e->pose_site && pose_count<OSO_POSE_CAP &&
                oso_pose_row(oso_pose_sites+e->pose_site-1,e))
                inserts[pose_count++]=(OsoPoseInsert){used,len,e};
#if defined(OSO_GUIDE_DISPLAY_TRANSPORT) && defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
            if (poses && guide_count<2 && !strcmp(e->family,"murfy")) {
                for (unsigned g=98;g<OSO_POSE_SITES;g++) {
                    const OsoPoseSite *p=oso_pose_sites+g;
                    if (p->kind!=OSO_AP_GUIDE || p->uid!=e->id ||
                        _stricmp(p->level,g_stEngineStructure.szLevelName) || !oso_pose_row(p,e)) continue;
                    guides[guide_count].row=e;
                    guides[guide_count].end=used;
                    guides[guide_count++].width=len;
                    break;
                }
            }
#endif
            if (e->facing) facing[facing_count++]=e;
            /* Pair only platforms actually present in this WORLD snapshot. */
            if (e->platform && turn_count<OSO_PLATFORM_CAP) {
                const short *q=e->rotation;
                int bytes=snprintf(item,sizeof item," %ld,%d,%d,%d,%d,%d,%d,R%u",
                                   e->id,q[0],q[1],q[2],q[3],q[4],q[5],e->riders);
                if (bytes>0 && bytes<(int)sizeof item && turn_len+bytes<OSO_WORLD_BYTES-32) {
                    memcpy(turns+turn_len,item,bytes+1);
                    turn_len+=bytes;
                    ++turn_count;
                }
            }
            ++count;
        }
    }
    /* World IDs are unique. Never spend the capacity needed for a real
     * platform or include an actor omitted from a partial snapshot. */
    for (i=0;i<facing_count && turn_count<OSO_PLATFORM_CAP;i++)
        oso_append_facing(turns,OSO_WORLD_BYTES-32,&turn_len,&turn_count,facing[i]->id,facing[i]->rotation);
#if defined(OSO_GUIDE_DISPLAY_TRANSPORT) && defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
    if (!truncated && count==n) for (int g=0;g<guide_count;g++) {
        OsoEntity *speaker=guides[g].row;
        p660_add(tick,speaker,guides[g].end,guides[g].width,used,inserts,&pose_count,turns,&turn_len,&turn_count);
        if (speaker->pose_site) break;
    }
#endif
    if (turn_count) fprintf(out,"PLATFORM %lu %d%s\n",tick,turn_count,turns);
#if defined(RAYMAN2_REGRESS) && defined(_DLL_COMPILATION_MODE) && \
    !defined(OSO_CONTACT_GUEST) && !defined(OSO_SCENE_AUDIO_GUEST)
    if (!truncated && count==n) oso_pending_publish(out,tick);
#endif
    /* Drop the optional lid before it can displace an existing suffix. */
    if (used+32*pose_count>OSO_WORLD_BYTES-64) {
        for (i=0;i<pose_count;++i) if (inserts[i].row->pose_site==98) {
            for (--pose_count;i<pose_count;++i) inserts[i]=inserts[i+1];
            break;
        }
    }
#ifdef OSO_OLD_PLATES
    if (used+32*pose_count>OSO_WORLD_BYTES-64) {
        int kept=0;
        for (i=0;i<pose_count;i++)
            if (oso_pose_sites[inserts[i].row->pose_site-1].kind==OSO_AP_PROXY)
                inserts[kept++]=inserts[i];
        pose_count=kept;
    }
#endif
    if (!truncated && pose_count) oso_pose_append(body,used,inserts,pose_count);
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    if (details && !truncated && count==n) oso_guide_display_publish(out,tick,candidates,n);
#endif
#if defined(RAYMAN2_REGRESS) && defined(_DLL_COMPILATION_MODE) && \
    !defined(OSO_CONTACT_GUEST) && !defined(OSO_SCENE_AUDIO_GUEST)
    if (!truncated) oso_drop_publish(out,tick);
#endif
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    p666_publish(body,tick,details && !truncated && count==n,&count);
#endif
    fprintf(out, "WORLD %lu %d %d %d %d%s\n", tick, one ? (int)one->ucHitPoints : -1,
            two ? (int)two->ucHitPoints : -1, count, truncated, body);
    oso_temple_fight_snapshot(tick,truncated,temple_boss,temple_ice);
    oso_probe_lum();
}

/* Parse the entire bounded snapshot before writing anything to the client. */
static int oso_read_label(const char **p, char *out)
{
    int n = 0;
    while (n < 15 && oso_name_char(**p)) out[n++] = *(*p)++;
    out[n] = 0;
    return n && *(*p)++ == ',';
}

static int oso_read_pos(const char **p, MTH_tdxReal *v)
{
    char *end;
    double d;
    errno = 0;
    if (!((**p >= '0' && **p <= '9') || **p == '-' || **p == '+')) return 0;
    d = strtod(*p, &end);
    if (errno || end == *p || !oso_coord(d)) return 0;
    *p = end;
    *v = (MTH_tdxReal)d;
    return 1;
}

static int oso_parse_entity(const char **p, OsoEntity *e)
{
    long flags, hp, maximum;
    if (!oso_read_int(p, 1, 1000000, &e->id) || *(*p)++ != ',' ||
        !oso_read_label(p, e->family) || !oso_read_label(p, e->model) ||
        !oso_read_int(p, 0, 255, &flags) || *(*p)++ != ',' ||
        !oso_read_int(p, 0, 255, &hp) || *(*p)++ != ',' ||
        !oso_read_int(p, 0, 255, &maximum) || *(*p)++ != ',' ||
        !oso_read_pos(p, &e->pos.xX) || *(*p)++ != ',' ||
        !oso_read_pos(p, &e->pos.xY) || *(*p)++ != ',' ||
        !oso_read_pos(p, &e->pos.xZ)) return 0;
    e->flags = (int)flags;
    e->hp = (int)hp;
    e->maximum = (int)maximum;
    e->interaction = 0;
    e->cast_pose = 0;
#ifdef OSO_ACTOR_POSE_H
    e->pose_site=e->pose_clip=e->pose_number=0;
    if (!strncmp(*p,",M1:",4)) return 1;
    if (!strncmp(*p,",P1:",4)) return 1; /* Parsed by the bounded WORLD decoder. */
#endif
    if (**p == ',') {
        long bits;
        const char *detail=++*p;
        if (!oso_read_int(p,1,99999999,&bits)) return 0;
        if (bits>255) {
            if (*detail=='0' || !oso_teensie_wire(e,(unsigned)bits)) return 0;
            e->cast_pose=(unsigned)bits;
            return 1;
        }
        if (!oso_interaction_valid((unsigned)bits)) return 0;
        if ((bits & 240) == OSO_SCRIPT_ACTION && (flags & 7) && (flags & 7) != 6) return 0;
        e->interaction = (int)bits;
    }
    return 1;
}

static void oso_set_hero_hp(HIE_tdstSuperObject *hero, int hp, int maximum)
{
    MS_tdxHandleToStandardGame s = oso_std(hero);
    if (!s || hp < 0 || hp > 255 || maximum < 0 || maximum > 255) return;
    if (maximum) {
        if (hp > maximum) return;
        if (s->ucHitPointsMaxMax && s->ucHitPointsMaxMax < maximum)
            fn_vStandardGameSetHitPointsMaxMax(s,(unsigned char)maximum);
        if (s->ucHitPointsMax != maximum)
            fn_vStandardGameSetHitPointsMax(s,(unsigned char)maximum);
    }
    if (hp <= s->ucHitPointsMax && hp != s->ucHitPoints)
        fn_vStandardGameSetHitPoints(s, (unsigned char)hp);
}

/* Never drive menus, cameras or general script controllers from a world packet.
 * Extend the list after checking a family on the corresponding engine build. */
static int oso_replicated_family(const char *family)
{
    static const char *allowed[] = {
        "Lums", "Cage",
        "grille", "boule_magique", "flamme", "baleine", "bebe_globox", "ptizetre"
    };
    unsigned i;
    for (i = 0; i < sizeof(allowed)/sizeof(allowed[0]); ++i)
        if (!strcmp(allowed[i], family)) return 1;
    return 0;
}

/* PC fixed scenery. IDs are one-based; family and model slots are zero-based.
 * Bind both names and slots because WORLD truncates labels. Retail scripts
 * end in KillPerso(Me); their earlier hit, fade, link and wait states are
 * not terminal. Reset 2 is player death, 3 is map load, 5 is NeverBack. */
typedef struct {
    const char *family,*model;
    unsigned channels;
    int states,initial_slot,elements,frames;
} OsoSceneryType;
static const OsoSceneryType oso_scenery_types[]={
    {"porte_bois","CEB_porte_bois",3,2,0,1,1},
    {"sparadrap_metal","STN_sparadrap_m",1,1,0,1,1},
    {"sparadrap","MIC_sparadrap",1,1,0,1,1},
    {"matos_terre","OLD_mur_a_eclat",38,27,19,9,1},
    {"bastion_cassabl","OLD_bastion_cas",8,13,0,4,18}
};
typedef struct {
    const char *map;
    int kind,family,model,reset,platform,initial;
    unsigned char ids[6];
} OsoScenerySite;
static const OsoScenerySite oso_scenery_sites[]={
    {"Bast_20",0,15,21,3,0,308,{22,24,56}},
    {"Bast_20",1,16,22,3,0,310,{23,44}},
    {"Bast_20",2,24,34,3,0,387,{42}},
    {"Bast_22",1,14,18,3,0,305,{19,22,23}},
    {"Cask_10",0,14,20,3,0,303,{30}},
    {"Cask_10",1,15,21,3,0,305,{31}},
    {"Earth_20",3,15,25,2,1,321,{48,51}},
    {"Helic_10",3,17,25,3,1,320,{36,41,70}},
    {"Helic_10",3,17,25,3,0,320,{96}},
    {"Learn_31",1,22,29,3,0,385,{37}},
    {"Mine_10",4,17,23,2,0,322,{24,28,29,30}},
    {"Morb_10",0,27,39,2,0,418,{81}},
    {"Morb_10",1,28,40,2,0,420,{82}},
    {"Plum_00",2,21,27,3,0,368,{32,35}},
    {"Plum_10",3,18,20,3,1,331,{22}},
    {"Plum_20",3,16,20,3,0,326,{21,58,59,66,113}},
    {"Rodeo_10",0,15,20,3,0,332,{21}},
    {"Rodeo_10",1,16,21,3,0,334,{22}},
    {"Rodeo_40",1,19,26,3,0,337,{40}},
    {"Rodeo_40",0,20,27,3,0,338,{41}},
    {"Seat_11",0,21,24,3,0,336,{27}},
    {"Seat_11",1,22,25,3,0,338,{28}},
    {"Water_10",1,21,27,3,0,371,{30,36}},
    {"Water_10",0,22,28,3,0,372,{31,35}},
    {"Whale_00",0,22,37,3,0,377,{55}},
    {"Whale_00",1,23,38,3,0,379,{56}},
    {"Whale_05",1,17,23,3,0,337,{25}},
    {"Whale_05",0,18,24,3,0,338,{26}}
};

static const OsoScenerySite *oso_scenery_site(long id)
{
    if (id<1 || id>113) return NULL;
    for (unsigned i=0;i<sizeof oso_scenery_sites/sizeof *oso_scenery_sites;i++) {
        const OsoScenerySite *p=oso_scenery_sites+i;
        if (strcmp(p->map,g_stEngineStructure.szLevelName)) continue;
        for (unsigned j=0;j<sizeof p->ids && p->ids[j];j++)
            if (p->ids[j]==id) return p;
    }
    return NULL;
}

static int oso_scenery_local(const OsoScenerySite *p,MS_tdxHandleToStandardGame st,
                             MS_tdxHandleTo3dData d,const char *family,const char *model)
{
    const OsoSceneryType *t;
    if (!p || !d || !st || (st->ucMiscFlags&GAM_C_Always) ||
        st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
        st->ucPlatFormType!=p->platform || st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
        (int)st->eInitFlagWhenDeadOrTaken!=p->reset || st->ucHitPoints || st->ucHitPointsMax ||
        st->ucHitPointsMaxMax ||
        !d->h_Family || d->h_Family->otObjectFamilyType!=p->family ||
        d->h_Family->ulNumberOfChannels!=d->ulNumberOfChannels ||
        !d->h_InitialState || !d->h_InitialState->p_stAnim ||
        d->h_InitialState->p_stAnim->uwNumOfA3dGENERAL!=p->initial) return 0;
    t=oso_scenery_types+p->kind;
    return d->ulNumberOfChannels==t->channels &&
           !strcmp(family,t->family) && !strcmp(model,t->model);
}

static int oso_scenery_bound(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    const OsoScenerySite *p;
    tdstEngineObject *obj;
    char family[16],model[16];
    if (!st || st->otObjectPersonalType<0 || st->otObjectPersonalType>=113 ||
        !(p=oso_scenery_site(st->otObjectPersonalType+1)) || st->otObjectFamilyType!=p->family ||
        st->otObjectModelType!=p->model || fn_h_StandardGameGetSuperObject(st)!=so ||
        (so->hFatherDyn!=gp_stDynamicWorld && so->hFatherDyn!=gp_stInactiveDynamicWorld) ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_SectInfo || obj->h_StandardGame!=st) return 0;
    oso_type_label(family,p->family,0);
    oso_type_label(model,p->model,1);
    return oso_scenery_local(p,st,obj->h_3dData,family,model);
}

/* Only accept state pointers from this family. matos_terre also contains
 * unrelated scenery: its wall poses occupy slots 16..24 (zero-based). */
static int oso_scenery_pose(const OsoSceneryType *t,MS_tdxHandleTo3dData d)
{
    tdxHandleToState state=LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
    int matched=!d->h_CurrentState;
    if (LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=t->states) return 0;
    for (int i=0;i<t->states;i++) {
        if (!state) return 0;
        if (i==t->initial_slot && (state!=d->h_InitialState ||
            state->p_stAnim->ucMaxNumberOfElements!=t->elements ||
            state->p_stAnim->uwNumberOfFrames!=t->frames)) return 0;
        if (state==d->h_CurrentState) {
            if (!state->p_stAnim || state->p_stAnim->d_stMorphDataArray ||
                (t->channels==38 && (i<16 || i>24))) return 0;
            matched=1;
        }
        if (i==t->states-1 && state!=LST2_M_StaticGetLastElement(&d->h_Family->hForStateArray))
            return 0;
        state=LST2_M_StaticGetNextElement(state);
    }
    return !state && matched;
}

/* PC roster at level load: zero-based 0..4 are Fix actors, followed by
 * all Always templates (including five Fix templates), then map actors.
 * Generated bodies have a separate, reusable 40-slot pool. */
static const struct {
    const char *map;
    unsigned char personal,models;
} oso_scenery_rosters[]={
    {"Bast_20",127,14}, {"Bast_22",66,11}, {"Cask_10",95,11},
    {"Cask_30",113,13}, {"Chase_10",146,19}, {"Earth_20",98,11},
    {"Helic_10",124,14}, {"Learn_31",88,14}, {"Mine_10",68,12},
    {"Morb_10",213,14}, {"Nave_10",185,14}, {"Nave_15",125,16},
    {"Nave_20",200,16}, {"Plum_00",145,12}, {"Plum_10",254,12},
    {"Plum_20",134,13}, {"Rodeo_10",51,10}, {"Rodeo_40",127,12},
    {"Seat_11",85,14}, {"Ski_60",61,12}, {"Water_10",107,14},
    {"Whale_00",113,17}, {"Whale_05",58,12}
};

/* SectInfo can move an actor out of a platform's tree without cutting
 * m_hPlatform. Check the full population while the validated mesh still
 * exists. Compare link values only; never follow a platform or report. */
static int oso_scenery_unlinked(HIE_tdstSuperObject *const *nodes,unsigned n)
{
    HIE_tdstSuperObject *queue[1024]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    unsigned char fixed[256]={0},pooled[40]={0};
    unsigned end=2,remaining;
    long types=g_stObjectTypes.hPersonalType.lNumberOfElementsDyn;
    long models=g_stAlways.ALW_h_LstAlwaysModel.lNumberOfElementsDyn;
    unsigned i;
    for (i=0;i<sizeof oso_scenery_rosters/sizeof *oso_scenery_rosters;i++)
        if (!strcmp(oso_scenery_rosters[i].map,g_stEngineStructure.szLevelName)) break;
    if (i==sizeof oso_scenery_rosters/sizeof *oso_scenery_rosters ||
        types!=oso_scenery_rosters[i].personal || models!=oso_scenery_rosters[i].models ||
        g_stAlways.ulMaxNumberOfAlways!=40 || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator) return 0;
    remaining=(unsigned)(types-models);
    for (unsigned head=0;head<end;head++) {
        HIE_tdstSuperObject *parent=queue[head],*prev=NULL;
        long left=parent->lNumberOfElementsDyn;
        for (HIE_tdstSuperObject *s=parent->hFirstElementDyn;s;s=s->hNextBrotherDyn) {
            if (left<=0 || end==sizeof queue/sizeof *queue || s==queue[0] || s==queue[1] ||
                s->hFatherDyn!=parent || s->hPrevBrotherDyn!=prev) return 0;
            --left;
            queue[end++]=prev=s;
            if (s->ulTypeOfLinkedObject!=HIE_C_ulActor) continue;
            MS_tdxHandleToStandardGame st=oso_std(s);
            if (!st || st->h_SuperObject!=s) return 0;
            long id=st->otObjectPersonalType;
            if (st->ucMiscFlags&GAM_C_Always) {
                if (id<C_AlwaysObjectType || id>=C_AlwaysObjectType+40) return 0;
                unsigned rank=(unsigned)(id-C_AlwaysObjectType);
                if (pooled[rank] || s!=g_stAlways.d_stAlwaysSuperObject+rank ||
                    !g_stAlways.d_hAlwaysGenerator[rank]) return 0;
                pooled[rank]=1;
            } else {
                if (id<0 || id>=types || (id>=5 && id<5+models) || fixed[id]) return 0;
                fixed[id]=1;
                --remaining;
            }
            tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(s);
            if (!obj->h_Dynam) continue;
            DNM_tdstDynamics *dyn=fn_p_stDynamGetDynamicsSO(s);
            if (!dyn || !DNM_M_bDynamicsIsBaseSize(dyn) ||
                (DNM_M_bDynamicsIsComplexSize(dyn) && !DNM_M_bDynamicsIsAdvancedSize(dyn))) return 0;
            if (!DNM_M_bDynamicsIsComplexSize(dyn)) continue;
            HIE_tdstSuperObject *link=DNM_M_hDynamicsGetPlatformSO(dyn);
            if (!link) continue;
            if (s==nodes[0]) return 0;
            for (unsigned j=0;j<n;j++) if (link==nodes[j]) return 0;
        }
        if (left || parent->hLastElementDyn!=prev) return 0;
    }
    if (remaining) return 0;
    /* A detached live slot invalidates the census. Pseudo-isolated free
     * slots may retain a next sibling; their engine objects are cleared. */
    for (i=0;i<40;i++) if (!pooled[i]) {
        HIE_tdstSuperObject *slot=g_stAlways.d_stAlwaysSuperObject+i;
        if (g_stAlways.d_hAlwaysGenerator[i] || slot->ulTypeOfLinkedObject!=HIE_C_ulActor)
            return 0;
        tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(slot);
        if (!obj || obj->h_StandardGame || obj->h_Dynam) return 0;
    }
    return 1;
}

/* PLA_fn_vDesInitAllChildOfCharacter releases channel pointers even when
 * the child list is empty. Require a bijection between locally owned mesh
 * nodes and the entire hierarchy, including zoom nodes. Never cut a rider
 * loose. A later explicit row can retry after normal native detachment. */
static int oso_scenery_mesh(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d,int active)
{
    HIE_tdstSuperObject *nodes[1+2*38]={so};
    unsigned n=1,used=1,channels=0;
    CHN_tdxHandleToChannel c=d->hFirstActiveChannel;
    if (!so->hFirstElementDyn) return !so->hLastElementDyn && !so->lNumberOfElementsDyn && !c &&
        oso_scenery_unlinked(nodes,n);
    if (!active || !c || !d->hArrayOfChannels || d->ulNumberOfChannels>38 ||
        !d->h_CurrentState || !d->h_CurrentState->p_stAnim ||
        d->h_CurrentState->p_stAnim->d_stMorphDataArray) return 0;
    for (;c;c=c->p_stNextActiveChannel) {
        unsigned i;
        if (++channels>d->ulNumberOfChannels ||
            channels>d->h_CurrentState->p_stAnim->ucMaxNumberOfElements) return 0;
        for (i=0;i<d->ulNumberOfChannels && d->hArrayOfChannels+i!=c;i++) {}
        if (i==d->ulNumberOfChannels || c->bControlledChannel || !c->hSupObject) return 0;
        nodes[n++]=c->hSupObject;
        if (c->hZoomSupObject) nodes[n++]=c->hZoomSupObject;
    }
    for (unsigned i=1;i<n;i++)
        for (unsigned j=0;j<i;j++) if (nodes[i]==nodes[j]) return 0;
    for (unsigned i=0;i<used;i++) {
        HIE_tdstSuperObject *prev=NULL;
        long count=0;
        for (HIE_tdstSuperObject *s=nodes[i]->hFirstElementDyn;s;s=s->hNextBrotherDyn) {
            unsigned j;
            for (j=used;j<n && nodes[j]!=s;j++) {}
            if (j==n || s->hFatherDyn!=nodes[i] || s->hPrevBrotherDyn!=prev ||
                (s->ulTypeOfLinkedObject!=HIE_C_ulSuperObject &&
                 s->ulTypeOfLinkedObject!=HIE_C_ulPO &&
                 s->ulTypeOfLinkedObject!=HIE_C_ulPO_Mirror)) return 0;
            nodes[j]=nodes[used];
            nodes[used++]=prev=s;
            ++count;
        }
        if (nodes[i]->hLastElementDyn!=prev || nodes[i]->lNumberOfElementsDyn!=count) return 0;
    }
    return used==n && oso_scenery_unlinked(nodes,n);
}

/* The paired WORLD buffer belongs to oso_net for this poll only. It accepts
 * increasing ticks within a visit. Never queue a kill or cache an actor. */
static int oso_scenery_frame(const char *line,unsigned long tick,long partial,
                             int seat,unsigned long epoch)
{
    return line && !partial && tick && tick==oso_snapshot_tick() && line==oso_world_line() &&
        epoch && epoch==oso_snapshot_epoch() && seat>=1 && seat<=4 && seat==oso_seat() &&
        (oso_roster()&(1u<<(seat-1))) && oso_level() &&
        !strcmp(oso_level(),g_stEngineStructure.szLevelName) &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        !oso_reconnecting() && !oso_link_stalled() && !oso_team_wipe() &&
        !oso_party_paused() && !oso_completed() && !oso_encounter_held() && !oso_scene_active() &&
        oso_scene_visit() && oso_scene_current(tick);
}

/* A render may reuse the last pair. Consume each eligible batch once,
 * including refusals. Roster changes can advance epoch without a new WORLD.
 * Store no object state: a reconnect can start at a lower tick. */
static struct { unsigned long visit,epoch,tick; } oso_scenery_last;
static int oso_scenery_begin(const char *line,unsigned long tick,long partial,
                              int seat,unsigned long epoch)
{
    unsigned long visit=oso_scene_visit();
    if (!oso_scenery_frame(line,tick,partial,seat,epoch)) return 0;
    if (visit==oso_scenery_last.visit && (tick==oso_scenery_last.tick ||
        (epoch==oso_scenery_last.epoch && tick<oso_scenery_last.tick))) return 0;
    oso_scenery_last.visit=visit;
    oso_scenery_last.epoch=epoch;
    oso_scenery_last.tick=tick;
    return 1;
}

/* A native platform reference may outlast the hierarchy link for a frame. */
static int oso_scenery_occupied(HIE_tdstSuperObject *so)
{
    for (int i=1;i<=4;i++) {
        HIE_tdstSuperObject *rider=oso_player_actor(i);
        DNM_tdstDynamics *dyn;
        if (!rider || rider->ulTypeOfLinkedObject!=HIE_C_ulActor) continue;
        if (rider->hFatherDyn==so) return 1;
        dyn=fn_p_stDynamGetDynamicsSO(rider);
        if (dyn && DNM_M_bDynamicsIsComplexSize(dyn) && DNM_M_hDynamicsGetPlatformSO(dyn)==so)
            return 1;
    }
    return 0;
}

static int oso_scenery_retire(const OsoEntity *e,const char *line,unsigned long tick,
                               long partial,int seat,unsigned long epoch)
{
    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*found=NULL;
    const OsoScenerySite *p;
    const OsoSceneryType *t;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    int active=0;
    /* Bit 5 is culling metadata (Bast_20 #56 is 46 -> 43). Bit 7 is TooFar. */
    if (!roots[0] || !roots[1] || roots[0]==roots[1] ||
        (e->flags&~(GAM_C_TooFar|GAM_C_UselessCulling))!=11 ||
        e->interaction || e->cast_pose || e->hp || e->maximum ||
        !(p=oso_scenery_site(e->id)) || !oso_scenery_frame(line,tick,partial,seat,epoch)) return 0;
    t=oso_scenery_types+p->kind;
    if (strcmp(t->family,e->family) || strcmp(t->model,e->model)) return 0;
    for (int r=0;r<2;r++) {
        long left=roots[r]->lNumberOfElementsDyn;
        HIE_tdstSuperObject *prev=NULL;
        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            if (left<=0 || so->hPrevBrotherDyn!=prev || so->hFatherDyn!=roots[r]) return 0;
            --left;
            prev=so;
            st=oso_std(so);
            if (!st || st->otObjectPersonalType!=e->id-1) continue;
            if (found) return 0;
            found=so;
            active=!r;
        }
        if (left || roots[r]->hLastElementDyn!=prev) return 0;
    }
    if (!found || !oso_scenery_bound(found)) return 0;
    st=oso_std(found);
    obj=HIE_fn_hGetSuperObjectObject(found);
    if ((st->ucMiscFlags&~(GAM_C_TooFar|GAM_C_UselessCulling))!=(active ? 14 : 10) ||
        oso_has_script_action(st) || oso_scenery_occupied(found) || !oso_scenery_pose(t,obj->h_3dData) ||
        !oso_scenery_mesh(found,obj->h_3dData,active)) return 0;
#ifdef OSO_CONTACT_GUEST
    if (oso_bound_interaction(found)) return 0;
    { extern int oso_contact_commit(MS_tdxHandleTo3dData);
      if (!oso_contact_commit(obj->h_3dData)) return 0; }
#endif
    fn_vKillEngineObjectNotAlways(obj);
    oso_puzzle_log("REMOVE",tick,e->id,seat,st->ucMiscFlags);
    return 1;
}

/* Reserve the slot before considering labels, so mismatched or unsafe rows
 * cannot fall through to a generic platform, carry or panel removal. */
static int oso_scenery_reserved(const OsoEntity *e)
{
    return (e->flags&GAM_C_DesactivateAtAll) && oso_scenery_site(e->id)!=NULL;
}

/* PC falling supports. The placement's initial state and its current
 * platform type are independent. P304 may change the latter in either
 * direction. A retired actor carries no PLATFORM row or interaction. */
typedef struct {
    const char *map;
    int kind,family,model,zone,reset,initial;
    unsigned char ids[65];
} OsoFallSite;
static const OsoSceneryType oso_fall_types[]={
    {"planches","STN_planches",5,2,1,3,1},
    {"can_varap01","STN_varappe",2,1,0,2,1},
    {"passerelle","MIC_PasserelleM",1,2,0,1,1},
    {"planches","STN_planches",5,2,0,1,1},
    {"filethoriz","STN_filetGI",2,1,0,2,1},
};
static const OsoFallSite oso_fall_sites[]={
    {"Cask_10",0,23,32,0,0,334,{48}},
    {"Cask_30",0,26,35,5,2,404,{51,52}},
    {"Cask_30",1,27,36,5,2,405,{54}},
    {"Chase_10",0,17,25,5,2,335,{26,29}},
    {"Chase_10",0,17,25,0,0,335,{39,40,42}},
    {"Chase_10",0,17,25,5,0,335,{41,43,44,45,46,47,48}},
    {"Chase_10",2,30,41,5,2,423,{103}},
    {"Chase_10",0,17,25,5,3,335,{104,106,107}},
    {"Chase_10",0,17,25,0,2,335,{108}},
    {"Learn_31",3,21,28,5,3,383,{35}},
    {"Nave_10",0,16,20,5,2,314,{21,23,32,36,64,65,70,77,81,83,88,90,94}},
    {"Nave_10",3,16,20,5,2,313,{22,24,25,28,30,31,33,34,35,37,38,39,40,41,42,45,46,51,52,53,54,55,57,58,59,60,61,63,66,67,69,71,72,73,74,76,79,80,82,86,87,91,92,93,95,107,137,166,167}},
    {"Nave_10",1,17,22,5,2,315,{27,68,84,85}},
    {"Nave_10",4,20,26,5,2,321,{47,48,49,50,56,89}},
    {"Nave_15",0,16,22,5,2,326,{23,27,29,31,34,36,44,47}},
    {"Nave_15",3,16,22,5,2,325,{24,26,28,30,32,33,35,37,38,39,42,43,45,46,49,50,51,52,53,54,55,56,75,89,90,91,92,93,94}},
    {"Nave_15",4,18,24,5,2,327,{40,41,82,105}},
    {"Nave_20",3,15,22,5,2,321,{23,26,27,28,29,31,35,36,40,42,44,47,48,52,53,56,58,60,64,65,67,69,70,71,72,73,77,121,123,124,125,126,127,128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,143}},
    {"Nave_20",0,15,22,5,2,322,{24,25,30,32,43,54,55,66,68,75,122}},
    {"Nave_20",4,20,27,5,2,327,{61,62,74,76,78,114,156}},
    {"Ski_60",0,16,21,0,0,309,{23,24,25}},
};

static const OsoFallSite *oso_fall_site(long id)
{
    if (id<21 || id>167) return NULL;
    for (unsigned i=0;i<sizeof oso_fall_sites/sizeof *oso_fall_sites;i++) {
        const OsoFallSite *p=oso_fall_sites+i;
        if (strcmp(g_stEngineStructure.szLevelName,p->map)) continue;
        for (unsigned j=0;j<sizeof p->ids && p->ids[j];j++) if (p->ids[j]==id) return p;
    }
    return NULL;
}

static int oso_fall_bound(const OsoFallSite *p,HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    MS_tdxHandleTo3dData d;
    const OsoSceneryType *t;
    char family[16],model[16];
    if (!p || !st || st->otObjectPersonalType<0 || st->otObjectPersonalType>=167 ||
        oso_fall_site(st->otObjectPersonalType+1)!=p || st->h_SuperObject!=so ||
        (st->ucMiscFlags&GAM_C_Always) ||
        st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
        (int)st->eInitFlagWhenOutOfZone!=p->zone || (int)st->eInitFlagWhenDeadOrTaken!=p->reset ||
        st->ucHitPoints || st->ucHitPointsMax || st->ucHitPointsMaxMax ||
        (so->hFatherDyn!=gp_stDynamicWorld && so->hFatherDyn!=gp_stInactiveDynamicWorld) ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=st ||
        !obj->h_SectInfo || !obj->h_Dynam || !(d=obj->h_3dData) || !d->h_Family ||
        d->h_Family->otObjectFamilyType!=p->family ||
        d->h_Family->ulNumberOfChannels!=d->ulNumberOfChannels ||
        !d->h_InitialState || !d->h_InitialState->p_stAnim ||
        d->h_InitialState->p_stAnim->uwNumOfA3dGENERAL!=p->initial) return 0;
    t=oso_fall_types+p->kind;
    oso_type_label(family,p->family,0);
    oso_type_label(model,p->model,1);
    if (strcmp(family,t->family) || strcmp(model,t->model) || d->ulNumberOfChannels!=t->channels ||
        st->ucPlatFormType>1 || (!st->ucPlatFormType &&
        strcmp(model,"STN_planches") && strcmp(model,"STN_filetGI"))) return 0;
    return oso_scenery_pose(t,d);
}

static int oso_fall_reserved(const OsoEntity *e)
{
    return (e->flags&GAM_C_DesactivateAtAll) && oso_fall_site(e->id)!=NULL;
}

/* The caller consumed this current paired batch once, via oso_scenery_begin.
 * A failed attempt never detaches a passenger or queues a deferred removal. */
static int oso_fall_retire(const OsoEntity *e,const char *line,unsigned long tick,
                           long partial,int seat,unsigned long epoch,
                           const OsoRotation *turns,int count)
{
    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*found=NULL;
    const OsoFallSite *p=oso_fall_site(e->id);
    const OsoSceneryType *t;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    int active=0;
    if (!p || !roots[0] || !roots[1] || roots[0]==roots[1] ||
        !oso_scenery_frame(line,tick,partial,seat,epoch) ||
        (e->flags&~(GAM_C_TooFar|GAM_C_UselessCulling))!=11 ||
        e->interaction || e->cast_pose || e->hp || e->maximum ||
        (oso_platform_frame(tick) && !count)) return 0;
    for (int j=0;j<count;j++) if (turns[j].id==e->id) return 0;
    t=oso_fall_types+p->kind;
    if (strcmp(e->family,t->family) || strcmp(e->model,t->model)) return 0;
    for (int r=0;r<2;r++) {
        long left=roots[r]->lNumberOfElementsDyn;
        HIE_tdstSuperObject *prev=NULL;
        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            if (left<=0 || so->hPrevBrotherDyn!=prev || so->hFatherDyn!=roots[r]) return 0;
            --left;
            prev=so;
            st=oso_std(so);
            if (!st || st->otObjectPersonalType!=e->id-1) continue;
            if (found) return 0;
            found=so;
            active=!r;
        }
        if (left || roots[r]->hLastElementDyn!=prev) return 0;
    }
    if (!found || !oso_fall_bound(p,found)) return 0;
    st=oso_std(found);
    obj=HIE_fn_hGetSuperObjectObject(found);
    /* A sector can reset independently on each machine. Keep type-0 reset
     * objects at the original active/platform eligibility until a host reset
     * generation is available. Apply all occupancy checks there too. */
    if ((!p->reset && (!active || !st->ucPlatFormType)) ||
        (st->ucMiscFlags&~(GAM_C_TooFar|GAM_C_UselessCulling))!=(active ? 14 : 10) ||
        oso_bound_interaction(found) || oso_has_script_action(st) || oso_scenery_occupied(found) ||
        !oso_scenery_mesh(found,obj->h_3dData,active)) return 0;
#ifdef OSO_CONTACT_GUEST
    { extern int oso_contact_commit(MS_tdxHandleTo3dData);
      if (!oso_contact_commit(obj->h_3dData)) return 0; }
#endif
    fn_vKillEngineObjectNotAlways(obj);
    oso_puzzle_log("REMOVE",tick,e->id,seat,st->ucMiscFlags);
    return 1;
}


struct OsoMegaProfile;
static const struct OsoMegaProfile *oso_mega_profile(MS_tdxHandleToStandardGame);
static int oso_mega_mirror(const OsoEntity *,unsigned long);

static HIE_tdstSuperObject *oso_script_target(tdstEngineObject *obj)
{
    MS_tdxHandleToStandardGame s;
    HIE_tdstSuperObject *so;
    char family[16], model[16];
    if (!obj || !(s=obj->h_StandardGame) || !obj->h_3dData || !obj->h_SectInfo ||
        s->eInitFlagWhenDeadOrTaken == OI_Always || (s->ucMiscFlags & GAM_C_DesactivateAtAll))
        return NULL;
    if (oso_mega_profile(s)) return NULL;
    so = fn_h_StandardGameGetSuperObject(s);
    if (!so || (so->hFatherDyn != gp_stDynamicWorld && so->hFatherDyn != gp_stInactiveDynamicWorld) ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        HIE_fn_hGetSuperObjectObject(so) != obj) return NULL;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (!strcmp(model,"_") || !strcmp(family,"_")) return NULL;
    if (oso_replicated_enemy(so)) return NULL; /* Combat owns enemy retirement. */
    /* Preserve guest kill authority after a support loses its platform type.
     * I1 itself may still establish the native platform and choose its clip. */
    if (oso_seat() && !s->ucPlatFormType && s->otObjectPersonalType>=0 &&
        s->otObjectPersonalType<167) {
        const OsoFallSite *fall=oso_fall_site(s->otObjectPersonalType+1);
        if (fall && fall->reset && oso_fall_bound(fall,so)) return so;
    }
    if (oso_seat() && oso_scenery_bound(so)) return so;
    return oso_replicated_family(family) || oso_bound_interaction(so) ||
           fn_ucStandardGameGetPlatFormType(s) ? so : NULL;
}

int oso_world_guard_action(void *object)
{
    tdstEngineObject *obj=object;
#ifdef RAYMAN2_REGRESS
    /* Astro_00 #22 I1 disables #14 and I8 releases it on defeat. A
     * guest can run I1 before the first packet, then skip I8 while
     * following host poses. Keep the shell activable for VEHICLE. */
    if (oso_seat() && obj && obj->h_StandardGame &&
        !strcmp(g_stEngineStructure.szLevelName,"Astro_00") &&
        oso_shell_proxy_guard(fn_h_StandardGameGetSuperObject(obj->h_StandardGame))) return 1;
    if (oso_seat() && obj && oso_carmen_id(obj->h_StandardGame) &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying) return 1;
#endif
    return oso_seat() && oso_snapshot_tick() && g_stEngineStructure.eEngineMode == E_EM_ModePlaying &&
           oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
           (oso_script_target(obj) != NULL || (obj && obj->h_StandardGame &&
            oso_local_puzzle(fn_h_StandardGameGetSuperObject(obj->h_StandardGame))));
}

void oso_world_script_action(void *object, int active)
{
    tdstEngineObject *obj = (tdstEngineObject *)object;
    MS_tdxHandleToStandardGame s;
    unsigned state = active ? 2u : 1u;
    if (oso_seat() || !getenv("OSO_DIR") || g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        !oso_script_target(obj)) return;
    s = obj->h_StandardGame;
    if (oso_script_action_tag(state,s->ucMiscFlags))
        oso_script_actions[s->otObjectPersonalType] = (unsigned char)state;
}

/* Explicit script actions are reversible. Never resurrect a killed actor
 * or infer a script decision from ordinary visibility and sector changes. */
static void oso_sync_script_action(const OsoEntity *e, HIE_tdstSuperObject *second)
{
    HIE_tdstSuperObject *roots[2], *so;
    int pass, active = !!(e->flags & GAM_C_Active);
    roots[0] = gp_stDynamicWorld;
    roots[1] = gp_stInactiveDynamicWorld;
    for (pass=0; pass<2; ++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s = oso_std(so);
            tdstEngineObject *obj;
            char family[16], model[16];
            if (!s || s->otObjectPersonalType+1 != e->id || !oso_world_actor(so,second)) continue;
            obj = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (oso_learn_pair_id(s) || !oso_world_guard_action(obj)) return;
#ifdef RAYMAN2_REGRESS
            if (oso_bast10_id(so) || oso_carmen_id(oso_std(so)) || oso_island_id(so)) return;
#endif
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            if (strcmp(family,e->family) || strcmp(model,e->model)) return;
            if (active) {
                if (!(s->ucMiscFlags & (GAM_C_Activable|GAM_C_Active)) &&
                    gp_stDynamicWorld->hGlobalMatrix && HIE_fn_hGetSuperObjectMatrix(so) &&
                    fn_p_st3dDataGetCurrentFrame(obj->h_3dData))
                    fn_vForceActiveAnObject(obj);
            } else if ((s->ucMiscFlags & GAM_C_Activable) && !so->hFirstElementDyn) {
                fn_vDesactiveAnObject(obj);
            }
            return;
        }
    }
}

/* Reconcile the two halves of a dispenser cycle even after a late join.
 * The stream can miss the inactive step, so an active placement also goes
 * through the ordinary fixed-ID transform path below. Never touch a pool. */
static void oso_sync_puzzle(const OsoEntity *e, unsigned long tick, int partial)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    int pass,kind=oso_puzzle_kind(g_stEngineStructure.szLevelName,e->id,e->family,e->model);
    int button=oso_dormant_switch(g_stEngineStructure.szLevelName,e->id,e->family,e->model,
                                  e->flags,e->interaction);
    if ((!kind && !button) || tick!=oso_snapshot_tick() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    /* One path for both active and culled switches. A button signal must
     * never relocate, activate or destroy the guest's fixed object. */
    if ((button || kind==OSO_PUZZLE_PANEL) && (partial || (e->flags & GAM_C_Always))) return;
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            tdstEngineObject *obj;
            int action;
            const char *event;
            if (!s || s->otObjectPersonalType+1!=e->id) continue;
            if (button) {
                if (so->hFatherDyn==roots[pass] && (s->ucMiscFlags & 7u)==(pass ? 2u : 6u) &&
                    oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) && oso_linked_button(so,6))
                    oso_apply_interaction(so,(unsigned)e->interaction);
                return;
            }
            if (!strcmp(g_stEngineStructure.szLevelName,"Morb_10") ||
                (kind==OSO_PUZZLE_PANEL && !strcmp(g_stEngineStructure.szLevelName,"Cask_10"))) {
                if ((e->flags&GAM_C_Always) || !oso_snapshot_epoch() ||
                    (kind==OSO_PUZZLE_PANEL && (s->ucMiscFlags&7u)!=(pass ? 2u : 6u))) return;
            }
            if (!strcmp(g_stEngineStructure.szLevelName,"Water_10")) {
                if ((e->flags&GAM_C_Always) || !oso_snapshot_epoch()) return;
                action=oso_water_action(kind,e->flags,e->interaction,s->ucMiscFlags);
            } else action=oso_puzzle_action(kind,e->flags,e->interaction,s->ucMiscFlags);
            if (!action || so->hFatherDyn!=roots[pass] || oso_local_puzzle(so)!=kind) return;
            obj=HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_3dData || !obj->h_SectInfo || obj->h_StandardGame!=s ||
                s->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken) return;
            /* oso_local_puzzle checked the exact reset policy for every
             * profile except Bast_22. Its fixed barrel #21 has OI_Always;
             * that is distinct from the rejected GAM_C_Always pool flag. */
            if (!strcmp(g_stEngineStructure.szLevelName,"Bast_22") &&
                s->eInitFlagWhenDeadOrTaken!=(kind==OSO_PUZZLE_PANEL ?
                    OI_WhenMapJustLoaded : OI_Always)) return;
            if (action==OSO_PUZZLE_REMOVE) {
                fn_vKillEngineObjectNotAlways(obj);
                event="REMOVE";
            } else if (action==OSO_PUZZLE_STORE) {
                /* An already culled barrel only needs its pending activation
                 * cleared. Do not tear down its animation channels twice. */
                if (s->ucMiscFlags & GAM_C_Active) fn_vDesactiveAnObject(obj);
                else fn_vStandardGameSetIsActivable(s,0);
                event="STORE";
            } else {
                if (!gp_stDynamicWorld->hGlobalMatrix || !HIE_fn_hGetSuperObjectMatrix(so) ||
                    !fn_p_st3dDataGetCurrentFrame(obj->h_3dData)) return;
                fn_vForceActiveAnObject(obj);
                event="REUSE";
            }
            oso_puzzle_log(event,tick,e->id,oso_seat(),s->ucMiscFlags);
            return;
        }
    }
}

static void oso_collectible_log(const OsoEntity *e, unsigned long tick, unsigned before,
                                MS_tdxHandleToStandardGame st)
{
    const char *path=getenv("OSO_PICKUP_APPLY_LOG");
    FILE *out=path && *path ? fopen(path,"ab") : NULL;
    if (!out) return;
    fprintf(out,"RETIRED %s %lu %d %lu %ld %s %s %d %u %u\n",
        g_stEngineStructure.szLevelName,tick,oso_seat(),oso_snapshot_epoch(),e->id,
        e->family,e->model,e->flags,before,(unsigned)st->ucMiscFlags);
    fclose(out);
}

/* The decoded row precedes the generic HP setter (which rejects 1/0).
 * Stage by designer key. No actor handle survives WORLD application. */
enum { OSO_WOUND_SLOTS=80 };
typedef struct {
    OsoGuestSwitch stamp;
    unsigned char hp[OSO_WOUND_SLOTS];
    unsigned char upper_removed,upper_live;
} OsoLearnCageSample;
static unsigned long oso_learn_apply_serial;
static OsoLearnCageSample oso_learn_cages;
static unsigned oso_cage_live_key(MS_tdxHandleToStandardGame);
static struct {
    OsoGuestSwitch stamp;
    unsigned long visit;
    unsigned char hp[OSO_WOUND_SLOTS];
    unsigned char present[256];
} oso_cage_health;
static void oso_cage_stage_health(const OsoEntity *,long,unsigned long,unsigned long,int);

/* In sample.h before oso_learn_cage_row. Call for both the current row
 * and each row in oso_learn_wound_run. Keep the existing Learn_10 gates. */
static int oso_cage_hit_flags(unsigned key,int flags)
{
    switch (key) {
    case 847: case 849: case 850: case 851: case 852: case 854: case 861:
    case 863: case 865: case 867: case 869: case 870: case 877: case 879:
    case 880: case 885: case 887: case 895: case 897: case 898: case 899:
        /* Activable + Active + AllSecondPassDone. The host can also set
         * UselessCulling (0x20) or TooFar (0x80) on these fixed actors. */
        return (flags & ~0xa0)==14;
    case 840: /* Learn_10 #78: active with optional UselessCulling. */
        return flags==14 || flags==46;
    case 841:
        return flags==14;
    default:
        return key>=842 && key<=919 && (flags & ~GAM_C_UselessCulling)==14;
    }
}

static void oso_learn_cage_row(const OsoEntity *e,MS_tdxHandleToStandardGame s,
                               unsigned long tick,int seat,long partial)
{
    unsigned long epoch=oso_snapshot_epoch();
    unsigned key;
    if (partial || !tick || tick!=oso_snapshot_tick() || !epoch || seat<1 || seat>4 ||
        seat!=oso_seat() || !oso_level() || _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        s->otObjectPersonalType+1!=e->id ||
        (s->ucMiscFlags&(7|GAM_C_Always))!=6 || strcmp(e->family,"Cage") ||
        strcmp(e->model,"ARG_CageLums") || e->interaction || e->cast_pose || e->maximum) return;
    key=oso_cage_live_key(s);
    if (!key || s->ucPlatFormType!=(key==852)) return;
    if (key==841 && e->id==64 && !_stricmp(oso_level(),"Learn_10") &&
        (e->flags==11 || (e->flags==14 && e->pos.xX==32.6047f &&
         e->pos.xY==106.09f && e->pos.xZ==33.8677f)) && !e->hp) {
        oso_learn_cages.stamp=(OsoGuestSwitch){tick,epoch,seat};
        oso_learn_cages.upper_removed=e->flags==11;
        oso_learn_cages.upper_live=e->flags==14;
        return;
    }
    if (!oso_cage_hit_flags(key,e->flags) || (e->hp!=1 && e->hp!=2)) return;
    oso_learn_cages.stamp=(OsoGuestSwitch){tick,epoch,seat};
    oso_learn_cages.hp[key-840u]=(unsigned char)e->hp;
}

/* GameEng.c includes entities before pickups. Keep the profile and animation
 * dependencies in pickups; WORLD only asks whether cleanup is safe now. */
static int oso_cage_cleanup(HIE_tdstSuperObject *,HIE_tdstSuperObject *,
                            tdstEngineObject *,MS_tdxHandleToStandardGame,
                            unsigned,tdxHandleToState *);

static int oso_world_cage_safe(const OsoEntity *e,unsigned long tick,
                               HIE_tdstSuperObject *so,HIE_tdstSuperObject *root,
                               tdstEngineObject *obj,MS_tdxHandleToStandardGame s)
{
    if (oso_collectible_model(e->family,e->model)!=2) return 1;
    return !e->interaction && (e->flags&(7|GAM_C_Always))==3 &&
           e->id==s->otObjectPersonalType+1 && tick && tick==oso_snapshot_tick() &&
           oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
           g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           oso_cage_cleanup(so,root,obj,s,0,NULL);
}

/* A late guest may have no local player in the pickup's sector. An explicit
 * fixed retirement can be applied there just as during checkpoint restore.
 * Never cache a pointer or a removal across a level change. */
static int oso_sync_dormant_collectibles(const OsoEntity *entries,int count,
                                        HIE_tdstSuperObject *second,unsigned long tick)
{
    HIE_tdstSuperObject *root=gp_stInactiveDynamicWorld,*so,*next;
    int indices[OSO_ENTITY_CAP], n=0, removed=0;
    if (!root || tick!=oso_snapshot_tick() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    for (int i=0;i<count;++i) {
        const OsoEntity *e=&entries[i];
        if (!(e->flags&GAM_C_Always) && !e->interaction && (e->flags&5)==1 &&
            oso_collectible_model(e->family,e->model)) indices[n++]=i;
    }
    if (!n) return 0;
    for (so=root->hFirstElementDyn;so;so=next) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        next=so->hNextBrotherDyn;
        if (!st || so->hFatherDyn!=root || (st->ucMiscFlags&7u)!=2u ||
            !oso_world_actor(so,second)) continue;
        for (int j=0;j<n;++j) {
            const OsoEntity *e=&entries[indices[j]];
            char family[16],model[16];
            tdstEngineObject *obj;
            unsigned before=st->ucMiscFlags;
            if (st->otObjectPersonalType+1!=e->id) continue;
            if (!oso_collectible_retired(e->flags,e->interaction,before,
                   st->eInitFlagWhenDeadOrTaken==OI_NeverBackWhenTaken,
                   st->eInitFlagWhenDeadOrTaken==OI_WhenMapJustLoaded)) break;
            oso_type_label(family,st->otObjectFamilyType,0);
            oso_type_label(model,st->otObjectModelType,1);
            if (strcmp(family,e->family) || strcmp(model,e->model)) break;
            obj=HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_3dData || obj->h_StandardGame!=st) break;
            if (!oso_world_cage_safe(e,tick,so,root,obj,st)) break;
            fn_vKillEngineObjectNotAlways(obj);
            oso_collectible_log(e,tick,before,st);
            ++removed;
            break;
        }
    }
    return removed;
}

extern int oso_apply_scaled_hp(void *so, int hp, int maximum);
extern int oso_enemy_frame(unsigned long);
extern int oso_dormant_enemy_pool(long,const char *,const char *,unsigned,int,int);
extern int oso_boss_pool(long,const char *,const char *,int,int);
extern int oso_boss_can_wake(void *);
extern int oso_boss_identity(void *);
extern int oso_guardian_rebased_pool(int hp,int maximum);

#ifdef OSO_BAST_GUNNER
#ifdef RAYMAN2_REGRESS
#define OSO_PIRATE_WORLD 1
static int oso_pirate_frame(const char *,unsigned long,long,int);
static int oso_pirate_start(HIE_tdstSuperObject *,const OsoEntity *);
static void oso_proxy_accepted(HIE_tdstSuperObject *,const OsoEntity *);
static int oso_culled_proxy(const OsoEntity *);
#endif
static int oso_gunner_packet(const OsoEntity *,int);
static void oso_gunner_signal(MS_tdxHandleToStandardGame,const OsoEntity *);
#endif

static int oso_retire_dormant_enemy(const OsoEntity *e,HIE_tdstSuperObject *second,int paired)
{
    HIE_tdstSuperObject *root=gp_stInactiveDynamicWorld,*so;
    if (!root || e->interaction) return 0;
    for (so=root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame s=oso_std(so);
        char family[16],model[16];
        tdstEngineObject *obj;
        if (!s || s->otObjectPersonalType+1!=e->id) continue;
        if (so->hFatherDyn!=root || so->hFirstElementDyn ||
            (s->ucMiscFlags&7u)!=GAM_C_Activable || !oso_world_actor(so,second) ||
            !oso_replicated_enemy(so) || s->eInitFlagWhenDeadOrTaken==OI_Always ||
            !!(e->flags&GAM_C_Activable)!=(s->eInitFlagWhenDeadOrTaken!=OI_NeverBackWhenTaken)) return 0;
        if (paired) {
            if (s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded) return 0;
            if (e->id==23) {
                if (s->otObjectFamilyType!=13 || s->otObjectModelType!=16) return 0;
            } else if (e->id!=14 || s->otObjectFamilyType!=11 || s->otObjectModelType!=13 ||
                       !oso_guardian_rebased_pool(e->hp,e->maximum)) return 0;
        }
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        if (strcmp(family,e->family) || strcmp(model,e->model)) return 0;
        obj=HIE_fn_hGetSuperObjectObject(so);
        if (!obj || obj->h_StandardGame!=s || !obj->h_3dData || !obj->h_SectInfo) return 0;
#ifdef OSO_BAST_GUNNER
        int guard=oso_gunner_packet(e,0);
        if (guard<0) return 0;
        if (guard) oso_gunner_signal(s,e);
#endif
        fn_vKillEngineObjectNotAlways(obj);
        return 1;
    }
    return 0;
}

static int oso_sync_dormant_enemy(const OsoEntity *e,HIE_tdstSuperObject *second)
{
    return oso_dormant_enemy_pool(e->id,e->family,e->model,e->flags,e->hp,e->maximum) &&
           oso_retire_dormant_enemy(e,second,0);
}

/* A change of party size between hits can leave #14 with positive HP
 * outside the fixed tiers. Water #23 instead self-retires in B5 at full
 * HP. Neither a full pool nor the bit alone establishes a removal. */
static struct {
    OsoGuestSwitch frame;
    OsoEntity entry;
} oso_guardian_pending;

static int oso_stage_guardian(const OsoEntity *e,unsigned long tick,int seat)
{
    if (e->interaction || e->hp<=0 ||
        (e->flags&(7|GAM_C_Always))!=(GAM_C_DesactivateAtAll|GAM_C_Activable)) return 0;
    if (e->id==23) {
        if (strcmp(g_stEngineStructure.szLevelName,"Water_20") ||
            strcmp(e->family,"garde_tfeu") || strcmp(e->model,"STN_ouodeugwod") ||
            e->hp!=e->maximum || (e->hp!=3 && e->hp!=5 && e->hp!=6 && e->hp!=8)) return 0;
    } else if (e->id!=14 || e->hp==e->maximum-3*13 ||
               strcmp(g_stEngineStructure.szLevelName,"Helic_30") ||
               !oso_boss_pool(e->id,e->family,e->model,e->hp,e->maximum)) return 0;
    oso_guardian_pending.frame=(OsoGuestSwitch){tick,oso_snapshot_epoch(),seat};
    oso_guardian_pending.entry=*e;
    return 1;
}

static void oso_guardian_owned(unsigned long tick,const uint32_t *cells,HIE_tdstSuperObject *second)
{
    OsoGuestSwitch frame=oso_guardian_pending.frame;
    const OsoEntity *e=&oso_guardian_pending.entry;
    oso_guardian_pending.frame.tick=0;
    if (!frame.tick || frame.tick!=tick || frame.epoch!=oso_snapshot_epoch() ||
        frame.seat!=oso_seat() || !cells || !(cells[36]&(e->id==23 ? 32u : 64u)) ||
        strcmp(g_stEngineStructure.szLevelName,e->id==23 ? "Water_20" : "Helic_30") ||
        !oso_enemy_frame(tick)) return;
    oso_retire_dormant_enemy(e,second,1);
}

static void oso_sync_active_boss(const OsoEntity *e,HIE_tdstSuperObject *second,unsigned long tick)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*so;
    const char *reason="missing", *path;
    char family[16]="_",model[16]="_";
    int pass,flags=-1,hp=-1,maximum=-1;
    FILE *out;
    if (!(e->flags&GAM_C_Active) || (e->flags&(GAM_C_DesactivateAtAll|GAM_C_Always)) ||
        !oso_boss_pool(e->id,e->family,e->model,e->hp,e->maximum)) return;
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            tdstEngineObject *obj;
            if (!s || s->otObjectPersonalType+1!=e->id) continue;
            flags=s->ucMiscFlags;
            hp=s->ucHitPoints;
            maximum=s->ucHitPointsMax;
            if (!oso_world_actor(so,second)) { reason="ineligible"; goto report; }
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            if (strcmp(family,e->family) || strcmp(model,e->model) || !oso_boss_identity(so)) {
                reason="identity"; goto report;
            }
            if (!pass && (flags&GAM_C_Active)) return;
            if (!oso_boss_can_wake(so)) { reason="inactive-or-dead"; goto report; }
            obj=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (!obj || obj->h_StandardGame!=s || !obj->h_3dData || !obj->h_SectInfo ||
                s->eInitFlagWhenDeadOrTaken==OI_Always || so->hFatherDyn!=roots[pass] ||
                !gp_stDynamicWorld->hGlobalMatrix || !HIE_fn_hGetSuperObjectMatrix(so) ||
                !fn_p_st3dDataGetCurrentFrame(obj->h_3dData)) {
                reason="not-ready"; goto report;
            }
            fn_vForceActiveAnObject(obj);
            reason=(s->ucMiscFlags&GAM_C_Active) ? "awakened" : "not-active";
            goto report;
        }
    }
report:
    path=getenv("OSO_BOSS_APPLY_LOG");
    out=path && *path ? fopen(path,"ab") : NULL;
    if (out) {
        fprintf(out,"BOSS_APPLY %lu %ld %s %s %s %d %d %d %d %d\n",tick,
                (long)e->id,reason,family,model,flags,hp,maximum,(int)e->hp,(int)e->maximum);
        fclose(out);
    }
}

/* Shared, read-only decoding. A guest AI query may run after receipt of
 * the current pair but before the placement pass. Validate the entire
 * record, including duplicate IDs and its tail, in either path. */
static int oso_decode_world(const char *line,OsoEntity *entries,long hp[2],
                            unsigned long *stamp,long *count,long *partial)
{
    int i,j;
    long n;
    char *end;
    unsigned long tick;
    const char *p;
#ifdef OSO_ACTOR_POSE_H
    const char *pose_level=NULL;
    int poses=0,markers=0;
#endif
    if (!line || strncmp(line, "WORLD ", 6) ||
        strnlen(line, OSO_WORLD_BYTES + 1) > OSO_WORLD_BYTES) return 0;
    p = line + 6;
    if (*p < '0' || *p > '9') return 0;
    errno = 0;
    tick = strtoul(p, &end, 10);
    if (errno || !tick || tick > 4294967295ul || *end != ' ') return 0;
    p = end + 1;
    if (!oso_read_int(&p, -1, 255, &hp[0]) || *p++ != ' ' ||
        !oso_read_int(&p, -1, 255, &hp[1]) || *p++ != ' ' ||
        !oso_read_int(&p, 0, OSO_ENTITY_CAP, &n) || *p++ != ' ' ||
        !oso_read_int(&p, 0, 1, partial)) return 0;
#ifdef OSO_ACTOR_POSE_H
    const char *body=p;
#endif
    for (i = 0; i < n; ++i) {
#ifdef OSO_ACTOR_POSE_H
        const char *item=p;
#endif
        if (*p++ != ' ' || !oso_parse_entity(&p, &entries[i])) return 0;
#ifdef OSO_ACTOR_POSE_H
        if (!strncmp(p,",M1:",4)) {
            if (*partial || ++markers>P666_CAP || !p666_parse(&p,item,tick,entries[i].id,
                    entries[i].flags,&pose_level,NULL)) return 0;
        } else
        if (*p==',' && (*partial || ++poses>OSO_POSE_CAP ||
            !oso_pose_parse(&p,&entries[i],&pose_level) || p-item>127)) return 0;
#endif
        for (j = 0; j < i; ++j) if (entries[i].id == entries[j].id) return 0;
    }
#ifdef OSO_ACTOR_POSE_H
    if ((poses || markers) && p-body>OSO_WORLD_BYTES-64) return 0;
#endif
    if (*p == '\r') ++p;
    if (*p == '\n') ++p;
    if (*p) return 0;
    *stamp=tick;
    *count=n;
    return 1;
}

#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
/* Share the final merged decoder, including P1 and duplicate ID checks.
 * The guide has no pose, switch, carrier or other detail in WORLD itself. */
int oso_guide_world_valid(const char *text,unsigned long at,unsigned actor)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    static const struct { unsigned actor; int flags,radius; double x,y,z; } site[]={
        {54,14,22,7.414404,311.96536,-6.992869},
        {79,78,25,-12.473845,291.51535,-8.915973},
        {63,14,15,27.174505,190.54454,-8.692521}
    };
    unsigned long stamp;
    long hp[2],n,partial;
    if (!oso_decode_world(text,rows,hp,&stamp,&n,&partial) || partial || stamp!=at ||
        strlen(text)>=OSO_WORLD_BYTES || strpbrk(text,"\r\n") || strstr(text,",P1:")) return 0;
    const char *body=text;
    for (int i=0;i<6;i++) if (!(body=strchr(body+1,' '))) return 0;
    if (strlen(body)>OSO_WORLD_BYTES-64) return 0;
    for (const char *p=body;*p;) {
        size_t len=strcspn(p+1," ")+1;
        if (len>127) return 0;
        p+=len;
    }
    for (long i=0;i<n;i++) {
        const OsoEntity *e=rows+i;
        if (e->id!=(long)actor) continue;
        if (strcmp(e->family,"murfy") || strcmp(e->model,"SDZ_MurfyAOJ") ||
            e->hp!=3 || e->maximum!=3 || e->interaction || e->cast_pose) return 0;
        for (int j=0;j<3;j++) if (actor==site[j].actor) {
            double x=e->pos.xX-site[j].x,y=e->pos.xY-site[j].y,z=e->pos.xZ-site[j].z;
            return (e->flags&~32)==site[j].flags &&
                x*x+y*y+z*z<=site[j].radius*site[j].radius;
        }
    }
    return 0;
}
#endif
static void oso_stage_learn_switch(const OsoEntity *entries,long n,unsigned long tick,int seat)
{
    unsigned tag=0;
    const OsoEntity *gate=NULL;
    unsigned long epoch=oso_snapshot_epoch();
    if (!epoch || tick!=oso_snapshot_tick() || !oso_level() || _stricmp(oso_level(),"Learn_30") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    for (long i=0;i<n;++i) {
        const OsoEntity *e=entries+i;
        if (e->id!=31 && e->id!=32) continue;
        if ((e->flags&GAM_C_Always) || ((e->flags&7)!=2 && (e->flags&7)!=6)) return;
        if (e->id==31) {
            if (strcmp(e->family,"Cage") || strcmp(e->model,"SUN_Grille_Cage") || e->interaction) return;
            gate=e;
        }
        else if (!strcmp(e->family,"interrupteur") && !strcmp(e->model,"OLD_interrupteu") &&
                 (e->interaction==1 || e->interaction==3)) tag=(unsigned)e->interaction;
    }
    if (gate && tag) {
        oso_learn_switch.frame=(OsoGuestSwitch){tick,epoch,seat};
        oso_learn_switch.tag=tag;
        oso_learn_switch.active=!!(gate->flags&GAM_C_Active);
        oso_learn_switch.pos=gate->pos;
    }
}

#include "oso_bonus_view.h"

extern int oso_world_transition_pending(void);

/* GameEng.c, after the fixed scenery and WORLD helpers. No interpretation
 * of #44's trigger, script, timer, damage or retirement as a hatch pose. */
#include "AI/AI_types.h"
#include "AI/DsgMem.h"
#include "GEO/GEO_types.h"
extern unsigned long oso_hatch_owner(const HIE_tdstSuperObject *);

static int p542_anchor(const MTH3D_tdstVector *v)
{
    /* Fixed PC root, allowing the ordinary six significant digit WORLD. */
    double x=v->xX-48.75338,y=v->xY-59.301605,z=v->xZ+56.55074;
    return x*x+y*y+z*z<0.000001;
}

static int p542_trigger(const MTH3D_tdstVector *v)
{
    double x=v->xX-48.38556,y=v->xY-52.09212,z=v->xZ+54.32524;
    return x*x+y*y+z*z<0.000001;
}

static int p542_root(const POS_tdstCompletePosition *m)
{
    /* A fixed root: WORLD cannot authorize a different orientation or scale.
     * Compare PC axes and their 18x transform, including NaN rejection. */
    const float ref[9]={-.986335f,-.051692f,-.156434f,.164241f,-.233646f,-.95835f,
                         .012988f,-.970947f,.238943f};
    float r[9],t[9];
    if (!m || m->ulType!=POS_C_ulCompleteMatrixFlag || !p542_anchor(&m->stTranslationVector)) return 0;
    memcpy(r,&m->stRotationMatrix,sizeof r);
    memcpy(t,&m->stTransformMatrix,sizeof t);
    for (unsigned j=0;j<9;j++) {
        double a=r[j]-ref[j],b=t[j]-18.*ref[j];
        if (!(a*a<1.e-8 && b*b<1.e-6)) return 0;
    }
    return 1;
}

/* Only these three fixed PC roots share the wood mesh. A strip is
 * corroboration, never evidence of a displayed opening by itself. */
static int oso_wood_root(const POS_tdstCompletePosition *,const OsoEntity *);
static int p655_strip(int door)
{
    return door==22 ? 42 : door==24 ? 23 : door==56 ? 44 : 0;
}

static int p655_anchor(int strip,const MTH3D_tdstVector *v)
{
    double x,y,z;
    if (strip==44) return p542_trigger(v);
    if (strip!=42 && strip!=23) return 0;
    x=v->xX-(strip==42 ? 62.271404 : 118.271858);
    y=v->xY-(strip==42 ? -33.012047 : -.673215);
    z=v->xZ-(strip==42 ? -1.474195 : 4.403939);
    return x*x+y*y+z*z<.000001;
}

static int p542_link(tdstEngineObject *obj,int strip,uintptr_t *target)
{
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    HIE_tdstSuperObject *metal=NULL;
    if (!obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || !(mem=mind->p_stDsgMem) ||
        !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) || !model->p_stDsgVarInfo ||
        model->ucNbDsgVar!=1 || model->ulSize!=4 || sizeof metal!=4 ||
        model->p_stDsgVarInfo->eDsgVarTypeId!=eDsgVarType_Perso ||
        model->p_stDsgVarInfo->ulOffsetInDsgMem || !mem->p_cDsgMemBuffer ||
        !mem->p_cDsgMemBufferInit) return 0;
    /* Compare both addresses with the live root list; never follow d0. */
    for (HIE_tdstSuperObject *s=gp_stDynamicWorld->hFirstElementDyn;s;s=s->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(s);
        if (!st || st->otObjectPersonalType!=strip-1) continue;
        if (metal || (st->ucMiscFlags&~GAM_C_UselessCulling)!=14 || !oso_scenery_bound(s) || !s->hGlobalMatrix ||
            !p655_anchor(strip,&((POS_tdstCompletePosition *)s->hGlobalMatrix)->stTranslationVector)) return 0;
        metal=s;
    }
    if (target) *target=(uintptr_t)metal;
    return metal && !memcmp(&metal,mem->p_cDsgMemBuffer,4) &&
        !memcmp(&metal,mem->p_cDsgMemBufferInit,4);
}

static int p542_part(const OsoPoseSite *site,tdstAnim3d *anim,unsigned frame)
{
    const tdstA3dGENERAL *g;
    const tdstOnlyFrame *f;
    const tdstA3dChannel *part;
    unsigned index;
    if (!oso_pose_layout(site,anim,frame)) return 0;
    g=fn_p_GetA3dGENERAL(anim->uwNumOfA3dGENERAL,frame);
    f=p_stOnlyFrames+g->uwNumOfFirstOnlyFrame+frame;
    part=p_stChannels+g->uwNumOfFirstChannel;
    index=p_stFrames[part->uwNumOfFirstFrame+f->uwNumOfSavedFrame].uwNumOfNTTO;
    return g->uwNumberOfChannels==1 && f->uwNumOfSpeedVector==SEB_Invalid &&
        f->uwNumOfAngularSpeedQuat==SEB_Invalid && !f->uwHierarchyNbCouples && part->uwChannelNumber==1 && index!=SEB_Invalid &&
        (p_stNTTO[index].uwTypeOfObject&255)==TE_GraphicObject &&
        !p_stNTTO[index].ucNumberInTable && p_stNTTO[index].ucTransparency==255 &&
        oso_pose_inputs(part,frame,g->uwNumberOfFrames);
}

/* The same binding must be valid at capture, staging and both sinks. */
static tdstAnim3d *p542_bind(HIE_tdstSuperObject *so,const OsoEntity *e,
                             unsigned id,unsigned number,uintptr_t *target)
{
    int strip=p655_strip(e->id),lid=e->id==56;
    const OsoPoseSite *site=&oso_pose_sites[lid ? 97 : e->id==22 ? 95 : 96];
    tdstEngineObject *obj;
    MS_tdxHandleTo3dData d;
    tdstAnim3d *anim,*live;
    CHN_tdxHandleToChannel c;
    HIE_tdstSuperObject *node;
    const tdstElement3d *elt;
    const tdstObjectsTableElement *entry;
    const PO_tdstPhysicalObject *po;
    const tdstPhysicalCollSet *pcs;
    const GEO_tdstGeometricObject *mesh;
    const GEO_tdstElementIndexedTriangles *faces;
    if (!strip || !so || !gp_stInactiveDynamicWorld || gp_stInactiveDynamicWorld==gp_stDynamicWorld ||
        (so->ulFlags&(HIE_C_Flag_Superimposed|HIE_C_Flag_ulNoTransformationMatrix)) ||
        !oso_pose_identity(so,e,site) || !oso_scenery_bound(so) ||
        (lid ? (!p542_anchor(&e->pos) || !p542_root(so->hGlobalMatrix) || !p542_root(so->hLocalMatrix)) :
               (!oso_wood_root(so->hGlobalMatrix,e) || !oso_wood_root(so->hLocalMatrix,e))) ||
        HIE_fn_SO_bIsNotPickable(so) || oso_has_script_action(oso_std(so)) ||
        oso_bound_interaction(so) || oso_scenery_occupied(so)) return NULL;
    obj=HIE_fn_hGetSuperObjectObject(so);
    d=obj->h_3dData;
    if (obj->h_CollSet || obj->h_Dynam || !d ||
        (obj->h_StandardGame->ucMiscFlags&~GAM_C_UselessCulling)!=14 ||
        (lid && !oso_seat() && e->flags!=obj->h_StandardGame->ucMiscFlags) ||
        !(obj->h_StandardGame->ulCustomBits&GAM_C_CustBitNeedModuleMatrices) ||
        !(anim=oso_pose_local(so,site,oso_pose_clip(site,id,number),d)) ||
        !(live=d->stFrame3d.p_stAnim) || d->h_CurrentState->p_stAnim!=live ||
        d->stFrame3d.p_stLinearSpeedVector || d->stFrame3d.p_stAngularSpeedMatrix ||
        !d->stFrame3d.ucMatrixUpdated || d->wCurrentHieNbCouples || d->stFrame3d.stHierarchy.ulNbOfCouples ||
        oso_pose_local(so,site,oso_pose_clip(&oso_pose_sites[97],live->uwNumOfA3dGENERAL,
                       d->stFrame3d.uwFrameNumber+1u),d)!=live ||
        !p542_part(site,live,d->stFrame3d.uwFrameNumber) ||
        !p542_part(site,anim,number-1) || !oso_scenery_mesh(so,d,1) || !p542_link(obj,strip,target)) return NULL;
    c=d->hFirstActiveChannel;
    elt=d->stFrame3d.p_stArrayOfElts3d;
    entry=d->h_CurrentObjectsTable->d_stObjectsTable;
    if (c!=d->hArrayOfChannels+1 || c->p_stNextActiveChannel || c->hZoomSupObject ||
        !c->bActiveChannel || elt->ucChannelNumber!=1 || !elt->bf1ActiveStatus ||
        elt->eTypeOfElement!=TE_GraphicObject || elt->wElement || elt->ucTransparency!=255 ||
        !(node=c->hSupObject) || node->hFatherDyn!=so || !oso_hatch_owner(node) ||
        node->ulTypeOfLinkedObject!=HIE_C_ulPO ||
        (node->ulFlags&(HIE_C_Flag_ulHidden|HIE_C_Flag_Superimposed|HIE_C_Flag_ulNoTransformationMatrix)) ||
        entry->wTypeOfTarget!=C_wTdO_PhysicalObject || entry->p_stCustomZoom ||
        !(po=entry->h_Target) || node->hLinkedObject.p_Void!=po ||
        !(pcs=po->_hCollideSet) || pcs->hZde || pcs->hZdd || pcs->hZdm ||
        !(mesh=pcs->hZdr) || mesh->xNbPoints!=10 || mesh->xNbElements!=1 ||
        !mesh->d_stListOfPoints || !mesh->d_xListOfElementsTypes || *mesh->d_xListOfElementsTypes!=1 ||
        !mesh->d_stListOfElements || !(faces=*mesh->d_stListOfElements) ||
        faces->xNbFaces!=16 || !faces->d_stListOfFacesTripled || !faces->d_stListOfFacesNormals)
        return NULL;
    for (unsigned j=0;j<16;j++)
        for (unsigned k=0;k<3;k++)
            if ((unsigned)faces->d_stListOfFacesTripled[j].a3_xIndex[k]>=10) return NULL;
    return anim;
}

/* Call only after p542_bind. Force exactly one private channel. Matching
 * cache keys bypass the cold frame (including speed allocation and events). */
static int p542_matrix(tdstAnim3d *anim,unsigned number,POS_tdstCompletePosition *out)
{
    tdstFrame3d sample={0};
    tdstAChannel channels[3]={0};
    HIE_tdstSuperObject scratch={0};
    channels[1].hSupObject=&scratch;
    scratch.hLocalMatrix=out;
    sample.p_stAnim=anim;
    sample.uwFrameNumber=(unsigned short)(number-1);
    fn_vUpdateFrameMatrix(NULL,&sample,anim,sample.uwFrameNumber,1,channels);
    return sample.ucMatrixUpdated;
}

static void p542_sample(HIE_tdstSuperObject *so,OsoEntity *e)
{
    MS_tdxHandleTo3dData d;
    tdstAnim3d *a;
    POS_tdstCompletePosition local={0},world={0};
    if (oso_seat() || e->id!=56 || strcmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        e->platform || e->facing || e->riders ||
        !oso_std(so) || !(d=M_GetMSHandle(so,3dData)) || !HIE_gs_lCurrentFrame ||
        d->lLastComputeFrame!=HIE_gs_lCurrentFrame || !(a=d->stFrame3d.p_stAnim) ||
        oso_pose_local(so,&oso_pose_sites[97],p542_clips+1,d)!=a) return;
    unsigned number=d->stFrame3d.uwFrameNumber+1u;
    if (p542_bind(so,e,a->uwNumOfA3dGENERAL,number,NULL)!=a || !p542_matrix(a,number,&local)) return;
    /* PLA advances the simulation cursor after display. Corroborate the
     * display cache against the actual collision transform, not that cursor. */
    POS_fn_vMulMatrixMatrix(&world,so->hGlobalMatrix,&local);
    if (memcmp(&world,so->hFirstElementDyn->hGlobalMatrix,sizeof world)) return;
    e->pose_site=98;
    e->pose_clip=a->uwNumOfA3dGENERAL;
    e->pose_number=number;
}

#ifdef OSO_CONTACT_GUEST
extern unsigned long oso_hatch_epoch(unsigned long);
extern unsigned long oso_hatch_visit(void);
/* Existing HIE/reset gate. Bits 0,1,2 identify #56, #22 and #24.
 * The accepted flag is only permission to recheck an identical repeat. */
unsigned oso_hatch_ready;
typedef struct {
    uintptr_t world,actor,object,module,physical,collset,mesh,anim,hero,line,strip;
    unsigned long visit,epoch,tick,allocation;
    uint64_t generation;
    int seat,accepted;
    OsoEntity row;
    char text[OSO_WORLD_BYTES+1],turns[OSO_WORLD_BYTES+1];
    POS_tdstCompletePosition local,physical_matrix;
} OsoWoodSample;
static OsoWoodSample p542,oso_wood[2];
static OsoWoodSample *const p655_slots[]={&p542,oso_wood,oso_wood+1};

static void p655_refuse(unsigned slot)
{
    oso_hatch_ready&=~(1u<<slot);
    p655_slots[slot]->accepted=0;
}

/* Find by identity in the current world. Never follow a saved address. */
static HIE_tdstSuperObject *p655_find(long id)
{
    HIE_tdstSuperObject *found=NULL;
    long left=gp_stDynamicWorld->lNumberOfElementsDyn;
    for (HIE_tdstSuperObject *so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        if (left--<=0 || left>=1024) return NULL;
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (st && st->otObjectPersonalType==id-1) {
            if (found) return NULL;
            found=so;
        }
    }
    return left ? NULL : found;
}

static int p655_current(unsigned slot,HIE_tdstSuperObject *so)
{
    OsoWoodSample *s=p655_slots[slot];
    const char *line=oso_world_line(),*platform=oso_platform_frame(s->tick);
    HIE_tdstSuperObject *node;
    const PO_tdstPhysicalObject *po;
    const tdstPhysicalCollSet *pcs;
    uintptr_t strip=0;
    if (s->accepted && so && (uintptr_t)so==s->actor && s->visit==oso_scene_visit() &&
        s->world==(uintptr_t)gp_stDynamicWorld && s->epoch==oso_hatch_epoch(s->tick) &&
        s->hero==(uintptr_t)oso_player_actor(s->seat) &&
        s->hero==(uintptr_t)g_stEngineStructure.g_hMainActor &&
        s->generation==oso_actor_generation(s->seat) &&
        s->line==(uintptr_t)line && !oso_world_transition_pending() &&
        oso_scenery_frame(line,s->tick,0,s->seat,s->epoch) &&
        !strcmp(line,s->text) && !strcmp(platform ? platform : "",s->turns) &&
        (!slot || (so==p655_find(s->row.id) && !!platform==!!s->turns[0])) &&
        s->object==(uintptr_t)so->hLinkedObject.p_Void &&
        (node=so->hFirstElementDyn) && s->module==(uintptr_t)node &&
        s->physical==(uintptr_t)node->hLinkedObject.p_Void &&
        s->allocation==oso_hatch_owner(node) &&
        s->anim==(uintptr_t)p542_bind(so,&s->row,s->row.pose_clip,s->row.pose_number,&strip) &&
        strip==s->strip &&
        (po=node->hLinkedObject.p_Void) && (pcs=po->_hCollideSet) &&
        s->collset==(uintptr_t)pcs && s->mesh==(uintptr_t)pcs->hZdr) return 1;
    p655_refuse(slot);
    return 0;
}

static void p655_stage(unsigned slot,const OsoEntity *e,const OsoEntity *panel,
                       const OsoRotation *turns,int count,const char *line,const char *platform,
                       unsigned long tick,unsigned long visit,unsigned long epoch,int seat,int repeat)
{
    OsoWoodSample *s=p655_slots[slot];
    int strip=p655_strip(e->id);
    uintptr_t target=0;
    HIE_tdstSuperObject *so,*node;
    tdstAnim3d *anim;
    if (panel && ((panel->flags!=14 && panel->flags!=46) || panel->hp || panel->maximum ||
        panel->interaction || panel->cast_pose || !p655_anchor(strip,&panel->pos) ||
        strcmp(panel->family,strip==42 ? "sparadrap" : "sparadrap_metal") ||
        strcmp(panel->model,strip==42 ? "MIC_sparadrap" : "STN_sparadrap_m"))) return;
    for (int j=0;j<count;j++) if (turns[j].id==e->id || turns[j].id==strip) return;
    if (!(so=p655_find(e->id))) return;
    if (repeat) {
        if (p655_current(slot,so)) oso_hatch_ready|=1u<<slot;
        return;
    }
    if (!(anim=p542_bind(so,e,e->pose_clip,e->pose_number,&target)) ||
        !p542_matrix(anim,e->pose_number,&s->local)) return;
    node=so->hFirstElementDyn;
    s->row=*e;
    s->tick=tick; s->visit=visit; s->epoch=epoch; s->seat=seat;
    s->world=(uintptr_t)gp_stDynamicWorld;
    s->actor=(uintptr_t)so; s->object=(uintptr_t)so->hLinkedObject.p_Void;
    s->module=(uintptr_t)node; s->physical=(uintptr_t)node->hLinkedObject.p_Void;
    const PO_tdstPhysicalObject *po=node->hLinkedObject.p_Void;
    const tdstPhysicalCollSet *pcs=po->_hCollideSet;
    s->collset=(uintptr_t)pcs; s->mesh=(uintptr_t)pcs->hZdr;
    s->allocation=oso_hatch_owner(node); s->strip=target;
    s->anim=(uintptr_t)anim; s->hero=(uintptr_t)oso_player_actor(seat);
    s->generation=oso_actor_generation(seat);
    s->line=(uintptr_t)line;
    strcpy(s->text,line); strcpy(s->turns,platform ? platform : "");
    oso_hatch_ready|=1u<<slot;
}

static void p542_begin(void)
{
    static unsigned long previous[3],visits[3];
    static const int ids[]={56,22,24},sites[]={98,96,97};
    static OsoEntity rows[OSO_ENTITY_CAP];
    OsoRotation turns[OSO_PLATFORM_CAP];
    /* Charge refusals to the committed WORLD visit. A transient scene
     * mismatch must not reset history; oso_hatch_epoch checks agreement. */
    unsigned long tick=oso_snapshot_tick(),visit=oso_hatch_visit(),epoch=oso_snapshot_epoch(),stamp;
    int seat=oso_seat(),count=0,repeat[3],eligible[3];
    const char *line=oso_world_line(),*platform;
    long hp[2],n,partial;
    oso_hatch_ready=0;
    int bast=!strcmp(g_stEngineStructure.szLevelName,"Bast_20");
    /* Advance before looking for tags. A refused or absent site cannot be
     * added on a second draw. Keep #56's existing visit/receipt conditions. */
    for (unsigned i=0;i<3;i++) {
        OsoWoodSample *s=p655_slots[i];
        eligible[i]=0;
        if (!i && !bast) continue;
        repeat[i]=visit==visits[i] && tick==previous[i];
        if (!tick || !visit || tick<visit || (!i && (!line || seat<1 || seat>4)) ||
            (visit==visits[i] && tick<previous[i])) {
            s->accepted=0;
            continue;
        }
        visits[i]=visit; previous[i]=tick;
        eligible[i]=!repeat[i] || s->accepted;
    }
    if (bast && line && tick && visit && tick>=visit && seat>=1 && seat<=4 &&
        strnlen(line,OSO_WORLD_BYTES+1)<=OSO_WORLD_BYTES &&
        (strstr(line,",P1:98:309:") || strstr(line,",P1:96:309:") || strstr(line,",P1:97:309:")) &&
        epoch && oso_hatch_epoch(tick)==epoch && !oso_world_transition_pending() &&
        oso_scenery_frame(line,tick,0,seat,epoch) &&
        oso_decode_world(line,rows,hp,&stamp,&n,&partial) && stamp==tick && !partial &&
        gp_stDynamicWorld && oso_actor_generation(seat) && oso_player_actor(seat) &&
        oso_player_actor(seat)==g_stEngineStructure.g_hMainActor) {
        platform=oso_platform_frame(tick);
        if (!platform || (strnlen(platform,OSO_WORLD_BYTES+1)<=OSO_WORLD_BYTES &&
                          (count=oso_rotation_frame(platform,tick,turns))>0)) {
            for (unsigned i=0;i<3;i++) if (eligible[i]) {
                const OsoEntity *e=NULL,*panel=NULL;
                for (long j=0;j<n;j++) {
                    if (rows[j].id==ids[i]) e=rows+j;
                    if (rows[j].id==p655_strip(ids[i])) panel=rows+j;
                }
                if (e && e->pose_site==sites[i] && e->pose_clip==309)
                    p655_stage(i,e,panel,turns,count,line,platform,tick,visit,epoch,seat,repeat[i]);
            }
        }
    }
    for (unsigned i=0;i<3;i++) if (i || bast)
        p655_slots[i]->accepted=!!(oso_hatch_ready&(1u<<i));
}

/* CollGO retains the address. Each module has separate stable storage. */
POS_tdstCompletePosition *oso_hatch_collision(HIE_tdstSuperObject *hero,HIE_tdstSuperObject *node,
                                              POS_tdstCompletePosition *ordinary)
{
    for (unsigned i=0;i<3;i++) if (oso_hatch_ready&(1u<<i)) {
        OsoWoodSample *s=p655_slots[i];
        if ((uintptr_t)node!=s->module || (uintptr_t)hero!=s->hero) continue;
        if (!ordinary || ordinary!=node->hGlobalMatrix || (uintptr_t)node->hFatherDyn!=s->actor ||
            !p655_current(i,node->hFatherDyn)) {
            p655_refuse(i);
            return ordinary;
        }
        POS_fn_vMulMatrixMatrix(&s->physical_matrix,node->hFatherDyn->hGlobalMatrix,&s->local);
        return &s->physical_matrix;
    }
    return ordinary;
}

static int p542_camera(HIE_tdstSuperObject *so,POS_tdstCompletePosition *camera)
{
    for (unsigned i=0;i<3;i++) if (oso_hatch_ready&(1u<<i)) {
        OsoWoodSample *s=p655_slots[i];
        if ((uintptr_t)so!=s->actor || !p655_current(i,so)) continue;
        POS_fn_vMulMatrixMatrix(oso_pose_view.drawn,camera,&s->local);
        oso_pose_view.module[0]=so->hFirstElementDyn;
        oso_pose_view.matrix[0]=oso_pose_view.drawn;
        oso_pose_submitting=1;
        return 1;
    }
    return 0;
}
#endif

void oso_apply_world(const char *line)
{
    unsigned long scenery_epoch=oso_snapshot_epoch();
    int scenery_fresh;
    static OsoEntity entries[OSO_ENTITY_CAP];
    static OsoRotation turns[OSO_PLATFORM_CAP];
#ifdef OSO_PIRATE_WORLD
    int pirate_frame;
#endif
    int turn_count,enemy_frame,runner_placed;
    OsoBonusView bonus;
    long hp[2], n, partial;
    unsigned long tick;
    HIE_tdstSuperObject *so, *second, *next;
    int i, j, seat, mapped = 0, placed = 0, hp_changed = 0, removed = 0;
    static FILE *audit;
    static int checked;
    ++oso_learn_apply_serial;
    memset(&oso_cage_health,0,sizeof oso_cage_health);
    oso_learn_cages=(OsoLearnCageSample){0};
    oso_guest_switch=(OsoGuestSwitch){0};
#ifdef RAYMAN2_REGRESS
    oso_old_begin();
    oso_cs_reset();
#endif
    oso_ly_applied=(OsoGuestSwitch){0};
#if defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
    oso_lum_world=(OsoGuestSwitch){0};
#endif
    oso_guardian_pending.frame.tick=0;
    oso_learn_switch.tag=0;
    oso_passengers=(OsoPassengerFrame){0};
    /* A same-map pair can commit between the menu and this step.
     * Clear transient samples above, but leave the departing tree alone. */
    if (oso_world_transition_pending()) return;
    if (!gp_stDynamicWorld) return;
    seat = oso_seat();
    if (seat < 1 || seat > 4 || !oso_decode_world(line,entries,hp,&tick,&n,&partial)) return;
    if (!partial && tick==oso_snapshot_tick() && oso_level() &&
        !strcmp(oso_level(),"Bast_22") && !strcmp(g_stEngineStructure.szLevelName,"Bast_22") &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying)
        oso_ly_applied=(OsoGuestSwitch){tick,oso_snapshot_epoch(),seat};
#if defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
    if (!partial && tick==oso_snapshot_tick())
        oso_lum_world=(OsoGuestSwitch){tick,oso_snapshot_epoch(),seat};
#endif
    bonus=oso_bonus_view_begin(line,tick,hp[0],entries,n,partial);
#ifdef RAYMAN2_REGRESS
    if (!partial) oso_bast10_world(entries,n,tick,line);
    if (!partial) oso_island_world(entries,n,tick,line);
    if (!partial) oso_old_apply(line,entries,n,tick);
    if (!partial) oso_chase_apply(line,entries,n,tick);
#endif
    if (!partial && !strcmp(g_stEngineStructure.szLevelName,"Learn_30"))
        oso_stage_learn_switch(entries,n,tick,seat);
    const char *platform_record=oso_platform_frame(tick);
    turn_count = oso_rotation_frame(platform_record,tick,turns);
    oso_passengers.tick=tick;
    for (j=0;j<turn_count;j++) if (turns[j].riders>0)
        for (i=0;i<n;++i) if (entries[i].id==turns[j].id &&
            (entries[i].flags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))==GAM_C_Active) {
            oso_passengers.announced|=(unsigned)turns[j].riders;
            break;
        }
    second = (HIE_tdstSuperObject *)oso_actor2();
    for (i=bonus.first_hp;i<=4;++i) {
        int maximum=0;
        int health = oso_health(i,&maximum);
        HIE_tdstSuperObject *actor = (HIE_tdstSuperObject *)oso_player_actor(i);
        if (i <= 2) {
            /* Older hosts lack MAXHP. Never combine contradictory samples. */
            if (!maximum) health = (int)hp[i-1];
            else if (health != hp[i-1]) continue;
        }
        if (actor && health>=0) oso_set_hero_hp(actor,health,maximum);
    }
    removed=oso_sync_dormant_collectibles(entries,(int)n,second,tick);
    mapped+=removed;
    enemy_frame=oso_enemy_frame(tick);
#ifdef OSO_PIRATE_WORLD
    pirate_frame=enemy_frame && oso_pirate_frame(line,tick,partial,seat);
#endif
    if (oso_scenery_frame(line,tick,partial,seat,scenery_epoch))
        oso_cage_stage_health(entries,n,tick,scenery_epoch,seat);
    scenery_fresh=oso_scenery_begin(line,tick,partial,seat,scenery_epoch);
    /* Check every reserved fixed ID before the first irreversible removal.
     * A rejected companion can leave a decoded prefix in turns. Ignore it. */
    int fixed_fresh=scenery_fresh && (!platform_record || turn_count>0);
    if (fixed_fresh && turn_count) {
        for (i=0;i<n && fixed_fresh;++i) {
            if (!oso_scenery_reserved(&entries[i])) continue;
            for (j=0;j<turn_count;++j) if (turns[j].id==entries[i].id) {
                fixed_fresh=0;
                break;
            }
        }
    }
    for (i=0;i<n;++i) {
        if (oso_fall_reserved(&entries[i])) {
            if (scenery_fresh && oso_fall_retire(&entries[i],line,tick,partial,seat,
                                                 scenery_epoch,turns,turn_count)) {
                ++mapped;
                ++removed;
            }
            continue;
        }
        if (oso_scenery_reserved(&entries[i])) {
            if (fixed_fresh && oso_scenery_retire(&entries[i],line,tick,partial,seat,scenery_epoch)) {
                ++mapped;
                ++removed;
            }
            continue;
        }
        if (oso_mega_mirror(&entries[i],tick)) { ++mapped; ++removed; continue; }
        if (enemy_frame) {
            oso_sync_active_boss(&entries[i],second,tick);
            if (!partial && oso_sync_dormant_enemy(&entries[i],second)) { ++mapped; ++removed; }
#ifdef OSO_PIRATE_WORLD
            else if (pirate_frame && oso_culled_proxy(&entries[i]) &&
                     oso_retire_dormant_enemy(&entries[i],second,0)) { ++mapped; ++removed; }
#endif
            else if (!partial && (entries[i].id==14 || entries[i].id==23))
                oso_stage_guardian(&entries[i],tick,seat);
        }
        oso_sync_puzzle(&entries[i],tick,(int)partial);
    }
    for (i=0;i<n;++i) if ((entries[i].interaction & 240) == OSO_SCRIPT_ACTION &&
        (!oso_fall_site(entries[i].id) || (scenery_fresh && !oso_fall_reserved(&entries[i]))) &&
        (!oso_scenery_site(entries[i].id) || scenery_fresh))
        oso_sync_script_action(&entries[i],second);
    for (so = gp_stDynamicWorld->hFirstElementDyn; so; so = next) {
        MS_tdxHandleToStandardGame s;
        tdstEngineObject *obj;
        OsoEntity *e;
        POS_tdstCompletePosition *m;
        char family[16], model[16];
        int enemy;
        next = so->hNextBrotherDyn;
        if (!oso_world_actor(so, second)) continue;
        s = oso_std(so);
        if (s->ucMiscFlags & GAM_C_DesactivateAtAll) continue;
#ifdef RAYMAN2_REGRESS
        if (oso_bast10_id(so)) continue;
        int carmen=oso_carmen_id(s);
        if (carmen && carmen!=19) continue;
#endif
        for (i = 0; i < n; ++i)
            if (entries[i].id == s->otObjectPersonalType + 1) break;
        if (i == n) continue;
        e = &entries[i];
        if (oso_fall_reserved(e)) continue; /* Includes malformed or refused terminal rows. */
        if (oso_scenery_reserved(e)) continue; /* No generic kill after refusal. */
#ifdef RAYMAN2_REGRESS
        /* Keep the existing baleine motion path. Only the paired puzzle
         * handler can retire Carmen or interpret her action tag. */
        if (oso_island_id(so) && (!fn_ucStandardGameGetPlatFormType(s) ||
            (e->flags&(7|GAM_C_Always))!=6 || (e->interaction>>4))) continue;
        if (carmen && (partial || tick!=oso_snapshot_tick() || !oso_snapshot_epoch() ||
            !oso_level() || strcmp(oso_level(),"Whale_05") || oso_reconnecting() ||
            (e->flags&(7|GAM_C_Always))!=6 || (e->interaction&240))) continue;
#endif
        if (oso_mega_profile(s)) continue;
        if (fn_ucStandardGameGetPlatFormType(s) && ((e->flags&GAM_C_Always) ||
            ((e->flags&GAM_C_Active) && (e->flags&GAM_C_DesactivateAtAll)))) continue;
        oso_type_label(family, s->otObjectFamilyType, 0);
        oso_type_label(model, s->otObjectModelType, 1);
        if (!strcmp(model, "_") ||
            strcmp(family, e->family) || strcmp(model, e->model)) continue;
        /* Water #33 is also a platform. Only the exact puzzle path above
         * can remove it, including on a late guest with no local hold. */
        if (e->id==33 && !strcmp(g_stEngineStructure.szLevelName,"Water_10") &&
            oso_module_item(family,model) && ((e->flags&GAM_C_DesactivateAtAll) ||
            oso_local_puzzle(so)!=OSO_PUZZLE_BARREL)) continue;
        if (e->id==83 && !strcmp(g_stEngineStructure.szLevelName,"Morb_10") &&
            ((e->flags&(7|GAM_C_Always))!=6 || !oso_snapshot_epoch() ||
             oso_local_puzzle(so)!=OSO_PUZZLE_BARREL)) continue;
        if (e->id==28 && oso_linked_button(so,6)) continue;
#ifdef RAYMAN2_REGRESS
        if (oso_cs_reserved(s)) continue;
#endif
        if (oso_learn_pair_id(s)) continue; /* Paired WORLD + CELLS only. */
#ifdef RAYMAN2_REGRESS
        if (oso_plum_mirror_apply(so,e,line,tick,partial)) continue;
#endif
        if (!strcmp(e->family,"Cage")) oso_learn_cage_row(e,s,tick,seat,partial);
        enemy = oso_replicated_enemy(so);
#ifdef OSO_BAST_GUNNER
        int guard=oso_gunner_packet(e,partial);
        if (guard<0 || (guard && !enemy)) continue;
#endif
        /* Even an already matching pool can be the first authoritative
         * zero after a reconnect. Never bypass a refused enemy sample
         * through the ordinary collectible HP path. */
        if (enemy) {
            int changed=e->maximum!=s->ucHitPointsMax || e->hp!=s->ucHitPoints;
            if (!enemy_frame || (e->flags&GAM_C_Always) ||
                ((e->flags&GAM_C_Active) && (e->flags&GAM_C_DesactivateAtAll))) continue;
            int accepted=oso_apply_scaled_hp(so,e->hp,e->maximum);
#ifdef OSO_PIRATE_WORLD
            if (!accepted && pirate_frame) accepted=oso_pirate_start(so,e);
            if (accepted && pirate_frame) oso_proxy_accepted(so,e);
#endif
            if (accepted) hp_changed+=changed;
            else if (e->maximum && !(e->flags&GAM_C_DesactivateAtAll)) continue;
#ifdef OSO_BAST_GUNNER
            else if (guard) continue;
            if (guard) oso_gunner_signal(s,e);
#endif
        } else if (e->maximum != s->ucHitPointsMax || e->hp != s->ucHitPoints) {
            if (enemy_frame && oso_apply_scaled_hp(so, e->hp, e->maximum)) ++hp_changed;
            else if (oso_replicated_family(family) && s->ucHitPoints &&
                     (e->maximum || strcmp(family,"Cage") || !oso_cage_live_key(s)) &&
                     e->maximum == s->ucHitPointsMax && e->hp <= e->maximum) {
                fn_vStandardGameSetHitPoints(s, (unsigned char)e->hp);
                ++hp_changed;
            }
        }
        /* Fixed wood can be outside the position allowlist. It has no new
         * motion authority; its own existing puzzle path still owns removal. */
        if (e->pose_site && oso_pose_sites[e->pose_site-1].kind==OSO_AP_PANEL)
            oso_pose_draw(so,e,line,tick,partial,enemy_frame);
        if (!enemy && !oso_replicated_family(family) && !oso_bound_interaction(so) &&
            oso_puzzle_kind(g_stEngineStructure.szLevelName,e->id,family,model)!=OSO_PUZZLE_BARREL &&
            !fn_ucStandardGameGetPlatFormType(s) &&
            (!(e->interaction >> 4) || (e->interaction & 240) == OSO_SCRIPT_ACTION)) continue;
        if (e->interaction
#ifdef OSO_BAST_GUNNER
            && !guard
#endif
            ) oso_apply_interaction(so,(unsigned)e->interaction);
        obj = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
        ++mapped;
        if ((e->flags & GAM_C_DesactivateAtAll) && !(e->flags & GAM_C_Active)) {
            if (!strcmp(family,"Lums") && !strcmp(model,"Alw_Lums_Model")) {
                const OsoFixedAlw *a=oso_fixed_alw_source(g_stEngineStructure.szLevelName,
                                                        (unsigned)e->id);
                if (a && !a->reset) continue; /* Wait for all five CELLS bits. */
            }
            if (!oso_world_cage_safe(e,tick,so,gp_stDynamicWorld,obj,s)) continue;
            if ((s->ucMiscFlags & GAM_C_Active) && obj->h_3dData &&
                s->eInitFlagWhenDeadOrTaken != OI_Always) {
                unsigned before=s->ucMiscFlags;
                fn_vKillEngineObjectNotAlways(obj);
                if (oso_collectible_model(family,model)) oso_collectible_log(e,tick,before,s);
                ++removed;
            }
            continue;
        }
        m = HIE_fn_hGetSuperObjectGlobalMatrix(so);
        if (m && so->hFatherDyn && so->hFatherDyn->hGlobalMatrix && HIE_fn_hGetSuperObjectMatrix(so) &&
            (e->flags & GAM_C_Active) && (s->ucMiscFlags & GAM_C_Active)) {
            DNM_tdstDynamics *dyn = obj->h_Dynam ? fn_p_stDynamGetDynamics(obj->h_Dynam) : NULL;
            POS_fn_vSetTranslationVector(m, &e->pos);
            if (dyn) MEC_vImposeTranslation(dyn, &e->pos);
            /* The actor has already matched its fixed ID, family and model. */
            int turned=0, platform=fn_ucStandardGameGetPlatFormType(s)!=0;
            if (platform || (enemy && oso_enemy_facing(so)) ||
                (e->cast_pose && oso_teensie_current(so,line,tick,partial))
#ifdef RAYMAN2_REGRESS
                || carmen==19
#endif
            ) {
                for (j=0; j<turn_count; ++j) if (turns[j].id==e->id) {
                    double v[9];
                    short local[6];
                    if (!platform && (turns[j].riders!=-1 || !oso_read_basis(m,local))) break;
                    if (!oso_rotation_unpack(v,turns[j].v)) break;
                    MTH3D_tdstVector axis[3];
                    for (int k=0;k<3;k++) {
                        axis[k].xX=(float)v[k*3];
                        axis[k].xY=(float)v[k*3+1];
                        axis[k].xZ=(float)v[k*3+2];
                    }
                    POS_fn_vSetRotationMatrix(m,axis,axis+1,axis+2);
                    if (dyn) MEC_vImposeRotationVector(dyn,axis,axis+1,axis+2);
                    if (platform && turns[j].riders>=0) for (unsigned rider=0;rider<4;rider++) {
                        HIE_tdstSuperObject *passenger=oso_player_actor(rider+1);
                        if (turns[j].riders&(1u<<rider)) oso_passengers.support[rider]=so;
                        if (passenger && passenger->hFatherDyn==so) {
                            oso_passengers.local_parent[rider]=so;
                            oso_passengers.local_id[rider]=turns[j].id;
                        }
                    }
                    turned=1;
                    break;
                }
            }
            HIE_fn_vValidateGlobalMatrix(so);
            HIE_fn_vComputeNewRelativeMatrix(so);
            if (e->cast_pose) oso_teensie_draw(so,e->cast_pose,line,tick,partial);
            if (platform && turned && turns[j].riders>0 && !enemy &&
                tick==oso_snapshot_tick() && oso_level() &&
                !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
                g_stEngineStructure.eEngineMode==E_EM_ModePlaying) {
                int rebased=oso_platform_rebase(&oso_passengers,so,dyn,tick);
                const char *path=getenv("OSO_PASSENGER_LOG");
                FILE *log=path && *path ? fopen(path,"ab") : NULL;
                if (log) {
                    MTH3D_tdstVector *now=rebased ? POS_fn_p_stGetTranslationVector(
                        DNM_M_p_stDynamicsGetCurrentMatrix(dyn)) : NULL;
                    MTH3D_tdstVector *prev=rebased ? POS_fn_p_stGetTranslationVector(
                        DNM_M_p_stDynamicsGetPreviousMatrix(dyn)) : NULL;
                    fprintf(log,"RIDE %lu %d %ld %d %u %d %.9g %.9g %.9g %.9g %.9g %.9g\n",
                        tick,seat,e->id,turns[j].riders,
                        oso_platform_passengers(oso_passengers.local_parent,so),rebased,
                        now ? (double)now->xX : 0., now ? (double)now->xY : 0., now ? (double)now->xZ : 0.,
                        prev ? (double)prev->xX : 0., prev ? (double)prev->xY : 0., prev ? (double)prev->xZ : 0.);
                    fclose(log);
                }
            }
            if (!partial && e->id==77 && !strcmp(family,"Cage") &&
                !strcmp(model,"SUN_Grille_Cage") &&
                !_stricmp(g_stEngineStructure.szLevelName,"Learn_10")) {
                const char *path=getenv("OSO_PUZZLE_LOG");
                if (path && *path) {
                    MTH3D_tdstVector *actual=POS_fn_p_stGetTranslationVector(
                        HIE_fn_hGetSuperObjectGlobalMatrix(so));
                    FILE *log=actual ? fopen(path,"ab") : NULL;
                    if (log) {
                        fprintf(log,"GRILLE Learn_10 %lu %d %lu 77 %u %.9g %.9g %.9g\n",
                                tick,seat,oso_snapshot_epoch(),(unsigned)s->ucMiscFlags,
                                (double)actual->xX,(double)actual->xY,(double)actual->xZ);
                        fclose(log);
                    }
                }
            }
            /* Older hosts and transforms with scale or shear can supply only
               translation. Their riders still inherit the corrected position. */
            if (platform && so->hFirstElementDyn) {
                for (HIE_tdstSuperObject *child=so->hFirstElementDyn; child; child=child->hNextBrotherDyn)
                    HIE_fn_vInvalidateHierarchy(child);
                HIE_fn_vRefreshHierarchy(so);
            }
            if (turned && platform) {
                static FILE *poses;
                static int initialized;
                if (!initialized) {
                    const char *path=getenv("OSO_PLATFORM_LOG");
                    if (path && *path) poses=fopen(path,"ab");
                    initialized=1;
                }
                if (poses) {
                    short q[6];
                    MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(m);
                    if (pos && oso_read_basis(m,q))
                        fprintf(poses,"%lu %ld %.9g %.9g %.9g %d %d %d %d %d %d\n",
                            tick,e->id,(double)pos->xX,(double)pos->xY,(double)pos->xZ,
                            q[0],q[1],q[2],q[3],q[4],q[5]);
                }
            }
            if ((e->interaction >> 4) && (e->interaction & 240) != OSO_SCRIPT_ACTION) {
                static FILE *items;
                static int initialized;
                if (!initialized) {
                    const char *path=getenv("OSO_CARRY_LOG");
                    if (path && *path) items=fopen(path,"ab");
                    initialized=1;
                }
                if (items) {
                    MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(
                        HIE_fn_hGetSuperObjectGlobalMatrix(so));
                    if (pos) fprintf(items,"CARRY %lu %ld %d %s %s %.9g %.9g %.9g\n",
                        tick,e->id,e->interaction>>4,family,model,
                        (double)pos->xX,(double)pos->xY,(double)pos->xZ);
                }
            }
            if (enemy) {
                const char *path = getenv("OSO_ENEMY_LOG");
                oso_enemy_positioned(so,tick);
                if (turned && !platform) {
                    short applied[6];
                    const char *angles=getenv("OSO_FACING_LOG");
                    if (angles && *angles && oso_read_basis(HIE_fn_hGetSuperObjectGlobalMatrix(so),applied)) {
                        FILE *log=fopen(angles,"ab");
                        if (log) {
                            fprintf(log,"FACING %lu %ld %s %s %d %d %d %d %d %d\n",
                                    tick,e->id,family,model,applied[0],applied[1],applied[2],
                                    applied[3],applied[4],applied[5]);
                            fclose(log);
                        }
                    }
                }
                if (path && *path) {
                    MTH3D_tdstVector *actual = POS_fn_p_stGetTranslationVector(
                        HIE_fn_hGetSuperObjectGlobalMatrix(so));
                    if (actual && oso_coord(actual->xX) && oso_coord(actual->xY) &&
                        oso_coord(actual->xZ)) {
                        FILE *log = fopen(path,"ab");
                        if (log) {
                            fprintf(log,"ENEMY %lu %ld %s %s %.9g %.9g %.9g %u %u\n",tick,
                                    e->id,family,model,(double)actual->xX,
                                    (double)actual->xY,(double)actual->xZ,
                                    (unsigned)s->ucHitPoints,(unsigned)s->ucHitPointsMax);
                            fclose(log);
                        }
                    }
                }
            }
            if (e->pose_site && oso_pose_sites[e->pose_site-1].kind!=OSO_AP_PANEL)
                oso_pose_draw(so,e,line,tick,partial,enemy_frame);
            ++placed;
        }
    }
    runner_placed=oso_bonus_view_apply(&bonus);
#ifdef RAYMAN2_REGRESS
    if (enemy_frame) oso_cs_apply(line,entries,n,tick,partial);
#endif
    if (!checked) {
        const char *path = getenv("OSO_APPLY_LOG");
        if (path && *path) audit = fopen(path, "ab");
        checked = 1;
    }
    if (audit) {
        MS_tdxHandleToStandardGame a = oso_std(g_stEngineStructure.g_hMainActor);
        MS_tdxHandleToStandardGame b = oso_std(second);
        if (runner_placed) {
            MS_tdxHandleToStandardGame adult=oso_std(oso_player_actor(seat));
            MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(
                HIE_fn_hGetSuperObjectGlobalMatrix(bonus.runner));
            fprintf(audit,"BONUS_VIEW %lu %d 13 %d %.9g %.9g %.9g\n",tick,seat,
                    adult ? (int)adult->ucHitPoints : -1,pos->xX,pos->xY,pos->xZ);
        }
        fprintf(audit, "APPLY %lu %d %d %d %ld %d %d %d %d\n", tick, seat,
            a ? (int)a->ucHitPoints : -1, b ? (int)b->ucHitPoints : -1,
            n, mapped, placed, hp_changed, removed);
        fflush(audit);
    }
}
#endif
