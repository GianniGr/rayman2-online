/*
 ----------------------------------------------------------------------------------------
  tex_convert.c : texture formats and texel conversion of the renderer drivers
  (OpenGL, Vulkan).

  The engine chooses a texture's pixel format among six the driver selects
  (GLI_g_SelectedTextureFormats, used by GLI_vSelectPixelFormatForTexture of the Direct3D 6
  driver): 0 = alpha 4444, 1 = alpha 1555, 2 = opaque 565, 3 = palette (none), 4 = X8R8G8B8,
  5 = A8R8G8B8 -- what the Direct3D 6 driver selects on a device that offers them all. The
  pixels are packed into that format as the Direct3D 6 driver packs them (colour key
  included), so the colours keep its precision, then widened to 8 bits per channel.
  Key pixels of a colour-keyed texture carry alpha 0; the drivers' shaders discard them while
  the colour key is on (Direct3D 6: SetColorKey on the surface, COLORKEYENABLE).
 ----------------------------------------------------------------------------------------
 */
#include "GliDX6vf/GLI_TexConvert.h"

#include <string.h>

static const tdstPixelFormat gs_a_stFormats[] =
{
    { 0x20, C_ulDDPF_RGB | C_ulDDPF_ALPHAPIXELS, 0, 16, 0x0f00, 0x00f0, 0x000f, 0xf000 },
    { 0x20, C_ulDDPF_RGB | C_ulDDPF_ALPHAPIXELS, 0, 16, 0x7c00, 0x03e0, 0x001f, 0x8000 },
    { 0x20, C_ulDDPF_RGB,                        0, 16, 0xf800, 0x07e0, 0x001f, 0x0000 },
    { 0x20, C_ulDDPF_RGB,                        0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0 },
    { 0x20, C_ulDDPF_RGB | C_ulDDPF_ALPHAPIXELS, 0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000 }
};
#define C_lNbFormats    ((long)(sizeof(gs_a_stFormats) / sizeof(gs_a_stFormats[0])))

/*
 ----------------------------------------------------------------------------------------
  Description : the texture format records and the six selected ones, and the memory
                cost of each format and size (Direct3D 6: measured by creating surfaces;
                here the size of the pixels, mip levels as that driver counts them)
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vInitTextureFormats(void)
{
    static const unsigned char a_ucSelected[GLI_TEXTURE_FORMAT_SELECTED_COUNT] = { 0, 1, 2, 0xff, 3, 4 };
    tdstGliCaps *p_stCaps = &GLI_g_stCaps;
    long lFormat, lPlane, lRow, lCol;

    memset(GLI_g_TextureFormats, 0, sizeof(GLI_g_TextureFormats));
    for ( lFormat = 0 ; lFormat < C_lNbFormats ; lFormat++ )
    {
        memcpy(GLI_g_TextureFormats[lFormat], &gs_a_stFormats[lFormat], GLI_TEXTURE_FORMAT_RECORD_SIZE);
    }
    GLI_g_TextureFormatCount = (DWORD)C_lNbFormats;
    memcpy(GLI_g_SelectedTextureFormats, a_ucSelected, sizeof(a_ucSelected));
    /* no palette format: no 8-bit palette textures (as the Direct3D 6 driver without one) */
    p_stCaps->ulTextureCaps = (tdeTextureCaps)(p_stCaps->ulTextureCaps & ~E_TEX_Support8P);

    for ( lFormat = 0 ; lFormat < GLI_TEXTURE_COST_FORMAT_COUNT ; lFormat++ )
    {
        tdstPixelFormat stFormat;
        unsigned long ulBytes;

        GLI_vGetSelectedTextureFormat((char)lFormat, &stFormat);
        ulBytes = stFormat.ulBitCount / 8;
        for ( lPlane = 0 ; lPlane < GLI_TEXTURE_COST_PLANE_COUNT ; lPlane++ )
        {
            for ( lRow = 0 ; lRow < GLI_TEXTURE_COST_DIMENSION_COUNT ; lRow++ )
            {
                for ( lCol = 0 ; lCol < GLI_TEXTURE_COST_DIMENSION_COUNT ; lCol++ )
                {
                    unsigned long ulW = 1ul << lRow, ulH = 1ul << lCol, ulCost = 0;
                    long lLevels = 1, l;

                    if ( lPlane != 0 && (p_stCaps->ulTextureCaps & E_TEX_SupportMipMap) )
                    {
                        lLevels = (lRow <= lCol ? lRow : lCol) + 1;
                    }
                    for ( l = 0 ; l < lLevels ; l++ )
                    {
                        ulCost += (ulW >> l) * (ulH >> l) * ulBytes;
                    }
                    GLI_g_TextureMemoryCostTable[lFormat][lPlane][lRow][lCol] = ulCost;
                }
            }
        }
    }
}

