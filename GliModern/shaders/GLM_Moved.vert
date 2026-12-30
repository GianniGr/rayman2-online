/*
 ----------------------------------------------------------------------------------------
  GLM_Moved.vert : the triangles of an object that moved by itself once more, at the same place on
  the screen as GLM_Scene.vert's, with where each point was in the last picture
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
#include "GLM_Place.glsl"
#include "GLM_Motion.glsl"
layout(location = 0) in vec3 a_Position;
layout(location = 4) in vec3 a_EndPosition;
invariant gl_Position;
layout(location = 0) out vec3 v_Last;       /* in the last picture's camera */

void main()
{
    GLM_tdstDraw d = f.a_stDraw[uint(gl_InstanceIndex)];
    vec4 stPosition = vec4(a_Position, 1.0);

    if ( (d.ulFlags & C_ulMorph) != 0u )
        stPosition.xyz = mix(a_Position, a_EndPosition, d.xMorphRatio);
    vec3 cam = GLM_fn_vToCamera(d, stPosition);
    vec3 stStill = cam;
    if ( (d.ulFlags & C_ulWave) != 0u )
        cam = GLM_fn_vWave(cam);
    gl_Position = GLM_fn_vToScreen(cam, d.xDepthOffset);
    /* the wave's own motion is left out: it was the same then */
    v_Last = GLM_fn_vToLast(vec4((d.ulFlags & C_ulMorph) != 0u ? mix(a_Position, a_EndPosition, m.xLastRatio) : a_Position, 1.0)) + cam - stStill;
}
