#pragma once

#include "cpa_std.h"

#include "GLI/GLI_BigGlobals.h"
#include "GLI/Specif/PC_Globals.h"

#define GLI_DDPF_ZBUFFER 0x00000400u
#define GLI_TEXTURE_FORMAT_RECORD_SIZE 0x20
#define GLI_TEXTURE_FORMAT_RECORD_COUNT 20
#define GLI_TEXTURE_FORMAT_SELECTED_COUNT 6
#define GLI_TEXTURE_COST_FORMAT_COUNT 6
#define GLI_TEXTURE_COST_PLANE_COUNT 2
#define GLI_TEXTURE_COST_DIMENSION_COUNT 9
#define GLI_BLACK_POLYGON_VERTEX_SIZE 0x20
#define GLI_BLACK_POLYGON_MAX_VERTICES 24

typedef struct GLI_tdstTLVertex_
{
    float sx, sy, sz, rhw;
    DWORD color, specular;
    float tu, tv;
} GLI_tdstTLVertex;

extern BOOL GLI_g_ActivateGliFlag;
extern LONG GLI_g_SavedWidth;
extern LONG GLI_g_SavedHeight;
extern LONG GLI_g_SavedBpp;
extern RECT GLI_g_ClientRect;
extern RECT GLI_g_ScreenRect;
extern HWND GLI_g_WindowHandle;

extern DWORD GLI_g_TextureFormatCount;
extern unsigned char GLI_g_TextureFormats[GLI_TEXTURE_FORMAT_RECORD_COUNT][GLI_TEXTURE_FORMAT_RECORD_SIZE];
extern unsigned char GLI_g_SelectedTextureFormats[GLI_TEXTURE_FORMAT_SELECTED_COUNT];
extern DWORD GLI_g_ZWriteEnableState;
extern DWORD GLI_g_ZFuncGreaterequalState;
extern unsigned char GLI_g_TextureStageColorOp;
extern unsigned char GLI_g_TextureAddressMode;
extern long GLI_g_BlackPolygonVertexCount;   /* 0x1000f1cc */
extern WORD GLI_g_FogEnableState;
extern float GLI_g_fBlackPolygonRhw;                                              /* 0x1000d568 */
extern GLI_tdstTLVertex GLI_g_BlackPolygonVertices[GLI_BLACK_POLYGON_MAX_VERTICES];  /* 0x1000f400 */
extern float GLI_g_FogEnd;
extern float GLI_g_FogSlope;
extern float GLI_g_FogStart;
extern float GLI_g_FogOffset;
extern DWORD GLI_g_FogColor;
extern DWORD GLI_g_FogAlphaNear;
extern DWORD GLI_g_FogAlphaFar;
extern DWORD GLI_g_TextureMemoryCostTable[GLI_TEXTURE_COST_FORMAT_COUNT]
                                        [GLI_TEXTURE_COST_PLANE_COUNT]
                                        [GLI_TEXTURE_COST_DIMENSION_COUNT]
                                        [GLI_TEXTURE_COST_DIMENSION_COUNT];

#define GLI_STAGING_BUFFER_SIZE  0x17710
#define GLI_PIPELINE_LABEL_MAX   64

typedef void (__cdecl *GLI_PipelineLabel)(void);

/* 0x1000fa20 */
extern unsigned char GLI_g_StagingBuffer[GLI_STAGING_BUFFER_SIZE];
/* 0x1000d020 */
extern unsigned char *GLI_g_pStagingCursor;
/* 0x1000d01c */
extern DWORD GLI_g_DrawFlags;
/* 0x1000df60 */
extern GLI_PipelineLabel GLI_g_PipelineLabels[GLI_PIPELINE_LABEL_MAX];
/* 0x1000df54 */
extern DWORD GLI_g_PipelineCount;
/* 0x1000fa18 */
extern DWORD GLI_g_PipelineBitmask;

extern float GLI_g_ClipXMin;
extern float GLI_g_ClipXMax;
extern float GLI_g_ClipYMin;
extern float GLI_g_ClipYMax;
extern float GLI_g_ClipYGate;
extern float GLI_g_ClipXGate;

extern GLI_PipelineLabel *GLI_g_pPipelineCursor;

extern float *GLI_g_pUVSrc[3];

extern short *GLI_g_pIndexArray;

extern short *GLI_g_pAltIndexArray;

extern void *GLI_g_pElementBlock;

extern float GLI_g_VertexStride; /* 0x1000dfb0 */

extern float GLI_g_UVScrollU;
extern float GLI_g_UVScrollV;

#define GLI_UV_SCALE   0.5f
#define GLI_UV_V_BIAS  (-1.0f)

/* The device layer the shared files call: each driver's own functions (GliGL3vf, GliVKvf), those of
   the bound driver in GLI_g_p_stDevice (GLI_DRV_vSetDevice, from the driver's table). */
typedef struct GLI_tdstDriverDevice_
{
    int  (__cdecl *ReleaseDeviceObjects)(int releaseDirectDraw);
    void (__cdecl *vClearDevice)(int clearZBuffer, int clearColor, unsigned long color);
    void (__cdecl *vPrepareForGliFullScreen)(void *hwnd);
    void (__cdecl *vSetRenderState)(DWORD ulState, DWORD ulValue);
    void (__cdecl *vSetTextureStageState)(DWORD ulStage, DWORD ulType, DWORD ulValue);
    void (__cdecl *vSetTexture)(DWORD ulStage, void *p_vTexture);
    void (__cdecl *vDrawPrimitive)(DWORD ulType, DWORD ulVertexType, void *p_vVertices, DWORD ulCount, DWORD ulFlags);
} GLI_tdstDriverDevice;

extern const GLI_tdstDriverDevice *GLI_g_p_stDevice;

#define GLI_DRV_M_SetRenderState(State, Value) \
    GLI_g_p_stDevice->vSetRenderState((DWORD)(State), (DWORD)(Value))
#define GLI_DRV_M_SetTextureStageState(Stage, Type, Value) \
    GLI_g_p_stDevice->vSetTextureStageState((DWORD)(Stage), (DWORD)(Type), (DWORD)(Value))
#define GLI_DRV_M_SetTexture(Stage, Texture) \
    GLI_g_p_stDevice->vSetTexture((DWORD)(Stage), (void *)(Texture))
#define GLI_DRV_M_DrawPrimitive(Type, VertexType, Vertices, Count, Flags) \
    GLI_g_p_stDevice->vDrawPrimitive((DWORD)(Type), (DWORD)(VertexType), (void *)(Vertices), (DWORD)(Count), (DWORD)(Flags))