/* A source channel packed under a mask: shifted right by the adjustment, left by the shift
   (GLI_vAnalyzeColorMask of the Direct3D 6 driver), as its conversion does it */
#define M_Term(Src, Off, Adj, Sh, Mk) \
    ((((long)(*((signed char *)(Src) + (Off)) >> (Adj))) << (Sh)) & (Mk))

/* the 8-bit value of a channel packed under a mask, for every value the channel takes (the
   widening of the branch above, bit replication included): the texel masked and shifted
   right by lShift (to its 8 high bits at most) indexes a_ucValue. A source byte of the
   channel indexes a_ulPacked (its term of the packed texel, M_Term) and a_ulDirect (that term
   widened, in the channel's byte of the widened texel) */
typedef struct tdstWidenTable_
{
    unsigned long ulMask;
    long lShift;
    unsigned char a_ucValue[256];
    unsigned long a_ulPacked[256];
    unsigned long a_ulDirect[256];
} tdstWidenTable;

/* the tables of the channels R, G, B, A of each format of gs_a_stFormats */
static tdstWidenTable gs_a_a_stWidenTable[C_lNbFormats][4];
static long gs_bWidenTablesReady = 0;

#define M_Widen(Table, Packed) ((unsigned long)(Table).a_ucValue[((Packed) & (Table).ulMask) >> (Table).lShift])

/* lChannel: 0 to 3 for R, G, B, A (the source byte and the byte of the widened texel) */
static void fn_vInitWidenTable(tdstWidenTable *p_stTable, unsigned long ulMask, long lChannel)
{
    long lShift = 0, lBits = 0;
    unsigned long ulValue;
    int lTermShift, lTermAdjust;

    if ( ulMask != 0 )
    {
        while ( ((ulMask >> lShift) & 1) == 0 )
        {
            lShift++;
        }
        while ( lShift + lBits < 32 && ((ulMask >> (lShift + lBits)) & 1) != 0 )
        {
            lBits++;
        }
    }
    if ( lBits > 8 )
    {
        lShift += lBits - 8;
        lBits = 8;
    }
    p_stTable->ulMask = ulMask;
    p_stTable->lShift = lShift;
    /* fn_ulWiden's result for each value; written out, as its scan of the top bit of a mask
       shifts by 32 */
    for ( ulValue = 0 ; ulValue < (1ul << lBits) ; ulValue++ )
    {
        unsigned long ulWide = ulValue;

        if ( ulMask == 0 )
        {
            ulWide = 0xff;
        }
        else if ( lBits < 8 )
        {
            ulWide <<= (8 - lBits);
            ulWide = (ulWide | (ulWide >> lBits) | (ulWide >> (2 * lBits))) & 0xff;
        }
        p_stTable->a_ucValue[ulValue] = (unsigned char)ulWide;
    }

    GLI_vAnalyzeColorMask(ulMask, &lTermShift, &lTermAdjust);
    for ( ulValue = 0 ; ulValue < 256 ; ulValue++ )
    {
        unsigned char ucSource = (unsigned char)ulValue;

        /* a channel without mask packs to 0 (M_Term would shift by 32 before its mask) */
        p_stTable->a_ulPacked[ulValue] = ulMask == 0 ? 0
                                         : (unsigned long)M_Term(&ucSource, 0, lTermAdjust, lTermShift, ulMask);
        p_stTable->a_ulDirect[ulValue] = M_Widen(*p_stTable, p_stTable->a_ulPacked[ulValue]) << (8 * lChannel);
    }
}

