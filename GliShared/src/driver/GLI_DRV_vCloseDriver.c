#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"

#include <stdlib.h>

void __cdecl GLI_DRV_vCloseDriver(void)
{
    GLI_tdstZListe *p_stZListe = (GLI_tdstZListe *)GLI_BIG_GLOBALS->p_TheZListe;

    GLI_g_p_stDevice->ReleaseDeviceObjects(1);
    /* the viewing list the driver allocated at its start */
    if (p_stZListe != NULL) {
        free(p_stZListe->p_ucAllocBase);
        free(p_stZListe);
        GLI_BIG_GLOBALS->p_TheZListe = NULL;
    }
}
