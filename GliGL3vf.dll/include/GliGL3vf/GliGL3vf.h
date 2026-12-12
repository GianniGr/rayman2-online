/*
 ----------------------------------------------------------------------------------------
  GliGL3vf.h : the OpenGL 3.3 (core profile) renderer driver.

  A driver module beside the Direct3D 6 one, with the same entry points (GLI_DRV_*, bound
  by name by GLI_fnl_InitDll). It compiles the Direct3D 6 driver's device-independent files
  (clip pipeline, render states, texture formats and costs, common functions and data) and
  supplies the device layer they call: device creation and reset, flips, clears, texture
  download and the four device calls of GliDX6vf_State.h (GLI_DRV_M_*, USE_GLI_GL branch).
  The window and the GL context come from SDL, on the window GAM/sdl_main.c owns.
 ----------------------------------------------------------------------------------------
 */
#ifndef GLIGL3VF_H
#define GLIGL3VF_H

#include <stddef.h>
#include <stdint.h>

#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GLI/devinfo.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* ---- GL types and constants used by the driver (OpenGL 3.3 core) ------------------- */
typedef unsigned int    GLenum;
typedef unsigned char   GLboolean;
typedef unsigned int    GLbitfield;
typedef int             GLint;
typedef unsigned int    GLuint;
typedef int             GLsizei;
typedef float           GLfloat;
typedef double          GLdouble;
typedef char            GLchar;
typedef unsigned char   GLubyte;
typedef ptrdiff_t       GLsizeiptr;
typedef ptrdiff_t       GLintptr;

