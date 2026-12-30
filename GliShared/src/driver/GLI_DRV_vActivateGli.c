#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"

void __cdecl GLI_DRV_vActivateGli(void *hwnd, int active)
{
    GLI_g_ActivateGliFlag = active;

    if (active != 0) {
        GLI_g_p_stDevice->vPrepareForGliFullScreen(hwnd);
    }
}
