/*
 ----------------------------------------------------------------------------------------
  GLM_Scene.frag : the scene's triangles: texture times colour, then the fog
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
layout(location = 3) flat in uvec3 v_Draw;
layout(location = 0) out vec4 o_Color;
void main()
{
    vec4 stColor = v_Color;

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
