/*
 ----------------------------------------------------------------------------------------
  GLI_Bloom.frag : fragment shader of the OpenGL driver's bloom (ogl_draw.c), drawn into an
  image of half the picture's size: what the frame drew above white (GLI_ToneMap.glsl's
  GLI_fn_vBright, passed before this file), the 2 x 2 texels of the floating-point picture a
  texel covers averaged. The tone map pass adds it back blurred (GLI_ToneMap.frag, GLI_BLOOM).

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
uniform sampler2D u_Texture;
out vec4 o_Color;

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
