/*
 ----------------------------------------------------------------------------------------
  GLM_Scene.vert : the scene's triangles, from the driver's resident elements

  Points, start colours and fog as the original's draw computes them (GliVKvf.dll/shaders/
  GLI_HwElement.vert). The depth is near / z
  (1 at the near plane, 0 far away) plus the draw's offset in the engine's 0.25 / z.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#include "GLM_Scene.glsl"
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
layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out float v_Fog;
layout(location = 3) flat out uvec4 v_Draw;     /* flags, texture, the fog's colour, the draw + 1: its lights are summed per pixel, 0: none */
layout(location = 4) out vec3 v_Position;       /* in camera space, for the lights */
layout(location = 5) out vec3 v_Normal;

float GLM_fn_xWave(float xPhase)
{
    uint ulIndex = floatBitsToUint(xPhase) & 0x3fu;
    return f.a16_v_WaveSine[ulIndex >> 2][ulIndex & 3u];
}

/* GLI_vSinusEffetOn3DVertex: each sum rounded in its order, a neighbour drawn by the original's
   arithmetic has the same table index */
vec3 GLM_fn_vWave(vec3 p)
{
    precise float xX = f.v_WaveBase.w + f.v_WaveBase.x;
    precise float xY = p.x + f.v_WaveBase.w;
    precise float xZ = xY;

    xX = xX + p.y;
    xX = xX + p.z;
    xY = xY + f.v_WaveBase.y;
    xY = xY + p.z;
    xZ = xZ + f.v_WaveBase.z;
    xZ = xZ + p.y;
    return p + vec3(GLM_fn_xWave(xX), GLM_fn_xWave(xY), GLM_fn_xWave(xZ)) * f.v_WaveAmplitude.xyz;
}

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
    vec3 cam = C_bBlended ? a_Position
               : vec3(dot(d.a3_v_Camera[0], stPosition), dot(d.a3_v_Camera[1], stPosition), dot(d.a3_v_Camera[2], stPosition));
    vec3 stLit = cam;       /* the wave comes after the lights */
    if ( (d.ulFlags & C_ulWave) != 0u )
        cam = GLM_fn_vWave(cam);
    vec2 stPixel = cam.xy * f.v_Projection.xy + cam.z * f.v_Projection.zw;
    gl_Position = vec4((stPixel + 0.5 * cam.z) / f.v_Screen.xy * 2.0 - cam.z,
                       f.v_Screen.z * (1.0 + 4.0 * d.xDepthOffset * cam.z), cam.z);

    vec4 stStart = vec4(0.0);
    if ( (d.ulFlags & C_ulStartColors) != 0u )
    {
        uint ulWord = d.ulFirstColor + 2u * a_Point;
        ivec2 a2_l = ivec2(c.a_ulColor[ulWord], c.a_ulColor[ulWord + 1u]);

        stStart = vec4(bitfieldExtract(a2_l.x, 0, 16), a2_l.x >> 16, bitfieldExtract(a2_l.y, 0, 16), a2_l.y >> 16) * 0.00390625;
    }
    /* the original's packed bytes: half is 255; with lights the fragment shader makes the colour */
    if ( d.ulNbLights == 0u )
        stStart = clamp(round((stStart * d.v_ColorsMul + d.v_ColorsAdd) * 512.0), 0.0, 255.0) / 255.0;
    v_Color = stStart;
    v_Position = stLit;
    v_Normal = stTurn * stNormal;

    if ( (d.ulFlags & C_ulChrome) != 0u )
        v_UV = vec2(dot(d.a3_v_Camera[0].xyz, stNormal) + 1.0, 1.0 - dot(d.a3_v_Camera[1].xyz, stNormal)) * 0.5;
    else
        v_UV = a_UV;
    v_UV = (v_UV + d.v_UV.xy) * d.v_UV.zw;

    v_Fog = 1.0;
    if ( (d.ulFlags & C_ulFog) != 0u )
    {
        if ( cam.z >= d.v_Fog.z )
            v_Fog = d.v_Fog.w;
        else if ( cam.z > d.v_Fog.x )
            v_Fog = clamp(round((1.0 - (cam.z - d.v_Fog.x) * d.v_Fog.y) * 256.0), 0.0, 255.0) / 255.0;
    }
    v_Draw = uvec4(d.ulFlags, d.ulTexture, d.ulFogColor, d.ulNbLights != 0u ? ulDraw + 1u : 0u);
}
