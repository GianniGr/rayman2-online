/*
 ----------------------------------------------------------------------------------------
  GLI_ToneMap.glsl : the tone map's curve, shared by the Vulkan driver's pass
  (GLI_ToneMap.frag) and the OpenGL driver's (GliGL3vf.dll/shaders/GLI_ToneMap.frag). No
  #version line: each includes it after its own.

  The curve keeps the picture as drawn while its brightest channel stays below 0.8, then
  rolls the brightest channel off towards 1 (1 - d^2 / (peak + d - 0.8), d = 0.2), scaling
  the other channels with it so the hue is kept, and turns highlights far above white
  towards white (the neutral tone map's shoulder, without its toe: dark colours stay).
 ----------------------------------------------------------------------------------------
 */
const float C_xToneMapStart = 0.8;
const float C_xToneMapDesaturation = 0.15;

vec3 GLI_fn_vToneMap(vec3 c)
{
    float xPeak = max(c.r, max(c.g, c.b));

    if (xPeak > C_xToneMapStart)
    {
        const float d = 1.0 - C_xToneMapStart;
        float xNewPeak = 1.0 - d * d / (xPeak + d - C_xToneMapStart);
        float g = 1.0 - 1.0 / (C_xToneMapDesaturation * (xPeak - xNewPeak) + 1.0);

        c = mix(c * (xNewPeak / xPeak), vec3(xNewPeak), g);
    }
    return c;
}
