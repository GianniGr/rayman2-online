/* Only linked into the graphical client. No game data or save-slot metadata
 * belongs in the persistent profile. Use Windows Unicode paths even when
 * the original game's private working directory uses the ANSI API. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void *GAM_fn_hGetWindowHandle(void);
static WCHAR settings[1024];

static int interactive(void)
{
    DWORD length;
    if (*settings) return 1;
    length=GetEnvironmentVariableW(L"OSO_SETTINGS",settings,1024);
    if (!length || length>=1024) { *settings=0; return 0; }
    return 1;
}

int oso_option(const wchar_t *key,int fallback,int maximum)
{
    wchar_t value[32], *end;
    long result;
    if (!interactive() || !GetPrivateProfileStringW(L"Client",key,L"",value,32,settings))
        return fallback;
    result=wcstol(value,&end,10);
    return !*end && result>=0 && result<=maximum ? (int)result : fallback;
}

void oso_save_option(const wchar_t *key,unsigned long value)
{
    wchar_t text[32];
    if (!interactive() || oso_option(key,-1,65535)==(int)value) return;
    swprintf(text,32,L"%lu",value);
    WritePrivateProfileStringW(L"Client",key,text,settings);
}

/* Preserve port graphics options, never renderer paths, language or keys
 * belonging to the original GOG installation. */
void oso_graphics_option(const char *section,const char *key,char *out,unsigned long size,const char *in)
{
    static const char *names[]={"Widescreen","VSync","FrameLimit","HighFrameRate",
        "Interpolation","Anisotropy","RenderScale","AntiAliasing","HDR","PixelLighting",
        "Shadows","AmbientOcclusion","GlobalIllumination","SceneryLights","MovingLights","Bloom","Rumble"};
    wchar_t name[48], value[32];
    unsigned i;
    if (!interactive() || _stricmp(section,"Rayman2")) return;
    for (i=0;i<sizeof(names)/sizeof(*names);i++)
        if (!_stricmp(key,names[i])) break;
    if (i==sizeof(names)/sizeof(*names)) return;
    MultiByteToWideChar(CP_ACP,0,names[i],-1,name,48);
    if (in) {
        if (MultiByteToWideChar(CP_ACP,0,in,-1,value,32))
            WritePrivateProfileStringW(L"Graphics",name,value,settings);
    } else if (GetPrivateProfileStringW(L"Graphics",name,L"",value,32,settings) && wcslen(value)<size)
        WideCharToMultiByte(CP_ACP,0,value,-1,out,size,NULL,NULL);
}

/* Window changes run on the window thread; projection and GL updates stay
 * on the rendering thread. Borderless fullscreen never switches desktop mode. */
enum { OSO_TOGGLE_WINDOW=WM_APP+137 };
static volatile LONG windowed;

void oso_toggle_window(void)
{
    if (interactive()) PostMessageA((HWND)GAM_fn_hGetWindowHandle(),OSO_TOGGLE_WINDOW,0,0);
}

int oso_window_message(HWND window,UINT message,WPARAM key,LPARAM flags)
{
    typedef int (__cdecl *Change)(HWND,int);
    HMODULE gl;
    Change change;
    int next;
    if (message==WM_SYSKEYDOWN && key==VK_RETURN && (flags&(1L<<29))) {
        if (!(flags&(1L<<30))) oso_toggle_window();
        return 1; /* the legacy Alt+Enter path disables all action bindings */
    }
    if (message!=OSO_TOGGLE_WINDOW || !interactive()) return 0;
    gl=GetModuleHandleA("GliGL3vf.dll");
    change=gl ? (Change)GetProcAddress(gl,"OSO_WindowStyle") : NULL;
    next=!windowed;
    if (change && change(window,next)) {
        InterlockedExchange(&windowed,next);
        oso_save_option(L"Windowed",next);
    }
    return 1;
}

int oso_panel_size(long *width,long *height)
{
    HWND window=(HWND)GAM_fn_hGetWindowHandle();
    MONITORINFO info={sizeof(info)};
    if (!interactive() || !GetMonitorInfoA(MonitorFromWindow(window,MONITOR_DEFAULTTOPRIMARY),&info)) return 0;
    *width=info.rcMonitor.right-info.rcMonitor.left;
    *height=info.rcMonitor.bottom-info.rcMonitor.top;
    InterlockedExchange(&windowed,oso_option(L"Windowed",0,1));
    return *width>=640 && *height>=480;
}
