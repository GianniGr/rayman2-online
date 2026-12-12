/*
 ----------------------------------------------------------------------------------------
  GLI_HwShadow.vert : vertex shader of the Vulkan driver's shadow map (vk_draw.c): a drawn
  actor's element (GLI_C_ulHwObjectCastsShadow) through its object matrix and the frame's
  shadow view (the engine's, SHW/ShwLevel.h, its centre on whole texels), straight down and
  orthographic; its depth [0, 1] is Vulkan's. Depth only: no fragment shader. A morph's point
  between its start and end elements' (GLI_HwElement.vert). The texture coordinates go on for a
  cut-out caster (GLI_HwShadow.frag). A moving light's cube face (GLI_HW_POINT_MAP): its
  perspective (m_Shadow, GL's depth range made Vulkan's), the world position on.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec3 a_Position;
layout(location = 2) in vec2 a_UV;
layout(location = 5) in vec3 a_EndPosition;
layout(location = 0) out vec2 v_UV;
#ifdef GLI_HW_POINT_MAP
layout(location = 1) out vec3 v_World;
#endif
#include "GLI_HwLight.glsl"
layout(push_constant) uniform GLI_tdstShadowPush
{
    mat4 m_Shadow;
} p;
out gl_PerVertex
{
    vec4 gl_Position;
};
void main()
{
    vec3 stPosition = a_Position;
    if ( d.v_Lights.w != 0u )
    {
        stPosition = (a_EndPosition - a_Position) * uintBitsToFloat(d.v_Lights.w) + a_Position;
    }
    vec4 stWorld = d.m_Object * vec4(stPosition, 1.0);
    vec4 stMap = p.m_Shadow * stWorld;
#ifdef GLI_HW_POINT_MAP
    gl_Position = vec4(stMap.xy, (stMap.z + stMap.w) * 0.5, stMap.w);
    v_World = stWorld.xyz;
#else
    gl_Position = vec4(stMap.xy, stMap.z, 1.0);
#endif
    v_UV = (a_UV + d.v_UV.xy) * d.v_UV.zw;
}
