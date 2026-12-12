/*
 ----------------------------------------------------------------------------------------
  GLI_HwShadow.frag : fragment shader of the Vulkan driver's shadow map (vk_draw.c), as the
  OpenGL driver's (GliGL3vf.dll/shaders): the depth only. A cut-out caster (alpha test or
  colour key, its texture with alpha) casts the texels the element shader keeps: those whose
  alpha reaches u_AlphaRef (below 0: every texel). A moving light's cube face
  (GLI_HW_POINT_MAP): the distance to the light over its far radius, nothing within its near
  radius (u_PointNear: the light's own actor does not shadow its light).
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(location = 0) in vec2 v_UV;
#ifdef GLI_HW_POINT_MAP
layout(location = 1) in vec3 v_World;
#endif
layout(set = 0, binding = 0) uniform sampler2D u_Texture;
layout(push_constant) uniform GLI_tdstShadowPush
{
    layout(offset = 64) float u_AlphaRef;
#ifdef GLI_HW_POINT_MAP
    layout(offset = 80) vec4 u_PointLight;     /* world position, far radius */
    layout(offset = 96) float u_PointNear;
#endif
} p;
void main()
{
    if ( p.u_AlphaRef >= 0.0 && texture(u_Texture, v_UV).a < p.u_AlphaRef )
    {
        discard;
    }
#ifdef GLI_HW_POINT_MAP
    float xDistance = length(v_World - p.u_PointLight.xyz);

    if ( xDistance < p.u_PointNear )
    {
        discard;
    }
    gl_FragDepth = xDistance / p.u_PointLight.w;
#endif
}
