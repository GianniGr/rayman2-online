/* Run with python -B -m view.learn_children_profiles in an MSVC x86 shell.
 * Real PLA state selection, clock, forced-frame handling and PC structures.
 * Synthetic actors, network acceptance, hierarchy, events and renderer. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#pragma warning(push,0)
#include "GAM/PlayAnim.h"
#include "GAM/GAM_globals.h"
#include "HIE/HieSpObj.h"
#include "MTH/MTH3D.h"
#include "AI/AI_types.h"
#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"
#include "../actors/oso_controls.h"
#pragma warning(pop)

GAM_tdstEngineStructure g_stEngineStructure;
unsigned char GAM_g_bInGameMenu;
HIE_tdstSuperObject root,child,movie,*gp_stDynamicWorld=&root;
static tdstEngineObject object;
static struct tdstStandardGame_ st;
static struct tdst3dData_ data;
static tdstObjectsTablesList objects;
static tdstObjectsTableElement elements[27];
static tdstArray cast;
static AI_tdstMind mind;
static AI_tdstDsgMem mem;
static tdstElement3d elts[15];
static tdstState states[12];
static tdstAnim3d anim[7];
static POS_tdstCompletePosition matrix;
static struct { HIE_tdstSuperObject *babies; } oso_lm={&child};
static const struct { int clip,frames,elements,events,repeats,next; } pc[]={
#include "clips.inc"
};
static int local,paired=1,paused,retry,stalled,missing;
static unsigned long tick=5521,start=5521,epoch=1,token=18,controller=51;
static const char *map="Learn_10";
static unsigned transitions,draws,prepared,events;
static MS_tdxHandleToStandardGame oso_std(HIE_tdstSuperObject *so)
{ return so==&child ? &st : NULL; }
#define oso_seat() local
#define oso_learn_movie_prompt() (controller==51 && token)
static unsigned long oso_snapshot_tick(void) { return tick; }
#define oso_snapshot_epoch() epoch
#define oso_scene_id() token
#define oso_level() map
#define oso_party_paused() paused
#define oso_reconnecting() retry
#define oso_link_stalled() stalled
#define oso_director_map_equal(a,b) (!_stricmp(a,b))
static int oso_movie_snapshot(unsigned long actor,unsigned long *first)
{
    *first=start;
    return paired && controller==actor;
}
static HIE_tdstSuperObject *oso_ly_find(long id,long family,long model,const char *name)
{
    if (missing==id) return NULL;
    if (id==50 && family==21 && model==30 && !strcmp(name,"SUN_3B_Gbx_THX01")) return &child;
    if (id==51 && family==20 && model==29 && !strcmp(name,"SUN_THX_3B_Globox")) return &movie;
    return NULL;
}
static AI_tdstMind *oso_mine_movie_mind(void *o,int n,int f,int t,int b,int s)
{ return o==&movie && n==9 && !f && !t && b==120 && s==4147 ? &mind : NULL; }
static int oso_ly_value(void *m,int i,int o,int t,int v)
{ return m==&mind && i==49 && o==2384 && t==5 && v==1092; }
static const char *oso_poloc_field(void *m,int i,int t,int s)
{ return m==&mind && !i && t==18 && s==88 ? (char *)&cast : NULL; }

/* Bound the native state player at its external calls. No sound, game
 * initialization, device access or network functions are linked. */
#define g_ulCurrentTimerCount GAM_g_ulAccumulatedTime
#define g_bAnimConstantSpeed 0
#define fn_hGetNextStateInState(s) ((s)->h_NextState)
#define fn_v3dDataSetFrameRate(d,v) ((d)->ucFrameRate=(v))
#define fn_scGetSpeedInState(s) ((s)->scSpeedAnim)
#define fn_hIfExistTransitionalWithTargetState(s,t) NULL
#define fn_hIfExistProhibitedState(s,t) 0
#define fn_hGetStateToGoInTransition(t) NULL
#define fn_ucGetLinkingTypeInTransition(t) 0
#define PLA_fn_vStopCurrentMorphAnim(o) (++transitions)
#define fn_vPlayLastEventsBeforeRestart(o) ((void)0)
#define fn_vDesInitAllEvents(o,s,b) ((void)0)
#define fn_vUpdateCurrentActivationForCharacter(o) ((void)0)
#define fn_vInitAllEvents(o,f) ((void)0)
#define fn_p_GetEventsAddress(a,f,h) NULL
#define GAM_fn_ucGetTypeOfEvent(e) 0
#define GAM_fn_ucGetFirstCallOfEvent(e) 0
#define fn_vPlayEventsSinceLastOneNoLoop(o) (++events)
#define fn_vTransferSpeedInformationPLA_DNM(o,f) ((void)0)
#define POS_fn_vSetTranslationVector(m,p) ((void)(m))
#define POS_fn_vMulMatrixMatrix(a,b,c) ((void)0)
#define fn_vAllocArrayOfElts3d(d,n) do { assert((n)<=15); if ((n)>(d)->wSizeOfArrayOfElts3d) \
    (d)->wSizeOfArrayOfElts3d=(n); } while (0)
