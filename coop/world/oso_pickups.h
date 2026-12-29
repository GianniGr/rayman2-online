#ifndef OSO_PICKUPS_H
#define OSO_PICKUPS_H
#include "oso_pickup_policy.h"
#include "oso_interaction_policy.h"
#include "oso_credit.h"
#include "GAM/ia_dnm.h"
#include "MEC/MECPfm.h"
#include "MEC/MEC.h"
#include "MEC/MECTools.h"
extern int oso_dead_mask(void);
extern unsigned oso_active_roster(void);
extern int oso_shell_staged(void *actor);
extern int oso_ski_staged(void *actor);
extern int oso_mine_staged(void *actor);
extern int oso_razor_recovery_staged(void *actor);
extern int oso_cage_shooter(void *);
extern int oso_party_paused(void);
extern int oso_scene_active(void);
static HIE_tdstSuperObject *oso_running_pickup, *oso_pickup_owner;
static unsigned oso_pickup_reads;
static int oso_reaction_kind;
static int oso_cage_sight;
static HIE_tdstSuperObject *oso_gate_candidate;
static unsigned oso_learn_speaker;
static uint64_t oso_learn_generation;
static unsigned oso_shaft_seat;
static uint64_t oso_shaft_generation;
static HIE_tdstSuperObject *oso_shaft_actor;
static unsigned long oso_cage_granted_at[OSO_CAGE_COUNT];

/* Guest display only. PC World[42] keys 840..919 are unique across maps.
 * The existing rescue profile and typed native cage checks precede use.
 * These are local animation IDs, never a global action number. Zero in
 * the last column means I8 executes state 7 and waits before KillPerso. */
#include "GAM/Family.h"
typedef struct { unsigned short initial,action,end; } OsoCageClips;
static const OsoCageClips oso_cage_clips[]={
    {433,428,429}, /* 840 Learn_10 #78 */
    {433,428,429}, /* 841 Learn_10 #64 */
    {340,335,336}, /* 842 Learn_30 #52 */
    {340,335,336}, /* 843 Learn_30 #24 */
    {392,387,388}, /* 844 Learn_31 #53 */
    {317,312,313}, /* 845 Bast_20 #28 */
    {317,312,313}, /* 846 Bast_20 #84 */
    {362,363,  0}, /* 847 Learn_60 #19 */
    {362,357,358}, /* 848 Learn_60 #43 */
    {351,352,  0}, /* 849 Ski_10 #34 */
    {351,352,  0}, /* 850 Ski_10 #35 */
    {351,352,  0}, /* 851 Ski_10 #36 */
    {351,352,  0}, /* 852 Ski_10 #54 */
    {318,313,314}, /* 853 Ski_60 #34 */
    {350,351,  0}, /* 854 Chase_10 #38 */
    {350,345,346}, /* 855 Chase_10 #55 */
    {350,345,346}, /* 856 Chase_10 #58 */
    {350,345,346}, /* 857 Chase_10 #63 */
    {350,345,346}, /* 858 Chase_10 #88 */
    {360,355,356}, /* 859 Chase_22 #53 */
    {360,355,356}, /* 860 Chase_22 #55 */
    {380,381,  0}, /* 861 Water_10 #37 */
    {380,375,376}, /* 862 Water_10 #74 */
    {303,304,  0}, /* 863 Rodeo_10 #44 */
    {303,298,299}, /* 864 Rodeo_10 #31 */
    {303,304,  0}, /* 865 Rodeo_10 #17 */
    {313,308,309}, /* 866 Rodeo_40 #66 */
    {313,314,  0}, /* 867 Rodeo_40 #22 */
    {313,308,309}, /* 868 Rodeo_40 #32 */
    {323,324,  0}, /* 869 Rodeo_60 #39 */
    {323,324,  0}, /* 870 Rodeo_60 #37 */
    {306,301,302}, /* 871 GLob_30 #17 */
    {306,301,302}, /* 872 GLob_30 #40 */
    {432,427,428}, /* 873 GLob_20 #55 */
    {432,427,428}, /* 874 GLob_20 #37 */
    {372,367,368}, /* 875 Whale_00 #39 */
    {356,351,352}, /* 876 Whale_05 #42 */
    {311,312,  0}, /* 877 Whale_10 #64 */
    {311,306,307}, /* 878 Whale_10 #19 */
    {355,356,  0}, /* 879 Plum_20 #56 */
    {355,356,  0}, /* 880 Plum_20 #38 */
    {355,350,351}, /* 881 Plum_20 #36 */
    {355,350,351}, /* 882 Plum_20 #60 */
    {429,424,425}, /* 883 Plum_00 #43 */
    {429,424,425}, /* 884 Plum_00 #78 */
    {429,430,  0}, /* 885 Plum_00 #54 */
    {355,350,351}, /* 886 Plum_10 #51 */
    {321,322,  0}, /* 887 Cask_10 #55 */
    {321,316,317}, /* 888 Cask_10 #33 */
    {319,314,315}, /* 889 Cask_30 #42 */
    {319,314,315}, /* 890 Cask_30 #44 */
    {319,314,315}, /* 891 Cask_30 #98 */
    {329,324,325}, /* 892 Nave_10 #138 */
    {329,324,325}, /* 893 Nave_10 #139 */
    {329,324,325}, /* 894 Nave_10 #140 */
    {334,335,  0}, /* 895 Nave_15 #48 */
    {334,329,330}, /* 896 Nave_15 #100 */
    {334,335,  0}, /* 897 Nave_20 #96 */
    {331,332,  0}, /* 898 Seat_11 #34 */
    {331,332,  0}, /* 899 Seat_11 #43 */
    {315,310,311}, /* 900 Earth_10 #52 */
    {315,310,311}, /* 901 Earth_10 #28 */
    {340,335,336}, /* 902 Earth_20 #61 */
    {340,335,336}, /* 903 Earth_20 #62 */
    {341,336,337}, /* 904 Earth_30 #56 */
    {341,336,337}, /* 905 Earth_30 #55 */
    {341,336,337}, /* 906 Earth_30 #77 */
    {337,332,333}, /* 907 Helic_10 #46 */
    {337,332,333}, /* 908 Helic_10 #54 */
    {342,337,338}, /* 909 Helic_20 #41 */
    {342,337,338}, /* 910 Helic_20 #42 */
    {447,442,443}, /* 911 Morb_00 #53 */
    {413,408,409}, /* 912 Morb_10 #106 */
    {413,408,409}, /* 913 Morb_10 #78 */
    {413,408,409}, /* 914 Morb_10 #84 */
    {413,408,409}, /* 915 Morb_10 #161 */
    {398,399,400}, /* 916 Morb_20 #37 */
    {319,314,315}, /* 917 Learn_40 #57 */
    {319,314,315}, /* 918 Learn_40 #58 */
    {368,369,370}, /* 919 Ile_10 #45 */
};

/* PC slots 0,6,9,10 for standard cages. DSG[1]==1 uses slot 6 as
 * both idle and still pose, slot 8 for impact and no settling clip. */
typedef struct { unsigned short id,initial,idle,still,hit,settle; } OsoCageWound;
static const OsoCageWound oso_cage_wounds[OSO_WOUND_SLOTS]={
    {78,6,427,433,436,437}, /* 840 Learn_10 */
    {64,6,427,433,436,437}, /* 841 Learn_10 */
    {52,6,334,340,343,344}, /* 842 Learn_30 */
    {24,6,334,340,343,344}, /* 843 Learn_30 */
    {53,6,386,392,395,396}, /* 844 Learn_31 */
    {28,6,311,317,320,321}, /* 845 Bast_20 */
    {84,6,311,317,320,321}, /* 846 Bast_20 */
    {19,6,362,362,364,0}, /* 847 Learn_60 */
    {43,6,356,362,365,366}, /* 848 Learn_60 */
    {34,6,351,351,353,0}, /* 849 Ski_10 */
    {35,6,351,351,353,0}, /* 850 Ski_10 */
    {36,6,351,351,353,0}, /* 851 Ski_10 */
    {54,6,351,351,353,0}, /* 852 Ski_10 */
    {34,6,312,318,321,322}, /* 853 Ski_60 */
    {38,6,350,350,352,0}, /* 854 Chase_10 */
    {55,6,344,350,353,354}, /* 855 Chase_10 */
    {58,6,344,350,353,354}, /* 856 Chase_10 */
    {63,6,344,350,353,354}, /* 857 Chase_10 */
    {88,6,344,350,353,354}, /* 858 Chase_10 */
    {53,6,354,360,363,364}, /* 859 Chase_22 */
    {55,6,354,360,363,364}, /* 860 Chase_22 */
    {37,6,380,380,382,0}, /* 861 Water_10 */
    {74,6,374,380,383,384}, /* 862 Water_10 */
    {44,6,303,303,305,0}, /* 863 Rodeo_10 */
    {31,6,297,303,306,307}, /* 864 Rodeo_10 */
    {17,6,303,303,305,0}, /* 865 Rodeo_10 */
    {66,6,307,313,316,317}, /* 866 Rodeo_40 */
    {22,6,313,313,315,0}, /* 867 Rodeo_40 */
    {32,6,307,313,316,317}, /* 868 Rodeo_40 */
    {39,6,323,323,325,0}, /* 869 Rodeo_60 */
    {37,6,323,323,325,0}, /* 870 Rodeo_60 */
    {17,6,300,306,309,310}, /* 871 GLob_30 */
    {40,6,300,306,309,310}, /* 872 GLob_30 */
    {55,6,426,432,435,436}, /* 873 GLob_20 */
    {37,6,426,432,435,436}, /* 874 GLob_20 */
    {39,6,366,372,375,376}, /* 875 Whale_00 */
    {42,6,350,356,359,360}, /* 876 Whale_05 */
    {64,6,311,311,313,0}, /* 877 Whale_10 */
    {19,6,305,311,314,315}, /* 878 Whale_10 */
    {56,6,355,355,357,0}, /* 879 Plum_20 */
    {38,6,355,355,357,0}, /* 880 Plum_20 */
    {36,6,349,355,358,359}, /* 881 Plum_20 */
    {60,6,349,355,358,359}, /* 882 Plum_20 */
    {43,6,423,429,432,433}, /* 883 Plum_00 */
    {78,6,423,429,432,433}, /* 884 Plum_00 */
    {54,6,429,429,431,0}, /* 885 Plum_00 */
    {51,6,349,355,358,359}, /* 886 Plum_10 */
    {55,6,321,321,323,0}, /* 887 Cask_10 */
    {33,6,315,321,324,325}, /* 888 Cask_10 */
    {42,6,313,319,322,323}, /* 889 Cask_30 */
    {44,6,313,319,322,323}, /* 890 Cask_30 */
    {98,6,313,319,322,323}, /* 891 Cask_30 */
    {138,6,323,329,332,333}, /* 892 Nave_10 */
    {139,6,323,329,332,333}, /* 893 Nave_10 */
    {140,6,323,329,332,333}, /* 894 Nave_10 */
    {48,6,334,334,336,0}, /* 895 Nave_15 */
    {100,6,328,334,337,338}, /* 896 Nave_15 */
    {96,6,334,334,336,0}, /* 897 Nave_20 */
    {34,6,331,331,333,0}, /* 898 Seat_11 */
    {43,6,331,331,333,0}, /* 899 Seat_11 */
    {52,6,309,315,318,319}, /* 900 Earth_10 */
    {28,6,309,315,318,319}, /* 901 Earth_10 */
    {61,6,334,340,343,344}, /* 902 Earth_20 */
    {62,6,334,340,343,344}, /* 903 Earth_20 */
    {56,6,335,341,344,345}, /* 904 Earth_30 */
    {55,6,335,341,344,345}, /* 905 Earth_30 */
    {77,6,335,341,344,345}, /* 906 Earth_30 */
    {46,6,331,337,340,341}, /* 907 Helic_10 */
    {54,6,331,337,340,341}, /* 908 Helic_10 */
    {41,6,336,342,345,346}, /* 909 Helic_20 */
    {42,6,336,342,345,346}, /* 910 Helic_20 */
    {53,6,441,447,450,451}, /* 911 Morb_00 */
    {106,6,407,413,416,417}, /* 912 Morb_10 */
    {78,6,407,413,416,417}, /* 913 Morb_10 */
    {84,6,407,413,416,417}, /* 914 Morb_10 */
    {161,6,407,413,416,417}, /* 915 Morb_10 */
    {37,0,398,404,407,408}, /* 916 Morb_20 */
    {57,6,313,319,322,323}, /* 917 Learn_40 */
    {58,6,313,319,322,323}, /* 918 Learn_40 */
    {45,0,368,374,377,378}, /* 919 Ile_10 */
};

/* Numeric WORLD match first; the CELLS visitor additionally requires the
 * native object, typed key, variant, live action, matrices and owned tree. */
static unsigned oso_cage_live_key(MS_tdxHandleToStandardGame s)
{
    const OsoCageProfile *p=oso_cage_profile(g_stEngineStructure.szLevelName,
                                             s->otObjectPersonalType+1u);
    if (!p || p->key<840 || p->key>919 || p->family!=(unsigned)s->otObjectFamilyType ||
        p->model!=(unsigned)s->otObjectModelType || p->reset!=(unsigned)s->eInitFlagWhenDeadOrTaken ||
        p->id!=oso_cage_wounds[p->key-840u].id ||
        !!oso_cage_clips[p->key-840u].end!=!!oso_cage_wounds[p->key-840u].settle) return 0;
    return p->key;
}

/* Compare identity only. Never dereference a handle saved on an earlier pass. */
typedef struct {
    uintptr_t root,actor,object,standard,data,table,hit,settle;
    unsigned long tick;
} OsoCageWitness;

static OsoCageWitness oso_cage_identity(HIE_tdstSuperObject *so,tdstEngineObject *obj,
                                        tdxHandleToState hit,tdxHandleToState settle,unsigned long tick)
{
    return (OsoCageWitness){(uintptr_t)gp_stDynamicWorld,(uintptr_t)so,(uintptr_t)obj,
        (uintptr_t)obj->h_StandardGame,(uintptr_t)obj->h_3dData,
        (uintptr_t)obj->h_3dData->h_CurrentObjectsTable,(uintptr_t)hit,(uintptr_t)settle,tick};
}

static int oso_cage_same(OsoCageWitness a,OsoCageWitness b)
{
    return a.tick && a.tick<=b.tick && a.root==b.root && a.actor==b.actor &&
        a.object==b.object && a.standard==b.standard && a.data==b.data &&
        a.table==b.table && a.hit==b.hit && a.settle==b.settle;
}

/* Sample once per accepted CELLS call, including calls with no local
 * mesh. Two rescues in the same word can rise independently. */
static struct {
    OsoGuestSwitch stamp;
    char level[sizeof g_stEngineStructure.szLevelName];
    uint32_t owned[3],fresh[3],playing[3];
#ifdef OSO_CONTACT_GUEST
    int interrupted; /* bit 1: skipped tick; bit 2: refused redisplay */
#endif
    unsigned long upper_yield;
    unsigned long learn_serial;
    unsigned long wound_tick;
    unsigned long wound_visit;
    unsigned char intact[OSO_WOUND_SLOTS],wound_edge[OSO_WOUND_SLOTS];
    unsigned long upper_visit,movie_grant;
    OsoCageWitness upper,wound[OSO_WOUND_SLOTS];
} oso_cage_view;

extern unsigned long oso_scene_visit(void);
extern int oso_scene_current(unsigned long);
extern unsigned long oso_movie_preroll(void);

/* One shared scratch array; the caller consumes the row before decoding
 * another line. The native decoder also rejects duplicates and bad tails. */
static const OsoEntity *oso_learn_evidence(const char *line,unsigned long at,long id)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    unsigned long stamp;
    long hp[2],n,partial;
    if (!line || !oso_decode_world(line,rows,hp,&stamp,&n,&partial) ||
        stamp!=at || partial) return NULL;
    for (long i=0;i<n;++i) if (rows[i].id==id) {
        const OsoEntity *e=rows+i;
        if (strcmp(e->family,"Cage") || strcmp(e->model,"ARG_CageLums") ||
            e->maximum || e->interaction || e->cast_pose) return NULL;
        return e;
    }
    return NULL;
}

/* Preserve P404's unlocked, unowned 2+ 1+ test for all 80 cages. */
static int oso_learn_wound_run(OsoGuestSwitch prev,unsigned long tick,unsigned slot)
{
    extern const char *oso_learn_world(unsigned long,unsigned long,unsigned long,
                                       int,unsigned,unsigned long);
    MTH3D_tdstVector origin={0};
    int wounded=0;
    if (slot>=OSO_WOUND_SLOTS || !oso_cage_wounds[slot].id || !prev.tick || tick<=prev.tick || tick-prev.tick<2ul) return 0;
    for (unsigned long at=prev.tick;;++at) {
        const char *line=oso_learn_world(at,tick,prev.epoch,prev.seat,840u+slot,0);
        const OsoEntity *e=oso_learn_evidence(line,at,oso_cage_wounds[slot].id);
        if (!e || !oso_cage_hit_flags(840u+slot,e->flags) || (e->hp!=1 && e->hp!=2)) return 0;
        if (at==prev.tick) {
            if (e->hp!=2) return 0;
            origin=e->pos;
        } else if (e->pos.xX!=origin.xX || e->pos.xY!=origin.xY ||
                   e->pos.xZ!=origin.xZ || (wounded && e->hp!=1)) return 0;
        if (e->hp==1) wounded=1;
        if (at==tick) return wounded;
    }
}

static void oso_cage_frame(const char *level,unsigned long tick,unsigned long epoch,
                           int seat,const uint32_t *cells)
{
    OsoGuestSwitch prev=oso_cage_view.stamp;
    int same=prev.tick && prev.tick<=tick && prev.epoch==epoch && prev.seat==seat &&
             oso_cage_view.wound_visit==oso_scene_visit() &&
             !_stricmp(oso_cage_view.level,level);
    /* Keep P564's visit check, existing actions and the upper movie.
     * Only the rising ownership and damage edges need continuity. */
    int edges=same;
#ifdef OSO_CONTACT_GUEST
    extern int oso_cage_uninterrupted(unsigned long);
    edges=edges && (!oso_cage_view.interrupted ||
        (oso_cage_view.interrupted==2 && tick-prev.tick==1ul)) &&
        oso_cage_uninterrupted(prev.tick);
    oso_cage_view.interrupted=0;
#endif
    for (unsigned i=0;i<3;i++) {
        uint32_t bits=cells[26+i];
        oso_cage_view.fresh[i]=edges && prev.tick<tick ? bits & ~oso_cage_view.owned[i] : 0;
        oso_cage_view.playing[i]=same ? bits & oso_cage_view.playing[i] : 0;
        oso_cage_view.owned[i]=bits;
    }
    if (!same || !(cells[26]&0x100u) ||
        (oso_cage_view.upper_yield!=tick && !(oso_cage_view.playing[0]&0x100u)))
        oso_cage_view.upper_yield=0;
    if (!oso_cage_view.upper_yield) {
        oso_cage_view.upper_visit=0;
        oso_cage_view.movie_grant=0;
    }
    /* A validated unowned idle arms only this key for the next sample.
     * Gaps require contiguous committed WORLD evidence. Repeated deliveries
     * cannot arm a missing baseline or reset an impact on the same tick. */
    unsigned long visit=oso_scene_visit();
    int continuous=edges && visit && visit==oso_cage_view.wound_visit;
    if (prev.epoch!=epoch || prev.seat!=seat || _stricmp(oso_cage_view.level,level) ||
        visit!=oso_cage_view.wound_visit) oso_cage_view.wound_tick=0;
    if (oso_learn_cages.stamp.tick!=tick || oso_learn_cages.stamp.epoch!=epoch ||
        oso_learn_cages.stamp.seat!=seat || tick<oso_cage_view.wound_tick ||
        oso_reconnecting() || oso_link_stalled())
        oso_learn_cages=(OsoLearnCageSample){0};
    for (unsigned slot=0;slot<OSO_WOUND_SLOTS;++slot) {
        int intact=oso_cage_view.intact[slot];
        OsoCageWitness *w=&oso_cage_view.wound[slot];
        /* Carry a successful local hit through consecutive accepted visits only. */
        if (w->tick && (!continuous || w->tick!=prev.tick || tick<oso_cage_view.wound_tick ||
            oso_owned_key(cells,840u+slot,1))) w->tick=0;
        oso_cage_view.intact[slot]=0;
        oso_cage_view.wound_edge[slot]=0;
        if (tick==oso_cage_view.wound_tick && !intact && oso_learn_cages.hp[slot]==2)
            oso_learn_cages.hp[slot]=0;
        if (!intact || oso_learn_cages.hp[slot]!=1 || !continuous ||
            prev.tick!=oso_cage_view.wound_tick || tick<=prev.tick) continue;
        if (tick-prev.tick==1ul ||
            (tick-prev.tick<=8ul && oso_learn_apply_serial==oso_cage_view.learn_serial+1ul &&
             oso_learn_wound_run(prev,tick,slot)))
            oso_cage_view.wound_edge[slot]=1;
    }
    oso_cage_view.learn_serial=oso_learn_apply_serial;
    oso_cage_view.wound_visit=visit;
    if (tick>oso_cage_view.wound_tick) oso_cage_view.wound_tick=tick;
    memcpy(oso_cage_view.level,g_stEngineStructure.szLevelName,sizeof oso_cage_view.level);
    oso_cage_view.stamp=(OsoGuestSwitch){tick,epoch,seat};
}

/* Account for every active channel and optional zoom node, including
 * nested meshes. Never detach other actors, extra children or broken links. */
