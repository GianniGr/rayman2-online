#pragma once

/* One engine thread (GAM/sdl_main.c): nothing to guard, no draw lock, as in the original
   engine's console build (fn_hGetDrawSemaphore gives 0) */
#define GAM_PC_M_ulWaitDrawSemaphore(hSemaphore)
#define GAM_PC_M_bReleaseDrawSemaphore(hSemaphore)
