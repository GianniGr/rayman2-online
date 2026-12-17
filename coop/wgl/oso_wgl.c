#include "oso_wgl.h"
#include <stdarg.h>

HDC oso_dc;
int oso_fullscreen;
static HWND owner;
static char error[1024];
static LONG_PTR prior_style;
static RECT prior_rect;

void SDL_Log(const char *fmt, ...)
{
    char message[2048];
    const char *path = getenv("OSO_GL_LOG");
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(message,sizeof(message),fmt,ap);
    va_end(ap);
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
    if (path && path[0]) {
        FILE *out = fopen(path,"a");
        if (out) { fprintf(out,"%s\n",message); fclose(out); }
    }
}

int SDL_SetError(const char *fmt, ...)
{
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(error,sizeof(error),fmt,ap);
    va_end(ap);
    return 0;
}
const char *SDL_GetError(void) { return error; }
Uint64 SDL_GetPerformanceCounter(void) { LARGE_INTEGER v; QueryPerformanceCounter(&v); return v.QuadPart; }
Uint64 SDL_GetPerformanceFrequency(void) { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v.QuadPart; }

PROC SDL_GL_GetProcAddress(const char *name)
{
    PROC proc = wglGetProcAddress(name);
    if ((UINT_PTR)proc <= 3 || (INT_PTR)proc == -1)
        proc = GetProcAddress(GetModuleHandleA("opengl32.dll"),name);
    return proc;
}

void SDL_GL_DestroyContext(HGLRC context)
{
    if (context) {
        if (wglGetCurrentContext() == context) wglMakeCurrent(NULL,NULL);
        wglDeleteContext(context);
    }
    if (oso_dc) ReleaseDC(owner,oso_dc);
    owner = NULL;
    oso_dc = NULL;
}

/* WGL needs a current bootstrap context before the 3.3 core entry point is visible. */
HGLRC SDL_GL_CreateContext(void *window)
{
    typedef HGLRC (WINAPI *CreateAttribs)(HDC,HGLRC,const int *);
    static const int attrs[] = {0x2091,3,0x2092,3,0x9126,1,0};
    PIXELFORMATDESCRIPTOR pfd = {0};
    HGLRC legacy = NULL, core = NULL;
    CreateAttribs create;
    int format;
    const char *stage = "GetDC";
    owner = (HWND)window;
    oso_dc = GetDC(owner);
    if (!oso_dc) goto fail;
    if (!GetPixelFormat(oso_dc)) {
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        pfd.iLayerType = PFD_MAIN_PLANE;
        stage = "pixel format";
        format = ChoosePixelFormat(oso_dc,&pfd);
        if (!format || !SetPixelFormat(oso_dc,format,&pfd)) goto fail;
    }
    stage = "bootstrap";
    legacy = wglCreateContext(oso_dc);
    if (!legacy || !wglMakeCurrent(oso_dc,legacy)) goto fail;
    stage = "wglCreateContextAttribsARB";
    create = (CreateAttribs)SDL_GL_GetProcAddress(stage);
    if (!create) goto fail;
    core = create(oso_dc,NULL,attrs);
    if (!core) goto fail;
    stage = "activate core";
    if (!wglMakeCurrent(oso_dc,core)) goto fail;
    wglDeleteContext(legacy);
    return core;
fail:
    SDL_SetError("WGL %s failed (%lu)",stage,GetLastError());
    wglMakeCurrent(NULL,NULL);
    if (legacy) wglDeleteContext(legacy);
    SDL_GL_DestroyContext(core);
    return NULL;
}
int SDL_GL_SetSwapInterval(int interval)
{
    typedef BOOL (WINAPI *SetSwap)(int);
    SetSwap swap = (SetSwap)SDL_GL_GetProcAddress("wglSwapIntervalEXT");
    return swap && swap(interval);
}
int SDL_GetWindowSizeInPixels(void *window,int *w,int *h)
{
    RECT r;
    if (!GetClientRect((HWND)window,&r)) return 0;
    *w = r.right; *h = r.bottom;
    return 1;
}
int SDL_GetWindowPosition(void *window,int *x,int *y)
{
    POINT p = {0,0};
    if (!ClientToScreen((HWND)window,&p)) return 0;
    *x = p.x; *y = p.y;
    return 1;
}
/* Keep the GL context and the monitor's aspect ratio in both styles. The
 * engine continues to own a fullscreen logical device even in a window. */
