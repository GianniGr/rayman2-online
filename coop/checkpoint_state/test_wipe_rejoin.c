/* Offline: real wipe claim -> synthetic engine's health resolve and late bind. */
#include "oso_wipe.h"
#define main health_fixture_main
#include "test_health_actors.c"
#undef main

static const char run[]="0123456789abcdef0123456789abcdef";

static int claim(const OsoWipeTrace *trace,const char *ticket,unsigned ready,
                 const uint32_t ids[4],OsoWipePlan *plan)
{
    int attempted=0;
    int ok=oso_wipe_claim(&attempted,plan,trace,ticket,run,UINT64_MAX,120,ready,ids);
    assert(attempted && !oso_wipe_claim(&attempted,plan,trace,ticket,run,UINT64_MAX,120,ready,ids));
    return ok;
}

int main(void)
{
    for (unsigned count=2;count<=4;count++) {
        unsigned victims=(1u<<count)-1;
        uint32_t ids[4]={0};
        OsoWipeTrace trace={0};
        OsoHealthRow death[4]={0};
        uint8_t raw[OSO_WIPE_BYTES];
        char ticket[2*OSO_WIPE_BYTES+1];
        OsoWipePlan plan;
        trace.valid=1;
        trace.base.key=50;
        trace.base.word=6;
        memcpy(trace.base.level,"Learn_10",9);
        trace.base.health=entry;
        trace.base.health.presence=trace.base.health.continuation=(uint8_t)victims;
        for (unsigned i=0;i<4;i++) {
            if (i>=count) {
                trace.base.health.row[i]=(OsoHealthRow){0};
                continue;
            }
            death[i]=entry.row[i];
            ids[i]=death[i].owner;
            death[i].health.h=death[i].health.b=(uint8_t)(9+i);
        }
        for (int pair=0;pair<=1;pair++) {
            memcpy(trace.base.magic,pair ? "OSC8" : "OSP3",4);
            OsoWipeTrace source=trace;
            assert(oso_wipe_change(&source,6,2,1));
            assert(oso_wipe_export(raw,&source,run,UINT64_MAX,120,victims,2,death,victims));
            memcpy(raw,"OWD1",4);
            oso_wipe_put(raw+128,oso_wipe_fnv(raw,128));
            for (unsigned i=0;i<sizeof raw;i++) sprintf(ticket+2*i,"%02x",raw[i]);
            assert(claim(&trace,ticket,victims,ids,&plan));
            assert(!claim(&trace,ticket,0,ids,&plan));
            if (count<4) assert(!claim(&trace,ticket,victims|(1u<<count),ids,&plan));
            for (unsigned current=1;current<victims;current++) {
                reset("Learn_10",current,0);
                for (unsigned i=0;i<count;i++) if (!(current&(1u<<i))) {
                    owner_at(i,ids[i]);
                    uint32_t original=ids[i];
                    ids[i]=0;
                    assert(!claim(&trace,ticket,current,ids,&plan));
                    ids[i]=99;
                    assert(!claim(&trace,ticket,current,ids,&plan));
                    ids[i]=original;
                }
                if (!claim(&trace,ticket,current,ids,&plan)) {
                    fprintf(stderr,"rejected same owners: wiped=%u ready=%u\n",victims,current);
                    return 1;
                }
                assert(plan.word==2 && !memcmp(plan.health.row,death,sizeof death));
                assert(oso_health_resolve(&plan.health,&oso_health_plan,pair));
                assert(!oso_health_plan.unmatched);
                oso_health_commit();
                check_hp(0,death[0].health);
                for (unsigned i=1;i<count;i++) if (!(current&(1u<<i))) {
                    assert(st[index_for_seat[i]].ucHitPoints==12);
                    seat_at(i,&nodes[index_for_seat[i]],81+i);
                }
                ++oso_sim;
                active=oso_life.roster=victims;
                fresh=victims & ~current & 14u;
                assert(oso_health_pending());
                for (unsigned i=1;i<count;i++) check_hp(index_for_seat[i],death[i].health);
            }
        }
    }
    puts("OSP3/OSC8: held owners validated, late guest HP bound, expired/replaced IDs rejected");
    return 0;
}
