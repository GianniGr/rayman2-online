/*
 ----------------------------------------------------------------------------------------
  ogl_draw.c : rendering of the OpenGL 3.3 driver.

  The Direct3D 6 driver draws pre-transformed vertices (GLI_tdstTLVertex: screen x, y, z,
  rhw, colour, specular with the fog factor in its alpha, u, v) as triangle and line lists,
  under a few render and texture-stage states. Its device-independent files (the clip
  pipeline, the render-state helpers, the opaque texture selection) reach the device only
  through GLI_DRV_M_SetRenderState, _SetTextureStageState, _SetTexture and _DrawPrimitive
  (GliDX6vf_State.h). This file is the GL branch of those four: it keeps the states as the
  device does, and maps them to GL state and to one shader program when a list is drawn.

  State mapping (the states the Direct3D 6 driver sets):
    ZENABLE / ZWRITEENABLE / ZFUNC          depth test, depth mask, depth function
    ALPHABLENDENABLE / SRCBLEND / DESTBLEND blending
    ALPHATESTENABLE / ALPHAFUNC / ALPHAREF  discard in the fragment shader
    COLORKEYENABLE                          discard of key texels (alpha 0, see ogl_tex.c)
    FOGENABLE / FOGCOLOR                    vertex fog: specular alpha mixes the fog colour
    COLOROP / ALPHAOP (stage 0)             SELECTARG1 (texture), MODULATE (texture * diffuse)
    ADDRESSU / ADDRESSV                     wrap modes of the bound texture
    CULLMODE (none), DITHERENABLE, SPECULARENABLE (off), filters (linear): fixed

  The hardware branch's resident elements (ogl_hw.c) are drawn here too, under the same
  states, by a second program (GLI_HwElement.vert with the same fragment shader; with
  per-pixel lighting on, a third: GLI_HwElement.vert and .frag built with GLI_HW_PIXEL): their
  per-draw data goes into a ring buffer, its header read as a uniform block and its points
  and lights as a texture buffer. The element draws are kept back, their data staged, until
  the next draw of the PC branch or the end of the frame: one upload for all of them (an upload
  per draw cost about 1 ms per frame on an Intel UHD 620). The element draws add culling, the clip window as a
  scissor and the near plane as a clip distance; every draw of the PC branch selects its own
  program again, which turns them off.
 ----------------------------------------------------------------------------------------
 */
#include "GliGL3vf/GliGL3vf.h"
#include "GliDX6vf/GLI_DX6Constants.h"
#include "GliGL3vf/GLI_HwShared.h"

#include <SDL3/SDL.h>
#include "PRF.h"
#include <stdarg.h>
#include <string.h>

GLI_tdstGLFunctions GLI_g_stGL;

#define M_GL(Name)  (GLI_g_stGL.p_fn_##Name)

/* Render states kept as the device keeps them, by state number */
#define C_lNbRenderStates   0x100
#define C_lNbStageStates    0x20

#define C_lAttribPosition   0
#define C_lAttribColor      1
#define C_lAttribSpecular   2
#define C_lAttribUV         3

static DWORD gs_a_ulRenderState[C_lNbRenderStates];
static DWORD gs_a_ulStageState[C_lNbStageStates];
static GLI_tdstGLTexture *gs_p_stTexture = NULL;

static GLuint gs_uiProgram = 0;         /* the PC branch's (gs_stTLProgram's), 0: no renderer */
static GLuint gs_uiVertexArray = 0;
static GLuint gs_uiVertexBuffer = 0;
static GLuint gs_uiBitmapTexture = 0;
#if defined(RAYMAN2_PERFORMANCE)
/* the size of the bitmap the bitmap texture holds (0: none) */
static long gs_lBitmapWidth = 0;
static long gs_lBitmapHeight = 0;
#endif /* RAYMAN2_PERFORMANCE */

/* a shader program and its uniforms' locations (the fragment shader's are the same names in
   both programs) */
typedef struct GLI_tdstGLProgram_
{
    GLuint  uiProgram;              /* 0: none */
    GLint   iUScreenSize;
    GLint   iUTexture;
    GLint   iUHasTexture;
    GLint   iUAlphaFormat;
    GLint   iUColorOp;
    GLint   iUAlphaOp;
    GLint   iUColorKey;
    GLint   iUAlphaTest;
    GLint   iUAlphaRef;
    GLint   iUFog;
    GLint   iUFogColor;
} GLI_tdstGLProgram;

static GLI_tdstGLProgram gs_stTLProgram;    /* the PC branch's pre-transformed vertices */
static GLI_tdstGLProgram gs_stHwProgram;    /* the resident elements (ogl_hw.c) */
static GLI_tdstGLProgram gs_stHwPixelProgram;   /* the same, lit per pixel */
static GLI_tdstGLProgram *gs_p_stProgram = &gs_stTLProgram;     /* the one in use */

/* the resident elements' draws: their vertex array, the ring of per-draw data */
#define C_lAttribHwPosition 0
#define C_lAttribHwNormal   1
#define C_lAttribHwUV       2
#define C_lAttribHwTangent  3
#define C_lAttribHwPoint    4
#define C_lAttribHwEndPosition  5   /* a morph's end element (GLI_DRV_xSendElementMorphTriangles) */
#define C_lAttribHwEndNormal    6
#define C_lHwPointsUnit     1           /* the texture unit of the points (the texture's is 0) */
#define C_lHwPoints4Unit    2           /* the same words four at a time */
#define C_ulHwRingSize      0x400000u   /* 4 MB, begun anew (orphaned) when full */
/* the engine's quality of per-pixel lighting (GLD_PC_C_lQualityPixelLighting, as the Vulkan
   driver's C_lVKQualityPixelLighting): 1, the resident elements lit per pixel */
#define C_lGLQualityPixelLighting 4
static GLuint gs_uiHwVertexArray = 0;
static GLuint gs_uiHwRing = 0;
static GLuint gs_uiHwPoints = 0;        /* the ring as a texture buffer of 32-bit words */
static GLuint gs_uiHwPoints4 = 0;       /* the ring as one of 16-byte texels (the lights' fetches) */
static GLsizeiptr gs_ulHwRingSize = 0;
static GLsizeiptr gs_ulHwRingUsed = 0;
static GLint gs_iHwRingAlign = 256;     /* GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT */

/* the drawn actors' shadow map: the element draws flagged casters drawn from above into a
   depth texture at the flush, before the frame's draws (GLI_fn_vFlushDraws) */
#define C_lShadowMapSize    GLI_C_lHwShadowMapSize
#define C_lShadowMapUnit    3           /* the texture unit the elements' shaders read it from */
#define C_lGLQualityShadows 5           /* the engine's quality of shadows (GLD_PC_C_lQualityShadows) */
static long gs_bShadowed = 0;           /* the elements' programs read the map (u_Shadowed) */
/* the squares of the map (view x, y) the casters' shadows can fall in (GLI_fn_lHwAddShadowRect);
   the points outside every one read no texel of the map */
static float gs_a4_xShadowRect[GLI_C_lHwNbShadowRects][4];  /* x min, y min, x max, y max */
static long gs_lNbShadowRects = 0;
static GLI_tdstGLProgram gs_stHwShadowProgram;
static GLint gs_iUShadow = -1;          /* the program's u_Shadow */
static GLint gs_iUShadowAlphaRef = -1;  /* its u_AlphaRef (GLI_HwShadow.frag) */
static GLuint gs_uiShadowFramebuffer = 0;
static GLuint gs_uiShadowMap = 0;       /* the depth texture */
static long gs_bShadowMapFailed = 0;    /* the target could not be made: no map */
static float gs_a16_xShadow[16];        /* GLI_fn_vSetShadowView */
/* the moving lights' shadow maps (GLI_fn_vSetPointShadows): a depth cube each, the distance
   over the far radius, read per pixel (GLI_HwLight.glsl, GLI_HW_POINT_SHADOW) */
#define C_lPointShadowSize  256         /* a face's texels */
#define C_lPointShadowUnit  4           /* the first's texture unit, the next one's beside */
static float gs_a_a4_xPointShadow[GLI_C_lHwNbPointShadows][4];
static float gs_a_xPointShadowNear[GLI_C_lHwNbPointShadows];
static GLuint gs_a_uiPointShadowMap[GLI_C_lHwNbPointShadows];
static GLuint gs_uiPointShadowFramebuffer = 0;
static long gs_bPointShadowFailed = 0;
static long gs_bPointShadowed = 0;      /* the per-pixel program reads a map */
static GLint gs_iUShadowCube = -1;      /* the shadow program's u_Cube, u_PointLight, u_PointNear */
static GLint gs_iUShadowPointLight = -1;
static GLint gs_iUShadowPointNear = -1;

/* Size of the screen the engine draws in (the client rect), the coordinate space of the
   vertices; the drawable may be larger (high-DPI): the viewport scales */
static float gs_xScreenWidth = 640.0f;
static float gs_xScreenHeight = 480.0f;
static long gs_lDrawableWidth = 640;
static long gs_lDrawableHeight = 480;

/* the tone map (GLD_PC_C_lQualityToneMap, as the Vulkan driver's C_lVKQualityToneMap): the
   frame drawn into a floating-point picture of the drawable's size, which keeps what additive
   blending puts above white, brought into the window's range before the swap by the Vulkan
   driver's curve (GLI_fn_vToneMap); gs_uiTargetFramebuffer 0: the window is the target */
#define C_lGLQualityToneMap 3
#define C_lToneMapUnit      6           /* the picture's texture unit in the pass */
static GLI_tdstGLProgram gs_stToneMapProgram;
static GLuint gs_uiToneMapVertexArray = 0;  /* none: the triangle comes from the vertex index */
static GLuint gs_uiTargetFramebuffer = 0;
static GLuint gs_uiTargetColor = 0;
static GLuint gs_uiTargetDepth = 0;
static long gs_lTargetWidth = 0;
static long gs_lTargetHeight = 0;
static long gs_bTargetFailed = 0;       /* GL cannot draw into it: the window, not asked again */
/* the bloom (GLD_PC_C_lQualityBloom, with the tone map): what the frame drew above white drawn
   into an image of half the picture's size (GLI_Bloom.frag), its mips made by GL, all added
   back blurred by the tone map (GLI_ToneMap.frag with GLI_BLOOM) */
#define C_lGLQualityBloom   10
#define C_lBloomUnit        7           /* the image's texture unit in the tone map pass */
#define C_lNbBloomLevels    6           /* GLI_ToneMap.glsl's */
static GLI_tdstGLProgram gs_stBloomProgram;
static GLI_tdstGLProgram gs_stToneMapBloomProgram;
static GLuint gs_uiBloomFramebuffer = 0;
static GLuint gs_uiBloomImage = 0;
static long gs_lBloomWidth = 0;
static long gs_lBloomHeight = 0;
static long gs_bBloomFailed = 0;

#if defined(USE_PROFILER)
/* draws and vertices of the frame, plotted at each flip (GLI_fn_vSwapBuffers) */
static long gs_lNbDraws = 0;
static long gs_lNbVertices = 0;

/* GPU time of a frame: a time-elapsed query from flip to flip, read back some frames later */
#define GL_TIME_ELAPSED             0x88BF
#define GL_QUERY_RESULT             0x8866
#define GL_QUERY_RESULT_AVAILABLE   0x8867
#define C_lNbGPUQueries             4
typedef void (GLI_GL_CALL *tdfn_vGenQueries)(GLsizei n, GLuint *ids);
typedef void (GLI_GL_CALL *tdfn_vBeginQuery)(GLenum target, GLuint id);
typedef void (GLI_GL_CALL *tdfn_vEndQuery)(GLenum target);
typedef void (GLI_GL_CALL *tdfn_vGetQueryObjectuiv)(GLuint id, GLenum name, GLuint *params);
static tdfn_vGenQueries        gs_p_fn_vGenQueries = NULL;
static tdfn_vBeginQuery        gs_p_fn_vBeginQuery = NULL;
static tdfn_vEndQuery          gs_p_fn_vEndQuery = NULL;
static tdfn_vGetQueryObjectuiv gs_p_fn_vGetQueryObjectuiv = NULL;
static GLuint gs_a_uiGPUQuery[C_lNbGPUQueries];
static long   gs_lGPUQueryNext = -1;            /* -1: not started */
static long   gs_lGPUQueryPending = 0;

void GLI_fn_vProfileFrame(void)
{
    PRF_fn_vSetIndependantVariableName(0, "GL draws");
    PRF_fn_vSetIndependantVariableName(1, "GL vertices");
    PRF_fn_vSetIndependantVariableName(2, "GPU ms");
    PRF_fn_vSetIndependantVariable(0, gs_lNbDraws);
    PRF_fn_vSetIndependantVariable(1, gs_lNbVertices);
    gs_lNbDraws = 0;
    gs_lNbVertices = 0;

    if ( gs_lGPUQueryNext < 0 )
    {
        *(SDL_FunctionPointer *)&gs_p_fn_vGenQueries = SDL_GL_GetProcAddress("glGenQueries");
        *(SDL_FunctionPointer *)&gs_p_fn_vBeginQuery = SDL_GL_GetProcAddress("glBeginQuery");
        *(SDL_FunctionPointer *)&gs_p_fn_vEndQuery = SDL_GL_GetProcAddress("glEndQuery");
        *(SDL_FunctionPointer *)&gs_p_fn_vGetQueryObjectuiv = SDL_GL_GetProcAddress("glGetQueryObjectuiv");
        if ( !gs_p_fn_vGenQueries || !gs_p_fn_vBeginQuery || !gs_p_fn_vEndQuery || !gs_p_fn_vGetQueryObjectuiv )
        {
            return;
        }
        gs_p_fn_vGenQueries(C_lNbGPUQueries, gs_a_uiGPUQuery);
        gs_lGPUQueryNext = 0;
    }
    else
    {
        gs_p_fn_vEndQuery(GL_TIME_ELAPSED);
        gs_lGPUQueryPending++;
    }
    /* the oldest query, once the ring is full (its result is then available or nearly) */
    if ( gs_lGPUQueryPending >= C_lNbGPUQueries - 1 )
    {
        GLuint uiNs = 0;
        long lOldest = (gs_lGPUQueryNext + C_lNbGPUQueries - gs_lGPUQueryPending) % C_lNbGPUQueries;

        gs_p_fn_vGetQueryObjectuiv(gs_a_uiGPUQuery[lOldest], GL_QUERY_RESULT, &uiNs);
        PRF_fn_vSetIndependantVariable(2, (long)(uiNs / 1000));    /* in microseconds */
        gs_lGPUQueryPending--;
    }
    gs_p_fn_vBeginQuery(GL_TIME_ELAPSED, gs_a_uiGPUQuery[gs_lGPUQueryNext]);
    gs_lGPUQueryNext = (gs_lGPUQueryNext + 1) % C_lNbGPUQueries;
}
#endif /* USE_PROFILER */

