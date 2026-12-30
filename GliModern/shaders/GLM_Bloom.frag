/*
 ----------------------------------------------------------------------------------------
  GLM_Bloom.frag : the bloom's steps (GLM_bloom.c), each four reads between pixels. The first
  takes what is brighter than white from the scene, in linear light (the scene's colours are
  the screen's: squared), the next ones halve it, and the last ones widen it again.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_EXT_samplerless_texture_functions : require
layout(constant_id = 0) const int C_lStep = 0;      /* 0: from the scene, 1: halve, 2: widen */
layout(set = 0, binding = 0) uniform texture2D u_Image;
layout(set = 0, binding = 1) uniform sampler u_Linear;
layout(push_constant) uniform GLM_tdstOver
{
    vec2  v_Pixel;          /* 1 / the size drawn into */
    float xShare;
} p;
layout(location = 0) out vec4 o_Color;

const float C_xMost = 4.0;  /* many sparks on one place are no sun */

vec3 GLM_fn_vRead(vec2 _stOffset)
{
    vec3 c = textureLod(sampler2D(u_Image, u_Linear), gl_FragCoord.xy * p.v_Pixel + _stOffset / vec2(textureSize(u_Image, 0)), 0.0).rgb;

    if ( C_lStep == 0 )
    {
        float xPeak = max(c.r, max(c.g, c.b));

        c = xPeak > 1.0 ? c * c * (min(1.0, C_xMost / xPeak) * (xPeak - 1.0) / xPeak) : vec3(0.0);
    }
    return c;
}

void main()
{
    float d = C_lStep == 2 ? 0.5 : 1.0;

    o_Color = vec4((GLM_fn_vRead(vec2(-d, -d)) + GLM_fn_vRead(vec2(d, -d)) + GLM_fn_vRead(vec2(-d, d)) + GLM_fn_vRead(vec2(d, d)))
                   * (0.25 * p.xShare), 1.0);
}