#define GL_FALSE                    0
#define GL_TRUE                     1
#define GL_TRIANGLES                0x0004
#define GL_LINES                    0x0001
#define GL_NEVER                    0x0200
#define GL_LESS                     0x0201
#define GL_EQUAL                    0x0202
#define GL_LEQUAL                   0x0203
#define GL_GREATER                  0x0204
#define GL_NOTEQUAL                 0x0205
#define GL_GEQUAL                   0x0206
#define GL_ALWAYS                   0x0207
#define GL_ZERO                     0
#define GL_ONE                      1
#define GL_SRC_COLOR                0x0300
#define GL_ONE_MINUS_SRC_COLOR      0x0301
#define GL_SRC_ALPHA                0x0302
#define GL_ONE_MINUS_SRC_ALPHA      0x0303
#define GL_DST_ALPHA                0x0304
#define GL_ONE_MINUS_DST_ALPHA      0x0305
#define GL_DST_COLOR                0x0306
#define GL_ONE_MINUS_DST_COLOR      0x0307
#define GL_DEPTH_TEST               0x0B71
#define GL_BLEND                    0x0BE2
#define GL_SCISSOR_TEST             0x0C11
#define GL_CULL_FACE                0x0B44
#define GL_DITHER                   0x0BD0
#define GL_UNPACK_ALIGNMENT         0x0CF5
#define GL_TEXTURE_2D               0x0DE1
#define GL_UNSIGNED_BYTE            0x1401
#define GL_UNSIGNED_SHORT           0x1403
#define GL_FLOAT                    0x1406
#define GL_RGBA                     0x1908
#define GL_RGBA8                    0x8058
#define GL_VENDOR                   0x1F00
#define GL_RENDERER                 0x1F01
#define GL_VERSION                  0x1F02
#define GL_NEAREST                  0x2600
#define GL_LINEAR                   0x2601
#define GL_LINEAR_MIPMAP_LINEAR     0x2703
#define GL_TEXTURE_MAG_FILTER       0x2800
#define GL_TEXTURE_MIN_FILTER       0x2801
#define GL_TEXTURE_WRAP_S           0x2802
#define GL_TEXTURE_WRAP_T           0x2803
#define GL_REPEAT                   0x2901
#define GL_CLAMP_TO_EDGE            0x812F
#define GL_TEXTURE_MAX_LEVEL        0x813D
#define GL_MAX_TEXTURE_SIZE         0x0D33
#define GL_COLOR_BUFFER_BIT         0x00004000
#define GL_DEPTH_BUFFER_BIT         0x00000100
#define GL_TEXTURE0                 0x84C0
#define GL_ARRAY_BUFFER             0x8892
#define GL_STREAM_DRAW              0x88E0
#define GL_STATIC_DRAW              0x88E4
#define GL_COPY_WRITE_BUFFER        0x8F37
#define GL_FRAGMENT_SHADER          0x8B30
#define GL_VERTEX_SHADER            0x8B31
#define GL_COMPILE_STATUS           0x8B81
#define GL_LINK_STATUS              0x8B82
#define GL_INFO_LOG_LENGTH          0x8B84
#define GL_NO_ERROR                 0
#define GL_UNSIGNED_INT             0x1405
#define GL_FRONT                    0x0404
#define GL_BACK                     0x0405
#define GL_CLIP_DISTANCE0           0x3000
#define GL_ELEMENT_ARRAY_BUFFER     0x8893
#define GL_UNIFORM_BUFFER           0x8A11
#define GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT 0x8A34
#define GL_TEXTURE_BUFFER           0x8C2A
#define GL_MAX_TEXTURE_BUFFER_SIZE  0x8C2B
#define GL_R32UI                    0x8236
#define GL_RGBA32UI                 0x8D70
#define GL_FRAMEBUFFER              0x8D40
#define GL_FRAMEBUFFER_COMPLETE     0x8CD5
#define GL_DEPTH_ATTACHMENT         0x8D00
#define GL_DEPTH_COMPONENT          0x1902
#define GL_DEPTH_COMPONENT24        0x81A6
#define GL_RGBA16F                  0x881A
#define GL_HALF_FLOAT               0x140B
#define GL_COLOR_ATTACHMENT0        0x8CE0
#define GL_TEXTURE_BASE_LEVEL       0x813C
#define GL_LINEAR_MIPMAP_NEAREST    0x2701
#define GL_TEXTURE_CUBE_MAP         0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X 0x8515
#define GL_TEXTURE_WRAP_R           0x8072
#define GL_TEXTURE_COMPARE_MODE     0x884C
#define GL_TEXTURE_COMPARE_FUNC     0x884D
#define GL_COMPARE_REF_TO_TEXTURE   0x884E
#define GL_POLYGON_OFFSET_FILL      0x8037
#define GL_NONE                     0

#if defined(WIN32)
#define GLI_GL_CALL __stdcall
#else
#define GLI_GL_CALL
#endif /* WIN32 */

/* The GL functions the driver calls, looked up once the context exists (no loader library:
   SDL_GL_GetProcAddress). One list, expanded into the table and its lookup. */
