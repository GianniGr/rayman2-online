/*
 ----------------------------------------------------------------------------------------
  GLM_Image.frag : an image as large as the target, pixel by pixel.
 ----------------------------------------------------------------------------------------
 */
#version 450
#extension GL_EXT_samplerless_texture_functions : require
layout(set = 0, binding = 0) uniform texture2D u_Image;
layout(location = 0) out vec4 o_Color;
void main()
{
    o_Color = vec4(texelFetch(u_Image, ivec2(gl_FragCoord.xy), 0).rgb, 1.0);
}
