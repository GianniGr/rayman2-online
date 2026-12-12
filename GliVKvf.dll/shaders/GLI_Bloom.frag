/*
 ----------------------------------------------------------------------------------------
  GLI_Bloom.frag : fragment shader of the Vulkan driver's bloom (vk_draw.c), drawn into an
  image of half the picture's size: what the frame drew above C_xBloomStart, the 2 x 2 texels
  of the floating-point target a texel covers averaged. Each texel keeps its hue: its
  colour scaled by the share of its brightest channel above the start. The tone map pass adds
  it back blurred (GLI_ToneMap.frag, GLI_BLOOM).
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(set = 0, binding = 0) uniform sampler2D u_Texture;
layout(location = 0) out vec4 o_Color;

const float C_xBloomStart = 0.9;

vec3 fn_vBright(ivec2 stTexel, ivec2 stLast)
{
    vec3 c = max(texelFetch(u_Texture, min(stTexel, stLast), 0).rgb, vec3(0.0));
    float xPeak = max(c.r, max(c.g, c.b));

    return (xPeak > C_xBloomStart) ? c * ((xPeak - C_xBloomStart) / xPeak) : vec3(0.0);
}

void main()
{
    ivec2 stLast = textureSize(u_Texture, 0) - 1;
    ivec2 p = ivec2(gl_FragCoord.xy) * 2;

    o_Color = vec4((fn_vBright(p, stLast) + fn_vBright(p + ivec2(1, 0), stLast)
                    + fn_vBright(p + ivec2(0, 1), stLast) + fn_vBright(p + ivec2(1, 1), stLast)) * 0.25, 1.0);
}