static int oso_cage_mesh(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d,unsigned limit)
{
    HIE_tdstSuperObject *nodes[17]={so};
    unsigned n=1,next=1;
    CHN_tdxHandleToChannel c=d->hFirstActiveChannel;
    if (!d->hArrayOfChannels || d->ulNumberOfChannels!=22 || !c || limit>8) return 0;
    for (;c;c=c->p_stNextActiveChannel) {
        unsigned i;
        if (!limit--) return 0;
        for (i=0;i<22 && d->hArrayOfChannels+i!=c;i++) {}
        if (i==22 || c->bControlledChannel || !c->hSupObject) return 0;
        nodes[n++]=c->hSupObject;
        if (c->hZoomSupObject) nodes[n++]=c->hZoomSupObject;
    }
    for (unsigned i=0;i<next;i++) {
        unsigned links=0;
        HIE_tdstSuperObject *prev=NULL;
        for (HIE_tdstSuperObject *child=nodes[i]->hFirstElementDyn;child;child=child->hNextBrotherDyn) {
            unsigned j;
            for (j=next;j<n && nodes[j]!=child;j++) {}
            if (j==n || child->hPrevBrotherDyn!=prev || child->hFatherDyn!=nodes[i] ||
                (child->ulTypeOfLinkedObject!=HIE_C_ulSuperObject &&
                 child->ulTypeOfLinkedObject!=HIE_C_ulPO &&
                 child->ulTypeOfLinkedObject!=HIE_C_ulPO_Mirror)) return 0;
            nodes[j]=nodes[next];
            nodes[next++]=prev=child;
            ++links;
        }
        if ((long)links!=nodes[i]->lNumberOfElementsDyn || prev!=nodes[i]->hLastElementDyn) return 0;
    }
    return next==n;
}

static int oso_cage_clip(tdxHandleToState st,unsigned id,unsigned frames,unsigned size,int speed)
{
    tdstAnim3d *a=st->p_stAnim;
    return a && a->uwNumOfA3dGENERAL==id && a->uwNumberOfFrames==frames &&
           a->ucMaxNumberOfElements==size && a->ucFrameRate==30 && !a->d_stMorphDataArray &&
           st->scSpeedAnim==speed && !st->ucRepeatAnimation;
}

/* WORLD asks before removal; registered CELLS asks again before PlayAnim.
 * The preceding accepted display must be the last attempted application. */
static unsigned long oso_upper_movie_edge(unsigned long tick,int live)
{
    extern unsigned long oso_upper_movie_candidate(unsigned long,unsigned long);
    extern const char *oso_learn_world(unsigned long,unsigned long,unsigned long,
                                       int,unsigned,unsigned long);
    OsoGuestSwitch prev=oso_cage_view.stamp,row=oso_learn_cages.stamp;
    unsigned long grant;
    if (!prev.tick || tick<=prev.tick || tick-prev.tick>8ul ||
        !prev.epoch || prev.epoch!=oso_snapshot_epoch() || prev.seat!=oso_seat() ||
        prev.tick!=oso_cage_view.wound_tick ||
        oso_learn_apply_serial!=oso_cage_view.learn_serial+1ul ||
        _stricmp(oso_cage_view.level,"Learn_10") ||
        (oso_cage_view.owned[0]&0x100u) || oso_cage_view.movie_grant ||
        !(live ? oso_learn_cages.upper_live : oso_learn_cages.upper_removed) || row.tick!=tick ||
        row.epoch!=prev.epoch || row.seat!=prev.seat) return 0;
    grant=oso_upper_movie_candidate(tick,oso_cage_view.upper_visit);
    /* Only the movie entry wire can recover a live grant. If any row
     * was already removed, WORLD owns retirement. Keep the original
     * same-grant removal path and its deadline independent. */
    if (grant<=prev.tick || (live && tick-grant!=2ul)) return 0;
    for (unsigned long at=prev.tick;;++at) {
        const char *line=oso_learn_world(at,tick,prev.epoch,prev.seat,841,grant);
        const OsoEntity *e=oso_learn_evidence(line,at,64);
        if (!e || e->pos.xX!=32.6047f || e->pos.xY!=106.09f || e->pos.xZ!=33.8677f ||
            e->flags!=((at<grant || live) ? 14 : 11) || e->hp!=(at<grant ? 1 : 0)) return 0;
        if (at==tick) return grant;
    }
}

/* Called only for a safe, populated Learn_10 #64 on the active root.
 * WORLD precedes CELLS. Yield one snapshot to a possible rising edge.
 * Only a successful CELLS start on that snapshot extends the hold. */
static int oso_upper_break_wait(int in_action)
{
    extern int oso_upper_grant_snapshot(unsigned long);
    OsoGuestSwitch prev=oso_cage_view.stamp;
    unsigned long tick=oso_snapshot_tick(),start=oso_cage_view.upper_yield;
    if (!prev.tick || prev.tick>tick || prev.seat!=oso_seat() ||
        prev.epoch!=oso_snapshot_epoch() || _stricmp(oso_cage_view.level,"Learn_10"))
        return 0;
    /* A scene may start two ticks later. Leave an existing action alone,
     * even while CELLS is blocked. Bound a stalled action to 130 wire ticks. */
    if (in_action && oso_cage_view.movie_grant)
        return start && start<=tick && start>=oso_cage_view.movie_grant+2ul &&
               tick-oso_cage_view.movie_grant<130ul &&
               oso_cage_view.upper_visit==oso_scene_visit() &&
               (oso_cage_view.playing[0]&0x100u);
    if (in_action)
        return start && start<=prev.tick && tick-start<130ul &&
               (oso_cage_view.playing[0]&0x100u);
    if (prev.tick==tick || (oso_cage_view.owned[0]&0x100u) ||
        (start && start!=tick) || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_party_paused() || !(oso_scene_active() ? oso_upper_movie_edge(tick,0) : oso_upper_grant_snapshot(tick)))
        return 0;
    oso_cage_view.upper_yield=tick;
    return 1;
}

#include "GAM/PlayAnim/PlayAnim.h"
/* Validated action handles are used only during this visit to the actor. */
typedef struct { tdxHandleToState idle,hit,settle; } OsoLearnCageAction;

static int oso_learn_cage_state(tdxHandleToState st,unsigned clip,unsigned frames,
                                unsigned channels,tdxHandleToState next)
{
    return oso_cage_clip(st,clip,frames,channels,30) && st->h_NextState==next &&
           !st->ucTransitionStatusFlag &&
           !LST2_M_StaticGetFirstElement(&st->hForTransitionArray) &&
           !LST2_M_StaticGetLastElement(&st->hForTransitionArray) &&
           !LST2_M_StaticGetNumberOfElements(&st->hForTransitionArray) &&
           !LST2_M_StaticGetFirstElement(&st->hForProhibitArray) &&
           !LST2_M_StaticGetLastElement(&st->hForProhibitArray) &&
           !LST2_M_StaticGetNumberOfElements(&st->hForProhibitArray) &&
           st->p_stAnim->stOffsetMatrix.xX==0 && st->p_stAnim->stOffsetMatrix.xY==0 &&
           st->p_stAnim->stOffsetMatrix.xZ==0;
}

static int oso_learn_cage_chain(MS_tdxHandleTo3dData d,tdxHandleToState *st,
                                const OsoCageWound *w,OsoLearnCageAction *out)
{
    tdxHandleToState cur=d->h_CurrentState;
    if (!w->id || d->h_InitialState!=st[w->initial] ||
        !oso_learn_cage_state(st[6],w->still,1,1,st[6]) ||
        !oso_learn_cage_state(st[0],w->idle,48,4,st[0]) ||
        !oso_learn_cage_state(st[9],w->hit,69,4,st[10]) ||
        !oso_learn_cage_state(st[10],w->settle,36,4,NULL) ||
        !st[0]->h_LinkedMechanicsIdCard ||
        st[0]->h_LinkedMechanicsIdCard!=st[9]->h_LinkedMechanicsIdCard ||
        st[0]->h_LinkedMechanicsIdCard!=st[10]->h_LinkedMechanicsIdCard ||
        (cur!=st[0] && cur!=d->h_InitialState && cur!=st[9] && cur!=st[10]) ||
        d->h_WantedState!=cur || d->h_FirstStateOfAction!=(cur==st[10]?st[9]:cur) ||
        d->ucRepeatAnimation || d->ucFlagModifState || d->uwForcedFrame ||
        d->uwCurrentFrame>cur->p_stAnim->uwNumberOfFrames) return 0;
    if (out) *out=(OsoLearnCageAction){st[0],st[9],st[10]};
    return 1;
}

/* After the bounded ownership walk, require all four authored channels
 * in PlayAnim's sorted order. The loaded static pose has only one. */
static int oso_learn_cage_channels(MS_tdxHandleTo3dData d)
{
    CHN_tdxHandleToChannel c=d->hFirstActiveChannel;
    if (d->h_CurrentState->p_stAnim->ucMaxNumberOfElements==1) {
        if (c!=d->hArrayOfChannels+18 || c->p_stNextActiveChannel) return 0;
        /* PlayAnim can reuse a previously allocated object when expanding
         * to four channels. Do not adopt an unaccounted-for object. */
        for (unsigned i=0;i<4;i++) {
            CHN_tdxHandleToChannel target=d->hArrayOfChannels+i;
            if (target!=c && (target->hSupObject || target->hZoomSupObject ||
                              target->bControlledChannel)) return 0;
        }
        return 1;
    }
    for (unsigned i=0;i<4;i++) {
        if (c!=d->hArrayOfChannels+i) return 0;
        c=c->p_stNextActiveChannel;
    }
    return !c;
}

/* P441: place after oso_learn_cage_channels in oso_pickups.h.
 * The caller has verified the object, profile, DSG 0/1, family, distinct
 * slots 0..7, initial loop and break. Only called for !clips->end.
 * Return the validated break to CELLS even when the wound is unfinished.
 * WORLD can validate removal using the same path with both outputs NULL. */
static int oso_alt_cage_state(tdxHandleToState st,unsigned clip,unsigned frames,
                              unsigned channels,int speed,tdxHandleToState next)
{
    return st && oso_cage_clip(st,clip,frames,channels,speed) && st->h_NextState==next &&
           !st->ucTransitionStatusFlag &&
           !LST2_M_StaticGetFirstElement(&st->hForTransitionArray) &&
           !LST2_M_StaticGetLastElement(&st->hForTransitionArray) &&
           !LST2_M_StaticGetNumberOfElements(&st->hForTransitionArray) &&
           !LST2_M_StaticGetFirstElement(&st->hForProhibitArray) &&
           !LST2_M_StaticGetLastElement(&st->hForProhibitArray) &&
           !LST2_M_StaticGetNumberOfElements(&st->hForProhibitArray) &&
           st->p_stAnim->stOffsetMatrix.xX==0 && st->p_stAnim->stOffsetMatrix.xY==0 &&
           st->p_stAnim->stOffsetMatrix.xZ==0;
}

static int oso_alt_cage_chain(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame s,
                              MS_tdxHandleTo3dData d,tdxHandleToState *st,unsigned key,
                              tdxHandleToState *action_out,OsoLearnCageAction *out)
{
    const OsoCageClips *clips;
    tdxHandleToState hit,cur=d->h_CurrentState;
    CHN_tdxHandleToChannel c;
    if (key<840 || key>919 || s->ucPlatFormType!=(key==852)) return 0;
    clips=oso_cage_clips+(key-840);
    if (clips->end || clips->action!=clips->initial+1u || d->h_InitialState!=st[6]) return 0;
    hit=LST2_M_StaticGetNextElement(st[7]);
    for (unsigned i=0;i<8;i++) if (hit==st[i]) return 0;
    if (!oso_alt_cage_state(st[6],clips->initial,1,1,30,st[6]) ||
        !oso_alt_cage_state(st[7],clips->action,25,5,20,NULL) ||
        !oso_alt_cage_state(hit,oso_cage_wounds[key-840u].hit,7,5,45,NULL) ||
        !st[6]->h_LinkedMechanicsIdCard ||
        st[6]->h_LinkedMechanicsIdCard!=hit->h_LinkedMechanicsIdCard ||
        st[6]->h_LinkedMechanicsIdCard!=st[7]->h_LinkedMechanicsIdCard ||
        (cur!=st[6] && cur!=hit) || d->h_WantedState!=cur || d->h_FirstStateOfAction!=cur ||
        d->ucRepeatAnimation || d->ucFlagModifState || d->uwForcedFrame || d->wCurrentHieNbCouples ||
        d->uwCurrentFrame>cur->p_stAnim->uwNumberOfFrames ||
        !oso_cage_mesh(so,d,cur==hit ? 5u : 1u)) return 0;

    /* No hierarchy couples in these three PC clips. PlayAnim reuses
     * channel objects on expansion. Reject occupied inactive targets. */
    c=d->hFirstActiveChannel;
    for (unsigned i=4;i<=7;i++) {
        CHN_tdxHandleToChannel target=d->hArrayOfChannels+i;
        if (target->bControlledChannel || target->p_stFatherChannel) return 0;
        if (cur==hit) {
            if (c!=target || c->hSupObject->hFatherDyn!=so) return 0;
            c=c->p_stNextActiveChannel;
        } else if (target->hSupObject || target->hZoomSupObject) return 0;
    }
    if (c!=d->hArrayOfChannels+18 || c->p_stFatherChannel ||
        c->p_stNextActiveChannel || c->hSupObject->hFatherDyn!=so) return 0;
    if (out) *out=(OsoLearnCageAction){st[6],hit,NULL};
    if (action_out) *action_out=st[7];
    return 1;
}

/* Use only for an active, unowned key from accepted CELLS, after
 * oso_cage_check(...,key,NULL,&a). A true return arms the next HP edge.
 * A missing WORLD sample can still finish an already verified local pose. */
static int oso_alt_cage_pose(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d,
                             OsoLearnCageAction a,unsigned hp,int edge)
{
    if (!a.idle || !a.hit || a.settle || !so->hLocalMatrix || !so->hGlobalMatrix ||
        !gp_stDynamicWorld->hGlobalMatrix || !d->h_CurrentObjectsTable ||
        d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
        !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=17) return 0;
    if (d->h_CurrentState==a.hit) {
        if (hp==2 || PLA_fn_bTestIfEndOfAction(so))
            PLA_fn_bSetNewState(so,a.idle,FALSE,FALSE,FALSE);
        return 0;
    }
    if (d->h_CurrentState!=a.idle) return 0;
    if (hp==1 && edge) PLA_fn_bSetNewState(so,a.hit,FALSE,FALSE,FALSE);
    return hp==2;
}

/* The callers already selected a fixed world actor on this root. Native
 * destruction follows the channel list even when the child list is empty.
 * Inspect both before allowing either playback or destruction. WORLD passes
 * no action output; CELLS gets a validated action only for idle/live poses. */
static int oso_cage_check(HIE_tdstSuperObject *so,HIE_tdstSuperObject *root,
                            tdstEngineObject *obj,MS_tdxHandleToStandardGame s,
                            unsigned owned_key,tdxHandleToState *action_out,OsoLearnCageAction *learn)
{
    const OsoCageProfile *profile;
    const OsoCageClips *clips;
    MS_tdxHandleTo3dData d;
    tdxHandleToState state[12],initial,current,action;
    OsoCreditVars vars;
    int wound=0;
    int active=root==gp_stDynamicWorld;
    if (!so || !root || (!active && root!=gp_stInactiveDynamicWorld) ||
        so->hFatherDyn!=root || !s || s->h_SuperObject!=so ||
        !obj || HIE_fn_hGetSuperObjectObject(so)!=obj || obj->h_StandardGame!=s ||
        !(d=obj->h_3dData) || (s->ucMiscFlags&7u)!=(active ? 6u : 2u) ||
        oso_has_script_action(s)) return 0;
    profile=oso_native_cage(so);
    if (!profile || profile->key<840 || profile->key>919 ||
        (owned_key && profile->key!=owned_key)) return 0;
    clips=oso_cage_clips+(profile->key-840);
    oso_credit_vars(so,&vars);
    if (vars.type[1]!=eDsgVarType_0To255 || vars.save[1] ||
        vars.values[1]!=(unsigned)!clips->end) return 0;
    if (!so->hFirstElementDyn)
        return !so->hLastElementDyn && !so->lNumberOfElementsDyn && !d->hFirstActiveChannel;
    if (!active || !d->h_Family || d->h_Family->otObjectFamilyType!=s->otObjectFamilyType ||
        LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=14) return 0;

    initial=d->h_InitialState;
    current=d->h_CurrentState;
    state[0]=LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
    if (!state[0]) return 0;
    for (unsigned i=1;i<8;i++) {
        if (!(state[i]=LST2_M_StaticGetNextElement(state[i-1]))) return 0;
        for (unsigned j=0;j<i;j++) if (state[i]==state[j]) return 0;
    }
    if (initial==state[6]) {
        if (!oso_cage_clip(initial,clips->initial,1,1,30)) return 0;
    } else if (initial!=state[0] || !oso_cage_clip(initial,clips->initial,48,4,30)) return 0;
    if (initial->h_NextState!=initial) return 0;
    if (clips->end) {
        action=state[1];
        if (action->h_NextState!=state[2] || state[2]->h_NextState!=state[2] ||
            !oso_cage_clip(action,clips->action,54,8,30) ||
            !oso_cage_clip(state[2],clips->end,1,3,30)) return 0;
        if (current==state[2]) return oso_cage_mesh(so,d,3);
        if (learn || (current!=initial && current!=state[0] && current!=action)) {
            const OsoCageWound *w=oso_cage_wounds+(profile->key-840u);
            if (profile->id!=w->id) return 0;
            for (unsigned i=8;i<11;i++) {
                if (!(state[i]=LST2_M_StaticGetNextElement(state[i-1]))) return 0;
                for (unsigned j=0;j<i;j++) if (state[i]==state[j]) return 0;
            }
            wound=current==state[9] || current==state[10];
            if ((learn || wound) && !oso_learn_cage_chain(d,state,w,learn)) return 0;
        }
        /* Preserve explicit WORLD removal of I1's saved broken pose. CELLS
         * retains P352's behavior for slot 11. Matching clip IDs alone do
         * not establish this identity. */
        if (!owned_key && !wound && current!=initial && current!=state[0] && current!=action) {
            for (unsigned i=8;i<12;i++) {
                if (!(state[i]=LST2_M_StaticGetNextElement(state[i-1]))) return 0;
                for (unsigned j=0;j<i;j++) if (state[i]==state[j]) return 0;
            }
            return current==state[11] && current->h_NextState==current &&
                   oso_cage_clip(current,clips->end,1,3,30) && oso_cage_mesh(so,d,3);
        }
    } else {
        action=state[7];
        if (action->h_NextState || !oso_cage_clip(action,clips->action,25,5,20)) return 0;
        if (current!=action && (learn || current!=initial))
            return oso_alt_cage_chain(so,s,d,state,profile->key,action_out,learn);
    }
    if (current==action) {
        if (d->h_FirstStateOfAction!=action || d->h_WantedState!=action) return 0;
    } else if (!wound && current!=initial && (!clips->end || current!=state[0] ||
               current->h_NextState!=current || !oso_cage_clip(current,oso_cage_wounds[profile->key-840u].idle,48,4,30)))
        return 0;
    if (!oso_cage_mesh(so,d,current->p_stAnim->ucMaxNumberOfElements)) return 0;
    if ((learn || wound) && !oso_learn_cage_channels(d)) return 0;
    if (!owned_key && profile->key==841 && profile->id==64 &&
        !_stricmp(profile->level,"Learn_10") && oso_upper_break_wait(current==action))
        return 0;
    if (action_out) *action_out=action;
    return 1;
}

static int oso_cage_cleanup(HIE_tdstSuperObject *so,HIE_tdstSuperObject *root,
                            tdstEngineObject *obj,MS_tdxHandleToStandardGame s,
                            unsigned owned_key,tdxHandleToState *action_out)
{
    return oso_cage_check(so,root,obj,s,owned_key,action_out,NULL);
}

/* A full current WORLD can arrive before the guest sector is visible.
 * Stage values, never actor handles. This is separate from the hit edge:
 * an unobserved earlier hit does not authorize an impact or a rescue. */
static void oso_cage_stage_health(const OsoEntity *rows,long count,unsigned long tick,
                                  unsigned long epoch,int seat)
{
    oso_cage_health.stamp=(OsoGuestSwitch){tick,epoch,seat};
    oso_cage_health.visit=oso_scene_visit();
    for (long i=0;i<count;i++) {
        const OsoEntity *e=rows+i;
        const OsoCageProfile *p;
        /* A rejected or changed row is not an omission. */
        if ((unsigned long)e->id<sizeof oso_cage_health.present)
            oso_cage_health.present[e->id]=1;
        if ((e->hp!=1 && e->hp!=2) || e->maximum || e->interaction || e->cast_pose ||
            strcmp(e->family,"Cage") || strcmp(e->model,"ARG_CageLums")) continue;
        p=oso_cage_profile(g_stEngineStructure.szLevelName,(unsigned)e->id);
        if (!p || p->key<840 || p->key>919 || !oso_cage_hit_flags(p->key,e->flags)) continue;
        oso_cage_health.hp[p->key-840]=(unsigned char)e->hp;
    }
}

/* PC cages initialize at 0/0 and I1 writes 2 without a maximum.
 * Only registered, unowned CELLS can consume this tick's positive HP. */