#define GLI_M_GLFUNCTIONS                                                                       \
    GLI_M_GLF(void,   Viewport,                (GLint x, GLint y, GLsizei w, GLsizei h))        \
    GLI_M_GLF(void,   Scissor,                 (GLint x, GLint y, GLsizei w, GLsizei h))        \
    GLI_M_GLF(void,   Enable,                  (GLenum cap))                                    \
    GLI_M_GLF(void,   Disable,                 (GLenum cap))                                    \
    GLI_M_GLF(void,   ClearColor,              (GLfloat r, GLfloat g, GLfloat b, GLfloat a))    \
    GLI_M_GLF(void,   ClearDepth,              (GLdouble d))                                    \
    GLI_M_GLF(void,   Clear,                   (GLbitfield mask))                               \
    GLI_M_GLF(void,   Finish,                  (void))                                          \
    GLI_M_GLF(void,   DepthFunc,               (GLenum func))                                   \
    GLI_M_GLF(void,   DepthMask,               (GLboolean flag))                                \
    GLI_M_GLF(void,   BlendFunc,               (GLenum s, GLenum d))                            \
    GLI_M_GLF(void,   PixelStorei,             (GLenum name, GLint param))                      \
    GLI_M_GLF(void,   GetIntegerv,             (GLenum name, GLint *data))                      \
    GLI_M_GLF(const GLubyte *, GetString,      (GLenum name))                                   \
    GLI_M_GLF(GLenum, GetError,                (void))                                          \
    GLI_M_GLF(void,   GenTextures,             (GLsizei n, GLuint *names))                      \
    GLI_M_GLF(void,   DeleteTextures,          (GLsizei n, const GLuint *names))                \
    GLI_M_GLF(void,   BindTexture,             (GLenum target, GLuint name))                    \
    GLI_M_GLF(void,   TexImage2D,              (GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, GLenum type, const void *data)) \
    GLI_M_GLF(void,   TexSubImage2D,           (GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type, const void *data)) \
    GLI_M_GLF(void,   TexParameteri,           (GLenum target, GLenum name, GLint param))       \
    GLI_M_GLF(void,   ActiveTexture,           (GLenum unit))                                   \
    GLI_M_GLF(GLuint, CreateShader,            (GLenum type))                                   \
    GLI_M_GLF(void,   ShaderSource,            (GLuint s, GLsizei n, const GLchar *const *src, const GLint *len)) \
    GLI_M_GLF(void,   CompileShader,           (GLuint s))                                      \
    GLI_M_GLF(void,   GetShaderiv,             (GLuint s, GLenum name, GLint *param))           \
    GLI_M_GLF(void,   GetShaderInfoLog,        (GLuint s, GLsizei max, GLsizei *len, GLchar *log)) \
    GLI_M_GLF(void,   DeleteShader,            (GLuint s))                                      \
    GLI_M_GLF(GLuint, CreateProgram,           (void))                                          \
    GLI_M_GLF(void,   AttachShader,            (GLuint p, GLuint s))                            \
    GLI_M_GLF(void,   BindAttribLocation,      (GLuint p, GLuint index, const GLchar *name))    \
    GLI_M_GLF(void,   LinkProgram,             (GLuint p))                                      \
    GLI_M_GLF(void,   GetProgramiv,            (GLuint p, GLenum name, GLint *param))           \
    GLI_M_GLF(void,   GetProgramInfoLog,       (GLuint p, GLsizei max, GLsizei *len, GLchar *log)) \
    GLI_M_GLF(void,   DeleteProgram,           (GLuint p))                                      \
    GLI_M_GLF(void,   UseProgram,              (GLuint p))                                      \
    GLI_M_GLF(GLint,  GetUniformLocation,      (GLuint p, const GLchar *name))                  \
    GLI_M_GLF(void,   Uniform1i,               (GLint loc, GLint v))                            \
    GLI_M_GLF(void,   Uniform1f,               (GLint loc, GLfloat v))                          \
    GLI_M_GLF(void,   Uniform2f,               (GLint loc, GLfloat v0, GLfloat v1))             \
    GLI_M_GLF(void,   Uniform4f,               (GLint loc, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3)) \
    GLI_M_GLF(void,   GenVertexArrays,         (GLsizei n, GLuint *arrays))                     \
    GLI_M_GLF(void,   DeleteVertexArrays,      (GLsizei n, const GLuint *arrays))               \
    GLI_M_GLF(void,   BindVertexArray,         (GLuint array))                                  \
    GLI_M_GLF(void,   GenBuffers,              (GLsizei n, GLuint *buffers))                    \
    GLI_M_GLF(void,   DeleteBuffers,           (GLsizei n, const GLuint *buffers))              \
    GLI_M_GLF(void,   BindBuffer,              (GLenum target, GLuint buffer))                  \
    GLI_M_GLF(void,   BufferData,              (GLenum target, GLsizeiptr size, const void *data, GLenum usage)) \
    GLI_M_GLF(void,   BufferSubData,           (GLenum target, GLintptr offset, GLsizeiptr size, const void *data)) \
    GLI_M_GLF(void,   VertexAttribPointer,     (GLuint index, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void *ptr)) \
    GLI_M_GLF(void,   EnableVertexAttribArray, (GLuint index))                                  \
    GLI_M_GLF(void,   DisableVertexAttribArray, (GLuint index))                                 \
    GLI_M_GLF(void,   DrawArrays,              (GLenum mode, GLint first, GLsizei count))       \
    GLI_M_GLF(void,   VertexAttribIPointer,    (GLuint index, GLint size, GLenum type, GLsizei stride, const void *ptr)) \
    GLI_M_GLF(void,   DrawElements,            (GLenum mode, GLsizei count, GLenum type, const void *indices)) \
    GLI_M_GLF(void,   CullFace,                (GLenum mode))                                   \
    GLI_M_GLF(void,   TexBuffer,               (GLenum target, GLenum ifmt, GLuint buffer))     \
    GLI_M_GLF(void,   BindBufferRange,         (GLenum target, GLuint index, GLuint buffer, GLintptr offset, GLsizeiptr size)) \
    GLI_M_GLF(GLuint, GetUniformBlockIndex,    (GLuint p, const GLchar *name))                  \
    GLI_M_GLF(void,   UniformBlockBinding,     (GLuint p, GLuint block, GLuint binding))       \
    GLI_M_GLF(void,   Uniform4fv,              (GLint loc, GLsizei n, const GLfloat *v))        \
    GLI_M_GLF(void,   UniformMatrix4fv,        (GLint loc, GLsizei n, GLboolean transpose, const GLfloat *v)) \
    GLI_M_GLF(void,   PolygonOffset,           (GLfloat factor, GLfloat units))                 \
    GLI_M_GLF(void,   ColorMask,               (GLboolean r, GLboolean g, GLboolean b, GLboolean a)) \
    GLI_M_GLF(void,   DrawBuffer,              (GLenum buf))                                    \
    GLI_M_GLF(void,   ReadBuffer,              (GLenum buf))                                    \
    GLI_M_GLF(void,   GenFramebuffers,         (GLsizei n, GLuint *ids))                        \
    GLI_M_GLF(void,   DeleteFramebuffers,      (GLsizei n, const GLuint *ids))                  \
    GLI_M_GLF(void,   BindFramebuffer,         (GLenum target, GLuint fb))                      \
    GLI_M_GLF(void,   FramebufferTexture2D,    (GLenum target, GLenum att, GLenum textarget, GLuint tex, GLint level)) \
    GLI_M_GLF(GLenum, CheckFramebufferStatus,  (GLenum target))                                \
    GLI_M_GLF(void,   GenerateMipmap,          (GLenum target))

