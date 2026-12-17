#ifdef P59_CODEC
/* Optional Windows codec pass. Use the real registration walk, bindings and
 * saved tuple reader. Each keep byte stands for an already resolved I1. */
#define main unused_checkpoint_main
#include "test_checkpoint_state.c"
#undef main
#include "oso_rescue_replay.h"

int main(void)
{
    static OsoSaved saved;
    static char live[800];
    static unsigned char table[800];
    static MockEntry reg[OSO_FLAG_COUNT+OSO_WORLD_CELLS];
    static AI_tdstDsgVarInfo info[68];
    AI_tdstDsgVar model={info,sizeof live,68}, *ptr=&model;
    AI_tdstDsgMem mem={live,&ptr};
    AI_tdstMind mind={&mem};
    Brain brain={&mind};
    Std world={2,3,3,1,0};
    tdstEngineObject obj={&world,1,&brain};
    HIE_tdstSuperObject node={NULL,NULL,&obj},root={&node};
    tdstArray *cells=(tdstArray *)(live+144);
    unsigned char keep[3]={1,1,0};
    unsigned i;
    strcpy(g_stEngineStructure.szLevelName,"Learn_30");
    strcpy(saved.h.level,"Learn_30");
    gp_stDynamicWorld=&root;
    mock_world=&node;
    cells->eType=5;
    cells->ucMaxSize=45;
    info[42]=(AI_tdstDsgVarInfo){128,21,144};
    for (i=0;i<OSO_FLAG_COUNT+OSO_WORLD_CELLS;i++) {
        unsigned off=i*4;
        MockEntry *e=reg+i;
        if (i<OSO_FLAG_COUNT)
            info[oso_flag_index[i]]=(AI_tdstDsgVarInfo){128,oso_flag_kind[i],off};
        else off=(unsigned)((char *)M_ARRAY_ELEMENT(cells,i-OSO_FLAG_COUNT)-live);
        e->p_vDataPointer=live+off;
        e->uData.stArrayData.p_ucPointer=table+off;
        e->uData.stArrayData.ulArraySize=i<OSO_FLAG_COUNT ? oso_flag_width[i] : 4;
        e->eFlags=0x5084;
        e->ucMemoryLevel=1;
        e->p_stNextEntry=SAI_g_stInternalStructure.p_stFirstEntry;
        SAI_g_stInternalStructure.p_stFirstEntry=e;
    }
    oso_replay_pending=1;
    memcpy(saved.h.magic,"OSC5",4);
    saved.h.count=3;
    saved.items[0]=(OsoSavedItem){52,17,22};
    saved.items[1]=(OsoSavedItem){24,17,22};
    saved.items[2]=(OsoSavedItem){34,9,21};
    cells->d_ArrayElement[26]=0x600; /* rescues 842,843 */
    cells->d_ArrayElement[0]=31;    /* five owned, 12 missing */
    assert(oso_saved_bindings(&saved,NULL,NULL));
    cells->d_ArrayElement[0]=1u<<11; /* opposite live state */
    assert(oso_replay_check(&saved,3,keep) && !keep[0] && keep[1] && !keep[2]);
    memcpy(saved.h.magic,"OSL1",4);
    saved.scripts=0;
    keep[0]=1;
    assert(oso_replay_check(&saved,3,keep) && keep[0] && !keep[1]);
    cells->d_ArrayElement[0]|=16;
    assert(!oso_replay_check(&saved,3,keep)); /* tail only */
    cells->d_ArrayElement[0]&=~16u;
    reg[12].ucMemoryLevel=0;
    assert(!oso_replay_check(&saved,3,keep));
    reg[12].ucMemoryLevel=1;
    memcpy(saved.h.magic,"OSC4",4);
    assert(oso_replay_check(&saved,3,keep) && !keep[0] && !keep[1]);
    memcpy(saved.h.magic,"OSP2",4);
    saved.h.count=0;
    cells->d_ArrayElement[0]=1;
    assert(oso_saved_bindings(&saved,NULL,NULL));
    assert(!oso_replay_check(&saved,0,NULL)); /* even without a retirement */
    puts("PASS replay saved/live split, two parents, partial, missing registration, legacy");
    return 0;
}
#else
/* Offline P53 allocator/actor fixture. The test supplies native events;
 * the policy itself must never allocate, grant, or move an actor. */