static void oso_cage_apply_health(HIE_tdstSuperObject *so,HIE_tdstSuperObject *root,
                                  MS_tdxHandleToStandardGame s,unsigned key,
                                  unsigned long tick,unsigned long epoch,int seat)
{
    OsoGuestSwitch stamp=oso_cage_health.stamp;
    OsoLearnCageAction a={0};
    tdstEngineObject *obj;
    MS_tdxHandleTo3dData d;
    unsigned hp;
    if (key<840 || key>919 || !(hp=oso_cage_health.hp[key-840]) ||
        stamp.tick!=tick || stamp.epoch!=epoch || stamp.seat!=seat ||
        !oso_cage_health.visit || oso_cage_health.visit!=oso_scene_visit() ||
        !oso_scene_current(tick) || oso_reconnecting() || oso_link_stalled() ||
        s->ucHitPointsMax || s->ucHitPointsMaxMax || s->ucHitPoints>2 ||
        s->ucPlatFormType!=(key==852) || oso_cage_live_key(s)!=key) return;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!oso_cage_check(so,root,obj,s,key,NULL,&a)) return;
    d=obj->h_3dData;
    if (so->hFirstElementDyn && (!a.idle || !so->hLocalMatrix || !so->hGlobalMatrix ||
        !root->hGlobalMatrix || !d->h_CurrentObjectsTable ||
        d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
        !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=17)) return;
    if (s->ucHitPoints!=hp) fn_vStandardGameSetHitPoints(s,(unsigned char)hp);
    /* Standard I5 returns to slot 0. A newly loaded slot 6 must reach
     * that same rest pose even if the first observed HP was already 1.
     * Alternate cages rest in slot 6. Leave live impacts to the player. */
    if (hp==1 && a.idle && a.settle && d->h_CurrentState==d->h_InitialState &&
        d->h_CurrentState!=a.idle && !(s->ulCustomBits&GAM_C_CustBitNoAnimPlayer))
        PLA_fn_bSetNewState(so,a.idle,FALSE,FALSE,FALSE);
}

/* Optional P440 caller, after oso_cage_check. Only the active, unowned
 * guest CELLS visitor calls this. Reuse its per-key samples and edge. */
static void oso_alt_cage_display(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame s,unsigned key)
{
    unsigned slot=key-840u;
    OsoLearnCageAction a={0};
    tdstEngineObject *obj;
    int edge;
    if (slot>=OSO_WOUND_SLOTS || oso_cage_clips[slot].end || !so->hFirstElementDyn) return;
    /* A native NoAnimPlayer override can hold a NULL-successor pose
     * indefinitely. Never alter that override or start an impact under it. */
    edge=oso_cage_view.wound_edge[slot] && !(s->ulCustomBits&GAM_C_CustBitNoAnimPlayer);
    oso_cage_view.wound_edge[slot]=0;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!oso_cage_check(so,gp_stDynamicWorld,obj,s,key,NULL,&a) || !a.hit) return;
    oso_cage_view.intact[slot]=(unsigned char)oso_alt_cage_pose(
        so,obj->h_3dData,a,oso_learn_cages.hp[slot],edge);
}

/* Called only for an unowned key in the accepted guest CELLS loop.
 * Native PlayAnim owns timing and 9 -> 10. WORLD has no cage yaw. */
static void oso_learn_cage_display(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame s,
                                   unsigned key)
{
    unsigned slot=key-840u,hp;
    tdstEngineObject *obj;
    MS_tdxHandleTo3dData d;
    OsoLearnCageAction a={0};
    tdxHandleToState cur;
    if (slot>=OSO_WOUND_SLOTS || !oso_cage_wounds[slot].id) return;
    if (!oso_cage_clips[slot].end) {
        oso_alt_cage_display(so,s,key);
        return;
    }
    hp=oso_learn_cages.hp[slot];
    OsoGuestSwitch frame=oso_cage_view.stamp;
    OsoCageWitness prior=oso_cage_view.wound[slot];
    unsigned id=oso_cage_wounds[slot].id;
    oso_cage_view.wound[slot].tick=0;
    if (!hp && (!prior.tick || id>=sizeof oso_cage_health.present ||
        oso_cage_health.present[id] || oso_cage_health.stamp.tick!=frame.tick ||
        oso_cage_health.stamp.epoch!=frame.epoch || oso_cage_health.stamp.seat!=frame.seat ||
        !oso_cage_health.visit || oso_cage_health.visit!=oso_scene_visit() ||
        !oso_scene_current(frame.tick) || oso_reconnecting() || oso_link_stalled() ||
        s->ucHitPoints!=1 || s->ucHitPointsMax || s->ucHitPointsMaxMax ||
        (s->ulCustomBits&GAM_C_CustBitNoAnimPlayer))) return;
    if (!so->hFirstElementDyn || s->ucPlatFormType) return;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!oso_cage_check(so,gp_stDynamicWorld,obj,s,key,NULL,&a) || !a.idle) return;
    d=obj->h_3dData;
    cur=d->h_CurrentState;
    if (!so->hLocalMatrix || !so->hGlobalMatrix || !gp_stDynamicWorld->hGlobalMatrix ||
        !d->h_CurrentObjectsTable || d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
        !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=17) return;
    OsoCageWitness here=oso_cage_identity(so,obj,a.hit,a.settle,frame.tick);
    int running=(cur==a.hit || cur==a.settle) && oso_cage_same(prior,here);
    /* An omission can finish only the exact 9 -> 10 action started here. */
    if (!hp && !running) return;
    if (running && hp!=2) oso_cage_view.wound[slot]=here;
    /* Only the registered, unowned visitor can arm a movie edge. */
    if (key==841 && hp==1 && oso_scene_current(oso_cage_view.stamp.tick)) {
        unsigned long visit=oso_movie_preroll();
        if (visit && visit<=oso_cage_view.stamp.tick && visit==oso_scene_visit())
        {
            oso_cage_view.upper_visit=visit;
            oso_cage_view.upper=here;
        }
    }
    if (hp==2) {
        if (cur!=a.idle && !PLA_fn_bSetNewState(so,a.idle,FALSE,FALSE,FALSE)) return;
        if (d->h_CurrentState==a.idle && d->h_WantedState==a.idle &&
            d->h_FirstStateOfAction==a.idle && oso_cage_mesh(so,d,4) &&
            oso_learn_cage_channels(d)) oso_cage_view.intact[slot]=1;
    } else if (cur==a.idle && oso_cage_view.wound_edge[slot]) {
        oso_cage_view.wound_edge[slot]=0;
        if (PLA_fn_bSetNewState(so,a.hit,FALSE,FALSE,FALSE))
            oso_cage_view.wound[slot]=here;
    } else if (cur==a.settle && PLA_fn_bTestIfEndOfAction(so)) {
        if (PLA_fn_bSetNewState(so,a.idle,FALSE,FALSE,FALSE))
            oso_cage_view.wound[slot].tick=0;
    }
}

static int oso_cage_start(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d,tdxHandleToState action)
{
    if (!so->hLocalMatrix || !so->hGlobalMatrix ||
        !gp_stDynamicWorld->hGlobalMatrix || !d->h_CurrentObjectsTable ||
        d->h_CurrentObjectsTable!=d->h_InitialObjectsTable || !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=17) return 0;
    if (!PLA_fn_bSetNewState(so,action,TRUE,FALSE,TRUE)) return 0;
    return 1;
}

#ifdef OSO_CONTACT_GUEST
#include "GAM/ToolCam.h"
/* GameEng includes the read-only behavior resolver after this header. */
static unsigned long oso_receipt_rule(HIE_tdstSuperObject *,int,unsigned long);
static int oso_upper_gameplay_eye(void)
{
    tdxHandleToViewportManagement viewport=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    HIE_tdstSuperObject *camera;
    MS_tdxHandleToStandardGame st;
    return viewport && viewport->bValid && (camera=viewport->hCamera) &&
        camera->hGlobalMatrix && (st=oso_std(camera)) && st->otObjectPersonalType==1 &&
        st->otObjectFamilyType==1 && st->otObjectModelType==1 &&
        !(st->ucMiscFlags&GAM_C_Always) && oso_receipt_rule(camera,0,0)==1;
}
#endif

/* No general scene pass. This callback runs only after registered CELLS
 * was copied. Re-resolve the one active actor; never retire from here. */
static void oso_upper_movie_start(unsigned long tick,const uint32_t *cells)
{
    HIE_tdstSuperObject *root=gp_stDynamicWorld;
    unsigned long grant;
    int live=oso_learn_cages.upper_live;
    if (!oso_owned_key(cells,841,1)) return;
    if (live) {
#ifdef OSO_CONTACT_GUEST
        if (oso_cage_view.upper_yield || oso_cage_view.interrupted ||
            oso_cage_view.upper.tick!=oso_cage_view.stamp.tick ||
            !oso_upper_gameplay_eye()) return;
#else
        return;
#endif
    } else if (oso_cage_view.upper_yield!=tick) return;
    if (!(grant=oso_upper_movie_edge(tick,live))) return;
    for (HIE_tdstSuperObject *so=root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame s=oso_std(so);
        tdstEngineObject *obj;
        OsoLearnCageAction learn={0};
        tdxHandleToState action=NULL;
        if (!s || s->otObjectPersonalType!=63) continue;
        if (s->ucPlatFormType || !so->hFirstElementDyn ||
            !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2())) return;
        obj=HIE_fn_hGetSuperObjectObject(so);
        if (!oso_cage_check(so,root,obj,s,841,&action,&learn) || !action || !learn.idle ||
            (live && !oso_cage_same(oso_cage_view.upper,oso_cage_identity(
                so,obj,learn.hit,learn.settle,oso_cage_view.stamp.tick))) ||
            !oso_cage_start(so,obj->h_3dData,action)) return;
        /* Commit only this bit. Leave the normal visitor's timestamp and
         * all other edges alone. Grant preceded movie start by two wires. */
        oso_cage_view.owned[0]|=0x100u;
        oso_cage_view.playing[0]|=0x100u;
        oso_cage_view.movie_grant=grant;
        return;
    }
}

/* Only accepted CELLS owns playback. A new seat/epoch can inherit an action. */
static int oso_cage_retire(HIE_tdstSuperObject *so,HIE_tdstSuperObject *root,
                           tdstEngineObject *obj,MS_tdxHandleToStandardGame s,unsigned key)
{
    MS_tdxHandleTo3dData d=obj->h_3dData;
    tdxHandleToState action=NULL;
    unsigned word=(key-1)/32-26,mask=1u<<((key-1)%32);
    if (!oso_cage_cleanup(so,root,obj,s,key,&action)) return 0;
    if (!s->ucHitPointsMax && !s->ucHitPointsMaxMax && s->ucHitPoints && s->ucHitPoints<=2)
        fn_vStandardGameSetHitPoints(s,0);
    if (!action) return 1;
    if (d->h_CurrentState==action)
        return !(oso_cage_view.playing[word]&mask) ||
               (!oso_cage_clips[key-840].end && d->ucFlagEndState);
    if (!(oso_cage_view.fresh[word]&mask) || !oso_cage_start(so,d,action)) return 1;
    oso_cage_view.playing[word]|=mask;
    return 0;
}

static unsigned long oso_gate_lum_at;

static void oso_shaft_clear(void)
{
    oso_shaft_seat=0;
    oso_shaft_generation=0;
    oso_shaft_actor=NULL;
}

unsigned long oso_first_gate_lum_tick(void)
{
    return oso_gate_lum_at;
}

static unsigned oso_interaction_seat(void *so);

/* A recycled slot has neither stable identity nor a safe wire address.
 * Match it only on this engine's own live child list, never by packet ID. */
static int oso_local_child(HIE_tdstSuperObject *so, MS_tdxHandleToStandardGame s)
{
    unsigned long rank;
    if (!s || s->otObjectPersonalType < 0 || oso_interaction_seat(so) ||
        so == g_stEngineStructure.g_hMainActor) return 0;
    if (s->otObjectPersonalType < C_AlwaysObjectType)
        return !(s->ucMiscFlags & GAM_C_Always);
    rank = (unsigned long)s->otObjectPersonalType - C_AlwaysObjectType;
    if (!g_stAlways.d_stAlwaysSuperObject || !g_stAlways.d_hAlwaysGenerator ||
        rank >= g_stAlways.ulMaxNumberOfAlways) return 0;
    return oso_live_pool_child(rank,g_stAlways.ulMaxNumberOfAlways,so,
        &g_stAlways.d_stAlwaysSuperObject[rank],g_stAlways.d_hAlwaysGenerator[rank]);
}

/* Bound dialogue ownership to the player handle, never dereference an old
 * handle. Disconnect and death callbacks run before the actor is recycled. */
static struct {
    void *owner;
    long actor_id;
    char level[sizeof g_stEngineStructure.szLevelName];
} oso_dialogues[4];
extern uint64_t oso_actor_generation(int seat);
static OsoModuleHold oso_modules[4];
#ifdef RAYMAN2_REGRESS
static void oso_plum_key_forget(void *);
static void oso_cask_forget(void *);
static void oso_plum_mirror_reset(void);
static void oso_plum_key_copy(void *,void *);
#endif
static OsoCarried oso_carried;
static OsoBarrelContact oso_barrel_contact, oso_barrel_owner;
static OsoBarrelCycle oso_barrel_cycle;
static int oso_barrel_returned;
static unsigned long oso_probe_tick, oso_probe_ids[3];
#define OSO_CAGE_LUM_NATIVE
#include "oso_cage_lums.h"
#undef OSO_CAGE_LUM_NATIVE
#include "oso_pool_trace.h"

#if defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
#include "SND/sndres.h"
#include "SND/sndevent.h"
#include "SND/sndldbin.h"
extern void *__stdcall SND_fn_vGetHModuleWav(void);
extern const uint32_t *oso_lum_pair(unsigned long,unsigned long,unsigned *,unsigned *,int *);

/* P486: PC I2 SendSoundRequest, basic operand 19 / Alw operand 44.
 * Use the engine's non-positional Anim path: the source can already be
 * retired, or a generated object whose pool slot has since been reused. */
static void oso_lum_play(unsigned count)
{
    SND_tduRefEvt evt;
    tdstBlockResourceMem *res;
    if (!count || !SND_fn_vGetHModuleWav()) return;
    evt.pstPtr=SND_fn_pGetBinEvent(0x320000ul);
    if (!evt.pstPtr || evt.pstPtr->Id!=0x0a0018ul || evt.pstPtr->eType!=EVT_SON_PLAY ||
        !(res=evt.pstPtr->uParams.stPlay.uResource.pstPtr) ||
        res!=SND_fn_pGetBinRes(0x320000ul) || res->Id!=0x0a0014ul ||
        res->eType!=TYPE_SAMPLE || res->uRes.stSample.bStream ||
        res->uRes.stSample.eZip!=SAMPLE_PCM || res->uRes.stSample.bLoop ||
        !res->bIsLoaded || !res->uRes.stSample.uData.stMem.pvPtrFirst ||
        !res->uRes.stSample.uData.stMem.ulNbEch) return;
    for (unsigned i=0;i<count;++i)
        SND_fn_lSendRequestSound((SND_tdxHandle)SND_C_OBJET_FANTOME,
                                 GAM_g_lSoundObjectTypeAnim,evt,0,NULL);
}

static unsigned oso_lum_span(const char *level,unsigned key,const uint32_t *before)
{
    const OsoCageLumProfile *drop=oso_cage_lum_source(level,key);
    if (drop) return oso_owned_key(before,drop->rescue,1) ? (drop->count>=5 ? 5u : 1u) : 0;
    for (unsigned i=0;i<OSO_BASIC_MAP_COUNT;++i) {
        const OsoBasicMap *m=oso_basic_maps+i;
        if (!oso_basic_level(m->level,level)) continue;
        for (unsigned j=0;j<m->count;++j) {
            int k=oso_basic_actors[m->start+j].key;
            if ((unsigned)(k<0 ? -k : k)==key) return k<0 ? 5u : 1u;
        }
        break;
    }
    for (unsigned i=0;i<OSO_FIXED_ALW_COUNT;++i) {
        const OsoFixedAlw *a=oso_fixed_alw_sources+i;
        if (key==a->key && oso_basic_level(a->level,level)) return a->weight;
    }
    return 0;
}

/* Count only complete new spans in the 1000 yellow designer keys. The
 * ordinal is an unsigned byte. CREDIT.lums can also include health items. */
static unsigned oso_lum_edges(const char *level,const uint32_t *before,
                              const uint32_t *now,const uint32_t *seen,
                              unsigned contacts,unsigned delta)
{
    unsigned count=0,total=0;
    for (unsigned key=1;key<=1400;) {
        unsigned weight;
        if (key==801) key=1201;
        if (oso_owned_key(before,key,1)) {
            if (!oso_owned_key(now,key,1)) return 0;
            ++key;
            continue;
        }
        if (!oso_owned_key(now,key,1)) { ++key; continue; }
        weight=oso_lum_span(level,key,before);
        if (!weight || !oso_owned_key(now,key,weight)) return 0;
        for (unsigned j=0;j<weight;++j)
            if (oso_owned_key(seen,key+j,1) || oso_owned_key(before,key+j,1)) return 0;
        ++count;
        total+=weight;
        key+=weight;
    }
    return total==delta && count<=contacts ? count : 0;
}

static struct {
    OsoGuestSwitch stamp;
    uint32_t seen[45];
    unsigned long visit;
    char level[sizeof g_stEngineStructure.szLevelName];
} oso_lum_audio;

/* A later valid display cannot certify a coalesced award's own WORLD. */
static int oso_lum_reward_complete(unsigned long at)
{
    extern const char *oso_lum_reward_line(unsigned long);
    static OsoEntity rows[OSO_ENTITY_CAP];
    long hp[2],n,partial;
    unsigned long stamp;
    return oso_decode_world(oso_lum_reward_line(at),rows,hp,&stamp,&n,&partial) &&
           !partial && stamp==at;
}

/* Guest presentation only. The PC I2 yellow path is the same on singles
 * and fives. Resolve the relocated local material, never a packet pointer.
 * The native interpreter and the award remain exclusively on the host. */
#include "AI/AI_Struc.h"
#include "AI/EnumType.h"
#include "GMT/GmtFunct.h"
#include "AGO/AGO_pub.h"

static void *oso_lum_fx_material(tdstEngineObject *obj,unsigned basic)
{
    AI_tdstMind *mind;
    AI_tdstScriptAI *script;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *n;
    unsigned at=basic ? 20u : 45u;
    unsigned depth=basic ? 3u : 4u;
    if (!obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || !mind->p_stAIModel ||
        !(script=mind->p_stAIModel->p_stScriptAIIntell) ||
        script->ulNbComport!=(basic ? 2u : 6u) || !(table=script->p_stComport) ||
        table[1].ucNbRules!=1 || table[1].p_stSchedule || !table[1].p_stRules ||
        !(n=table[1].p_stRules->p_stNodeInterpret)) return NULL;
    for (unsigned i=0;i<=at+10;++i)
        if (!n[i].ucDepth || n[i].eType==E_ti_EndTree) return NULL;
    n+=at;
    if (n[-10].eType!=E_ti_DsgVarRef || n[-10].uParam.ulValue!=0 ||
        n[-9].eType!=E_ti_Constant || n[-9].uParam.ulValue!=1 ||
        n[-4].eType!=E_ti_DsgVarRef || n[-4].uParam.ulValue!=9 ||
        n[-2].eType!=E_ti_Procedure || n[-2].uId.eProcedureId!=eProc_SendSoundRequest ||
        n[-1].eType!=E_ti_SoundEventRef ||
        n->ucDepth!=depth || n->eType!=E_ti_Procedure || n->uId.eProcedureId!=eProc_LaunchAGO ||
        n[1].eType!=E_ti_Constant || n[1].uParam.ulValue!=9 ||
        n[2].eType!=E_ti_Field || n[2].uId.eFieldId!=eField_Position ||
        n[3].eType!=E_ti_Vector ||
        n[4].eType!=E_ti_Real || n[4].uParam.xValue!=0.2f ||
        n[5].eType!=E_ti_Real || n[5].uParam.xValue!=5.f ||
        n[6].eType!=E_ti_Real || n[6].uParam.xValue!=0.f ||
        n[7].eType!=E_ti_GameMaterialRef || !n[7].uParam.hGameMaterial ||
        n[7].uParam.hGameMaterial==GMT_C_ulInvalidHandle ||
        n[8].eType!=E_ti_Real || n[8].uParam.xValue!=1.f ||
        n[9].eType!=E_ti_KeyWord || n[9].uParam.ulValue!=0 ||
        n[10].eType!=E_ti_DsgVarRef || n[10].uParam.ulValue!=4) return NULL;
    return GMT_fn_hGetVisualMaterial(n[7].uParam.hGameMaterial);
}

/* P557: presentation lookup only, on the guest engine thread after a
 * confirmed current-visit drop. The result is borrowed for this call.
 * The native allocator selects this template by model, before cloning. */
static void *oso_cage_lum_fx_material(unsigned cage_id,unsigned key,unsigned weight)
{
    const char *level=g_stEngineStructure.szLevelName;
    const OsoCageLumProfile *p=oso_cage_lum_source(level,key);
    ALW_tdxHandleToModelList node,prev=NULL,found=NULL;
    tdstEngineObject *obj;
    MS_tdxHandleToStandardGame st;
    long count;
    char family[16],model[16];
    int seat=oso_seat();
    if (seat<1 || seat>4 || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !p || p->id!=cage_id || weight!=(p->count>=5 ? 5u : 1u) ||
        !oso_cage_lum_level(level,oso_level())) return NULL;

    /* PC GPT: five Fix models plus 2..14 local models on these maps.
     * Reject even a second matching entry with a missing object. */
    count=g_stAlways.ALW_h_LstAlwaysModel.lNumberOfElementsDyn;
    if (count<7 || count>19) return NULL;
    node=g_stAlways.ALW_h_LstAlwaysModel.hFirstElementDyn;
    for (long i=0;i<count;++i) {
        if (!node || node->hFatherDyn!=&g_stAlways.ALW_h_LstAlwaysModel ||
            node->hPrevBrotherDyn!=prev) return NULL;
        if ((unsigned)node->otObjectModelType==p->child_model) {
            if (found) return NULL;
            found=node;
        }
        prev=node;
        node=node->hNextBrotherDyn;
    }
    if (node || prev!=g_stAlways.ALW_h_LstAlwaysModel.hLastElementDyn ||
        !found || !(obj=found->p_stAlwaysObject) || !(st=obj->h_StandardGame) ||
        st->h_SuperObject || st->otObjectFamilyType!=9 ||
        (unsigned)st->otObjectModelType!=p->child_model ||
        (unsigned)st->otObjectPersonalType!=p->child_model ||
        st->eInitFlagWhenDeadOrTaken!=0 ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Always)
        return NULL;
    oso_type_label(family,st->otObjectFamilyType,0);
    oso_type_label(model,st->otObjectModelType,1);
    if (strcmp(family,"Lums") || strcmp(model,"Alw_Lums_Model")) return NULL;
    return oso_lum_fx_material(obj,0); /* P549: Alw I2 rule 1, nodes 45/52 */
}

