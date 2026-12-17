#include "oso_basic_lums.h"
#include "oso_credit_ledger.h"
#include "oso_pickup_policy.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while (0)

int main(void)
{
    unsigned i,j,k,n=0,singles=0,bundles=0,crossings=0,learn=0;
    unsigned seen[1401]={0},resets[4]={0};
    unsigned d[7]={1,0,0,7,0,0,14279};
    const unsigned offset[]={0,4,8,12,21,20,16},type[]={5,7,9,5,0,2,5};
    CHECK(oso_basic_shape(22,7) && !oso_basic_shape(23,7) && !oso_basic_shape(22,8));
    for (i=0;i<7;i++) {
        CHECK(oso_basic_field(i,offset[i],type[i],0,4));
        CHECK(!oso_basic_field(i,offset[i]+1,type[i],0,4));
        CHECK(!oso_basic_field(i,offset[i],type[i]+1,0,4));
        CHECK(!oso_basic_field(i,offset[i],type[i],256,4));
        CHECK(!oso_basic_field(i,offset[i],type[i],0,3));
    }
    CHECK(!oso_basic_field(7,0,0,0,4));
    CHECK(!oso_basic_field(5,20,1,0,4) && !oso_basic_field(6,16,6,0,4));

    /* Learn_30 #34 missed credit with a live timer in the R20 trace. */
    CHECK(oso_basic_profile("leARN_30",34,9,21,5,3,1,d)>=OSO_BASIC_FIRST);
    CHECK(!oso_basic_profile("Learn_30",34,9,21,5,3,0,d));
    CHECK(!oso_basic_profile("Learn_300",34,9,21,5,3,1,d));
    CHECK(!oso_basic_profile("Learn_3",34,9,21,5,3,1,d));
    CHECK(!oso_basic_profile(NULL,34,9,21,5,3,1,d));
    CHECK(!oso_basic_profile("Learn_30",34+256,9,21,5,3,1,d));
    CHECK(!oso_basic_profile("Learn_30",34,9,21+256,5,3,1,d));
    CHECK(!oso_basic_weight(~0u,34,7) && !oso_basic_weight(1,34,7));
    d[3]=1014;
    CHECK(!oso_basic_profile("Morb_00",106,9,34,5,3,1,d));
    d[3]=1399;
    CHECK(!oso_basic_profile("Learn_10",81,9,19,5,3,1,d));
    d[3]=71; d[4]=1; d[6]=17371;
    CHECK(oso_basic_profile("Ski_60",53,9,22,5,3,1,d)==2);
    CHECK(!oso_basic_profile("Plum_10",53,9,22,5,3,1,d));
    CHECK(!oso_lum_grant_valid(2,56,71,1,0,5));
    CHECK(!oso_lum_grant_valid(1,53,71,1,0,5));
    CHECK(oso_lum_grant_valid(0,57,411,1,0,5));
    CHECK(!oso_lum_grant_valid(0,57,411,1,5,5));

    for (i=0;i<OSO_BASIC_MAP_COUNT;i++) {
        const OsoBasicMap *m=oso_basic_maps+i;
        CHECK(m->start==n && n+m->count<=sizeof oso_basic_actors/sizeof *oso_basic_actors);
        for (j=0;j<m->count;j++) {
            const OsoBasicActor *a=oso_basic_actors+n++;
            unsigned id=a->id, reset=a->reset, zone=reset ? 5u : 0u;
            unsigned bundle=a->key<0, key=(unsigned)(bundle ? -a->key : a->key);
            unsigned weight=bundle ? 5u : 1u, grant=bundle ? 5u : 0u;
            unsigned tag=i+OSO_BASIC_FIRST, word=(key-1)/32;
            OsoLumBits before={0},after={0};
            uint32_t cells[45]={0};
            CHECK(reset<4 && id && key && key+weight<=1401);
            resets[reset]++;
            if (bundle) bundles++; else singles++;
            if (!strcmp(m->level,"Learn_10")) {
                CHECK(m->model==19 && zone==5 && reset==3 && !bundle && oso_learn_basic_radius2(id,key));
                learn++;
            }
            d[0]=1; d[3]=key; d[4]=bundle; d[5]=0; d[6]=0;
            CHECK(oso_basic_profile(m->level,id,9,m->model,zone,reset,1,d)==tag);
            d[6]=~0u;
            CHECK(oso_basic_profile(m->level,id,9,m->model,zone,reset,1,d)==tag);
            CHECK(!oso_basic_profile(m->level,id,8,m->model,zone,reset,1,d));
            CHECK(!oso_basic_profile(m->level,id,9,m->model+1,zone,reset,1,d));
            CHECK(!oso_basic_profile(m->level,id,9,m->model,zone^5,reset,1,d));
            CHECK(!oso_basic_profile(m->level,id,9,m->model,zone,reset^1,1,d));
            CHECK(!oso_basic_profile(m->level,id+1,9,m->model,zone,reset,1,d));
            for (k=0;k<=5;k++) {
                d[5]=k;
                CHECK(!!oso_basic_profile(m->level,id,9,m->model,zone,reset,1,d)==(!k || k==grant));
                CHECK(oso_lum_grant_valid(tag,id,key,bundle,0,k)==(k==grant));
                CHECK(oso_lum_grant_valid(tag,id,key,bundle,k,grant)==(!k));
            }
            d[5]=0; d[4]=!bundle;
            CHECK(!oso_basic_profile(m->level,id,9,m->model,zone,reset,1,d));
            d[4]=bundle; d[3]++;
            CHECK(!oso_basic_profile(m->level,id,9,m->model,zone,reset,1,d));
            d[3]=key; d[0]=2;
            CHECK(!oso_basic_profile(m->level,id,9,m->model,zone,reset,1,d));
            CHECK(!oso_lum_grant_valid(tag,id,key,!bundle,0,bundle ? 0u : 5u));
            CHECK(!oso_lum_grant_valid(tag,id,key+1,bundle,0,grant));
            for (k=key;k<key+weight;k++) {
                CHECK(!seen[k]++ && (k<=800 || k>=1201));
                CHECK(!oso_owned_key(cells,key,weight));
                cells[(k-1)/32]|=1u<<((k-1)%32);
            }
            CHECK(oso_owned_key(cells,key,weight));
            after.word=cells[word];
            after.next=cells[word+1];
            CHECK(oso_lum_new_bits(key,weight,before,after));
            CHECK(!oso_lum_new_bits(key,weight,after,after));
            if (after.next) {
                crossings++;
                after.next=0;
                CHECK(!oso_lum_new_bits(key,weight,before,after));
            }
        }
    }
    CHECK(n==574 && singles==554 && bundles==20 && crossings && learn==4);
    CHECK(resets[0]==8 && resets[2]==2 && resets[3]==564);
    printf("PASS %u fixed basic Lums, %u keys, %u cross-word bundles\n",n,singles+5*bundles,crossings);
    return 0;
}
