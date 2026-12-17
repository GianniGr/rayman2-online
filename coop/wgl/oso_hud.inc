#include <stdio.h>
#include <stdlib.h>
#include "oso_hud_layout.h"
/* Cache a small antialiased HUD texture per line. Names and status are
 * ASCII. The reviewed local guide tables use Western Windows-1252. */
typedef struct {
    char text[32];
    int width, height, size, health, maximum;
    unsigned int pixels[768 * 96];
} OSO_Text;

static int oso_raster(OSO_Text *line,const char *text,int height,int timer,int health,int maximum)
{
    BITMAPINFO info={0};
    SIZE extent;
    HDC dc=CreateCompatibleDC(NULL);
    HFONT font,prev;
    HBITMAP image,old;
    unsigned int *mask=NULL;
    WCHAR wide[32];
    int i, count, ok=0, len=(int)strlen(text);
    int bar = !timer && health>=0 && maximum>0 && health<=maximum;
    int bar_h=bar ? max(4,height/5) : 0;
    int extra=bar ? bar_h+8 : 0;
    if (!dc) return 0;
    if (len<=0 || len>=32 || MultiByteToWideChar(1252,0,text,len,wide,32)!=len) {
        DeleteDC(dc);
        return 0;
    }
    if (timer==2) CharUpperBuffW(wide,len);
    font=CreateFontA(-height,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                     OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,"Segoe UI");
    if (!font) { DeleteDC(dc); return 0; }
    prev=SelectObject(dc,font);
    if (!GetTextExtentPoint32W(dc,wide,len,&extent) || extent.cx>744 || extent.cy+extra>88) goto done;
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=bar ? max(height*4,extent.cx+24) : extent.cx+24;
    info.bmiHeader.biHeight=-(extent.cy+8+extra);
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void **)&mask,NULL,0);
    if (!image) goto done;
    old=SelectObject(dc,image);
    SetBkColor(dc,RGB(0,0,0));
    SetTextColor(dc,RGB(255,255,255));
    count=info.bmiHeader.biWidth*(-info.bmiHeader.biHeight);
    memset(mask,0,count*sizeof(*mask));
    if(TextOutW(dc,(info.bmiHeader.biWidth-extent.cx)/2,4,wide,len) && GdiFlush()) {
        line->width=info.bmiHeader.biWidth;
        line->height=-info.bmiHeader.biHeight;
        for (i=0;i<count;++i) {
            unsigned int a=mask[i]&255, x=i%line->width, y=i/line->width;
            int dx=max(0,7-min((int)x,line->width-1-(int)x));
            int dy=max(0,7-min((int)y,line->height-1-(int)y));
            unsigned int r=12+a*(timer?243:186)/255, g=22+a*(timer==2?228:timer?202:224)/255;
            unsigned int b=38+a*(timer==2?187:timer?93:217)/255;
            if (timer==2) line->pixels[i]=r|(g<<8)|(b<<16)|0xff000000u;
            else line->pixels[i]= dx*dx+dy*dy>49 ? 0 : r|(g<<8)|(b<<16)|((204+a/5)<<24);
        }
        if (bar) {
            int w=line->width-18, y0=line->height-7-bar_h;
            int fill=health ? max(1,(w*health+maximum/2)/maximum) : 0;
            unsigned color = (health*4<=maximum) ? 0xff5863ffu :
                             (health*2<=maximum) ? 0xff4acbffu : 0xffaae559u;
            int x,y;
            for (y=-1;y<=bar_h;++y) for (x=-1;x<=w;++x) {
                unsigned c=0xff15100au;
                if (y>=0 && y<bar_h && x>=0 && x<w)
                    c=x<fill ? color : 0xff524336u;
                line->pixels[(y0+y)*line->width+9+x]=c;
            }
        }
        line->health=health;
        line->maximum=maximum;
        line->size=height;
        strcpy(line->text,text);
        ok=1;
    }
    SelectObject(dc,old);
    DeleteObject(image);
done:
    SelectObject(dc,prev);
    DeleteObject(font);
    DeleteDC(dc);
    return ok;
}

static OsoHudLayout oso_layout;
static unsigned long oso_hud_frame;

/* The window can swap during loading without drawing a gameplay HUD.
 * Associate optional backbuffer captures with the actual last HUD pass. */
unsigned long oso_capture_hud_frame(void)
{
    return oso_hud_frame;
}
static FILE *oso_hud_log;

/* A single band covers the native typewriter area when present. Guests
 * away from the guide see the same local language layout. Keep this
 * path separate from oso_hud_entry, whose diagnostics include its text. */