/* WORLD may already have retired the guest copy before CELLS confirms
 * the award. Read both fixed roots. A generated child has no WORLD row;
 * neither its parent nor another occupant of its slot supplies a position. */
static void oso_lum_fx_present(const char *line,unsigned long tick,uint32_t *fresh,const uint32_t *cells)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    long hp[2],count,partial;
    unsigned long stamp;
    if (!oso_decode_world(line,rows,hp,&stamp,&count,&partial) ||
        partial || stamp!=tick) return;
    for (int root=0;root<2;++root) {
        if (!roots[root]) continue;
        for (HIE_tdstSuperObject *so=roots[root]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            OsoLumEvidence lum;
            tdstEngineObject *obj;
            unsigned weight;
            if (!st || st->otObjectFamilyType!=9 || st->h_SuperObject!=so ||
                so->hFatherDyn!=roots[root] || so->hFirstElementDyn ||
                (st->ucMiscFlags&GAM_C_Always) || oso_has_script_action(st) ||
                !(weight=oso_lum_weight_for(so,&lum)) ||
                !oso_owned_key(fresh,lum.key,weight) || !oso_owned_key(cells,lum.key,weight) ||
                !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=st ||
                !obj->h_3dData) continue;
            for (long i=0;i<count;++i) {
                const OsoEntity *e=rows+i;
                MTH3D_tdstVector pos,dir;
                void *material;
                if (e->id!=(long)lum.id || e->interaction || e->cast_pose ||
                    (e->flags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_DesactivateAtAll ||
                    strcmp(e->family,"Lums") ||
                    strcmp(e->model,lum.basic ? "CHR_lums_basic" : "Alw_Lums_Model")) continue;
                /* One bit consumed here suppresses the entire bundle. */
                fresh[(lum.key-1u)/32u]&=~oso_lum_mask(lum.key,1);
                material=oso_lum_fx_material(obj,lum.basic);
                if (!material) break;
                pos=e->pos;
                MTH3D_M_vSetVectorElements(&dir,0.2f,5.f,0.f);
                AGO_vAddParticle(9,&pos,&dir,material,1.f);
                break;
            }
        }
    }
}

extern const char *oso_lum_reward_line(unsigned long);

#ifdef OSO_CONTACT_GUEST
static void oso_drop_present(const char *level,unsigned long at,unsigned long through,
                             uint32_t *fresh,const uint32_t *cells)
{
    extern unsigned oso_drop_take(unsigned long,unsigned long,uint32_t [10][5]);
    uint32_t item[10][5];
    const OsoCageLumProfile *source[10];
    unsigned count=oso_drop_take(at,through,item);
    /* Reject the whole optional batch before requesting any particles.
     * The relay may omit a child, but cannot add unrelated positions. */
    for (unsigned i=0;i<count;++i) {
        unsigned key=item[i][0],weight=item[i][1];
        const OsoCageLumProfile *p=oso_cage_lum_source(level,key);
        if (!p || weight!=(p->count>=5 ? 5u : 1u) ||
            !oso_owned_key(fresh,key,weight) || !oso_owned_key(cells,key,weight)) return;
        source[i]=p;
        /* Check the previous rescue and its continuity up to display.
         * P551 already cancels any intervening Yellow rollback. */
        for (unsigned long t=at-1ul;;++t) {
            unsigned contacts,ordinal;
            int yellow;
            const uint32_t *bits=oso_lum_pair(t,through,&contacts,&ordinal,&yellow);
            if (!bits || !oso_owned_key(bits,p->rescue,1)) return;
            if (t==through) break;
        }
    }
    for (unsigned i=0;i<count;++i) {
        unsigned key=item[i][0],weight=item[i][1];
        MTH3D_tdstVector pos,dir;
        void *material;
        fresh[(key-1u)/32u]&=~oso_lum_mask(key,1);
        material=oso_cage_lum_fx_material(source[i]->id,key,weight);
        if (!material) continue;
        memcpy(&pos.xX,&item[i][2],sizeof(float));
        memcpy(&pos.xY,&item[i][3],sizeof(float));
        memcpy(&pos.xZ,&item[i][4],sizeof(float));
        MTH3D_M_vSetVectorElements(&dir,0.2f,5.f,0.f);
        AGO_vAddParticle(9,&pos,&dir,material,1.f);
    }
}
#endif

static void oso_lum_consume(const char *level,unsigned long tick,const uint32_t *cells,
                            unsigned long epoch,int seat,int enabled)
{
    /* At most eight intervals fit the nine-row P486 ring. */
    struct { unsigned long tick; uint32_t fresh[45]; } pending[8];
    unsigned batches=0;
    OsoGuestSwitch prev=oso_lum_audio.stamp;
    unsigned long visit=oso_scene_visit();
    unsigned contacts,ordinal,next_contacts,next_ordinal,count=0;
    int yellow,next_yellow;
    const uint32_t *before,*now;
    int same=prev.epoch==epoch && prev.seat==seat && visit==oso_lum_audio.visit &&
        level && !_stricmp(oso_lum_audio.level,level);
    if (!same) {
        memset(&oso_lum_audio,0,sizeof oso_lum_audio);
        memcpy(oso_lum_audio.level,g_stEngineStructure.szLevelName,sizeof oso_lum_audio.level);
        oso_lum_audio.visit=visit;
    }
    /* A rejected application invalidates the displayed baseline. Never
     * defer a cue until a bank loads, a menu closes or an actor reappears. */
    if (!enabled || oso_lum_world.tick!=tick || oso_lum_world.epoch!=epoch ||
        oso_lum_world.seat!=seat || !(now=oso_lum_pair(tick,tick,&contacts,&ordinal,&yellow)) ||
        memcmp(now,cells,sizeof oso_lum_audio.seen) || contacts!=oso_credit.lums ||
        yellow!=oso_credit.yellow) {
        oso_lum_audio.stamp=(OsoGuestSwitch){0,epoch,seat};
        return;
    }
    if (same && prev.tick && tick<=prev.tick) return;
    oso_lum_audio.stamp=(OsoGuestSwitch){tick,epoch,seat};
    if (same && prev.tick && (before=oso_lum_pair(prev.tick,tick,&contacts,&ordinal,&yellow))) {
        for (unsigned long at=prev.tick;at<tick;++at) {
            now=oso_lum_pair(at+1ul,tick,&next_contacts,&next_ordinal,&next_yellow);
            if (!now) { count=0; break; }
            /* Pending cues must still be owned on the accepted display. */
            if (count) {
                if (next_yellow<yellow || next_contacts<contacts) count=0;
                for (unsigned j=0;j<45 && count;++j) {
                    /* Only compare Yellow keys 1..800 and 1201..1400. */
                    uint32_t mask=j<25 || (j>=38 && j<=42) ? UINT32_MAX :
                        j==37 ? 0xffff0000u : j==43 ? 0x00ffffffu : 0u;
                    if (before[j] & ~now[j] & mask) count=0;
                }
            }
            if (next_yellow>(yellow<0 ? 0 : yellow) && next_yellow<=127 &&
                next_contacts>contacts) {
                unsigned delta=(unsigned)(next_yellow-(yellow<0 ? 0 : yellow));
                if (((ordinal+delta)&255u)==next_ordinal &&
                    (at+1ul==tick || oso_lum_reward_complete(at+1ul))) {
                    unsigned accepted=oso_lum_edges(level,before,now,oso_lum_audio.seen,
                                                    next_contacts-contacts,delta);
                    if (!count) batches=0; /* Includes cancelled coalesced awards. */
                    if (accepted && batches<8) {
                        pending[batches].tick=at+1ul;
                        for (unsigned j=0;j<45;++j) pending[batches].fresh[j]=now[j]&~before[j];
                        ++batches;
                    }
                    count+=accepted;
                }
            }
            for (unsigned i=0;i<45;++i) oso_lum_audio.seen[i]|=now[i];
            before=now; contacts=next_contacts; ordinal=next_ordinal; yellow=next_yellow;
        }
    }
    for (unsigned i=0;i<45;++i) oso_lum_audio.seen[i]|=cells[i];
    if (count) for (unsigned j=0;j<batches;++j) {
#ifdef OSO_CONTACT_GUEST
        oso_drop_present(level,pending[j].tick,tick,pending[j].fresh,cells);
#endif
        oso_lum_fx_present(oso_lum_reward_line(pending[j].tick),pending[j].tick,pending[j].fresh,cells);
    }
    oso_lum_play(count); /* consume first, including muted/failed requests */
}
#endif
void oso_world_teardown(void)
{
#ifdef OSO_PLUM_RECOVERY_ENABLED
    oso_plum_recovery_clear();
#endif
#ifdef RAYMAN2_REGRESS
    oso_plum_key_forget(NULL);
    oso_cask_forget(NULL);
    oso_plum_mirror_reset();
    oso_bast10_forget(NULL);
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    { extern void oso_frh_reset(void); oso_frh_reset(); }
#endif
    oso_old_reset();
    oso_island_reset();
#endif
    oso_pool_teardown();
    oso_guardian_pending.frame.tick=0;
    oso_probe_tick = 0;
    memset(oso_cage_granted_at,0,sizeof oso_cage_granted_at);
    oso_gate_lum_at=0;
    oso_learn_speaker=0;
    oso_learn_generation=0;
    oso_shaft_clear();
    memset(oso_probe_ids,0,sizeof oso_probe_ids);
    memset(oso_dialogues,0,sizeof oso_dialogues);
    memset(&oso_carried,0,sizeof oso_carried);
    memset(oso_modules,0,sizeof oso_modules);
    oso_barrel_contact = (OsoBarrelContact){0};
    oso_barrel_owner = (OsoBarrelContact){0};
    oso_barrel_cycle = (OsoBarrelCycle){0};
    oso_barrel_returned = 0;
    oso_guest_switch = (OsoGuestSwitch){0};
    oso_teensie_owner=NULL;
    oso_teensie_stamp=(OsoGuestSwitch){0};
    oso_learn_cages=(OsoLearnCageSample){0};
    memset(&oso_cage_view,0,sizeof oso_cage_view);
    memset(&oso_cage_health,0,sizeof oso_cage_health);
#if defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
    memset(&oso_lum_audio,0,sizeof oso_lum_audio);
    oso_lum_world=(OsoGuestSwitch){0};
#endif
#ifdef RAYMAN2_REGRESS
    oso_cs_reset();
#endif
    oso_learn_switch.tag=0;
    memset(oso_script_actions,0,sizeof oso_script_actions);
    memset(&oso_credit,0,sizeof oso_credit);
    oso_credit.yellow = -1;
    oso_credit_level[0] = 0;
    oso_reset_awards();
}

/* Hierarchy nodes such as render transforms do not hold gameplay state. */
int oso_has_interaction(void *actor)
{
    HIE_tdstSuperObject *owner = actor, *child;
    unsigned seat = oso_interaction_seat(actor);
    /* The handoff check precedes the next actor script by one step. */
    if (seat && oso_module_item_at(&oso_modules[seat-1], GAM_g_ulEngineTrameNumber,
                                   oso_actor_generation(seat),1)) return 1;
    for (int i=0; i<4; ++i) if (oso_dialogues[i].owner == actor) return 1;
    for (child=owner->hFirstElementDyn; child; child=child->hNextBrotherDyn)
        if (child->hFatherDyn == owner && child->ulTypeOfLinkedObject == HIE_C_ulActor &&
            !HIE_fn_SO_bIsSuperimposed(child) && !CAM_fn_bSuperObjectIsACamera(child)) return 1;
    return 0;
}

void oso_forget_dialogue(void *actor)
{
    /* A reserved reconnect may reuse both the lease and the pool address. */
    if (oso_shaft_seat>1 && actor==oso_shaft_actor) oso_shaft_actor=NULL;
#ifdef RAYMAN2_REGRESS
    if (actor) oso_plum_key_forget(actor);
    if (actor) oso_cask_forget(actor);
    if (actor) oso_bast10_forget(actor);
#endif
    unsigned seat = oso_interaction_seat(actor);
    if (seat) oso_modules[seat-1] = (OsoModuleHold){0};
    if (seat && seat==oso_barrel_contact.seat) oso_barrel_contact = (OsoBarrelContact){0};
    /* A module copy does not make the barrel a child. Keep only the fixed
     * identity until its own update or the end of the frame. */
    if (seat && seat==oso_barrel_owner.seat) oso_barrel_owner.lease=0;
    for (int i=0; i<4; ++i)
        if (oso_dialogues[i].owner == actor) oso_dialogues[i].owner = NULL;
}

void oso_drop_interactions(void *actor)
{
    HIE_tdstSuperObject *owner = (HIE_tdstSuperObject *)actor, *child, *next;
    if (!owner) return;
    oso_forget_dialogue(actor);
    if (!gp_stDynamicWorld || oso_seat() || !getenv("OSO_DIR")) return;
    /* Mirror GameEng's child traversal. Reparenting changes the sibling
     * chain, so capture the next sibling before either native operation. */
    for (child=owner->hFirstElementDyn; child; child=next) {
        MS_tdxHandleToStandardGame s;
        MS_tdxHandleToDynam handle;
        DNM_tdstDynamics *dyn;
        next = child->hNextBrotherDyn;
        s = oso_std(child);
        if (child->hFatherDyn != owner || !oso_local_child(child,s) ||
            HIE_fn_SO_bIsSuperimposed(child) ||
            CAM_fn_bSuperObjectIsACamera(child)) continue;
        handle = M_GetMSHandle(child,Dynam);
        dyn = handle ? fn_p_stDynamGetDynamics(handle) : NULL;
        /* FreePlatformLink writes the optional complex dynamics block.
         * A plain hierarchy child has no platform handle to invalidate. */
        if (dyn && DNM_M_bDynamicsIsComplexSize(dyn) && MEC_fn_bIsBaseMechanic(dyn) &&
            DNM_M_hDynamicsGetPlatformSO(dyn) == owner) MEC_fn_vFreePlatformLink(dyn,child);
        if (child->hFatherDyn == owner)
            HIE_fn_vChangeFather(child,gp_stDynamicWorld,fn_ucStandardGameGetPlatFormType(s));
    }
}

static unsigned oso_interaction_seat(void *so)
{
    int i;
    if (so) for (i=1; i<=4; ++i)
        if (oso_player_actor(i)==so) return (unsigned)i;
    return 0;
}

static void oso_dispenser_log(const char *event,unsigned long id,unsigned long detail)
{
    const char *path=getenv("OSO_BARREL_RESET_LOG");
    FILE *out=path && *path ? fopen(path,"ab") : NULL;
    if (!out) return;
    fprintf(out,"%s %s %lu %lu %lu\n",event,g_stEngineStructure.szLevelName,
            (unsigned long)GAM_g_ulEngineTrameNumber,id,detail);
    fclose(out);
}

/* The campaign host observes successful changes on the target actor.
 * Forget only that barrel's prior use. Preserve its WORLD release history
 * for late joiners. No changes to native AI, activation or flight. */
static void oso_barrel_edge(void *actor,long id,int reflex,unsigned long from,unsigned long to)
{
    if (!oso_dispenser_id(id) || oso_local_puzzle(actor)!=OSO_PUZZLE_BARREL ||
        oso_std(actor)->otObjectPersonalType!=id-1 ||
        !oso_barrel_reset_edge(&oso_barrel_cycle,(unsigned long)id,GAM_g_ulEngineTrameNumber,
                               reflex,from,to)) return;
    if (oso_barrel_contact.id==(unsigned long)id) oso_barrel_contact=(OsoBarrelContact){0};
    if (oso_barrel_owner.id==(unsigned long)id) oso_barrel_owner=(OsoBarrelContact){0};
    for (unsigned i=0;i<4;i++)
        if (oso_modules[i].id==(unsigned long)id) oso_modules[i]=(OsoModuleHold){0};
    if (id==23) oso_barrel_returned=1;
    oso_dispenser_log("RESET",(unsigned long)id,from);
}

/* SetPersoAtModulePosition copies the hero channel transform without
 * changing the barrel's parent. Observe only a successful native copy. */
void oso_module_copy(void *child, void *owner)
{
#ifdef RAYMAN2_REGRESS
    oso_plum_key_copy(child,owner);
#endif
    HIE_tdstSuperObject *so = child;
    MS_tdxHandleToStandardGame s;
    char family[16], model[16];
    unsigned seat;
    unsigned long id;
    int main_actor,kind,action;
    if (oso_seat() || !getenv("OSO_DIR") || !so || so->hFatherDyn != gp_stDynamicWorld ||
        g_stEngineStructure.eEngineMode != E_EM_ModePlaying || !owner) return;
    seat=oso_interaction_seat(owner);
    main_actor=owner==g_stEngineStructure.g_hMainActor;
    if ((!seat && !main_actor) || !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2())) return;
    s = oso_std(so);
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (!oso_module_item(family,model)) return;
    id = (unsigned long)s->otObjectPersonalType + 1;
    /* Cask publishes only inside its verified native M3 turn. */
    if (oso_cask_id(g_stEngineStructure.szLevelName,id)) return;
    kind=oso_puzzle_kind(g_stEngineStructure.szLevelName,(long)id,family,model);
    if (id==33 && kind==OSO_PUZZLE_BARREL && oso_local_puzzle(so)!=kind) return;
    action=oso_module_copy_action(kind,seat,main_actor,oso_active_roster(),
                                  (unsigned)oso_dead_mask(),seat ? oso_actor_generation(seat) : 0);
    if (action==OSO_COPY_IGNORE) return;
    if (action==OSO_COPY_HOLD && kind==OSO_PUZZLE_BARREL) {
        if (!oso_barrel_copy_valid(&oso_barrel_cycle,&oso_barrel_contact,&oso_barrel_owner,
                id,GAM_g_ulEngineTrameNumber,seat,oso_actor_generation(seat),
                (unsigned)oso_dead_mask(),oso_barrel_returned)) {
            action=OSO_COPY_ABANDON;
            oso_dispenser_log("STALE",id,seat);
        } else if (oso_barrel_cycle.waiting) {
            oso_barrel_cycle.waiting=0;
            oso_dispenser_log("RETAKE",id,seat);
        }
        oso_barrel_contact=(OsoBarrelContact){0};
    }
    /* A rejected copy must also clear any earlier module tag this frame. */
    for (unsigned i=0;i<4;i++)
        if (oso_modules[i].id == id) oso_modules[i] = (OsoModuleHold){0};
    if (action==OSO_COPY_ABANDON) {
        /* Do not deactivate an actor in the middle of its matrix update.
         * A zero lease forces revalidation even if P1 joins this frame. */
        oso_barrel_owner=(OsoBarrelContact){GAM_g_ulEngineTrameNumber,seat ? seat : 1u,0,id};
        return;
    }
    oso_modules[seat-1] = (OsoModuleHold){GAM_g_ulEngineTrameNumber,id,oso_actor_generation(seat)};
    /* A short carry can begin and end between two complete WORLD frames. */
    oso_carry_status(&oso_carried,id,seat);
    if (kind==OSO_PUZZLE_BARREL)
        oso_barrel_owner = (OsoBarrelContact){GAM_g_ulEngineTrameNumber,seat,oso_modules[seat-1].lease,id};
}

/* Called after the engine has evaluated the link operands. Do not retain
 * pointers across frames or claim an item before the engine accepts it. */
int oso_interaction_link(void *caller, void *child, void *parent)
{
    HIE_tdstSuperObject *so = (HIE_tdstSuperObject *)child;
    unsigned live = 0, old, next;
    int i;
    if (!so || (!oso_seat() && !getenv("OSO_DIR")) ||
        g_stEngineStructure.eEngineMode != E_EM_ModePlaying) return 1;
    old = oso_interaction_seat(so->hFatherDyn);
    next = oso_interaction_seat(parent);
    if (!old && !next) return 1;
    if (oso_seat()) return !oso_local_child(so,oso_std(so));
    for (i=1; i<=4; ++i) {
        MS_tdxHandleToStandardGame s = oso_std((HIE_tdstSuperObject *)oso_player_actor(i));
        if (s && s->ucHitPoints && !(s->ucMiscFlags & GAM_C_DesactivateAtAll) &&
            !oso_shell_staged(oso_player_actor(i)) && !oso_ski_staged(oso_player_actor(i)) &&
            !oso_mine_staged(oso_player_actor(i)) && !oso_razor_recovery_staged(oso_player_actor(i)))
            live |= 1u << (i-1);
    }
    live &= ~(unsigned)oso_dead_mask();
    return oso_link_allowed(live, oso_interaction_seat(caller), old, next,
                            oso_interaction_seat(child));
}

/* Cached player references can bypass the MainActor keyword. Redirect only
 * a Lum's own HP operation against a player. Preserve the native amount. */
void *oso_lum_recipient(void *source, void *target)
{
    int i;
    if (!target || !source || source != oso_running_pickup ||
        oso_reaction_kind != 1 || !oso_pickup_owner) return target;
    for (i=1; i<=4; ++i) {
        HIE_tdstSuperObject *hero = (HIE_tdstSuperObject *)oso_player_actor(i);
        if (hero && HIE_fn_hGetSuperObjectObject(hero) == target)
            return HIE_fn_hGetSuperObjectObject(oso_pickup_owner);
    }
    if (g_stEngineStructure.g_hMainActor &&
        HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) == target)
        return HIE_fn_hGetSuperObjectObject(oso_pickup_owner);
    return target;
}