/* the four tables of a format: its own if it is one of gs_a_stFormats, else filled into a_stLocal */
static const tdstWidenTable *fn_p_stGetWidenTables(const tdstPixelFormat *p_stFormat,
                                                   tdstWidenTable a_stLocal[4])
{
    long lFormat;

    if ( !gs_bWidenTablesReady )
    {
        for ( lFormat = 0 ; lFormat < C_lNbFormats ; lFormat++ )
        {
            fn_vInitWidenTable(&gs_a_a_stWidenTable[lFormat][0], gs_a_stFormats[lFormat].ulRMask, 0);
            fn_vInitWidenTable(&gs_a_a_stWidenTable[lFormat][1], gs_a_stFormats[lFormat].ulGMask, 1);
            fn_vInitWidenTable(&gs_a_a_stWidenTable[lFormat][2], gs_a_stFormats[lFormat].ulBMask, 2);
            fn_vInitWidenTable(&gs_a_a_stWidenTable[lFormat][3], gs_a_stFormats[lFormat].ulAMask, 3);
        }
        gs_bWidenTablesReady = 1;
    }
    for ( lFormat = 0 ; lFormat < C_lNbFormats ; lFormat++ )
    {
        if ( gs_a_stFormats[lFormat].ulRMask == p_stFormat->ulRMask
          && gs_a_stFormats[lFormat].ulGMask == p_stFormat->ulGMask
          && gs_a_stFormats[lFormat].ulBMask == p_stFormat->ulBMask
          && gs_a_stFormats[lFormat].ulAMask == p_stFormat->ulAMask )
        {
            return gs_a_a_stWidenTable[lFormat];
        }
    }
    fn_vInitWidenTable(&a_stLocal[0], p_stFormat->ulRMask, 0);
    fn_vInitWidenTable(&a_stLocal[1], p_stFormat->ulGMask, 1);
    fn_vInitWidenTable(&a_stLocal[2], p_stFormat->ulBMask, 2);
    fn_vInitWidenTable(&a_stLocal[3], p_stFormat->ulAMask, 3);
    return a_stLocal;
}

/*
 ----------------------------------------------------------------------------------------
  Description : one level of the source (bytes R, G, B, A per texel) packed into the
                texture's format as GLI_lConvertTexturePixels of the Direct3D 6 driver
                packs it (key colour: alpha cleared, near misses moved off the key), then
                widened to bytes R, G, B, A. Key texels of a format without alpha
                get alpha 0 (see the file header).
 ----------------------------------------------------------------------------------------
 */
