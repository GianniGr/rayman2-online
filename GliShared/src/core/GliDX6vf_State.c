#include "GliDX6vf/GliDX6vf_State.h"

BOOL GLI_g_ActivateGliFlag = TRUE;
LONG GLI_g_SavedWidth = 0;
LONG GLI_g_SavedHeight = 0;
LONG GLI_g_SavedBpp = 0;
RECT GLI_g_ClientRect = {0};
RECT GLI_g_ScreenRect = {0};
HWND GLI_g_WindowHandle = NULL;
DWORD GLI_g_TextureFormatCount = 0;
unsigned char GLI_g_TextureFormats[GLI_TEXTURE_FORMAT_RECORD_COUNT][GLI_TEXTURE_FORMAT_RECORD_SIZE];
unsigned char GLI_g_SelectedTextureFormats[GLI_TEXTURE_FORMAT_SELECTED_COUNT];
/* 0x1000D55C */
DWORD GLI_g_ZWriteEnableState = 1;
DWORD GLI_g_ZFuncGreaterequalState = 0;
unsigned char GLI_g_TextureStageColorOp = 0xff;
unsigned char GLI_g_TextureAddressMode = 0xff;
long GLI_g_BlackPolygonVertexCount = 0;
WORD GLI_g_FogEnableState = 0;
float GLI_g_fBlackPolygonRhw = 0.8f;
GLI_tdstTLVertex GLI_g_BlackPolygonVertices[GLI_BLACK_POLYGON_MAX_VERTICES];
float GLI_g_FogEnd = 0.0f;
float GLI_g_FogSlope = 0.0f;
float GLI_g_FogStart = 0.0f;
float GLI_g_FogOffset = 0.0f;
DWORD GLI_g_FogColor = 0;
DWORD GLI_g_FogAlphaNear = 0;
DWORD GLI_g_FogAlphaFar = 0;
DWORD GLI_g_TextureMemoryCostTable[GLI_TEXTURE_COST_FORMAT_COUNT]
                                  [GLI_TEXTURE_COST_PLANE_COUNT]
                                  [GLI_TEXTURE_COST_DIMENSION_COUNT]
                                  [GLI_TEXTURE_COST_DIMENSION_COUNT];


unsigned char GLI_g_StagingBuffer[GLI_STAGING_BUFFER_SIZE];
unsigned char *GLI_g_pStagingCursor = GLI_g_StagingBuffer;   /* 0x1000D020 */
/* 0x10001300 */
DWORD GLI_g_DrawFlags = 0x14;
GLI_PipelineLabel GLI_g_PipelineLabels[GLI_PIPELINE_LABEL_MAX];
DWORD GLI_g_PipelineCount = 0;
DWORD GLI_g_PipelineBitmask = 0;
float GLI_g_ClipXMin = 0.0f;
float GLI_g_ClipXMax = 0.0f;
float GLI_g_ClipYMin = 0.0f;
float GLI_g_ClipYMax = 0.0f;
float GLI_g_ClipYGate = 0.0f;
float GLI_g_ClipXGate = 0.0f;
GLI_PipelineLabel *GLI_g_pPipelineCursor = NULL;
float *GLI_g_pUVSrc[3] = { NULL, NULL, NULL };
short *GLI_g_pIndexArray    = NULL;
short *GLI_g_pAltIndexArray = NULL;
void  *GLI_g_pElementBlock  = NULL;
float  GLI_g_VertexStride         = 0.0f;
float  GLI_g_UVScrollU         = 0.0f;
float  GLI_g_UVScrollV         = 0.0f;

const GLI_tdstDriverDevice *GLI_g_p_stDevice = NULL;

void __cdecl GLI_DRV_vSetDevice(const GLI_tdstDriverDevice *p_stDevice)
{
    GLI_g_p_stDevice = p_stDevice;
}
