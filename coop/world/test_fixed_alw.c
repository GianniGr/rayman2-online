#include "oso_fixed_alw.h"
#include "oso_pickup_policy.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while (0)

static int check_actor(const OsoFixedAlw *a)
{
    unsigned id=a->id, key=a->key, weight=a->weight, bundle=weight==5;
    unsigned model=a->model, reset=a->reset, index=(key-1)/32;
    unsigned d[11]={1,0,0,key,bundle,0,0,0};
    OsoLumEvidence old={bundle,0,255,id,key,0}, now=old;
    unsigned i, subset, full=(1u<<weight)-1u;
    const char *level=a->level;
    CHECK(oso_fixed_alw_source(level,id)==a);
    CHECK(oso_fixed_alw_profile(level,id,9,model,5,reset,1,d)==weight);
    CHECK(!oso_fixed_alw_profile(level,id+1,9,model,5,reset,1,d));
    CHECK(!oso_fixed_alw_profile(level,id+256,9,model,5,reset,1,d));
    CHECK(!oso_fixed_alw_profile(level,id,8,model,5,reset,1,d));
    CHECK(!oso_fixed_alw_profile(level,id,9,model+256,5,reset,1,d));
    CHECK(!oso_fixed_alw_profile(level,id,9,model,0,reset,1,d));
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset^3,1,d));
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,1,1,d));
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,0,d));
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,1,NULL));
    d[0]=0;
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,1,d));
    d[0]=2;
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,1,d));
    d[0]=1; d[3]=key+1;
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,1,d));
    d[3]=key; d[4]=!bundle;
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,1,d));
    d[4]=2;
    CHECK(!oso_fixed_alw_profile(level,id,9,model,5,reset,1,d));
    d[4]=bundle;
    now.ordinal=weight-1;
    for (i=0;i<=6;i++) {
        d[7]=now.granted=i;
        CHECK(!!oso_fixed_alw_profile(level,id,9,model,5,reset,1,d)==(!i || (bundle && i==5)));
        CHECK(oso_lum_delta(-1,0,weight,0,old,now)==(i==5*bundle ? weight : 0));
    }
    now.granted=5*bundle;
    old.granted=5;
    CHECK(!oso_lum_delta(-1,0,weight,0,old,now));

    /* Exhaust every subset, including tail-only and missing-middle masks.
     * Unrelated keys immediately outside the span are already owned. */
    for (subset=0;subset<=full;subset++) {
        uint32_t cells[45]={0};
        OsoLumBits before, after;
        cells[(key-2)/32]|=1u<<((key-2)%32);
        cells[(key+weight-1)/32]|=1u<<((key+weight-1)%32);
        before.word=cells[index]; before.next=cells[index+1];
        for (i=0;i<weight;i++) if (subset&(1u<<i))
            cells[(key+i-1)/32]|=1u<<((key+i-1)%32);
        after.word=cells[index]; after.next=cells[index+1];
        CHECK(oso_owned_key(cells,key,weight)==(subset==full));
        CHECK(oso_fixed_lum_state(key,weight,after)==
              (!subset ? OSO_FIXED_LUM_EMPTY : subset==full ? OSO_FIXED_LUM_OWNED : OSO_FIXED_LUM_BLOCKED));
        CHECK(oso_lum_new_bits(key,weight,before,after)==(subset==full));
        CHECK(!oso_lum_new_bits(key,weight,after,after));
        if (subset && subset!=full) {
            OsoLumBits completed=after;
            completed.word|=oso_lum_mask(key,weight);
            completed.next|=oso_lum_next_mask(key,weight);
            CHECK(!oso_lum_new_bits(key,weight,after,completed));
        }
    }
    return 0;
}

int main(void)
{
    const unsigned offsets[]={50,0,4,8,49,12,24,48,36,40,44};
    const unsigned types[]={2,7,9,5,0,11,11,2,7,7,7};
    unsigned i,k,seen[1401]={0},distinct=0,fives=0,helic=0;
    unsigned d[11]={1,0,0,1399};
    OsoLumBits empty={0};
    CHECK(oso_fixed_alw_shape(51,11) && !oso_fixed_alw_shape(52,11) && !oso_fixed_alw_shape(51,10));
    for (i=0;i<11;i++) {
        CHECK(oso_fixed_alw_field(i,offsets[i],types[i],0,4));
        CHECK(!oso_fixed_alw_field(i,offsets[i]+1,types[i],0,4));
        CHECK(!oso_fixed_alw_field(i,offsets[i],types[i]+1,0,4));
        CHECK(!oso_fixed_alw_field(i,offsets[i],types[i],256,4));
        CHECK(!oso_fixed_alw_field(i,offsets[i],types[i],0,3));
    }
    CHECK(!oso_fixed_alw_field(11,0,0,0,4));
    CHECK(!oso_fixed_alw_source(NULL,81) && !oso_fixed_alw_source("Learn_1",81));
    CHECK(!oso_fixed_alw_source("Learn_100",81) && !oso_fixed_alw_source("Learn_10",22));
    CHECK(!oso_fixed_alw_source("Morb_00",106) && !oso_fixed_alw_source("Helic_10",46));
    CHECK(oso_fixed_alw_profile("leArN_10",81,9,13,5,3,1,d)==1);
    CHECK(!oso_fixed_alw_profile("Learn_10",81,9,19,5,3,1,d));
    CHECK(oso_gate_lum_near(2,2,81,1399,0,25.) && !oso_gate_lum_near(2,2,81,1399,1,25.));
    CHECK(!oso_gate_lum_near(2,2,81,1399,0,25.01) && !oso_gate_lum_near(2,2,81,1398,0,1.));
    CHECK(!oso_gate_lum_near(2,2,109,646,0,1.) && oso_gate_lum_near(2,2,22,1397,0,16.));
    CHECK(oso_fixed_lum_state(0,5,empty)==OSO_FIXED_LUM_BLOCKED);
    CHECK(oso_fixed_lum_state(631,2,empty)==OSO_FIXED_LUM_BLOCKED);
    CHECK(oso_lum_mask(416,5)==0x80000000u && oso_lum_next_mask(416,5)==15);
    CHECK(oso_lum_mask(631,5)==0x07c00000u && oso_lum_mask(646,5)==0x3e0u);
    CHECK(oso_lum_mask(636,5)==0xf8000000u && !oso_lum_next_mask(636,5));
    CHECK(OSO_FIXED_ALW_COUNT==67);
    for (i=0;i<OSO_FIXED_ALW_COUNT;i++) {
        const OsoFixedAlw *a=oso_fixed_alw_sources+i;
        CHECK((a->weight==1 || a->weight==5) && a->key>1 && a->key+a->weight<=1401);
        if (a->weight==5) fives++;
        if (!a->reset) {
            CHECK(a->weight==5 &&
                  ((!strcmp(a->level,"Helic_10") && a->model==10 && a->id==109 && a->key==646) ||
                   (!strcmp(a->level,"Helic_20") && a->model==12 &&
                    ((a->id==46 && a->key==631) || (a->id==47 && a->key==636)))));
            helic++;
        } else CHECK(a->reset==3);
        CHECK(!check_actor(a));
        for (k=0;k<a->weight;k++) if (!seen[a->key+k]++) distinct++;
    }
    CHECK(fives==13 && helic==3 && distinct==109);
    for (k=1;k<=1400;k++) CHECK(k>=411 && k<=420 ? seen[k]==2 : seen[k]<=1);
    puts("PASS 67 fixed Alw, 109 keys, 3 reset-0 Helic bundles; all ownership subsets");
    return 0;
}
