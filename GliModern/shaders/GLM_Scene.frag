/*
 ----------------------------------------------------------------------------------------
  GLM_Scene.frag : the scene's opaque triangles: texture times colour, then the fog
  (GliVKvf.dll/shaders/GLI_TLVertex.frag). Textures with holes have a pipeline of their own,
  the others keep the depth test before the shader.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#include "GLM_Scene.glsl"
layout(constant_id = 0) const bool C_bCutOut = false;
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

        if ( C_bCutOut )
        {
            if ( (v_Draw.x & C_ulColourKey) != 0u && t.a < 0.5 / 255.0 )
                discard;
            if ( (v_Draw.x & C_ulAlphaFormat) == 0u )
                t.a = 1.0;
            if ( (v_Draw.x & C_ulAlphaTest) != 0u && t.a * stColor.a < 192.0 / 255.0 )
                discard;
        }
        stColor.rgb *= t.rgb;
    }
    if ( (v_Draw.x & C_ulFog) != 0u )
        stColor.rgb = mix(unpackUnorm4x8(v_Draw.z).rgb, stColor.rgb, v_Fog);
    o_Color = vec4(stColor.rgb, 1.0);
}
