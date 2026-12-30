#include <stdio.h>

#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GLI.h"
#include "ERM/CpaError.h"

void __cdecl GLI_vTextureLoadError(void *textureRecord, unsigned int hr, char const *errorString)
{
    char message[128];

    sprintf(message, "texture.c :%s : %X -> ", errorString, hr);
    Erm_fn_v_PrintErrMsg(message, ((GLI_tdstTexture *)textureRecord)->szFileName);
}
