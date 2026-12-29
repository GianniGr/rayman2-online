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
#include "GLM_Scene.glsl"
layout(constant_id = 0) const bool C_bCutOut = false;
layout(constant_id = 1) const bool C_bBlended = false;
layout(set = 0, binding = 2) uniform sampler u_a_Sampler[4];
layout(set = 0, binding = 3) uniform texture2D u_a_Texture[];
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_Fog;
layout(location = 3) flat in uvec4 v_Draw;
layout(location = 4) in vec3 v_Position;
layout(location = 5) in vec3 v_Normal;
layout(location = 6) in vec4 v_Beyond;
layout(location = 0) out vec4 o_Color;
/* the point's colour and the object's lights, through the element's colour terms. A wall far below black at one
   point is as dark between its points as without lights: only the light is held against what is beyond */
vec4 GLM_fn_vLit(uint ulDraw)
{
    uint  ulFirst = f.a_stDraw[ulDraw].ulFirstLight, ulEnd = ulFirst + f.a_stDraw[ulDraw].ulNbLights;
    vec3  n = v_Normal * inversesqrt(max(dot(v_Normal, v_Normal), 1e-12));     /* an object without normals has 0 */
    vec4  stSum = vec4(0.0);

    for ( uint i = ulFirst ; i < ulEnd ; i++ )
    {
        GLM_tdstLight l = f.a_stLight[f.a_ulObjectLight[i]];
        float xScale = 1.0;

        if ( l.ulKind == C_ulLightPainting )
        {
            vec3 a = f.a_stDraw[ulDraw].a3_v_Camera[0].xyz, b = f.a_stDraw[ulDraw].a3_v_Camera[1].xyz, c = f.a_stDraw[ulDraw].a3_v_Camera[2].xyz;
            vec3 stLength2 = a * a + b * b + c * c;     /* of the object's axes */

            xScale = sqrt(max(stLength2.x, max(stLength2.y, stLength2.z)));
        }
        stSum += GLM_fn_vLight(l, v_Position, n, xScale);
    }
    stSum *= f.a_stDraw[ulDraw].v_ColorsMul * (512.0 / 255.0);
    stSum = mix(max(stSum + v_Beyond, min(stSum, 0.0)), min(stSum + v_Beyond, max(stSum, 0.0)), greaterThan(v_Beyond, vec4(0.0)));
    return clamp(v_Color + stSum, 0.0, 1.0);
}

void main()
{
    vec4 stColor = v_Draw.w != 0u ? GLM_fn_vLit(v_Draw.w - 1u) : v_Color;

    if ( (v_Draw.x & C_ulTexture) != 0u )
    {
        vec4 t = texture(sampler2D(u_a_Texture[nonuniformEXT(v_Draw.y)],
                                   u_a_Sampler[nonuniformEXT((v_Draw.x >> C_ulSampler) & 3u)]), v_UV);

        if ( C_bCutOut || C_bBlended )
        {
            if ( (v_Draw.x & C_ulColourKey) != 0u && t.a < 0.5 / 255.0 )
                discard;
            if ( (v_Draw.x & C_ulAlphaFormat) == 0u )
                t.a = 1.0;
            if ( (C_bCutOut || (v_Draw.x & C_ulSolid) != 0u) && (v_Draw.x & C_ulAlphaTest) != 0u && t.a * stColor.a < 192.0 / 255.0 )
                discard;
        }
        stColor.rgb = C_bBlended && (v_Draw.x & C_ulAdditive) != 0u ? t.rgb : stColor.rgb * t.rgb;
        stColor.a *= t.a;
    }
    if ( (v_Draw.x & C_ulFog) != 0u )
        stColor.rgb = mix(unpackUnorm4x8(v_Draw.z).rgb, stColor.rgb, v_Fog);
    if ( C_bBlended && (v_Draw.x & C_ulSolid) == 0u )
        o_Color = vec4(stColor.rgb * stColor.a, (v_Draw.x & C_ulAdditive) != 0u ? 0.0 : stColor.a);
    else
        o_Color = vec4(stColor.rgb, 1.0);
}
