/*
 ----------------------------------------------------------------------------------------
  GLM_Shade.vert : the triangles an actor's shadow may reach once more, at the same place on the
  screen as GLM_Scene.vert's
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
#include "GLM_Place.glsl"
layout(location = 0) in vec3 a_Position;
layout(location = 4) in vec3 a_EndPosition;
layout(push_constant) uniform GLM_tdstWhich { GLM_tdstShadow s; } w;
invariant gl_Position;
layout(location = 0) out vec4 v_Tile;       /* in the tile's clip space */
layout(location = 1) out vec4 v_Position;   /* in camera space, w: the way behind the actor, 1: where the shadow ends */
layout(location = 2) out float v_Fog;
layout(location = 3) flat out float v_LeastFog;

void main()
{
    GLM_tdstDraw d = f.a_stDraw[uint(gl_InstanceIndex)];
    vec4 stPosition = vec4(a_Position, 1.0);

    if ( (d.ulFlags & C_ulMorph) != 0u )
        stPosition.xyz = mix(a_Position, a_EndPosition, d.xMorphRatio);
    vec3 cam = GLM_fn_vToCamera(d, stPosition);
    vec4 p = vec4(cam, 1.0);

    v_Tile = vec4(dot(w.s.a4_v_Tile[0], p), dot(w.s.a4_v_Tile[1], p), dot(w.s.a4_v_Tile[2], p), dot(w.s.a4_v_Tile[3], p));
    v_Position = vec4(cam, dot(cam - w.s.v_Center, w.s.v_Way) * w.s.xSlope);
    if ( (d.ulFlags & C_ulWave) != 0u )
        cam = GLM_fn_vWave(cam);
    gl_Position = GLM_fn_vToScreen(cam, d.xDepthOffset);
    vec2 stFog = GLM_fn_vPixelFog(d, cam.z);
    v_Fog = stFog.x;
    v_LeastFog = stFog.y;
}
