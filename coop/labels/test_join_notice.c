#include "oso_join_notice.h"
#include "../wgl/oso_hud_layout.h"
#include <assert.h>

static void check_layout(void)
{
    OsoHudLayout layout;
    int i,j,x,y;
    for (x=-40; x<=640; x+=80) for (y=-50; y<=480; y+=50) {
        OsoHudRect invalid={0,0,641,100};
        oso_hud_reset(&layout,640,480);
        assert(layout.count==2);
        assert(!oso_hud_reserve(&layout,&invalid));
        /* Three overlapping heads plus timer and four joins. */
        for (i=0;i<8;i++) {
            OsoHudRect r=i<5 ? (OsoHudRect){i ? 430 : 230,60+i*20,195,26} :
                                (OsoHudRect){x,y,180,40};
            assert(oso_hud_reserve(&layout,&r));
            assert(r.x>=0 && r.y>=0 && r.x+r.w<=640 && r.y+r.h<=480);
            for (j=0;j<layout.count-1;j++)
                assert(!oso_hud_overlap(layout.used[j],r));
        }
    }
    /* First join previously covered the left edge of the cage icon. */
    oso_hud_reset(&layout,1920,1080);
    {
        OsoHudRect join={1638,226,161,45};
        assert(oso_hud_reserve(&layout,&join));
        assert(join.y>=293 && !oso_hud_overlap(layout.used[1],join));
    }
}

int main(void)
{
    OsoJoinNotices q = {0};
    unsigned m;
    int local, i;
    check_layout();
    for (local=1; local<=4; ++local) {
        for (m=1; m<=15; ++m) {
            if (!(m & (1u << (local-1)))) continue;
            memset(&q, 0, sizeof q);
            oso_join_roster(&q, local, m, 1);
            for (i=1; i<=4; ++i) {
                const char *line = oso_join_line(&q,local,i,"Old",60000);
                if (i == local) assert(line && !strcmp(line,"You joined"));
                else assert(!line);
            }
            oso_join_roster(&q, local, m, 61999);
            assert(!oso_join_line(&q,local,local,"Rename",63500));
            oso_join_roster(&q, local, 15, 64000);
            for (i=1; i<=4; ++i) {
                const char *line;
                assert(!oso_join_line(&q,local,i,"Player",64100));
                line = oso_join_line(&q,local,i,"Gianni",64600);
                if (m & (1u << (i-1))) assert(!line);
                else assert(line && !strcmp(line,"Gianni joined"));
            }
        }
    }
    memset(&q,0,sizeof q);
    oso_join_roster(&q,1,1,100);
    oso_join_roster(&q,1,3,200);
    oso_join_roster(&q,1,1,300);
    assert(!oso_join_line(&q,1,2,"Gone",1200));
    oso_join_roster(&q,1,3,UINT32_MAX - 100);
    assert(!oso_join_line(&q,1,2,"Old",401));
    assert(!strcmp(oso_join_line(&q,1,2,"123456789012345",510),"123456789012345 joined"));
    assert(!strcmp(oso_join_line(&q,1,2,"New",600),"123456789012345 joined"));
    assert(!oso_join_line(&q,1,2,"New",4010));
    return 0;
}
