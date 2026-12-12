/*
 ----------------------------------------------------------------------------------------
  GLI_HwShadow.frag : fragment shader of the OpenGL driver's shadow map (ogl_draw.c): the
  depth only, no colour target. A cut-out caster (alpha test or colour key, its texture with
  alpha) casts its texels kept as the element shader keeps them: those whose alpha reaches
  u_AlphaRef (below 0: every texel). A moving light's map (u_PointLight's far above 0): the
  distance to the light over its far radius, nothing within its near radius (u_PointNear: the
  light's own actor does not shadow its light).

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
in vec2 v_UV;
in vec3 v_World;
uniform sampler2D u_Texture;
uniform float u_AlphaRef;
uniform vec4 u_PointLight;
uniform float u_PointNear;
void main()
{
    if ( u_AlphaRef >= 0.0 && texture(u_Texture, v_UV).a < u_AlphaRef )
    {
        discard;
    }
    if ( u_PointLight.w > 0.0 )
    {
        float xDistance = length(v_World - u_PointLight.xyz);

        if ( xDistance < u_PointNear )
        {
            discard;
        }
        gl_FragDepth = xDistance / u_PointLight.w;
    }
    else
    {
        gl_FragDepth = gl_FragCoord.z;
    }
}