void __cdecl GLI_fn_vConvertTextureLevel(const unsigned int *p_ulSource, unsigned int *p_ulDest,
                                         long lWidth, long lHeight, const tdstPixelFormat *p_stFormat,
                                         unsigned char *p_ucTexture)
{
    int lRShift, lGShift, lBShift, lAShift, lRAdjust, lGAdjust, lBAdjust, lAAdjust;
    unsigned long ulKey = 0, ulPacked = 0;
    long bKey;
    long i;
    tdstWidenTable a_stLocal[4];
    const tdstWidenTable *p_stWiden = fn_p_stGetWidenTables(p_stFormat, a_stLocal);
    long bApart;

    GLI_vAnalyzeColorMask(p_stFormat->ulRMask, &lRShift, &lRAdjust);
    GLI_vAnalyzeColorMask(p_stFormat->ulGMask, &lGShift, &lGAdjust);
    GLI_vAnalyzeColorMask(p_stFormat->ulBMask, &lBShift, &lBAdjust);
    GLI_vAnalyzeColorMask(p_stFormat->ulAMask, &lAShift, &lAAdjust);

    bKey = p_stFormat->ulBitCount == 16 && (M_TexUL(p_ucTexture, C_lTexCaps) & C_ulTexNZTexture) != 0;
    if ( bKey )
    {
        ulKey = M_Term(p_ucTexture, C_lTexChromaKey + 0, lRAdjust, lRShift, p_stFormat->ulRMask) |
                M_Term(p_ucTexture, C_lTexChromaKey + 2, lBAdjust, lBShift, p_stFormat->ulBMask) |
                M_Term(p_ucTexture, C_lTexChromaKey + 1, lGAdjust, lGShift, p_stFormat->ulGMask);
    }

    /* the masks apart (and in 16 bits for a 16-bit format): each channel of the widened texel comes
       from its own source byte alone */
    bApart = (p_stFormat->ulRMask & p_stFormat->ulGMask) == 0 && (p_stFormat->ulRMask & p_stFormat->ulBMask) == 0
          && (p_stFormat->ulRMask & p_stFormat->ulAMask) == 0 && (p_stFormat->ulGMask & p_stFormat->ulBMask) == 0
          && (p_stFormat->ulGMask & p_stFormat->ulAMask) == 0 && (p_stFormat->ulBMask & p_stFormat->ulAMask) == 0
          && (p_stFormat->ulBitCount != 16
              || ((p_stFormat->ulRMask | p_stFormat->ulGMask | p_stFormat->ulBMask | p_stFormat->ulAMask)
                  & ~0xfffful) == 0);

    for ( i = 0 ; i < lWidth * lHeight ; i++ )
    {
        long bIsKey = 0;

        if ( bApart )
        {
            const unsigned char *p_ucSource = (const unsigned char *)p_ulSource;

            if ( bKey )
            {
                ulPacked = p_stWiden[0].a_ulPacked[p_ucSource[0]] | p_stWiden[1].a_ulPacked[p_ucSource[1]] |
                           p_stWiden[2].a_ulPacked[p_ucSource[2]] | p_stWiden[3].a_ulPacked[p_ucSource[3]];
            }
            /* not the key: the four widened channels of the source bytes */
            if ( !bKey || (ulPacked & ~p_stFormat->ulAMask & 0xffff) != ulKey )
            {
                p_ulDest[i] = p_stWiden[0].a_ulDirect[p_ucSource[0]] | p_stWiden[1].a_ulDirect[p_ucSource[1]] |
                              p_stWiden[2].a_ulDirect[p_ucSource[2]] | p_stWiden[3].a_ulDirect[p_ucSource[3]];
                p_ulSource++;
                continue;
            }
        }
        else
        {
            ulPacked = M_Term(p_ulSource, 0, lRAdjust, lRShift, p_stFormat->ulRMask) |
                       M_Term(p_ulSource, 1, lGAdjust, lGShift, p_stFormat->ulGMask) |
                       M_Term(p_ulSource, 2, lBAdjust, lBShift, p_stFormat->ulBMask) |
                       M_Term(p_ulSource, 3, lAAdjust, lAShift, p_stFormat->ulAMask);
        }
        if ( p_stFormat->ulBitCount == 16 )
        {
            ulPacked &= 0xffff;
            if ( bKey && (ulPacked & ~p_stFormat->ulAMask & 0xffff) == ulKey )
            {
                if ( ((M_TexUL(p_ucTexture, C_lTexChromaKey) ^ *p_ulSource) & 0xffffff) != 0 )
                {
                    ulPacked = ((1ul << lGShift) ^ ulPacked) & 0xffff;   /* near miss */
                }
                else
                {
                    ulPacked = ~p_stFormat->ulAMask & ulPacked & 0xffff; /* the key itself */
                    bIsKey = 1;
                }
            }
        }
        p_ulDest[i] = M_Widen(p_stWiden[0], ulPacked) |
                      (M_Widen(p_stWiden[1], ulPacked) << 8) |
                      (M_Widen(p_stWiden[2], ulPacked) << 16) |
                      ((bIsKey ? 0ul : M_Widen(p_stWiden[3], ulPacked)) << 24);
        p_ulSource++;
    }
}
