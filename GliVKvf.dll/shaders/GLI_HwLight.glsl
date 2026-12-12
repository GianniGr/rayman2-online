/*
 ----------------------------------------------------------------------------------------
  GLI_HwLight.glsl : the resident elements' per-draw data and the PC light pipeline's
  lighting, shared by their vertex shader (GLI_HwElement.vert, per point) and fragment
  shader (GLI_HwElement.frag, per pixel). The OpenGL driver compiles it too, before its own
  GLI_HwElement.vert (GliGL3vf.dll/shaders), with GLI_GL defined: GLSL 3.30 has no storage
  buffer, so there the header is a uniform block and the points a texture buffer.
 ----------------------------------------------------------------------------------------
 */
/* a light of the object, the PC light pipeline's terms per object (GLI_tdstHwObjectLight) */
struct GLI_tdstHwLightData
{
    vec4  v_Color;
    vec4  v_Vector;         /* xyz: the parallel light's axis or the light's object space position, w: near^2 */
    vec4  v_CameraOrigin;   /* xyz: camera space position, w: far^2 */
    vec4  v_Factors;        /* x: span, y: the object matrix's largest scale */
    uvec4 v_Kind;           /* x: GLI_C_lHwLight*, y: channels (0 RGBA, 1 alpha, 2 RGB), z: flags (1 unshadowed, 2 a moving light: its rays stop at near; bits 8-15 its number), w: counted pair + 1 */
};
#if defined(GLI_GL)
/* GLSL 3.30: no precise (the products are left to the compiler), no bitfieldExtract (a
   function of another name: a compiler of a later version may know the built-in) */
#define precise
#define bitfieldExtract GLI_fn_lBitfieldExtract
int GLI_fn_lBitfieldExtract(int lValue, int lOffset, int lBits)
{
    return (lValue << (32 - lOffset - lBits)) >> (32 - lBits);
}
layout(std140) uniform GLI_tdstHwDrawData
{
    mat4  m_Object;
    mat4  m_View;
    mat4  m_Projection;
    vec4  v_Params;         /* x: depth offset, y: near plane depth, z: the short rays' length (0: none),
                               w: the rays, 1 shadows + 2 AO + 4 bounce */
    vec4  v_UV;             /* xy: added, zw: scale */
    vec4  v_ColorsMul;      /* the element's colour terms */
    vec4  v_ColorsAdd;
    vec4  v_Texture;        /* the bound texture's mean colour */
    vec4  v_Fog;            /* the fog ramp (GLI_DRV_vComputeFogEffect): offset, slope, end, the far alpha's bits */
    uvec4 v_Flags;          /* x: fog per point, y: alpha per point, z: start colours,
                               w: the CPU's colours hold terms not computed here */
    uvec4 v_Lights;         /* x: count, y: the first light's word after the points' first,
                               z: the points' first word in u_Points, w: a morph's ratio's bits
                               (GLI_DRV_xSendElementMorphTriangles; 0: not a morph) */
} d;
/* per point: packed colour, fog, start colour (4 x 16 bits); then the object's lights. The
   same words also four at a time (u_Points4: the ring as 16-byte texels; the points' first
   word and the lights' are multiples of 4), so that a light takes 5 fetches, not 20 */