#if defined(RAYMAN2_PERFORMANCE)
/* Fewer GL calls per frame (RAYMAN2_PERFORMANCE). The device layer above sends a few dozen
   small lists per frame, each with the full state set again; drawing each as it comes costs a
   buffer store and a dozen state calls per list. Here:
   - the lists are kept back: their vertices go into one array, each with the device states
     they are drawn under (a list under the same states and primitive type as the one before
     extends that draw). Every call that touches GL outside the lists (clear, bitmap, textures,
     viewport, flip) and a full array draw them first, in their order: one buffer store, then
     the draws. Same triangles in the same order under the same states: the picture is the one
     of the separate draws.
   - state cache: the GL states and uniforms last applied; only the ones that differ are set. */
#define C_lFrameVertices    0x10000     /* vertices kept back (2 MB) */
#define C_lNbFrameDraws     0x400       /* draws kept back */

/* the device states a draw is made under (the ones fn_vApplyStates reads) */
typedef struct GLI_tdstGLDraw_
{
    DWORD   ulZEnable, ulZFunc, ulZWriteEnable;
    DWORD   ulAlphaBlendEnable, ulSrcBlend, ulDestBlend;
    DWORD   ulAlphaTestEnable, ulAlphaFunc, ulAlphaRef;
    DWORD   ulFogEnable, ulFogColor, ulColorKeyEnable;
    DWORD   ulColorOp, ulAlphaOp, ulAddressU, ulAddressV;
    GLI_tdstGLTexture *p_stTexture;
    DWORD   ulType;                     /* primitive type */
    long    lFirst;                     /* first vertex in the array */
    long    lCount;                     /* vertices */
} GLI_tdstGLDraw;

static GLI_tdstTLVertex gs_a_stFrameVertex[C_lFrameVertices];
static GLI_tdstGLDraw   gs_a_stFrameDraw[C_lNbFrameDraws];
static long gs_lNbFrameVertices = 0;
static long gs_lNbFrameDraws = 0;
static long gs_bStatesChanged = 1;      /* a device state changed since the last draw kept */

typedef struct GLI_tdstGLStateCache_
{
    long      bValid;                   /* 0: GL state unknown, everything is set again */
    GLboolean bDepthTest;
    GLenum    eDepthFunc;
    GLboolean bDepthMask;
    GLboolean bBlend;
    GLenum    eBlendSrc;
    GLenum    eBlendDst;
    GLint     iAlphaTest;
    GLfloat   xAlphaRef;
    GLint     iColorOp;
    GLint     iAlphaOp;
    GLint     iFog;
    DWORD     ulFogColor;
    GLuint    uiTexture;
    GLint     iHasTexture;
    GLint     iAlphaFormat;
    GLint     iColorKey;
} GLI_tdstGLStateCache;

static GLI_tdstGLStateCache gs_stCache;

static void fn_vApplyStates(const GLI_tdstGLDraw *p_stDraw);
#endif /* RAYMAN2_PERFORMANCE */

/* an element draw kept back (GLI_fn_bDrawHwElement), drawn by fn_vFlushHwDraws */
typedef struct GLI_tdstGLHwDraw_
{
#if defined(RAYMAN2_PERFORMANCE)
    GLI_tdstGLDraw     stStates;            /* the device states it is drawn under */
#endif /* RAYMAN2_PERFORMANCE */
    GLI_tdstGLProgram *p_stProgram;
    GLuint             uiBuffer;            /* the element's vertices and indices */
    GLintptr           ulVertexOffset;
    GLuint             uiEndBuffer;         /* a morph's end element's vertices (0: not a morph) */
    GLintptr           ulEndVertexOffset;
    GLintptr           ulIndexOffset;
    long               lNbIndices;
    GLintptr           ulDataOffset;        /* its data in the ring */
    GLsizeiptr         ulHeaderBytes;
    long               lCull;
    GLint              a4_iScissor[4];      /* x, y, width, height */
    long               bCaster;             /* a drawn actor's: casts the actors' shadow */
    float              a4_xSphere[4];       /* its bounding sphere, object space */
    GLuint             uiCutTexture;        /* a cut-out's texture (0: it casts whole) */
    float              xCutAlphaRef;        /* the alpha its texels cast from */
#if defined(RAYMAN2_PERFORMANCE)
    long               lFrameDraw;          /* the PC branch's draws kept back before it */
#endif /* RAYMAN2_PERFORMANCE */
} GLI_tdstGLHwDraw;

#define C_lNbHwDraws        0x400           /* element draws kept back */
static GLI_tdstGLHwDraw gs_a_stHwDraw[C_lNbHwDraws];
static unsigned char gs_a_ucPointShadowFaces[C_lNbHwDraws];    /* per draw, the faces a moving light's map shows it in */
static long gs_lNbHwDraws = 0;
static uint32_t gs_a_ulHwStage[C_ulHwRingSize / 4];     /* the ring's words, staged */
static GLsizeiptr gs_ulHwStageFirst = 0;    /* the first staged byte, up to gs_ulHwRingUsed */

/* the GL states the element draws set (fn_vDrawHwDraw), as the last one left them */
typedef struct GLI_tdstGLHwBound_
{
    GLI_tdstGLProgram *p_stProgram;
    GLuint             uiBuffer;
    long               lCull;
    GLint              a4_iScissor[4];
    long               bMorph;              /* the end element's vertex attributes on */
} GLI_tdstGLHwBound;

static void fn_vResetHwBound(GLI_tdstGLHwBound *p_stBound);
static void fn_vDrawShadowMap(void);
static void fn_vDrawPointShadows(void);
static void fn_vDrawIntoShadow(const struct GLI_tdstGLHwDraw_ *p_stHwDraw, GLuint *p_uiBuffer, GLuint *p_uiCutTexture);
static void fn_vSetShadowed(long bShadowed, const float *a16_xShadow);
static void fn_vUploadHwDraws(void);
static void fn_vDrawHwDraw(const GLI_tdstGLHwDraw *p_stHwDraw, GLI_tdstGLHwBound *p_stBound);
#if !defined(RAYMAN2_PERFORMANCE)
static void fn_vFlushHwDraws(void);
#endif /* RAYMAN2_PERFORMANCE */

/* the program the next draw takes, with its vertex array; the PC branch's turns the element
   draws' own states off */
static void fn_vSelectProgram(GLI_tdstGLProgram *p_stProgram)
{
    if ( p_stProgram == gs_p_stProgram )
    {
        return;
    }
    M_GL(UseProgram)(p_stProgram->uiProgram);
    if ( p_stProgram != &gs_stTLProgram )
    {
        M_GL(BindVertexArray)(gs_uiHwVertexArray);
        M_GL(Enable)(GL_CLIP_DISTANCE0);
        M_GL(Enable)(GL_SCISSOR_TEST);
    }
    else
    {
        M_GL(Disable)(GL_CULL_FACE);
        M_GL(Disable)(GL_CLIP_DISTANCE0);
        M_GL(Disable)(GL_SCISSOR_TEST);
        M_GL(BindVertexArray)(gs_uiVertexArray);
        M_GL(BindBuffer)(GL_ARRAY_BUFFER, gs_uiVertexBuffer);
    }
    gs_p_stProgram = p_stProgram;
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;          /* the uniforms are the program's own */
#endif /* RAYMAN2_PERFORMANCE */
}

#if defined(RAYMAN2_PERFORMANCE)

/*
 ----------------------------------------------------------------------------------------
  Description : the draws kept back, in the order they came: the PC branch's vertices in one
                upload and the element draws' staged data in another, then each draw
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vFlushDraws(long bInvalidate)
{
    GLI_tdstGLHwBound stBound;
    long i;
    long j = 0;

    if ( (gs_lNbFrameDraws != 0 || gs_lNbHwDraws != 0) && gs_uiProgram != 0 )
    {
        PRF_fn_vStartChrono(PRF_C_ulFctDrvDraw, PRF_C_pvMisc);
        if ( gs_lNbFrameDraws != 0 )
        {
            fn_vSelectProgram(&gs_stTLProgram);
            /* a new store with the frame's vertices (the driver keeps the old one for the GPU) */
            M_GL(BufferData)(GL_ARRAY_BUFFER, (GLsizeiptr)(gs_lNbFrameVertices * sizeof(GLI_tdstTLVertex)),
                             gs_a_stFrameVertex, GL_STREAM_DRAW);
        }
        fn_vUploadHwDraws();
        fn_vDrawShadowMap();
        fn_vDrawPointShadows();
        fn_vResetHwBound(&stBound);
        for ( i = 0 ; i <= gs_lNbFrameDraws ; i++ )
        {
            GLI_tdstGLDraw *p_stDraw;

            /* the element draws kept back before this one */
            for ( ; j < gs_lNbHwDraws && gs_a_stHwDraw[j].lFrameDraw <= i ; j++ )
            {
                fn_vDrawHwDraw(&gs_a_stHwDraw[j], &stBound);
            }
            if ( i == gs_lNbFrameDraws )
            {
                break;
            }
            if ( stBound.p_stProgram != NULL )
            {
                fn_vResetHwBound(&stBound);     /* the PC branch's program turns their states off */
            }
            p_stDraw = &gs_a_stFrameDraw[i];
            fn_vSelectProgram(&gs_stTLProgram);
            fn_vApplyStates(p_stDraw);
            M_GL(DrawArrays)(p_stDraw->ulType == GLI_D3DPT_LINELIST ? GL_LINES : GL_TRIANGLES,
                             (GLint)p_stDraw->lFirst, (GLsizei)p_stDraw->lCount);
#if defined(USE_PROFILER)
            gs_lNbDraws++;
            gs_lNbVertices += p_stDraw->lCount;
#endif /* USE_PROFILER */
        }
        PRF_fn_vStopChrono(PRF_C_ulFctDrvDraw, PRF_C_pvMisc);
    }
    gs_lNbFrameVertices = 0;
    gs_lNbFrameDraws = 0;
    gs_lNbHwDraws = 0;
    gs_bStatesChanged = 1;
    if ( bInvalidate )
    {
        gs_stCache.bValid = 0;
    }
}
#endif /* RAYMAN2_PERFORMANCE */

/* The shaders (GliGL3vf.dll/shaders, shared by the GL drivers): gs_szTLVertexShader,
   gs_szTLFragmentShader, without #version: this driver passes its own first */
#include "GliGL3vf/GLI_Shaders.h"

static const char gs_szGLSLVersion[] = "#version 330 core\n";

static void fn_vCloseHwRenderer(void);

/*
 ----------------------------------------------------------------------------------------
  Description : the GL functions of GLI_M_GLFUNCTIONS, from the current context
 ----------------------------------------------------------------------------------------
 */
