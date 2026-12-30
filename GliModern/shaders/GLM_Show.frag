/*
 ----------------------------------------------------------------------------------------
  GLM_Show.frag : the motion as a picture, for tests (R2_MOTION, GLM_motion.c): 1 its direction and
  length, 2 what the last picture, moved by it, has wrong against this one, 3 the same not moved
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_EXT_samplerless_texture_functions : require
layout(set = 0, binding = 0) uniform texture2D u_Scene;
layout(set = 1, binding = 0) uniform texture2D u_Motion;
layout(set = 2, binding = 0) uniform texture2D u_Last;
layout(set = 2, binding = 1) uniform sampler u_Linear;
layout(push_constant) uniform GLM_tdstOver
{
    vec2  v_Pixel;          /* 1 / the size drawn into */
    float xWhich;
    float xUnused;
} p;
layout(location = 0) out vec4 o_Color;

void main()
{
    ivec2 a2_l = ivec2(gl_FragCoord.xy);
    vec2  stMotion = texelFetch(u_Motion, a2_l, 0).xy;

    if ( p.xWhich < 1.5 )
    {
        o_Color = vec4(clamp(0.5 + stMotion / 32.0, 0.0, 1.0), 0.5, 1.0);
        return;
    }
    vec2 stFrom = (gl_FragCoord.xy - (p.xWhich < 2.5 ? stMotion : vec2(0.0))) * p.v_Pixel;
    vec3 stWrong = abs(texelFetch(u_Scene, a2_l, 0).rgb - textureLod(sampler2D(u_Last, u_Linear), stFrom, 0.0).rgb);

    /* what was outside the last picture cannot be compared */
    o_Color = vec4(any(notEqual(clamp(stFrom, 0.0, 1.0), stFrom)) ? vec3(0.0) : stWrong, 1.0);
}
