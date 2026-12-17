/* Native Win32 subset used by the GL3 driver on the original engine HWND. */
#ifndef OSO_WGL_H
#define OSO_WGL_H
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
typedef void SDL_Window;
typedef HGLRC SDL_GLContext;
typedef PROC SDL_FunctionPointer;
typedef uint64_t Uint64;
typedef struct { int w, h; float refresh_rate; } SDL_DisplayMode;
#define SDL_WindowHandle(h) ((HWND)(h))
#define SDL_LogError(category, ...) SDL_Log(__VA_ARGS__)
#define SDL_ShowSimpleMessageBox(k,t,msg,w) SDL_Log("%s: %s", t, msg)
#define SDL_strlcpy(d,s,n) snprintf(d,n,"%s",s)
#define SDL_getenv getenv
#define SDL_snprintf snprintf
#define SDL_ceilf ceilf
#define SDL_floor floor
#define SDL_free free
#define SDL_GL_MakeCurrent(w,c) wglMakeCurrent((c) ? oso_dc : NULL,c)
void oso_flip(void);
#define SDL_GL_SwapWindow(w) oso_flip()
#define SDL_ShowWindow(w) ShowWindow((HWND)(w),SW_SHOWNOACTIVATE)
#define SDL_SyncWindow(w) UpdateWindow((HWND)(w))
#define SDL_RaiseWindow(w) BringWindowToTop((HWND)(w))
#define SDL_GetPrimaryDisplay() NULL
#define SDL_GetDisplayForWindow(w) ((HWND)(w))
#define SDL_WINDOW_FULLSCREEN 1
#define SDL_GetWindowFlags(w) (oso_fullscreen ? SDL_WINDOW_FULLSCREEN : 0)
extern HDC oso_dc;
extern int oso_fullscreen;
void SDL_Log(const char *fmt, ...);
int SDL_SetError(const char *fmt, ...);
const char *SDL_GetError(void);
Uint64 SDL_GetPerformanceCounter(void);
Uint64 SDL_GetPerformanceFrequency(void);
PROC SDL_GL_GetProcAddress(const char *name);
HGLRC SDL_GL_CreateContext(void *window);
void SDL_GL_DestroyContext(HGLRC context);
int SDL_GL_SetSwapInterval(int interval);
int SDL_GetWindowSizeInPixels(void *window,int *w,int *h);
int SDL_GetWindowPosition(void *window,int *x,int *y);
int SDL_SetWindowFullscreen(void *window,int on);
SDL_DisplayMode *SDL_GetCurrentDisplayMode(HWND window);
SDL_DisplayMode **SDL_GetFullscreenDisplayModes(HWND window, int *count);
#endif
#ifndef GAM_C_lExitRenderer
#define GAM_C_lExitRenderer 16 /* GAM_errlog.h gates this identifier on USE_SDL */
#endif
