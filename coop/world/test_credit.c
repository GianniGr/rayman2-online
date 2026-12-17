#include "oso_credit_ledger.h"
#include <stdio.h>
#define CHECK(x) do { ++tests; if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1; } } while (0)
static int check_bits(unsigned key,unsigned weight,unsigned before,unsigned after)
{
    OsoLumBits first={before,0}, last={after,0};
    return oso_lum_new_bits(key,weight,first,last);
}
int main(void)
{
    int tests=0;
    unsigned i,j;
    unsigned long ids[]={44,74,65536}, duplicate[]={44,44}, bad[]={1,65537};
    OsoCredit s={0,0,-1,{0}}, prev;
    CHECK(oso_rescue_key("Learn_10",78,27,36)==840);
    CHECK(oso_rescue_key("Morb_10",78,26,38)==913);
    CHECK(oso_rescue_key("Plum_00",78,24,31)==884);
    CHECK(oso_rescue_key("chase_10",58,22,30)==856);
    CHECK(!oso_rescue_key("Morb_10",78,27,36));
    CHECK(!oso_rescue_key("Plum_00",78,26,38));
    CHECK(!oso_rescue_key("Chase_100",58,22,30));
    CHECK(oso_rescue_key("Nave_15",48,19,25)==895);
    CHECK(oso_rescue_key("Nave_15",100,19,25)==896);
    CHECK(oso_rescue_key("Plum_10",51,25,30)==886);
    CHECK(!oso_rescue_key("Nave_20",48,19,25));
    CHECK(!oso_rescue_key("Plum_00",51,25,30));
    CHECK(oso_lum_mask(896,1)==0x80000000u);
    CHECK(check_bits(896,1,0x40000000u,0xc0000000u));
    CHECK(!check_bits(896,1,0x40000000u,0x80000000u));
    for (i=0;i<sizeof oso_cage_profiles/sizeof *oso_cage_profiles;i++) {
        const OsoCageProfile *p=oso_cage_profiles+i;
        unsigned mask=oso_lum_mask(p->key,1);
        OsoLumBits before={~mask,0}, after={~0u,0};
        uint32_t cells[45]={0};
        CHECK(mask && oso_cage_profile(p->level,p->id)==p);
        CHECK(oso_rescue_key(p->level,p->id,p->family,p->model)==p->key);
        CHECK(!oso_rescue_key(p->level,p->id,p->family+1,p->model));
        CHECK(!oso_rescue_key(p->level,p->id,p->family,p->model+1));
        CHECK(oso_profile_grant(p,p->key,before,after,255,0));
        CHECK(!oso_profile_grant(p,p->key+32,before,after,0,1));
        CHECK(!oso_profile_grant(p,p->key,before,after,0,0));
        CHECK(!oso_profile_grant(p,p->key,after,after,0,1));
        {
            /* Learn_10 restore 3811 repeated cage 78 at native tick
             * 3929. Its ownership word stayed 128 as the byte rose from 1 to 2. */
            OsoLumBits owned={mask,0}, other={mask | (mask==1u ? 2u : 1u),0};
            OsoLumBits tail={mask,1};
            CHECK(oso_cage_repeat(p,p->key,owned,owned,1,2,2,4));
            CHECK(oso_cage_repeat(p,p->key,other,other,255,0,5,4));
            CHECK(!oso_cage_repeat(NULL,p->key,owned,owned,1,2,2,4));
            CHECK(!oso_cage_repeat(p,p->key+32,owned,owned,1,2,2,4));
            CHECK(!oso_cage_repeat(p,p->key,before,after,1,2,2,4));
            CHECK(!oso_cage_repeat(p,p->key,before,before,1,2,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,other,1,2,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,tail,1,2,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,1,1,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,1,3,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,256,1,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,255,256,2,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,1,2,3,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,1,2,7,4));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,1,2,5,6));
            CHECK(!oso_cage_repeat(p,p->key,owned,owned,1,2,2,2));
        }
        cells[(p->key-1)/32]=mask;
        CHECK(oso_owned_key(cells,p->key,1));
        for (j=0;j<i;j++) CHECK(!oso_owned_key(cells,oso_cage_profiles[j].key,1));
    }
    CHECK(oso_credit_add(&s,44,1) && s.lums==1 && s.yellow==-1);
    CHECK(!oso_credit_add(&s,44,1) && s.lums==1);
    CHECK(!oso_credit_add(&s,44,2) && !s.cages);
    CHECK(oso_credit_add(&s,74,2) && s.cages==1);
    CHECK(!oso_credit_add(&s,0,1));
    CHECK(!oso_credit_add(&s,65537,1));
    CHECK(!oso_credit_add(&s,10,3));
    CHECK(oso_credit_add(&s,65536,1) && s.lums==2);
    CHECK(oso_credit_add(&s,1,1) && s.lums==3);
    CHECK(oso_credit_load(&s,2,1,-1,ids,3) && s.lums==2 && s.cages==1);
    CHECK(!oso_credit_add(&s,44,1) && !oso_credit_add(&s,74,2));
    CHECK(oso_credit_add(&s,1,1) && s.lums==3);
    prev=s;
    CHECK(!oso_credit_load(&s,1,1,-1,duplicate,2));
    CHECK(!oso_credit_load(&s,1,1,-1,bad,2));
    CHECK(!oso_credit_load(&s,2,1,-1,ids,2));
    CHECK(!oso_credit_load(&s,2,1,-1,NULL,3));
    CHECK(!oso_credit_load(&s,0,0,1001,NULL,0));
    CHECK(!oso_credit_load(&s,0,0,-2,NULL,0));
    CHECK(!oso_credit_load(&s,65536,1,1,NULL,0));
    CHECK(!memcmp(&prev,&s,sizeof s));
    CHECK(oso_credit_load(&s,0,0,-1,NULL,0));
    CHECK(oso_credit_add(&s,44,1) && s.lums==1 && !s.cages && s.yellow==-1);
    CHECK(!oso_credit_delta(&s,2,1,1,1,50,49));
    CHECK(!oso_credit_delta(&s,1,0,1,1,50,49));
    CHECK(!oso_credit_delta(&s,1,1,0,1,50,49));
    CHECK(!oso_credit_delta(&s,1,1,1,2,50,49));
    CHECK(!oso_credit_delta(&s,1,1,1,1,50,50));
    CHECK(!oso_credit_delta(&s,1,1,1,1,50,48));
    CHECK(!oso_credit_delta(&s,1,1,1,1,49,48));
    CHECK(oso_credit_delta(&s,1,1,1,1,50,49) && s.yellow==1);
    CHECK(!oso_credit_delta(&s,1,1,1,1,50,49) && s.yellow==1);
    CHECK(oso_credit_delta(&s,1,1,1,1,49,48) && s.yellow==2);
    {
        OsoLumEvidence before = {1,0,5,721,411,0}, after = {1,5,10,721,411,0};
        CHECK(!oso_lum_mask(0,1) && !oso_lum_mask(1441,1));
        CHECK(oso_lum_mask(1,1)==1u && oso_lum_mask(1440,1)==0x80000000u);
        CHECK(check_bits(166,1,0,32));
        CHECK(check_bits(720,1,384,33152));
        CHECK(!check_bits(166,1,32,32));
        CHECK(!check_bits(166,1,0,33));
        CHECK(!check_bits(166,1,1,32));
        CHECK(!check_bits(0,1,0,1));
        CHECK(!oso_lum_mask(1437,5) && !oso_lum_mask(1,2));
        CHECK(oso_lum_mask(416,5)==0x80000000u);
        CHECK(oso_lum_next_mask(416,5)==15u && !oso_lum_next_mask(411,5));
        CHECK(!oso_lum_next_mask(1437,5) && !oso_lum_next_mask(0,5));
        {
            OsoLumBits start={0,0}, end={0x80000000u,15u};
            CHECK(oso_lum_new_bits(416,5,start,end));
            end.next=7;
            CHECK(!oso_lum_new_bits(416,5,start,end));
            end.next=15; start.next=1;
            CHECK(!oso_lum_new_bits(416,5,start,end));
        }
        CHECK(check_bits(411,5,0x80000000u,0xfc000000u));
        CHECK(!check_bits(411,5,0x80000000u,0x84000000u));
        CHECK(!check_bits(416,5,0x80000000u,0x80000000u));
        CHECK(oso_yellow_weight("Bast_09",14)==5);
        CHECK(oso_yellow_weight("BAST_10",57)==5);
        CHECK(oso_yellow_weight("Bast_10",59)==1);
        CHECK(oso_yellow_weight("Bast_090",14)==1);
        CHECK(oso_yellow_weight("Water_10",14)==1);
        CHECK(oso_lum_delta(-1,0,45,40,before,after)==5);
        CHECK(!oso_lum_delta(-1,0,128,123,before,after));
        CHECK(!oso_lum_delta(-2,0,45,40,before,after));
        CHECK(oso_lum_delta(-1,0,127,122,before,after)==5);
        CHECK(oso_lum_delta(5,50,45,40,before,after)==5);
        CHECK(!oso_lum_delta(5,50,44,39,before,after));
        CHECK(!oso_lum_delta(-1,0,45,44,before,after));
        before.basic=after.basic=1;
        CHECK(!oso_lum_delta(-1,0,45,40,before,after));
        before.basic=after.basic=0;
        after.granted = 0;
        CHECK(!oso_lum_delta(-1,0,45,40,before,after));
        before.basic=after.basic=1;
        before.bundle=after.bundle=0;
        before.ordinal=255; after.ordinal=0;
        CHECK(oso_lum_delta(-1,0,37,36,before,after)==1);
        CHECK(oso_lum_delta(5,42,37,36,before,after)==1);
        after.basic=0;
        CHECK(!oso_lum_delta(-1,0,37,36,before,after));
        before.basic=0;
        CHECK(oso_lum_delta(-1,0,37,36,before,after)==1);
        after.ordinal=1;
        CHECK(!oso_lum_delta(-1,0,37,36,before,after));
        after.ordinal=0; after.id++;
        CHECK(!oso_lum_delta(-1,0,37,36,before,after));
        after.id--; after.key++;
        CHECK(!oso_lum_delta(-1,0,37,36,before,after));
    }
    {
        OsoLumEvidence a={1,0,255,53,71,OSO_BASIC_SKI}, b={1,5,4,53,71,OSO_BASIC_SKI};
        OsoLumBits prior={0,0}, bits={1984,0};
        CHECK(oso_lum_delta(-1,0,50,45,a,b)==5 && oso_lum_new_bits(71,5,prior,bits));
        bits.word-=64;
        CHECK(!oso_lum_new_bits(71,5,prior,bits));
        a.granted=5;
        CHECK(!oso_lum_delta(-1,0,50,45,a,b));
        a.granted=0; b.granted=4;
        CHECK(!oso_lum_delta(-1,0,50,45,a,b));
        b.granted=5; a.id=b.id=56;
        CHECK(!oso_lum_delta(-1,0,50,45,a,b));
        a.key=b.key=96;
        CHECK(oso_lum_delta(-1,0,50,45,a,b)==5);
        bits=(OsoLumBits){0x80000000u,15u};
        CHECK(oso_lum_new_bits(96,5,prior,bits));
        CHECK(oso_ski_lum_weight(30,61)==5 && oso_ski_lum_weight(31,51)==5);
        CHECK(!oso_ski_lum_weight(30,51) && !oso_ski_lum_weight(32,59));
        a.id=b.id=26; a.key=b.key=57;
        CHECK(!oso_lum_delta(-1,0,50,45,a,b));
        a.bundle=b.bundle=b.granted=b.ordinal=0;
        CHECK(oso_lum_delta(-1,0,50,49,a,b)==1);
    }
    printf("%d collectible checks passed.\n",tests);
    return 0;
}
