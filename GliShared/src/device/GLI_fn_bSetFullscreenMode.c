#include "GliDX6vf/GliDX6vf.h"

#include <SDL3/SDL.h>

/* The window takes the display mode lWidth x lHeight closest to it, fullscreen. On a hidden
   window SDL keeps the request and applies it when the window is shown. A mode the system
   refuses gives the desktop's mode instead (borderless fullscreen): the engine still draws
   lWidth x lHeight, the viewport scales it to the screen */
long __cdecl GLI_fn_bSetFullscreenMode(SDL_Window *p_stWindow, long lWidth, long lHeight)
{
    SDL_DisplayMode stMode;

    if ( SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(p_stWindow), (int)lWidth,
                                             (int)lHeight, 0.0f, false, &stMode)
         && SDL_SetWindowFullscreenMode(p_stWindow, &stMode)
         && SDL_SetWindowFullscreen(p_stWindow, true) )
    {
        return 1;
    }
    SDL_Log("GLI: fullscreen %ldx%ld: %s; the desktop's mode instead", lWidth, lHeight, SDL_GetError());
    return SDL_SetWindowFullscreenMode(p_stWindow, NULL) && SDL_SetWindowFullscreen(p_stWindow, true);
}