static long fn_bLoadGLFunctions(void)
{
    long bOk = 1;

#define GLI_M_GLF(Ret, Name, Args)                                                          \
    *(SDL_FunctionPointer *)&GLI_g_stGL.p_fn_##Name = SDL_GL_GetProcAddress("gl" #Name);  \
    if ( GLI_g_stGL.p_fn_##Name == NULL ) { bOk = 0; }
    GLI_M_GLFUNCTIONS
#undef GLI_M_GLF

    return bOk;
}

/* a shader of the sources in their order (NULL ends the list), after the version line */
static GLuint fn_uiCompileShader(GLenum eType, const char *szSource, ...)
{
    const char *a_szSource[8];
    GLsizei lNbSources = 0;
    GLuint uiShader;
    GLint iStatus = 0;
    char szLog[512];
    va_list stArgs;

    a_szSource[lNbSources++] = gs_szGLSLVersion;
    va_start(stArgs, szSource);
    for ( ; szSource != NULL && lNbSources < 8 ; szSource = va_arg(stArgs, const char *) )
    {
        a_szSource[lNbSources++] = szSource;
    }
    va_end(stArgs);
    uiShader = M_GL(CreateShader)(eType);
    M_GL(ShaderSource)(uiShader, lNbSources, a_szSource, NULL);
    M_GL(CompileShader)(uiShader);
    M_GL(GetShaderiv)(uiShader, GL_COMPILE_STATUS, &iStatus);
    if ( !iStatus )
    {
        M_GL(GetShaderInfoLog)(uiShader, sizeof(szLog), NULL, szLog);
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliGL3: shader: %s", szLog);
        M_GL(DeleteShader)(uiShader);
        return 0;
    }
    return uiShader;
}

/* a program of the two shaders (deleted here), its attributes at their index in
   a_szAttribute; the program's uniform locations; 0 when it does not link */
static long fn_bLinkProgram(GLI_tdstGLProgram *p_stProgram, GLuint uiVertex, GLuint uiFragment,
                            const char *const *a_szAttribute, long lNbAttributes)
{
    GLint iStatus = 0;
    char szLog[512];
    long lAttribute;

    memset(p_stProgram, 0, sizeof(*p_stProgram));
    if ( uiVertex == 0 || uiFragment == 0 )
    {
        if ( uiVertex != 0 ) M_GL(DeleteShader)(uiVertex);
        if ( uiFragment != 0 ) M_GL(DeleteShader)(uiFragment);
        SDL_SetError("OpenGL 3.3 shaders do not compile (log above)");
        return 0;
    }
    p_stProgram->uiProgram = M_GL(CreateProgram)();
    M_GL(AttachShader)(p_stProgram->uiProgram, uiVertex);
    M_GL(AttachShader)(p_stProgram->uiProgram, uiFragment);
    for ( lAttribute = 0 ; lAttribute < lNbAttributes ; lAttribute++ )
    {
        M_GL(BindAttribLocation)(p_stProgram->uiProgram, (GLuint)lAttribute, a_szAttribute[lAttribute]);
    }
    M_GL(LinkProgram)(p_stProgram->uiProgram);
    M_GL(DeleteShader)(uiVertex);
    M_GL(DeleteShader)(uiFragment);
    M_GL(GetProgramiv)(p_stProgram->uiProgram, GL_LINK_STATUS, &iStatus);
    if ( !iStatus )
    {
        M_GL(GetProgramInfoLog)(p_stProgram->uiProgram, sizeof(szLog), NULL, szLog);
        SDL_SetError("OpenGL 3.3 shader program does not link: %s", szLog);
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliGL3: %s", SDL_GetError());
        M_GL(DeleteProgram)(p_stProgram->uiProgram);
        p_stProgram->uiProgram = 0;
        return 0;
    }
    p_stProgram->iUScreenSize  = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_ScreenSize");
    p_stProgram->iUTexture     = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_Texture");
    p_stProgram->iUHasTexture  = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_HasTexture");
    p_stProgram->iUAlphaFormat = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_AlphaFormat");
    p_stProgram->iUColorOp     = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_ColorOp");
    p_stProgram->iUAlphaOp     = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_AlphaOp");
    p_stProgram->iUColorKey    = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_ColorKey");
    p_stProgram->iUAlphaTest   = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_AlphaTest");
    p_stProgram->iUAlphaRef    = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_AlphaRef");
    p_stProgram->iUFog         = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_Fog");
    p_stProgram->iUFogColor    = M_GL(GetUniformLocation)(p_stProgram->uiProgram, "u_FogColor");
    M_GL(UseProgram)(p_stProgram->uiProgram);
    M_GL(Uniform1i)(p_stProgram->iUTexture, 0);
    return 1;
}

/* the resident elements' program, vertex array and ring (ogl_hw.c); none when the program
   does not build or GL cannot hold the ring as a texture buffer: every element draw is then
   refused (the PC branch draws it) */
static void fn_vInitHwRenderer(void)
{
    static const char *const a_szAttribute[7] = { "a_Position", "a_Normal", "a_UV", "a_Tangent", "a_Point",
                                                  "a_EndPosition", "a_EndNormal" };
    GLint iMaxTexels = 0;
    GLuint uiBlock;
    long lProgram;

    gs_ulHwRingSize = C_ulHwRingSize;
    M_GL(GetIntegerv)(GL_MAX_TEXTURE_BUFFER_SIZE, &iMaxTexels);
    if ( (GLsizeiptr)iMaxTexels < gs_ulHwRingSize / 4 )
    {
        SDL_Log("GliGL3: texture buffers of %d words, the elements need %ld: the PC branch draws them",
                iMaxTexels, (long)(gs_ulHwRingSize / 4));
        return;
    }
    if ( !fn_bLinkProgram(&gs_stHwProgram,
                          fn_uiCompileShader(GL_VERTEX_SHADER, "#define GLI_GL\n#define GLI_HW_SHADOW_MAP\n",
                                             gs_szHwLightShader, gs_szHwShadowShade, gs_szHwElementShader, NULL),
                          fn_uiCompileShader(GL_FRAGMENT_SHADER, "#define GLI_GL\n#define GLI_HW_SHADOW_MAP\n",
                                             gs_szHwShadowShade, gs_szTLFragmentShader, NULL), a_szAttribute, 7) )
    {
        SDL_Log("GliGL3: the elements' shaders do not build: the PC branch draws them");
        return;
    }
    if ( !fn_bLinkProgram(&gs_stHwPixelProgram,
                          fn_uiCompileShader(GL_VERTEX_SHADER, "#define GLI_GL\n#define GLI_HW_PIXEL\n#define GLI_HW_SHADOW_MAP\n",
                                             gs_szHwLightShader, gs_szHwShadowShade, gs_szHwElementShader, NULL),
                          fn_uiCompileShader(GL_FRAGMENT_SHADER, "#define GLI_GL\n#define GLI_HW_PIXEL\n#define GLI_HW_SHADOW_MAP\n#define GLI_HW_POINT_SHADOW\n",
                                             gs_szHwLightShader, gs_szHwShadowShade, gs_szHwFragmentShader, NULL),
                          a_szAttribute, 7) )
    {
        SDL_Log("GliGL3: the per-pixel lighting shaders do not build: the elements are lit per point");
    }
    for ( lProgram = 0 ; lProgram < 2 ; lProgram++ )
    {
        GLuint uiProgram = lProgram == 0 ? gs_stHwProgram.uiProgram : gs_stHwPixelProgram.uiProgram;

        if ( uiProgram == 0 )
        {
            continue;
        }
        M_GL(UseProgram)(uiProgram);
        uiBlock = M_GL(GetUniformBlockIndex)(uiProgram, "GLI_tdstHwDrawData");
        M_GL(UniformBlockBinding)(uiProgram, uiBlock, 0);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(uiProgram, "u_Points"), C_lHwPointsUnit);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(uiProgram, "u_Points4"), C_lHwPoints4Unit);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(uiProgram, "u_ShadowMap"), C_lShadowMapUnit);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(uiProgram, "u_Shadowed"), 0);
    }
    if ( gs_stHwPixelProgram.uiProgram != 0 )
    {
        M_GL(UseProgram)(gs_stHwPixelProgram.uiProgram);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(gs_stHwPixelProgram.uiProgram, "u_PointShadowMap0"), C_lPointShadowUnit);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(gs_stHwPixelProgram.uiProgram, "u_PointShadowMap1"), C_lPointShadowUnit + 1);
    }
    if ( fn_bLinkProgram(&gs_stHwShadowProgram,
                         fn_uiCompileShader(GL_VERTEX_SHADER, "#define GLI_GL\n", gs_szHwLightShader,
                                            gs_szHwShadowShader, NULL),
                         fn_uiCompileShader(GL_FRAGMENT_SHADER, gs_szHwShadowFragmentShader, NULL), a_szAttribute, 7) )
    {
        uiBlock = M_GL(GetUniformBlockIndex)(gs_stHwShadowProgram.uiProgram, "GLI_tdstHwDrawData");
        M_GL(UniformBlockBinding)(gs_stHwShadowProgram.uiProgram, uiBlock, 0);
        gs_iUShadow = M_GL(GetUniformLocation)(gs_stHwShadowProgram.uiProgram, "u_Shadow");
        gs_iUShadowAlphaRef = M_GL(GetUniformLocation)(gs_stHwShadowProgram.uiProgram, "u_AlphaRef");
        gs_iUShadowCube = M_GL(GetUniformLocation)(gs_stHwShadowProgram.uiProgram, "u_Cube");
        gs_iUShadowPointLight = M_GL(GetUniformLocation)(gs_stHwShadowProgram.uiProgram, "u_PointLight");
        gs_iUShadowPointNear = M_GL(GetUniformLocation)(gs_stHwShadowProgram.uiProgram, "u_PointNear");
        M_GL(UseProgram)(gs_stHwShadowProgram.uiProgram);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(gs_stHwShadowProgram.uiProgram, "u_Texture"), 0);
    }
    else
    {
        SDL_Log("GliGL3: the shadow map's shaders do not build: no shadow map");
    }
    /* the Lighting page's shadows row: active with the program that draws the map */
    if ( GLI_g_SetQualityLimit != NULL )
    {
        GLI_g_SetQualityLimit(C_lGLQualityShadows, gs_stHwShadowProgram.uiProgram != 0 ? 1 : 0);
    }
    /* the Lighting page's per-pixel row: active with the program that lights per pixel */
    if ( GLI_g_SetQualityLimit != NULL )
    {
        GLI_g_SetQualityLimit(C_lGLQualityPixelLighting, gs_stHwPixelProgram.uiProgram != 0 ? 1 : 0);
    }
    M_GL(GetIntegerv)(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &gs_iHwRingAlign);
    if ( gs_iHwRingAlign < 16 )
    {
        gs_iHwRingAlign = 16;
    }

    M_GL(GenBuffers)(1, &gs_uiHwRing);
    M_GL(BindBuffer)(GL_UNIFORM_BUFFER, gs_uiHwRing);
    M_GL(BufferData)(GL_UNIFORM_BUFFER, gs_ulHwRingSize, NULL, GL_STREAM_DRAW);
    gs_ulHwRingUsed = 0;
    M_GL(GenTextures)(1, &gs_uiHwPoints);
    M_GL(ActiveTexture)(GL_TEXTURE0 + C_lHwPointsUnit);
    M_GL(BindTexture)(GL_TEXTURE_BUFFER, gs_uiHwPoints);
    M_GL(TexBuffer)(GL_TEXTURE_BUFFER, GL_R32UI, gs_uiHwRing);
    M_GL(GenTextures)(1, &gs_uiHwPoints4);
    M_GL(ActiveTexture)(GL_TEXTURE0 + C_lHwPoints4Unit);
    M_GL(BindTexture)(GL_TEXTURE_BUFFER, gs_uiHwPoints4);
    M_GL(TexBuffer)(GL_TEXTURE_BUFFER, GL_RGBA32UI, gs_uiHwRing);
    M_GL(ActiveTexture)(GL_TEXTURE0);

    M_GL(GenVertexArrays)(1, &gs_uiHwVertexArray);
    M_GL(BindVertexArray)(gs_uiHwVertexArray);
    M_GL(EnableVertexAttribArray)(C_lAttribHwPosition);
    M_GL(EnableVertexAttribArray)(C_lAttribHwNormal);
    M_GL(EnableVertexAttribArray)(C_lAttribHwUV);
    M_GL(EnableVertexAttribArray)(C_lAttribHwTangent);
    M_GL(EnableVertexAttribArray)(C_lAttribHwPoint);
    M_GL(BindVertexArray)(gs_uiVertexArray);
    if ( M_GL(GetError)() != GL_NO_ERROR )
    {
        SDL_Log("GliGL3: the elements' buffers fail: the PC branch draws them");
        fn_vCloseHwRenderer();
    }
}

/* the tone map's picture and depth gone; the window is the target */
static void fn_vDestroyBloom(void)
{
    if ( gs_uiBloomFramebuffer != 0 )
    {
        M_GL(DeleteFramebuffers)(1, &gs_uiBloomFramebuffer);
    }
    if ( gs_uiBloomImage != 0 )
    {
        M_GL(DeleteTextures)(1, &gs_uiBloomImage);
    }
    gs_uiBloomFramebuffer = gs_uiBloomImage = 0;
}

static void fn_vDestroyFrameTarget(void)
{
    fn_vDestroyBloom();
    if ( gs_uiTargetFramebuffer != 0 )
    {
        M_GL(BindFramebuffer)(GL_FRAMEBUFFER, 0);
        M_GL(DeleteFramebuffers)(1, &gs_uiTargetFramebuffer);
    }
    if ( gs_uiTargetColor != 0 )
    {
        M_GL(DeleteTextures)(1, &gs_uiTargetColor);
    }
    if ( gs_uiTargetDepth != 0 )
    {
        M_GL(DeleteTextures)(1, &gs_uiTargetDepth);
    }
    gs_uiTargetFramebuffer = gs_uiTargetColor = gs_uiTargetDepth = 0;
    gs_lTargetWidth = gs_lTargetHeight = 0;
}

/* a texture of the target (on the pass's unit: unit 0's binding is the draws'), one level */
static GLuint fn_uiMakeTargetTexture(GLint iFormat, GLenum eFormat, GLenum eType)
{
    GLuint uiTexture = 0;

    M_GL(GenTextures)(1, &uiTexture);
    M_GL(ActiveTexture)(GL_TEXTURE0 + C_lToneMapUnit);
    M_GL(BindTexture)(GL_TEXTURE_2D, uiTexture);
    M_GL(TexImage2D)(GL_TEXTURE_2D, 0, iFormat, gs_lDrawableWidth, gs_lDrawableHeight, 0, eFormat, eType, NULL);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    M_GL(ActiveTexture)(GL_TEXTURE0);
    return uiTexture;
}

/* the tone map's picture (16-bit floats) and depth at the drawable's size; 0 when GL cannot */
static long fn_bMakeFrameTarget(void)
{
    gs_uiTargetColor = fn_uiMakeTargetTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    gs_uiTargetDepth = fn_uiMakeTargetTexture(GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT);
    M_GL(GenFramebuffers)(1, &gs_uiTargetFramebuffer);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    M_GL(FramebufferTexture2D)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gs_uiTargetColor, 0);
    M_GL(FramebufferTexture2D)(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, gs_uiTargetDepth, 0);
    M_GL(DrawBuffer)(GL_COLOR_ATTACHMENT0);
    M_GL(ReadBuffer)(GL_COLOR_ATTACHMENT0);
    if ( M_GL(CheckFramebufferStatus)(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || M_GL(GetError)() != GL_NO_ERROR )
    {
        SDL_Log("GliGL3: the tone map's picture is not complete: no tone map");
        fn_vDestroyFrameTarget();
        return 0;
    }
    gs_lTargetWidth = gs_lDrawableWidth;
    gs_lTargetHeight = gs_lDrawableHeight;
    return 1;
}

/* the bloom's image of half the picture's size with its mips and its target; 0 when GL cannot
   (the frame's target is bound again) */
static long fn_bMakeBloom(void)
{
    long lLevel, lW, lH;

    gs_lBloomWidth = (gs_lTargetWidth + 1) / 2;
    gs_lBloomHeight = (gs_lTargetHeight + 1) / 2;
    M_GL(GenTextures)(1, &gs_uiBloomImage);
    M_GL(ActiveTexture)(GL_TEXTURE0 + C_lBloomUnit);
    M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiBloomImage);
    for ( lLevel = 0, lW = gs_lBloomWidth, lH = gs_lBloomHeight ; lLevel < C_lNbBloomLevels ; lLevel++ )
    {
        M_GL(TexImage2D)(GL_TEXTURE_2D, (GLint)lLevel, GL_RGBA16F, lW, lH, 0, GL_RGBA, GL_HALF_FLOAT, NULL);
        lW = lW > 1 ? lW / 2 : 1;
        lH = lH > 1 ? lH / 2 : 1;
    }
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, C_lNbBloomLevels - 1);
    M_GL(ActiveTexture)(GL_TEXTURE0);
    M_GL(GenFramebuffers)(1, &gs_uiBloomFramebuffer);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiBloomFramebuffer);
    M_GL(FramebufferTexture2D)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gs_uiBloomImage, 0);
    M_GL(DrawBuffer)(GL_COLOR_ATTACHMENT0);
    M_GL(ReadBuffer)(GL_COLOR_ATTACHMENT0);
    if ( M_GL(CheckFramebufferStatus)(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || M_GL(GetError)() != GL_NO_ERROR )
    {
        SDL_Log("GliGL3: the bloom's image is not complete: no bloom");
        fn_vDestroyBloom();
        M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
        return 0;
    }
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description : the frame's target bound: with the tone map asked (and its pass built), the
                floating-point picture, made again when the drawable's size changed;
                otherwise the window
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vBindFrameTarget(void)
{
    long bToneMap = gs_stToneMapProgram.uiProgram != 0 && !gs_bTargetFailed
                    && GLI_g_GetQuality != NULL && GLI_g_GetQuality(C_lGLQualityToneMap) == 1;
    long bBloom;

    if ( gs_uiProgram == 0 )
    {
        return;
    }
    if ( gs_uiTargetFramebuffer != 0
         && (!bToneMap || gs_lTargetWidth != gs_lDrawableWidth || gs_lTargetHeight != gs_lDrawableHeight) )
    {
        fn_vDestroyFrameTarget();
    }
    if ( bToneMap && gs_uiTargetFramebuffer == 0 && !fn_bMakeFrameTarget() )
    {
        gs_bTargetFailed = 1;
        if ( GLI_g_SetQualityLimit != NULL )
        {
            GLI_g_SetQualityLimit(C_lGLQualityToneMap, 0);
        }
    }
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    /* the bloom: with the picture, made or dropped as asked */
    bBloom = gs_uiTargetFramebuffer != 0 && gs_stToneMapBloomProgram.uiProgram != 0 && !gs_bBloomFailed
             && GLI_g_GetQuality(C_lGLQualityBloom) == 1;
    if ( !bBloom && gs_uiBloomImage != 0 )
    {
        fn_vDestroyBloom();
    }
    if ( bBloom && gs_uiBloomImage == 0 && !fn_bMakeBloom() )
    {
        gs_bBloomFailed = 1;
        if ( GLI_g_SetQualityLimit != NULL )
        {
            GLI_g_SetQualityLimit(C_lGLQualityBloom, 0);
        }
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description : with the tone map, the frame's picture brought into the window by one
                triangle over it (no depth, no blending); the window stays bound until the
                next GLI_fn_vBindFrameTarget, and every state the draws set is set again
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vToneMap(void)
{
    if ( gs_uiTargetFramebuffer == 0 )
    {
        return;
    }
    M_GL(BindVertexArray)(gs_uiToneMapVertexArray);
    M_GL(Disable)(GL_DEPTH_TEST);
    M_GL(Disable)(GL_BLEND);
    M_GL(Disable)(GL_SCISSOR_TEST);
    M_GL(Disable)(GL_CULL_FACE);
    M_GL(Disable)(GL_CLIP_DISTANCE0);
    M_GL(ColorMask)(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    M_GL(ActiveTexture)(GL_TEXTURE0 + C_lToneMapUnit);
    M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiTargetColor);
    if ( gs_uiBloomImage != 0 )
    {
        /* what the picture drew above white into the bloom's first mip, the others made from it */
        M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiBloomFramebuffer);
        M_GL(Viewport)(0, 0, gs_lBloomWidth, gs_lBloomHeight);
        M_GL(UseProgram)(gs_stBloomProgram.uiProgram);
        M_GL(DrawArrays)(GL_TRIANGLES, 0, 3);
        M_GL(ActiveTexture)(GL_TEXTURE0 + C_lBloomUnit);
        M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiBloomImage);
        M_GL(GenerateMipmap)(GL_TEXTURE_2D);
    }
    M_GL(ActiveTexture)(GL_TEXTURE0);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, 0);
    M_GL(Viewport)(0, 0, gs_lTargetWidth, gs_lTargetHeight);
    M_GL(UseProgram)(gs_uiBloomImage != 0 ? gs_stToneMapBloomProgram.uiProgram : gs_stToneMapProgram.uiProgram);
    M_GL(DrawArrays)(GL_TRIANGLES, 0, 3);
    gs_p_stProgram = &gs_stToneMapProgram;  /* the next draw's program is selected anew */
    M_GL(Viewport)(0, 0, gs_lDrawableWidth, gs_lDrawableHeight);
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
    gs_bStatesChanged = 1;
#endif /* RAYMAN2_PERFORMANCE */
}

