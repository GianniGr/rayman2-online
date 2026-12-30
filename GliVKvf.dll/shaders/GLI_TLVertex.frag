/*
 ----------------------------------------------------------------------------------------
  GLI_TLVertex.frag : fragment shader of the Vulkan driver for the Direct3D 6 driver's
  pre-transformed vertices (GLI_tdstTLVertex); the OpenGL drivers' shader of that name
  (GliGL3vf.dll/shaders) in Vulkan's form: locations, set and binding, push constants.

  Texture stage 0, alpha test, colour key and fog of the Direct3D 6 device. Without a
  texture the stage gives the diffuse colour whatever its operation, as the Direct3D 6
  driver draws it: the shared files leave SELECTARG1 (texture) set for a texture-less
  draw after an additive texture (hall of doors' level-name window, from a save load).
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_Fog;
layout(set = 0, binding = 0) uniform sampler2D u_Texture;
layout(push_constant) uniform GLI_tdstPush
{
    vec4  u_FogColor;
    vec2  u_ScreenSize;
    float u_AlphaRef;
    int   u_HasTexture;
    int   u_AlphaFormat;
    int   u_ColorOp;
    int   u_AlphaOp;
    int   u_ColorKey;
    int   u_AlphaTest;
    int   u_Fog;
} pc;
layout(location = 0) out vec4 o_Color;
void main()
{
    vec4 t;
    vec4 c = v_Color;
    if (pc.u_HasTexture != 0) {
        t = texture(u_Texture, v_UV);
        if (pc.u_ColorKey != 0 && t.a < 0.5 / 255.0) discard;
        if (pc.u_AlphaFormat == 0) t.a = 1.0;
        if (pc.u_ColorOp == 2) c.rgb = t.rgb;
        else if (pc.u_ColorOp == 4) c.rgb = t.rgb * v_Color.rgb;
        if (pc.u_AlphaOp == 2) c.a = t.a;
        else if (pc.u_AlphaOp == 4) c.a = t.a * v_Color.a;
    }
    if (pc.u_AlphaTest != 0 && c.a < pc.u_AlphaRef) discard;
    if (pc.u_Fog != 0) c.rgb = mix(pc.u_FogColor.rgb, c.rgb, v_Fog);
    o_Color = c;
}