static int oso_guide_panel(const char *first,const char *second,const char *third)
{
    static OSO_Text cache[3];
    static const unsigned int panel=0xff26160cu;
    const char *rows[3]={first,second,third};
    int count=third ? 3 : 2;
    int w=oso_layout.width,h=oso_layout.height,i,y;
    int height=min(52,min(h/21,w/24));
    OsoHudRect box={w/8,77*h/100,3*w/4,19*h/100};
    if (third) { box.y=71*h/100; box.h=25*h/100; }
    if (w<320 || h<240 || oso_layout.count<OSO_HUD_RESERVED) return 0;
    for (i=0;i<count;++i)
        if (!rows[i] || !*rows[i] || strlen(rows[i])>=32) return 0;
    for (;height>=10;--height) {
        for (i=0;i<count;++i) {
            OSO_Text *line=cache+i;
            if ((height!=line->size || strcmp(rows[i],line->text)) &&
                !oso_raster(line,rows[i],height,2,-1,0)) break;
            if (line->width>box.w-8 || line->height>box.h/count) break;
        }
        if (i==count) break;
    }
    if (i!=count || !oso_hud_reserve(&oso_layout,&box)) return 0;
    GLI_fn_vDrawBitmap(&panel,1,1,box.x,box.y,box.x+box.w-1,box.y+box.h-1);
    y=box.y+(box.h-cache[0].height-cache[1].height-(third ? cache[2].height : 0))/2;
    for (i=0;i<count;++i) {
        OSO_Text *line=cache+i;
        int x=box.x+(box.w-line->width)/2;
        GLI_fn_vDrawBitmap(line->pixels,line->width,line->height,x,y,x+line->width-1,y+line->height-1);
        y+=line->height;
    }
    return 1;
}

__declspec(dllexport) int __cdecl oso_hud_guide(const char *first,const char *second)
{
    return oso_guide_panel(first,second,NULL);
}

__declspec(dllexport) int __cdecl oso_hud_guide3(const char *first,const char *second,const char *third)
{
    return third && oso_guide_panel(first,second,third);
}

__declspec(dllexport) void __cdecl oso_hud_begin(void)
{
    if (!oso_hud_frame) {
        const char *path=getenv("OSO_HUD_LOG");
        if (path && *path) oso_hud_log=fopen(path,"ab");
    }
    ++oso_hud_frame;
    if (oso_hud_log && (oso_layout.width!=(int)gs_xScreenWidth ||
                        oso_layout.height!=(int)gs_xScreenHeight))
        fprintf(oso_hud_log,"VIEWPORT %lu %d %d\n",oso_hud_frame,
                (int)gs_xScreenWidth,(int)gs_xScreenHeight);
    oso_hud_reset(&oso_layout,(int)gs_xScreenWidth,(int)gs_xScreenHeight);
}

__declspec(dllexport) int __cdecl oso_hud_entry(const char *text,float x,float y,float size,int slot,int health,int maximum)
{
    /* One cache per seat and one per visible status line. Two shared cache
     * entries rerasterized every name on every frame with three teammates. */
    static OSO_Text cache[10];
    OSO_Text *line;
    int timer=slot==0;
    int height=min(52,max(18,(int)(size*gs_xScreenHeight*.8f)));
    OsoHudRect box;
    if (slot<0 || slot>4 || !text || !*text || strlen(text)>=sizeof(line->text)) return 0;
    if (oso_layout.count<OSO_HUD_RESERVED) return 0;
    line=&cache[timer ? 4+min(5,oso_layout.count-OSO_HUD_RESERVED) : slot-1];
    if ((line->size!=height || line->health!=health || line->maximum!=maximum ||
         strcmp(text,line->text)) && !oso_raster(line,text,height,timer,health,maximum)) return 0;
    box=(OsoHudRect){(int)(x*gs_xScreenWidth)-line->width/2,
                     (int)(y*gs_xScreenHeight)-line->height/2,line->width,line->height};
    if (!oso_hud_reserve(&oso_layout,&box)) return 0;
    oso_blend_text=1;
    GLI_fn_vDrawBitmap(line->pixels,box.w,box.h,box.x,box.y,box.x+box.w-1,box.y+box.h-1);
    oso_blend_text=0;
    if (oso_hud_log) {
        fprintf(oso_hud_log,"HUD %lu %d %d %d %d %d %d %d %s\n",oso_hud_frame,
                slot,health,maximum,box.x,box.y,box.w,box.h,text);
        fflush(oso_hud_log);
    }
    return 1;
}