/*
 ----------------------------------------------------------------------------------------
  Description : GL functions, shader program, vertex buffer; with the context current
 ----------------------------------------------------------------------------------------
 */
long __cdecl GLI_fn_bInitRenderer(void)
{
    /* at their index: C_lAttribPosition .. C_lAttribUV */
    static const char *const a_szAttribute[4] = { "a_Position", "a_Color", "a_Specular", "a_UV" };

    if ( !fn_bLoadGLFunctions() )
    {
        SDL_SetError("OpenGL 3.3 functions missing");
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GliGL3: %s", SDL_GetError());
        return 0;
    }

    if ( !fn_bLinkProgram(&gs_stTLProgram, fn_uiCompileShader(GL_VERTEX_SHADER, gs_szTLVertexShader, NULL),
                          fn_uiCompileShader(GL_FRAGMENT_SHADER, gs_szTLFragmentShader, NULL), a_szAttribute, 4) )
    {
        return 0;
    }
    gs_uiProgram = gs_stTLProgram.uiProgram;
    gs_p_stProgram = &gs_stTLProgram;

    M_GL(GenVertexArrays)(1, &gs_uiVertexArray);
    M_GL(BindVertexArray)(gs_uiVertexArray);
    M_GL(GenBuffers)(1, &gs_uiVertexBuffer);
    M_GL(BindBuffer)(GL_ARRAY_BUFFER, gs_uiVertexBuffer);
#if defined(RAYMAN2_PERFORMANCE)
    gs_lNbFrameVertices = 0;
    gs_lNbFrameDraws = 0;
    gs_bStatesChanged = 1;
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    M_GL(VertexAttribPointer)(C_lAttribPosition, 4, GL_FLOAT, GL_FALSE, sizeof(GLI_tdstTLVertex),
                              (const void *)offsetof(GLI_tdstTLVertex, sx));
    M_GL(VertexAttribPointer)(C_lAttribColor, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GLI_tdstTLVertex),
                              (const void *)offsetof(GLI_tdstTLVertex, color));
    M_GL(VertexAttribPointer)(C_lAttribSpecular, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GLI_tdstTLVertex),
                              (const void *)offsetof(GLI_tdstTLVertex, specular));
    M_GL(VertexAttribPointer)(C_lAttribUV, 2, GL_FLOAT, GL_FALSE, sizeof(GLI_tdstTLVertex),
                              (const void *)offsetof(GLI_tdstTLVertex, tu));
    M_GL(EnableVertexAttribArray)(C_lAttribPosition);
    M_GL(EnableVertexAttribArray)(C_lAttribColor);
    M_GL(EnableVertexAttribArray)(C_lAttribSpecular);
    M_GL(EnableVertexAttribArray)(C_lAttribUV);

    M_GL(GenTextures)(1, &gs_uiBitmapTexture);
#if defined(RAYMAN2_PERFORMANCE)
    gs_lBitmapWidth = 0;
    gs_lBitmapHeight = 0;
#endif /* RAYMAN2_PERFORMANCE */
    M_GL(PixelStorei)(GL_UNPACK_ALIGNMENT, 1);
    M_GL(Disable)(GL_CULL_FACE);
    M_GL(Disable)(GL_DITHER);

    fn_vInitHwRenderer();
    /* the tone map's pass; none: the window stays the target */
    if ( fn_bLinkProgram(&gs_stToneMapProgram, fn_uiCompileShader(GL_VERTEX_SHADER, gs_szToneMapVertexShader, NULL),
                         fn_uiCompileShader(GL_FRAGMENT_SHADER, gs_szToneMapCurve, gs_szToneMapFragmentShader, NULL),
                         NULL, 0) )
    {
        M_GL(Uniform1i)(gs_stToneMapProgram.iUTexture, C_lToneMapUnit);
        M_GL(GenVertexArrays)(1, &gs_uiToneMapVertexArray);
    }
    else
    {
        SDL_Log("GliGL3: the tone map's shaders do not build: no tone map");
    }
    /* the bloom's passes, with the tone map's */
    if ( gs_stToneMapProgram.uiProgram != 0
         && fn_bLinkProgram(&gs_stBloomProgram, fn_uiCompileShader(GL_VERTEX_SHADER, gs_szToneMapVertexShader, NULL),
                            fn_uiCompileShader(GL_FRAGMENT_SHADER, gs_szToneMapCurve, gs_szBloomFragmentShader, NULL),
                            NULL, 0) )
    {
        M_GL(Uniform1i)(gs_stBloomProgram.iUTexture, C_lToneMapUnit);
        if ( fn_bLinkProgram(&gs_stToneMapBloomProgram, fn_uiCompileShader(GL_VERTEX_SHADER, gs_szToneMapVertexShader, NULL),
                             fn_uiCompileShader(GL_FRAGMENT_SHADER, "#define GLI_BLOOM\n", gs_szToneMapCurve,
                                                gs_szToneMapFragmentShader, NULL), NULL, 0) )
        {
            M_GL(Uniform1i)(gs_stToneMapBloomProgram.iUTexture, C_lToneMapUnit);
            M_GL(Uniform1i)(M_GL(GetUniformLocation)(gs_stToneMapBloomProgram.uiProgram, "u_Bloom"), C_lBloomUnit);
        }
    }
    if ( gs_stToneMapProgram.uiProgram != 0 && gs_stToneMapBloomProgram.uiProgram == 0 )
    {
        SDL_Log("GliGL3: the bloom's shaders do not build: no bloom");
    }
    if ( GLI_g_SetQualityLimit != NULL )
    {
        GLI_g_SetQualityLimit(C_lGLQualityToneMap, gs_stToneMapProgram.uiProgram != 0 ? 1 : 0);
        GLI_g_SetQualityLimit(C_lGLQualityBloom, gs_stToneMapBloomProgram.uiProgram != 0 ? 1 : 0);
    }
    gs_bTargetFailed = 0;
    gs_bBloomFailed = 0;
    M_GL(UseProgram)(gs_uiProgram);
    GLI_fn_vResetRenderStates();
    return 1;
}

void __cdecl GLI_fn_vCloseRenderer(void)
{
#if defined(RAYMAN2_PERFORMANCE)
    gs_lNbFrameVertices = 0;
    gs_lNbFrameDraws = 0;
#endif /* RAYMAN2_PERFORMANCE */
    if ( gs_uiProgram != 0 )
    {
        fn_vCloseHwRenderer();
        fn_vDestroyFrameTarget();
        if ( gs_stToneMapProgram.uiProgram != 0 )
        {
            M_GL(DeleteProgram)(gs_stToneMapProgram.uiProgram);
            M_GL(DeleteVertexArrays)(1, &gs_uiToneMapVertexArray);
        }
        if ( gs_stBloomProgram.uiProgram != 0 )
        {
            M_GL(DeleteProgram)(gs_stBloomProgram.uiProgram);
        }
        if ( gs_stToneMapBloomProgram.uiProgram != 0 )
        {
            M_GL(DeleteProgram)(gs_stToneMapBloomProgram.uiProgram);
        }
        memset(&gs_stToneMapProgram, 0, sizeof(gs_stToneMapProgram));
        memset(&gs_stBloomProgram, 0, sizeof(gs_stBloomProgram));
        memset(&gs_stToneMapBloomProgram, 0, sizeof(gs_stToneMapBloomProgram));
        gs_uiToneMapVertexArray = 0;
        M_GL(DeleteProgram)(gs_uiProgram);
        M_GL(DeleteBuffers)(1, &gs_uiVertexBuffer);
        M_GL(DeleteVertexArrays)(1, &gs_uiVertexArray);
        M_GL(DeleteTextures)(1, &gs_uiBitmapTexture);
    }
    gs_uiProgram = 0;
    gs_stTLProgram.uiProgram = 0;
    gs_p_stProgram = &gs_stTLProgram;
    gs_uiVertexBuffer = 0;
    gs_uiVertexArray = 0;
    gs_uiBitmapTexture = 0;
#if defined(RAYMAN2_PERFORMANCE)
    gs_lBitmapWidth = 0;
    gs_lBitmapHeight = 0;
#endif /* RAYMAN2_PERFORMANCE */
    gs_p_stTexture = NULL;
}

/*
 ----------------------------------------------------------------------------------------
  Description : the states a new Direct3D 6 device starts with, then the ones the driver
                sets on it after creating it (GLI_CreateOrResetDevice of that driver)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vResetRenderStates(void)
{
#if defined(RAYMAN2_PERFORMANCE)
    GLI_fn_vFlushDraws(1);
#endif /* RAYMAN2_PERFORMANCE */
    memset(gs_a_ulRenderState, 0, sizeof(gs_a_ulRenderState));
    memset(gs_a_ulStageState, 0, sizeof(gs_a_ulStageState));
    gs_a_ulRenderState[GLI_D3DRS_ZWRITEENABLE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_SRCBLEND] = GLI_D3DBLEND_ONE;
    gs_a_ulRenderState[GLI_D3DRS_DESTBLEND] = 1;            /* D3DBLEND_ZERO */
    gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC] = GLI_D3DCMP_ALWAYS;

    gs_a_ulRenderState[GLI_D3DRS_ZENABLE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_ZFUNC] = GLI_D3DCMP_GREATEREQUAL;
    gs_a_ulRenderState[GLI_D3DRS_DITHERENABLE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_SPECULARENABLE] = 0;
    gs_a_ulRenderState[GLI_D3DRS_TEXTUREPERSPECTIVE] = 1;
    gs_a_ulRenderState[GLI_D3DRS_CULLMODE] = GLI_D3DCULL_NONE;
    gs_a_ulStageState[GLI_D3DTSS_COLORARG1] = GLI_D3DTA_TEXTURE;
    gs_a_ulStageState[GLI_D3DTSS_COLORARG2] = GLI_D3DTA_DIFFUSE;
    gs_a_ulStageState[GLI_D3DTSS_COLOROP] = GLI_D3DTOP_MODULATE;
    gs_a_ulStageState[GLI_D3DTSS_ALPHAARG1] = GLI_D3DTA_TEXTURE;
    gs_a_ulStageState[GLI_D3DTSS_ALPHAARG2] = GLI_D3DTA_DIFFUSE;
    gs_a_ulStageState[GLI_D3DTSS_ALPHAOP] = 2;              /* D3DTOP_SELECTARG1 */
    gs_a_ulStageState[GLI_D3DTSS_ADDRESSU] = GLI_D3DTADDRESS_WRAP;
    gs_a_ulStageState[GLI_D3DTSS_ADDRESSV] = GLI_D3DTADDRESS_WRAP;
    gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE] = 0;
    gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC] = GLI_D3DCMP_GREATEREQUAL;
    gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] = 0xc0;
    gs_p_stTexture = NULL;
}

void __cdecl GLI_fn_vSetViewport(long lScreenWidth, long lScreenHeight, long lDrawableWidth, long lDrawableHeight)
{
#if defined(RAYMAN2_PERFORMANCE)
    GLI_fn_vFlushDraws(0);
#endif /* RAYMAN2_PERFORMANCE */
    fn_vSelectProgram(&gs_stTLProgram);
    gs_xScreenWidth = (float)(lScreenWidth > 0 ? lScreenWidth : 1);
    gs_xScreenHeight = (float)(lScreenHeight > 0 ? lScreenHeight : 1);
    gs_lDrawableWidth = lDrawableWidth;
    gs_lDrawableHeight = lDrawableHeight;
    GLI_fn_vBindFrameTarget();
    M_GL(Viewport)(0, 0, lDrawableWidth, lDrawableHeight);
    M_GL(Uniform2f)(gs_p_stProgram->iUScreenSize, gs_xScreenWidth, gs_xScreenHeight);
}

/*
 ----------------------------------------------------------------------------------------
  Description : the four device calls of the shared files (GLI_DRV_M_*, USE_GLI_GL)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vSetRenderState(DWORD ulState, DWORD ulValue)
{
    if ( ulState < C_lNbRenderStates )
    {
#if defined(RAYMAN2_PERFORMANCE)
        if ( gs_a_ulRenderState[ulState] != ulValue )
            gs_bStatesChanged = 1;
#endif /* RAYMAN2_PERFORMANCE */
        gs_a_ulRenderState[ulState] = ulValue;
    }
}

