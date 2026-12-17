/* GameEng.c after the director. PC Bast_20 opening only. The caller still
 * issues the original request exactly once; no polling or driver callbacks. */
#ifndef OSO_SCENE_AUDIO_H
#define OSO_SCENE_AUDIO_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned clip,slot,frame,table;
    unsigned long bin,key,ref,ref_key;
} OsoAudioCue;

/* PC .snd bank:ordinal != BNM event Id. Last two fields name a resource
 * except for STOP, where they identify the event being stopped. */
static const OsoAudioCue oso_audio_cues[]={
    {0,  79, 0, 0,0x3d0003,0x4d0005,0x3d0002,0x4d0035},
    {418, 0, 8,13,0x3d0000,0x0a000a,0x820001,0x150003},
    {418, 1,29,15,0x820002,0x220008,0x820002,0x220008},
    {418, 2,40,16,0x820001,0x22000a,0x820002,0x220008},
    {418, 3,60,17,0xaf0000,0x220009,0xaf0000,0x220009},
    {419, 0, 4,20,0x4d0000,0x0d000b,0x15c0000,0x0d000b},
    {419, 1,35,18,0xc60001,0x290007,0xc60001,0x290007},
    {419, 2,39,19,0xc60000,0x290006,0xc60000,0x290006},
    {419, 3,53,17,0xaf0000,0x220009,0xaf0000,0x220009},
    {419, 4,74,20,0x4d0000,0x0d000b,0x15c0000,0x0d000b}
};

static FILE *oso_audio_log;
static int oso_audio_disabled;
typedef struct {
    unsigned long epoch,tick,native,token,start,arrival;
    uintptr_t controller,actor;
    int seat,driver,accepted,bad,ok;
    const OsoAudioCue *cue;
    const void *sample;
} OsoAudioCall;
/* The driver can be called from sound threads too. Only observe synchronous
 * returns on the requesting thread. No file I/O under the SND lock. */
static __declspec(thread) OsoAudioCall oso_audio_call;
/* One uncredited request on the interpreter thread. Only compare local
 * identities within a visit; never follow cached engine pointers. */
static __declspec(thread) OsoAudioCall oso_audio_early;
enum { oso_audio_gap=20 }; /* lake_scene_view.MAX_GAP */

static AI_tdstNodeInterpret *oso_audio_rule(AI_tdstMind *cast)
{
    AI_tdstComport *c=cast->p_stIntelligence->p_stCurrentComport;
    AI_tdstNodeInterpret *n;
    uint32_t hash=2166136261u;
    if (cast->p_stReflex || c->p_stSchedule || c->ucNbRules!=1 || !c->p_stRules ||
        !(n=c->p_stRules->p_stNodeInterpret)) return NULL;
    /* I2r1 through EndTree. Skip cache and relocated action/event operands
     * aren't stable; compare the selected operands directly below. */
    for (unsigned i=0;i<=252;++i) {
        unsigned kind=n[i].eType,depth=n[i].ucDepth;
        if (i==252 ? (depth || kind!=8) : (!depth || kind==8)) return NULL;
        hash=(hash^depth)*16777619u;
        hash=(hash^kind)*16777619u;
        hash=(hash^(kind==24 || kind==30 ? 0u : (uint32_t)n[i].uParam.lValue))*16777619u;
    }
    return hash==0xc77fb844u ? n : NULL;
}

