#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"
#include "GliDX6vf/GLI_DX6Constants.h"
#include <string.h>

#define GLI_BUCKET_KEY_SUBTRACT        0x2c8
#define GLI_BUCKET_KEY_MASK            0x0fff

#define GLI_LIST_SPRITE_BOUND_ADDEND   0x2ff80  /* 0x10001340 */
#define GLI_LIST_TRIANGLE_BOUND_ADDEND 0x2ffa0  /* 0x100014f0 */

#define GLI_VERTEX_STRIDE_SHIFT 5

#define GLI_CTX_FLAGS2_LIST_MODE_BIT   0x8000u
#define GLI_CTX_FLAGS1_CLEAR_BIT2_MASK 0xfffffffdu
#define GLI_CTX_FLAGS1_NODE_FLAGS_MASK 0xf7ffffffu
#define GLI_CTX_FLAGS2_LOWNIBBLE_MASK  0x0fu

static void __cdecl GLI_PipelineAdvanceCursor60(void);
static void __cdecl GLI_PipelineListAppend(void);

#define M_ZList ((GLI_tdstZListe *)GLI_BIG_GLOBALS->p_TheZListe)
#define M_ZSel  (GLI_BIG_GLOBALS->ulCurrentZTable)

void __cdecl GLI_InsertListNode(unsigned int param_1)
{
    long bucket;

    bucket = ((param_1 >> 16) - GLI_BUCKET_KEY_SUBTRACT) & GLI_BUCKET_KEY_MASK;
    bucket &= 0xffff;

    if (M_ZList->a_lMinBucket[M_ZSel] > bucket) {
        M_ZList->a_lMinBucket[M_ZSel] = bucket;
    }
    if (M_ZList->a_lMaxBucket[M_ZSel] < bucket) {
        M_ZList->a_lMaxBucket[M_ZSel] = bucket;
    }

    M_ZList->p_stNodeCursor->p_ucData    = M_ZList->p_ucAllocCursor;
    M_ZList->p_stNodeCursor->p_stTexture = GLI_BIG_GLOBALS->p_stCurrentTexture;
    M_ZList->p_stNodeCursor->hMaterial   = GLI_BIG_GLOBALS->hCurrentMaterial;
    M_ZList->p_stNodeCursor->ulDrawMask  = GLI_BIG_GLOBALS->lCurrentDrawMask & GLI_CTX_FLAGS1_NODE_FLAGS_MASK;
    M_ZList->p_stNodeCursor->p_stFog     = GLI_BIG_GLOBALS->p_stActiveFog;

    M_ZList->p_stNodeCursor->p_stNext = M_ZList->a_a_pBucket[M_ZSel][bucket];
    M_ZList->a_a_pBucket[M_ZSel][bucket] = M_ZList->p_stNodeCursor;

    M_ZList->p_stNodeCursor++;
}

/* 0x100014e0 */
static void __cdecl GLI_PipelineAdvanceCursor60(void)
{
    GLI_g_pStagingCursor += 0x60;
}

/* 0x100014f0 */
static void __cdecl GLI_PipelineListAppend(void)
{
    GLI_tdstInternalGlobalValuesFor3dEngine *ctx = GLI_BIG_GLOBALS;
    GLI_tdstZListe *list_block = (GLI_tdstZListe *)ctx->p_TheZListe;
    unsigned char *alloc_cur, *alloc_bnd, *limit;
    unsigned int   v0, v1, v2, key;
    unsigned char *stage;

    alloc_bnd  = list_block->p_ucAllocBase;
    limit      = alloc_bnd + GLI_LIST_TRIANGLE_BOUND_ADDEND;
    alloc_cur  = list_block->p_ucAllocCursor;

    if (alloc_cur > limit) {
        return;
    }

    memcpy(alloc_cur, GLI_g_pStagingCursor, 0x60);

    stage = GLI_g_pStagingCursor;
    v0  = *(unsigned int *)(stage + 0x0c);
    v1  = *(unsigned int *)(stage + 0x2c);
    key = v0;
    if (v0 >= v1) key = v1;
    v2  = *(unsigned int *)(stage + 0x4c);
    if (key > v2) key = v2;

    GLI_InsertListNode(key);

    M_ZList->p_ucAllocCursor += 0x60;
}

/* 0x100012f0 */
void __cdecl GLI_ResetStagingCursor(void)
{
    GLI_g_pStagingCursor = GLI_g_StagingBuffer;
}

