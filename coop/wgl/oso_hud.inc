/* The engine owns text, layout and HUD diagnostics. WGL only paints the
 * health meter at the final position supplied by the nameplate layout. */
static unsigned long oso_hud_frame;

/* oso_flip in oso_wgl.c pairs captures with HUD passes, including passes
 * without a visible teammate. Keep this symbol available to the linker. */
unsigned long oso_capture_hud_frame(void)
{
    return oso_hud_frame;
}

__declspec(dllexport) void __cdecl oso_hud_begin(void)
{
    ++oso_hud_frame;
}

/* Keep the pair38 calling convention. Pass NULL for unused; even a stale
 * name pointer is never read. x,y are the normalized BAR center and size
 * is one name cell divided by the logical viewport height. */
__declspec(dllexport) int __cdecl oso_hud_entry(const char *unused,float x,float y,
                                                float size,int slot,int health,int maximum)
{
    enum { max_w=384, max_h=26 };
    static unsigned int pixels[max_w*max_h];
    int width,height,w,h,left,top,fill,i,j;
    float cell;
    unsigned int color;
    (void)unused;
    if (!oso_hud_frame || slot<1 || slot>4 || maximum<=0 || health<0 || health>maximum)
        return 0;
    if (!(x>=0 && x<=1 && y>=0 && y<=1 && size>0 && size<=1)) return 0;
    width=(int)gs_xScreenWidth;
    height=(int)gs_xScreenHeight;
    cell=size*height;
    w=min(max_w,max(24,(int)(3.f*cell+.5f)));
    h=min(max_h,max(6,(int)(.2f*cell+.5f)));
    if (w>width || h>height) return 0;
    left=(int)(x*width+.5f)-w/2;
    top=(int)(y*height+.5f)-h/2;
    left=max(0,min(left,width-w));
    top=max(0,min(top,height-h));

    /* Preserve the original meter colors and a one-pixel rim. The bitmap
     * contains only the meter, with no margin or nameplate behind it. */
    fill=(int)(((long long)(w-2)*health+maximum/2)/maximum);
    if (health && !fill) fill=1;
    color=health<=maximum/4 ? 0xff5863ffu :
          health<=maximum/2 ? 0xff4acbffu : 0xffaae559u;
    for (j=0;j<h;++j) for (i=0;i<w;++i) {
        unsigned int c=0xff15100au;
        if (j>0 && j<h-1 && i>0 && i<w-1) c=i<=fill ? color : 0xff524336u;
        pixels[j*w+i]=c;
    }
    GLI_fn_vDrawBitmap(pixels,w,h,left,top,left+w-1,top+h-1);
    return 1;
}
