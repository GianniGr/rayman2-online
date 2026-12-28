/*
 =======================================================================================
  Name        : GLI_Drivers.c
  Description : The list of the renderer drivers linked into the exe (GLI/Specif/GLI_Drivers.h).
                The first one is the standard renderer: an ubi.ini that names none of them
                (the install's Direct3D and Glide drivers) gets it.
 =======================================================================================
 */
#include "GLI/Specif/GLI_Drivers.h"

#include <SDL3/SDL_stdinc.h>

extern const GLI_tdstDriver GLI_g_stDriverGL3;     /* GliGL3vf.dll/src/driver/ogl_drv.c */
#if defined(USE_GLI_VK)
extern const GLI_tdstDriver GLI_g_stDriverVK;      /* GliVKvf.dll/src/driver/vk_drv.c */
#endif /* USE_GLI_VK */

static const GLI_tdstDriver *const GLI_gs_a_p_stDriver[] =
{
    &GLI_g_stDriverGL3,
#if defined(USE_GLI_VK)
    &GLI_g_stDriverVK,
#endif /* USE_GLI_VK */
};

long (__cdecl *GLI_g_p_fn_bPictureWanted)(void) = NULL;
void (__cdecl *GLI_g_p_fn_vTakePicture)(const unsigned char *p_ucTopRow, long lPitch, long lWidth, long lHeight) = NULL;

#define GLI_C_lNbDrivers    ((long)(sizeof(GLI_gs_a_p_stDriver) / sizeof(GLI_gs_a_p_stDriver[0])))

const GLI_tdstDriver *GLI_fn_p_stFindDriver(const char *szDllFile, const char *szName)
{
    long lDriver;

    for ( lDriver = 0 ; lDriver < GLI_C_lNbDrivers ; lDriver++ )
    {
        if ( SDL_strcasecmp(GLI_gs_a_p_stDriver[lDriver]->szDllFile, szDllFile) == 0 )
            return GLI_gs_a_p_stDriver[lDriver];
    }
    for ( lDriver = 0 ; lDriver < GLI_C_lNbDrivers ; lDriver++ )
    {
        if ( SDL_strcasecmp(GLI_gs_a_p_stDriver[lDriver]->szName, szName) == 0 )
            return GLI_gs_a_p_stDriver[lDriver];
    }
    return GLI_gs_a_p_stDriver[0];
}