static const OsoAudioCue *oso_audio_site(OsoAudioCall *call,HIE_tdstSuperObject *actor,void *cursor,
                                         tdstEvent *event,SND_tdstBlockEvent *sound)
{
    HIE_tdstSuperObject *controller;
    AI_tdstMind *movie,*cast;
    AI_tdstNodeInterpret *rule;
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    tdstAnim3d *anim;
    const tdstArray *actors;
    if (!actor || actor!=oso_ly_find(103,36,51,"SDZ_Sbire_Cine") ||
        !(controller=oso_ly_find(102,35,50,"SDZ_THX_Sbire")) ||
        !(movie=oso_ly_mind(controller,9,120,4147,6,4)) ||
        !oso_ly_value(movie,14,4141,eDsgVarType_0To255,2) ||
        !oso_ly_value(movie,49,2384,eDsgVarType_Integer,1094) ||
        !oso_ly_link(movie,65,2444,actor) ||
        !(cast=oso_ly_mind(actor,2,4,16,1,2)) || !(rule=oso_audio_rule(cast))) return NULL;
    actors=(const tdstArray *)oso_poloc_field(movie,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+20*sizeof(C_TypeOfArrayElement));
    if (!actors || actors->eType!=eDsgVarType_Perso || actors->ucMaxSize!=20 ||
        actors->d_ArrayElement[0].hSuperObject!=actor) return NULL;
    call->controller=(uintptr_t)controller;
    call->actor=(uintptr_t)actor;
    if (cursor)
        return !event && cursor==rule+79 && oso_ly_rule(cast,1) &&
               oso_ly_value(cast,0,0,eDsgVarType_Integer,11) &&
               rule[79].uParam.pSoundEvent==sound ? oso_audio_cues : NULL;
    if (!event || !event->p_stfEventInTBL || event->p_stfEventInTBL->ucTypeOfEvent ||
        event->p_stfEventInTBL->p_xEvent!=sound || event->uwChannelNumber!=45 ||
        !(data=M_GetMSHandle(actor,3dData)) || !(state=fn_h3dDataGetCurrentState(data)) ||
        !(anim=fn_p_stGetAnimInState(state)) || !anim->d_stAnimEvent) return NULL;
    for (unsigned i=1;i<sizeof oso_audio_cues/sizeof *oso_audio_cues;++i) {
        const OsoAudioCue *c=oso_audio_cues+i;
        if (anim->uwNumOfA3dGENERAL==c->clip && anim->ucNumberOfEvents==(c->clip==418 ? 4u : 5u) &&
            state==rule[c->clip==418 ? 75 : 87].uParam.tdxstHandleToState &&
            event==anim->d_stAnimEvent+c->slot && event->uwFrameNumber==c->frame &&
            event->usEventNumberInTBL==c->table && event->p_stfEventInTBL->ulBinaryEventId==c->bin)
            return c;
    }
    return NULL;
}

static int oso_audio_binding(OsoAudioCall *call,SND_tdstBlockEvent *sound)
{
    const OsoAudioCue *c=call->cue;
    tdstBlockResourceMem *res;
    if (SND_fn_pGetBinEvent(c->bin)!=sound || sound->Id!=c->key) return 0;
    if (c->bin==0x820001) {
        SND_tdstBlockEvent *target;
        return sound->eType==EVT_SON_STOP && (target=sound->uParams.stStop.uEvt.pstPtr) &&
               target==SND_fn_pGetBinEvent(c->ref) && target->Id==c->ref_key &&
               target->eType==EVT_SON_PLAY;
    }
    if (sound->eType!=EVT_SON_PLAY || !(res=sound->uParams.stPlay.uResource.pstPtr) ||
        res!=SND_fn_pGetBinRes(c->ref) || res->Id!=c->ref_key) return 0;
    if (!c->clip) {
        if (res->eType!=TYPE_THEME || res->uRes.stTheme.ulNbParts!=18 ||
            !res->uRes.stTheme.hFirstElementOpt ||
            !(res=res->uRes.stTheme.hFirstElementOpt->uRes.pstPtr) ||
            res!=SND_fn_pGetBinRes(0x17e0000) || res->Id!=0x4c0031 ||
            res->eType!=TYPE_SAMPLE || !res->uRes.stSample.bStream ||
            res->uRes.stSample.eZip!=SAMPLE_ADPCM) return 0;
    } else if (res->eType!=TYPE_SAMPLE || res->uRes.stSample.bStream ||
               res->uRes.stSample.eZip!=SAMPLE_PCM) return 0;
    call->sample=res;
    return 1;
}

