/*
 ----------------------------------------------------------------------------------------
  GLM_Shadow.vert : an actor's triangles as its light sees them, into its tile of the shadow map
  (GLM_shadow.c). No wave effect: it moves the picture's points only.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
layout(location = 0) in vec3 a_Position;
layout(location = 4) in vec3 a_EndPosition;     /* a morph's end element, else the same one */
layout(push_constant) uniform GLM_tdstTile
{
    vec4 a4_v_Tile[4];      /* camera space to the tile's clip space, by rows */
} t;

void main()
{
    uint ulDraw = uint(gl_InstanceIndex);
    vec4 stPosition = vec4(a_Position, 1.0);

    if ( (f.a_stDraw[ulDraw].ulFlags & C_ulMorph) != 0u )
        stPosition.xyz = mix(a_Position, a_EndPosition, f.a_stDraw[ulDraw].xMorphRatio);
    vec4 stCamera = vec4(dot(f.a_stDraw[ulDraw].a3_v_Camera[0], stPosition), dot(f.a_stDraw[ulDraw].a3_v_Camera[1], stPosition),
                         dot(f.a_stDraw[ulDraw].a3_v_Camera[2], stPosition), 1.0);
    gl_Position = vec4(dot(t.a4_v_Tile[0], stCamera), dot(t.a4_v_Tile[1], stCamera), dot(t.a4_v_Tile[2], stCamera), dot(t.a4_v_Tile[3], stCamera));
}
