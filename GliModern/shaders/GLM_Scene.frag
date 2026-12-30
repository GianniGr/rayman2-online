/*
 ----------------------------------------------------------------------------------------
  GLM_Scene.frag : the scene's triangles: the object's lights, texture times colour, then the fog
  (GliVKvf.dll/shaders/GLI_TLVertex.frag). Textures with holes have a pipeline of their own,
  the others keep the depth test before the shader. The blended ones give their colour times
  their alpha, and as alpha what is taken from behind: nothing where the texture is added.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "GLM_Scene.glsl"
layout(constant_id = 0) const bool C_bCutOut = false;
layout(constant_id = 1) const bool C_bBlended = false;
layout(constant_id = 2) const bool C_bGlow = false;     /* a glow may reach the object; blended: where its flag is set too */
layout(constant_id = 3) const bool C_bCoverage = false; /* cut out, with anti-aliasing: the alpha is the pixel's part inside the cut */
layout(set = 0, binding = 2) uniform sampler u_a_Sampler[4];
layout(set = 0, binding = 3) uniform texture2D u_a_Texture[];
layout(set = 0, binding = 5) uniform sampler2D u_a_Glow[2];
layout(set = 0, binding = 6) uniform texture2D u_Depth;     /* what is behind the blended ones, near / z */
/* uniforms: from the storage buffer an MX130 takes longer for them, a fifth of the pass where water fills the picture */
layout(set = 0, binding = 7, std140) uniform GLM_tdstLights { GLM_tdstLight a_stLight[1024]; } l;
layout(set = 0, binding = 8, std140) uniform GLM_tdstLists { uvec4 a_v_ObjectLight[2048]; } o;
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_Fog;
layout(location = 3) flat in uvec4 v_Draw;
layout(location = 4) in vec3 v_Position;
layout(location = 5) in vec3 v_Normal;
layout(location = 6) in vec4 v_Beyond;
layout(location = 7) flat in vec4 v_LightMul;
layout(location = 8) noperspective in vec2 v_OnScreen;
layout(location = 9) flat in float v_Scale;
layout(location = 0) out vec4 o_Color;
const float C_xShallow = 0.4;   /* units of water that show it whole */
vec3 g_stShine = vec3(0.0);     /* what the lights shine back, before the texture */

/* a light's reflection to the camera; _stTo: the way to it */
void GLM_fn_vShine(vec3 _stLight, vec3 _stTo, vec3 n)
{
    vec3  stHalf = _stTo - normalize(v_Position);
    float xPower = (v_Draw.x & C_ulMetal) != 0u ? 20.0 : 50.0;

    /* nothing on a side turned away */
    g_stShine += _stLight * pow(max(dot(n, stHalf), 0.0) * inversesqrt(max(dot(stHalf, stHalf), 1e-6)), xPower) * clamp(4.0 * dot(n, _stTo), 0.0, 1.0);
}

/* the light of what glows between two slices of its grid (GLM_Glow.frag): four values read, however many lights */
vec3 GLM_fn_vGlows(vec3 n)
{
    float xSlice = clamp(log2(max(v_Position.z, 1.0)) / C_xGlowStep, 0.0, C_v_GlowTiles.x * C_v_GlowTiles.y - 1.001), xFirst = floor(xSlice);
    vec2  stIn = clamp(v_OnScreen, 0.5 / C_v_GlowTile, 1.0 - 0.5 / C_v_GlowTile);
    vec2  stA = (vec2(mod(xFirst, C_v_GlowTiles.x), floor(xFirst / C_v_GlowTiles.x)) + stIn) / C_v_GlowTiles;
    vec2  stB = (vec2(mod(xFirst + 1.0, C_v_GlowTiles.x), floor((xFirst + 1.0) / C_v_GlowTiles.x)) + stIn) / C_v_GlowTiles;
    vec3  stLight = mix(textureLod(u_a_Glow[0], stA, 0.0).rgb, textureLod(u_a_Glow[0], stB, 0.0).rgb, xSlice - xFirst);

    if ( stLight == vec3(0.0) )
        return stLight;
    vec3  stWay = mix(textureLod(u_a_Glow[1], stA, 0.0).rgb, textureLod(u_a_Glow[1], stB, 0.0).rgb, xSlice - xFirst) * 2.0 - 1.0;

    if ( (v_Draw.x & (C_ulMetal | C_ulWet)) != 0u )
    {
        float xWay = length(stWay);

        /* from many ways at once there is no reflection: its place would be where the camera is */
        GLM_fn_vShine(stLight * (xWay * xWay), -stWay / max(xWay, 1e-3), n);
    }
    /* a side turned away gets a little: what glows is no point */
    return stLight * max(0.5 - 0.5 * dot(n, stWay), 0.0);
}

/* the point's colour and the object's lights, through the element's colour terms. A wall far below black at one
   point is as dark between its points as without lights: only the light is held against what is beyond */
