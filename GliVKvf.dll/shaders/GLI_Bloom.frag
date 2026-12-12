/*
 ----------------------------------------------------------------------------------------
  GLI_Bloom.frag : fragment shader of the Vulkan driver's bloom (vk_draw.c), drawn into an
  image of half the picture's size: what the frame drew above white (GLI_ToneMap.glsl's
  GLI_fn_vBright), the 2 x 2 texels of the floating-point target a texel covers averaged.
  The tone map pass adds it back blurred (GLI_ToneMap.frag, GLI_BLOOM).
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(set = 0, binding = 0) uniform sampler2D u_Texture;
layout(location = 0) out vec4 o_Color;
#include "GLI_ToneMap.glsl"

vec3 fn_vBright(ivec2 stTexel, ivec2 stLast)
{
    return GLI_fn_vBright(texelFetch(u_Texture, min(stTexel, stLast), 0).rgb);
}

void main()
{
    ivec2 stLast = textureSize(u_Texture, 0) - 1;
    ivec2 p = ivec2(gl_FragCoord.xy) * 2;

    o_Color = vec4((fn_vBright(p, stLast) + fn_vBright(p + ivec2(1, 0), stLast)
                    + fn_vBright(p + ivec2(0, 1), stLast) + fn_vBright(p + ivec2(1, 1), stLast)) * 0.25, 1.0);
}
