#include <assert.h>
#include <string.h>
#include "oso_scene.h"
int main(void)
{
    OsoScene s = {0};
    unsigned local, other;
    assert(oso_scene_load(&s, 2));
    assert(!oso_scene_accept(&s, 1, 200, 17));
    assert(oso_scene_accept(&s, 2, 1, 17));
    assert(oso_show_extra(&s, 0) && !oso_show_extra(&s, 1));
    for (local=1; local<=4; ++local)
        for (other=1; other<=4; ++other)
            assert(!oso_show_plate(&s,local,other,15,1));
    assert(oso_scene_accept(&s, 2, 3, 0));
    assert(!oso_scene_accept(&s, 2, 2, 17));
    assert(oso_show_extra(&s, 1));
    for (local=1; local<=4; ++local)
        for (other=1; other<=4; ++other)
            assert(oso_show_plate(&s,local,other,15,1) == (local!=other));
    assert(!oso_show_plate(&s,1,2,1,1));
    assert(!oso_show_plate(&s,1,2,3,0));
    assert(oso_scene_accept(&s, 2, 4, 18));
    assert(oso_scene_load(&s, 3) && !s.scene);
    {
        char lines[3][32];
        assert(!oso_guide_handle(505) && !oso_guide_handle(oso_guide_token(0,0,1)));
        assert(!oso_guide_handle(0xaa000001ul) && !oso_guide_handle(0xc8000001ul));
        assert(!oso_guide_handle(0xe4000001ul) && !oso_guide_handle(0xe1000000ul));
        assert(oso_guide_handle(oso_guide_token(0,7,1))==505);
        assert(oso_guide_handle(oso_guide_token(0,15,9))==513);
        assert(oso_guide_handle(oso_guide_token(1,17,1))==515);
        assert(oso_guide_handle(oso_guide_token(1,18,7))==521);
        assert(oso_guide_handle(oso_guide_token(2,20,1))==524);
        assert(oso_guide_handle(oso_guide_token(2,25,3))==526);
        assert(oso_guide_lines("/o400:ABC/L:/o200:F1/o400: \xe9/E1:",lines));
        assert(!strcmp(lines[0],"ABC") && !strcmp(lines[1],"F1 \xe9"));
        assert(!oso_guide_lines(NULL,lines) && !lines[0][0] && !lines[1][0]);
        assert(!oso_guide_lines("ABC/L:",lines));
        assert(!oso_guide_lines("/L:ABC",lines));
        assert(oso_guide_lines("ABC/L:DEF/L:GHI",lines)==3 && !strcmp(lines[2],"GHI"));
        assert(oso_guide_lines("ABC/L:DEF",lines)==2 && !lines[2][0]);
        assert(!oso_guide_lines("ABC/L:DEF/L:GHI/L:JKL",lines));
        assert(!oso_guide_lines("ABC/L:DEF/o400",lines));
        assert(!oso_guide_lines("ABC/L:DEF/unknown:",lines));
        assert(!oso_guide_lines("ABC/L:01234567890123456789012345678901",lines));
    }
    {
        OsoGuideSync sync={0};
        unsigned long token;
        assert(!oso_page_number(3000));
        for (local=1;local<=9;local++) {
            token=oso_guide_token(0,0xfffffffful,local);
            assert(token>0x80000000ul && token<=0xfffffffful && oso_page_number(token)==local);
        }
        oso_guide_snapshot(&sync,1,7,oso_guide_token(0,120,4));
        assert(sync.approved==3 && !sync.local);
        for (local=1;local<=3;local++) {
            oso_guide_local_edge(&sync,4,11);
            assert(oso_guide_local_button(&sync,0));
            assert(!oso_guide_local_button(&sync,1));
            oso_guide_local_edge(&sync,11,4);
        }
        oso_guide_local_edge(&sync,4,11);
        assert(!oso_guide_local_button(&sync,1));
        oso_guide_snapshot(&sync,1,6,0); /* old release */
        assert(!oso_guide_local_button(&sync,1));
        oso_guide_snapshot(&sync,1,8,oso_guide_token(0,121,5));
        assert(oso_guide_local_button(&sync,0));
        oso_guide_snapshot(&sync,2,9,0);
        assert(!sync.page && !sync.approved && !sync.local);
        oso_guide_snapshot(&sync,2,10,42); /* normal scene */
        assert(oso_guide_local_button(&sync,1));
        oso_guide_snapshot(&sync,2,11,oso_guide_token(0,122,7));
        oso_guide_snapshot(&sync,0,0,0); /* disconnect */
        assert(!sync.page && !sync.approved && !sync.local);
    }
    return 0;
}
