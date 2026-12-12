/*
 ----------------------------------------------------------------------------------------
  GLI_ToneMap.frag : fragment shader of the Vulkan driver's tone map pass. The frame drawn
  into a floating-point target keeps what additive blending adds above white; this pass
  brings it back into the window's range.

  The curve keeps the picture as drawn while its brightest channel stays below 0.8, then
  rolls the brightest channel off towards 1 (1 - d^2 / (peak + d - 0.8), d = 0.2), scaling
  the other channels with it so the hue is kept, and turns highlights far above white
  towards white (the neutral tone map's shoulder, without its toe: dark colours stay).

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

const float C_xStart = 0.8;
const float C_xDesaturation = 0.15;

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
    float xPeak = max(c.r, max(c.g, c.b));

    if (xPeak > C_xStart)
    {
        const float d = 1.0 - C_xStart;
        float xNewPeak = 1.0 - d * d / (xPeak + d - C_xStart);
        float g = 1.0 - 1.0 / (C_xDesaturation * (xPeak - xNewPeak) + 1.0);

        c = mix(c * (xNewPeak / xPeak), vec3(xNewPeak), g);
    }
    o_Color = vec4(c, 1.0);
}
