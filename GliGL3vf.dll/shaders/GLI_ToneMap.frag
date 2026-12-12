/*
 ----------------------------------------------------------------------------------------
  GLI_ToneMap.frag : fragment shader of the OpenGL driver's tone map pass (ogl_draw.c): the
  frame drawn into a floating-point target brought back into the window's range by the
  Vulkan driver's curve (GliVKvf.dll/shaders/GLI_ToneMap.glsl, passed before this file).

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
uniform sampler2D u_Texture;
out vec4 o_Color;
void main()
{
    vec3 c = max(texelFetch(u_Texture, ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0));

    o_Color = vec4(GLI_fn_vToneMap(c), 1.0);
}