int oso_max_heal_allowed(void *target)
{
    tdstEngineObject *obj = (tdstEngineObject *)target;
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame s;
    char family[16];
    if (!obj) return 0;
    if (!oso_seat() || g_stEngineStructure.eEngineMode != E_EM_ModePlaying) return 1;
    s = obj->h_StandardGame;
    if (!s) return 0;
    so = (HIE_tdstSuperObject *)fn_h_StandardGameGetSuperObject(s);
    if (oso_interaction_seat(so) || so == g_stEngineStructure.g_hMainActor) return 0;
    oso_type_label(family,s->otObjectFamilyType,0);
    return !oso_replicated_family(family) && !oso_replicated_enemy(so);
}

/* Level-specific script bindings use the same normalized labels and
 * one-based ID as WORLD. Never infer a switch from a partial name. */
static int oso_interaction_record(void *actor, char record[256])
{
    HIE_tdstSuperObject *so = (HIE_tdstSuperObject *)actor;
    MS_tdxHandleToStandardGame s = oso_std(so);
    char family[16], model[16];
    int n;
    if (!s || s->otObjectPersonalType < 0 ||
        s->otObjectPersonalType >= C_AlwaysObjectType ||
        s->otObjectFamilyType < 0 || s->otObjectModelType < 0 ||
        (s->ucMiscFlags & GAM_C_Always) || oso_interaction_seat(so) ||
        so == g_stEngineStructure.g_hMainActor || HIE_fn_SO_bIsSuperimposed(so) ||
        CAM_fn_bSuperObjectIsACamera(so)) return 0;
    oso_type_label(family, s->otObjectFamilyType, 0);
    oso_type_label(model, s->otObjectModelType, 1);
    if (!strcmp(family,"_") || !strcmp(model,"_") || !strcmp(family,"World")) return 0;
    n = snprintf(record, 256, "%s:%ld:%s:%s", g_stEngineStructure.szLevelName,
                 (long)s->otObjectPersonalType + 1, family, model);
    return n > 0 && n < 256;
}

static int oso_barrel_candidate(long personal)
{
    if (personal==32) return !strcmp(g_stEngineStructure.szLevelName,"Water_10");
    return personal==20 || personal==22;
}

static int oso_barrel_rule(AI_tdstIntelligence *ai)
{
    AI_tdstScriptAI *table;
    AI_tdstComport *actions;
    unsigned long i;
    if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport>65535 || !(actions=(AI_tdstComport *)table->p_stComport)) return 0;
    for (i=0;i<table->ulNbComport;i++) if (ai->p_stCurrentComport==actions+i) return (int)i+1;
    return 0;
}

static int oso_barrel_phase(HIE_tdstSuperObject *so)
{
    char record[256];
    tdstEngineObject *obj;
    int rule,reflex;
    if (oso_seat() || !so || !oso_interaction_record(so,record)) return 0;
    if (!oso_fixed_barrel(record,oso_barrel_returned)) return 0;
    if (oso_std(so)->otObjectPersonalType==32 && oso_local_puzzle(so)!=OSO_PUZZLE_BARREL) return 0;
    obj = HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind) return 0;
    rule=oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence);
    reflex=oso_barrel_rule(obj->h_Brain->p_stMind->p_stReflex);
    /* A new ground search after recycling cannot inherit an old take. */
    if (rule==6 && reflex==5) oso_barrel_contact=(OsoBarrelContact){0};
    return oso_barrel_pose(rule,reflex);
}

/* Handle a lost carrier at the start of this barrel's own update. Removing
 * the clone earlier cannot detach a module copy. Falling through to the
 * literal main hero here would silently attach the abandoned barrel to P1. */
static int oso_barrel_return_abandoned(HIE_tdstSuperObject *so)
{
    unsigned seat=oso_barrel_owner.seat;
    MS_tdxHandleToStandardGame st, player;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    unsigned long id;
    int phase, live;
    if (!seat || seat>4 || oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !(st=oso_std(so)) || (unsigned long)st->otObjectPersonalType+1!=oso_barrel_owner.id ||
        (so->hFatherDyn!=gp_stDynamicWorld && so->hFatherDyn!=gp_stInactiveDynamicWorld) ||
        oso_local_puzzle(so)!=OSO_PUZZLE_BARREL) return 0;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_3dData || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind)) return 0;
    id=oso_barrel_owner.id;
    phase=oso_barrel_pose(oso_barrel_rule(mind->p_stIntelligence),oso_barrel_rule(mind->p_stReflex));
    if (phase!=4 || ((st->ucMiscFlags & 7u)!=6u && (st->ucMiscFlags & 7u)!=2u) ||
        (st->ulCustomBits & GAM_C_CustBitCollectable)) {
        oso_barrel_owner=(OsoBarrelContact){0};
        return 0;
    }
    player=oso_std(oso_player_actor(seat));
    live=player && player->ucHitPoints && (player->ucMiscFlags & GAM_C_Active) &&
         !(player->ucMiscFlags & GAM_C_DesactivateAtAll) && !(oso_dead_mask() & (1u<<(seat-1)));
    if (!oso_barrel_abandoned(&oso_barrel_owner,id,phase,0,oso_actor_generation(seat),live)) return 0;
    oso_barrel_owner=(OsoBarrelContact){0};
    oso_barrel_contact=(OsoBarrelContact){0};
    if (oso_modules[seat-1].id==id) oso_modules[seat-1]=(OsoModuleHold){0};
    /* Make release observable even when the previous held snapshot was
     * truncated. The generator alone decides when to reuse the fixed ID. */
    oso_carry_status(&oso_carried,id,seat);
    if (st->ucMiscFlags & GAM_C_Active) fn_vDesactiveAnObject(obj);
    else fn_vStandardGameSetIsActivable(st,0);
    oso_puzzle_log("ABANDON",GAM_g_ulEngineTrameNumber,(long)id,seat,st->ucMiscFlags);
    return 1;
}

static void oso_settle_barrel(void)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    unsigned seat=oso_barrel_owner.seat, pending=oso_barrel_contact.seat;
    MS_tdxHandleToStandardGame player;
    if ((!seat && !pending) || oso_seat() || !getenv("OSO_DIR")) return;
    /* A reserved reconnect can retain its generation. Invalidate the take
     * on the absent frame, even when the main hero template survives. */
    if (pending && !oso_barrel_pin(&oso_barrel_contact,GAM_g_ulEngineTrameNumber,
            oso_actor_generation(pending),oso_dead_mask(),oso_barrel_contact.id))
        oso_barrel_contact=(OsoBarrelContact){0};
    if (!seat || seat>4) return;
    /* A hit may zero HP after the module copy but before the death mask
     * changes. Sector culling alone does not start a return. */
    player=oso_std(oso_player_actor(seat));
    if (player && player->ucHitPoints &&
        !oso_barrel_needs_cleanup(&oso_barrel_owner,oso_actor_generation(seat),oso_dead_mask())) return;
    for (int i=0;i<2;++i) {
        if (!roots[i]) continue;
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (st && so->hFatherDyn==roots[i] && (unsigned long)st->otObjectPersonalType+1==oso_barrel_owner.id &&
                oso_barrel_return_abandoned(so)) return;
        }
    }
}

void oso_barrel_touch(void *caller,void *first,void *second)
{
    HIE_tdstSuperObject *hero,*so=caller;
    unsigned seat;
    if (!so || oso_seat() || !getenv("OSO_DIR") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    hero=first==caller ? second : second==caller ? first : NULL;
    if (!hero || !(seat=oso_interaction_seat(hero))) return;
    if (!oso_barrel_returned && seat==1 && hero==g_stEngineStructure.g_hMainActor &&
        !strcmp(g_stEngineStructure.szLevelName,"Cask_30") &&
        oso_local_puzzle(so)==OSO_PUZZLE_BARREL) {
        /* Opening 23 runs unscoped. Observe its real collision without
         * redirecting the literal hero or enabling remote selection. */
        tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
        AI_tdstMind *mind;
        if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
            oso_barrel_pose(oso_barrel_rule(mind->p_stIntelligence),
                            oso_barrel_rule(mind->p_stReflex))!=6) return;
    } else if (caller!=oso_running_pickup || hero!=oso_pickup_owner || oso_barrel_phase(caller)!=6) return;
    oso_barrel_contact = (OsoBarrelContact){GAM_g_ulEngineTrameNumber,seat,oso_actor_generation(seat),
                                           (unsigned long)oso_std(caller)->otObjectPersonalType+1};
}

static int oso_last_guide(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && st->otObjectPersonalType==62 && st->otObjectFamilyType==23 &&
        st->otObjectModelType==32 && so->hFatherDyn==gp_stDynamicWorld &&
        !(st->ucMiscFlags&GAM_C_Always) &&
        !_stricmp(g_stEngineStructure.szLevelName,"Learn_10");
}

static void oso_guest_guide_launch(HIE_tdstSuperObject *so,unsigned slot)
{
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    unsigned char *field[3];
    float data[3][3];
    int i;
    if (slot<2 || !oso_last_guide(so) || !oso_learn_generation) return;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        !model->p_stDsgVarInfo || model->ucNbDsgVar<=26 ||
        model->ulSize<sizeof data[0] || model->ulSize>65536) return;
    /* Learn_10 guide 63 only. Vectors 24, 25 and 26 are flight position,
       destination and velocity. Reject a different layout or phase. */
    for (i=0;i<3;i++) {
        AI_tdstDsgVarInfo *v=&model->p_stDsgVarInfo[24+i];
        if (v->eDsgVarTypeId!=eDsgVarType_Vector ||
            v->ulOffsetInDsgMem>model->ulSize-sizeof data[0]) return;
        field[i]=(unsigned char *)mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem;
        if (i && field[i]<field[i-1]+sizeof data[0]) return;
        memcpy(data[i],field[i],sizeof data[0]);
    }
    if (oso_guide_speed(slot,data[0],data[1],data[2]))
        memcpy(field[2],data[2],sizeof data[2]);
}

static int oso_learn_rule(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind) return 0;
    return oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence);
}

static int oso_wall_shaft(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    if (!st || st->otObjectModelType!=26 || !gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || (st->ucMiscFlags&GAM_C_Always)) return 0;
    return (st->otObjectPersonalType==44 && st->otObjectFamilyType==19 &&
            !_stricmp(g_stEngineStructure.szLevelName,"Learn_10")) ||
           (st->otObjectPersonalType==32 && st->otObjectFamilyType==22 &&
            !_stricmp(g_stEngineStructure.szLevelName,"Bast_22"));
}

/* PC EntreDeux: both behaviors keep their own activation rule. Match
 * the complete native trees, including relocated behavior references.
 * The controller alone assigns the hero's flag, direction and origin. */
typedef struct { unsigned char depth,type; unsigned short value; } OsoShaftNode;
static const OsoShaftNode oso_shaft_gate[]={
    {1,0,1},{2,11,0},{1,0,8},{2,0,0},{3,1,75},{4,12,28},{2,0,8},
    {3,4,325},{4,12,1},{2,0,9},{3,4,321},{4,12,1},{0,8,0}
};
static const OsoShaftNode oso_shaft_enter[]={
    {1,0,0},{2,1,10},{3,0,11},{3,12,1},{3,0,12},{1,0,8},
    {2,2,11},{3,2,12},{4,0,12},{4,11,61},{3,12,1},
    {2,2,11},{3,2,12},{4,0,12},{4,11,62},{3,3,163},
    {2,2,11},{3,2,15},{4,2,12},{5,0,12},{5,11,62},{3,12,0},
    {2,2,11},{3,2,12},{4,0,12},{4,11,62},{3,3,151},{4,2,12},{5,0,12},{5,11,62},
    {2,2,11},{3,2,12},{4,0,12},{4,11,64},{3,3,0},{2,4,69},{3,28,2},{0,8,0}
};
static const OsoShaftNode oso_shaft_exit[]={
    {1,0,0},{2,1,2},{3,1,10},{4,0,11},{4,12,1},{4,0,12},{1,0,8},
    {2,2,11},{3,2,12},{4,0,12},{4,11,61},{3,12,0},{2,4,69},{3,28,1},{0,8,0}
};

static int oso_shaft_tree(AI_tdstNodeInterpret *n,const OsoShaftNode *spec,AI_tdstComport *c)
{
    if (!n) return 0;
    for (;;++spec,++n) {
        if (n->ucDepth!=spec->depth || n->eType!=spec->type) return 0;
        if (!spec->depth) return 1;
        if (spec->type==28) {
            if (n->uParam.pComport!=c+(spec->value-1)) return 0;
        } else if (n->uParam.lValue!=spec->value) return 0;
    }
}

static AI_tdstIntelligence *oso_shaft_script(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    if (!st || (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_scene_active() ||
        !obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=2 ||
        !(c=table->p_stComport) || ai->p_stCurrentSchedule ||
        (ai->p_stCurrentComport!=c && ai->p_stCurrentComport!=c+1)) return NULL;
    for (int i=0;i<2;++i) {
        if (c[i].p_stSchedule || c[i].ucNbRules!=2 || !c[i].p_stRules ||
            !oso_shaft_tree(c[i].p_stRules[0].p_stNodeInterpret,oso_shaft_gate,c) ||
            !oso_shaft_tree(c[i].p_stRules[1].p_stNodeInterpret,
                            i ? oso_shaft_exit : oso_shaft_enter,c)) return NULL;
    }
    return ai;
}

static int oso_shaft_same(void)
{
    return oso_shaft_actor && oso_shaft_generation &&
        oso_player_actor(oso_shaft_seat)==oso_shaft_actor &&
        oso_actor_generation(oso_shaft_seat)==oso_shaft_generation;
}

extern ACP_tdxBool __cdecl fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(
    HIE_tdstSuperObject *,unsigned char,unsigned char,HIE_tdstSuperObject *);

static int oso_shaft_select(HIE_tdstSuperObject *so,HIE_tdstSuperObject *heroes[4],
                            unsigned eligible,const double d[4],int rule)
{
    unsigned contacts=0;
    int i;
    if (!oso_shaft_script(so)) return 0;
    if (rule==1) {
        for (i=0;i<4;i++) if ((eligible&(1u<<i)) && d[i]>=0. &&
            fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(so,0,1,heroes[i]))
            contacts|=1u<<i;
    }
    return oso_shaft_choice(eligible,contacts,d,rule,oso_shaft_seat,oso_shaft_same());
}

void *oso_barrel_target(void *caller,void *target)
{
    HIE_tdstSuperObject *main = g_stEngineStructure.g_hMainActor;
    if (!caller || caller!=oso_running_pickup || !target || !main || !oso_pickup_owner ||
        target!=HIE_fn_hGetSuperObjectObject(main)) return target;
    /* This guide reads a fixed PersoRef for both proximity and ground
       contact. Resolve it only inside this actor's host reaction. */
    if (!(oso_reaction_kind==3 && oso_last_guide(caller)) && !oso_barrel_phase(caller)) return target;
    return HIE_fn_hGetSuperObjectObject(oso_pickup_owner);
}

static int oso_barrel_slot(HIE_tdstSuperObject *so, int fallback)
{
    int phase = oso_barrel_phase(so);
    unsigned seat = oso_barrel_contact.seat;
    unsigned long id;
    if (!phase) return fallback;
    id=(unsigned long)oso_std(so)->otObjectPersonalType+1;
    if (phase==4) {
        if (oso_barrel_owner.id==id && oso_barrel_owner.seat && oso_barrel_owner.lease &&
            oso_barrel_owner.lease==oso_actor_generation(oso_barrel_owner.seat) &&
            !(oso_dead_mask() & (1u<<(oso_barrel_owner.seat-1)))) return (int)oso_barrel_owner.seat;
        for (seat=1;seat<=4;++seat) {
            if (oso_player_actor(seat) && !(oso_dead_mask() & (1u<<(seat-1))) &&
                oso_barrel_held(&oso_modules[seat-1],id,GAM_g_ulEngineTrameNumber,
                                 oso_actor_generation(seat))) return (int)seat;
        }
        /* R6 may already have switched to I4/R2 on the first module
         * turn. Only the actual contacting seat may bridge that gap. */
        seat=oso_barrel_contact.seat;
        if (id==33 && !oso_barrel_owner.id && seat && oso_player_actor(seat))
            return (int)oso_barrel_pin(&oso_barrel_contact,GAM_g_ulEngineTrameNumber,
                                        oso_actor_generation(seat),oso_dead_mask(),id);
        return 0;
    }
    if (seat && oso_player_actor(seat) && oso_barrel_pin(&oso_barrel_contact,
            GAM_g_ulEngineTrameNumber,oso_actor_generation(seat),oso_dead_mask(),id)) return (int)seat;
    return fallback;
}

/* Only a locally configured native Boolean is eligible. A packet never
 * supplies a script index or a memory offset. */
static unsigned char *oso_flag_address(HIE_tdstSuperObject *so, const char *setting,
                                       unsigned *matched)
{
    const char *list = getenv(setting);
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned char *address;
    char record[256];
    int index, button=!strcmp(setting,"OSO_SWITCHES");
    int learn=button && oso_learn_pair_id(oso_std(so))==32;
#ifdef RAYMAN2_REGRESS
    if (oso_cs_role(oso_std(so))>=0 || oso_carmen_id(oso_std(so))) return NULL;
    if (oso_chase_id(oso_std(so))) return NULL;
#endif
    if (!list || !*list) {
        MS_tdxHandleToStandardGame s;
        if (!button || !(s=oso_std(so)) || (!learn && s->otObjectPersonalType!=27)) return NULL;
    }
    if (!oso_interaction_record(so,record)) return NULL;
    index = button ? oso_switch_index(list,record) : oso_binding_index(list,record);
    if (learn) {
        if (strcmp(record,"Learn_30:32:interrupteur:OLD_interrupteu") ||
            (list && strstr(list,record) && index!=6)) return NULL;
        index=6;
    }
    if (index < 0) return NULL;
#ifdef RAYMAN2_REGRESS
    if (oso_bast10_id(so) || oso_island_id(so)) return NULL;
#endif
    obj = HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        !model->p_stDsgVarInfo || model->ulSize > 65536 || index >= model->ucNbDsgVar)
        return NULL;
    v = &model->p_stDsgVarInfo[index];
    if (learn && (model->ucNbDsgVar!=7 || model->ulSize!=22 ||
                  v->ulOffsetInDsgMem!=20 || v->eSaveType)) return NULL;
    if (v->eDsgVarTypeId != eDsgVarType_Boolean || v->ulOffsetInDsgMem >= model->ulSize)
        return NULL;
    address = (unsigned char *)mem->p_cDsgMemBuffer + v->ulOffsetInDsgMem;
    if (*address > 1) return NULL;
    if (matched) *matched = (unsigned)index;
    return address;
}

static int oso_script_flag(HIE_tdstSuperObject *so,const char *setting)
{
    unsigned char *p = oso_flag_address(so,setting,NULL);
    return p ? (int)*p : -1;
}

int oso_cp_switch_bound(void *actor)
{
    /* Learn_30 persists through World[42] alone, never a local switch tag. */
    return oso_learn_pair_id(oso_std(actor))!=32 && oso_flag_address(actor,"OSO_SWITCHES",NULL) != NULL;
}

int oso_cp_switch_allowed(void *actor, unsigned index)
{
    unsigned found = 0;
    return oso_learn_pair_id(oso_std(actor))!=32 &&
           oso_flag_address(actor,"OSO_SWITCHES",&found) != NULL && index == found;
}

/* The native switch sets Boolean 6 and AIUser1 together. The door and
 * the fan controller poll AIUser1 directly. Leave every other flag and
 * the decision to change rules to their own scripts. */
static int oso_linked_button(void *actor,unsigned index)
{
    char record[256];
    return index==6 && oso_interaction_record(actor,record) && oso_switch_linked(record,index);
}

extern const char *oso_world_line(void);

/* Receipt can precede this step's native script and placement follows it.
 * A fresh, fully validated pair may confirm an already applied positive
 * signal from this same visit. Never set a bit or run placement here. */
static int oso_guest_signal_frame(unsigned long tick,unsigned long epoch,int seat)
{
    static OsoEntity pending[OSO_ENTITY_CAP];
    long hp[2],count,partial;
    unsigned long stamp;
    if (!oso_guest_poll_frame(oso_guest_switch,oso_guest_switch.tick,epoch,seat,oso_level()) ||
        tick<oso_guest_switch.tick) return 0;
    if (tick==oso_guest_switch.tick) return 1;
    if (!oso_decode_world(oso_world_line(),pending,hp,&stamp,&count,&partial) ||
        stamp!=tick || partial) return 0;
    for (int i=0;i<count;i++) {
        const OsoEntity *e=pending+i;
        if (e->id==28) return !(e->flags&GAM_C_Always) && e->interaction==3 &&
            oso_dormant_switch(oso_level(),e->id,e->family,e->model,e->flags,e->interaction);
    }
    return 0;
}

/* Visible scripts can read a stale AIUser1 before the next WORLD
 * application. Check the actual target and behavior just as we do for
 * off-camera polling. A denied read leaves the engine's bit intact. */