uniform usamplerBuffer u_Points;
uniform usamplerBuffer u_Points4;
uint GLI_fn_ulPointWord(uint ulWord)
{
    return texelFetch(u_Points, int(d.v_Lights.z + ulWord)).x;
}
uvec4 GLI_fn_v4PointWords(uint ulWord)
{
    return texelFetch(u_Points4, int((d.v_Lights.z + ulWord) >> 2));
}
#else
layout(set = 1, binding = 0, std430) readonly buffer GLI_tdstHwDrawData
{
    mat4  m_Object;
    mat4  m_View;
    mat4  m_Projection;
    vec4  v_Params;         /* x: depth offset, y: near plane depth, z: the short rays' length (0: none),
                               w: the rays, 1 shadows + 2 AO + 4 bounce */
    vec4  v_UV;             /* xy: added, zw: scale */
    vec4  v_ColorsMul;      /* the element's colour terms */
    vec4  v_ColorsAdd;
    vec4  v_Texture;        /* the bound texture's mean colour */
    vec4  v_Fog;            /* the fog ramp (GLI_DRV_vComputeFogEffect): offset, slope, end, the far alpha's bits */
    uvec4 v_Flags;          /* x: fog per point, y: alpha per point, z: start colours,
                               w: the CPU's colours hold terms not computed here */
    uvec4 v_Lights;         /* x: count, y: the first light's word in a_ulPoint, w: a morph's
                               ratio's bits (GLI_DRV_xSendElementMorphTriangles; 0: not a morph) */
    uint  a_ulPoint[];      /* per point: packed colour, fog, start colour (4 x 16 bits);
                               then the object's lights, GLI_tdstHwLightData each */
} d;
uint GLI_fn_ulPointWord(uint ulWord)
{
    return d.a_ulPoint[ulWord];
}
/* four words from a multiple of 4 */
uvec4 GLI_fn_v4PointWords(uint ulWord)
{
    return uvec4(d.a_ulPoint[ulWord], d.a_ulPoint[ulWord + 1u], d.a_ulPoint[ulWord + 2u], d.a_ulPoint[ulWord + 3u]);
}
#endif /* GLI_GL */
/* the object's light i, after the points */
GLI_tdstHwLightData GLI_fn_stLight(uint i)
{
    uint w = d.v_Lights.y + 20u * i;
    GLI_tdstHwLightData stLight;

    stLight.v_Color = uintBitsToFloat(GLI_fn_v4PointWords(w));
    stLight.v_Vector = uintBitsToFloat(GLI_fn_v4PointWords(w + 4u));
    stLight.v_CameraOrigin = uintBitsToFloat(GLI_fn_v4PointWords(w + 8u));
    stLight.v_Factors = uintBitsToFloat(GLI_fn_v4PointWords(w + 12u));
    stLight.v_Kind = GLI_fn_v4PointWords(w + 16u);
    return stLight;
}
/* a channel of the PC branch's pack: value + 24576 as a float, its low mantissa byte, 0 below
   24576 (bit 22 clear), 255 above 24576 + 255/512 */
uint GLI_fn_ulChannel(float xValue)
{
    uint ulBits = floatBitsToUint(xValue);

    if ( (ulBits & 0x400000u) == 0u )
        return 0u;
    if ( ((ulBits >> 8) & 0xffu) != 0u )
        return 255u;
    return ulBits & 0xffu;
}

/* the start colour of a point: its RLI (4 signed 16-bit values, 1/256 units) or 0 */
vec4 GLI_fn_vStartColor(uint ulPoint)
{
    if ( d.v_Flags.z == 0u )
        return vec4(0.0);
    uvec4 ulWords = GLI_fn_v4PointWords(4u * ulPoint);
    int lRG = int(ulWords.z);
    int lBA = int(ulWords.w);
    return vec4(bitfieldExtract(lRG, 0, 16), bitfieldExtract(lRG, 16, 16),
                bitfieldExtract(lBA, 0, 16), bitfieldExtract(lBA, 16, 16)) * 0.00390625;
}

/* a light's term added to the colour's channels */
vec4 GLI_fn_vChannels(vec4 stColor, vec4 stSum, uint ulChannels)
{
    return vec4(ulChannels != 1u ? stSum.rgb : stColor.rgb, ulChannels != 2u ? stSum.a : stColor.a);
}

/* the normal dotted with a vector, in the CPU's order */
float GLI_fn_xDot(vec3 stA, vec3 stB)
{
    precise float xDot = stA.x * stB.x + stA.y * stB.y + stA.z * stB.z;
    return xDot;
}

#ifdef GLI_HW_SHADOW
/* whether light i reaches the point unhidden (GLI_HwElement.frag, ray queries) */
bool GLI_fn_bLightReaches(uint i, vec3 stPosition);
#endif

/* a light's factor at a point (object space position and normal, camera space position), with
   the formula of the PC light pipeline (GLI/pc_light_pipeline.c); false where it does not light
   the point. Its colour times the factor is added to the point's colour. */
