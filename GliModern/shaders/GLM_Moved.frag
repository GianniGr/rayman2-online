/*
 ----------------------------------------------------------------------------------------
  GLM_Moved.frag : the pixels an object moved since the last picture
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
#include "GLM_Motion.glsl"
layout(location = 0) in vec3 v_Last;
layout(location = 0) out vec2 o_Motion;

void main()
{
    o_Motion = gl_FragCoord.xy - GLM_fn_vLastPixel(v_Last);
}
