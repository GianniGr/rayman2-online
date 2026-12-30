/*
 ----------------------------------------------------------------------------------------
  GLM_Scene.vert : the scene's triangles, from the driver's resident elements

  Points, start colours and fog as the original's draw computes them (GliVKvf.dll/shaders/
  GLI_HwElement.vert).
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
#include "GLM_Place.glsl"
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_UV;
layout(location = 3) in uint a_Point;
layout(location = 4) in vec3 a_EndPosition;     /* a morph's end element, else the same one */
layout(location = 5) in vec3 a_EndNormal;
layout(location = 6) in uint a_Draw;            /* blended: its GLM_tdstDraw, else the instance's */
layout(constant_id = 1) const bool C_bBlended = false;  /* sorted on the CPU: the position is in camera space */
layout(set = 0, binding = 1, std430) readonly buffer GLM_tdstColors
{
    uint a_ulColor[];       /* a point: 4 signed 16 bit values, 1/256 units */
} c;
invariant gl_Position;      /* GLM_Shade.vert draws the same depth again */
layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out float v_Fog;
layout(location = 3) flat out uvec4 v_Draw;     /* flags, texture, the fog's colour and least value, its lights to sum per pixel: the first << 16 | how many */
layout(location = 4) out vec3 v_Position;       /* in camera space, for the lights */
layout(location = 5) out vec3 v_Normal;
layout(location = 6) out vec4 v_Beyond;         /* what the point's colour lost to its limits: light makes up for it first */
layout(location = 7) flat out vec4 v_LightMul;  /* what light is taken times */
layout(location = 8) noperspective out vec2 v_OnScreen;     /* 0 to 1 */
layout(location = 9) flat out float v_Scale;    /* of the object, for a light that paints */

void main()
{
    uint ulDraw = C_bBlended ? a_Draw : uint(gl_InstanceIndex);
    GLM_tdstDraw d = f.a_stDraw[ulDraw];
    vec4 stPosition = vec4(a_Position, 1.0);
    vec3 stNormal = a_Normal;

    if ( (d.ulFlags & C_ulMorph) != 0u )
    {
        stPosition.xyz = mix(a_Position, a_EndPosition, d.xMorphRatio);
        stNormal = normalize(mix(a_Normal, a_EndNormal, d.xMorphRatio));
    }
    mat3 stTurn = transpose(mat3(d.a3_v_Camera[0].xyz, d.a3_v_Camera[1].xyz, d.a3_v_Camera[2].xyz));
    vec3 cam = C_bBlended ? a_Position : GLM_fn_vToCamera(d, stPosition);
    vec3 stLit = cam;       /* the wave comes after the lights */
    if ( (d.ulFlags & C_ulWave) != 0u )
        cam = GLM_fn_vWave(cam);
    gl_Position = GLM_fn_vToScreen(cam, d.xDepthOffset);

    vec4 stStart = vec4(0.0);
    if ( (d.ulFlags & C_ulStartColors) != 0u )
    {
        uint ulWord = d.ulFirstColor + 2u * a_Point;
        ivec2 a2_l = ivec2(c.a_ulColor[ulWord], c.a_ulColor[ulWord + 1u]);

        stStart = vec4(bitfieldExtract(a2_l.x, 0, 16), a2_l.x >> 16, bitfieldExtract(a2_l.y, 0, 16), a2_l.y >> 16) * 0.00390625;
    }
    v_Normal = stTurn * stNormal;
    vec4 stSide = vec4(v_Normal * inversesqrt(max(dot(v_Normal, v_Normal), 1e-12)), 1.0);
    stStart.rgb += max(vec3(dot(d.a3_v_Bounce[0], stSide), dot(d.a3_v_Bounce[1], stSide), dot(d.a3_v_Bounce[2], stSide)), 0.0);
    /* the original's packed bytes: half is 255; the fragment shader adds the lights */
    stStart = (stStart * d.v_ColorsMul + d.v_ColorsAdd) * 512.0;
    v_Color = clamp(round(stStart), 0.0, 255.0) / 255.0;
    v_Beyond = (stStart - clamp(stStart, 0.0, 255.0)) / 255.0;
    v_LightMul = d.v_ColorsMul * (512.0 / 255.0);
    if ( (d.ulFlags & C_ulSoft) != 0u )
        v_LightMul.x = d.xMorphRatio;       /* no light is summed on a sprite */
    v_OnScreen = gl_Position.xy / gl_Position.w * 0.5 + 0.5;
    v_Position = stLit;

    if ( (d.ulFlags & C_ulChrome) != 0u )
        v_UV = vec2(dot(d.a3_v_Camera[0].xyz, stNormal) + 1.0, 1.0 - dot(d.a3_v_Camera[1].xyz, stNormal)) * 0.5;
    else
        v_UV = a_UV;
    v_UV = (v_UV + d.v_UV.xy) * d.v_UV.zw;

    vec2 stFog = GLM_fn_vPixelFog(d, cam.z);
    v_Fog = stFog.x;
    v_Draw = uvec4(d.ulFlags, d.ulTexture, (d.ulFogColor & 0xFFFFFFu) | uint(stFog.y * 255.0 + 0.5) << 24, d.ulNbLights != 0u ? d.ulFirstLight << 16 | d.ulNbLights : 0u);
    vec3 stLength2 = d.a3_v_Camera[0].xyz * d.a3_v_Camera[0].xyz + d.a3_v_Camera[1].xyz * d.a3_v_Camera[1].xyz + d.a3_v_Camera[2].xyz * d.a3_v_Camera[2].xyz;
    v_Scale = sqrt(max(stLength2.x, max(stLength2.y, stLength2.z)));
}
