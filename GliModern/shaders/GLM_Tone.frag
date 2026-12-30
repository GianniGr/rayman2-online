/*
 ----------------------------------------------------------------------------------------
  GLM_Tone.frag : the finished scene into the driver's target, pixel by pixel: the bloom added
  in linear light, then what is near or above white bent back under it, each channel alone: below
  C_xStart it stays as it is. So the middle of fire and sparks stays white, as where it is cut;
  with the hue kept instead it became a flat blue or orange.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_EXT_samplerless_texture_functions : require
layout(set = 0, binding = 0) uniform texture2D u_Image;
layout(set = 1, binding = 0) uniform texture2D u_Bloom;
layout(set = 1, binding = 1) uniform sampler u_Linear;
layout(push_constant) uniform GLM_tdstOver
{
    vec2  v_Pixel;          /* 1 / the size drawn into */
    float xBloom;           /* 0: none */
    float xTone;            /* 0: cut at white */
} p;
layout(location = 0) out vec4 o_Color;

const float C_xStart = 0.9;

void main()
{
    vec3  c = texelFetch(u_Image, ivec2(gl_FragCoord.xy), 0).rgb;

    if ( p.xBloom > 0.0 )
        c = sqrt(c * c + textureLod(sampler2D(u_Bloom, u_Linear), gl_FragCoord.xy * p.v_Pixel, 0.0).rgb * p.xBloom);
    if ( p.xTone > 0.0 )
    {
        const float d = 1.0 - C_xStart;

        c = min(c, 1.0 - d * d / max(c + d - C_xStart, d));
    }
    o_Color = vec4(c, 1.0);
}