int oso_scene_audio_begin(void *actor,void *cursor,void *event,void *block)
{
    OsoAudioCall call={0};
    const char *path=NULL;
    if (oso_audio_call.cue) { oso_audio_call.bad=1; return 0; }
    if (oso_audio_disabled || !block || (call.seat=oso_seat())<1 || call.seat>4) return 0;
    if (!oso_audio_log && (!(path=getenv("OSO_SCENE_AUDIO")) || !*path)) {
        oso_audio_disabled=1;
        return 0;
    }
    if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        g_stEngineStructure.xDemoMode || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        !oso_level() || _stricmp(oso_level(),"Bast_20") ||
        !(call.epoch=oso_snapshot_epoch()) || !(call.tick=oso_snapshot_tick()) ||
        !(call.native=g_stEngineStructure.stEngineTimer.ulTrameNumber)) return 0;
    call.token=oso_scene_id();
    if (call.token) {
        if (!oso_movie_snapshot(102,&call.start) ||
            call.start<=call.token || call.start-call.token!=242 ||
            call.tick<call.start || call.tick-call.start>=369) return 0;
    } else {
        /* Only the real message-11 music site can lead the lock. LEVEL
         * bounds the observation; it does not supply a MOVIE or a token. */
        if (!cursor || event || !(call.arrival=oso_movie_preroll()) ||
            call.tick<call.arrival || call.tick-call.arrival<242-oso_audio_gap ||
            call.tick-call.arrival>=242) return 0;
    }
    if (!(call.cue=oso_audio_site(&call,actor,cursor,event,block)) ||
        !oso_audio_binding(&call,block)) return 0;
    if (!oso_audio_log && !(oso_audio_log=fopen(path,"wbx"))) { oso_audio_disabled=1; return 0; }
    oso_audio_call=call;
    return 1;
}

void oso_scene_audio_driver(int kind,void *resource,int accepted)
{
    OsoAudioCall *a=&oso_audio_call;
    if (!a->cue) return;
    if (a->driver || kind<1 || kind>5 || !a->sample || resource!=a->sample ||
        (kind==1)!=(a->cue->clip!=0)) a->bad=1;
    a->driver=kind;
    a->accepted=accepted;
}

static void oso_audio_write(OsoAudioCall a)
{
    static const char *const drivers[]={"NONE","PCM","START","QUEUE","FADE","FADE2"};
    const OsoAudioCue *c=a.cue;
    if (fprintf(oso_audio_log,
        "%s %lu %lu %d Bast_20 %lu %lu %lu 102 4 103 2 %u %u %u %lx %lx %lx %lx %s %d %s %d",
        a.arrival ? "EARLY" : "AUDIO",a.epoch,a.tick,a.seat,a.native,a.token,a.start,c->clip,c->slot,c->frame,
        c->bin,c->key,c->ref,c->ref_key,!c->clip ? "THEME" : a.sample ? "PLAY" : "STOP",
        a.ok,drivers[a.driver],a.accepted)<0 ||
        (a.arrival && fprintf(oso_audio_log," LEVEL %lu",a.arrival)<0) ||
        fputc('\n',oso_audio_log)==EOF || fflush(oso_audio_log)) {
        fclose(oso_audio_log);
        oso_audio_log=NULL;
        oso_audio_disabled=1;
    }
}

void oso_scene_audio_end(long result)
{
    OsoAudioCall a=oso_audio_call;
    OsoAudioCall *early=&oso_audio_early;
    oso_audio_call=(OsoAudioCall){0};
    if (!a.cue || !oso_audio_log) return;
    a.ok=result!=SND_C_EVT_FAILED && result!=SND_C_EVT_CALLBACK_FAILED;
    if (early->epoch!=a.epoch) *early=(OsoAudioCall){0};
    if (a.arrival) {
        a.sample=NULL;
        if (early->arrival) early->bad=1; /* ambiguous: never pick a winner */
        else *early=a;
        return;
    }
    /* Only the first bound frame-8 request can witness the theme. It
     * must itself have passed the original paired MOVIE 102 checks. */
    if (early->arrival && a.cue->clip) {
        if (a.cue==oso_audio_cues+1 && !a.bad && !early->bad &&
            early->arrival==a.token && early->seat==a.seat &&
            early->controller==a.controller && early->actor==a.actor &&
            early->tick<a.start && a.tick-early->tick<=oso_audio_gap &&
            early->native<a.native && a.native-early->native<=oso_audio_gap)
            oso_audio_write(*early);
        *early=(OsoAudioCall){0};
    }
    if (!a.bad && oso_audio_log) oso_audio_write(a);
}
#endif