#define main unused_cage_lum_main
#include "../world/test_cage_lums.c"
#undef main
#define GAM_C_Activable 2
enum { eDsgVarType_Perso=9 };
static HIE_tdstSuperObject inactive,*gp_stInactiveDynamicWorld=&inactive;
#include "oso_rescue_replay.h"

static void dock_setup(void)
{
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName="Ski_10";
    oso_replay_pending=1;
    guest=0;
    init(&cage,(Standard){55,24,32,0,GAM_C_Active|GAM_C_Activable},28,7);
    cage.rule=1;
    cage.fields[2]=(AI_tdstDsgVarInfo){8,9,0};
    cage.fields[3]=(AI_tdstDsgVarInfo){12,9,0};
    cage.fields[5]=(AI_tdstDsgVarInfo){20,5,0};
    integer(&cage,8,21);
    integer(&cage,20,852);
}

/* PC I1 tests !GetBooleanInArray(d42,d5) once before hiding d2.
 * Exercise the callback before and after the authoritative World read. */
static int dock_turn(int resolved,int owned)
{
    if (cage.rule!=1 || oso_replay_wait(&cage,resolved)) return 0;
    if (owned) return 1;
    cage.rule=2;
    return -1;
}

static int dock_test(void)
{
    for (int owned=0;owned<2;owned++) {
        dock_setup();
        for (int tick=0;tick<4;tick++) if (dock_turn(0,0)) return 72;
        CHECK(dock_turn(1,owned)==(owned ? 1 : -1));
    }
    for (int bad=0;bad<19;bad++) {
        dock_setup();
        switch (bad) {
        case 0: guest=1; break;
        case 1: oso_replay_pending=0; break;
        case 2: g_stEngineStructure.szLevelName="Ski_60"; break;
        case 3: g_stEngineStructure.eEngineMode=0; break;
        case 4: cage.rule=2; break;
        case 5: cage.st.otObjectPersonalType--; break;
        case 6: cage.st.otObjectFamilyType--; break;
        case 7: cage.st.otObjectModelType--; break;
        case 8: cage.hFatherDyn=&inactive; break;
        case 9: cage.st.ucMiscFlags|=GAM_C_Always; break;
        case 10: cage.st.ucMiscFlags|=GAM_C_DesactivateAtAll; break;
        case 11: cage.st.ucMiscFlags&=~GAM_C_Active; break;
        case 12: cage.model.ulSize--; break;
        case 13: cage.model.ucNbDsgVar--; break;
        case 14: integer(&cage,20,851); break;
        case 15: integer(&cage,8,0); break;
        case 16: integer(&cage,12,22); break;
        case 17: cage.fields[2].eDsgVarTypeId=5; break;
        case 18: cage.fields[5].eSaveType=128; break;
        }
        CHECK(!oso_replay_wait(&cage,0));
    }
    oso_replay_pending=0;
    return 0;
}

static void arrive(const OsoCageLumProfile *p)
{
    visit(p->level,p->first,2);
    cage.rule=1;
    cage.st.ucMiscFlags=GAM_C_Activable;
    cage.hFatherDyn=&inactive;
    integer(&cage,12,p->count);
}

static void mark(uint32_t *words,unsigned k)
{
    words[(k-1)/32]|=oso_lum_mask(k,1);
}

