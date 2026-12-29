#ifndef OSO_SCALE_TYPES_H
#define OSO_SCALE_TYPES_H
#include <string.h>
/* PC OLD_SBIRE_shoot_sol truncates to 15 bytes. These two stationary
 * guards have a scripted three-hit pool, not a party-scaled life. */
static inline int oso_bast_guard(const char *map,long personal,const char *family,const char *model)
{
    return (personal==26 || personal==80) && map && family && model &&
        !strcmp(map,"Bast_20") && !strcmp(family,"pirate_sbire") &&
        !strcmp(model,"OLD_SBIRE_shoot");
}
/* Match the exact family/model labels produced by oso_type_label. These
 * pairs were observed in the native game. Never match "boss" substrings. */
static int oso_scale_type(const char *level, long personal, const char *family, const char *model)
{
    static const char *const pairs[][2]={
        {"crab","MIC_Krab"},
        {"piranha","MIC_PiranhaSaut"},
        {"pirate_sbire","FRH_sbire_gnak"},
        {"pirate_sbire","MIC_SbireNinja"},
        {"pirate_sbire","OLD_SBIRE_alarm"},
        {"pirate_sbire","ARG_SimpleSbire"},
        {"araignee","ARG_Araignee"}
    };
    /* Stable native personal type, not the one-based network ID. Other
     * appearances of the same family can be cinematics or friendly NPCs. */
    static const struct {
        const char *level, *family, *model;
        long personal;
    } bosses[]={
        {"Water_20","garde_tfeu","STN_ouodeugwod",22},
        {"Helic_30","garde_tfeu","STN_fayagwod",13},
        {"Vulca_20","jano","OLD_jano_boss",40},
        {"Morb_20","Clark","SUN_Clarky",15},
        {"Rhop_10","Rhop","SUN_Rhop_MK1",19},
        {"Plum_20","araignee","ARG_Araignee",72}
    };
    /* Additional exact observations from qa/coverage.json. Restrict them
     * to the recorded maps. The school controller is not an individual. */
    static const char *const observed[][3]={
        {"Whale_05","piranha","MIC_PiranhaGobe"},
        {"Whale_10","piranha","MIC_PiranhaGobe"},
        {"Ski_10","piranha","MIC_PiranhaHain"},
        {"Ski_10","piranhapeti","MIC_PtiPiranhaS"}
    };
    unsigned i;
    if (!level || !family || !model || personal < 0) return 0;
    for (i=0;i<sizeof observed/sizeof observed[0];++i)
        if (!strcmp(level,observed[i][0]) && !strcmp(family,observed[i][1]) &&
            !strcmp(model,observed[i][2])) return 1;
    for (i=0;i<sizeof bosses/sizeof bosses[0];++i)
        if (personal==bosses[i].personal && !strcmp(level,bosses[i].level) &&
            !strcmp(family,bosses[i].family) && !strcmp(model,bosses[i].model)) return 2;
    for (i=0;i<sizeof pairs/sizeof pairs[0];++i)
        if (!strcmp(family,pairs[i][0]) && !strcmp(model,pairs[i][1])) return 1;
    return 0;
}

/* Verified initialized maxima in qa/scale-results.json and entry WORLD logs.
 * A zero-byte local
 * spawn can receive its first positive host pool before its script runs.
 * Never extrapolate this to a different actor sharing a family or model. */
static inline unsigned oso_script_max(const char *level, long personal,
                                      const char *family, const char *model)
{
    if (oso_bast_guard(level,personal,family,model)) return 3;
    if (!oso_scale_type(level,personal,family,model)) return 0;
    /* Astro_00 #22 I10 sets current and maximum to 15 after the 3/3
     * spawn. Guests must accept the combat tiers and the final zero. */
    if (!strcmp(level,"Astro_00") && personal==21 && !strcmp(model,"MIC_SbireNinja")) return 15;
    if (!strcmp(level,"Water_10") && personal==23 && !strcmp(model,"FRH_sbire_gnak")) return 6;
    if (!strcmp(model,"OLD_SBIRE_alarm") && ((!strcmp(level,"Bast_10") && personal==18) ||
        (!strcmp(level,"Earth_10") && personal==71))) return 6;
    if (!strcmp(level,"GLob_10") && personal==30 && !strcmp(model,"ARG_SimpleSbire")) return 6;
    if (!strcmp(level,"GLob_30") && personal==15 && !strcmp(model,"ARG_Araignee")) return 6;
    if (!strcmp(level,"Helic_30") && personal==13 && !strcmp(model,"STN_fayagwod")) return 30;
    if (!strcmp(level,"Morb_20") && personal==15 && !strcmp(model,"SUN_Clarky")) return 30;
    /* The on-disk 10/0 is the intro. Native WORLD first shows 24/24
     * after the movie. Only actor 20 is the actual shell. */
    if (!strcmp(level,"Rhop_10") && personal==19 && !strcmp(model,"SUN_Rhop_MK1")) return 24;
    return 0;
}