bool GLI_fn_bLightFactor(GLI_tdstHwLightData stData, vec3 stPosition, vec3 stNormal, vec3 stCamera, out float xOut)
{
    uint ulKind = stData.v_Kind.x;
    vec3 stVector = stData.v_Vector.xyz;
    float xNear2 = stData.v_Vector.w;
    float xFar2 = stData.v_CameraOrigin.w;
    float xSpan = stData.v_Factors.x;
    float xMaxScale = stData.v_Factors.y;
    precise float xFactor;
    precise float xDot;

    xOut = 0.0;
    if ( ulKind == 1u )
    {
        /* parallel: subtracted where the normal's product with the axis is negative */
        precise float xProj = stVector.x * stNormal.x;
        xProj = stVector.y * stNormal.y + xProj;
        xProj = stVector.z * stNormal.z + xProj;
        if ( (floatBitsToUint(xProj) & 0x80000000u) == 0u )
            return false;
        xOut = -xProj;
        return true;
    }
    /* spherical: the squared distance, given up as soon as a part reaches far^2 */
    precise vec3 stDiff = ulKind == 2u ? stPosition - stVector : stData.v_CameraOrigin.xyz - stCamera;
    precise float xSum = stDiff.x * stDiff.x;
    if ( !(xSum < xFar2) )
        return false;
    xSum = stDiff.y * stDiff.y + xSum;
    if ( !(xSum < xFar2) )
        return false;
    precise float xRsq = stDiff.z * stDiff.z + xSum;
    if ( ulKind == 4u )
    {
        /* painting: by the distance alone */
        if ( xNear2 <= xRsq )
        {
            if ( xFar2 <= xRsq )
                return false;
            xFactor = (xFar2 - xRsq) * xMaxScale * xSpan;
        }
        else
        {
            xFactor = xRsq == 0.0 ? 1.0 : xMaxScale;
        }
    }
    else if ( ulKind == 2u )
    {
        /* facing points, object space distance */
        if ( !(xRsq < xNear2) && !(xRsq < xFar2) )
            return false;
        xDot = GLI_fn_xDot(stNormal, stDiff);
        if ( !(xDot < 0.0) )
            return false;
        if ( xRsq < xNear2 )
            xFactor = -(inversesqrt(xRsq) * xDot);
        else
            xFactor = (xRsq - xFar2) * inversesqrt(xRsq) * xSpan * xDot;
    }
    else
    {
        /* facing points, camera space distance, the matrix's scale */
        if ( xNear2 <= xRsq )
        {
            if ( !(xRsq < xFar2) )
                return false;
            xDot = GLI_fn_xDot(stNormal, stPosition - stVector);
            if ( !(xDot < 0.0) )
                return false;
            xFactor = (xRsq - xFar2) * inversesqrt(xRsq) * xSpan * xDot;
        }
        else if ( xRsq == 0.0 )
        {
            xFactor = 1.0;
        }
        else
        {
            xDot = GLI_fn_xDot(stNormal, stPosition - stVector);
            if ( !(xDot < 0.0) )
                return false;
            xFactor = -(inversesqrt(xRsq) * xMaxScale * xDot);
        }
    }
    xOut = xFactor;
    return true;
}

#ifdef GLI_HW_POINT_SHADOW
/* the moving lights' own shadow maps (per pixel, where the shadows are not ray traced): the
   distance to the light over its far radius, nearest of what it lights, in a cube about it;
   u_PointShadow world position and far radius (0: no map) */
#if defined(GLI_GL)
uniform samplerCubeShadow u_PointShadowMap0;
uniform samplerCubeShadow u_PointShadowMap1;
uniform vec4 u_PointShadow[2];
#else
/* the cubes, and the lights in the frame's per-draw data, written at the submission (vk_draw.c) */
layout(set = 1, binding = 5) uniform samplerCubeShadow u_PointShadowMap0;
layout(set = 1, binding = 6) uniform samplerCubeShadow u_PointShadowMap1;
layout(set = 1, binding = 7, std430) readonly buffer GLI_tdstHwPointShadow
{
    vec4 a_vLight[2];
} g_stPointShadow;
#define u_PointShadow g_stPointShadow.a_vLight
#endif /* GLI_GL */
const float C_xPointShadowBias = 0.04;      /* world units, and as much again per 100 of distance */