void PLA_fn_vInitAllChildInHeapNewAnim(HIE_tdstSuperObject *actor,tdstAnim3d *a,unsigned short f)
{
    assert(actor==&child && a==data.h_CurrentState->p_stAnim && f<a->uwNumberOfFrames);
    assert(a->ucMaxNumberOfElements<=data.wSizeOfArrayOfElts3d);
    data.stFrame3d.p_stAnim=a;
    data.stFrame3d.uwFrameNumber=f;
    ++prepared;
}
void PLA_fn_vDoFrame(tdstAnim3d *a,unsigned short f,HIE_tdstSuperObject *actor)
{
    assert(actor==&child && a==data.stFrame3d.p_stAnim && f==data.stFrame3d.uwFrameNumber);
    assert(++draws==prepared);
}
#include "native.inc"
#include "oso_learn_children.h"

static void setup(void)
{
    assert(sizeof(void *)==4 && sizeof(tdstState)==44 && sizeof(tdstAnim3d)==28);
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    GAM_g_ulAccumulatedTime=92000;
    child.hLinkedObject.p_stCharacter=&object;
    child.hGlobalMatrix=child.hLocalMatrix=&matrix;
    root.hGlobalMatrix=&matrix;
    child.hFatherDyn=&root;
    object.h_3dData=&data;
    st.ucMiscFlags=46;
    mind.p_stDsgMem=&mem;
    mem.p_cDsgMemBuffer=(char *)&cast;
    cast.eType=eDsgVarType_Perso;
    cast.ucMaxSize=20;
    cast.d_ArrayElement[0].hSuperObject=&child;
    objects.wNumberOfElement=27;
    objects.d_stObjectsTable=elements;
    data.h_CurrentObjectsTable=data.h_InitialObjectsTable=&objects;
    data.ulNumberOfChannels=29;
    data.hMorphChannelList=(void *)&matrix;
    data.stFrame3d.p_stArrayOfElts3d=elts;
    data.wSizeOfArrayOfElts3d=9;
    for (int i=0;i<12;i++) {
        tdstAnim3d *a=anim+(pc[i].clip-328);
        states[i].p_stAnim=a;
        states[i].scSpeedAnim=30;
        states[i].ucRepeatAnimation=(unsigned char)pc[i].repeats;
        LST2_M_StaticGetNextElement(&states[i])=i<11 ? states+i+1 : NULL;
        states[i].h_NextState=pc[i].next<0 ? NULL : states+pc[i].next;
        a->uwNumberOfFrames=(unsigned short)pc[i].frames;
        a->uwNumOfA3dGENERAL=(unsigned short)pc[i].clip;
        a->ucMaxNumberOfElements=(unsigned char)pc[i].elements;
        a->ucNumberOfEvents=(unsigned char)pc[i].events;
        a->ucFrameRate=30;
    }
    data.h_InitialState=data.h_CurrentState=data.h_WantedState=states;
    data.stFrame3d.p_stAnim=anim;
    data.ucFrameRate=30;
}

static void vetoes(void)
{
    unsigned sample=oso_pack_anim(334,80,150);
    unsigned before=draws;
#define VETO(field,value) do { (field)=(value); assert(!oso_learn_children_apply(tick,sample)); } while (0)
    VETO(local,0); VETO(local,5); local=2;
    VETO(controller,49); VETO(controller,57); VETO(controller,67); controller=51;
    VETO(missing,50); VETO(missing,51); missing=0;
    VETO(map,"Learn_30"); map="Learn_10";
    VETO(paired,0); paired=1;
    VETO(start,tick+1); VETO(start,0); start=5521;
    VETO(epoch,0); epoch=1;
    VETO(token,0); token=18;
    VETO(paused,1); paused=0;
    VETO(retry,1); retry=0;
    VETO(stalled,1); stalled=0;
    VETO(GAM_g_bEngineFrozen,1); GAM_g_bEngineFrozen=0;
    VETO(GAM_g_bInGameMenu,1); GAM_g_bInGameMenu=0;
    VETO(child.hFatherDyn,NULL); child.hFatherDyn=&root;
    VETO(child.hLocalMatrix,NULL); child.hLocalMatrix=&matrix;
    VETO(st.ucMiscFlags,3); st.ucMiscFlags=14;
    VETO(cast.d_ArrayElement[0].hSuperObject,&movie); cast.d_ArrayElement[0].hSuperObject=&child;
    VETO(data.ulNumberOfChannels,15); data.ulNumberOfChannels=29;
    VETO(objects.wNumberOfElement,26); objects.wNumberOfElement=27;
    VETO(anim[6].ucMaxNumberOfElements,16); anim[6].ucMaxNumberOfElements=15;
    VETO(data.uwForcedFrame,40); data.uwForcedFrame=0;
    assert(!oso_learn_children_apply(tick-1,sample) && !oso_learn_children_apply(tick+1,sample));
    assert(!oso_learn_children_apply(tick,0) && !oso_learn_children_apply(tick,334u<<16));
    assert(!oso_learn_children_apply(tick,(334u<<16)+151) && !oso_learn_children_apply(tick,0xffffffffu));
    assert(!oso_learn_children_apply(tick,(335u<<16)+1) && draws==before);
#undef VETO
}

