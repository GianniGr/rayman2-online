/* x86 native layout, signed SNA state order piped in by teensie_animation_profiles. */
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "GAM/GAM_types.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/PlayAnim.h"
#include "HIE/HieSpObj.h"
#include "oso_interaction_policy.h"
#include "oso_world_ref.h"
typedef HIE_tdstSuperObject SO;
static SO world,actor,*gp_stDynamicWorld=&world;
static POS_tdstCompletePosition root;
static struct tdstStandardGame_ st;
static struct tdst3dData_ data;
static tdstEngineObject obj;
static tdstState states[21];
static tdstAnim3d clips[21];
static tdstObjectsTablesList objects;
static tdstObjectsTableElement meshes[40];
static tdstElement3d elts[45];
static struct { int xDemoMode,eEngineMode; char szLevelName[24]; } engine;
static int guest,paused,reconnect,draws;
static unsigned long tick=21,epoch=9;
static char level[24],line[256];
static unsigned drawn,prepared;
#define g_stEngineStructure engine
#define E_EM_ModePlaying 1
static const char *oso_world_line(void) { return line; }
static const char *oso_level(void) { return level; }
#define oso_seat() guest
static unsigned long oso_snapshot_tick(void) { return tick; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
#define oso_party_paused() paused
#define oso_reconnecting() reconnect
void __cdecl PLA_fn_vInitAllChildInHeapNewAnim(SO *so,tdstAnim3d *a,unsigned short f)
{
    assert(so==&actor && f<a->uwNumberOfFrames);
    prepared=((unsigned)a->uwNumOfA3dGENERAL<<16)|(f+1u);
}
void __cdecl PLA_fn_vDoFrame(tdstAnim3d *a,unsigned short f,SO *so)
{
    assert(so==&actor && !data.stFrame3d.ucMatrixUpdated);
    drawn=((unsigned)a->uwNumOfA3dGENERAL<<16)|(f+1u);
    assert(prepared==drawn);
    ++draws;
}
#include "cast_helpers.inc"
#include "oso_teensie_animation.h"
#include "cast_parser.inc"

static void encode(OsoEntity *e)
{
    int len,truncated=0;
    char item[128];
    do {
#include "cast_formatter.inc"
    } while (0);
    assert(!truncated && len>0 && len<(int)sizeof item);
    sprintf(line,"WORLD %lu 3 3 1 0%s",tick,item);
}

static void check_packet(unsigned sample,const char *family,const char *model)
{
    OsoEntity e,src={0};
    long hp[2],n,partial;
    unsigned long stamp;
    int before=draws;
    src.id=st.otObjectPersonalType+1;
    strcpy(src.family,family);
    strcpy(src.model,model);
    src.flags=st.ucPlatFormType ? 110 : 14;
    src.maximum=st.ucPlatFormType ? 98 : 3;
    src.cast_pose=sample;
    assert(oso_teensie_wire(&src,sample));
    /* A late interaction takes precedence even after a pose was staged. */
    src.interaction=7;
    encode(&src);
    assert(oso_decode_world(line,&e,hp,&stamp,&n,&partial) && e.interaction==7 && !e.cast_pose);
    src.interaction=0;
    encode(&src);
    assert(oso_decode_world(line,&e,hp,&stamp,&n,&partial));
    assert(stamp==tick && n==1 && !partial && e.cast_pose==sample && !e.interaction);
    assert(e.maximum==src.maximum);
    guest=1+(int)(tick%4);
    /* A guest can arrive with the original pose and no preceding clip. */
    data.h_CurrentState=data.h_WantedState=states;
    data.stFrame3d.p_stAnim=clips;
    data.stFrame3d.uwFrameNumber=0;
    data.stFrame3d.ucMatrixUpdated=1;
    data.uwCurrentFrame=15;
    actor.ulFlags=HIE_C_Flag_ulHidden;
    assert(oso_teensie_draw(&actor,e.cast_pose,line,stamp,partial));
    assert(drawn==sample && draws==before+1 && !actor.ulFlags);
    assert(oso_teensie_owns_animation(&actor));
    assert(data.h_CurrentState==states && data.h_WantedState==states && data.uwCurrentFrame==15);
    assert(!oso_teensie_sample(&actor));
    ++tick;
    assert(oso_teensie_owns_animation(&actor));
}

static void invalid(void)
{
    unsigned ok=((unsigned)clips[1].uwNumOfA3dGENERAL<<16)|1u;
    int before=draws;
    char expanded[256],ref[80];
    OsoEntity e;
    long hp[2],n,partial;
    unsigned long stamp;
    tdstAnim3d foreign=clips[1];
    guest=3;
    sprintf(ref,"WREF %lu %lu 3 3 1 0 .",tick,tick-1);
    assert(oso_world_expand(expanded,sizeof expanded,ref,line,tick-1,tick));
    assert(oso_decode_world(expanded,&e,hp,&stamp,&n,&partial) && stamp==tick && e.cast_pose==drawn);
    strcpy(strrchr(expanded,',')+1,"65537");
    assert(!oso_decode_world(expanded,&e,hp,&stamp,&n,&partial));
    strcpy(strrchr(expanded,',')+1,"7");
    assert(oso_decode_world(expanded,&e,hp,&stamp,&n,&partial) && e.interaction==7 && !e.cast_pose);
    assert(!oso_teensie_draw(&actor,ok,line,tick,1));
    assert(!oso_teensie_draw(&actor,ok,line,tick-1,0));
    assert(!oso_teensie_draw(&actor,ok,"WORLD",tick,0));
#define DENY(v) assert(!oso_teensie_draw(&actor,v,line,tick,0))
    DENY(0); DENY(ok-1); DENY(ok+clips[1].uwNumberOfFrames); DENY(UINT32_MAX);
    paused=1; DENY(ok); paused=0;
    reconnect=1; DENY(ok); reconnect=0;
    epoch=0; DENY(ok); epoch=9;
    guest=0; DENY(ok); guest=1;
    st.ucMiscFlags=30; DENY(ok); st.ucMiscFlags=14;
    ++st.otObjectModelType; DENY(ok); --st.otObjectModelType;
    ++st.otObjectPersonalType; DENY(ok); --st.otObjectPersonalType;
    ++data.ulNumberOfChannels; DENY(ok); --data.ulNumberOfChannels;
    --objects.wNumberOfElement; DENY(ok); ++objects.wNumberOfElement;
    clips[1].d_stMorphDataArray=(void *)&st; DENY(ok); clips[1].d_stMorphDataArray=NULL;
    ++clips[1].uwNumberOfFrames; DENY(ok); --clips[1].uwNumberOfFrames;
    ++clips[1].ucMaxNumberOfElements; DENY(ok); --clips[1].ucMaxNumberOfElements;
    ++level[0]; DENY(ok); --level[0];
    assert(draws==before);
    guest=0;
    data.stFrame3d.p_stAnim=&foreign;
    data.stFrame3d.uwFrameNumber=0;
    assert(!oso_teensie_sample(&actor));
    actor.ulFlags=HIE_C_Flag_ulHidden;
    data.stFrame3d.p_stAnim=NULL;
    assert(oso_teensie_sample(&actor)==OSO_TEENSIE_HIDDEN);
    actor.ulFlags=0;
    guest=4;
    assert(oso_teensie_draw(&actor,OSO_TEENSIE_HIDDEN,line,tick,0));
    assert(actor.ulFlags==HIE_C_Flag_ulHidden && draws==before);
    assert(oso_teensie_owns_animation(&actor));
    guest=2; assert(!oso_teensie_owns_animation(&actor)); guest=4;
    reconnect=1; assert(!oso_teensie_owns_animation(&actor)); reconnect=0;
    ++level[0]; assert(!oso_teensie_owns_animation(&actor)); --level[0];
    ++epoch; assert(!oso_teensie_owns_animation(&actor));
    tick+=42;
    assert(oso_teensie_draw(&actor,ok,line,tick,0));
    assert(drawn==ok && !actor.ulFlags);
    paused=1;
    assert(oso_teensie_owns_animation(&actor));
    DENY(ok+1);
    paused=0;
    assert(oso_teensie_draw(&actor,ok,line,tick,0));
    assert(drawn==ok && draws==before+2);
    oso_teensie_owner=NULL;
    assert(!oso_teensie_owns_animation(&actor));
}

int main(void)
{
    int uid,family,model,platform,size,channels,table,count,id,frames,rate,elements,maps=0;
    engine.eEngineMode=E_EM_ModePlaying;
    actor.ulTypeOfLinkedObject=HIE_C_ulActor;
    actor.hLinkedObject.p_Void=&obj;
    actor.hFatherDyn=&world;
    actor.hGlobalMatrix=actor.hLocalMatrix=&root;
    st.h_SuperObject=&actor;
    st.ucMiscFlags=14;
    obj.h_StandardGame=&st;
    obj.h_3dData=&data;
    data.stFrame3d.p_stArrayOfElts3d=elts;
    data.h_InitialObjectsTable=data.h_CurrentObjectsTable=&objects;
    objects.d_stObjectsTable=meshes;
    data.h_InitialState=data.h_CurrentState=states;
    while (scanf("%23s%d%d%d%d%d%d%d%d",level,&uid,&family,&model,&platform,&size,
                 &channels,&table,&count)==9) {
        assert(count>1 && count<=21);
        strcpy(engine.szLevelName,level);
        st.otObjectPersonalType=uid-1;
        st.otObjectFamilyType=family;
        st.otObjectModelType=model;
        st.ucPlatFormType=(unsigned char)platform;
        data.ulNumberOfChannels=channels;
        data.wSizeOfArrayOfElts3d=(unsigned short)size;
        objects.wNumberOfElement=(unsigned short)table;
        for (int i=0;i<count;i++) {
            tdstState *next=i+1<count ? states+i+1 : NULL;
            memcpy(states+i,&next,sizeof next);
            assert(scanf("%d%d%d%d",&id,&frames,&rate,&elements)==4);
            states[i].p_stAnim=clips+i;
            clips[i].uwNumOfA3dGENERAL=(unsigned short)id;
            clips[i].uwNumberOfFrames=(unsigned short)frames;
            clips[i].ucFrameRate=(unsigned char)rate;
            clips[i].ucMaxNumberOfElements=(unsigned char)elements;
            for (int j=0;j<i;j++)
                if (clips[j].uwNumOfA3dGENERAL==id) states[i].p_stAnim=states[j].p_stAnim;
        }
        for (int i=count-1;i>=0;i--) {
            for (unsigned f=0;f<clips[i].uwNumberOfFrames;f++) {
                unsigned sample;
                guest=0;
                data.stFrame3d.p_stAnim=states[i].p_stAnim;
                data.stFrame3d.uwFrameNumber=(unsigned short)f;
                data.uwCurrentFrame=clips[i].uwNumberOfFrames;
                sample=oso_teensie_sample(&actor);
                assert(sample==(((unsigned)clips[i].uwNumOfA3dGENERAL<<16)|(f+1u)));
                check_packet(sample,platform ? "ptizetre_cine" : "ptizetre",
                             platform ? "SDZ_Pitizetre_C" : "ARG_Ptizetre");
            }
        }
        invalid();
        maps++;
    }
    assert(maps==11);
    printf("PASS %d maps, %d encoded poses + %d redraws, WREF, late guests, guards\n",
           maps,draws-2*maps,2*maps);
}