void __cdecl GLI_fn_vSetTextureStageState(DWORD ulStage, DWORD ulType, DWORD ulValue)
{
    if ( ulStage == 0 && ulType < C_lNbStageStates )
    {
#if defined(RAYMAN2_PERFORMANCE)
        if ( gs_a_ulStageState[ulType] != ulValue )
            gs_bStatesChanged = 1;
#endif /* RAYMAN2_PERFORMANCE */
        gs_a_ulStageState[ulType] = ulValue;
    }
}

void __cdecl GLI_fn_vSetTexture(DWORD ulStage, void *p_vTexture)
{
    if ( ulStage == 0 )
    {
#if defined(RAYMAN2_PERFORMANCE)
        if ( gs_p_stTexture != (GLI_tdstGLTexture *)p_vTexture )
            gs_bStatesChanged = 1;
#endif /* RAYMAN2_PERFORMANCE */
        gs_p_stTexture = (GLI_tdstGLTexture *)p_vTexture;
    }
}

static GLenum fn_eCompareFunc(DWORD ulD3DCmp)
{
    /* D3DCMP_NEVER (1) .. D3DCMP_ALWAYS (8) are GL_NEVER .. GL_ALWAYS in the same order */
    if ( ulD3DCmp < 1 || ulD3DCmp > 8 )
    {
        return GL_ALWAYS;
    }
    return (GLenum)(GL_NEVER + ulD3DCmp - 1);
}

static GLenum fn_eBlendFactor(DWORD ulD3DBlend)
{
    switch ( ulD3DBlend )
    {
    case 1:  return GL_ZERO;
    case 2:  return GL_ONE;
    case 3:  return GL_SRC_COLOR;
    case 4:  return GL_ONE_MINUS_SRC_COLOR;
    case 5:  return GL_SRC_ALPHA;
    case 6:  return GL_ONE_MINUS_SRC_ALPHA;
    case 7:  return GL_DST_ALPHA;
    case 8:  return GL_ONE_MINUS_DST_ALPHA;
    case 9:  return GL_DST_COLOR;
    case 10: return GL_ONE_MINUS_DST_COLOR;
    default: return GL_ONE;
    }
}

static GLint fn_iWrapMode(DWORD ulD3DAddress)
{
    return ulD3DAddress == GLI_D3DTADDRESS_CLAMP ? GL_CLAMP_TO_EDGE : GL_REPEAT;
}

#if defined(RAYMAN2_PERFORMANCE)
/* a GL state or uniform set only when its value differs from the one applied last */
#define M_CacheSet(Field, Value, Call)                                  \
    if ( !gs_stCache.bValid || gs_stCache.Field != (Value) )            \
    {                                                                   \
        gs_stCache.Field = (Value);                                     \
        Call;                                                           \
    }

/* the device states a draw is made under */
static void fn_vCaptureStates(GLI_tdstGLDraw *p_stDraw)
{
    p_stDraw->ulZEnable          = gs_a_ulRenderState[GLI_D3DRS_ZENABLE];
    p_stDraw->ulZFunc            = gs_a_ulRenderState[GLI_D3DRS_ZFUNC];
    p_stDraw->ulZWriteEnable     = gs_a_ulRenderState[GLI_D3DRS_ZWRITEENABLE];
    p_stDraw->ulAlphaBlendEnable = gs_a_ulRenderState[GLI_D3DRS_ALPHABLENDENABLE];
    p_stDraw->ulSrcBlend         = gs_a_ulRenderState[GLI_D3DRS_SRCBLEND];
    p_stDraw->ulDestBlend        = gs_a_ulRenderState[GLI_D3DRS_DESTBLEND];
    p_stDraw->ulAlphaTestEnable  = gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE];
    p_stDraw->ulAlphaFunc        = gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC];
    p_stDraw->ulAlphaRef         = gs_a_ulRenderState[GLI_D3DRS_ALPHAREF];
    p_stDraw->ulFogEnable        = gs_a_ulRenderState[GLI_D3DRS_FOGENABLE];
    p_stDraw->ulFogColor         = gs_a_ulRenderState[GLI_D3DRS_FOGCOLOR];
    p_stDraw->ulColorKeyEnable   = gs_a_ulRenderState[GLI_D3DRS_COLORKEYENABLE];
    p_stDraw->ulColorOp          = gs_a_ulStageState[GLI_D3DTSS_COLOROP];
    p_stDraw->ulAlphaOp          = gs_a_ulStageState[GLI_D3DTSS_ALPHAOP];
    p_stDraw->ulAddressU         = gs_a_ulStageState[GLI_D3DTSS_ADDRESSU];
    p_stDraw->ulAddressV         = gs_a_ulStageState[GLI_D3DTSS_ADDRESSV];
    p_stDraw->p_stTexture        = gs_p_stTexture;
}

/* GL state and uniforms from a draw's device states: the ones that differ from GL's */
static void fn_vApplyStates(const GLI_tdstGLDraw *p_stDraw)
{
    GLboolean bDepthTest = p_stDraw->ulZEnable ? GL_TRUE : GL_FALSE;
    GLboolean bBlend = p_stDraw->ulAlphaBlendEnable ? GL_TRUE : GL_FALSE;
    GLint iHasTexture = p_stDraw->p_stTexture != NULL;
    DWORD ulFog = p_stDraw->ulFogColor;

    M_CacheSet(bDepthTest, bDepthTest,
               if ( bDepthTest ) M_GL(Enable)(GL_DEPTH_TEST); else M_GL(Disable)(GL_DEPTH_TEST))
    if ( bDepthTest || !gs_stCache.bValid )
    {
        M_CacheSet(eDepthFunc, fn_eCompareFunc(p_stDraw->ulZFunc),
                   M_GL(DepthFunc)(gs_stCache.eDepthFunc))
    }
    M_CacheSet(bDepthMask, p_stDraw->ulZWriteEnable ? GL_TRUE : GL_FALSE,
               M_GL(DepthMask)(gs_stCache.bDepthMask))

    M_CacheSet(bBlend, bBlend, if ( bBlend ) M_GL(Enable)(GL_BLEND); else M_GL(Disable)(GL_BLEND))
    if ( bBlend || !gs_stCache.bValid )
    {
        GLenum eSrc = fn_eBlendFactor(p_stDraw->ulSrcBlend);
        GLenum eDst = fn_eBlendFactor(p_stDraw->ulDestBlend);

        if ( !gs_stCache.bValid || gs_stCache.eBlendSrc != eSrc || gs_stCache.eBlendDst != eDst )
        {
            gs_stCache.eBlendSrc = eSrc;
            gs_stCache.eBlendDst = eDst;
            M_GL(BlendFunc)(eSrc, eDst);
        }
    }

    M_CacheSet(iAlphaTest, p_stDraw->ulAlphaTestEnable != 0 &&
                           p_stDraw->ulAlphaFunc == GLI_D3DCMP_GREATEREQUAL,
               M_GL(Uniform1i)(gs_p_stProgram->iUAlphaTest, gs_stCache.iAlphaTest))
    M_CacheSet(xAlphaRef, (float)(p_stDraw->ulAlphaRef & 0xff) / 255.0f,
               M_GL(Uniform1f)(gs_p_stProgram->iUAlphaRef, gs_stCache.xAlphaRef))
    M_CacheSet(iColorOp, (GLint)p_stDraw->ulColorOp,
               M_GL(Uniform1i)(gs_p_stProgram->iUColorOp, gs_stCache.iColorOp))
    M_CacheSet(iAlphaOp, (GLint)p_stDraw->ulAlphaOp,
               M_GL(Uniform1i)(gs_p_stProgram->iUAlphaOp, gs_stCache.iAlphaOp))
    M_CacheSet(iFog, p_stDraw->ulFogEnable != 0,
               M_GL(Uniform1i)(gs_p_stProgram->iUFog, gs_stCache.iFog))
    M_CacheSet(ulFogColor, ulFog,
               M_GL(Uniform4f)(gs_p_stProgram->iUFogColor, (float)((ulFog >> 16) & 0xff) / 255.0f,
                               (float)((ulFog >> 8) & 0xff) / 255.0f, (float)(ulFog & 0xff) / 255.0f, 1.0f))

    M_CacheSet(iHasTexture, iHasTexture, M_GL(Uniform1i)(gs_p_stProgram->iUHasTexture, iHasTexture))
    if ( p_stDraw->p_stTexture != NULL )
    {
        long lAddress;

        M_CacheSet(uiTexture, p_stDraw->p_stTexture->uiName, M_GL(BindTexture)(GL_TEXTURE_2D, gs_stCache.uiTexture))
        lAddress = (long)((p_stDraw->ulAddressU << 8) | p_stDraw->ulAddressV);
        if ( p_stDraw->p_stTexture->lAddressMode != lAddress )
        {
            M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, fn_iWrapMode(p_stDraw->ulAddressU));
            M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, fn_iWrapMode(p_stDraw->ulAddressV));
            p_stDraw->p_stTexture->lAddressMode = lAddress;
        }
        M_CacheSet(iAlphaFormat, p_stDraw->p_stTexture->bAlphaFormat != 0,
                   M_GL(Uniform1i)(gs_p_stProgram->iUAlphaFormat, gs_stCache.iAlphaFormat))
        M_CacheSet(iColorKey, p_stDraw->ulColorKeyEnable != 0,
                   M_GL(Uniform1i)(gs_p_stProgram->iUColorKey, gs_stCache.iColorKey))
    }
    else
    {
        M_CacheSet(iColorKey, 0, M_GL(Uniform1i)(gs_p_stProgram->iUColorKey, 0))
    }
    gs_stCache.bValid = 1;
}
#else
/* GL state and uniforms from the device states, before a draw */
static void fn_vApplyStates(void)
{
    DWORD ulFog;

    if ( gs_a_ulRenderState[GLI_D3DRS_ZENABLE] )
    {
        M_GL(Enable)(GL_DEPTH_TEST);
        M_GL(DepthFunc)(fn_eCompareFunc(gs_a_ulRenderState[GLI_D3DRS_ZFUNC]));
    }
    else
    {
        M_GL(Disable)(GL_DEPTH_TEST);
    }
    M_GL(DepthMask)(gs_a_ulRenderState[GLI_D3DRS_ZWRITEENABLE] ? GL_TRUE : GL_FALSE);

    if ( gs_a_ulRenderState[GLI_D3DRS_ALPHABLENDENABLE] )
    {
        M_GL(Enable)(GL_BLEND);
        M_GL(BlendFunc)(fn_eBlendFactor(gs_a_ulRenderState[GLI_D3DRS_SRCBLEND]),
                        fn_eBlendFactor(gs_a_ulRenderState[GLI_D3DRS_DESTBLEND]));
    }
    else
    {
        M_GL(Disable)(GL_BLEND);
    }

    M_GL(Uniform1i)(gs_p_stProgram->iUAlphaTest, gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE] != 0 &&
                                    gs_a_ulRenderState[GLI_D3DRS_ALPHAFUNC] == GLI_D3DCMP_GREATEREQUAL);
    M_GL(Uniform1f)(gs_p_stProgram->iUAlphaRef, (float)(gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] & 0xff) / 255.0f);
    M_GL(Uniform1i)(gs_p_stProgram->iUColorOp, (GLint)gs_a_ulStageState[GLI_D3DTSS_COLOROP]);
    M_GL(Uniform1i)(gs_p_stProgram->iUAlphaOp, (GLint)gs_a_ulStageState[GLI_D3DTSS_ALPHAOP]);

    M_GL(Uniform1i)(gs_p_stProgram->iUFog, gs_a_ulRenderState[GLI_D3DRS_FOGENABLE] != 0);
    ulFog = gs_a_ulRenderState[GLI_D3DRS_FOGCOLOR];
    M_GL(Uniform4f)(gs_p_stProgram->iUFogColor, (float)((ulFog >> 16) & 0xff) / 255.0f,
                    (float)((ulFog >> 8) & 0xff) / 255.0f, (float)(ulFog & 0xff) / 255.0f, 1.0f);

    if ( gs_p_stTexture != NULL )
    {
        long lAddress;

        M_GL(BindTexture)(GL_TEXTURE_2D, gs_p_stTexture->uiName);
        lAddress = (long)((gs_a_ulStageState[GLI_D3DTSS_ADDRESSU] << 8) | gs_a_ulStageState[GLI_D3DTSS_ADDRESSV]);
        if ( gs_p_stTexture->lAddressMode != lAddress )
        {
            M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, fn_iWrapMode(gs_a_ulStageState[GLI_D3DTSS_ADDRESSU]));
            M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, fn_iWrapMode(gs_a_ulStageState[GLI_D3DTSS_ADDRESSV]));
            gs_p_stTexture->lAddressMode = lAddress;
        }
        M_GL(Uniform1i)(gs_p_stProgram->iUHasTexture, 1);
        M_GL(Uniform1i)(gs_p_stProgram->iUAlphaFormat, gs_p_stTexture->bAlphaFormat != 0);
        M_GL(Uniform1i)(gs_p_stProgram->iUColorKey, gs_a_ulRenderState[GLI_D3DRS_COLORKEYENABLE] != 0);
    }
    else
    {
        M_GL(Uniform1i)(gs_p_stProgram->iUHasTexture, 0);
        M_GL(Uniform1i)(gs_p_stProgram->iUColorKey, 0);
    }
}
#endif /* RAYMAN2_PERFORMANCE */