#define GLI_M_GLF(Ret, Name, Args) Ret (GLI_GL_CALL *p_fn_##Name) Args;
typedef struct GLI_tdstGLFunctions_
{
    GLI_M_GLFUNCTIONS
} GLI_tdstGLFunctions;
#undef GLI_M_GLF

extern GLI_tdstGLFunctions GLI_g_stGL;

/* ---- A texture as the driver keeps it (the engine's texture holds a pointer to it where
   the Direct3D 6 driver keeps its texture interface, offset 0x10) ------------------------ */
typedef struct GLI_tdstGLTexture_
{
    GLuint  uiName;             /* GL texture object */
    long    bAlphaFormat;       /* the pixel format the engine chose has alpha bits */
    long    bColorKey;          /* key pixels carry alpha 0 (colour key, format without alpha) */
    long    bMipMaps;           /* mip levels uploaded */
    long    lAddressMode;       /* wrap mode last set on it (-1: none yet) */
} GLI_tdstGLTexture;

/* ---- Device (ogl_dev.c) ------------------------------------------------------------- */
extern void *GLI_g_p_stSDLWindow;       /* the SDL window the context renders to */
extern void *GLI_g_hGLContext;          /* the GL context */
extern long  GLI_g_lDrawableWidth;      /* size of the drawable, in pixels */
extern long  GLI_g_lDrawableHeight;