__declspec(dllexport) int __cdecl OSO_WindowStyle(HWND hwnd,int windowed)
{
    MONITORINFO info={sizeof(info)};
    LONG_PTR old=GetWindowLongPtr(hwnd,GWL_STYLE);
    LONG_PTR style=old & ~(WS_POPUP|WS_OVERLAPPEDWINDOW);
    RECT rect;
    if (!GetMonitorInfoA(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&info)) return 0;
    rect=info.rcMonitor;
    if (windowed) {
        int w=rect.right-rect.left,h=rect.bottom-rect.top;
        int aw=info.rcWork.right-info.rcWork.left,ah=info.rcWork.bottom-info.rcWork.top;
        int x,y;
        style|=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
        rect.left=rect.top=0;
        rect.right=min(aw*4/5,MulDiv(ah*4/5,w,h));
        rect.bottom=MulDiv(rect.right,h,w);
        if (!AdjustWindowRectEx(&rect,(DWORD)style,FALSE,GetWindowLong(hwnd,GWL_EXSTYLE))) return 0;
        x=info.rcWork.left+(aw-(rect.right-rect.left))/2;
        y=info.rcWork.top+(ah-(rect.bottom-rect.top))/2;
        OffsetRect(&rect,x-rect.left,y-rect.top);
    } else style|=WS_POPUP;
    SetLastError(0);
    if (!SetWindowLongPtr(hwnd,GWL_STYLE,style) && GetLastError()) return 0;
    if (SetWindowPos(hwnd,NULL,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,
                     SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOACTIVATE)) return 1;
    SetWindowLongPtr(hwnd,GWL_STYLE,old);
    return 0;
}