int oso_guest_switch_stale(void *caller,void *target,unsigned long mask)
{
    HIE_tdstSuperObject *so=caller;
    MS_tdxHandleToStandardGame st;
    unsigned long tick,epoch;
    unsigned index=0;
    unsigned char *button;
    int seat,rule,poll,current,blocked;
    char record[256];
    static int checked;
    static FILE *audit;
#if defined(OSO_CONTACT_GUEST) && defined(OSO_BAST_PLAYBACK) && OSO_BAST_PLAYBACK == 1
    if (mask==GAM_C_CustBitAIUser1) {
        extern int oso_bast_stale(void *,void *);
        if (oso_bast_stale(caller,target)) return 1;
    }
#endif
    if (mask!=GAM_C_CustBitAIUser1 || !(seat=oso_seat()) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20") ||
        !(st=oso_std(so)) || (st->otObjectPersonalType!=18 && st->otObjectPersonalType!=19) ||
        so->hFatherDyn!=gp_stDynamicWorld || (st->ucMiscFlags & 7u)!=6u ||
        !oso_interaction_record(so,record) || !oso_linked_button(target,6)) return 0;
    rule=oso_learn_rule(so);
    poll=oso_puzzle_poll(record,rule,seat);
    if (poll!=OSO_POLL_DOOR && poll!=OSO_POLL_ACTIVATOR) return 0;
    tick=oso_snapshot_tick();
    epoch=oso_snapshot_epoch();
    current=oso_guest_signal_frame(tick,epoch,seat) &&
            (oso_std(target)->ucMiscFlags & 3u)==2u;
    button=oso_flag_address(target,"OSO_SWITCHES",&index);
    blocked=oso_guest_switch_blocked(poll,current,button ? *button : -1,index);
    if (!checked) {
        const char *path=getenv("OSO_SWITCH_RULE_LOG");
        char name[4096];
        if (path && *path && strlen(path)<sizeof name-12) {
            snprintf(name,sizeof name,"%s.reads.log",path);
            audit=fopen(name,"ab");
        }
        checked=1;
    }
    if (audit) {
        fprintf(audit,"SWITCH_READ Morb_20 %lu %lu %d %lu %ld %d 28 %u %d %d %d %lu\n",
                tick,(unsigned long)GAM_g_ulEngineTrameNumber,seat,epoch,
                (long)st->otObjectPersonalType+1,rule,index,button ? *button : -1,current,!blocked,
                oso_guest_switch.tick);
        fflush(audit);
    }
    return blocked;
}

static void oso_sync_aiuser1(void *actor,int value)
{
    MS_tdxHandleToStandardGame s=oso_std(actor);
    unsigned long flags=fn_ulStandardGameGetCustomBits(s);
    unsigned long next=oso_switch_signal(value,flags,GAM_C_CustBitAIUser1);
    if (next!=flags) fn_vStandardGameSetCustomBits(s,next);
}

static void oso_sync_switch_signal(void *actor,unsigned index,int value)
{
    if (oso_linked_button(actor,index)) oso_sync_aiuser1(actor,value);
}

void oso_cp_switch_restored(void *actor,unsigned index)
{
    unsigned found=0;
    unsigned char *button=oso_flag_address(actor,"OSO_SWITCHES",&found);
    if (!oso_seat() && button && found==index) oso_sync_switch_signal(actor,index,*button);
}

int oso_world_interaction(void *actor, unsigned carrier)
{
    MS_tdxHandleToStandardGame s = oso_std(actor);
    unsigned released, index=0;
    unsigned char *button=oso_flag_address(actor,"OSO_SWITCHES",&index);
    int state=button ? (int)*button : -1;
    if (button && oso_linked_button(actor,index))
        state=oso_switch_report(state,fn_ulStandardGameGetCustomBits(s),GAM_C_CustBitAIUser1);
    if (!carrier && s && (s->ucMiscFlags & GAM_C_Active) && !(s->ucMiscFlags & GAM_C_DesactivateAtAll)) {
        for (int i=0;i<4;i++) {
            if (oso_modules[i].id != (unsigned long)s->otObjectPersonalType+1) continue;
            if (!(oso_dead_mask() & (1u << i)) &&
                oso_module_item_at(&oso_modules[i],GAM_g_ulEngineTrameNumber,
                                   oso_actor_generation(i+1),0)) carrier = (unsigned)i+1;
        }
    }
    released = s ? oso_carry_status(&oso_carried,s->otObjectPersonalType+1,carrier) : 0;
    /* Standalone hosts have no campaign edge dispatcher. Preserve their
     * existing opening guard. A campaign release alone never rearms it. */
    if (released && oso_cask_id(g_stEngineStructure.szLevelName,s->otObjectPersonalType+1)) {
        const char *campaign=getenv("OSO_CAMPAIGN");
        if (s->otObjectPersonalType==22 && (!campaign || strcmp(campaign,"1"))) oso_barrel_returned=1;
        if (oso_local_puzzle(actor)==OSO_PUZZLE_BARREL) return (int)released;
    }
    /* #33's platform activation must not mask a confirmed release on
     * storage, reuse or flight. Keep pre-pickup script actions intact. */
    if (!carrier && oso_has_script_action(s) &&
        !(released && s->otObjectPersonalType==32 && oso_local_puzzle(actor)==OSO_PUZZLE_BARREL))
        released = OSO_SCRIPT_ACTION;
    return (int)released | oso_interaction_bits(state,oso_script_flag(actor,"OSO_DIALOGUES"),carrier);
}

static void oso_apply_button(void *actor,unsigned char *button,unsigned index,unsigned value,int signal)
{
    static FILE *audit;
    static int checked;
    unsigned before=*button;
    *button=(unsigned char)value;
    if (signal>=0) oso_sync_aiuser1(actor,signal);
#ifdef OSO_OLD_PLATES
    if (signal>=0 && index==6) oso_old_linked(actor,(int)value);
#endif
    if (!checked) {
        const char *path=getenv("OSO_SWITCH_APPLY_LOG");
        if (path && *path) audit=fopen(path,"ab");
        checked=1;
    }
    if (audit) {
        MS_tdxHandleToStandardGame s=oso_std(actor);
        fprintf(audit,"SWITCH_APPLY %s %lu %d %ld %u %u %u %u\n",g_stEngineStructure.szLevelName,
                oso_snapshot_tick(),oso_seat(),(long)s->otObjectPersonalType+1,
                index,value,before,(unsigned)*button);
        fflush(audit);
    }
}

void oso_apply_interaction(void *actor, unsigned bits)
{
    unsigned char *button, *dialogue;
    unsigned index=0;
    if (!oso_seat() || !oso_interaction_valid(bits) || oso_learn_pair_id(oso_std(actor))) return;
    button = (bits & 1u) ? oso_flag_address(actor,"OSO_SWITCHES",&index) : NULL;
    dialogue = (bits & 4u) ? oso_flag_address(actor,"OSO_DIALOGUES",NULL) : NULL;
    if ((bits & 1u && !button) || (bits & 4u && !dialogue) ||
        (button && button == dialogue)) return;
    if (button) {
        int linked=oso_linked_button(actor,index);
        unsigned value=(bits >> 1) & 1u;
        oso_apply_button(actor,button,index,value,linked ? (int)value : -1);
        if (value && linked)
            oso_guest_switch=(OsoGuestSwitch){oso_snapshot_tick(),oso_snapshot_epoch(),oso_seat()};
    }
    if (dialogue) *dialogue = (unsigned char)((bits >> 3) & 1u);
}

/* Retail Learn_30: grille DSG 0 is its one-based World key, DSG 1 is
 * the switch SO. Compare the reference with the actual fixed child; never
 * dereference a script-supplied pointer or retain it between frames. */
enum { OSO_LEARN_GATE_KEY=956 };
static unsigned char *oso_learn_gate_pair(HIE_tdstSuperObject **gate,HIE_tdstSuperObject **button)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*so,*link;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned key;
    char record[256];
    *gate=*button=NULL;
    for (int i=0;i<2;++i) {
        if (!roots[i]) continue;
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            int id=oso_learn_pair_id(st);
            if (!id) continue;
            if (so->hFatherDyn!=roots[i] || (st->ucMiscFlags&7u)!=(i ? 2u : 6u) ||
                (id==31 ? *gate : *button)) return NULL;
            if (id==31) *gate=so;
            else *button=so;
        }
    }
    if (!*gate || !*button || !oso_interaction_record(*gate,record) ||
        strcmp(record,"Learn_30:31:Cage:SUN_Grille_Cage")) return NULL;
    obj=HIE_fn_hGetSuperObjectObject(*gate);
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=8 || model->ulSize!=45 ||
        !(v=model->p_stDsgVarInfo) || v[0].eDsgVarTypeId!=eDsgVarType_Integer ||
        v[0].ulOffsetInDsgMem || v[0].eSaveType || v[1].eDsgVarTypeId!=eDsgVarType_Perso ||
        v[1].ulOffsetInDsgMem!=4 || v[1].eSaveType) return NULL;
    memcpy(&key,mem->p_cDsgMemBuffer,sizeof key);
    memcpy(&link,mem->p_cDsgMemBuffer+4,sizeof link);
    if (key!=OSO_LEARN_GATE_KEY || link!=*button) return NULL;
    return oso_flag_address(*button,"OSO_SWITCHES",NULL);
}

/* A native hit sets Boolean 6 and AIUser1 together. On reload the gate
 * and level initializer restore AIUser1 from key 956 WITHOUT setting 6.
 * Publish only an observed, coherent pair. The guest mirrors that exact
 * Boolean plus both signals after the registered CELLS write. Neither
 * switch state nor gate movement can set a World bit here. */
static unsigned oso_learn_gate_frame(unsigned long tick,int seat,unsigned tag,int open)
{
    HIE_tdstSuperObject *gate,*button;
    unsigned char *value;
    unsigned word;
    int gate_bit,switch_bit;
    const char *path;
    if (!tick || seat!=oso_seat() || !(value=oso_learn_gate_pair(&gate,&button))) return 0;
    if (seat) {
        if ((tag!=1 && tag!=3) || oso_learn_switch.frame.tick!=tick ||
            oso_learn_switch.frame.epoch!=oso_snapshot_epoch() ||
            oso_learn_switch.frame.seat!=seat) return 0;
        if (oso_learn_switch.active && gate->hFatherDyn==gp_stDynamicWorld) {
            tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(gate);
            POS_tdstCompletePosition *m=HIE_fn_hGetSuperObjectGlobalMatrix(gate);
            DNM_tdstDynamics *dyn;
            if (!m || !gp_stDynamicWorld->hGlobalMatrix || !HIE_fn_hGetSuperObjectMatrix(gate) ||
                fn_ucStandardGameGetPlatFormType(oso_std(gate))) return 0;
            dyn=obj->h_Dynam ? fn_p_stDynamGetDynamics(obj->h_Dynam) : NULL;
            POS_fn_vSetTranslationVector(m,&oso_learn_switch.pos);
            if (dyn) MEC_vImposeTranslation(dyn,&oso_learn_switch.pos);
            HIE_fn_vValidateGlobalMatrix(gate);
            HIE_fn_vComputeNewRelativeMatrix(gate);
        }
        oso_apply_button(button,value,6,tag>>1,open || tag==3);
        oso_sync_aiuser1(gate,open);
    } else {
        if (!oso_world_cell_value((OSO_LEARN_GATE_KEY-1)/32,&word)) return 0;
        open=!!(word & oso_lum_mask(OSO_LEARN_GATE_KEY,1));
    }
    gate_bit=!!(fn_ulStandardGameGetCustomBits(oso_std(gate))&GAM_C_CustBitAIUser1);
    switch_bit=!!(fn_ulStandardGameGetCustomBits(oso_std(button))&GAM_C_CustBitAIUser1);
    path=getenv("OSO_PUZZLE_LOG");
    if (path && *path && gate->hGlobalMatrix) {
        MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(gate));
        FILE *log=pos ? fopen(path,"ab") : NULL;
        if (log) {
            fprintf(log,"LEARN_GATE Learn_30 %lu %d %lu 31 %u %d %d %.9g %.9g %.9g 32 %u %u %d 956 %d\n",
                tick,seat,seat ? oso_snapshot_epoch() : 0ul,(unsigned)oso_std(gate)->ucMiscFlags,
                oso_learn_rule(gate),gate_bit,(double)pos->xX,(double)pos->xY,(double)pos->xZ,
                (unsigned)oso_std(button)->ucMiscFlags,(unsigned)*value,switch_bit,open);
            fclose(log);
        }
    }
    if (gate_bit!=open || switch_bit!=(*value || open)) return 0;
    return 1u | ((unsigned)*value<<1);
}

/* Return the real sector only while the matching fixed actor is still
 * running the final panel hit response in the active hierarchy. */
static HIE_tdstSuperObject *oso_panel_animation_sector(long id)
{
    HIE_tdstSuperObject *so,*sector=NULL;
    if (!gp_stDynamicWorld || !oso_machine_panel(id)) return NULL;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        tdstEngineObject *obj;
        if (!st || st->otObjectPersonalType!=id-1) continue;
        if (sector || so->hFatherDyn!=gp_stDynamicWorld || (st->ucMiscFlags & 7u)!=6u ||
            oso_local_puzzle(so)!=OSO_PUZZLE_PANEL || !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
            !obj->h_SectInfo || !obj->h_Brain || !obj->h_Brain->p_stMind ||
            oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence)!=3) return NULL;
        sector=fn_h_SectInfoGetCurrentSector(obj->h_SectInfo);
        if (!sector) return NULL;
    }
    return sector;
}

/* Handle a teammate completing a puzzle beyond the camera's active area.
 * Read the actual fixed actors in this visit, including the inactive root.
 * Start the controller while panels are still live, so it witnesses the
 * valid-to-retired changes even when the teammate initiating them leaves.
 * Neither a missing object nor sector culling counts as panel retirement.
 * No references are kept across unloading, checkpoint restores or reuse. */
static int oso_native_puzzle_due(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st=oso_std(actor);
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    char record[256];
    unsigned panels=0;
    int poll,guest=oso_seat();
#ifdef RAYMAN2_REGRESS
    if (oso_cs_due(actor)) return 1;
#endif
    if (!guest && oso_learn_pair_id(st)==31 && (st->ucMiscFlags&7u)==6u) {
        HIE_tdstSuperObject *gate,*button;
        int rule=oso_learn_rule(actor);
        unsigned char *value;
        unsigned word;
        if (rule!=1 && rule!=2 && rule!=4) return 0;
        value=oso_learn_gate_pair(&gate,&button);
        if (!value || gate!=actor) return 0;
        /* Let the native initializer, poll and travel run off camera.
         * A restore may need the initializer before there is a signal. */
        if (*value && (oso_std(button)->ulCustomBits&GAM_C_CustBitAIUser1)) return 1;
        return (rule==1 || (oso_std(button)->ulCustomBits&GAM_C_CustBitAIUser1)) &&
            oso_world_cell_value((OSO_LEARN_GATE_KEY-1)/32,&word) &&
            (word & oso_lum_mask(OSO_LEARN_GATE_KEY,1));
    }
    if (!st || (st->otObjectPersonalType!=14 && st->otObjectPersonalType!=18 &&
        st->otObjectPersonalType!=19 && st->otObjectPersonalType!=44 &&
        st->otObjectPersonalType!=47) || (st->ucMiscFlags & 7u)!=6u ||
        !oso_interaction_record(actor,record)) return 0;
    obj=HIE_fn_hGetSuperObjectObject(actor);
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind)) return 0;
    poll=oso_puzzle_poll(record,oso_barrel_rule(mind->p_stIntelligence),guest);
    if (!poll || (guest && !oso_guest_signal_frame(oso_snapshot_tick(),oso_snapshot_epoch(),guest)))
        return 0;
    for (int i=0;i<2;++i) {
        if (!roots[i]) continue;
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            st=oso_std(so);
            if (!st || so->hFatherDyn!=roots[i]) continue;
            if (poll==OSO_POLL_MACHINE) {
                long id=(long)st->otObjectPersonalType+1;
                int rule=0;
                unsigned bit=oso_machine_panel(id);
                if (!bit) continue;
                if ((panels & bit) || oso_local_puzzle(so)!=OSO_PUZZLE_PANEL) return 0;
                if (!i && (st->ucMiscFlags & 7u)==6u) {
                    obj=HIE_fn_hGetSuperObjectObject(so);
                    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind)) return 0;
                    rule=oso_barrel_rule(mind->p_stIntelligence);
                }
                if (!oso_panel_observable(id,st->ucMiscFlags,!i,rule)) return 0;
                panels |= bit;
            } else if (poll==OSO_POLL_LY && st->otObjectPersonalType==47 &&
                       (st->ucMiscFlags & 7u)==6u &&
                       oso_interaction_record(so,record) &&
                       !strcmp(record,"Bast_22:48:Gen_SDZ:SDZ_FX_Bast20")) {
                obj=HIE_fn_hGetSuperObjectObject(so);
                return obj && obj->h_Brain && (mind=obj->h_Brain->p_stMind) &&
                       oso_poll_confirmed(poll,0,oso_barrel_rule(mind->p_stIntelligence),
                                          !!(st->ulCustomBits & GAM_C_CustBitAIUser1),-1,0);
            } else if ((poll==OSO_POLL_DOOR || poll==OSO_POLL_FAN || poll==OSO_POLL_ACTIVATOR) &&
                       st->otObjectPersonalType==27 &&
                       (st->ucMiscFlags & 7u)==(i ? 2u : 6u) &&
                       oso_linked_button(so,6)) {
                unsigned index=0;
                unsigned char *button=oso_flag_address(so,"OSO_SWITCHES",&index);
                return button && oso_poll_confirmed(poll,0,0,!!(st->ulCustomBits & GAM_C_CustBitAIUser1),
                                                     *button,index);
            }
        }
    }
    return oso_poll_confirmed(poll,panels,0,0,-1,0);
}

/* Optional passive guest evidence, after remote placement and before camera
 * preview. Record the actual local P2 transform and local rule indices.
 * A missing sector is reported as unknown, never as proof of separation. */
static void oso_guest_rule_trace(int seat, void *views[4])
{
    static int checked;
    static FILE *audit;
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    HIE_tdstSuperObject *p2, *local, *a=NULL, *b=NULL;
    POS_tdstCompletePosition *m;
    MTH3D_tdstVector *pos;
    tdstEngineObject *obj;
    int rules[2]={0}, flags[2]={0}, found[2]={0};
    unsigned long tick,epoch;
    if (seat<3 || seat>4 || seat!=oso_seat()) return;
    if (!checked) {
        const char *path=getenv("OSO_SWITCH_RULE_LOG");
        if (path && *path) audit=fopen(path,"ab");
        checked=1;
    }
    if (!audit || strcmp(g_stEngineStructure.szLevelName,"Morb_20") ||
        !(tick=oso_snapshot_tick()) || !(epoch=oso_snapshot_epoch())) return;
    local=views[seat-1];
    p2=views[1];
    if (!local || !p2 || p2==local || p2!=oso_player_actor(2) || !oso_std(p2) ||
        !oso_std(local) || !(m=HIE_fn_hGetSuperObjectGlobalMatrix(p2)) ||
        !(pos=POS_fn_p_stGetTranslationVector(m))) return;
    obj=HIE_fn_hGetSuperObjectObject(p2);
    if (obj && obj->h_SectInfo) a=fn_h_SectInfoGetCurrentSector(obj->h_SectInfo);
    obj=HIE_fn_hGetSuperObjectObject(local);
    if (obj && obj->h_SectInfo) b=fn_h_SectInfoGetCurrentSector(obj->h_SectInfo);
    for (int pass=0;pass<2;pass++) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            char record[256];
            int index;
            if (!st || so->hFatherDyn!=roots[pass] ||
                (st->otObjectPersonalType!=14 && st->otObjectPersonalType!=18) ||
                !oso_interaction_record(so,record)) continue;
            index=st->otObjectPersonalType==14;
            if (strcmp(record,index ? "Morb_20:15:helice:OLD_helice" : "Morb_20:19:porte:OLD_porte")) continue;
            if (found[index]++) return;
            flags[index]=st->ucMiscFlags;
            obj=HIE_fn_hGetSuperObjectObject(so);
            if (obj && obj->h_Brain && obj->h_Brain->p_stMind)
                rules[index]=oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence);
        }
    }
    fprintf(audit,"SWITCH_RULE Morb_20 %lu %lu %d %lu %d %d %d %d %d %d %.9g %.9g %.9g\n",
        tick,(unsigned long)GAM_g_ulEngineTrameNumber,seat,epoch,
        oso_guest_poll_frame(oso_guest_switch,tick,epoch,seat,oso_level()),
        rules[0],flags[0],rules[1],flags[1],a && b ? (a!=b) : -1,
        (double)pos->xX,(double)pos->xY,(double)pos->xZ);
    fflush(audit);
}

int oso_bound_interaction(void *actor)
{
    char record[256];
    const char *list = getenv("OSO_INTERACTIONS");
    if (list && *list && oso_interaction_record(actor,record) &&
        oso_binding_matches(list,record)) return 1;
    return oso_script_flag(actor,"OSO_DIALOGUES") >= 0 ||
           oso_script_flag(actor,"OSO_SWITCHES") >= 0;
}

static int oso_dialogue_slot(HIE_tdstSuperObject *so, int active, int fallback)
{
    int i;
    const char *level = g_stEngineStructure.szLevelName;
    long id = (long)oso_std(so)->otObjectPersonalType+1;
    for (i=0;i<4;++i) {
        if (!oso_dialogues[i].owner || oso_dialogues[i].actor_id != id ||
            strncmp(level,oso_dialogues[i].level,sizeof oso_dialogues[i].level)) continue;
        if (active == 1 && oso_dialogues[i].owner == oso_player_actor(i+1) &&
            !(oso_dead_mask() & (1<<i))) {
            MS_tdxHandleToStandardGame s = oso_std(oso_dialogues[i].owner);
            if (s && s->ucHitPoints && !(s->ucMiscFlags & GAM_C_DesactivateAtAll)) return i+1;
        }
        oso_dialogues[i].owner = NULL;
    }
    return fallback;
}

static void oso_record_edge(HIE_tdstSuperObject *so,int seat,const char *label,int old,int now)
{
    const char *path = getenv("OSO_INTERACTION_LOG");
    char record[256];
    FILE *log;
    if (old < 0 || now < 0 || old == now || !path || !*path ||
        !oso_interaction_record(so,record)) return;
    log = fopen(path,"ab");
    if (!log) return;
    fprintf(log,"%s %lu %s %d %d\n",label,(unsigned long)GAM_g_ulEngineTrameNumber,
            record,seat,now);
    fclose(log);
}

/* Only the script of the current interaction sees the selected hero. Do not
 * swap the global player, camera or controls, even for an instant. */
HIE_tdstSuperObject *oso_pickup_target(HIE_tdstSuperObject *actor)
{
    if (actor && actor == oso_running_pickup && oso_pickup_owner) {
        ++oso_pickup_reads;
        return oso_pickup_owner;
    }
    return g_stEngineStructure.g_hMainActor;
}