int main(void)
{
    unsigned i,j,profiles=0,contacts=0;
    if (dock_test()) return 72;
    const OsoCageLumProfile *cross=oso_cage_lum_source("Morb_10",671);
    uint32_t words[45]={0};
    CHECK(cross && !oso_replay_profile("Morb_10",84)); /* non-generator */
    for (i=0;i<OSO_CAGE_LUM_PROFILES;i++) {
        const OsoCageLumProfile *p=oso_cage_lum_profiles+i;
        unsigned step=p->count>=5 ? 5 : 1;
        unsigned long id=p->id;
        /* Pre-P55 kits expose only the original 26 fixed profiles. */
        if (!oso_cage_profile(p->level,p->id)) continue;
        ++profiles;
        CHECK(oso_replay_profile(p->level,p->id)==p);
        for (j=0;j<p->count;j+=step) {
            unsigned k;
            uint64_t serial=oso_cage_lum_serial;
            arrive(p);
            memset(words,0,sizeof words);
            CHECK(!oso_replay_outstanding(p,words));
            mark(words,p->rescue);
            /* Leave exactly one contact clear. No receipts for inherited
             * bits; a parent's retirement alone cannot prove any of them. */
            for (k=0;k<p->count;k++) if (k<j || k>=j+step) {
                mark(words,p->first+k);
                own(p->first+k);
                --world.data[756];
            }
            CHECK(oso_replay_outstanding(p,words)==1 && oso_replay_fresh(&cage));
            CHECK(!oso_replay_carry(&cage,p->id));
            CHECK(oso_credit_load(&oso_credit,0,1,-1,&id,1));
            CHECK(oso_replay_carry(&cage,p->id) && !oso_replay_carry(&cage,p->id+1));
            cage.hFatherDyn=&root;
            cage.st.ucMiscFlags|=GAM_C_Active;
            oso_replay_pending=0;
            CHECK(!oso_replay_wait(&cage,0));
            oso_replay_pending=1;
            CHECK(oso_replay_wait(&cage,0) && !oso_replay_wait(&cage,1));
            CHECK(!oso_cage_lum_count() && oso_cage_lum_serial==serial);
            CHECK(!oso_credit.lums && oso_credit.cages==1 && oso_credit.yellow==-1);
            CHECK(!oso_credit_add(&oso_credit,p->id,2)); /* I1 self-retirement */
            for (k=0;k<step;k++) mark(words,p->first+j+k);
            CHECK(!oso_replay_outstanding(p,words));
#ifdef OSO_RESCUE_PROFILES_H
            /* P55's I1 hook, one real allocator callback and native I2
             * effects, including the second five when the first is owned. */
            prepare(p->first+j);
            cage.rule=1;
            spawn();
            CHECK(!oso_replay_fresh(&cage) && oso_replay_carry(&cage,p->id));
            CHECK(oso_cage_lum_slots[0].serial>serial);
            react(OK);
            CHECK(oso_credit.lums==1 && oso_credit.cages==1 && oso_credit.yellow==(int)step);
            CHECK(oso_cage_lum_count()==1 && oso_cage_lum_awards()[0].key==p->first+j);
            CHECK(!memcmp(world.data+152,words,sizeof words));
#endif
            ++contacts;
        }
    }
#ifdef OSO_RESCUE_PROFILES_H
    CHECK(profiles==63 && contacts==128);
#else
    CHECK(profiles==19);
#endif
    for (j=0;j<10;j++) {
        memset(words,0,sizeof words);
        mark(words,913);
        mark(words,671+j);
        CHECK(oso_replay_outstanding(cross,words)==-1);
    }
    for (i=0;i<13;i++) {
        arrive(cross);
        switch (i) {
        case 0: guest=1; break;
        case 1: cage.rule=2; break;
        case 2: cage.st.ucMiscFlags|=GAM_C_DesactivateAtAll; break;
        case 3: cage.st.ucMiscFlags|=GAM_C_Always; break;
        case 4: cage.st.eInitFlagWhenDeadOrTaken=3; break;
        case 5: cage.st.otObjectModelType++; break;
        case 6: integer(&cage,0,912); break;
        case 7: integer(&cage,12,5); break;
        case 8: integer(&cage,16,676); break;
        case 9: integer(&cage,28,671); break;
        case 10: cage.fields[4].eSaveType=128; break;
        case 11: cage.fields[8].eDsgVarTypeId=0; break;
        case 12: cage.hFatherDyn=&hero; break;
        }
        CHECK(!oso_replay_fresh(&cage));
    }
    printf("PASS %u replay profiles, %u outstanding contacts\n",profiles,contacts);
    return 0;
}
#endif
