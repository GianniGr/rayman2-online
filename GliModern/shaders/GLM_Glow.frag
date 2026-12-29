/*
 ----------------------------------------------------------------------------------------
  GLM_Glow.frag : the light of what glows (GLM_glow.c), once a frame at the points of a grid in
  front of the camera. A slice of it is a tile of the picture, seen from the camera; its slices
  are the farther apart the farther away. The scene's shader reads between the points.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
layout(location = 0) out vec4 o_Color;
layout(location = 1) out vec4 o_Way;    /* the way the light goes, the shorter the more ways there are; half is 0 */

void main()
{
    vec2  stPixel = gl_FragCoord.xy / C_v_GlowTile;
    float xSlice = floor(stPixel.x) + C_v_GlowTiles.x * floor(stPixel.y);
    float xZ = exp2(xSlice * C_xGlowStep), xHalf = 0.5 * xZ * (exp2(C_xGlowStep) - 1.0);
    vec3  p = vec3((fract(stPixel) * f.v_Screen.xy - 0.5 - f.v_Projection.zw) / f.v_Projection.xy, 1.0) * xZ;
    vec3  stSum = vec3(0.0), stWay = vec3(0.0);
    float xSum = 0.0;

    /* nothing in the last one: what lies behind it reads it */
    for ( int i = 0 ; i < 32 && f.a_stGlow[i].xSpan > 0.0 && xSlice < C_v_GlowTiles.x * C_v_GlowTiles.y - 1.0 ; i++ )
    {
        vec3  v = p - f.a_stGlow[i].v_Position;

        /* wider by what lies between two slices, so that none slips through */
        v.z *= f.a_stGlow[i].xReach / (f.a_stGlow[i].xReach + xHalf);
        float xR2 = dot(v, v), xFall = 1.0 - xR2 * f.a_stGlow[i].xSpan;

        if ( xFall > 0.0 )
        {
            vec3  stLight = f.a_stGlow[i].v_Color * (xFall * xFall);
            float xLight = max(stLight.r, max(stLight.g, stLight.b));

            stSum += stLight;
            stWay += v * (xLight * inversesqrt(max(xR2, 1e-6)));
            xSum += xLight;
        }
    }
    o_Color = vec4(stSum, 1.0);
    o_Way = vec4(stWay / max(xSum, 1e-6) * 0.5 + 0.5, 1.0);
}
