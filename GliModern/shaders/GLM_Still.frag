/*
 ----------------------------------------------------------------------------------------
  GLM_Still.frag : the motion of what stands still in the world: from its depth and both cameras.
  Pixels it moved since the last picture. Where nothing is, the sky: as if very far away
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_samplerless_texture_functions : require
#include "GLM_Scene.glsl"
#include "GLM_Motion.glsl"
layout(set = 0, binding = 6) uniform texture2D u_Depth;
layout(location = 0) out vec2 o_Motion;

void main()
{
    float xZ = f.v_Screen.z / max(texelFetch(u_Depth, ivec2(gl_FragCoord.xy), 0).r, f.v_Screen.z * 1e-5);
    vec2  stScreen = (gl_FragCoord.xy - m.v_Viewport.xy) / m.v_Viewport.zw * f.v_Screen.xy - 0.5;
    vec3  cam = vec3((stScreen - f.v_Projection.zw) / f.v_Projection.xy * xZ, xZ);

    o_Motion = gl_FragCoord.xy - GLM_fn_vLastPixel(GLM_fn_vToLast(vec4(cam, 1.0)));
}