static int oso_pickup_kind(HIE_tdstSuperObject *so)
{
    char family[16];
    MS_tdxHandleToStandardGame s = oso_std(so);
    if (!oso_local_child(so,s) || (s->ucMiscFlags & GAM_C_DesactivateAtAll) ||
        !(s->ucMiscFlags & GAM_C_Active) || s->otObjectFamilyType < 0 ||
        !so->hGlobalMatrix || HIE_fn_SO_bIsSuperimposed(so)) return 0;
    oso_type_label(family, s->otObjectFamilyType, 0);
    if (!strcmp(family, "Lums")) return 1;
    if (!strcmp(family, "Cage")) return 2;
#ifdef RAYMAN2_REGRESS
    if (oso_cs_hazard(so)) return 3;
#endif
    if (!oso_seat() && (oso_last_guide(so) || oso_wall_shaft(so))) return 3;
    if (s->otObjectPersonalType >= C_AlwaysObjectType)
        return oso_interaction_seat(so->hFatherDyn) ? 3 : 0;
    if (oso_barrel_candidate(s->otObjectPersonalType) && oso_barrel_phase(so)) return 3;
    if (!strcmp(family, "grille") || !strcmp(family, "bebe_globox") ||
        !strcmp(family, "ptizetre") || fn_ucStandardGameGetPlatFormType(s) ||
        oso_interaction_seat(so->hFatherDyn) ||
        oso_bound_interaction(so)) return 3;
    return 0;
}

/* Disposable calibration only. Use the same placement and sector checks
 * as a checkpoint, after the simulation step. Never move a Lum, set a
 * script variable or call an award routine from the probe. */
static void oso_probe_lum(void)
{
    const char *path = getenv("OSO_LUM_PROBE");
    const char *target = getenv("OSO_ITEM_PROBE");
    unsigned long frame = (unsigned long)GAM_g_ulEngineTrameNumber, id;
    HIE_tdstSuperObject *so, *hero;
    tdstEngineObject *obj;
    DNM_tdstDynamics *dyn;
    MS_tdxHandleToStandardGame s;
    MTH3D_tdstVector point;
    unsigned total, i, remaining;
    long world;
    FILE *log;
    if (!path || !*path || !getenv("R2_REGRESS_OUT") || !getenv("OSO_DIAG") ||
        !getenv("OSO_PICKUP_LOG") || !getenv("OSO_CREDIT_LOG") || !getenv("OSO_DIR") ||
        getenv("OSO_EXPECT_MAP") || getenv("OSO_PLAYERS") || oso_seat() ||
        g_stEngineStructure.eEngineMode != E_EM_ModePlaying || !gp_stDynamicWorld ||
        !SECT_hFatherSector || (oso_dead_mask() & 2) ||
        frame < 20 || frame < oso_probe_tick + 20) return;
    hero = (HIE_tdstSuperObject *)oso_player_actor(2);
    if (!hero || !hero->hGlobalMatrix || !hero->hLocalMatrix || hero->hFatherDyn != gp_stDynamicWorld ||
        !GAM_fn_hGetCurrentSector(hero) || !(s=oso_std(hero)) || !s->ucHitPoints) return;
    obj = HIE_fn_hGetSuperObjectObject(hero);
    if (!obj || !obj->h_Dynam || !(dyn=fn_p_stDynamGetDynamics(obj->h_Dynam))) return;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        if (target) {
            char record[256];
            if (oso_probe_tick || !oso_interaction_record(so,record) ||
                strcmp(record,target) || oso_pickup_kind(so) != 3) continue;
        } else if (oso_pickup_kind(so) != 1) continue;
        s = oso_std(so);
        if (!s || !oso_fixed_world_id(s->otObjectPersonalType,C_AlwaysObjectType,
                                      s->ucMiscFlags & GAM_C_Always)) continue;
        id = (unsigned long)s->otObjectPersonalType + 1;
        for (i=0;i<3 && oso_probe_ids[i] && oso_probe_ids[i]!=id;++i) {}
        if (i == 3 || oso_probe_ids[i]) continue;
        world=0;
        remaining=0;
        if (!target) {
            char model[16];
            int basic = getenv("OSO_LUM_BASIC") != NULL;
            if (s->otObjectModelType < 0) continue;
            oso_type_label(model,s->otObjectModelType,1);
            if (strcmp(model,basic ? "CHR_lums_basic" : "Alw_Lums_Model")) continue;
            remaining = oso_native_lum_count(so,&total,&world);
            if (!world) remaining=0;
            if (!basic && !remaining) continue;
        }
        point = *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
        if (target && getenv("OSO_ITEM_SIDE")) {
            point.xX += 1.35f;
            point.xZ -= 0.35f;
        } else if (target) point.xX += 0.6f;
        else point.xZ -= 1.65f;
        if (!oso_coord(point.xX) || !oso_coord(point.xY) || !oso_coord(point.xZ) ||
            !SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&point)) continue;
        log = fopen(path,"ab");
        if (!log) return;
        fprintf(log,"PROBE %s %lu %lu %ld %u\n",g_stEngineStructure.szLevelName,frame,id,world,remaining);
        fclose(log);
        oso_probe_ids[i] = id;
        oso_probe_tick = frame;
        MEC_vInitTranslation(dyn,hero,&point);
        fn_vSectInfoInitForSingleCharacter(hero,&point);
        return;
    }
}

/* Only affect this self-query during the host's own cage reaction.
 * The native visibility bit is never written, even for one frame. */
int oso_cage_visible(void *caller,void *target,unsigned long mask)
{
    return oso_cage_sight && caller && caller==target && caller==oso_running_pickup &&
           oso_reaction_kind==2 && mask==GAM_C_CustBitOutOfVisibility;
}

/* Match DistanceToPersoCenter in AI/Function.c. A hanging or rotated
 * hero's center need not be directly above its matrix origin. */
static void oso_lum_center(HIE_tdstSuperObject *so,MTH3D_tdstVector *out)
{
    GEO_tdxHandleToBoundingSphere sphere=(GEO_tdxHandleToBoundingSphere)so->hBoundingVolume;
    MTH3D_tdstVector offset;
    if (!sphere) {
        *out=*POS_fn_vGetTranslationVectorReadOnly(so->hGlobalMatrix);
        return;
    }
    MTH3D_M_vMulMatrixVector(&offset,
        &HIE_fn_hGetSuperObjectGlobalMatrix(so)->stRotationMatrix,&sphere->stCenterPoint);
    MTH3D_M_vAddVector(out,&offset,POS_fn_vGetTranslationVectorReadOnly(so->hGlobalMatrix));
}

static double oso_lum_distance2(HIE_tdstSuperObject *lum,HIE_tdstSuperObject *hero)
{
    MTH3D_tdstVector a,b,delta;
    oso_lum_center(lum,&a);
    oso_lum_center(hero,&b);
    MTH3D_M_vSubVector(&delta,&a,&b);
    return MTH3D_M_xSqrVector(&delta);
}

/* Keep the selected owner live even between a death notification and
 * life_tick. Never apply these fixed-item checks to other interactions. */
static int oso_mega_live(int,HIE_tdstSuperObject *);
extern unsigned oso_hero_terminal(void *);
extern int oso_pickup_roster_known(void);

static int oso_fixed_picker(int seat,HIE_tdstSuperObject *hero)
{
    return seat>=1 && seat<=4 && hero && hero==oso_player_actor(seat) &&
           oso_mega_live(seat,hero) && !oso_hero_terminal(hero);
}

static int oso_pickup_select(HIE_tdstSuperObject *so, int *kind, int *cage_rule,
                             int *sight, int *shooter)
{
    HIE_tdstSuperObject *heroes[4];
    MTH3D_tdstVector delta[4];
    MS_tdxHandleToStandardGame s;
    unsigned live, riders = 0, holder = 0, near_remote = 0;
    double d[4] = {-1.0, -1.0, -1.0, -1.0};
    int i;
    if (!so || oso_seat() || !getenv("OSO_DIR") ||
        g_stEngineStructure.eEngineMode != E_EM_ModePlaying) return 0;
    for (i = 0; i < 4; ++i) {
        heroes[i] = (HIE_tdstSuperObject *)oso_player_actor(i + 1);
        if (so == heroes[i]) return 0;
        if (oso_shell_staged(heroes[i]) || oso_ski_staged(heroes[i]) || oso_mine_staged(heroes[i]) ||
            oso_razor_recovery_staged(heroes[i])) heroes[i]=NULL;
    }
    if (!heroes[0] && !heroes[1] && !heroes[2] && !heroes[3]) {
        /* No literal-main fallback for a reserved seat or staged riders. */
        if (oso_pickup_roster_known() && oso_pickup_kind(so)==1 && oso_lum_weight(so))
            *kind=1;
        return 0;
    }
    if (so == g_stEngineStructure.g_hMainActor ||
        !(*kind = oso_pickup_kind(so))) return 0;
    s = oso_std(so);
    int fixed_yellow=*kind==1 && oso_lum_weight(so);
    if (*kind==2 && so->hFatherDyn==gp_stDynamicWorld && oso_native_cage(so)) {
        char record[256];
        tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
        if (obj && obj->h_Brain && obj->h_Brain->p_stMind &&
            oso_interaction_record(so,record))
            *cage_rule=oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence);
    }
    live = 15u & ~(unsigned)oso_dead_mask();
#ifdef RAYMAN2_REGRESS
    if (oso_cs_hazard(so)) live=oso_cs_live(heroes,live);
    if (fixed_yellow) live &= oso_active_roster();
#endif
    for (i = 0; i < 4; ++i) {
        MS_tdxHandleToStandardGame h;
        if (!(live & (1u << i)) || !heroes[i]) continue;
        if (fixed_yellow && !oso_fixed_picker(i+1,heroes[i])) continue;
        h = oso_std(heroes[i]);
        if (!h || !h->ucHitPoints || (h->ucMiscFlags & GAM_C_DesactivateAtAll) ||
            !heroes[i]->hGlobalMatrix) continue;
        MTH3D_M_vSubVector(&delta[i],
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(heroes[i])));
        d[i] = fixed_yellow ? oso_lum_distance2(so,heroes[i]) : MTH3D_M_xSqrVector(&delta[i]);
        if (i && *cage_rule && oso_actor_generation(i+1) &&
            MTH_M_bLess(MTH3D_M_xNorm1Vector(&delta[i]),
                        MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(s))))
            near_remote |= 1u << i;
        if (*kind == 3 && heroes[i]->hFatherDyn == so) riders |= 1u << i;
        if (*kind == 3 && so->hFatherDyn == heroes[i]) holder = 1u << i;
        /* Any active remote hero in range can wake the native script. */
        if (i && (s->ucMiscFlags & GAM_C_TooFar) &&
            (s->ulCustomBits & (GAM_C_CustBitNoAnimPlayerWhenTooFar |
                                GAM_C_CustBitNoAIWhenTooFar | GAM_C_CustBitNoMecaWhenTooFar)) &&
            MTH_M_bLess(MTH3D_M_xNorm1Vector(&delta[i]),
                        MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(s))))
            fn_vStandardGameSetTooFar(s, FALSE);
    }
    if (*kind==3 && (oso_last_guide(so) || oso_wall_shaft(so))) {
        int rule=oso_learn_rule(so);
        unsigned eligible=live & oso_active_roster();
        int same=oso_learn_speaker && oso_learn_generation &&
                 oso_actor_generation(oso_learn_speaker)==oso_learn_generation;
        for (i=0;i<4;i++) {
            if (!(eligible & (1u<<i))) continue;
            MS_tdxHandleToStandardGame st=oso_std(heroes[i]);
            if (!st || !(st->ucMiscFlags&GAM_C_Active) ||
                (i && !oso_actor_generation(i+1))) eligible&=~(1u<<i);
        }
        if (oso_wall_shaft(so)) return oso_shaft_select(so,heroes,eligible,d,rule);
        return oso_guide_choice(eligible,d,rule,oso_learn_speaker,same);
    }
    if (*cage_rule && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu &&
        !oso_party_paused() && !oso_scene_active()) {
        int source=oso_cage_shooter(so);
        if (source>=1 && source<=4)
            *shooter=oso_pickup_choice4(live & (1u<<(source-1)),d);
        *sight=oso_cage_interest(*cage_rule,near_remote,*shooter);
        if (*shooter) return *shooter;
    }
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    if (*kind==1 && !fixed_yellow) live=oso_marker1148_live(so,heroes,live);
#endif
    return oso_pickup_choice4(holder ? holder : (riders ? riders : live), d);
}

/* Observe the same-reaction bit and registered ordinal for the checkpoint
 * consumer. Diagnostics are optional and have no part in this decision. */
static void oso_react_cage(HIE_tdstSuperObject *so,int rule,int shooter)
{
    const char *path=getenv("OSO_INTERACTION_LOG");
    const OsoCageProfile *profile=oso_native_cage(so);
    OsoCreditVars vars;
    OsoLumBits before={0},after={0};
    unsigned key,old=0;
    int watch=0,now=0;
    tdstEngineObject *obj;
    FILE *log;
    if (!profile) { fn_vMakeCharacterReact(so); return; }
    key=profile->key;
    if (!path || !*path) path=getenv("OSO_CREDIT_LOG");
    /* A single native reaction can run 5 -> 3 -> 7 -> 8 -> 4. Capture
     * the pre-hit values before entering 2 or 5's collision handler. */
    if (rule==2 || rule==5 || rule==3 || rule==7) {
        oso_credit_vars(oso_credit_world(),&vars);
        old=vars.values[46];
        watch=vars.type[46]==eDsgVarType_0To255 && vars.save[46]==128 &&
              oso_read_lum_bits(key,1,&before);
    } else if (!path || !*path) { fn_vMakeCharacterReact(so); return; }
    fn_vMakeCharacterReact(so);
    obj=oso_std(so) ? HIE_fn_hGetSuperObjectObject(so) : NULL;
    if (obj && obj->h_Brain && obj->h_Brain->p_stMind)
        now=oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence);
    if (path && *path && (now!=rule || shooter) && (log=fopen(path,"ab"))) {
        fprintf(log,"CAGE_RULE %s %lu %u %d %d %d %d\n",profile->level,
                (unsigned long)GAM_g_ulEngineTrameNumber,profile->id,rule,now,shooter,oso_cage_sight);
        fclose(log);
    }
    if (watch && oso_native_cage(so)==profile && oso_read_lum_bits(key,1,&after)) {
        oso_credit_vars(oso_credit_world(),&vars);
        if (vars.type[46]==eDsgVarType_0To255 && vars.save[46]==128 &&
            oso_cage_repeat(profile,key,before,after,old,vars.values[46],rule,now)) {
            extern int oso_restore_cage_ordinal(unsigned,unsigned);
            if (oso_restore_cage_ordinal(key,old) && path && *path && (log=fopen(path,"ab"))) {
                fprintf(log,"CAGE_REPEAT %s %lu %u %u %u\n",profile->level,
                        (unsigned long)GAM_g_ulEngineTrameNumber,profile->id,key,old);
                fclose(log);
            }
            return;
        }
        if (vars.type[46]==eDsgVarType_0To255 && vars.save[46]==128 &&
            oso_profile_grant(profile,key,before,after,old,vars.values[46])) {
            oso_cage_granted_at[profile-oso_cage_profiles]=(unsigned long)GAM_g_ulEngineTrameNumber;
            if (!path || !*path || !(log=fopen(path,"ab"))) return;
            fprintf(log,"CAGE_GRANT %s %lu %u %u %u %u %u %u\n",profile->level,
                    (unsigned long)GAM_g_ulEngineTrameNumber,profile->id,key,before.word,after.word,
                    old,vars.values[46]);
            fclose(log);
        }
    }
}

/* QA only. Record typed Boolean transitions without inferring their meaning.
 * Seat zero means the native script did not read our selected player. */
static void oso_observe_reaction(HIE_tdstSuperObject *so,int seat)
{
    const char *path = getenv("OSO_INTERACTION_LOG");
    OsoCreditVars before, after;
    char record[256], check[256];
    FILE *log = NULL;
    int i;
    if (!path || !*path || oso_seat() || !oso_interaction_record(so,record)) {
        fn_vMakeCharacterReact(so);
        return;
    }
    oso_credit_vars(so,&before);
    fn_vMakeCharacterReact(so);
    if (!oso_interaction_record(so,check) || strcmp(record,check)) return;
    oso_credit_vars(so,&after);
    if (seat && oso_binding_matches(getenv("OSO_ITEM_PROBE"),record) && (log=fopen(path,"ab")))
        fprintf(log,"READ %lu %s %d %u\n",(unsigned long)GAM_g_ulEngineTrameNumber,
                record,seat,oso_pickup_reads);
    for (i=0;i<256;++i) {
        if (!before.boolean[i] || !after.boolean[i] || before.values[i]>1 ||
            after.values[i]>1 || before.values[i]==after.values[i]) continue;
        if (!log && !(log=fopen(path,"ab"))) return;
        fprintf(log,"BOOL %lu %s %d %u %u %d\n",(unsigned long)GAM_g_ulEngineTrameNumber,
                record,i,before.values[i],after.values[i],oso_pickup_reads ? seat : 0);
    }
    if (log) fclose(log);
}

#include "oso_special_lum.h"

/* A returning player can miss the original WORLD retirement entirely.
 * Run only after the guest's registered World array accepted this exact
 * snapshot. A skipped scene or a missing sector retries from later CELLS.
 * No durable actor references, local grants or changes to the host ledger. */
static void oso_guest_owned(const char *level,unsigned long tick,const uint32_t *cells)
{
    HIE_tdstSuperObject *roots[2]={gp_stInactiveDynamicWorld,gp_stDynamicWorld};
    HIE_tdstSuperObject *so,*next,*second;
    int seat=oso_seat();
    unsigned long epoch=oso_snapshot_epoch();
#if defined(OSO_SCENE_AUDIO_GUEST) && defined(_DLL_COMPILATION_MODE)
    oso_lum_consume(level,tick,cells,epoch,seat,
        cells && level && oso_level() && !_stricmp(level,oso_level()) &&
        !_stricmp(level,g_stEngineStructure.szLevelName) && gp_stDynamicWorld &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        oso_ownership_frame(seat,tick,oso_snapshot_tick(),epoch,
            GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused()));
#endif
    if (!cells || !level || !oso_level() || _stricmp(level,oso_level()) ||
        _stricmp(level,g_stEngineStructure.szLevelName) || !gp_stDynamicWorld ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !oso_ownership_frame(seat,tick,oso_snapshot_tick(),epoch,
            GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused())) {
#ifdef OSO_CONTACT_GUEST
        /* A unanimous pause alone suspends the same simulation tick. */
        if (!oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_scene_active())
            oso_cage_view.interrupted|=(oso_cage_view.stamp.tick==oso_snapshot_tick() ? 2 : 1);
#endif
        return;
    }
    if (oso_scene_active()) {
        if (!_stricmp(level,"Learn_10")) oso_upper_movie_start(tick,cells);
#ifdef OSO_CONTACT_GUEST
        oso_cage_view.interrupted=1;
#endif
        return;
    }
#ifdef RAYMAN2_REGRESS
    oso_cs_owned(tick,cells);
    oso_carmen_owned(tick,cells);
#endif
    if (!_stricmp(level,"Rodeo_40")) {
        extern void oso_clark_applied(unsigned long,unsigned long,int,unsigned,unsigned);
        oso_clark_applied(tick,epoch,seat,cells[35],cells[36]);
    }
    if (oso_learn_switch.tag && !strcmp(g_stEngineStructure.szLevelName,"Learn_30")) {
        oso_learn_gate_frame(tick,seat,oso_learn_switch.tag,oso_owned_key(cells,OSO_LEARN_GATE_KEY,1));
        oso_learn_switch.tag=0;
    }
    second=(HIE_tdstSuperObject *)oso_actor2();
    oso_guardian_owned(tick,cells,second);
    oso_cage_frame(level,tick,epoch,seat,cells);
    for (int root=0;root<2;++root) {
        if (!roots[root]) continue;
        for (so=roots[root]->hFirstElementDyn;so;so=next) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            unsigned key,weight=1,before;
            tdstEngineObject *obj;
            const char *path;
            FILE *log;
            next=so->hNextBrotherDyn;
            if (!s || so->hFatherDyn!=roots[root] ||
                (so->hFirstElementDyn && (!root || s->h_SuperObject!=so)) ||
                (s->ucMiscFlags & 7u)!=(root ? 6u : 2u) ||
                !oso_world_actor(so,second) || oso_has_script_action(s)) continue;
            key=oso_rescue_key(g_stEngineStructure.szLevelName,s->otObjectPersonalType+1,
                               s->otObjectFamilyType,s->otObjectModelType);
            if (so->hFirstElementDyn && !key) continue;
            unsigned cage_key=key;
            if (key) {
                /* The same fixed script exists with two distinct native
                 * reset policies. Match this exact actor on host and guest. */
                if (!oso_owned_key(cells,key,1))
                    oso_cage_apply_health(so,roots[root],s,key,tick,epoch,seat);
                if (root && !oso_owned_key(cells,key,1))
                    oso_learn_cage_display(so,s,key);
                if (!oso_owned_key(cells,key,1)) continue;
            } else if (oso_special_site(s)) {
                if (!oso_special_display(so,cells)) continue;
                key=OSO_SPECIAL_KEY;
                weight=0;
            } else {
                OsoLumEvidence sample;
                if (!(weight=oso_lum_weight_for(so,&sample)) ||
                    !oso_owned_key(cells,sample.key,weight)) continue;
                key=sample.key;
            }
            obj=HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_3dData || obj->h_StandardGame!=s) continue;
            if (cage_key && !oso_cage_retire(so,roots[root],obj,s,cage_key)) continue;
            before=s->ucMiscFlags;
            fn_vKillEngineObjectNotAlways(obj);
            path=getenv("OSO_GUEST_OWNED_LOG");
            if (path && *path && (log=fopen(path,"ab"))) {
                fprintf(log,"OWNED_GUEST %s %lu %d %lu %ld %u %u %u %u\n",
                        g_stEngineStructure.szLevelName,tick,seat,epoch,
                        (long)s->otObjectPersonalType+1,key,weight,before,(unsigned)s->ucMiscFlags);
                fclose(log);
            }
        }
    }
}

