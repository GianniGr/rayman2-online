/*
 ----------------------------------------------------------------------------------------
  GLM_Shade.frag : an actor's shadow over what is drawn already, where the triangle is what is
  seen, inside the shadow's part of the screen. Gives what is left of the picture's colour
  (multiplied by the blending). Nearly all pixels leave at the first test: what it needs is
  computed at the corners.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
layout(early_fragment_tests) in;
layout(set = 0, binding = 4) uniform sampler2DShadow u_ShadowMap;
layout(push_constant) uniform GLM_tdstWhich { GLM_tdstShadow s; } w;
layout(location = 0) in vec4 v_Tile;
layout(location = 1) in vec4 v_Position;
layout(location = 2) in float v_Fog;
layout(location = 0) out vec4 o_Color;

void main()
{
    vec3  stX = dFdx(v_Position.xyz), stY = dFdy(v_Position.xyz);

    if ( max(abs(v_Tile.x), abs(v_Tile.y)) >= v_Tile.w || v_Position.w >= 1.0 )
        discard;

    float xDark = 1.0 - textureLod(u_ShadowMap, vec3(w.s.v_Atlas.xy + v_Tile.xy / v_Tile.w * w.s.v_Atlas.zw, min(v_Tile.z / v_Tile.w, 1.0)), 0.0);

    if ( xDark == 0.0 )
        discard;

    /* the side the camera sees has to face the light */
    vec3 n = cross(stX, stY);
    n *= (dot(n, v_Position.xyz) > 0.0 ? -1.0 : 1.0) * inversesqrt(max(dot(n, n), 1e-20));
    xDark *= w.s.xShare * smoothstep(0.05, 0.35, -dot(n, w.s.v_Way)) * (1.0 - max(v_Position.w, 0.0)) * v_Fog;
    o_Color = vec4(vec3(1.0 - xDark), 1.0);
}