vec4 GLM_fn_vLit()
{
    uint  ulFirst = v_Draw.w >> 16, ulEnd = ulFirst + (v_Draw.w & 0xFFFFu);
    vec3  n = v_Normal * inversesqrt(max(dot(v_Normal, v_Normal), 1e-12));     /* an object without normals has 0 */
    vec4  stSum = vec4(0.0);

    for ( uint i = ulFirst ; i < ulEnd ; i++ )
    {
        GLM_tdstLight stFrom = l.a_stLight[o.a_v_ObjectLight[i >> 2][i & 3u]];

        vec4 stLight = GLM_fn_vLight(stFrom, v_Position, n, v_Scale);

        if ( stLight == vec4(0.0) )
            continue;       /* most lights reach a part of a large surface only */
        stSum += stLight;
        if ( (v_Draw.x & (C_ulMetal | C_ulWet)) != 0u && stFrom.ulKind != C_ulLightPainting )
        {
            vec3 stTo = stFrom.ulKind == C_ulLightParallel ? -stFrom.v_Position : normalize(stFrom.v_Position - v_Position);

            /* without the angle: that is the reflection's */
            GLM_fn_vShine(max(stLight.rgb, 0.0) / max(dot(n, stTo), 0.05), stTo, n);
        }
    }
    if ( C_bGlow && (v_Draw.x & C_ulGlow) != 0u )
        stSum.rgb += GLM_fn_vGlows(n);
    stSum *= v_LightMul;
    stSum = mix(max(stSum + v_Beyond, min(stSum, 0.0)), min(stSum + v_Beyond, max(stSum, 0.0)), greaterThan(v_Beyond, vec4(0.0)));
    return clamp(v_Color + stSum, 0.0, 1.0);
}

/* the part of the pixel where _xAlpha is above _xCut: the way to the cut in pixels */
float GLM_fn_xCovered(float _xAlpha, float _xCut)
{
    return clamp((_xAlpha - _xCut) / max(length(vec2(dFdx(_xAlpha), dFdy(_xAlpha))), 1e-5) + 0.5, 0.0, 1.0);
}

void main()
{
    float xCovered = 1.0;
    vec4 stColor = v_Draw.w != 0u || (C_bGlow && (v_Draw.x & C_ulGlow) != 0u) ? GLM_fn_vLit() : v_Color;

    if ( (v_Draw.x & C_ulTexture) != 0u )
    {
        vec4 t = texture(sampler2D(u_a_Texture[nonuniformEXT(v_Draw.y)],
                                   u_a_Sampler[nonuniformEXT((v_Draw.x >> C_ulSampler) & 3u)]), v_UV);

        if ( C_bCutOut || C_bBlended )
        {
            float xKey = t.a;

            if ( C_bCoverage && (v_Draw.x & C_ulColourKey) != 0u )
                xCovered = GLM_fn_xCovered(xKey, 0.5 / 255.0);
            if ( (v_Draw.x & C_ulColourKey) != 0u && xKey < 0.5 / 255.0 )
                discard;
            if ( (v_Draw.x & C_ulAlphaFormat) == 0u )
                t.a = 1.0;
            if ( C_bCoverage && (v_Draw.x & C_ulAlphaTest) != 0u )
            {
                xCovered = min(xCovered, GLM_fn_xCovered(t.a * stColor.a, 192.0 / 255.0));
                if ( xCovered == 0.0 )
                    discard;
            }
            else if ( (C_bCutOut || (v_Draw.x & C_ulSolid) != 0u) && (v_Draw.x & C_ulAlphaTest) != 0u && t.a * stColor.a < 192.0 / 255.0 )
                discard;
        }
        stColor.rgb = C_bBlended && (v_Draw.x & C_ulAdditive) != 0u ? t.rgb : stColor.rgb * t.rgb;
        stColor.a *= t.a;
        /* metal colours it, on water and stone it keeps the light's colour; the texture's dark parts are rough */
        g_stShine *= (v_Draw.x & C_ulMetal) != 0u ? 2.0 * t.rgb : vec3(0.15 + 0.35 * max(t.r, max(t.g, t.b)));
    }
    if ( (v_Draw.x & C_ulFog) != 0u )
    {
        vec4  stFog = unpackUnorm4x8(v_Draw.z);
        float xFog = clamp(v_Fog, stFog.a, 1.0);

        g_stShine *= xFog;
        stColor.rgb = mix(stFog.rgb, stColor.rgb, xFog);
    }
    if ( C_bBlended && (v_Draw.x & C_ulSolid) == 0u )
        o_Color = vec4(stColor.rgb * stColor.a + g_stShine, (v_Draw.x & C_ulAdditive) != 0u ? 0.0 : stColor.a);
    else
        o_Color = vec4(stColor.rgb + g_stShine, C_bCoverage ? xCovered : 1.0);
    if ( C_bBlended && (v_Draw.x & C_ulSoft) != 0u )
        o_Color *= clamp((f.v_Screen.z / max(texelFetch(u_Depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7) - v_Position.z) * v_LightMul.x, 0.0, 1.0);
    if ( C_bBlended && (v_Draw.x & C_ulWater) != 0u )
    {
        /* how deep it is under this point; not what falls down a wall, not from below */
        float xBehind = f.v_Screen.z / max(texelFetch(u_Depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
        float xDeep = dot(v_Position, f.v_Up.xyz) * (1.0 - xBehind * gl_FragCoord.w);
        vec3  stFace = cross(dFdx(v_Position), dFdy(v_Position));
        float xLevel = abs(dot(stFace, f.v_Up.xyz)) * inversesqrt(max(dot(stFace, stFace), 1e-20));

        if ( dot(v_Position, f.v_Up.xyz) < 0.0 )
            o_Color *= mix(1.0, smoothstep(0.0, C_xShallow, xDeep), smoothstep(0.7, 0.9, xLevel));
    }
}
