/* Offline x86 Windows GDI fixture. No driver, game, profile, or network.
 * cl /std:c11 test_guide_hud.c user32.lib gdi32.lib */
#include <assert.h>
#include <windows.h>
#include <string.h>
static int gs_xScreenWidth,gs_xScreenHeight,oso_blend_text,calls;
static unsigned int digest;

static void GLI_fn_vDrawBitmap(const unsigned int *pixels,long w,long h,
                               long left,long top,long right,long bottom)
{
    long i;
    assert(left>=0 && top>=0 && right<gs_xScreenWidth && bottom<gs_xScreenHeight);
    assert(left<right && top<bottom);
    if (!calls) assert(w==1 && h==1);
    else {
        unsigned changed=0;
        assert(right-left+1==w && bottom-top+1==h);
        for (i=0;i<w*h;++i) {
            changed+=pixels[i]!=0xff26160cu;
            digest=digest*33u+pixels[i];
        }
        assert(changed>5);
    }
    ++calls;
}

#include "oso_hud.inc"

static unsigned int frame(int w,int h,const char *text)
{
    gs_xScreenWidth=w;
    gs_xScreenHeight=h;
    oso_hud_begin();
    calls=0;
    digest=0;
    assert(oso_hud_guide(text,"123456789 12345678 12345678"));
    assert(calls==3 && !oso_blend_text);
    return digest;
}

int main(void)
{
    unsigned int one,two;
    _putenv("OSO_HUD_LOG=");
    frame(320,240,"ABCDEFGHIJK 0123456 ABCDEFG");
    frame(640,480,"ABCDEFGHIJK 0123456 ABCDEFG");
    frame(1280,720,"\xa1" "ABCD" "\xe9\xfc\xed");
    one=frame(1920,1080,"part ONE");
    two=frame(1920,1080,"part TWO");
    assert(one!=two && one==frame(1920,1080,"part ONE"));
    frame(3840,2160,"ABCDEFGHIJK 0123456 ABCDEFG");
    oso_hud_begin();
    calls=0;
    assert(!oso_hud_guide("", "B"));
    assert(!oso_hud_guide("A", NULL));
    assert(!oso_hud_guide("A","01234567890123456789012345678901"));
    assert(!oso_hud_guide3("A","B",""));
    assert(!oso_hud_guide3("A","B",NULL));
    assert(!calls);
    gs_xScreenWidth=320;
    gs_xScreenHeight=240;
    oso_hud_begin();
    assert(oso_hud_guide3("ABCDEFGHIJK 0123456 ABCDEFG","row 2","row 3"));
    assert(calls==4 && !oso_blend_text);
    return 0;
}
