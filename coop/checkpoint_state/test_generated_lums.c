/* Offline only. Reuse the codec's fake SAI/World types and real mask,
 * registration, script and award codec helpers. Never run its file tests. */
#define main checkpoint_fixture_unused_main
#include "test_checkpoint_state.c"
#undef main
#ifdef OSO_GENERATED_LUMS_H
#define P54_WIRED
#endif
#include "oso_generated_lums.h"

static char live[800];
static unsigned char table[sizeof live];
static AI_tdstDsgVarInfo info[68];
static MockEntry reg[7+OSO_WORLD_CELLS];
static OsoSaved saved,ledger;
static tdstArray *cells;

static void fixture(void)
{
    static AI_tdstDsgVar model={info,sizeof live,68}, *ptr=&model;
    static AI_tdstDsgMem mem={live,&ptr};
    static AI_tdstMind mind={&mem};
    static Brain brain={&mind};
    static Std world={2,3,3,1,0};
    static tdstEngineObject actor={&world,1,&brain};
    static HIE_tdstSuperObject node={NULL,NULL,&actor}, root={&node};
    unsigned i,off=0;
    mock_world=&node;
    gp_stDynamicWorld=&root;
    cells=(tdstArray *)(live+144);
    strcpy(g_stEngineStructure.szLevelName,"Learn_30");
    info[42]=(AI_tdstDsgVarInfo){128,21,144};
    info[43]=(AI_tdstDsgVarInfo){0,1,756};
    cells->eType=5;
    cells->ucMaxSize=45;
    for (i=0;i<7+OSO_WORLD_CELLS;i++) {
        MockEntry *e=reg+i;
        if (i<7) {
            unsigned pos=oso_flag_index[i]==45 ? 754 : off;
            info[oso_flag_index[i]]=(AI_tdstDsgVarInfo){128,oso_flag_kind[i],pos};
            e->p_vDataPointer=live+pos;
            e->uData.stArrayData.p_ucPointer=table+pos;
            e->uData.stArrayData.ulArraySize=oso_flag_width[i];
            off+=oso_flag_width[i];
        } else {
            e->p_vDataPointer=M_ARRAY_ELEMENT(cells,i-7);
            e->uData.stArrayData.p_ucPointer=table+16+(i-7)*4;
            e->uData.stArrayData.ulArraySize=4;
        }
        e->eFlags=0x5084;
        e->ucMemoryLevel=1;
        if (i+1<7+OSO_WORLD_CELLS) e->p_stNextEntry=e+1;
    }
    SAI_g_stInternalStructure.p_stFirstEntry=reg;
}

static int prepare(OsoSaved *data,int restore,unsigned fixed_key,OsoGeneratedPlan *plan)
{
    OsoAwardBits bits={0};
    unsigned lums=0,yellows=0,total=0;
    unsigned char *counter=NULL;
    if (fixed_key) {
        assert(oso_award_key(&bits,fixed_key,1));
        lums=yellows=1;
        counter=(unsigned char *)live+756;
    }
    if (!oso_generated_prepare(data,restore,plan,&bits,&lums,&yellows,&total,&counter)) return 0;
    if (plan->count) {
        assert(total==50 && counter==(unsigned char *)live+756 && !bits.merge);
        assert(lums==data->h.lums && yellows==(unsigned)data->h.yellow);
    }
    return 1;
}