/* Borderless fullscreen preserves the user's actual display mode. */
int SDL_SetWindowFullscreen(void *window,int on)
{
    HWND hwnd = (HWND)window;
    RECT rect;
    LONG_PTR style;
    MONITORINFO info = {sizeof(info)};
    if (on == oso_fullscreen) return 1;
    if (on) {
        if (!GetMonitorInfoA(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&info) ||
            !GetWindowRect(hwnd,&prior_rect)) return 0;
        prior_style = GetWindowLongPtr(hwnd,GWL_STYLE);
        if (getenv("OSO_SETTINGS")) {
            WCHAR file[1024];
            DWORD length=GetEnvironmentVariableW(L"OSO_SETTINGS",file,1024);
            int framed=length && length<1024 && GetPrivateProfileIntW(L"Client",L"Windowed",0,file)==1;
            if (!OSO_WindowStyle(hwnd,framed)) return 0;
            oso_fullscreen=1;
            return 1;
        }
        style = (prior_style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP;
        rect = info.rcMonitor;
        if (getenv("OSO_DEMO_WINDOW")) {
            int w = min(1440,rect.right-rect.left);
            int h = min(810,rect.bottom-rect.top);
            rect.left += (rect.right-rect.left-w)/2;
            rect.top += (rect.bottom-rect.top-h)/2;
            rect.right=rect.left+w;
            rect.bottom=rect.top+h;
        }
    } else {
        style = prior_style;
        rect = prior_rect;
    }
    style = (style & ~WS_VISIBLE) | (GetWindowLongPtr(hwnd,GWL_STYLE) & WS_VISIBLE);
    SetWindowLongPtr(hwnd,GWL_STYLE,style);
    oso_fullscreen = on;
    return SetWindowPos(hwnd,NULL,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,
                        SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
}
SDL_DisplayMode *SDL_GetCurrentDisplayMode(HWND window)
{
    static SDL_DisplayMode result;
    DEVMODEA dm = {0};
    MONITORINFOEXA info = {sizeof(info)};
    dm.dmSize = sizeof(dm);
    if (!GetMonitorInfoA(MonitorFromWindow(window,MONITOR_DEFAULTTOPRIMARY),(MONITORINFO *)&info)
        || !EnumDisplaySettingsA(info.szDevice,ENUM_CURRENT_SETTINGS,&dm)) return NULL;
    result.w = dm.dmPelsWidth;
    result.h = dm.dmPelsHeight;
    result.refresh_rate = dm.dmDisplayFrequency > 1 ? (float)dm.dmDisplayFrequency : 0;
    return &result;
}
SDL_DisplayMode **SDL_GetFullscreenDisplayModes(HWND window, int *count)
{
    enum { CAP = 128 };
    SDL_DisplayMode **list = calloc(CAP,sizeof(*list) + sizeof(SDL_DisplayMode));
    SDL_DisplayMode *data;
    DEVMODEA dm = {0};
    int i, j;
    (void)window;
    *count = 0;
    if (!list) return NULL;
    data = (SDL_DisplayMode *)(list + CAP);
    dm.dmSize = sizeof(dm);
    for (i=0; *count < CAP && EnumDisplaySettingsA(NULL,i,&dm); ++i) {
        if (dm.dmBitsPerPel < 16) continue;
        for (j=0; j<*count; ++j)
            if (data[j].w==(int)dm.dmPelsWidth && data[j].h==(int)dm.dmPelsHeight) break;
        if (j != *count) continue;
        data[j].w = dm.dmPelsWidth; data[j].h = dm.dmPelsHeight;
        data[j].refresh_rate = (float)dm.dmDisplayFrequency;
        list[j] = data + j;
        ++*count;
    }
    /* The driver walks the SDL mode list backwards. Feed the engine
       ascending sizes so insertions cannot shift the three preset slots. */
    for (i=1;i<*count;++i) {
        SDL_DisplayMode *item=list[i];
        for (j=i;j>0 && (list[j-1]->w<item->w ||
             (list[j-1]->w==item->w && list[j-1]->h<item->h));--j)
            list[j]=list[j-1];
        list[j]=item;
    }
    return list;
}

/* Optional capture of this game's own completed OpenGL backbuffer. */
extern unsigned long oso_capture_hud_frame(void);
void oso_flip(void)
{
    static int frame;
    const char *path = getenv("OSO_FRAME_BMP");
    static const char *list;
    static long next;
    char name[MAX_PATH];
    if (path && !frame) {
        list = getenv("OSO_CAPTURE_AT");
        next = list ? strtol(list, NULL, 10) : 750;
    }
    if (path && ++frame == next) {
        if (list) {
            snprintf(name,sizeof(name),"%s-%04d.bmp",path,frame);
            path=name;
            list = strchr(list, ',');
            next = list ? strtol(++list, NULL, 10) : 0;
        }
        typedef void (APIENTRY *Read)(int,int,int,int,unsigned,unsigned,void*);
        Read read=(Read)SDL_GL_GetProcAddress("glReadPixels");
        RECT r;
        GetClientRect(owner,&r);
        SDL_Log("Frame %d context=%p dimensions=%dx%d",frame,wglGetCurrentContext(),r.right,r.bottom);
        SDL_Log("CaptureHUD %d %lu",frame,oso_capture_hud_frame());
        if (read && r.right>0 && r.bottom>0 && r.right<=8192 && r.bottom<=4320) {
            BITMAPINFOHEADER h={0};
            BITMAPFILEHEADER f={0};
            FILE *o;
            size_t bytes=(size_t)r.right*r.bottom*4;
            void *pixels=calloc(1,bytes);
            if(pixels) {
                read(0,0,r.right,r.bottom,0x80e1,0x1401,pixels);
                h.biSize=sizeof(h); h.biWidth=r.right; h.biHeight=r.bottom;
                h.biPlanes=1; h.biBitCount=32; h.biSizeImage=(DWORD)bytes;
                f.bfType=0x4d42; f.bfOffBits=sizeof(h)+sizeof(f); f.bfSize=f.bfOffBits+(DWORD)bytes;
                o=fopen(path,"wb");
                if(o){fwrite(&f,sizeof(f),1,o);fwrite(&h,sizeof(h),1,o);fwrite(pixels,1,bytes,o);fclose(o);}
                free(pixels);
            }
        }
    }
    SwapBuffers(oso_dc);
}