/* PC I1 initializes a combat maximum independently of the saved
 * spawn bytes. Active guest WORLD only: do not infer a dormant death,
 * change native scaling or give another pirate these tiers. */
static inline unsigned oso_pirate_pool(const char *level,long personal,
                                      const char *family,const char *model,
                                      long family_id,long model_id,unsigned spawn)
{
    static const struct {
        const char *map, *model;
        long wire, family_id, model_id;
        unsigned spawn, base;
    } sites[]={
        /* Zero maximum at native startup. */
        {"Bast_20","FRH_sbire_gnak",53,18,38,0,9},
        {"Bast_20","FRH_sbire_gnak",59,18,38,0,6},
        {"GLob_20","FRH_sbire_gnak",47,21,38,0,9},
        {"Learn_31","FRH_sbire_gnak",33,20,26,0,6},
        {"Plum_00","FRH_sbire_gnak",37,22,28,0,9},
        {"Plum_00","FRH_sbire_gnak",38,22,28,0,9},
        {"Plum_00","FRH_sbire_gnak",77,22,28,0,6},
        {"Water_10","FRH_sbire_gnak",24,16,22,0,6},
        {"Whale_00","FRH_sbire_gnak",37,18,26,0,6},
        {"GLob_20","ARG_SimpleSbire",28,21,27,0,6},
        /* Active positive spawn maxima only. Exclude OI_Always and platforms. */
        {"Learn_40","FRH_sbire_gnak",60,20,36,45,9},
        {"Learn_40","FRH_sbire_gnak",61,20,36,45,9},
        {"Learn_40","FRH_sbire_gnak",63,20,36,45,9},
        {"Chase_22","ARG_SimpleSbire",22,13,18,5,6},
        {"GLob_10","ARG_SimpleSbire",32,21,30,5,6},
        {"Learn_40","ARG_SimpleSbire",38,20,28,8,6},
        {"Learn_40","ARG_SimpleSbire",43,20,28,8,6},
        {"Morb_00","ARG_SimpleSbire",31,20,24,5,6},
        {"Morb_00","ARG_SimpleSbire",32,20,24,5,6},
        {"Water_10","ARG_SimpleSbire",34,16,31,5,6}
    };
    unsigned i;
    if (!level || !family || !model || strcmp(family,"pirate_sbire")) return 0;
    for (i=0;i<sizeof sites/sizeof sites[0];++i)
        if (spawn==sites[i].spawn && personal==sites[i].wire-1 && family_id==sites[i].family_id &&
            model_id==sites[i].model_id && !strcmp(level,sites[i].map) &&
            !strcmp(model,sites[i].model)) return sites[i].base;
    return 0;
}

/* Pose and spatial targeting never grant authority over scripted phases. */
enum { OSO_POSE=1, OSO_AIM=2, OSO_PROXY_AI=4, OSO_SPATIAL_ONLY=8, OSO_BOSS_ACTOR=16 };
static inline unsigned oso_enemy_permissions(const char *level, long personal,
                                            const char *family, const char *model)
{
    int kind = oso_scale_type(level,personal,family,model);
    if (oso_bast_guard(level,personal,family,model)) return OSO_POSE|OSO_AIM|OSO_PROXY_AI;
    if (!kind || !strcmp(model,"OLD_SBIRE_alarm")) return 0;
    if (kind == 2) {
        /* During free play, guardians and Clark may redirect spatial
         * queries. A reviewed boss lock enables ordinary target scope. */
        if (!strcmp(family,"garde_tfeu") || !strcmp(family,"Clark"))
            return OSO_POSE|OSO_AIM|OSO_SPATIAL_ONLY|OSO_BOSS_ACTOR;
        return OSO_POSE|OSO_BOSS_ACTOR;
    }
    /* Coverage establishes identity, not that these scripts can be skipped. */
    if (!strcmp(model,"MIC_PiranhaGobe") || !strcmp(model,"MIC_PiranhaHain") ||
        !strcmp(model,"MIC_PtiPiranhaS")) return OSO_POSE|OSO_AIM;
    return OSO_POSE|OSO_AIM|OSO_PROXY_AI;
}
#endif