long __cdecl GLI_fn_bCreateGLContext(HWND hWnd);
long __cdecl GLI_fn_bSetFullscreenMode(long lWidth, long lHeight);
void __cdecl GLI_fn_vPrepareFullscreenShow(long lWidth, long lHeight);
void __cdecl GLI_fn_vDestroyGLContext(void);
void __cdecl GLI_fn_vSwapBuffers(long bSynchro);

/* ---- Rendering (ogl_draw.c) ---------------------------------------------------------- */
long __cdecl GLI_fn_bInitRenderer(void);
void __cdecl GLI_fn_vCloseRenderer(void);
void __cdecl GLI_fn_vResetRenderStates(void);
void __cdecl GLI_fn_vSetViewport(long lScreenWidth, long lScreenHeight, long lDrawableWidth, long lDrawableHeight);
void __cdecl GLI_fn_vClearBuffers(long bZBuffer, long bColor, unsigned long ulColor);
void __cdecl GLI_fn_vDrawBitmap(const unsigned int *p_ulRGBA, long lWidth, long lHeight,
                                long lLeft, long lTop, long lRight, long lBottom);
/* the frame's target: the window, or with the tone map a floating-point picture (made or
   dropped as the engine asks), bound for the frame's draws */
void __cdecl GLI_fn_vBindFrameTarget(void);
/* with the tone map: the picture brought into the window (before the swap); the window is
   then bound until GLI_fn_vBindFrameTarget */
void __cdecl GLI_fn_vToneMap(void);
/* ---- Hardware branch (ogl_hw.c) ----------------------------------------------------- */
/* the elements made since the last report, in the log (at the frame's beginning) */
void __cdecl GLI_fn_vReportHwElements(void);
/* the context goes: the elements' buffers with it */
void __cdecl GLI_fn_vCloseHwElements(void);
/* a resident element's draw under the PC branch's states (ogl_draw.c), kept back with the PC
   branch's draws (GLI_fn_vFlushDraws draws both); 0: not drawn */
long __cdecl GLI_fn_bDrawHwElement(GLuint uiBuffer, GLintptr ulVertexOffset, GLintptr ulIndexOffset, long lNbIndices,
                                   GLuint uiEndBuffer, GLintptr ulEndVertexOffset, uint32_t *p_ulData, GLsizeiptr ulBytes, GLsizeiptr ulHeaderBytes, long lCull,
                                   const float *a4_xClipWindow, const float *a4_xSphere, long bCaster);
/* the frame's view of the drawn actors' shadow map (the engine's, with the camera: world to
   x, y in [-1, 1] and depth in [0, 1]; a16_xShadow[15] 0: no map) */
void __cdecl GLI_fn_vSetShadowView(const float *a16_xShadow);
/* the moving lights that cast shadows by a map of their own (the engine's, with the camera:
   GLI_C_lHwNbPointShadows of world position and far radius, far 0: none; their near radius) */
void __cdecl GLI_fn_vSetPointShadows(const float *a_xLights, const float *a_xNear);

#if defined(RAYMAN2_PERFORMANCE)
/* the bitmap last drawn by GLI_fn_vDrawBitmap drawn again with some of its rows replaced */
long __cdecl GLI_fn_bDrawBitmapRows(const unsigned int *p_ulRows, long lWidth, long lHeight,
                                    long lFirstRow, long lNbRows,
                                    long lLeft, long lTop, long lRight, long lBottom);
/* the draws kept back for one batch, to GL now; then the GL states are known again only after
   the next full apply (bInvalidate: something outside the device states changed GL state) */
void __cdecl GLI_fn_vFlushDraws(long bInvalidate);
#endif /* RAYMAN2_PERFORMANCE */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* GLIGL3VF_H */