static int oso_creditable_removal(MS_tdxHandleToStandardGame st,int kind)
{
    char family[16],model[16];
    if (!st || st->otObjectFamilyType<0 || st->otObjectModelType<0 ||
        !oso_fixed_world_id(st->otObjectPersonalType,C_AlwaysObjectType,st->ucMiscFlags&GAM_C_Always) ||
        (st->ucMiscFlags & (GAM_C_DesactivateAtAll|GAM_C_Active))!=GAM_C_DesactivateAtAll) return 0;
    oso_type_label(family,st->otObjectFamilyType,0);
    oso_type_label(model,st->otObjectModelType,1);
    return oso_collectible_contact(kind,family,model);
}

/* Only for a fixed Yellow Lum, after the complete DSG/profile check and
 * the registered empty W42 span. One native turn, including I1 on frame
 * zero. The interpreter still owns If4, strict Less and every transition. */
#include "oso_stage_totals.h"

static float oso_fixed_radius(const OsoLumEvidence *sample,int rule,float d1)
{
    if (rule!=1 && rule!=2 && rule!=3) return 0.f;
    if (sample->basic)
        return rule!=3 && d1>=1.5f && d1<=5.f ? d1 : 0.f;
    /* Learn_10 #80 must also be in I2. Its released #81 keeps the
     * existing five-unit polling range even after d1 becomes two. */
    if (sample->id==81 && sample->key==1399) return 5.f;
    if (rule==2) return 2.f;
    /* Fixed Alw I1 enters I3, whose approach test uses live d1. */
    return d1==3.f || d1==4.f || d1==5.f || d1==10.f || d1==15.f ? d1 : 0.f;
}

static int oso_fixed_lum_ready(HIE_tdstSuperObject *so,const OsoLumEvidence *sample,
                               int slot,unsigned remaining,unsigned total)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    const OsoStageTotals *stage;
    unsigned weight=sample->bundle ? 5u : 1u;
    float d1,radius;
    double d2;
    if (!gp_stDynamicWorld || !st || st->h_SuperObject!=so ||
        so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        st->ulLastTrame!=GAM_g_ulEngineTrameNumber || oso_control_sequence() ||
        !oso_fixed_picker(slot,oso_pickup_owner) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=st ||
        !obj->h_3dData || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        sample->granted || sample->bundle>1 || remaining<weight ||
        (total && remaining>total)) return 0;
    stage=oso_stage_totals(g_stEngineStructure.szLevelName);
    if (!stage || remaining>stage->yellow_total || sample->key<stage->yellow_first ||
        sample->key-stage->yellow_first>stage->yellow_total-weight) return 0;
    memcpy(&d1,mem->p_cDsgMemBuffer+(sample->basic ? 4 : 0),sizeof d1);
    radius=oso_fixed_radius(sample,oso_learn_rule(so),d1);
    if (!(radius>0.f)) return 0;
    d2=oso_lum_distance2(so,oso_pickup_owner);
    /* Keep boundary polls and the native rounded-down lookup for a
     * fractional basic threshold. Bound the argument before the lookup. */
    return d2>=0. && d2<=256. &&
           (d2<=(double)(radius*radius) || MTH_fn_fSquareRootOpt((float)d2)<radius);
}

/* Generator 80 switches to behavior 2 after the guide. Do not start
 * polling for this off-camera Lum while its cage or dialogue is pending. */
static int oso_gate_waiting(void)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame lum=oso_std(oso_gate_candidate);
    if (!gp_stDynamicWorld) return 0;
    /* Morb's special Lum has a separate owner and script. */
    if (oso_special_site(lum)) {
        int rule=oso_learn_rule(oso_gate_candidate);
        return oso_special_watch && oso_special_watch->lum==oso_gate_candidate &&
               oso_special_watch->seat>1 && oso_special_scope(oso_special_watch) &&
               (rule==1 || rule==2);
    }
    if (!lum) return 0;
    if (lum->otObjectPersonalType!=80 || _stricmp(g_stEngineStructure.szLevelName,"Learn_10")) {
        int rule=oso_learn_rule(oso_gate_candidate);
        return rule==1 || rule==2 || (rule==3 &&
            oso_fixed_alw_source(g_stEngineStructure.szLevelName,
                                 (unsigned)lum->otObjectPersonalType+1u));
    }
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        tdstEngineObject *obj;
        if (!st || st->otObjectPersonalType!=79) continue;
        if (st->otObjectFamilyType!=3 || st->otObjectModelType!=41 ||
            (st->ucMiscFlags & (GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
            !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_Brain ||
            !obj->h_Brain->p_stMind) return 0;
        return oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence)==2;
    }
    return 0;
}

#include "oso_megashoot.h"

/* The original engine still validates contact and handles rewards. */
/* Guest reaction scheduling only. Some fixed THX brains run in the engine's
 * platform pass but have no collision, dynamics or animation of their own.
 * The ordinary pickup veto would discard their entire native reaction.
 * The site list is an identity check only. Require the director's current
 * MOVIE for this exact actor, even on maps with only one known controller. */
static int oso_guest_thx_reaction(HIE_tdstSuperObject *so)
{
    static const struct {
        const char *level;
        int id, family, model, behaviors;
    } sites[] = {
        {"End_10",12,10,11,6}, {"GLob_20",63,35,47,6},
        {"Helic_20",66,23,28,9}, {"Helic_30",25,16,20,9},
        {"Helic_30",30,16,20,9}, {"Jail_20",18,13,14,9},
        {"Nego_10",15,12,14,9}, {"Nego_10",17,12,14,9},
        {"Nego_10",18,12,14,9}, {"Nego_10",19,12,14,9},
        {"Poloc_10",12,10,11,9}, {"Poloc_20",13,10,12,9},
        {"Poloc_30",13,10,12,9}, {"Poloc_40",12,10,11,9},
        {"Rodeo_40",103,37,49,9}, {"Rodeo_40",104,37,49,9},
        {"Ski_10",55,23,31,9}, {"Ski_10",77,23,31,9}
    };
    static const unsigned char old_rules[]={4,6,1,6,2,1,0,5,1};
    static const unsigned char spielberg_rules[]={5,7,1,6,1,5};
    /* A guest sees at most one paired movie. Compare identities only;
     * never follow a pointer from an earlier native turn. */
    static struct {
        uintptr_t root, actor;
        unsigned long epoch, scene, start;
        int phase;
    } seen;
    const unsigned char *rules;
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *behaviors;
    char family[16], model[16];
    unsigned i;
    unsigned long start=0, tick=oso_snapshot_tick();
    int current, same;
    if (!st || st->ucPlatFormType!=1 || (st->ucMiscFlags&(7|GAM_C_Always))!=6 ||
        !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld || st->h_SuperObject!=so ||
        !so->hGlobalMatrix || HIE_fn_SO_bIsSuperimposed(so)) return 0;
    for (i=0;i<sizeof sites/sizeof sites[0];++i)
        if (st->otObjectPersonalType==sites[i].id-1 &&
            st->otObjectFamilyType==sites[i].family && st->otObjectModelType==sites[i].model &&
            !_stricmp(g_stEngineStructure.szLevelName,sites[i].level)) break;
    if (i==sizeof sites/sizeof sites[0] || !oso_level() || _stricmp(oso_level(),sites[i].level) ||
        !tick || !oso_snapshot_epoch() || oso_party_paused() || oso_encounter_held() ||
        oso_reconnecting() || oso_link_stalled() || oso_team_wipe() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_completed() ||
        g_stEngineStructure.xDemoMode || oso_bound_interaction(so) ||
        !oso_scene_id() || !oso_movie_snapshot(sites[i].id,&start) ||
        !start || start<oso_scene_id() || start>tick) return 0;
    oso_type_label(family,st->otObjectFamilyType,0);
    oso_type_label(model,st->otObjectModelType,1);
    if (strcmp(family,"Gen_Cinematique") ||
        _stricmp(model,sites[i].behaviors==6 ? "THX_Spielberg" : "OLD_THX")) return 0;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!obj || obj->h_StandardGame!=st || obj->h_Dynam || obj->h_CollSet || obj->h_Cineinfo ||
        !obj->h_3dData || !obj->h_3dData->h_InitialState || obj->h_3dData->h_InitialState->p_stAnim ||
        !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=(unsigned)sites[i].behaviors ||
        !(behaviors=(AI_tdstComport *)table->p_stComport) || !(current=oso_barrel_rule(ai))) return 0;
    rules=sites[i].behaviors==6 ? spielberg_rules : old_rules;
    for (i=0;i<table->ulNbComport;++i)
        if (behaviors[i].ucNbRules!=rules[i]) return 0;
    same=seen.epoch==oso_snapshot_epoch() && seen.scene==oso_scene_id() && seen.start==start;
    if (same && (seen.actor!=(uintptr_t)so || seen.root!=(uintptr_t)gp_stDynamicWorld)) return 0;
    if (current==1 || current==3) {
        /* Bound cold starts by the existing guest comparison's window. */
        if (tick-start>=20 || (same && (seen.phase==4 || seen.phase==2 ||
                                       (seen.phase==3 && current==1)))) return 0;
        seen.epoch=oso_snapshot_epoch(); seen.scene=oso_scene_id(); seen.start=start;
        seen.actor=(uintptr_t)so; seen.root=(uintptr_t)gp_stDynamicWorld;
    } else if (current==4) {
        if (!same || (seen.phase!=3 && seen.phase!=4) || ai->p_stPrevComport!=behaviors+2) return 0;
    } else if (current==2) {
        /* The native 4 -> 2 tail restores camera flags. Retirement of the
         * platform remains host-owned, so don't resubmit the tail. */
        if (!same || seen.phase!=4 || ai->p_stPrevComport!=behaviors+3) return 0;
    } else return 0;
    seen.phase=current;
    return 1;
}


static void oso_react_pickup(HIE_tdstSuperObject *so)
{
    HIE_tdstSuperObject *previous = oso_running_pickup, *owner = oso_pickup_owner;
    unsigned reads = oso_pickup_reads, remaining, total = 0, earned=0;
    OsoLumBits prior={0}, current={0};
    long world_id = 0;
    OsoLumEvidence initial = {0}, final = {0};
    int prior_kind = oso_reaction_kind;
    HIE_tdstSuperObject *prior_gate=oso_gate_candidate;
    int prior_sight=oso_cage_sight, sight=0, cage_rule=0, shooter=0;
    int dialogue = -1, button = -1;
    int kind = 0, slot, special, contact=1;
    if (oso_mega_react(so)!=OSO_MEGA_PASS) return;
    if (oso_barrel_return_abandoned(so)) return;
    if (oso_seat() && oso_snapshot_tick() && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
        (oso_local_puzzle(so) || oso_learn_pair_id(oso_std(so)) || oso_scenery_bound(so)))
        return; /* Host owns the pickup, throw, hit and removal on these exact actors. */
    slot = oso_pickup_select(so, &kind, &cage_rule, &sight, &shooter);
    if (!slot && oso_shaft_seat && oso_wall_shaft(so) &&
        !oso_seat() && getenv("OSO_DIR") && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        oso_learn_rule(so)==2) {
        /* Never fall through to an unscoped P1 reaction, even with no
         * remaining heroes. A lost actor re-arms I1 for the NEXT call. */
        AI_tdstIntelligence *ai;
        if (kind==3 && !oso_shaft_same() && (ai=oso_shaft_script(so)) &&
            fn_ucChangeComportIntell(ai,(*ai->p_p_stScriptAI)->p_stComport))
            oso_shaft_clear();
        return;
    }
    special=oso_special_site(oso_std(so)) &&
            g_stEngineStructure.eEngineMode==E_EM_ModePlaying && (oso_seat() || getenv("OSO_DIR"));
    if (special && (oso_seat() || kind!=1 || !slot)) return;
    if (!kind) {
        /* Network clients observe collectible removal and HP in WORLD.
         * Never run a second local award while awaiting the host. */
        if (oso_seat() && g_stEngineStructure.eEngineMode == E_EM_ModePlaying) {
            int local_kind = oso_pickup_kind(so);
            if (local_kind && (local_kind!=3 || !oso_guest_thx_reaction(so))) return;
        }
        oso_observe_reaction(so,0);
        return;
    }
    if (!slot) {
        if (kind == 3) oso_observe_reaction(so,0);
        return;
    }
    if (kind == 3 && !oso_wall_shaft(so)) {
        if (oso_barrel_candidate(oso_std(so)->otObjectPersonalType)) {
            slot = oso_barrel_slot(so,slot);
            if (!slot) { oso_observe_reaction(so,0); return; }
        }
        dialogue = oso_script_flag(so,"OSO_DIALOGUES");
        button = oso_script_flag(so,"OSO_SWITCHES");
        if (dialogue >= 0) slot = oso_dialogue_slot(so,dialogue,slot);
    }
    remaining = kind==1 && !special ? oso_lum_observation(so,&total,&world_id,&initial) : 256;
    if (world_id) {
        unsigned span=initial.bundle ? 5u : 1u;
        int state=OSO_FIXED_LUM_EMPTY;
        if (!oso_read_lum_bits(initial.key,span,&prior)) world_id=0;
        else state=oso_fixed_lum_state(initial.key,span,prior);
        if (state==OSO_FIXED_LUM_BLOCKED) return;
        if (state==OSO_FIXED_LUM_OWNED) {
            /* The same collectible may have another fixed ID in a submap.
             * Retire it just as checkpoint restore does, without a reward. */
            tdstEngineObject *obj = HIE_fn_hGetSuperObjectObject(so);
            if (obj && obj->h_3dData && so->hFatherDyn==gp_stDynamicWorld) {
                const char *path = getenv("OSO_CREDIT_LOG");
                FILE *log = path && *path ? fopen(path,"ab") : NULL;
                if (log) {
                    fprintf(log,"OWNED %s %lu %u %u %u\n",g_stEngineStructure.szLevelName,
                            (unsigned long)GAM_g_ulEngineTrameNumber,initial.id,initial.key,prior.word);
                    fclose(log);
                }
                fn_vKillEngineObjectNotAlways(obj);
                return;
            }
        }
    }
    oso_reaction_kind = kind;
    oso_cage_sight = sight;
    oso_running_pickup = so;
    oso_pickup_owner = (HIE_tdstSuperObject *)oso_player_actor(slot);
    oso_gate_candidate=NULL;
    if (kind==1 && world_id==3 && !special &&
        oso_fixed_lum_state(initial.key,initial.bundle ? 5u : 1u,prior)==OSO_FIXED_LUM_EMPTY &&
        oso_fixed_lum_ready(so,&initial,slot,remaining,total)) oso_gate_candidate=so;
    oso_pickup_reads = 0;
    if (kind != 3 && getenv("OSO_CREDIT_LOG")) oso_credit_trace(so,NULL);
    if (kind==3 && oso_last_guide(so)) {
        int before=oso_learn_rule(so);
        oso_observe_reaction(so,slot);
        if (before==2 && oso_learn_rule(so)==3) {
            oso_learn_speaker=slot;
            oso_learn_generation=oso_actor_generation(slot);
            oso_guest_guide_launch(so,slot);
        }
    }
    else if (kind==3 && oso_wall_shaft(so)) {
        int before=oso_learn_rule(so),after;
        uint64_t generation=oso_actor_generation(slot);
        oso_observe_reaction(so,slot);
        after=oso_learn_rule(so);
        if (before==1 && after==2) {
            oso_shaft_seat=slot;
            oso_shaft_generation=generation;
            oso_shaft_actor=oso_pickup_owner;
        } else if (before==2 && after==1) {
            oso_shaft_clear();
        }
        if (before!=after || (GAM_g_ulEngineTrameNumber%60)==0) {
            const char *path=getenv("OSO_INTERACTION_LOG");
            FILE *log=path && *path ? fopen(path,"ab") : NULL;
            if (log) {
                OsoCreditVars vars;
                oso_credit_vars(oso_pickup_owner,&vars);
                fprintf(log,"SHAFT %lu %d %llu %d %d %u %u\n",
                        (unsigned long)GAM_g_ulEngineTrameNumber,slot,
                        (unsigned long long)generation,before,after,
                        oso_pickup_reads,(unsigned)vars.values[61]);
                fclose(log);
            }
        }
    }
    else if (kind == 3) oso_observe_reaction(so,slot);
    else if (cage_rule) oso_react_cage(so,cage_rule,shooter);
    else if (special) contact=oso_special_react(so,slot);
    else if (kind==1) oso_cage_lum_react(so,slot);
    else fn_vMakeCharacterReact(so);
    if (kind == 3 && oso_std(so)) {
        if (dialogue >= 0) {
            int now = oso_script_flag(so,"OSO_DIALOGUES");
            if (!dialogue && now == 1 && oso_pickup_reads) {
                oso_dialogues[slot-1].owner = oso_pickup_owner;
                oso_dialogues[slot-1].actor_id = (long)oso_std(so)->otObjectPersonalType+1;
                memcpy(oso_dialogues[slot-1].level,g_stEngineStructure.szLevelName,
                       sizeof oso_dialogues[slot-1].level);
            }
            if (now != 1) oso_dialogue_slot(so,now,slot);
            oso_record_edge(so,slot,"DIALOGUE",dialogue,now);
        }
        if (button >= 0)
            oso_record_edge(so,slot,"SWITCH",button,oso_script_flag(so,"OSO_SWITCHES"));
    }
    if (contact && kind != 3 && oso_std(so) &&
        oso_std(so)->otObjectPersonalType < C_AlwaysObjectType &&
        !(oso_std(so)->ucMiscFlags & GAM_C_Always)) {
        MS_tdxHandleToStandardGame s = oso_std(so);
        if (oso_creditable_removal(s,kind) &&
            (kind!=2 || oso_rescue_owned_now(oso_native_cage(so),oso_world_cell_value))) {
            const char *path = getenv("OSO_PICKUP_LOG");
            FILE *log = (path && *path) ? fopen(path, "ab") : NULL;
            const char *trace = getenv("OSO_CREDIT_LOG");
            unsigned long id = s->otObjectPersonalType + 1;
            int added;
            oso_credit_sync_level();
            added = oso_credit_add(&oso_credit,id,kind);
            if (added && world_id && remaining && remaining<=255 && oso_pickup_reads) {
                long checked_id;
                unsigned confirmed, after = oso_lum_observation(so,&confirmed,&checked_id,&final);
                unsigned weight = oso_lum_delta(oso_credit.yellow,oso_yellow_total(),
                                               remaining,after,initial,final);
                if (checked_id == world_id && confirmed == total && (!total || remaining<=total) &&
                    weight && initial.id == id && oso_read_lum_bits(initial.key,weight,&current) &&
                    oso_lum_new_bits(initial.key,weight,prior,current)) {
                    FILE *sample = trace && *trace ? fopen(trace,"ab") : NULL;
                    if (!oso_yellow_total()) oso_set_yellow_total(remaining);
                    earned=weight;
                    oso_set_yellow_award(id,weight);
                    oso_credit.yellow=(int)(oso_yellow_total()-after);
                    /* Only a fresh, typed award can arm the lower-channel
                     * checkpoint. Restored cells and OSL entries never pass
                     * this reaction's counter, key and remaining-count checks. */
                    if (!oso_gate_lum_at && !oso_seat() && world_id==3 &&
                        id==81 && initial.key==1399 && !initial.basic && weight==1 &&
                        s->otObjectFamilyType==9 && s->otObjectModelType==13 &&
                        !_stricmp(g_stEngineStructure.szLevelName,"Learn_10"))
                        oso_gate_lum_at=(unsigned long)GAM_g_ulEngineTrameNumber;
                    if (sample) {
                        fprintf(sample,"%s %s %lu %lu %ld %u %u",weight==5?"BUNDLE":"YELLOW",
                                g_stEngineStructure.szLevelName,(unsigned long)GAM_g_ulEngineTrameNumber,
                                id,world_id,remaining,after);
                        if (weight==5) fprintf(sample," %u %u",initial.ordinal,final.ordinal);
                        fputc('\n',sample);
                        fclose(sample);
                    }
                }
            }
            if (trace && *trace) {
                FILE *out=fopen(trace,"ab");
                if (out) {
                    fprintf(out,"CONTACT %s %lu %lu %d %d %d %u %u %d\n",
                            g_stEngineStructure.szLevelName,(unsigned long)GAM_g_ulEngineTrameNumber,
                            id,kind,slot,added,oso_credit.lums,oso_credit.cages,oso_credit.yellow);
                    oso_credit_trace(so,out);
                    if (earned) {
                        unsigned word=(initial.key-1)/32;
                        fprintf(out,"KEYBIT %u %u %u %u\n",initial.key,word,prior.word,current.word);
                        if (oso_lum_next_mask(initial.key,earned))
                            fprintf(out,"KEYBIT_NEXT %u %u %u %u\n",initial.key,word+1,prior.next,current.next);
                    }
                    fclose(out);
                }
            }
            if (log) {
                fprintf(log, "TAKEN_OR_DEAD %s %lu %ld %s %d %u %d\n",
                    g_stEngineStructure.szLevelName, (unsigned long)GAM_g_ulEngineTrameNumber,
                    s->otObjectPersonalType + 1, kind == 1 ? "Lums" : "Cage",
                    slot, oso_pickup_reads, (int)s->eInitFlagWhenDeadOrTaken);
                fclose(log);
            }
        }
    }
    oso_running_pickup = previous;
    oso_pickup_owner = owner;
    oso_pickup_reads = reads;
    oso_reaction_kind = prior_kind;
    oso_gate_candidate=prior_gate;
    oso_cage_sight = prior_sight;
}
#endif