int main(void)
{
    const OsoCageLumAward awards[]={{1,5},{12,1}};
    OsoGeneratedPlan plan;
    unsigned long ids[]={34};
    uint32_t hash;
    unsigned i;
    fixture();
    assert(oso_cage_lum_restore("learn_30",awards,2));
    live[756]=44;
    cells->d_ArrayElement[0]=0x81f; /* 1..5 and 12 */
    cells->d_ArrayElement[26]=0x600; /* 842/843, no fixed cage receipt needed */
    memcpy(saved.h.magic,"OSC1",4);
    strcpy(saved.h.level,"Learn_30");
    saved.h.key=101;
    saved.h.lums=2;
    saved.h.yellow=6;
    assert(prepare(&saved,0,0,&plan) && !plan.fixed && plan.remaining==44);
    assert(saved.h.count==2 && saved.items[0].id==0x80000001u && saved.items[1].id==0x8000000cu);
    assert(saved.awards[0]==5 && saved.awards[1]==1);
    memcpy(saved.yellow_counter,(const uint8_t[]){3,43,50,44},4);
    assert(oso_saved_bindings(&saved,NULL,NULL));
    memcpy(saved.h.magic,"OSC7",4);
    assert(oso_generated_snapshot(&saved));
    hash=oso_saved_hash(&saved);
    saved.awards[0]=1;
    assert(oso_saved_hash(&saved)!=hash && !prepare(&saved,1,0,&plan));
    saved.awards[0]=5;
    for (i=0;i<saved.scripts && saved.script[i].element!=1;i++) {}
    assert(i<saved.scripts);
    saved.script[i].value[0]^=16;
    assert(!oso_generated_snapshot(&saved) && !prepare(&saved,1,0,&plan));
    saved.script[i].value[0]^=16;
    saved.script[i].flags=0x5080;
    assert(!prepare(&saved,1,0,&plan));
    saved.script[i].flags=0x5084;
    --saved.scripts;
    assert(!prepare(&saved,1,0,&plan));
    ++saved.scripts;
    saved.yellow_counter[3]=43;
    assert(!prepare(&saved,1,0,&plan));
    saved.yellow_counter[3]=44;
    oso_cage_lum_reset();
    live[756]=50;
    cells->d_ArrayElement[0]=0;
    assert(prepare(&saved,1,0,&plan) && plan.remaining==44);
    assert(!oso_cage_lum_count() && live[756]==50 && !cells->d_ArrayElement[0]);
    assert(oso_generated_restore_credit(&saved.h,&plan,ids));
    assert(oso_cage_lum_count()==2 && credit.lums==2 && credit.yellow==6);
    assert(!credit.taken[0] && oso_credit_add(&credit,1,1)); /* key != fixed actor */
    cells->d_ArrayElement[0]=0x81f;
    live[756]=44;
    memcpy(ledger.h.magic,"OSP2",4);
    strcpy(ledger.h.level,"Next");
    assert(oso_saved_bindings(&ledger,NULL,NULL) && oso_generated_snapshot(&ledger));
    memset(&ledger,0,sizeof ledger);
    ledger.h=saved.h;
    memcpy(ledger.h.magic,"OSL1",4);
    ledger.h.count=0;
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    assert(prepare(&ledger,0,0,&plan));
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    memcpy(ledger.yellow_counter,saved.yellow_counter,4);
    assert(!prepare(&ledger,1,0,&plan)); /* tags illegal in OSL1 */
    memcpy(ledger.h.magic,"OSL2",4);
    ledger.items[1].model++;
    assert(!prepare(&ledger,1,0,&plan));
    ledger.items[1].model--;
    ledger.items[1].id=ledger.items[0].id;
    ledger.awards[1]=5;
    assert(!prepare(&ledger,1,0,&plan));
    ledger.items[1]=saved.items[1];
    ledger.awards[1]=1;
    ledger.h.lums=1;
    assert(!prepare(&ledger,1,0,&plan));
    ledger.h.lums=2;
    info[43].eDsgVarTypeId=2;
    assert(!prepare(&ledger,1,0,&plan));
    info[43].eDsgVarTypeId=1;
    reg[12].ucMemoryLevel=0;
    assert(!prepare(&ledger,1,0,&plan));
    reg[12].ucMemoryLevel=1;
    cells->d_ArrayElement[26]=0x200;
    assert(!prepare(&ledger,1,0,&plan)); /* second rescue missing */
    cells->d_ArrayElement[26]=0x600;
    cells->d_ArrayElement[0]=0x81e;
    assert(!prepare(&ledger,1,0,&plan) && cells->d_ArrayElement[0]==0x81e);
    cells->d_ArrayElement[0]=0x81f | (1u<<8) | (1u<<9); /* Learn_31 */
    live[756]=50; /* late player apply */
    assert(prepare(&ledger,1,0,&plan) && plan.remaining==42);
    live[756]=42;
    assert(prepare(&ledger,1,0,&plan) && plan.remaining==42); /* repeated */
    ledger.h.count=1;
    ledger.items[0]=(OsoSavedItem){34,9,21};
    ledger.awards[0]=1;
    ledger.h.lums=3;
    ledger.h.yellow=7;
    live[756]=41;
    cells->d_ArrayElement[0]|=64;
    assert(prepare(&ledger,0,7,&plan) && plan.fixed==1 && ledger.h.count==3);
    ledger.yellow_counter[2]=48;
    ledger.yellow_counter[3]=41;
    assert(!prepare(&ledger,1,1,&plan)); /* mixed mask collision */
    assert(prepare(&ledger,1,7,&plan) && plan.remaining==41);
    assert(oso_generated_restore_credit(&ledger.h,&plan,ids) && credit.lums==3);
    assert(!oso_credit_add(&credit,34,1) && !credit.taken[0]);
    memset(&ledger,0,sizeof ledger);
    memcpy(ledger.h.magic,"OSC5",4);
    strcpy(ledger.h.level,"Learn_30");
    ledger.h.yellow=-1;
    ledger.h.lums=ledger.h.count=1;
    ledger.items[0]=(OsoSavedItem){34,9,21};
    assert(prepare(&ledger,1,0,&plan) && plan.fixed==1 && !plan.count);
    assert(oso_generated_restore_credit(&ledger.h,&plan,ids) && credit.yellow==-1);
    assert(!oso_cage_lum_count());
#ifdef P54_WIRED
    /* Once the coordinator hooks are installed, exercise the actual codec
     * with no fixed actor and no pool objects anywhere in the hierarchy. */
    {
        char temp[MAX_PATH],path[MAX_PATH];
        DWORD n=GetTempPathA(MAX_PATH,temp);
        FILE *file;
        assert(n && n<MAX_PATH && GetTempFileNameA(temp,"p54",0,path));
        file=fopen(path,"w+bD"); /* CRT deletes the private scratch file on close */
        assert(file && oso_cage_lum_restore("Learn_30",awards,2));
        credit=(OsoCredit){2,0,6,{0}};
        mock_total=50;
        cells->d_ArrayElement[0]=0x81f;
        live[756]=44;
        assert(oso_saved_ledger(file,101));
        oso_cage_lum_reset();
        credit=(OsoCredit){0,0,-1,{0}};
        mock_total=0;
        cells->d_ArrayElement[0]=0x81e;
        live[756]=50;
        rewind(file);
        assert(!oso_saved_ledger(file,0) && !credit.lums && live[756]==50);
        assert(!oso_cage_lum_count() && cells->d_ArrayElement[0]==0x81e);
        cells->d_ArrayElement[0]=0xb1f;
        rewind(file);
        assert(oso_saved_ledger_mode(file,0,0) && live[756]==42 && mock_total==48);
        rewind(file);
        assert(oso_saved_ledger_mode(file,0,1) && live[756]==42 && mock_total==48);
        assert(credit.lums==2 && credit.yellow==6 && oso_cage_lum_count()==2);
        assert(oso_saved_actors(&saved,1,0) && live[756]==44 && mock_total==50);
        assert(cells->d_ArrayElement[0]==0x81f && !credit.taken[0]);
        fclose(file);
    }
#endif
    puts("PASS generated Lum receipts, typed World, restore, departure, revisit, legacy");
    return 0;
}
