/*
 ----------------------------------------------------------------------------------------
  GLM_Shadow.frag : the holes in an actor's textures let the light through (GLM_Scene.frag's
  tests; the other elements are drawn without a fragment shader)
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#include "GLM_Scene.glsl"
layout(set = 0, binding = 2) uniform sampler u_a_Sampler[4];
layout(set = 0, binding = 3) uniform texture2D u_a_Texture[];
layout(location = 0) in vec2 v_UV;
layout(location = 1) flat in uvec2 v_Draw;     /* flags, texture */

void main()
{
    float xAlpha = texture(sampler2D(u_a_Texture[nonuniformEXT(v_Draw.y)], u_a_Sampler[nonuniformEXT((v_Draw.x >> C_ulSampler) & 3u)]), v_UV).a;

    if ( (v_Draw.x & C_ulColourKey) != 0u && xAlpha < 0.5 / 255.0 )
        discard;
    if ( (v_Draw.x & C_ulAlphaFormat) != 0u && (v_Draw.x & C_ulAlphaTest) != 0u && xAlpha < 192.0 / 255.0 )
        discard;
}