/* the share of a moving light that reaches the point (object space position and normal) */
float GLI_fn_xPointShadow(uint ulFlags, vec3 stPosition, vec3 stNormal)
{
    uint ulLight = (ulFlags >> 8) & 255u;

    if ( (ulFlags & 2u) == 0u || ulLight >= 2u || u_PointShadow[ulLight].w <= 0.0 )
        return 1.0;
    vec3 stWorldNormal = mat3(d.m_Object) * stNormal;
    float xNormal = length(stWorldNormal);
    vec3 stWorld = (d.m_Object * vec4(stPosition, 1.0)).xyz;
    if ( xNormal > 0.0 )
        stWorld += stWorldNormal * (C_xPointShadowBias / xNormal);
    vec3 stDirection = stWorld - u_PointShadow[ulLight].xyz;
    float xDistance = length(stDirection);
    float xRef = (xDistance - C_xPointShadowBias * (1.0 + 0.01 * xDistance)) / u_PointShadow[ulLight].w;
    if ( xRef >= 1.0 )
        return 1.0;
    return ulLight == 0u ? texture(u_PointShadowMap0, vec4(stDirection, xRef))
                         : texture(u_PointShadowMap1, vec4(stDirection, xRef));
}
#endif

/* the light colour at a point (object space position and normal, camera space position) from
   its start colour and the object's lights in their order */
vec4 GLI_fn_vLightColor(vec4 stStart, vec3 stPosition, vec3 stNormal, vec3 stCamera)
{
    vec4 stColor = stStart;

    for ( uint i = 0u ; i < d.v_Lights.x ; i++ )
    {
        GLI_tdstHwLightData stData = GLI_fn_stLight(i);
        float xFactor;

        if ( !GLI_fn_bLightFactor(stData, stPosition, stNormal, stCamera, xFactor) )
            continue;
#ifdef GLI_HW_SHADOW
        /* the painting lights (by the distance alone) light without a direction: unshadowed; the
           fill lights (flag 1) too, their rays still cast to measure the class */
        if ( stData.v_Kind.x != 4u && !GLI_fn_bLightReaches(i, stPosition) )
            continue;
#endif
#ifdef GLI_HW_POINT_SHADOW
        xFactor *= GLI_fn_xPointShadow(stData.v_Kind.z, stPosition, stNormal);
#endif
        precise vec4 stSum = stData.v_Color * xFactor + stColor;
        stColor = GLI_fn_vChannels(stColor, stSum, stData.v_Kind.y);
    }
    return stColor;
}

/* a point's fog byte from its camera space depth, as the driver's GLI_DRV_vComputeFogEffect
   (the fog's alpha: 255 near, the far alpha beyond the end; between, 1 - (z - offset) * slope
   to a byte by the +49152 float, its low mantissa byte, 255 when the next byte is set) */
uint GLI_fn_ulFog(float xZ)
{
    if ( xZ >= d.v_Fog.z )
        return floatBitsToUint(d.v_Fog.w) >> 24;
    if ( xZ <= d.v_Fog.x )
        return 255u;
    /* an offset that is not finite (equal near and far alpha divide by zero in
       GLI_UpdateFogParameters) makes the CPU's ramp an infinity or its default NaN: both have
       no low mantissa bits, so a byte 0; a GPU need not keep infinities through the product */
    if ( (floatBitsToUint(d.v_Fog.x) & 0x7f800000u) == 0x7f800000u )
        return 0u;
    precise float xValue = 1.0 - (xZ - d.v_Fog.x) * d.v_Fog.y + 49152.0;
    uint ulBits = floatBitsToUint(xValue);

    return (ulBits & 0xff00u) != 0u ? 255u : ulBits & 0xffu;
}

/* the packed colour (A, R, G, B from the high byte down) of a point's light colour */
uint GLI_fn_ulPackColor(vec4 stColor)
{
    precise vec4 stBase = d.v_ColorsAdd + 24576.0;
    precise vec4 stValue = stColor * d.v_ColorsMul + stBase;
    uint ulAlpha = GLI_fn_ulChannel(d.v_Flags.y != 0u ? stValue.a : stBase.a);

    return (ulAlpha << 24) | (GLI_fn_ulChannel(stValue.r) << 16) | (GLI_fn_ulChannel(stValue.g) << 8)
           | GLI_fn_ulChannel(stValue.b);
}

