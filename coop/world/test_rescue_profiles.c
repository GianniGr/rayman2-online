/* Offline policy fixture, usable before and after the ledger splice. */
#include <stdio.h>
#include <stdlib.h>
#include "oso_cage_lums.h"
#include "oso_rescue_profiles.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
static const OsoCageProfile extra[]={ OSO_EXTRA_RESCUE_ROWS };
static uint32_t cells[45];
static int registered;

static int read_cell(unsigned index,unsigned *word)
{
    CHECK(index<45);
    if (!registered) return 0;
    *word=cells[index];
    return 1;
}

static void check_grant(const OsoCageProfile *p)
{
    unsigned key=p->key, index=(key-1)/32, mask=oso_lum_mask(key,1);
    unsigned other=mask==1 ? 2 : 1;
    OsoLumBits before={other,0}, after={other|mask,0}, replaced={mask,0};
    memset(cells,0,sizeof cells);
    cells[index]=before.word;
    cells[index+1]=mask; /* same bit in another registered word */
    registered=1;
    CHECK(!oso_rescue_owned_now(p,read_cell));
    CHECK(!oso_profile_grant(p,key,before,before,0,0)); /* removal alone */
    CHECK(!oso_profile_grant(p,key,before,before,0,1));
    CHECK(!oso_profile_grant(p,key,before,after,0,0));
    CHECK(!oso_profile_grant(p,key,before,after,0,2));
    CHECK(!oso_profile_grant(p,key,before,replaced,0,1));
    CHECK(!oso_profile_grant(p,key+32,before,after,0,1));
    CHECK(oso_profile_grant(p,key,before,after,0,1));
    CHECK(oso_profile_grant(p,key,before,after,255,0));
    cells[index]=after.word;
    CHECK(oso_rescue_owned_now(p,read_cell));
    CHECK(!oso_profile_grant(p,key,after,after,255,0)); /* revisit */
    CHECK(oso_cage_repeat(p,key,after,after,255,0,5,4));
    CHECK(!oso_cage_repeat(p,key,after,after,255,0,1,4));
    registered=0;
    CHECK(!oso_rescue_owned_now(p,read_cell));
}

static void check_generator(const OsoCageProfile *p,const OsoCageLumProfile *g)
{
    unsigned key=g->first, weight=g->count>=5 ? 5u : 1u;
    unsigned index=(p->key-1)/32, mask=oso_lum_mask(p->key,1);
    OsoCageLumWorld before={{0},50,255}, after;
    unsigned i;
    memset(cells,0,sizeof cells);
    registered=1;
    /* I3 can precede W46. I1 requires the live, already-owned rescue. */
    CHECK(oso_rescue_drop_origin(p,g->family,g->model,g->reset,g->rescue,3,read_cell));
    CHECK(!oso_rescue_drop_origin(p,g->family,g->model,g->reset,g->rescue,1,read_cell));
    cells[index]=mask;
    registered=0;
    CHECK(!oso_rescue_drop_origin(p,g->family,g->model,g->reset,g->rescue,1,read_cell));
    registered=1;
    CHECK(oso_rescue_drop_origin(p,g->family,g->model,g->reset,g->rescue,1,read_cell));
    CHECK(!oso_rescue_drop_origin(p,g->family,g->model,g->reset,g->rescue,7,read_cell));
    CHECK(!oso_rescue_drop_origin(p,g->family,g->model,5-g->reset,g->rescue,1,read_cell));
    CHECK(!oso_rescue_drop_origin(p,g->family,g->model+1,g->reset,g->rescue,3,read_cell));
    CHECK(!oso_rescue_drop_origin(p,g->family,g->model,g->reset,g->rescue+32,1,read_cell));
    /* An owned parent does not credit any child. Exercise the independent
     * P53 check with and without the exact W42, W43 and W45 changes. */
    before.cells[index]=mask;
    CHECK(!oso_cage_lum_delta(g,key,weight,&before,&before,-1,0));
    after=before;
    after.remaining-=weight;
    after.ordinal=weight-1;
    for (i=key;i<key+weight;i++) after.cells[(i-1)/32]|=oso_lum_mask(i,1);
    CHECK(oso_cage_lum_delta(g,key,weight,&before,&after,-1,0));
    before.cells[index]=after.cells[index]=0;
    CHECK(!oso_cage_lum_delta(g,key,weight,&before,&after,-1,0));
}

int main(void)
{
    unsigned i,j,seen[80]={0}, generated=0, new_generated=0, map_reset=0;
    CHECK(sizeof extra/sizeof *extra==54);
    CHECK(OSO_CAGE_COUNT==26 || OSO_CAGE_COUNT==80);
    CHECK(!oso_rescue_owned_now(NULL,read_cell));
    for (i=0;i<80;i++) {
        const OsoCageProfile *p=i<OSO_CAGE_COUNT ? oso_cage_profiles+i : extra+(i-26);
        CHECK(p->key>=840 && p->key<=919 && !seen[p->key-840]++);
        CHECK(p->reset==2 || p->reset==3);
        if (p->reset==3) ++map_reset;
        if (i<OSO_CAGE_COUNT) {
            CHECK(oso_cage_profile(p->level,p->id)==p);
            CHECK(oso_rescue_key(p->level,p->id,p->family,p->model)==p->key);
        } else CHECK(!oso_cage_profile(p->level,p->id));
        check_grant(p);
        for (j=0;j<OSO_CAGE_LUM_PROFILES;j++) {
            const OsoCageLumProfile *g=oso_cage_lum_profiles+j;
            if (g->id!=p->id || !oso_cage_lum_level(g->level,p->level)) continue;
            check_generator(p,g);
            ++generated;
            if (i>=26) ++new_generated;
        }
    }
    CHECK(generated==63 && new_generated==44 && map_reset==23);
    CHECK(!oso_cage_lum_count());
    puts("80 rescue identities, 63 generator origins, 17 non-generators");
    return 0;
}
