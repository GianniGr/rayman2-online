/* MSVC x86 /std:c11 /Iclient/Rayman2.exe/include. No game or audio device.
 * Run via view.scene_audio_profiles --fixture, which supplies the normalized
 * installed I2r1. Real SND structures, fake cast, transport, banks and returns. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SND/sndres.h"
#include "SND/sndevent.h"
#define SND_C_EVT_FAILED -2
#define SND_C_EVT_CALLBACK_FAILED -1

enum { E_EM_ModePlaying=9, eDsgVarType_0To255=2, eDsgVarType_Integer=5,
       eDsgVarType_Perso=9, eDsgVarType_PersoArray=18 };
typedef struct { int id; } HIE_tdstSuperObject;
typedef struct {
    void *p_xEvent;
    unsigned ucTypeOfEvent;
    unsigned long ulBinaryEventId;
} Entry;
typedef struct {
    Entry *p_stfEventInTBL;
    unsigned usEventNumberInTBL,uwFrameNumber,uwChannelNumber;
} tdstEvent;
typedef struct {
    unsigned uwNumOfA3dGENERAL,ucNumberOfEvents;
    tdstEvent *d_stAnimEvent;
} tdstAnim3d;
typedef tdstAnim3d *tdxHandleToState,*MS_tdxHandleTo3dData;
#define M_GetMSHandle(actor,type) current
#define fn_h3dDataGetCurrentState(data) (data)
#define fn_p_stGetAnimInState(state) (state)
typedef union {
    long lValue;
    unsigned long ulValue;
    HIE_tdstSuperObject *hSuperObject;
    SND_tdstBlockEvent *pSoundEvent;
    tdxHandleToState tdxstHandleToState;
} C_TypeOfArrayElement;
typedef struct { int eType,ucMaxSize; C_TypeOfArrayElement d_ArrayElement[20]; } tdstArray;
typedef struct { unsigned ucDepth,eType; C_TypeOfArrayElement uParam; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; void *p_stSchedule; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stCurrentComport; } Intelligence;
typedef struct { Intelligence *p_stIntelligence,*p_stReflex; } AI_tdstMind;
static HIE_tdstSuperObject thx={102},sbire={103},*linked=&sbire;
static HIE_tdstSuperObject *local_thx=&thx,*subject=&sbire;
static AI_tdstNodeInterpret tree[253];
static Rule fake_rule={tree};
static AI_tdstComport behavior={&fake_rule,1};
static Intelligence ai={&behavior};
static AI_tdstMind fake_movie,fake_cast={&ai};
static tdstArray fake_actors={9,20};
static tdstEvent events[9];
static Entry entries[9];
static tdstAnim3d clips[]={{418,4,events},{419,5,events+4}},*current;
static SND_tdstBlockEvent sounds[10];
static tdstBlockResourceMem resources[10],first;
static tdstThemePart part;
static struct {
    const char *szLevelName;
    int eEngineMode,xDemoMode;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure={"Bast_20",9,0,{230}};
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static int seat=4,paired=1,locked=1,message=11,active=1;
static unsigned long tick=250,token=1,epoch=3;
static unsigned long arrival=1,start=243;
static unsigned long oso_movie_preroll(void) { return paired && !token ? arrival : 0; }
static int oso_seat(void) { return seat; }
static const char *oso_level(void) { return "Bast_20"; }
static unsigned long oso_snapshot_tick(void) { return tick; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
static unsigned long oso_scene_id(void) { return token; }
static int oso_movie_snapshot(unsigned long actor,unsigned long *out)
{
    *out=start;
    return paired && actor==102;
}
static HIE_tdstSuperObject *oso_ly_find(int id,int family,int model,const char *name)
{
    if (id==102 && family==35 && model==50 && !strcmp(name,"SDZ_THX_Sbire")) return local_thx;
    if (id==103 && family==36 && model==51 && !strcmp(name,"SDZ_Sbire_Cine")) return subject;
    return NULL;
}
static AI_tdstMind *oso_ly_mind(void *so,int count,int fields,int bytes,int from,int to)
{
    if (so==local_thx && locked && count==9 && fields==120 && bytes==4147 && from==6 && to==4) return &fake_movie;
    if (so==subject && active && count==2 && fields==4 && bytes==16 && from==1 && to==2) return &fake_cast;
    return NULL;
}
static int oso_ly_value(AI_tdstMind *m,int index,int off,int type,int value)
{
    if (m==&fake_cast) return !index && !off && type==5 && value==message;
    return m==&fake_movie && ((index==14 && off==4141 && type==2 && value==2) ||
                         (index==49 && off==2384 && type==5 && value==1094));
}
static int oso_ly_link(AI_tdstMind *m,int index,int off,void *actor)
{
    return m==&fake_movie && index==65 && off==2444 && linked==actor;
}
static int oso_ly_rule(AI_tdstMind *m,int index) { return m==&fake_cast && index==1; }
static const char *oso_poloc_field(AI_tdstMind *m,int index,int type,size_t size)
{
    return m==&fake_movie && !index && type==18 && size==sizeof fake_actors ? (const char *)&fake_actors : NULL;
}
static SND_tdstBlockEvent *SND_fn_pGetBinEvent(unsigned long id);
static tdstBlockResourceMem *SND_fn_pGetBinRes(unsigned long id);
#include "oso_scene_audio.h"

static SND_tdstBlockEvent *SND_fn_pGetBinEvent(unsigned long id)
{
    for (int i=0;i<10;i++) if (oso_audio_cues[i].bin==id) return sounds+i;
    return NULL;
}
static tdstBlockResourceMem *SND_fn_pGetBinRes(unsigned long id)
{
    if (id==0x17e0000) return &first;
    for (int i=0;i<10;i++) if (oso_audio_cues[i].ref==id) return resources+i;
    return NULL;
}
static int theme(void) { return oso_scene_audio_begin(&sbire,tree+79,NULL,sounds); }
static int anim(int i)
{
    return oso_scene_audio_begin(subject,NULL,events+i-1,SND_fn_pGetBinEvent(oso_audio_cues[i].bin));
}

static void play(int i)
{
    current=clips+(i>=5);
    assert(anim(i));
    if (i!=3) oso_scene_audio_driver(1,SND_fn_pGetBinRes(oso_audio_cues[i].ref),1);
    oso_scene_audio_end(1);
}

/* Each trial starts with the same real site, then changes one witness.
 * The ordinary locked animation receipt must still survive by itself. */