/* 0x10001300 */
void __cdecl GLI_FlushStagedPrimitives(void)
{
    int count = (int)(GLI_g_pStagingCursor - GLI_g_StagingBuffer) >> GLI_VERTEX_STRIDE_SHIFT;
    if (count != 0) {
        GLI_DRV_M_DrawPrimitive(GLI_D3DPT_TRIANGLELIST,
            GLI_D3DFVF_TLVERTEX,
            GLI_g_StagingBuffer,
            (DWORD)count,
            GLI_g_DrawFlags);
    }
}

/* 0x10001340 */
void __cdecl GLI_FinalizeSpriteStaging(void)
{
    GLI_tdstInternalGlobalValuesFor3dEngine *ctx = GLI_BIG_GLOBALS;

    if ((ctx->lClippingModeMask & GLI_CTX_FLAGS2_LIST_MODE_BIT) != 0) {

        ctx->lCurrentDrawMask &= GLI_CTX_FLAGS1_CLEAR_BIT2_MASK;
        {
            unsigned char *alloc_cur, *alloc_bnd;

            alloc_bnd   = M_ZList->p_ucAllocBase;
            alloc_cur   = M_ZList->p_ucAllocCursor;

            if (alloc_cur <= alloc_bnd + GLI_LIST_SPRITE_BOUND_ADDEND) {
                memcpy(alloc_cur, GLI_g_pStagingCursor, 0x80);

                GLI_InsertListNode(*(unsigned int *)(GLI_g_pStagingCursor + 0x0c));

                M_ZList->p_ucAllocCursor += 0x80;
            }
        }
    } else {

        memcpy(GLI_g_pStagingCursor + 0x80, GLI_g_pStagingCursor + 0x40, 0x20);
        memcpy(GLI_g_pStagingCursor + 0xa0, GLI_g_pStagingCursor, 0x20);
        GLI_g_pStagingCursor += 0xc0;
    }
}

/* 0x100013f0 */
void __cdecl GLI_DrawStagedLine(void)
{
    GLI_DRV_M_DrawPrimitive(GLI_D3DPT_LINELIST,
        GLI_D3DFVF_TLVERTEX,
        GLI_g_pStagingCursor,
        2,
        GLI_D3DDP_DONOTLIGHT);
}

/* 0x10001410 */
void __cdecl GLI_CopyStagedBlock60(const void *src)
{
    memcpy(GLI_g_pStagingCursor, src, 0x60);
    GLI_g_pStagingCursor += 0x60;
}

/* 0x10001440 */
void __cdecl GLI_CopyStagedBlockC0(const void *src)
{

    memcpy(GLI_g_pStagingCursor, src, 0x80);

    memcpy(GLI_g_pStagingCursor + 0x80, (const unsigned char *)src + 0x40, 0x20);

    memcpy(GLI_g_pStagingCursor + 0xa0, src, 0x20);

    GLI_g_pStagingCursor += 0xc0;
}

/* 0x100014a0 */
void __cdecl GLI_AppendTrianglePipelineTerminal(void)
{
    DWORD          count;

    if ((GLI_BIG_GLOBALS->lClippingModeMask & GLI_CTX_FLAGS2_LIST_MODE_BIT) != 0) {
        count = GLI_g_PipelineCount;
        GLI_g_PipelineLabels[count] = GLI_PipelineListAppend;
    } else {
        count = GLI_g_PipelineCount;
        GLI_g_PipelineLabels[count] = GLI_PipelineAdvanceCursor60;
    }
    GLI_g_PipelineCount = count + 1;
}

/* 0x10001560 */
void __cdecl GLI_SnapshotClipWindow(void)
{
    GLI_tdstInternalGlobalValuesFor3dEngine *ctx = GLI_BIG_GLOBALS;
    unsigned int   old_flags;

    GLI_g_ClipXGate = ctx->fXMaxClipping;
    GLI_g_ClipYGate = ctx->fYMaxClipping;
    GLI_g_ClipXMin = ctx->fXMinClipping;
    GLI_g_ClipYMax = ctx->fYMinClipping;
    GLI_g_ClipXMax = ctx->fXMaxClipping;
    GLI_g_ClipYMin = ctx->fYMaxClipping;

    old_flags = ctx->lClippingModeMask;
    ctx->lClippingModeMask =
        old_flags | ((old_flags & GLI_CTX_FLAGS2_LOWNIBBLE_MASK) << 4);
}
