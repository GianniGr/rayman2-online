/* Compile in an empty scratch directory with cl /D_CRT_SECURE_NO_WARNINGS.
 * Exercise the production codec and ledger against a tiny synthetic hierarchy. */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "../world/oso_credit_ledger.h"
#include "../world/oso_interaction_policy.h"
#define E_EM_ModePlaying 1
#define E_EM_ModeChangeLevel 2
#define GAM_C_Active 1
#define GAM_C_DesactivateAtAll 2
#define GAM_C_Always 4
#define OI_Always 99
#define OI_NeverBackWhenTaken 5
#define OI_WhenPlayerIsDead 2
#define OI_WhenMapJustLoaded 3
#define C_AlwaysObjectType 65536
#define OSO_CP_ENEMY 1
#define OSO_CREDIT_H 1
#define eDsgVarType_Boolean 0
#define eDsgVarType_Integer 5
#define eDsgVarType_IntegerArray 21
typedef struct { unsigned eType; unsigned char ucMaxSize; unsigned d_ArrayElement[45]; } tdstArray;
#define M_ARRAY_TYPE(a) ((a)->eType)
#define M_ARRAY_SIZE(a) ((a)->ucMaxSize)
#define M_ARRAY_ELEMENT(a,n) (&(a)->d_ArrayElement[n])
typedef struct { unsigned eSaveType, eDsgVarTypeId, ulOffsetInDsgMem; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { char *p_cDsgMemBuffer; AI_tdstDsgVar **p_p_stDsgVar; } AI_tdstDsgMem;
typedef struct { AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { unsigned char width[256],type[256],save[256]; unsigned values[256]; } OsoCreditVars;
static unsigned mock_cage_key=840;
typedef struct { int otObjectPersonalType,otObjectFamilyType,otObjectModelType,
                     ucMiscFlags,eInitFlagWhenDeadOrTaken,ucHitPoints,ucHitPointsMax,ucHitPointsMaxMax; } Std,*MS_tdxHandleToStandardGame;
typedef struct { Std *h_StandardGame; int h_3dData; Brain *h_Brain; } tdstEngineObject;
typedef struct Node {
    struct Node *hFirstElementDyn,*hNextBrotherDyn;
    tdstEngineObject *obj;
} HIE_tdstSuperObject;
static HIE_tdstSuperObject *gp_stDynamicWorld,*gp_stInactiveDynamicWorld;
static struct { char szLevelName[32]; int eEngineMode; } g_stEngineStructure={"Water_10",1};
static int seat;
static OsoCredit credit;
#define oso_credit credit
#define oso_seat() seat
#define oso_std(so) ((so)->obj->h_StandardGame)
#define HIE_fn_hGetSuperObjectObject(so) ((so)->obj)
#define HIE_fn_SO_bIsSuperimposed(so) 0
#define oso_type_label(f,i,m) strcpy(f,(i)==3 ? ((m) ? "GlobalActorMode" : "World") : \
    (i)==4 ? "Mob" : ((i)==1 || (i)==9) ? "Lums" : "Cage")
#define oso_life_slot(so) 0
#define oso_scale_type(level,id,f,m) (!strcmp(f,"Mob") ? ((id)==6 ? 2 : 1) : 0)
#define fn_vStandardGameSetHitPoints(s,hp) ((s)->ucHitPoints=(hp))
static unsigned restored_hp,restored_max;
void oso_restore_enemy_fraction(void *s,unsigned hp,unsigned maximum)
{
    assert(s);
    restored_hp=hp;
    restored_max=maximum;
}
static HIE_tdstSuperObject *mock_switch;
static unsigned long mock_flags;
static int mock_profile_blocked;
#define GAM_C_CustBitAIUser1 (1ul<<27)
#define fn_ulStandardGameGetCustomBits(s) mock_flags
int oso_cp_switch_allowed(void *so,unsigned index)
{
    return so==mock_switch && index==6 && !mock_profile_blocked;
}
int oso_cp_switch_bound(void *so) { return oso_cp_switch_allowed(so,6); }
static int oso_linked_button(void *so,unsigned index) { return oso_cp_switch_allowed(so,index); }
void oso_cp_switch_restored(void *so,unsigned index)
{
    assert(oso_cp_switch_allowed(so,index));
    mock_flags=oso_switch_signal(mock_switch->obj->h_Brain->p_stMind->p_stDsgMem->p_cDsgMemBuffer[6],
                                 mock_flags,GAM_C_CustBitAIUser1);
}
static HIE_tdstSuperObject *mock_world;
static HIE_tdstSuperObject *oso_credit_world(void) { return mock_world; }
static unsigned mock_award=5,mock_weight=5,mock_total=45,mock_profile=50;
static unsigned mock_key=411;
static HIE_tdstSuperObject *second_bundle;
static unsigned second_award,second_hint;
static unsigned oso_lum_key(HIE_tdstSuperObject *so) { assert(so); return so==second_bundle ? 401 : mock_key; }
static unsigned oso_yellow_award(unsigned long id) { return id==58 ? second_award : id==57 || id==81 ? mock_award : 0; }
static unsigned oso_yellow_total(void) { return mock_total; }
static void oso_set_yellow_total(unsigned total) { mock_total=total; }
static void oso_set_yellow_award(unsigned long id,unsigned value) {
    if (id==58) second_award=value;
    else { assert(id==57 || id==81); mock_award=value; }
}
static unsigned oso_lum_weight(HIE_tdstSuperObject *so) { assert(so); return mock_weight; }
static unsigned oso_native_lum_count(HIE_tdstSuperObject *so,unsigned *total,long *id)
{
    if (!mock_world || (so!=second_bundle && oso_std(so)->otObjectPersonalType!=56 && oso_std(so)->otObjectPersonalType!=80)) return 256;
    *total=so==second_bundle ? second_hint : mock_profile;
    *id=3;
    return (unsigned char)mock_world->obj->h_Brain->p_stMind->p_stDsgMem->p_cDsgMemBuffer[13];
}
static void oso_credit_vars(HIE_tdstSuperObject *so,OsoCreditVars *vars)
{
    (void)so;
    memset(vars,0,sizeof *vars);
    if (so==mock_world) {
        vars->width[6]=vars->width[67]=4;
        vars->width[20]=vars->width[45]=vars->width[46]=vars->width[49]=vars->width[50]=1;
        return;
    }
    if (so && (oso_std(so)->eInitFlagWhenDeadOrTaken==OI_WhenPlayerIsDead ||
               oso_std(so)->eInitFlagWhenDeadOrTaken==OI_WhenMapJustLoaded)) {
        vars->type[0]=eDsgVarType_Integer;
        vars->values[0]=mock_cage_key;
    }
    vars->width[0]=1;
    vars->width[1]=2;
    vars->width[2]=4;
}
#define oso_lum_contacts() credit.lums
#define oso_cage_contacts() credit.cages
#define oso_yellow_count() credit.yellow
#define oso_restore_credit(l,c,y,ids,n) oso_credit_load(&credit,l,c,y,ids,n)
#define fn_vKillEngineObjectNotAlways(obj) ((obj)->h_StandardGame->ucMiscFlags=2)
/* Minimal SAI list fixture, mirroring the engine's SAI_types.h constants. */
#define SAI_eAllSaveMask 0x03c0
#define SAI_C_TypesFlags 0xfc00
#define SAI_eType1 0x8000
#define SAI_eType8 0x1000
#define SAI_eType16 0x2000
#define SAI_eType32 0x3000
#define SAI_eType64 0x4000
#define SAI_eTypeXX 0x5000
#define SAI_ePlayerSaveCurrentValue 0x80
#define SAI_eLevelSaveCurrentValue 0x200
#define SAI_ePlayerSaveTableValue 0x40
#define SAI_eLevelSaveTableValue 0x100
#define SAI_ePlayerSaveMask 0xc0
#define SAI_eLevelSaveMask 0x300
#define SAI_eInitWhenPlayerGameSavedLoaded 4
#define SAI_eInitWhenLevelGameSavedLoaded 8
typedef struct MockEntry {
    struct MockEntry *p_stNextEntry;
    void *p_vDataPointer;
    union {
        unsigned char bytes[8];
        struct { unsigned char ucBitPosition, ucCharData; } stBooleanData;
        struct { unsigned char *p_ucPointer; unsigned ulArraySize; } stArrayData;
    } uData;
    unsigned short eFlags;
    unsigned char ucMemoryLevel;
} MockEntry, *SAI_tdxHandleToListEntry;
static struct { MockEntry *p_stFirstEntry; } SAI_g_stInternalStructure;
#include "oso_checkpoint_state.h"

int main(void)
{
    Std lum={43,1,1,2,0}, cage={44,2,7,2,0};
    tdstEngineObject a={&lum,1}, b={&cage,1};
    HIE_tdstSuperObject x={NULL,NULL,&a}, y={NULL,NULL,&b}, w={&x}, v={&y};
    FILE *f;
    if (GetFileAttributesA("checkpoint-state.bin") != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesA("checkpoint-state.tmp") != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesA("checkpoint-state.log") != INVALID_FILE_ATTRIBUTES) return 2;
    _putenv("OSO_DIR=.");
    {
        OsoFlagFrame frame={0};
        assert(oso_flags_decode(&frame,"FLAGS 19 4294967295 1 255 0 0 1 42"));
        assert(frame.tick==19 && frame.value[0]==UINT32_MAX && frame.value[6]==42);
        assert(!oso_flags_decode(&frame,"FLAGS 20 1 2 0 0 1 1 3"));
        assert(!oso_flags_decode(&frame,"FLAGS 20 1 1 256 0 1 1 3"));
        assert(!oso_flags_decode(&frame,"FLAGS 20 1 1 0 0 1 1 4294967296"));
        assert(!oso_flags_decode(&frame,"FLAGS 20 1 1 0 0 1 1 -1"));
        assert(!oso_flags_decode(&frame,"FLAGS 20 1 1 0 0 1 1 3 4"));
        assert(frame.tick==19 && frame.value[6]==42);
    }
    gp_stDynamicWorld=&w;
    gp_stInactiveDynamicWorld=&v;
    credit.yellow=-1;
    assert(oso_credit_add(&credit,44,1) && oso_credit_add(&credit,45,2));
    assert(oso_checkpoint_capture(920));
    lum.ucMiscFlags=cage.ucMiscFlags=1;
    memset(&credit,0,sizeof credit);
    seat=1;
    assert(!oso_checkpoint_capture(921) && !oso_checkpoint_restore(920));
    seat=0;
    assert(!oso_checkpoint_restore(921));
    g_stEngineStructure.szLevelName[0]='X';
    assert(!oso_checkpoint_restore(920));
    g_stEngineStructure.szLevelName[0]='W';
    cage.otObjectModelType=1;
    assert(!oso_checkpoint_restore(920));
    cage.otObjectModelType=7;
    assert(!credit.lums && !credit.cages && lum.ucMiscFlags==1 && cage.ucMiscFlags==1);
    g_stEngineStructure.szLevelName[0]='w';
    if (!oso_checkpoint_restore(920)) return 73;
    g_stEngineStructure.szLevelName[0]='W';
    assert(credit.lums==1 && credit.cages==1 && credit.yellow==-1);
    assert(!oso_credit_add(&credit,44,1) && !oso_credit_add(&credit,45,2));
    assert(lum.ucMiscFlags==2 && cage.ucMiscFlags==2);
    f=fopen("checkpoint-state.bin","ab");
    assert(f && ftell(f)>=0);
    fputc('!',f); fclose(f);
    assert(!oso_checkpoint_restore(920));
    assert(oso_checkpoint_capture(923));
    f=fopen("checkpoint-state.bin","rb+");
    assert(f && fseek(f,40,SEEK_SET)==0);
    fputc(0,f); fclose(f);
    assert(!oso_checkpoint_restore(923));
    {
        unsigned char bits=0x08, counter=1;
        MockEntry boolean={0}, value={0}, pointer={0};
        SAI_g_stInternalStructure.p_stFirstEntry=&boolean;
        boolean.p_stNextEntry=&value;
        boolean.eFlags=0x8084;
        boolean.uData.stBooleanData.ucBitPosition=3;
        boolean.p_vDataPointer=&bits;
        value.p_stNextEntry=&pointer;
        value.eFlags=0x1108;
        value.uData.bytes[0]=27;
        value.p_vDataPointer=&counter;
        pointer.eFlags=0x7084;
        assert(oso_checkpoint_capture(924));
        bits=0x40;
        value.uData.bytes[0]=4;
        value.eFlags=0x1208;
        assert(!oso_checkpoint_restore(924) && bits==0x40 && counter==1);
        value.eFlags=0x1108;
        assert(oso_checkpoint_restore(924) && bits==0x48 && counter==27);
        f=tmpfile();
        assert(f && oso_saved_transfer(f,"Next",925));
        rewind(f);
        bits=0;
        counter=11;
        assert(!oso_saved_transfer_mode(f,"Next",0,"925") && !bits);
        rewind(f);
        assert(!oso_saved_transfer(f,"Wrong",0) && !bits);
        rewind(f);
        assert(oso_saved_transfer(f,"Next",0) && bits==8 && counter==11);
        fclose(f);
    }
    {
        /* Synthetic quest bit, power mask and level counter. The fourth
         * registration has no typed identity and must never be copied. */
        char live[8]={1,9,0,17,0,0,0,55};
        unsigned char table[8]={0};
        AI_tdstDsgVarInfo info[]={{128,0,0},{128,4,1},{512,5,3}};
        AI_tdstDsgVar model={info,8,3}, *ptr=&model;
        AI_tdstDsgMem mem={live,&ptr};
        AI_tdstMind mind={&mem};
        Brain brain={&mind};
        Std world={2,3,3,1,0}, enemy={5,4,4,1,0,3,5}, boss={6,4,4,1,0,9,9};
        tdstEngineObject actor={&world,1,&brain}, mob={&enemy,1}, guardian={&boss,1};
        HIE_tdstSuperObject z={NULL,NULL,&guardian}, m={NULL,&z,&mob}, g={NULL,&m,&actor};
        MockEntry reg[4]={{0}};
        unsigned offsets[4]={0,1,3,7}, widths[4]={1,2,4,1}, i;
        y.hNextBrotherDyn=&g;
        for (i=0;i<4;i++) {
            reg[i].p_stNextEntry=i==3 ? NULL : &reg[i+1];
            reg[i].p_vDataPointer=live+offsets[i];
            reg[i].uData.stArrayData.p_ucPointer=table+offsets[i];
            reg[i].uData.stArrayData.ulArraySize=widths[i];
            reg[i].eFlags=i==2 ? 0x5208 : 0x5084;
        }
        SAI_g_stInternalStructure.p_stFirstEntry=reg;
        assert(oso_checkpoint_capture(926));
        boss.ucHitPoints=5;
        assert(!oso_checkpoint_capture(927)); /* Pre-boss generation retained. */
        boss.ucHitPoints=9;
        memset(live,0,sizeof live);
        enemy.ucHitPoints=enemy.ucHitPointsMax=10;
        reg[1].uData.stArrayData.ulArraySize=4;
        assert(!oso_checkpoint_restore(926));
        assert(!live[0] && !table[0] && enemy.ucHitPoints==10);
        reg[1].uData.stArrayData.ulArraySize=2;
        assert(oso_checkpoint_restore(926));
        assert(live[0]==1 && live[1]==9 && live[3]==17 && !live[7]);
        assert(!memcmp(live,table,8) && enemy.ucHitPoints==6 && restored_hp==3 && restored_max==5);
        f=tmpfile();
        assert(f && oso_saved_transfer(f,"Next",928));
        rewind(f);
        memset(live,0,sizeof live);
        assert(oso_saved_transfer(f,"Next",0));
        assert(live[0]==1 && live[1]==9 && !live[3] && !live[7]);
        fclose(f);
        boss.ucHitPoints=0;
        boss.ucMiscFlags=2;
        assert(oso_checkpoint_capture(929));
        boss.ucHitPoints=9;
        boss.ucMiscFlags=1;
        assert(oso_checkpoint_restore(929));
        assert(boss.ucHitPoints==0 && boss.ucMiscFlags==2);
    }
    {
        /* A permanent cage returns suppressed. A transient Lum and an
         * uncredited, deactivated cage must remain available on revisit. */
        Std extra={65,2,7,2,OI_NeverBackWhenTaken};
        tdstEngineObject item={&extra,1};
        HIE_tdstSuperObject another={NULL,NULL,&item};
        y.hNextBrotherDyn=&another;
        cage.eInitFlagWhenDeadOrTaken=OI_NeverBackWhenTaken;
        f=tmpfile();
        assert(f && oso_saved_ledger(f,930));
        rewind(f);
        memset(&credit,0,sizeof credit);
        lum.ucMiscFlags=cage.ucMiscFlags=extra.ucMiscFlags=1;
        seat=1;
        assert(!oso_saved_ledger(f,0));
        seat=0;
        cage.otObjectModelType=8;
        assert(!oso_saved_ledger(f,0) && !credit.cages && cage.ucMiscFlags==1);
        rewind(f);
        cage.otObjectModelType=7;
        assert(oso_saved_ledger(f,0));
        assert(!credit.lums && credit.cages==1 && cage.ucMiscFlags==2);
        assert(lum.ucMiscFlags==1 && extra.ucMiscFlags==1);
        assert(!oso_credit_add(&credit,45,2) && oso_credit_add(&credit,44,1));
        fclose(f);
    }
    {
        char live[16+sizeof(tdstArray)]={0}, line[128];
        unsigned char table[sizeof live]={0};
        tdstArray *cells=(tdstArray *)(live+16);
        unsigned indices[]={6,20,45,46,49,50,67}, kinds[]={5,0,2,2,0,0,5};
        unsigned i,offset=0;
        AI_tdstDsgVarInfo info[68]={{0}};
        AI_tdstDsgVar model={info,sizeof live,68}, *ptr=&model;
        AI_tdstDsgMem mem={live,&ptr};
        AI_tdstMind mind={&mem};
        Brain brain={&mind};
        Std world={2,3,3,1,0};
        tdstEngineObject actor={&world,1,&brain};
        HIE_tdstSuperObject g={NULL,NULL,&actor};
        MockEntry reg[7+OSO_WORLD_CELLS]={{0}};
        OsoFlagFrame frame={7,{19,1,10,7,1,0,32}};
        mock_world=&g;
        v.hFirstElementDyn=&g;
        strcpy(g_stEngineStructure.szLevelName,"Bast_10");
        for (i=0;i<7;i++) {
            unsigned index=indices[i];
            info[index].ulOffsetInDsgMem=offset;
            info[index].eDsgVarTypeId=kinds[i];
            info[index].eSaveType=128;
            reg[i].p_stNextEntry=i==6 ? NULL : &reg[i+1];
            reg[i].p_vDataPointer=live+offset;
            reg[i].uData.stArrayData.p_ucPointer=table+offset;
            reg[i].uData.stArrayData.ulArraySize=oso_flag_width[i];
            reg[i].eFlags=0x5084;
            reg[i].ucMemoryLevel=1;
            offset+=oso_flag_width[i];
        }
        info[43].ulOffsetInDsgMem=13;
        info[42].ulOffsetInDsgMem=16;
        info[42].eDsgVarTypeId=eDsgVarType_IntegerArray;
        info[42].eSaveType=128;
        cells->eType=eDsgVarType_Integer;
        cells->ucMaxSize=OSO_WORLD_CELLS;
        reg[6].p_stNextEntry=&reg[7];
        for (i=0;i<OSO_WORLD_CELLS;++i) {
            MockEntry *e=&reg[i+7];
            e->p_stNextEntry=i==OSO_WORLD_CELLS-1 ? NULL : e+1;
            e->p_vDataPointer=M_ARRAY_ELEMENT(cells,i);
            e->uData.stArrayData.p_ucPointer=table+16+i*4;
            e->uData.stArrayData.ulArraySize=4;
            e->eFlags=0x5084;
            e->ucMemoryLevel=1;
            cells->d_ArrayElement[i]=0x80000000u+i;
        }
        SAI_g_stInternalStructure.p_stFirstEntry=reg;
        oso_apply_flags("Bast_10",&frame);
        assert(!live[0]); /* The host never accepts guest progress. */
        seat=1;
        oso_apply_flags("Wrong",&frame);
        assert(!live[0]);
        reg[6].ucMemoryLevel=0;
        oso_apply_flags("Bast_10",&frame);
        assert(!live[0]); /* A single stale registration rejects the whole tuple. */
        reg[6].ucMemoryLevel=1;
        oso_apply_flags("Bast_10",&frame);
        assert(live[0]==19 && live[5]==10 && live[9]==32 && !table[0] && !table[5]);
        seat=0;
        f=tmpfile();
        assert(f);
        oso_publish_flags(f,8);
        rewind(f);
        assert(fgets(line,sizeof line,f) && !strcmp(line,"FLAGS 8 19 1 10 7 1 0 32\n"));
        fclose(f);
        /* Seven-field OSP2 and OSC5 files predate the integer array. */
        memset(&credit,0,sizeof credit);
        credit.yellow=-1;
        {
            char button[7]={0};
            AI_tdstDsgVarInfo desc[7]={{0}};
            AI_tdstDsgVar def={desc,7,7}, *handle=&def;
            AI_tdstDsgMem mem2={button,&handle};
            AI_tdstMind mind2={&mem2};
            Brain brain2={&mind2};
            Std sw={27,20,22,1,0};
            tdstEngineObject instance={&sw,1,&brain2};
            HIE_tdstSuperObject node={NULL,NULL,&instance};
            strcpy(g_stEngineStructure.szLevelName,"Morb_20");
            desc[6].ulOffsetInDsgMem=6;
            mock_switch=g.hNextBrotherDyn=&node;
            mock_flags=17;
            /* Legacy saves lack the local tag. They restore regular fields
             * without writing either the live Boolean or the custom bit. */
            assert(oso_checkpoint_capture(1080));
            button[6]=1;
            mock_flags|=GAM_C_CustBitAIUser1;
            live[5]=77;
            assert(oso_checkpoint_restore(1080) && button[6] && live[5]==10 &&
                   mock_flags==(GAM_C_CustBitAIUser1|17));
            mock_flags=17;
            assert(!oso_checkpoint_capture(1081));
            mock_flags|=GAM_C_CustBitAIUser1;
            assert(oso_checkpoint_capture(1082));
            button[6]=0;
            mock_flags=17;
            live[5]=table[5]=77;
            sw.otObjectModelType++;
            assert(!oso_checkpoint_restore(1082));
            sw.otObjectModelType--;
            desc[6].eDsgVarTypeId=2;
            assert(!oso_checkpoint_restore(1082));
            desc[6].eDsgVarTypeId=0;
            mock_profile_blocked=1;
            assert(!oso_checkpoint_restore(1082));
            mock_profile_blocked=0;
            assert(!button[6] && mock_flags==17 && live[5]==77 && table[5]==77);
            assert(oso_checkpoint_restore(1082) && button[6]==1 &&
                   mock_flags==(GAM_C_CustBitAIUser1|17) && live[5]==10 && table[5]==10);
            mock_switch=g.hNextBrotherDyn=NULL;
            strcpy(g_stEngineStructure.szLevelName,"Bast_10");
        }
        info[42].eSaveType=0;
        f=tmpfile();
        assert(f && oso_saved_transfer(f,"Next",927));
        assert(oso_checkpoint_capture(928));
        info[42].eSaveType=128;
        cells->d_ArrayElement[12]=953;
        live[5]=0;
        rewind(f);
        assert(!oso_saved_transfer_mode(f,"Next",0,"927") && !live[5] &&
               cells->d_ArrayElement[12]==953);
        rewind(f);
        assert(oso_saved_transfer(f,"Next",0) && live[5]==10 && cells->d_ArrayElement[12]==953);
        fclose(f);
        live[5]=0;
        assert(oso_checkpoint_restore(928) && live[5]==10 && cells->d_ArrayElement[12]==953);
        cells->d_ArrayElement[12]=0x8000000cu;
        f=tmpfile();
        g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
        assert(f && oso_saved_transfer(f,"Next",930));
        memset(cells->d_ArrayElement,0,sizeof cells->d_ArrayElement);
        live[5]=0;
        seat=1;
        oso_apply_flags("Bast_10",&frame);
        assert(!live[5]);
        seat=0;
        rewind(f);
        assert(!oso_saved_transfer(f,"Next",0) && !live[5]);
        g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
        rewind(f);
        cells->ucMaxSize--;
        assert(!oso_saved_transfer(f,"Next",0) && !live[5]);
        cells->ucMaxSize++;
        reg[21].ucMemoryLevel=0;
        rewind(f);
        assert(!oso_saved_transfer_mode(f,"Next",0,"930") && !live[5]);
        reg[21].ucMemoryLevel=1;
        rewind(f);
        /* Wrong boundary (e.g. restarting after a wipe) cannot preapply.
         * A direct transition and a fresh campaign reopen both qualify. */
        assert(!oso_saved_transfer_mode(f,"Next",0,"931") && !live[5] &&
               !cells->d_ArrayElement[12]);
        rewind(f);
        assert(oso_saved_transfer_mode(f,"Next",0,"930") && live[5]==10 &&
               cells->d_ArrayElement[12]==0x8000000cu);
        live[5]=0;
        cells->d_ArrayElement[12]=0;
        rewind(f);
        assert(oso_saved_transfer_mode(f,"Next",0,"") && live[5]==10 &&
               cells->d_ArrayElement[12]==0x8000000cu);
        live[5]=0;
        rewind(f);
        assert(oso_saved_transfer(f,"Next",0) && live[5]==10);
        for (i=0;i<OSO_WORLD_CELLS;++i)
            assert(cells->d_ArrayElement[i]==0x80000000u+i &&
                   !memcmp(M_ARRAY_ELEMENT(cells,i),table+16+i*4,4));
        fclose(f);
        {
            /* The exit can update a Boolean and a cell after the last network
             * pair on the same tick. The SAI table still has the old values. */
            unsigned idx=info[50].ulOffsetInDsgMem;
            unsigned old=cells->d_ArrayElement[12], changed=old|256u;
            char level[32];
            FILE *wire=tmpfile();
            strcpy(level,g_stEngineStructure.szLevelName);
            strcpy(g_stEngineStructure.szLevelName,"GLob_30");
            assert(wire && !live[idx] && !table[idx]);
            oso_publish_flags(wire,931);
            oso_publish_cells(wire,931);
            assert(oso_world_required() && ftell(wire)>0);
            fclose(wire);
            g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
            live[idx]=1;
            cells->d_ArrayElement[12]=changed;
            f=tmpfile();
            assert(f && oso_saved_transfer(f,"Mapmonde",931));
            assert(!table[idx] && !memcmp(table+16+12*4,&old,4));
            strcpy(g_stEngineStructure.szLevelName,"Mapmonde");
            g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
            live[idx]=0;
            cells->d_ArrayElement[12]=old;
            rewind(f);
            assert(oso_saved_transfer_mode(f,"Mapmonde",0,"931"));
            assert(live[idx] && table[idx] && cells->d_ArrayElement[12]==changed &&
                   !memcmp(table+16+12*4,&changed,4));
            fclose(f);
            live[idx]=table[idx]=0;
            cells->d_ArrayElement[12]=old;
            memcpy(table+16+12*4,&old,4);
            strcpy(g_stEngineStructure.szLevelName,level);
        }
        {
            /* Mirror the Rhop_10 placement on a dying protagonist. Preview
             * only the verified tuple. Revalidate it on ordinary restore. */
            Std hero={0,0,0,1,0,0,30,110};
            MockEntry health[3]={{0}};
            unsigned char old_lum=lum.ucMiscFlags;
            lum.ucMiscFlags=1;
            for (i=0;i<3;++i) {
                health[i].p_stNextEntry=i==2 ? reg : &health[i+1];
                health[i].eFlags=0x1084;
                health[i].ucMemoryLevel=1;
            }
            health[0].p_vDataPointer=&hero.ucHitPointsMaxMax;
            health[1].p_vDataPointer=&hero.ucHitPointsMax;
            health[2].p_vDataPointer=&hero.ucHitPoints;
            SAI_g_stInternalStructure.p_stFirstEntry=health;
            cells->d_ArrayElement[35]=1u<<23;
            assert(oso_checkpoint_capture(6833));
            cells->d_ArrayElement[35]=0;
            live[5]=30; table[5]=77; hero.ucHitPoints=12;
            assert(!oso_checkpoint_restore_mode(6834,"bin",&hero));
            assert(!oso_checkpoint_restore_mode(6833,"bin",&world));
            reg[21].ucMemoryLevel=0;
            assert(!oso_checkpoint_restore_mode(6833,"bin",&hero));
            assert(!cells->d_ArrayElement[35] && live[5]==30);
            reg[21].ucMemoryLevel=1;
            assert(oso_checkpoint_restore_mode(6833,"bin",&hero));
            assert(cells->d_ArrayElement[35]==1u<<23 && live[5]==10 &&
                   table[5]==77 && hero.ucHitPoints==12);
            assert(!oso_checkpoint_restore_mode(6833,"bin",&hero));
            assert(oso_end_world_preview() && !cells->d_ArrayElement[35] && live[5]==30);
            reg[21].ucMemoryLevel=0;
            assert(!oso_checkpoint_restore(6833) && table[5]==77 && hero.ucHitPoints==12);
            reg[21].ucMemoryLevel=1;
            assert(oso_checkpoint_restore(6833) && table[5]==10 && !hero.ucHitPoints &&
                   cells->d_ArrayElement[35]==1u<<23);
            /* Synthetic grapple award. Cell 34, bit 6 is one-based key
             * 1095. Preserve every other bit through both save routes. */
            {
                unsigned prior=cells->d_ArrayElement[34], awarded=prior | (1u<<6);
                assert(!(prior & (1u<<6)));
                strcpy(g_stEngineStructure.szLevelName,"Bast_22");
                assert(!oso_world_required());
                f=tmpfile();
                assert(f);
                oso_publish_cells(f,6833);
                fclose(f);
                assert(oso_world_required());
                hero.ucHitPoints=12;
                cells->d_ArrayElement[35]=0;
                cells->d_ArrayElement[34]=awarded;
                assert(oso_checkpoint_capture(6834));
                /* Model no longer declares a registered IntegerArray.
                 * Do not publish a seven-field replacement or a transfer
                 * that silently drops a previously observed award. */
                info[42].eSaveType=0;
                f=tmpfile();
                assert(f && !oso_checkpoint_capture(6835) &&
                       !oso_saved_transfer(f,"Learn_40",6835) && !ftell(f));
                fclose(f);
                info[42].eSaveType=128;
                live[4]=2;
                assert(!oso_checkpoint_capture(6835));
                live[4]=1;
                cells->d_ArrayElement[34]=prior;
                reg[7+34].ucMemoryLevel=0;
                assert(!oso_checkpoint_restore(6834) && cells->d_ArrayElement[34]==prior);
                reg[7+34].ucMemoryLevel=1;
                assert(oso_checkpoint_restore(6834) && cells->d_ArrayElement[34]==awarded &&
                       !memcmp(table+16+34*4,&awarded,4));
                f=tmpfile();
                assert(f && oso_saved_transfer(f,"Learn_40",6835));
                strcpy(g_stEngineStructure.szLevelName,"Learn_40");
                assert(!oso_world_required());
                cells->d_ArrayElement[34]=prior;
                rewind(f);
                assert(oso_saved_transfer_mode(f,"Learn_40",0,"6835") &&
                       cells->d_ArrayElement[34]==awarded);
                cells->d_ArrayElement[34]=prior;
                rewind(f);
                assert(oso_saved_transfer_mode(f,"Learn_40",0,"") &&
                       cells->d_ArrayElement[34]==awarded);
                fclose(f);
                cells->d_ArrayElement[34]=prior;
                strcpy(g_stEngineStructure.szLevelName,"Bast_10");
            }
            SAI_g_stInternalStructure.p_stFirstEntry=reg;
            lum.ucMiscFlags=old_lum;
            cells->d_ArrayElement[35]=0x80000023u;
        }
        {
            /* The synthetic fixed actor exercises the production read/write
             * path without calling the pickup script or awarding a rescue. */
            Std saved_cage=cage;
            unsigned previous=cells->d_ArrayElement[26], prior_lum=lum.ucMiscFlags;
            OsoSaved *sample=calloc(1,sizeof *sample);
            assert(sample);
            strcpy(g_stEngineStructure.szLevelName,"Learn_10");
            strcpy(sample->h.level,"Learn_10");
            sample->h.count=1;
            sample->items[0]=(OsoSavedItem){78,27,36};
            sample->scripts=1;
            sample->script[0]=(OsoScriptField){3,3,3,42,4,21,0x5084,1,27,{128}};
            assert(oso_saved_cage_owned(sample,1));
            sample->script[0].value[0]=64;
            assert(!oso_saved_cage_owned(sample,1));
            sample->script[0].value[0]=128;
            sample->items[0].model=40;
            assert(!oso_saved_cage_owned(sample,1));
            sample->items[0].model=36;
            sample->h.count=2;
            sample->items[1]=(OsoSavedItem){64,27,36};
            assert(!oso_saved_cage_owned(sample,1));
            sample->script[0].value[1]=1;
            assert(oso_saved_cage_owned(sample,1));
            sample->script[0].value[0]=0;
            assert(!oso_saved_cage_owned(sample,1));
            memcpy(sample->h.magic,"OSC5",4);
            sample->scripts=OSO_FLAG_COUNT;
            for (i=0;i<OSO_FLAG_COUNT;i++)
                sample->script[i]=(OsoScriptField){3,3,3,indices[i],oso_flag_width[i],
                                                     kinds[i],0x5084,1,0,{0}};
            assert(!oso_legacy_cage_snapshot(sample));
            strcpy(sample->h.level,"Morb_10");
            sample->h.count=1;
            sample->items[0]=(OsoSavedItem){78,26,38};
            assert(oso_legacy_cage_snapshot(sample));
            sample->script[0].type=2;
            assert(!oso_legacy_cage_snapshot(sample));
            sample->script[0].type=5;
            sample->script[sample->scripts++]=(OsoScriptField){3,3,3,42,4,21,0x5084,1,29,{0}};
            assert(!oso_legacy_cage_snapshot(sample) && !oso_saved_cage_owned(sample,1));
            memcpy(sample->h.magic,"OSL1",4);
            assert(!oso_legacy_cage_snapshot(sample));
            free(sample);

            cage=(Std){77,27,36,2,OI_WhenPlayerIsDead};
            g.hNextBrotherDyn=&y;
            y.hNextBrotherDyn=NULL;
            lum.ucMiscFlags=1;
            memset(&credit,0,sizeof credit);
            credit.yellow=-1;
            assert(oso_credit_add(&credit,78,2));
            cells->d_ArrayElement[26]=previous & ~128u;
            f=tmpfile();
            assert(f && !oso_saved_ledger(f,1900) && !ftell(f));
            assert(!oso_checkpoint_capture(1900));
            cells->d_ArrayElement[26]=previous | 128u;
            {
                unsigned char *fields[OSO_FLAG_COUNT], saved;
                assert(oso_flag_addresses(fields,0));
                saved=*fields[3];
                *fields[3]=2;
                seat=2;
                assert(!oso_restore_cage_ordinal(840,1));
                seat=0;
                assert(!oso_restore_cage_ordinal(840,0));
                cells->d_ArrayElement[26]=previous & ~128u;
                assert(!oso_restore_cage_ordinal(840,1) && *fields[3]==2);
                cells->d_ArrayElement[26]=previous | 128u;
                assert(oso_restore_cage_ordinal(840,1) && *fields[3]==1);
                assert(!oso_restore_cage_ordinal(840,1));
                *fields[3]=saved;
            }
            mock_cage_key=841;
            assert(!oso_saved_ledger(f,1901) && !ftell(f));
            assert(!oso_checkpoint_capture(1901));
            mock_cage_key=840;
            assert(oso_saved_ledger(f,1901));
            assert(oso_checkpoint_capture(1902));
            cells->d_ArrayElement[26]=previous & ~128u;
            cage.ucMiscFlags=1;
            memset(&credit,0,sizeof credit);
            rewind(f);
            assert(!oso_saved_ledger(f,0) && !credit.cages && cage.ucMiscFlags==1);
            assert(cells->d_ArrayElement[26]==(previous & ~128u));
            mock_cage_key=841;
            assert(!oso_checkpoint_restore(1902) && !credit.cages && cage.ucMiscFlags==1);
            assert(cells->d_ArrayElement[26]==(previous & ~128u));
            mock_cage_key=840;
            assert(oso_checkpoint_restore(1902) && credit.cages==1 &&
                   cells->d_ArrayElement[26]==(previous | 128u) && cage.ucMiscFlags==2);
            cage.ucMiscFlags=1;
            memset(&credit,0,sizeof credit);
            rewind(f);
            mock_cage_key=841;
            assert(!oso_saved_ledger(f,0) && !credit.cages && cage.ucMiscFlags==1);
            rewind(f);
            mock_cage_key=840;
            assert(oso_saved_ledger(f,0) && credit.cages==1 && cage.ucMiscFlags==2);
            assert(!oso_credit_add(&credit,78,2));
            fclose(f);
            /* Save each reviewed cage, including keys outside cell 26.
             * A revisit may suppress the actor only after the actual key
             * has arrived. A full checkpoint carries its own World array. */
            mock_award=0; /* Learn_40 cage 57 shares the mock Bast_10 Lum's ID. */
            /* Keep this unrelated mock Lum outside each level's cage IDs.
             * Rodeo_10 #44 is a genuine rescue, not the Water_10 Lum. */
            lum.otObjectPersonalType=999;
            for (i=0;i<sizeof oso_cage_profiles/sizeof *oso_cage_profiles;i++) {
                const OsoCageProfile *p=oso_cage_profiles+i;
                unsigned index=(p->key-1)/32, mask=oso_lum_mask(p->key,1);
                unsigned old=cells->d_ArrayElement[index];
                strcpy(g_stEngineStructure.szLevelName,p->level);
                cage=(Std){p->id-1,p->family,p->model,2,p->reset};
                mock_cage_key=p->key;
                memset(&credit,0,sizeof credit);
                credit.yellow=-1;
                assert(oso_credit_add(&credit,p->id,2));
                cells->d_ArrayElement[index]=old|mask;
                f=tmpfile();
                assert(f && oso_checkpoint_capture(1903+i));
                credit.cages=0;
                g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
                assert(!oso_world_cell_value(index,&old));
                cells->d_ArrayElement[index]=old&~mask;
                assert(!oso_saved_ledger(f,1903+i) && !ftell(f));
                cells->d_ArrayElement[index]=old|mask;
                assert(oso_saved_ledger(f,1903+i) && !credit.cages);
                g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
                cells->d_ArrayElement[index]=old&~mask;
                cage.ucMiscFlags=1;
                memset(&credit,0,sizeof credit);
                credit.yellow=-1;
                rewind(f);
                assert(!oso_saved_ledger(f,0) && !credit.cages && cage.ucMiscFlags==1);
                assert(cells->d_ArrayElement[index]==(old&~mask));
                mock_cage_key+=32;
                assert(!oso_checkpoint_restore(1903+i) && !credit.cages && cage.ucMiscFlags==1);
                mock_cage_key=p->key;
                cage.eInitFlagWhenDeadOrTaken=p->reset==OI_WhenPlayerIsDead ?
                    OI_WhenMapJustLoaded : OI_WhenPlayerIsDead;
                assert(!oso_checkpoint_restore(1903+i) && !credit.cages && cage.ucMiscFlags==1);
                assert(cells->d_ArrayElement[index]==(old&~mask));
                cage.eInitFlagWhenDeadOrTaken=p->reset;
                assert(oso_checkpoint_restore(1903+i) && credit.cages==1 && cage.ucMiscFlags==2);
                assert(cells->d_ArrayElement[index]==(old|mask));
                memset(&credit,0,sizeof credit);
                credit.yellow=-1;
                cage.ucMiscFlags=1;
                rewind(f);
                assert(oso_saved_ledger(f,0) && credit.cages==1 && cage.ucMiscFlags==2);
                assert(!oso_credit_add(&credit,p->id,2));
                fclose(f);
                cells->d_ArrayElement[index]=old;
            }
            lum.otObjectPersonalType=43;
            mock_award=5;
            cage=saved_cage;
            g.hNextBrotherDyn=NULL;
            cells->d_ArrayElement[26]=previous;
            lum.ucMiscFlags=prior_lum;
            strcpy(g_stEngineStructure.szLevelName,"Bast_10");
        }
        memset(&credit,0,sizeof credit);
        lum.otObjectPersonalType=56;
        lum.ucMiscFlags=2;
        assert(oso_credit_add(&credit,57,1));
        credit.yellow=5;
        cells->d_ArrayElement[12]=0xfc000000u;
        live[13]=40;
        assert(oso_checkpoint_capture(931));
        f=tmpfile();
        assert(f && oso_saved_ledger(f,932));
        rewind(f);
        live[13]=45;
        lum.ucMiscFlags=1;
        assert(oso_saved_ledger(f,0) && live[13]==40 && credit.yellow==5);
        fclose(f);
        live[13]=50;
        live[5]=0;
        cells->d_ArrayElement[44]=0;
        lum.ucMiscFlags=1;
        assert(oso_checkpoint_restore(931));
        assert(live[13]==40 && live[5]==10 && lum.ucMiscFlags==2 && credit.yellow==5);
        assert(cells->d_ArrayElement[44]==0x8000002cu);
        /* An OSL1 from before per-actor weights can meet a modern early
         * World on a return trip. Bast_10 #57 and Bast_09 #14 are owned. */
        {
            static OsoSaved old;
            uint32_t hash;
            Std original=lum;
            unsigned prev13=cells->d_ArrayElement[13],prev14=cells->d_ArrayElement[14];
            lum=(Std){56,9,12,1,OI_WhenMapJustLoaded};
            memcpy(old.h.magic,"OSL1",4);
            strcpy(old.h.level,"Bast_10");
            old.h.key=932; old.h.lums=old.h.count=1; old.h.yellow=5;
            old.items[0]=(OsoSavedItem){57,9,12};
            hash=oso_saved_hash(&old);
            f=tmpfile();
            assert(f && fwrite(&old.h,sizeof old.h,1,f)==1 &&
                   fwrite(old.items,sizeof old.items[0],1,f)==1 && fwrite(&hash,4,1,f)==1);
            cells->d_ArrayElement[12]=0xfc000000u;
            cells->d_ArrayElement[13]=15;
            cells->d_ArrayElement[14]=0;
            memset(&credit,0,sizeof credit);
            credit.yellow=-1;
            mock_total=mock_award=0;
            live[13]=40;
            rewind(f);
            assert(oso_saved_ledger_mode(f,0,1));
            assert(live[13]==40 && mock_total==45 && credit.yellow==5 && credit.lums==1);
            rewind(f);
            assert(oso_saved_ledger_mode(f,0,1) && live[13]==40 && mock_total==45);
            assert(!oso_credit_add(&credit,57,1));
            rewind(f);
            live[13]=39;
            lum.ucMiscFlags=1;
            assert(!oso_saved_ledger_mode(f,0,1) && live[13]==39 && lum.ucMiscFlags==1);
            rewind(f);
            cells->d_ArrayElement[12]^=1u<<26;
            live[13]=41;
            assert(!oso_saved_ledger_mode(f,0,1) && live[13]==41 && lum.ucMiscFlags==1);
            assert(cells->d_ArrayElement[12]==0xf8000000u);
            rewind(f);
            cells->d_ArrayElement[12]=0xffff0000u;
            cells->d_ArrayElement[13]=0xffffffffu;
            cells->d_ArrayElement[14]=3;
            live[13]=0;
            assert(oso_saved_ledger_mode(f,0,1) && !live[13] && mock_total==5);
            rewind(f);
            cells->d_ArrayElement[12]=0;
            cells->d_ArrayElement[13]=cells->d_ArrayElement[14]=0;
            live[13]=50;
            lum.ucMiscFlags=1;
            assert(oso_saved_ledger_mode(f,0,0) && live[13]==45 && mock_total==50);
            assert(cells->d_ArrayElement[12]==0x7c000000u);
            fclose(f);
            live[13]=40; mock_total=45;
            cells->d_ArrayElement[12]=0xfc000000u;
            cells->d_ArrayElement[13]=prev13; cells->d_ArrayElement[14]=prev14;
            lum=original;
        }
        /* Two Bast_10 contacts: #57 has the legacy 50 hint, #58 has
         * either none or a configured entry hint. Then collect #14 on
         * Bast_09. A fresh return already counts all 15, not just 10. */
        {
            Std sibling={57,9,12,2,OI_WhenMapJustLoaded};
            tdstEngineObject b2={&sibling,1};
            HIE_tdstSuperObject x2={NULL,x.hNextBrotherDyn,&b2};
            unsigned prev13=cells->d_ArrayElement[13],prev14=cells->d_ArrayElement[14];
            unsigned both=(31u<<16)|(31u<<26);
            unsigned first;
            assert(oso_stage_yellows("boat01",&first)==94 && first==1301);
            assert(oso_stage_yellows("LEARN_10",&first)==5 && first==1396);
            assert(!oso_stage_yellows("Bast_100",&first));
            second_bundle=x.hNextBrotherDyn=&x2;
            cells->d_ArrayElement[12]=both;
            cells->d_ArrayElement[13]=cells->d_ArrayElement[14]=0;
            assert(oso_credit_add(&credit,58,1));
            credit.yellow=10;
            second_award=5; mock_total=50;
            for (second_hint=0;second_hint<=45;second_hint+=45) {
                f=tmpfile();
                assert(f && oso_saved_ledger(f,939));
                mock_award=second_award=mock_total=0;
                memset(&credit,0,sizeof credit);
                credit.yellow=-1;
                lum.ucMiscFlags=sibling.ucMiscFlags=1;
                cells->d_ArrayElement[12]=both|(1u<<31);
                cells->d_ArrayElement[13]=15;
                live[13]=35;
                cells->d_ArrayElement[12]^=1u<<16;
                rewind(f);
                assert(!oso_saved_ledger_mode(f,0,1) && live[13]==35 && !mock_award && !second_award);
                cells->d_ArrayElement[12]^=1u<<16;
                rewind(f);
                assert(oso_saved_ledger_mode(f,0,1) && live[13]==35 && mock_total==45);
                assert(credit.yellow==10 && mock_award==5 && second_award==5);
                rewind(f);
                assert(oso_saved_ledger_mode(f,0,1) && live[13]==35 && mock_total==45);
                fclose(f);
                cells->d_ArrayElement[12]=both; cells->d_ArrayElement[13]=0;
                live[13]=40; mock_total=50;
            }
            x.hNextBrotherDyn=x2.hNextBrotherDyn; second_bundle=NULL;
            cells->d_ArrayElement[12]=0xfc000000u;
            cells->d_ArrayElement[13]=prev13; cells->d_ArrayElement[14]=prev14;
            memset(&credit,0,sizeof credit);
            assert(oso_credit_add(&credit,57,1));
            credit.yellow=5; mock_total=45;
        }
        {
            OsoCellFrame frame={0};
            char packet[600];
            unsigned last=cells->d_ArrayElement[44];
            unsigned observed=0;
            assert(oso_world_cell_value(44,&observed) && observed==last);
            assert(!oso_world_cell_value(45,&observed));
            f=tmpfile();
            assert(f);
            oso_publish_cells(f,932);
            rewind(f);
            assert(fgets(packet,sizeof packet,f));
            fclose(f);
            packet[strcspn(packet,"\r\n")]=0;
            assert(oso_cells_decode(&frame,packet) && frame.tick==932 && frame.value[44]==last);
            assert(!oso_cells_decode(&frame,"CELLS 932 1 2"));
            strcat(packet," 1");
            assert(!oso_cells_decode(&frame,packet) && frame.value[44]==last);
            cells->d_ArrayElement[44]=0;
            table[16+44*4]=0;
            seat=1;
            assert(!oso_world_cell_value(0,&observed));
            oso_apply_cells("Other",&frame);
            assert(!cells->d_ArrayElement[44]);
            cells->eType=0;
            oso_apply_cells("Bast_10",&frame);
            assert(!cells->d_ArrayElement[44]);
            cells->eType=eDsgVarType_Integer;
            oso_apply_cells("Bast_10",&frame);
            assert(cells->d_ArrayElement[44]==last && !table[16+44*4]);
            seat=0;
        }
        /* No static profile or bundle ID. Restore only a recorded award
         * whose type still matches the newly loaded actor. */
        strcpy(g_stEngineStructure.szLevelName,"Dynamic");
        mock_profile=0;
        mock_total=39;
        assert(!oso_checkpoint_capture(933));
        mock_total=45;
        assert(oso_checkpoint_capture(933));
        f=tmpfile();
        assert(f && oso_saved_ledger(f,934));
        rewind(f);
        mock_total=mock_award=0;
        live[13]=35;
        lum.ucMiscFlags=1;
        mock_weight=1;
        assert(!oso_saved_ledger(f,0) && !oso_checkpoint_restore(933));
        assert(!mock_award && !mock_total && live[13]==35 && lum.ucMiscFlags==1);
        rewind(f);
        mock_weight=5;
        assert(oso_saved_ledger(f,0) && live[13]==30 && mock_total==35 && mock_award==5);
        fclose(f);
        mock_total=mock_award=0;
        live[13]=45;
        lum.ucMiscFlags=1;
        assert(oso_checkpoint_restore(933));
        assert(mock_total==45 && mock_award==5 && live[13]==40 && lum.ucMiscFlags==2);
        {
            OsoAwardBits keys={0};
            assert(!oso_award_key(&keys,0,1) && !oso_award_key(&keys,1441,1));
            assert(oso_award_key(&keys,1440,1) && keys.mask[44]==0x80000000u);
            assert(oso_award_key(&keys,713,1) && oso_award_key(&keys,712,1) &&
                   oso_award_key(&keys,720,1) && keys.mask[22]==33152u);
            assert(!oso_award_key(&keys,713,1));
            assert(oso_award_key(&keys,1202,1) && oso_award_key(&keys,1201,1) &&
                   keys.mask[37]==196608u);
            assert(oso_award_key(&keys,137,1) && keys.mask[4]==256u);
            assert(oso_award_key(&keys,227,1) && keys.mask[7]==4u);
            assert(oso_award_key(&keys,416,5) && keys.mask[12]==0x80000000u && keys.mask[13]==15);
            assert(!oso_award_key(&keys,420,1) && !oso_award_key(&keys,1440,5));
            assert(oso_award_key(&keys,411,5) && keys.mask[12]==0xfc000000u);
            assert(!oso_award_key(&keys,414,1));
        }
        /* A five-Lum bundle at key 416 spans two registered integers.
         * Preserve unrelated bits in both if the entry itself is missing. */
        mock_key=416;
        cells->d_ArrayElement[12]=0x80000000u;
        cells->d_ArrayElement[13]=7u;
        assert(!oso_checkpoint_capture(934));
        cells->d_ArrayElement[13]=15u;
        f=tmpfile();
        assert(f && oso_saved_ledger(f,934));
        rewind(f);
        lum.ucMiscFlags=1;
        mock_total=mock_award=0;
        live[13]=45;
        cells->d_ArrayElement[12]=7;
        cells->d_ArrayElement[13]=32;
        assert(oso_saved_ledger(f,0) && live[13]==40 && mock_award==5);
        assert(cells->d_ArrayElement[12]==0x80000007u && cells->d_ArrayElement[13]==47u);
        fclose(f);
        /* Missing player entry: an OSL2 revisit must reinstate exactly
         * the proven global bit and leave all other values alone. */
        mock_total=50;
        mock_key=166;
        mock_award=mock_weight=1;
        live[13]=49;
        credit.yellow=1;
        cells->d_ArrayElement[5]=0;
        assert(!oso_checkpoint_capture(935));
        cells->d_ArrayElement[5]=32;
        assert(oso_checkpoint_capture(935));
        f=tmpfile();
        assert(f && oso_saved_ledger(f,936));
        cells->d_ArrayElement[5]=1;
        table[16+5*4]=2;
        live[13]=50;
        lum.ucMiscFlags=1;
        mock_total=mock_award=0;
        memset(&credit,0,sizeof credit);
        credit.yellow=-1;
        /* A contradictory full checkpoint cannot be partially applied. */
        mock_key=167;
        assert(!oso_checkpoint_restore(935));
        assert(!mock_award && !credit.lums && live[13]==50 && lum.ucMiscFlags==1);
        mock_key=166;
        reg[12].ucMemoryLevel=0;
        rewind(f);
        assert(!oso_saved_ledger(f,0) && !mock_award && cells->d_ArrayElement[5]==1);
        reg[12].ucMemoryLevel=1;
        rewind(f);
        assert(oso_saved_ledger(f,0) && mock_award==1 && cells->d_ArrayElement[5]==33);
        assert(table[16+5*4]==34 && live[13]==49 && credit.yellow==1 && lum.ucMiscFlags==2);
        rewind(f);
        assert(oso_saved_ledger(f,0) && live[13]==49 && mock_total==50);
        assert(!oso_credit_add(&credit,57,1) && credit.lums==1);
        /* Water_10 fresh revisit. When the native initializer has already
         * debited Lum 44, the OSL2 ledger must leave 49 of 50 remaining.
         * A coincidentally equal total without ownership is insufficient. */
        for (int scenario=0;scenario<4;++scenario) {
            unsigned expected=scenario==0 ? 49 : scenario==3 ? 46 : 48;
            memset(&credit,0,sizeof credit);
            credit.yellow=-1;
            mock_total=mock_award=0;
            lum.ucMiscFlags=1;
            cells->d_ArrayElement[5]=scenario==1 ? 1 : 33;
            live[13]=scenario==3 ? 47 : 49;
            rewind(f);
            assert(oso_saved_ledger_mode(f,0,scenario!=2));
            assert(live[13]==expected && mock_total==expected+1 && mock_award==1);
            assert(cells->d_ArrayElement[5]==33 && credit.yellow==1 && lum.ucMiscFlags==2);
        }
        fclose(f);
        assert(oso_checkpoint_restore(935) && cells->d_ArrayElement[5]==32 && live[13]==49);

        /* V17's observed World changes, as a synthetic fixture. The grille
         * bit is carried by a snapshot or transfer, never by a Lum ledger.
         * This exercises restoration only, not the native gate animation. */
        strcpy(g_stEngineStructure.szLevelName,"Learn_10");
        lum=(Std){80,9,13,2,OI_WhenPlayerIsDead};
        mock_total=5; mock_profile=0;
        mock_award=mock_weight=1; mock_key=1399;
        memset(&credit,0,sizeof credit);
        assert(oso_credit_add(&credit,81,1));
        credit.yellow=1;
        live[5]=0; live[6]=1; live[13]=4;
        cells->d_ArrayElement[26]=128u;
        cells->d_ArrayElement[36]=14680064u;
        cells->d_ArrayElement[43]=0;
        assert(!oso_checkpoint_capture(6673));
        cells->d_ArrayElement[43]=4194304u;
        assert(oso_checkpoint_capture(6673));
        f=tmpfile();
        assert(f && oso_saved_ledger(f,6700));
        /* New process. No implicit actor, contact or gate state. */
        mock_total=mock_award=0;
        memset(&credit,0,sizeof credit);
        credit.yellow=-1; lum.ucMiscFlags=1;
        live[5]=(char)255; live[6]=0; live[13]=5;
        cells->d_ArrayElement[26]=cells->d_ArrayElement[43]=0;
        cells->d_ArrayElement[36]=12582912u;
        assert(oso_checkpoint_restore(6673));
        assert(live[5]==0 && live[6]==1 && live[13]==4 && credit.lums==1 &&
               !credit.cages && credit.yellow==1 && mock_award==1 && mock_total==5);
        assert(cells->d_ArrayElement[26]==128u && cells->d_ArrayElement[36]==14680064u &&
               cells->d_ArrayElement[43]==4194304u && lum.ucMiscFlags==2);
        assert(!oso_credit_add(&credit,81,1));
        /* A separate return with a reset grille, already-owned rescue and
         * fresh local remaining count must not invent a gate completion. */
        mock_total=mock_award=0;
        memset(&credit,0,sizeof credit);
        credit.yellow=-1; lum.ucMiscFlags=1;
        live[13]=5;
        cells->d_ArrayElement[36]=12582912u;
        for (i=0;i<2;++i) {
            rewind(f);
            assert(oso_saved_ledger(f,0));
            assert(live[5]==0 && live[6]==1 && live[13]==4 && mock_award==1 && mock_total==5);
            assert(cells->d_ArrayElement[26]==128u && cells->d_ArrayElement[36]==12582912u &&
                   cells->d_ArrayElement[43]==4194304u && lum.ucMiscFlags==2);
            assert(!oso_credit_add(&credit,81,1) && credit.lums==1 && credit.yellow==1);
        }
        fclose(f);
        assert(oso_checkpoint_capture(6701));

    }
    puts("PASS: checkpoint identity, credits, typed fields, transfer, enemy fraction, boss recovery, revisit, flags, bundle");
    return 0;
}