void __cdecl GLI_fn_vDrawPrimitive(DWORD ulType, DWORD ulVertexType, void *p_vVertices, DWORD ulCount, DWORD ulFlags)
{
    (void)ulVertexType;     /* always D3DFVF_TLVERTEX */
    (void)ulFlags;          /* clip / light flags: the vertices are transformed and lit */

    if ( gs_uiProgram == 0 || ulCount == 0 )
    {
        return;
    }
#if defined(RAYMAN2_PERFORMANCE)
    /* kept back with the states it is drawn under; a full array is drawn first. A list holds at
       most 3,000 vertices (the device layer's staging buffer, GLI_STAGING_BUFFER_SIZE), so it
       always fits an empty array; the bound below only keeps the copy inside it. */
    if ( gs_lNbFrameVertices + (long)ulCount > C_lFrameVertices
         || (gs_lNbFrameDraws == C_lNbFrameDraws
             && (gs_bStatesChanged || gs_a_stFrameDraw[gs_lNbFrameDraws - 1].ulType != ulType)) )
    {
        GLI_fn_vFlushDraws(0);
    }
    if ( (long)ulCount > C_lFrameVertices )
    {
        ulCount = C_lFrameVertices;
    }
    if ( gs_lNbFrameDraws == 0 || gs_bStatesChanged || gs_a_stFrameDraw[gs_lNbFrameDraws - 1].ulType != ulType )
    {
        GLI_tdstGLDraw *p_stDraw = &gs_a_stFrameDraw[gs_lNbFrameDraws++];

        fn_vCaptureStates(p_stDraw);
        p_stDraw->ulType             = ulType;
        p_stDraw->lFirst             = gs_lNbFrameVertices;
        p_stDraw->lCount             = 0;
        gs_bStatesChanged = 0;
    }
    memcpy(gs_a_stFrameVertex + gs_lNbFrameVertices, p_vVertices, (size_t)ulCount * sizeof(GLI_tdstTLVertex));
    gs_lNbFrameVertices += (long)ulCount;
    gs_a_stFrameDraw[gs_lNbFrameDraws - 1].lCount += (long)ulCount;
#else
#if defined(USE_PROFILER)
    gs_lNbDraws++;
    gs_lNbVertices += (long)ulCount;
#endif /* USE_PROFILER */
    PRF_fn_vStartChrono(PRF_C_ulFctDrvDraw, PRF_C_pvMisc);
    fn_vSelectProgram(&gs_stTLProgram);
    fn_vApplyStates();
    M_GL(BufferData)(GL_ARRAY_BUFFER, (GLsizeiptr)(ulCount * sizeof(GLI_tdstTLVertex)), p_vVertices, GL_STREAM_DRAW);
    if ( ulType == GLI_D3DPT_LINELIST )
    {
        M_GL(DrawArrays)(GL_LINES, 0, (GLsizei)ulCount);
    }
    else
    {
        M_GL(DrawArrays)(GL_TRIANGLES, 0, (GLsizei)ulCount);
    }
    PRF_fn_vStopChrono(PRF_C_ulFctDrvDraw, PRF_C_pvMisc);
#endif /* RAYMAN2_PERFORMANCE */
}

/*
 ----------------------------------------------------------------------------------------
  Description : a resident element's draw (ogl_hw.c) under the PC branch's states: its
                per-draw data (p_ulData, ulBytes: the header, then the points and lights)
                into the ring, the element's vertices and 16-bit indices from its buffer
                at their offsets, culled as asked, inside the clip window; kept back with its
                states and staged data until GLI_fn_vFlushDraws (bCaster: a drawn actor's,
                which casts the actors' shadow; a4_xSphere, the element's bounding sphere, for
                the moving lights' maps). A morph's end element (uiEndBuffer, ulEndVertexOffset; 0: not one)
                has the start element's vertices in the same order, the ratio in the
                data. 0: not drawn (no element program, data too large), the PC branch
                draws it.
 ----------------------------------------------------------------------------------------
 */
long __cdecl GLI_fn_bDrawHwElement(GLuint uiBuffer, GLintptr ulVertexOffset, GLintptr ulIndexOffset, long lNbIndices,
                                   GLuint uiEndBuffer, GLintptr ulEndVertexOffset,
                                   uint32_t *p_ulData, GLsizeiptr ulBytes, GLsizeiptr ulHeaderBytes, long lCull,
                                   const float *a4_xClipWindow, const float *a4_xSphere, long bCaster)
{
    GLI_tdstGLHwDraw *p_stHwDraw;
    GLintptr ulOffset;
    long lLeft, lRight, lTop, lBottom;
    float xScaleX, xScaleY;

    if ( gs_uiProgram == 0 || gs_stHwProgram.uiProgram == 0 || ulBytes > gs_ulHwRingSize )
    {
        return 0;
    }
    /* the clip window, as the Vulkan driver's scissor (vk_draw.c), on GL's upward rows */
    xScaleX = (float)gs_lDrawableWidth / gs_xScreenWidth;
    xScaleY = (float)gs_lDrawableHeight / gs_xScreenHeight;
    lLeft = (long)SDL_ceilf((a4_xClipWindow[0] + 0.5f) * xScaleX - 0.5f);
    lRight = (long)SDL_ceilf((a4_xClipWindow[1] + 0.5f) * xScaleX - 0.5f);
    lTop = (long)SDL_ceilf((a4_xClipWindow[2] + 0.5f) * xScaleY - 0.5f);
    lBottom = (long)SDL_ceilf((a4_xClipWindow[3] + 0.5f) * xScaleY - 0.5f);
    if ( lLeft < 0 ) lLeft = 0;
    if ( lTop < 0 ) lTop = 0;
    if ( lRight > gs_lDrawableWidth ) lRight = gs_lDrawableWidth;
    if ( lBottom > gs_lDrawableHeight ) lBottom = gs_lDrawableHeight;
    if ( lRight <= lLeft || lBottom <= lTop )
    {
        return 1;
    }
    /* its data in the ring, the header at the uniform blocks' alignment, the points after it; a
       full ring or list draws the ones kept back first */
    ulOffset = (gs_ulHwRingUsed + gs_iHwRingAlign - 1) / gs_iHwRingAlign * gs_iHwRingAlign;
    if ( ulOffset + ulBytes > gs_ulHwRingSize || gs_lNbHwDraws == C_lNbHwDraws )
    {
#if defined(RAYMAN2_PERFORMANCE)
        GLI_fn_vFlushDraws(0);
#else
        fn_vFlushHwDraws();
#endif /* RAYMAN2_PERFORMANCE */
        if ( ulOffset + ulBytes > gs_ulHwRingSize )
        {
            /* a new store for the ring (the driver keeps the old one for the GPU) */
            M_GL(BindBuffer)(GL_UNIFORM_BUFFER, gs_uiHwRing);
            M_GL(BufferData)(GL_UNIFORM_BUFFER, gs_ulHwRingSize, NULL, GL_STREAM_DRAW);
            ulOffset = 0;
        }
    }
    if ( gs_lNbHwDraws == 0 )
    {
        gs_ulHwStageFirst = ulOffset;
    }
    gs_ulHwRingUsed = ulOffset + ulBytes;
    p_ulData[ulHeaderBytes / 4 - 2] = (uint32_t)((ulOffset + ulHeaderBytes) / 4);   /* v_Lights.z */
    memcpy((unsigned char *)gs_a_ulHwStage + ulOffset, p_ulData, (size_t)ulBytes);

    p_stHwDraw = &gs_a_stHwDraw[gs_lNbHwDraws++];
#if defined(RAYMAN2_PERFORMANCE)
    fn_vCaptureStates(&p_stHwDraw->stStates);
    p_stHwDraw->lFrameDraw = gs_lNbFrameDraws;
    gs_bStatesChanged = 1;      /* the PC branch's next draw comes after it, not in the one before */
#endif /* RAYMAN2_PERFORMANCE */
    p_stHwDraw->p_stProgram = &gs_stHwProgram;
    if ( gs_stHwPixelProgram.uiProgram != 0 && GLI_g_GetQuality != NULL
         && GLI_g_GetQuality(C_lGLQualityPixelLighting) == 1 )
    {
        p_stHwDraw->p_stProgram = &gs_stHwPixelProgram;
    }
    p_stHwDraw->uiBuffer = uiBuffer;
    p_stHwDraw->ulVertexOffset = ulVertexOffset;
    p_stHwDraw->uiEndBuffer = uiEndBuffer;
    p_stHwDraw->ulEndVertexOffset = ulEndVertexOffset;
    p_stHwDraw->ulIndexOffset = ulIndexOffset;
    p_stHwDraw->lNbIndices = lNbIndices;
    p_stHwDraw->ulDataOffset = ulOffset;
    p_stHwDraw->ulHeaderBytes = ulHeaderBytes;
    p_stHwDraw->lCull = lCull;
    p_stHwDraw->bCaster = bCaster;
    p_stHwDraw->uiCutTexture = 0;
    memcpy(p_stHwDraw->a4_xSphere, a4_xSphere, sizeof(p_stHwDraw->a4_xSphere));
    {
        /* a cut-out (alpha test, colour key) casts the texels the element shader keeps */
        if ( gs_p_stTexture != NULL && gs_p_stTexture->bAlphaFormat
             && (gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE] || gs_a_ulRenderState[GLI_D3DRS_COLORKEYENABLE]) )
        {
            p_stHwDraw->uiCutTexture = gs_p_stTexture->uiName;
            p_stHwDraw->xCutAlphaRef = 0.5f / 255.0f;
            if ( gs_a_ulRenderState[GLI_D3DRS_ALPHATESTENABLE]
                 && (float)(gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] & 0xff) / 255.0f > p_stHwDraw->xCutAlphaRef )
            {
                p_stHwDraw->xCutAlphaRef = (float)(gs_a_ulRenderState[GLI_D3DRS_ALPHAREF] & 0xff) / 255.0f;
            }
        }
    }
    p_stHwDraw->a4_iScissor[0] = (GLint)lLeft;
    p_stHwDraw->a4_iScissor[1] = (GLint)(gs_lDrawableHeight - lBottom);
    p_stHwDraw->a4_iScissor[2] = (GLint)(lRight - lLeft);
    p_stHwDraw->a4_iScissor[3] = (GLint)(lBottom - lTop);
#if !defined(RAYMAN2_PERFORMANCE)
    fn_vFlushHwDraws();         /* without the PC branch's batches, drawn at once */
#endif /* RAYMAN2_PERFORMANCE */
    return 1;
}

/* the GL states of the element draws unknown: the next one sets them all */
static void fn_vResetHwBound(GLI_tdstGLHwBound *p_stBound)
{
    p_stBound->p_stProgram = NULL;
    p_stBound->uiBuffer = 0;
    p_stBound->lCull = -1;
    p_stBound->a4_iScissor[0] = p_stBound->a4_iScissor[1] = -1;
    p_stBound->a4_iScissor[2] = p_stBound->a4_iScissor[3] = -1;
    p_stBound->bMorph = 1;      /* unknown: the next draw that is not a morph turns them off */
}

void __cdecl GLI_fn_vSetShadowView(const float *a16_xShadow)
{
    memcpy(gs_a16_xShadow, a16_xShadow, sizeof(gs_a16_xShadow));
}

void __cdecl GLI_fn_vSetPointShadows(const float *a_xLights, const float *a_xNear)
{
    memcpy(gs_a_a4_xPointShadow, a_xLights, sizeof(gs_a_a4_xPointShadow));
    memcpy(gs_a_xPointShadowNear, a_xNear, sizeof(gs_a_xPointShadowNear));
}

/* the moving lights' depth cubes and their target, made at the first map; 0 when GL cannot */
static long fn_bMakePointShadowMaps(void)
{
    long lLight, lFace;

    if ( gs_uiPointShadowFramebuffer != 0 )
    {
        return 1;
    }
    if ( gs_bPointShadowFailed )
    {
        return 0;
    }
    M_GL(GenTextures)(GLI_C_lHwNbPointShadows, gs_a_uiPointShadowMap);
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        M_GL(ActiveTexture)(GL_TEXTURE0 + C_lPointShadowUnit + lLight);    /* read there per pixel */
        M_GL(BindTexture)(GL_TEXTURE_CUBE_MAP, gs_a_uiPointShadowMap[lLight]);
        for ( lFace = 0 ; lFace < 6 ; lFace++ )
        {
            M_GL(TexImage2D)(GL_TEXTURE_CUBE_MAP_POSITIVE_X + (GLenum)lFace, 0, GL_DEPTH_COMPONENT24,
                             C_lPointShadowSize, C_lPointShadowSize, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
        }
        /* compared and filtered (2 x 2 texels): a soft edge */
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, 0);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        M_GL(TexParameteri)(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    }
    M_GL(ActiveTexture)(GL_TEXTURE0);
    M_GL(GenFramebuffers)(1, &gs_uiPointShadowFramebuffer);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiPointShadowFramebuffer);
    M_GL(FramebufferTexture2D)(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X,
                               gs_a_uiPointShadowMap[0], 0);
    M_GL(DrawBuffer)(GL_NONE);
    M_GL(ReadBuffer)(GL_NONE);
    if ( M_GL(CheckFramebufferStatus)(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE )
    {
        SDL_Log("GliGL3: the moving lights' shadow maps' target is not complete: no such maps");
        M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
        M_GL(DeleteFramebuffers)(1, &gs_uiPointShadowFramebuffer);
        M_GL(DeleteTextures)(GLI_C_lHwNbPointShadows, gs_a_uiPointShadowMap);
        gs_uiPointShadowFramebuffer = 0;
        memset(gs_a_uiPointShadowMap, 0, sizeof(gs_a_uiPointShadowMap));
        gs_bPointShadowFailed = 1;
        return 0;
    }
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    return 1;
}

/* the per-pixel program told which moving lights' maps it reads (far 0: none) */
static void fn_vSetPointShadowed(long bShadowed, const float *a_xLights)
{
    static const float a_xNone[GLI_C_lHwNbPointShadows * 4] = { 0.0f };

    if ( (!bShadowed && !gs_bPointShadowed) || gs_stHwPixelProgram.uiProgram == 0 )
    {
        return;
    }
    M_GL(UseProgram)(gs_stHwPixelProgram.uiProgram);
    M_GL(Uniform4fv)(M_GL(GetUniformLocation)(gs_stHwPixelProgram.uiProgram, "u_PointShadow"),
                     GLI_C_lHwNbPointShadows, bShadowed ? a_xLights : a_xNone);
    gs_p_stProgram = &gs_stHwShadowProgram;     /* the next draw selects its own */
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    gs_bPointShadowed = bShadowed;
}

/* each moving light's map: per cube face, the element draws kept back whose bounding sphere
   may show in it within the light's far radius, both faces, the distance to the light; only with the per-pixel program
   (the map is read per pixel) */
