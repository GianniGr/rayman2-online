/*
 ----------------------------------------------------------------------------------------
  GLI_HwElement.vert : vertex shader of the Vulkan driver's resident elements (the hardware
  branch, vk_hw.c), drawn with the PC branch's states and fragment shader (GLI_TLVertex.frag).

  The object's point through its matrix, the camera's view and its projection to the
  screen's pixels: x, y over w (w the camera space depth z) and the PC branch's 1/z
  (0.25 / z) as z over w, plus the draw's depth offset. The vertex the TLVertex shader would
  get for the PC branch's screen vertex, written without a division by z: with
  k = 1 / (z + offset * w) the depth is 1 / (w * k) = 1/z + offset and the coordinates are
  linear in the camera space point (the near plane clips it as a clip distance). The
  colours are the CPU's, per point of the object: packed colour and fog.

  The lighting of the PC light pipeline (GLI/pc_light_pipeline.c, docs/PLAN.md "V1e1") is
  computed beside them, from the points' start colour (the object's RLI) and the element's
  colour terms, packed as the CPU packs them (GLI_PC_fn_vPackVertexColours*). Built with
  GLI_HW_CHECK, the shader compares the two per point and counts the points that differ by
  more than one level per channel (binding 1, read back by the driver); the picture keeps the
  CPU's colours until the lighting is complete. The lighting itself is in GLI_HwLight.glsl.
  A morph (GLI_DRV_xSendElementMorphTriangles) takes
  its point and normal between the start element's and the end element's (binding 1:
  a_EndPosition, a_EndNormal; the start's own for any other draw) at the draw's ratio, as the
  engine's morph moves the copy's points.
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_UV;
layout(location = 3) in vec4 a_Tangent;
layout(location = 4) in uint a_Point;
layout(location = 5) in vec3 a_EndPosition;
layout(location = 6) in vec3 a_EndNormal;
#extension GL_GOOGLE_include_directive : require
#include "GLI_HwLight.glsl"
#ifdef GLI_HW_CHECK
layout(set = 1, binding = 1, std430) buffer GLI_tdstHwCheck
{
    uint ulPoints;          /* points compared */
    uint ulDiffering;       /* points off by more than one level */
    uint ulMaxDifference;
    uint ulSkipped;         /* points of draws whose CPU colours hold more terms */
    uint ulFogPoints;       /* fog bytes compared */
    uint ulFogDiffering;    /* off by more than one level */
    uint ulFogMaxDifference;
} c;
#endif
layout(push_constant) uniform GLI_tdstPush
{
    vec4  u_FogColor;
    vec2  u_ScreenSize;
    float u_AlphaRef;
    int   u_HasTexture;
    int   u_AlphaFormat;
    int   u_ColorOp;
    int   u_AlphaOp;
    int   u_ColorKey;
    int   u_AlphaTest;
    int   u_Fog;
} pc;
layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out float v_Fog;
out gl_PerVertex
{
    vec4  gl_Position;
    float gl_ClipDistance[1];
};
void main()
{
    vec3 stPosition = a_Position;
    vec3 stNormal = a_Normal;
    if ( d.v_Lights.w != 0u )
    {
        float xRatio = uintBitsToFloat(d.v_Lights.w);

        stPosition = (a_EndPosition - a_Position) * xRatio + a_Position;
        stNormal = normalize(mix(a_Normal, a_EndNormal, xRatio));
    }
    vec4 cam = d.m_View * (d.m_Object * vec4(stPosition, 1.0));
    vec4 clip = d.m_Projection * cam;
    float k = 1.0 / (clip.z + d.v_Params.x * clip.w);
    vec2 xy = (clip.xy + 0.5 * clip.w) / pc.u_ScreenSize * 2.0 - clip.w;
    gl_Position = vec4(xy * k, 1.0, clip.w * k);
    gl_ClipDistance[0] = cam.z - d.v_Params.y;
    uint ulColor = d.a_ulPoint[4u * a_Point];
    uint ulFog = d.a_ulPoint[4u * a_Point + 1u] >> 24;
#ifdef GLI_HW_CHECK
    if ( d.v_Flags.w == 0u )
    {
        uvec4 a4_ulMine = (uvec4(GLI_fn_ulPackColor(GLI_fn_vLightColor(GLI_fn_vStartColor(a_Point), stPosition, stNormal,
                                                                       cam.xyz))) >> uvec4(0, 8, 16, 24)) & 0xffu;
        uvec4 a4_ulCPU = (uvec4(ulColor) >> uvec4(0, 8, 16, 24)) & 0xffu;
        uvec4 a4_ulDiff = uvec4(abs(ivec4(a4_ulMine) - ivec4(a4_ulCPU)));
        uint ulDiff = max(max(a4_ulDiff.x, a4_ulDiff.y), max(a4_ulDiff.z, a4_ulDiff.w));

        atomicAdd(c.ulPoints, 1u);
        if ( ulDiff > 1u )
            atomicAdd(c.ulDiffering, 1u);
        atomicMax(c.ulMaxDifference, ulDiff);
    }
    else
    {
        atomicAdd(c.ulSkipped, 1u);
    }
    if ( d.v_Flags.x != 0u )
    {
        uint ulDiff = uint(abs(int(GLI_fn_ulFog(cam.z)) - int(d.a_ulPoint[4u * a_Point + 1u] >> 24)));

        atomicAdd(c.ulFogPoints, 1u);
        if ( ulDiff > 1u )
            atomicAdd(c.ulFogDiffering, 1u);
        atomicMax(c.ulFogMaxDifference, ulDiff);
    }
#endif
    /* a draw whose lights the shader computes takes its own colour and fog (the CPU's equal them,
       the check build shows); a draw marked lit on the CPU keeps the CPU's */
    if ( d.v_Flags.w == 0u )
    {
        ulColor = GLI_fn_ulPackColor(GLI_fn_vLightColor(GLI_fn_vStartColor(a_Point), stPosition, stNormal, cam.xyz));
        ulFog = GLI_fn_ulFog(cam.z);
    }
    v_Color = unpackUnorm4x8(ulColor).zyxw;
    v_UV = (a_UV + d.v_UV.xy) * d.v_UV.zw;
    v_Fog = d.v_Flags.x != 0u ? float(ulFog) / 255.0 : 1.0;
}
