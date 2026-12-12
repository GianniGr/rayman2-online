/*
 ----------------------------------------------------------------------------------------
  GLI_ToneMap.frag : fragment shader of the Vulkan driver's tone map pass. The frame drawn
  into a floating-point target keeps what additive blending adds above white; this pass
  brings it back into the window's range (the curve: GLI_ToneMap.glsl).

  With the bloom (GLI_BLOOM): first what the frame drew above white, blurred, is added
  (u_Bloom: GLI_Bloom.frag's image and its mips, each mip twice as wide a blur, summed).
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(set = 0, binding = 0) uniform sampler2D u_Texture;
layout(location = 0) out vec4 o_Color;
#ifdef GLI_BLOOM
layout(set = 1, binding = 0) uniform sampler2D u_Bloom;
const int C_lNbBloomLevels = 6;             /* vk_draw.c's */
const float C_xBloomStrength = 0.35;        /* per mip */
#endif
#include "GLI_ToneMap.glsl"

void main()
{
    vec3 c = max(texelFetch(u_Texture, ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0));
#ifdef GLI_BLOOM
    vec2 stUV = gl_FragCoord.xy / vec2(textureSize(u_Texture, 0));

    for ( int i = 0 ; i < C_lNbBloomLevels ; i++ )
    {
        c += textureLod(u_Bloom, stUV, float(i)).rgb * C_xBloomStrength;
    }
#endif
    o_Color = vec4(GLI_fn_vToneMap(c), 1.0);
}