static void reject_early(void)
{
    HIE_tdstSuperObject other={0};
    char line[256];
    enum { EPOCH, SEAT, VISIT, CONTROLLER, SUBJECT, LATE, FROZEN, OLD,
           SECOND_CUE, DUPLICATE, WRONG_SAMPLE, NESTED, TRIALS };
    for (int trial=0;trial<TRIALS;trial++) {
        oso_audio_log=tmpfile();
        tick=4179; token=0;
        g_stEngineStructure.stEngineTimer.ulTrameNumber=221;
        assert(oso_audio_log && theme());
        if (trial==NESTED) assert(!theme());
        oso_scene_audio_driver(4,trial==WRONG_SAMPLE ? resources : &first,1);
        oso_scene_audio_end(1);
        if (trial==DUPLICATE) { assert(theme()); oso_scene_audio_end(1); }
        assert(!ftell(oso_audio_log));
        token=arrival; tick=4196;
        g_stEngineStructure.stEngineTimer.ulTrameNumber=237;
        switch (trial) {
            case EPOCH: ++epoch; break;
            case SEAT: ++seat; break;
            case VISIT: ++token; ++start; break;
            case CONTROLLER: local_thx=&other; break;
            case SUBJECT: fake_actors.d_ArrayElement[0].hSuperObject=subject=linked=&other; break;
            case LATE: tick=4200; break;
            case FROZEN: g_stEngineStructure.stEngineTimer.ulTrameNumber=221; break;
            case OLD: g_stEngineStructure.stEngineTimer.ulTrameNumber=242; break;
        }
        play(trial==SECOND_CUE ? 2 : 1);
        rewind(oso_audio_log);
        assert(fgets(line,sizeof line,oso_audio_log) && strstr(line,"PLAY 1 PCM 1"));
        assert(!fgets(line,sizeof line,oso_audio_log) && !fclose(oso_audio_log));
        oso_audio_log=NULL;
        local_thx=&thx;
        fake_actors.d_ArrayElement[0].hSuperObject=subject=linked=&sbire;
        epoch=7; seat=1; start=4181;
    }
}