static void fn_vDrawPointShadows(void)
{
    float a_a4_xLight[GLI_C_lHwNbPointShadows][4];
    float a16_xFace[16];
    GLuint uiBuffer = 0;
    GLuint uiCutTexture = 0;
    long lLight, lFace, i, bAny = 0;

    memcpy(a_a4_xLight, gs_a_a4_xPointShadow, sizeof(a_a4_xLight));
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        if ( a_a4_xLight[lLight][3] > GLI_C_xHwPointShadowNear )
        {
            bAny = 1;
        }
        else
        {
            a_a4_xLight[lLight][3] = 0.0f;
        }
    }
    if ( !bAny || gs_stHwShadowProgram.uiProgram == 0 || gs_stHwPixelProgram.uiProgram == 0 || gs_lNbHwDraws == 0
         || GLI_g_GetQuality == NULL || GLI_g_GetQuality(C_lGLQualityPixelLighting) != 1 || !fn_bMakePointShadowMaps() )
    {
        fn_vSetPointShadowed(0, NULL);
        return;
    }
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiPointShadowFramebuffer);
    M_GL(Viewport)(0, 0, C_lPointShadowSize, C_lPointShadowSize);
    M_GL(UseProgram)(gs_stHwShadowProgram.uiProgram);
    M_GL(ActiveTexture)(GL_TEXTURE0);         /* the cut-outs' textures (u_Texture) */
    gs_p_stProgram = &gs_stHwShadowProgram;
    M_GL(Uniform1i)(gs_iUShadowCube, 1);
    M_GL(BindVertexArray)(gs_uiHwVertexArray);
    M_GL(Disable)(GL_SCISSOR_TEST);
    M_GL(Disable)(GL_CLIP_DISTANCE0);
    M_GL(Disable)(GL_CULL_FACE);
    M_GL(Disable)(GL_BLEND);
    M_GL(Enable)(GL_DEPTH_TEST);
    M_GL(DepthFunc)(GL_LESS);
    M_GL(DepthMask)(GL_TRUE);
    M_GL(ColorMask)(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    M_GL(ClearDepth)(1.0);
    for ( lLight = 0 ; lLight < GLI_C_lHwNbPointShadows ; lLight++ )
    {
        if ( a_a4_xLight[lLight][3] <= 0.0f )
        {
            continue;
        }
        for ( i = 0 ; i < gs_lNbHwDraws ; i++ )
        {
            gs_a_ucPointShadowFaces[i] = (unsigned char)GLI_fn_ulHwSphereLightFaces(
                (const float *)((const unsigned char *)gs_a_ulHwStage + gs_a_stHwDraw[i].ulDataOffset),
                gs_a_stHwDraw[i].a4_xSphere, a_a4_xLight[lLight]);
        }
        M_GL(Uniform4fv)(gs_iUShadowPointLight, 1, a_a4_xLight[lLight]);
        M_GL(Uniform1f)(gs_iUShadowPointNear, gs_a_xPointShadowNear[lLight]);
        for ( lFace = 0 ; lFace < 6 ; lFace++ )
        {
            M_GL(FramebufferTexture2D)(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X + (GLenum)lFace,
                                       gs_a_uiPointShadowMap[lLight], 0);
            M_GL(Clear)(GL_DEPTH_BUFFER_BIT);
            GLI_fn_vHwPointShadowFace(a_a4_xLight[lLight], lFace, a16_xFace);
            M_GL(UniformMatrix4fv)(gs_iUShadow, 1, GL_FALSE, a16_xFace);
            for ( i = 0 ; i < gs_lNbHwDraws ; i++ )
            {
                const GLI_tdstGLHwDraw *p_stHwDraw = &gs_a_stHwDraw[i];

                if ( (gs_a_ucPointShadowFaces[i] & (1u << lFace)) == 0 )
                {
                    continue;
                }
                fn_vDrawIntoShadow(p_stHwDraw, &uiBuffer, &uiCutTexture);
            }
        }
    }
    /* the frame's target again; every state the draws set is set again (the cache unknown) */
    M_GL(Uniform1i)(gs_iUShadowCube, 0);
    M_GL(Uniform4f)(gs_iUShadowPointLight, 0.0f, 0.0f, 0.0f, 0.0f);
    M_GL(DisableVertexAttribArray)(C_lAttribHwEndPosition);
    M_GL(ColorMask)(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    M_GL(Viewport)(0, 0, gs_lDrawableWidth, gs_lDrawableHeight);
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    fn_vSetPointShadowed(1, &a_a4_xLight[0][0]);
}

/* the elements' programs told whether the frame's draws read the map, and its view */
static void fn_vSetShadowed(long bShadowed, const float *a16_xShadow)
{
    GLI_tdstGLProgram *a_p_stProgram[2];
    long lProgram;

    if ( !bShadowed && !gs_bShadowed )
    {
        return;
    }
    a_p_stProgram[0] = &gs_stHwProgram;
    a_p_stProgram[1] = &gs_stHwPixelProgram;
    for ( lProgram = 0 ; lProgram < 2 ; lProgram++ )
    {
        GLuint uiProgram = a_p_stProgram[lProgram]->uiProgram;

        if ( uiProgram == 0 )
        {
            continue;
        }
        M_GL(UseProgram)(uiProgram);
        M_GL(Uniform1i)(M_GL(GetUniformLocation)(uiProgram, "u_Shadowed"), bShadowed ? 1 : 0);
        if ( bShadowed )
        {
            M_GL(UniformMatrix4fv)(M_GL(GetUniformLocation)(uiProgram, "u_Shadow"), 1, GL_FALSE, a16_xShadow);
            M_GL(Uniform4fv)(M_GL(GetUniformLocation)(uiProgram, "u_ShadowRects"), (GLsizei)gs_lNbShadowRects,
                             &gs_a4_xShadowRect[0][0]);
            M_GL(Uniform1i)(M_GL(GetUniformLocation)(uiProgram, "u_NbShadowRects"), (GLint)gs_lNbShadowRects);
        }
    }
    gs_p_stProgram = &gs_stHwShadowProgram;     /* the next draw selects its own */
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    gs_bShadowed = bShadowed;
}

/* the shadow map's depth texture and its target, made at the first map; 0 when GL cannot */
static long fn_bMakeShadowMap(void)
{
    if ( gs_uiShadowFramebuffer != 0 )
    {
        return 1;
    }
    if ( gs_bShadowMapFailed )
    {
        return 0;
    }
    M_GL(GenTextures)(1, &gs_uiShadowMap);
    M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiShadowMap);
    M_GL(TexImage2D)(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, C_lShadowMapSize, C_lShadowMapSize, 0,
                     GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    M_GL(BindTexture)(GL_TEXTURE_2D, 0);
    gs_p_stTexture = NULL;
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    M_GL(GenFramebuffers)(1, &gs_uiShadowFramebuffer);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiShadowFramebuffer);
    M_GL(FramebufferTexture2D)(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, gs_uiShadowMap, 0);
    M_GL(ActiveTexture)(GL_TEXTURE0 + C_lShadowMapUnit);  /* read there by the elements' shaders */
    M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiShadowMap);
    M_GL(ActiveTexture)(GL_TEXTURE0);
    M_GL(DrawBuffer)(GL_NONE);
    M_GL(ReadBuffer)(GL_NONE);
    if ( M_GL(CheckFramebufferStatus)(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE )
    {
        SDL_Log("GliGL3: the shadow map's target is not complete: no shadow map");
        M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
        M_GL(DeleteFramebuffers)(1, &gs_uiShadowFramebuffer);
        M_GL(DeleteTextures)(1, &gs_uiShadowMap);
        gs_uiShadowFramebuffer = gs_uiShadowMap = 0;
        gs_bShadowMapFailed = 1;
        return 0;
    }
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    return 1;
}

/* an element draw kept back drawn into the bound shadow target with the shadow program (its
   data, vertices, a cut-out's texture; the buffer and texture bound last kept) */
static void fn_vDrawIntoShadow(const GLI_tdstGLHwDraw *p_stHwDraw, GLuint *p_uiBuffer, GLuint *p_uiCutTexture)
{
    M_GL(BindBufferRange)(GL_UNIFORM_BUFFER, 0, gs_uiHwRing, p_stHwDraw->ulDataOffset, p_stHwDraw->ulHeaderBytes);
    if ( p_stHwDraw->uiEndBuffer != 0 )
    {
        M_GL(EnableVertexAttribArray)(C_lAttribHwEndPosition);
        M_GL(BindBuffer)(GL_ARRAY_BUFFER, p_stHwDraw->uiEndBuffer);
        M_GL(VertexAttribPointer)(C_lAttribHwEndPosition, 3, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                                  (const void *)(p_stHwDraw->ulEndVertexOffset + 0));
    }
    else
    {
        M_GL(DisableVertexAttribArray)(C_lAttribHwEndPosition);
    }
    M_GL(BindBuffer)(GL_ARRAY_BUFFER, p_stHwDraw->uiBuffer);
    M_GL(VertexAttribPointer)(C_lAttribHwPosition, 3, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                              (const void *)(p_stHwDraw->ulVertexOffset + 0));
    M_GL(VertexAttribPointer)(C_lAttribHwUV, 2, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                              (const void *)(p_stHwDraw->ulVertexOffset + 24));
    if ( p_stHwDraw->uiCutTexture != *p_uiCutTexture )
    {
        *p_uiCutTexture = p_stHwDraw->uiCutTexture;
        if ( *p_uiCutTexture != 0 )
        {
            M_GL(BindTexture)(GL_TEXTURE_2D, *p_uiCutTexture);
        }
    }
    M_GL(Uniform1f)(gs_iUShadowAlphaRef, *p_uiCutTexture != 0 ? p_stHwDraw->xCutAlphaRef : -1.0f);
    if ( p_stHwDraw->uiBuffer != *p_uiBuffer )
    {
        *p_uiBuffer = p_stHwDraw->uiBuffer;
        M_GL(BindBuffer)(GL_ELEMENT_ARRAY_BUFFER, *p_uiBuffer);
    }
    M_GL(DrawElements)(GL_TRIANGLES, (GLsizei)p_stHwDraw->lNbIndices, GL_UNSIGNED_SHORT,
                       (const void *)p_stHwDraw->ulIndexOffset);
#if defined(USE_PROFILER)
    gs_lNbDraws++;
    gs_lNbVertices += p_stHwDraw->lNbIndices;
#endif /* USE_PROFILER */
}

/* the element draws kept back that are casters drawn into the shadow map, from the frame's
   view: nearest depth (0 above, 1 below), both faces; the view's centre moved to whole texels,
   so that a still caster keeps its texels while the main actor moves */