static void advance(void)
{
    if (!data.ucFlagEndState)
        assert(PLA_fn_bDoAnimPlayerForCharacter(&child,FALSE,FALSE));
}

/* Replay measured cue ticks with a synthetic 16 ms clock. The exact
 * intervening frame numbers were not recorded. Give an independent guest
 * every third update and replace its actor during the final morph. */
static void replay(void)
{
    static const struct { unsigned long tick; int state; } cues[]={
        {5522,2},{5960,2},{6023,4},{6148,1},{6622,0},{7344,5},{7440,6}
    };
    struct tdst3dData_ host,guest,initial;
    unsigned seen=0,accepted=0;
    memset(&data,0,sizeof data);
    setup();
    data.ulStartTime=GAM_g_ulAccumulatedTime;
    initial=host=guest=data;
    for (tick=5521;tick<8088;tick++) {
        GAM_g_ulAccumulatedTime+=16;
        local=0;
        data=host;
        advance();
        for (unsigned j=0;j<sizeof cues/sizeof cues[0];j++)
            if (tick==cues[j].tick)
                assert(PLA_fn_bSetNewState(&child,states+cues[j].state,FALSE,FALSE,FALSE));
        unsigned sample=oso_learn_children_pose();
        assert(sample);
        host=data;
        local=3;
        data=guest;
        advance();
        if (tick==7542) {
            data=initial;
            ++epoch;
            assert((sample>>16)==334 && (sample&65535u)>40);
        }
        if (!(tick%3)) {
            assert(oso_learn_children_apply(tick,sample));
            assert(data.stFrame3d.p_stAnim==host.stFrame3d.p_stAnim &&
                   data.stFrame3d.uwFrameNumber==host.stFrame3d.uwFrameNumber);
            seen|=1u<<((sample>>16)-328);
            ++accepted;
        }
        guest=data;
    }
    assert(seen==127 && accepted==855 && host.ucFlagEndState && guest.ucFlagEndState);
    assert(data.stFrame3d.uwFrameNumber==149);
    token=0;
    assert(!oso_learn_children_apply(tick,oso_pack_anim(328,0,56)));
    puts("REPLAY: 855/855 sampled ticks, 7 clips, join during 334, held final frame, release");
}

int main(void)
{
    setup();
    /* No local I3 and no mailbox: WORLD discards the family before applying
     * motion. Even 60 native steps leave the guest in the initial loop. */
    assert(!oso_replicated_family("3bebe_globox_ci"));
    data.ulStartTime=GAM_g_ulAccumulatedTime;
    for (int i=0;i<60;i++) {
        GAM_g_ulAccumulatedTime+=16;
        assert(PLA_fn_bDoAnimPlayerForCharacter(&child,FALSE,FALSE));
        assert(data.stFrame3d.p_stAnim==anim);
    }
    puts("BEFORE: missing local #51 trigger -> 60/60 steps on 328; no 330");
    vetoes();
    unsigned ordinary=events;
    unsigned count=0;
    /* Full track, with an in-progress first sample and the natural 331 tail. */
    int track[]={2,4,1,9,10,5,6};
    for (unsigned j=0;j<sizeof track/sizeof track[0];j++) {
        int i=track[j];
        tdstAnim3d *a=states[i].p_stAnim;
        if (i==6) st.ulCustomBits=GAM_C_CustBitNoAI;
        for (int f=j ? 0 : 13;f<pc[i].frames;f++) {
            unsigned sample=oso_pack_anim(pc[i].clip,f,pc[i].frames);
            unsigned previous=transitions;
            ++tick;
            GAM_g_ulAccumulatedTime+=34;
            assert(oso_learn_children_apply(tick,sample));
            assert(data.stFrame3d.p_stAnim==a && data.stFrame3d.uwFrameNumber==f);
            assert(data.h_CurrentState->p_stAnim==a && !data.uwForcedFrame);
            assert(transitions==previous+(f==(j ? 0 : 13)));
            if (i==9) assert(data.h_CurrentState==states+9);
            unsigned before=draws;
            assert(oso_learn_children_apply(tick,sample) && draws==before);
            assert(!oso_learn_children_pose());
            local=0;
            data.uwCurrentFrame=a->uwNumberOfFrames;
            assert(oso_learn_children_pose()==sample);
            local=2;
            ++count;
        }
    }
    assert(events==ordinary && transitions==7 && count==377);
    puts("AFTER: 377 poses; 7 native clip changes; duplicate, stale and wrong-cast vetoes passed");
    replay();
    return 0;
}
