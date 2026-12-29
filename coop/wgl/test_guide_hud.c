/* Keep the legacy fixture path. Guide text is now engine-owned; this
 * offline test checks every submitted pixel of the remaining WGL HUD. */
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <windows.h>

static float gs_xScreenWidth,gs_xScreenHeight;
static int calls;
static long want_x,want_y,want_w,want_h,want_fill;
static unsigned int want_color;

static void GLI_fn_vDrawBitmap(const unsigned int *pixels,long w,long h,
                               long left,long top,long right,long bottom)
{
    long x,y;
    assert(left==want_x && top==want_y && w==want_w && h==want_h);
    assert(right==left+w-1 && bottom==top+h-1);
    assert(left>=0 && top>=0 && right<gs_xScreenWidth && bottom<gs_xScreenHeight);
    for (y=0;y<h;++y) for (x=0;x<w;++x) {
        unsigned int expected=x<=want_fill ? want_color : 0xff524336u;
        if (!x || x==w-1 || !y || y==h-1) expected=0xff15100au;
        assert(pixels[y*w+x]==expected);
    }
    ++calls;
}

#include "oso_hud.inc"

static void viewport(int width,int height,int x,int y,int w,int h)
{
    unsigned long frame=oso_capture_hud_frame();
    gs_xScreenWidth=(float)width;
    gs_xScreenHeight=(float)height;
    want_x=x; want_y=y; want_w=w; want_h=h;
    oso_hud_begin();
    assert(oso_capture_hud_frame()==frame+1);
}

static void bar(const char *unused,float x,float y,int slot,int hp,int limit,
                int fill,unsigned int color)
{
    int before=calls;
    unsigned long frame=oso_capture_hud_frame();
    want_fill=fill;
    want_color=color;
    assert(oso_hud_entry(unused,x,y,.035f,slot,hp,limit)==1);
    assert(calls==before+1 && oso_capture_hud_frame()==frame);
}

int main(void)
{
    gs_xScreenWidth=640;
    gs_xScreenHeight=480;
    assert(!oso_capture_hud_frame());
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,1,1,1));
    viewport(640,480,295,237,50,6);
    assert(!oso_hud_entry("WAITING FOR HOST",.5f,.5f,.035f,0,-1,0));
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,0,1,1));
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,5,1,1));
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,2,-1,1));
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,2,2,1));
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,2,0,0));
    assert(!oso_hud_entry(NULL,.5f,.5f,0,2,1,1));
    assert(!oso_hud_entry(NULL,.5f,.5f,NAN,2,1,1));
    assert(!oso_hud_entry(NULL,-.1f,.5f,.035f,2,1,1));
    assert(!oso_hud_entry(NULL,.5f,1.1f,.035f,2,1,1));
    assert(!calls);
    bar(NULL,.5f,.5f,1,0,100,0,0);
    bar(NULL,.5f,.5f,2,1,INT_MAX,1,0xff5863ffu);
    bar(NULL,.5f,.5f,3,25,100,12,0xff5863ffu);
    bar(NULL,.5f,.5f,4,26,100,12,0xff4acbffu);
    bar(NULL,.5f,.5f,1,50,100,24,0xff4acbffu);
    bar("Legacy name",.5f,.5f,2,51,100,24,0xffaae559u);
    bar(NULL,.5f,.5f,3,INT_MAX,INT_MAX,48,0xffaae559u);
    viewport(320,240,0,0,25,6);
    bar(NULL,0,0,1,2,3,15,0xffaae559u);
    viewport(1280,720,1204,714,76,6);
    bar(NULL,1,1,4,1,2,37,0xff4acbffu);
    viewport(1920,1080,904,536,113,8);
    bar(NULL,.5f,.5f,2,1,2,56,0xff4acbffu);
    viewport(3840,2160,1807,1073,227,15);
    bar(NULL,.5f,.5f,3,1,4,56,0xff5863ffu);
    viewport(7680,4320,3648,2147,384,26);
    bar(NULL,.5f,.5f,4,1,1,382,0xffaae559u);
    viewport(20,5,0,0,0,0);
    assert(!oso_hud_entry(NULL,.5f,.5f,.035f,2,1,1));
    assert(calls==12 && oso_capture_hud_frame()==7);
    return 0;
}