static void fn_vDrawShadowMap(void)
{
    float a16_xShadow[16];
    GLuint uiBuffer = 0;
    GLuint uiCutTexture = 0;
    long i;

    if ( gs_stHwShadowProgram.uiProgram == 0 || gs_a16_xShadow[15] == 0.0f || gs_lNbHwDraws == 0 )
    {
        fn_vSetShadowed(0, NULL);
        return;
    }
    for ( i = 0 ; i < gs_lNbHwDraws && !gs_a_stHwDraw[i].bCaster ; i++ )
    {
    }
    if ( i == gs_lNbHwDraws || !fn_bMakeShadowMap() )
    {
        fn_vSetShadowed(0, NULL);
        return;
    }
    memcpy(a16_xShadow, gs_a16_xShadow, sizeof(a16_xShadow));
    GLI_fn_vHwSnapShadowView(a16_xShadow);

    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiShadowFramebuffer);
    M_GL(Viewport)(0, 0, C_lShadowMapSize, C_lShadowMapSize);
    M_GL(UseProgram)(gs_stHwShadowProgram.uiProgram);
    M_GL(ActiveTexture)(GL_TEXTURE0);         /* the cut-outs' textures (u_Texture) */
    gs_p_stProgram = &gs_stHwShadowProgram;
    M_GL(UniformMatrix4fv)(gs_iUShadow, 1, GL_FALSE, a16_xShadow);
    M_GL(Uniform1i)(gs_iUShadowCube, 0);
    M_GL(Uniform4f)(gs_iUShadowPointLight, 0.0f, 0.0f, 0.0f, 0.0f);
    M_GL(BindVertexArray)(gs_uiHwVertexArray);
    M_GL(Disable)(GL_SCISSOR_TEST);
    M_GL(Disable)(GL_CLIP_DISTANCE0);
    M_GL(Disable)(GL_CULL_FACE);
    M_GL(Disable)(GL_BLEND);
    M_GL(Enable)(GL_DEPTH_TEST);
    M_GL(DepthFunc)(GL_LESS);
    M_GL(DepthMask)(GL_TRUE);
    M_GL(ColorMask)(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    M_GL(Enable)(GL_POLYGON_OFFSET_FILL);      /* steep faces kept off the points they cover */
    M_GL(PolygonOffset)(2.0f, 4.0f);
    gs_lNbShadowRects = 0;
    M_GL(ClearDepth)(1.0);
    M_GL(Clear)(GL_DEPTH_BUFFER_BIT);
    for ( ; i < gs_lNbHwDraws ; i++ )
    {
        GLI_tdstGLHwDraw *p_stHwDraw = &gs_a_stHwDraw[i];

        if ( !p_stHwDraw->bCaster )
        {
            continue;
        }
        fn_vDrawIntoShadow(p_stHwDraw, &uiBuffer, &uiCutTexture);
        gs_lNbShadowRects = GLI_fn_lHwAddShadowRect(gs_a4_xShadowRect, gs_lNbShadowRects,
                                                    (const float *)((const unsigned char *)gs_a_ulHwStage
                                                                    + p_stHwDraw->ulDataOffset),
                                                    p_stHwDraw->a4_xSphere, a16_xShadow);
    }
    /* the frame's target again; every state the draws set is set again (the cache unknown) */
    M_GL(DisableVertexAttribArray)(C_lAttribHwEndPosition);
    M_GL(ColorMask)(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    M_GL(Disable)(GL_POLYGON_OFFSET_FILL);
    M_GL(BindFramebuffer)(GL_FRAMEBUFFER, gs_uiTargetFramebuffer);
    M_GL(Viewport)(0, 0, gs_lDrawableWidth, gs_lDrawableHeight);
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    fn_vSetShadowed(1, a16_xShadow);
}

/* the element draws' staged data in one upload */
static void fn_vUploadHwDraws(void)
{
    if ( gs_lNbHwDraws == 0 )
    {
        return;
    }
    M_GL(BindBuffer)(GL_UNIFORM_BUFFER, gs_uiHwRing);
    M_GL(BufferSubData)(GL_UNIFORM_BUFFER, gs_ulHwStageFirst, gs_ulHwRingUsed - gs_ulHwStageFirst,
                        (unsigned char *)gs_a_ulHwStage + gs_ulHwStageFirst);
}

/* an element draw kept back, under its states, culled as asked, inside its clip window; the
   GL states it sets that the last one set already are left (p_stBound) */
static void fn_vDrawHwDraw(const GLI_tdstGLHwDraw *p_stHwDraw, GLI_tdstGLHwBound *p_stBound)
{
    GLintptr ulVertexOffset = p_stHwDraw->ulVertexOffset;

    if ( p_stHwDraw->p_stProgram != p_stBound->p_stProgram )
    {
        p_stBound->p_stProgram = p_stHwDraw->p_stProgram;
        fn_vSelectProgram(p_stBound->p_stProgram);
        M_GL(Uniform2f)(p_stBound->p_stProgram->iUScreenSize, gs_xScreenWidth, gs_xScreenHeight);
    }
#if defined(RAYMAN2_PERFORMANCE)
    fn_vApplyStates(&p_stHwDraw->stStates);
#else
    fn_vApplyStates();
#endif /* RAYMAN2_PERFORMANCE */
    if ( p_stHwDraw->lCull != p_stBound->lCull )
    {
        p_stBound->lCull = p_stHwDraw->lCull;
        if ( p_stHwDraw->lCull == GLI_C_lHwCullNone )
        {
            M_GL(Disable)(GL_CULL_FACE);
        }
        else
        {
            /* GL's window rows go up, Vulkan's down: counter-clockwise front faces in both
               are the same faces (vk_draw.c) */
            M_GL(Enable)(GL_CULL_FACE);
            M_GL(CullFace)(p_stHwDraw->lCull == GLI_C_lHwCullNegative ? GL_BACK : GL_FRONT);
        }
    }
    if ( memcmp(p_stHwDraw->a4_iScissor, p_stBound->a4_iScissor, sizeof(p_stBound->a4_iScissor)) != 0 )
    {
        memcpy(p_stBound->a4_iScissor, p_stHwDraw->a4_iScissor, sizeof(p_stBound->a4_iScissor));
        M_GL(Scissor)(p_stHwDraw->a4_iScissor[0], p_stHwDraw->a4_iScissor[1], p_stHwDraw->a4_iScissor[2],
                      p_stHwDraw->a4_iScissor[3]);
    }
    M_GL(BindBufferRange)(GL_UNIFORM_BUFFER, 0, gs_uiHwRing, p_stHwDraw->ulDataOffset, p_stHwDraw->ulHeaderBytes);

    /* a morph's end element's points and normals (the start's vertex order) */
    if ( p_stHwDraw->uiEndBuffer != 0 )
    {
        if ( !p_stBound->bMorph )
        {
            p_stBound->bMorph = 1;
            M_GL(EnableVertexAttribArray)(C_lAttribHwEndPosition);
            M_GL(EnableVertexAttribArray)(C_lAttribHwEndNormal);
        }
        M_GL(BindBuffer)(GL_ARRAY_BUFFER, p_stHwDraw->uiEndBuffer);
        M_GL(VertexAttribPointer)(C_lAttribHwEndPosition, 3, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                                  (const void *)(p_stHwDraw->ulEndVertexOffset + 0));
        M_GL(VertexAttribPointer)(C_lAttribHwEndNormal, 3, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                                  (const void *)(p_stHwDraw->ulEndVertexOffset + 12));
    }
    else if ( p_stBound->bMorph )
    {
        p_stBound->bMorph = 0;
        M_GL(DisableVertexAttribArray)(C_lAttribHwEndPosition);
        M_GL(DisableVertexAttribArray)(C_lAttribHwEndNormal);
    }
    /* the element's vertices at their offset (a base vertex per draw, from one set of
       vertex attributes per chunk, drew nothing on an Intel UHD 620) */
    M_GL(BindBuffer)(GL_ARRAY_BUFFER, p_stHwDraw->uiBuffer);
    M_GL(VertexAttribPointer)(C_lAttribHwPosition, 3, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                              (const void *)(ulVertexOffset + 0));
    M_GL(VertexAttribPointer)(C_lAttribHwNormal, 3, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                              (const void *)(ulVertexOffset + 12));
    M_GL(VertexAttribPointer)(C_lAttribHwUV, 2, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                              (const void *)(ulVertexOffset + 24));
    M_GL(VertexAttribPointer)(C_lAttribHwTangent, 4, GL_FLOAT, GL_FALSE, (GLsizei)GLI_C_ulHwVertexBytes,
                              (const void *)(ulVertexOffset + 32));
    M_GL(VertexAttribIPointer)(C_lAttribHwPoint, 1, GL_UNSIGNED_INT, (GLsizei)GLI_C_ulHwVertexBytes,
                               (const void *)(ulVertexOffset + 48));
    if ( p_stHwDraw->uiBuffer != p_stBound->uiBuffer )
    {
        p_stBound->uiBuffer = p_stHwDraw->uiBuffer;
        M_GL(BindBuffer)(GL_ELEMENT_ARRAY_BUFFER, p_stBound->uiBuffer);
    }
    M_GL(DrawElements)(GL_TRIANGLES, (GLsizei)p_stHwDraw->lNbIndices, GL_UNSIGNED_SHORT,
                       (const void *)p_stHwDraw->ulIndexOffset);
#if defined(USE_PROFILER)
    gs_lNbDraws++;
    gs_lNbVertices += p_stHwDraw->lNbIndices;
#endif /* USE_PROFILER */
}

#if !defined(RAYMAN2_PERFORMANCE)
/* without the PC branch's batches: the element draw drawn at once */
static void fn_vFlushHwDraws(void)
{
    GLI_tdstGLHwBound stBound;
    long i;

    if ( gs_lNbHwDraws == 0 )
    {
        return;
    }
    PRF_fn_vStartChrono(PRF_C_ulFctDrvDraw, PRF_C_pvMisc);
    fn_vUploadHwDraws();
    fn_vResetHwBound(&stBound);
    for ( i = 0 ; i < gs_lNbHwDraws ; i++ )
    {
        fn_vDrawHwDraw(&gs_a_stHwDraw[i], &stBound);
    }
    gs_lNbHwDraws = 0;
    PRF_fn_vStopChrono(PRF_C_ulFctDrvDraw, PRF_C_pvMisc);
}
#endif /* RAYMAN2_PERFORMANCE */

static void fn_vCloseHwRenderer(void)
{
    if ( gs_stHwProgram.uiProgram != 0 )
    {
        M_GL(DeleteProgram)(gs_stHwProgram.uiProgram);
    }
    if ( gs_stHwPixelProgram.uiProgram != 0 )
    {
        M_GL(DeleteProgram)(gs_stHwPixelProgram.uiProgram);
    }
    if ( gs_stHwShadowProgram.uiProgram != 0 )
    {
        M_GL(DeleteProgram)(gs_stHwShadowProgram.uiProgram);
    }
    if ( gs_uiShadowFramebuffer != 0 )
    {
        M_GL(DeleteFramebuffers)(1, &gs_uiShadowFramebuffer);
    }
    if ( gs_uiShadowMap != 0 )
    {
        M_GL(DeleteTextures)(1, &gs_uiShadowMap);
    }
    gs_uiShadowFramebuffer = gs_uiShadowMap = 0;
    gs_bShadowMapFailed = 0;
    gs_bShadowed = 0;
    gs_iUShadow = -1;
    gs_iUShadowAlphaRef = -1;
    gs_iUShadowCube = gs_iUShadowPointLight = gs_iUShadowPointNear = -1;
    if ( gs_uiPointShadowFramebuffer != 0 )
    {
        M_GL(DeleteFramebuffers)(1, &gs_uiPointShadowFramebuffer);
        M_GL(DeleteTextures)(GLI_C_lHwNbPointShadows, gs_a_uiPointShadowMap);
    }
    gs_uiPointShadowFramebuffer = 0;
    memset(gs_a_uiPointShadowMap, 0, sizeof(gs_a_uiPointShadowMap));
    gs_bPointShadowFailed = 0;
    gs_bPointShadowed = 0;
    if ( gs_uiHwVertexArray != 0 )
    {
        M_GL(DeleteVertexArrays)(1, &gs_uiHwVertexArray);
    }
    if ( gs_uiHwPoints != 0 )
    {
        M_GL(DeleteTextures)(1, &gs_uiHwPoints);
    }
    if ( gs_uiHwPoints4 != 0 )
    {
        M_GL(DeleteTextures)(1, &gs_uiHwPoints4);
    }
    if ( gs_uiHwRing != 0 )
    {
        M_GL(DeleteBuffers)(1, &gs_uiHwRing);
    }
    memset(&gs_stHwProgram, 0, sizeof(gs_stHwProgram));
    memset(&gs_stHwPixelProgram, 0, sizeof(gs_stHwPixelProgram));
    memset(&gs_stHwShadowProgram, 0, sizeof(gs_stHwShadowProgram));
    gs_uiHwVertexArray = gs_uiHwPoints = gs_uiHwPoints4 = gs_uiHwRing = 0;
    gs_ulHwRingSize = gs_ulHwRingUsed = 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description : clear of the whole target (Direct3D 6: viewport Clear2 on the client
                rect). The colour comes as 0x00BBGGRR; Z clears to 0 (GEQUAL test).
                GL clears respect the depth mask: it is opened for the clear.
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vClearBuffers(long bZBuffer, long bColor, unsigned long ulColor)
{
    GLbitfield ulMask = 0;

    if ( gs_uiProgram == 0 )
    {
        return;
    }
#if defined(RAYMAN2_PERFORMANCE)
    GLI_fn_vFlushDraws(0);
#endif /* RAYMAN2_PERFORMANCE */
    fn_vSelectProgram(&gs_stTLProgram);     /* no scissor on the clear */
#if defined(RAYMAN2_PERFORMANCE)
    if ( bZBuffer )
    {
        gs_stCache.bDepthMask = GL_TRUE;    /* opened below for the Z clear; the cache follows */
    }
#endif /* RAYMAN2_PERFORMANCE */
    if ( bColor )
    {
        M_GL(ClearColor)((float)(ulColor & 0xff) / 255.0f, (float)((ulColor >> 8) & 0xff) / 255.0f,
                         (float)((ulColor >> 16) & 0xff) / 255.0f, 1.0f);
        ulMask |= GL_COLOR_BUFFER_BIT;
    }
    if ( bZBuffer )
    {
        M_GL(DepthMask)(GL_TRUE);
        M_GL(ClearDepth)(0.0);
        ulMask |= GL_DEPTH_BUFFER_BIT;
    }
    if ( ulMask != 0 )
    {
        M_GL(Clear)(ulMask);
    }
}

/* the bound bitmap texture drawn over the rectangle (inclusive corners) of the screen */
static void fn_vDrawBitmapQuad(long lLeft, long lTop, long lRight, long lBottom)
{
    GLI_tdstTLVertex a_stQuad[6];
    float xL = (float)lLeft - 0.5f, xT = (float)lTop - 0.5f;
    float xR = (float)lRight + 0.5f, xB = (float)lBottom + 0.5f;
    long i;

    fn_vSelectProgram(&gs_stTLProgram);
    memset(a_stQuad, 0, sizeof(a_stQuad));
    for ( i = 0 ; i < 6 ; i++ )
    {
        a_stQuad[i].rhw = 1.0f;
        a_stQuad[i].color = 0xffffffffu;
        a_stQuad[i].specular = 0xff000000u;
    }
    a_stQuad[0].sx = xL; a_stQuad[0].sy = xT; a_stQuad[0].tu = 0.0f; a_stQuad[0].tv = 0.0f;
    a_stQuad[1].sx = xR; a_stQuad[1].sy = xT; a_stQuad[1].tu = 1.0f; a_stQuad[1].tv = 0.0f;
    a_stQuad[2].sx = xR; a_stQuad[2].sy = xB; a_stQuad[2].tu = 1.0f; a_stQuad[2].tv = 1.0f;
    a_stQuad[3] = a_stQuad[0];
    a_stQuad[4] = a_stQuad[2];
    a_stQuad[5].sx = xL; a_stQuad[5].sy = xB; a_stQuad[5].tu = 0.0f; a_stQuad[5].tv = 1.0f;

    M_GL(Disable)(GL_DEPTH_TEST);
    M_GL(Disable)(GL_BLEND);
    M_GL(DepthMask)(GL_FALSE);
    M_GL(Uniform1i)(gs_p_stProgram->iUHasTexture, 1);
    M_GL(Uniform1i)(gs_p_stProgram->iUAlphaFormat, 0);
    M_GL(Uniform1i)(gs_p_stProgram->iUColorOp, GLI_D3DTOP_SELECTARG1);
    M_GL(Uniform1i)(gs_p_stProgram->iUAlphaOp, GLI_D3DTOP_SELECTARG1);
    M_GL(Uniform1i)(gs_p_stProgram->iUColorKey, 0);
    M_GL(Uniform1i)(gs_p_stProgram->iUAlphaTest, 0);
    M_GL(Uniform1i)(gs_p_stProgram->iUFog, 0);
    M_GL(BufferData)(GL_ARRAY_BUFFER, sizeof(a_stQuad), a_stQuad, GL_STREAM_DRAW);
    M_GL(DrawArrays)(GL_TRIANGLES, 0, 6);
#if defined(RAYMAN2_PERFORMANCE)
    gs_stCache.bValid = 0;
#endif /* RAYMAN2_PERFORMANCE */
    /* the device states are applied again before the next draw (fn_vApplyStates) */
    if ( gs_p_stTexture != NULL )
    {
        gs_p_stTexture->lAddressMode = -1;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description : a 32-bit bitmap (bytes R, G, B, A) drawn over the rectangle (inclusive
                corners) of the screen, outside of the device states (the Direct3D 6
                driver writes such bitmaps into the back buffer directly)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vDrawBitmap(const unsigned int *p_ulRGBA, long lWidth, long lHeight,
                                long lLeft, long lTop, long lRight, long lBottom)
{
    if ( gs_uiProgram == 0 )
    {
        return;
    }
#if defined(RAYMAN2_PERFORMANCE)
    GLI_fn_vFlushDraws(1);
#endif /* RAYMAN2_PERFORMANCE */
    M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiBitmapTexture);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    M_GL(TexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    M_GL(TexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA8, lWidth, lHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, p_ulRGBA);
#if defined(RAYMAN2_PERFORMANCE)
    gs_lBitmapWidth = lWidth;
    gs_lBitmapHeight = lHeight;
#endif /* RAYMAN2_PERFORMANCE */
    fn_vDrawBitmapQuad(lLeft, lTop, lRight, lBottom);
}

#if defined(RAYMAN2_PERFORMANCE)
/*
 ----------------------------------------------------------------------------------------
  Description : the bitmap last drawn by GLI_fn_vDrawBitmap drawn again with the rows
                lFirstRow to lFirstRow + lNbRows - 1 replaced (p_ulRows: those rows, as
                GLI_fn_vDrawBitmap takes them; no row: the same bitmap). Returns 0 and
                draws nothing when the bitmap texture does not hold a bitmap of that size
                (none drawn yet, or the renderer was opened again): then the whole bitmap
                goes through GLI_fn_vDrawBitmap.
 ----------------------------------------------------------------------------------------
 */
long __cdecl GLI_fn_bDrawBitmapRows(const unsigned int *p_ulRows, long lWidth, long lHeight,
                                    long lFirstRow, long lNbRows,
                                    long lLeft, long lTop, long lRight, long lBottom)
{
    if ( gs_uiProgram == 0 || gs_lBitmapWidth != lWidth || gs_lBitmapHeight != lHeight )
    {
        return 0;
    }
    GLI_fn_vFlushDraws(1);
    M_GL(BindTexture)(GL_TEXTURE_2D, gs_uiBitmapTexture);
    if ( lNbRows > 0 )
    {
        M_GL(TexSubImage2D)(GL_TEXTURE_2D, 0, 0, lFirstRow, lWidth, lNbRows, GL_RGBA, GL_UNSIGNED_BYTE,
                            p_ulRows);
    }
    fn_vDrawBitmapQuad(lLeft, lTop, lRight, lBottom);
    return 1;
}
#endif /* RAYMAN2_PERFORMANCE */