int main(int argc,char **argv)
{
    assert(argc==3);
    for (int i=0;i<253;i++)
        assert(scanf("%u%u%lu",&tree[i].ucDepth,&tree[i].eType,&tree[i].uParam.ulValue)==3);
    fake_actors.d_ArrayElement[0].hSuperObject=&sbire;
    tree[75].uParam.tdxstHandleToState=clips;
    tree[87].uParam.tdxstHandleToState=clips+1;
    tree[79].uParam.pSoundEvent=sounds;
    for (int i=0;i<10;i++) {
        const OsoAudioCue *c=oso_audio_cues+i;
        SND_tdstBlockEvent *sound=SND_fn_pGetBinEvent(c->bin);
        tdstBlockResourceMem *res=SND_fn_pGetBinRes(c->ref);
        sound->Id=c->key;
        if (i) {
            entries[i-1]=(Entry){sound,0,c->bin};
            events[i-1]=(tdstEvent){entries+i-1,c->table,c->frame,45};
        }
        if (i==3) {
            sound->eType=EVT_SON_STOP;
            sound->uParams.stStop.uEvt.pstPtr=sounds+2;
        } else {
            sound->eType=EVT_SON_PLAY;
            sound->uParams.stPlay.uResource.pstPtr=res;
            res->Id=c->ref_key;
            res->eType=TYPE_SAMPLE;
            res->uRes.stSample.eZip=SAMPLE_PCM;
        }
    }
    resources[0].eType=TYPE_THEME;
    resources[0].uRes.stTheme.ulNbParts=18;
    resources[0].uRes.stTheme.hFirstElementOpt=&part;
    part.uRes.pstPtr=&first;
    first.Id=0x4c0031;
    first.eType=TYPE_SAMPLE;
    first.uRes.stSample.bStream=1;
    first.uRes.stSample.eZip=SAMPLE_ADPCM;

    assert(!_putenv_s("OSO_SCENE_AUDIO","") && !theme() && !oso_audio_log);
    oso_audio_disabled=0;
    assert(!_putenv_s("OSO_SCENE_AUDIO",argv[1]));
#define DENY(test,field,bad,good) do { field=bad; assert(!(test)); field=good; } while (0)
    DENY(theme(),seat,0,4);
    DENY(theme(),seat,5,4);
    DENY(theme(),paired,0,1);
    DENY(theme(),epoch,0,3);
    DENY(theme(),token,2,1);
    DENY(theme(),tick,242,250);
    DENY(theme(),tick,612,250);
    DENY(theme(),g_stEngineStructure.szLevelName,"Bast_22","Bast_20");
    DENY(theme(),GAM_g_bInGameMenu,1,0);
    DENY(theme(),locked,0,1);
    DENY(theme(),active,0,1);
    DENY(theme(),linked,&thx,&sbire);
    DENY(theme(),fake_actors.d_ArrayElement[0].hSuperObject,NULL,&sbire);
    DENY(theme(),message,51,11);
    DENY(theme(),tree[69].uParam.lValue,12,11);
    DENY(theme(),tree[79].uParam.pSoundEvent,sounds+1,sounds);
    DENY(theme(),sounds[0].Id,0x3d0003,0x4d0005);
    DENY(theme(),first.Id,0x4c0032,0x4c0031);
    assert(!oso_scene_audio_begin(&sbire,tree+189,NULL,sounds));
    current=clips;
    DENY(anim(1),events[0].uwFrameNumber,9,8);
    DENY(anim(1),entries[0].ulBinaryEventId,0,0x3d0000);
    DENY(anim(1),resources[1].eType,TYPE_SEQUENCE,TYPE_SAMPLE);
    DENY(anim(1),tree[75].uParam.tdxstHandleToState,clips+1,clips);
    DENY(anim(3),sounds[3].uParams.stStop.uEvt.pstPtr,sounds,sounds+2);
    assert(!anim(5) && !oso_audio_log);

    /* A reused theme can return a handle without any new driver call.
     * A rejected PCM attempt and a pre-driver rejection differ as well. */
    {
        char line[256];
        oso_audio_log=tmpfile();
        assert(oso_audio_log && theme());
        oso_scene_audio_end(1);
        assert(anim(1));
        oso_scene_audio_driver(1,resources+1,0);
        oso_scene_audio_end(SND_C_EVT_FAILED);
        assert(anim(2));
        oso_scene_audio_end(SND_C_EVT_FAILED);
        rewind(oso_audio_log);
        assert(fgets(line,sizeof line,oso_audio_log) && strstr(line,"THEME 1 NONE 0"));
        assert(fgets(line,sizeof line,oso_audio_log) && strstr(line,"PLAY 0 PCM 0"));
        assert(fgets(line,sizeof line,oso_audio_log) && strstr(line,"PLAY 0 NONE 0"));
        assert(!fclose(oso_audio_log));
        oso_audio_log=NULL;
    }

    /* A wrong sample, duplicate or nested driver return cannot credit a cue. */
    assert(theme());
    oso_scene_audio_driver(2,resources,1);
    oso_scene_audio_end(1);
    assert(theme());
    oso_scene_audio_driver(2,&first,1);
    oso_scene_audio_driver(2,&first,1);
    oso_scene_audio_end(1);
    assert(theme() && !anim(1));
    oso_scene_audio_end(1);
    assert(ftell(oso_audio_log)==0);
    assert(theme());
    oso_scene_audio_driver(3,&first,1);
    oso_scene_audio_end(1);
    for (int i=1;i<10;i++) {
        tick+=32;
        g_stEngineStructure.stEngineTimer.ulTrameNumber+=32;
        play(i);
    }
    assert(!fclose(oso_audio_log));
    oso_audio_log=NULL;
    assert(!theme() && !oso_audio_log); /* Existing file: no overwrite or append. */
    oso_audio_disabled=0;
    assert(!_putenv_s("OSO_SCENE_AUDIO",argv[2]));
    seat=1; epoch=7; arrival=3939; start=4181; tick=4179; token=0;
    current=clips;
    DENY(theme(),paired,0,1);
    DENY(theme(),arrival,0,3939);
    DENY(theme(),tick,4160,4179);
    DENY(theme(),tick,4181,4179);
    DENY(theme(),locked,0,1);
    DENY(theme(),linked,&thx,&sbire);
    DENY(theme(),message,51,11);
    DENY(theme(),first.Id,0,0x4c0031);
    assert(!anim(1) && !oso_audio_log);
    reject_early();

    /* Synthetic two-tick lead, the real request and driver clocks are
     * never replaced by the subsequent MOVIE snapshot. */
    tick=4179; token=0;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=221;
    assert(theme());
    oso_scene_audio_driver(4,&first,1);
    oso_scene_audio_end(1);
    assert(!ftell(oso_audio_log));
    tick=4196; token=3939;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=237;
    DENY(anim(1),paired,0,1);
    DENY(anim(1),start,4182,4181);
    assert(!ftell(oso_audio_log));
    play(1);
    for (int i=2;i<10;i++) {
        tick+=32;
        g_stEngineStructure.stEngineTimer.ulTrameNumber+=32;
        play(i);
    }
    assert(!fclose(oso_audio_log));
    puts("PASS isolated scene audio adapter");
    return 0;
}
