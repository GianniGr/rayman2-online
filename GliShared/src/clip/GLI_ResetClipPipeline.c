#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"

/* 0x10002750 */
void __cdecl GLI_PipelineTerminal(void)
{

}

/* 0x10002760 */
void __cdecl GLI_ResetClipPipeline(void)
{
    GLI_g_PipelineLabels[0] = GLI_PipelineTerminal;
    GLI_g_PipelineBitmask   = 0;
    GLI_g_PipelineCount     = 0;
}
