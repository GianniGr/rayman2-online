/*
 ----------------------------------------------------------------------------------------
  GLI_ToneMap.frag : fragment shader of the OpenGL driver's tone map pass (ogl_draw.c): the
  frame drawn into a floating-point target brought back into the window's range by the
  Vulkan driver's curve (GliVKvf.dll/shaders/GLI_ToneMap.glsl, passed before this file).
  With the bloom (GLI_BLOOM): first the bloom image's mips added (u_Bloom, GLI_Bloom.frag's).

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
uniform sampler2D u_Texture;
#ifdef GLI_BLOOM
uniform sampler2D u_Bloom;
#endif
out vec4 o_Color;
void main()
{
    vec3 c = max(texelFetch(u_Texture, ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0));
#ifdef GLI_BLOOM
    c += GLI_fn_vBloom(u_Bloom, gl_FragCoord.xy / vec2(textureSize(u_Texture, 0)));
#endif

    o_Color = vec4(GLI_fn_vToneMap(c), 1.0);
}
