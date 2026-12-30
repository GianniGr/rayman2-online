/*
 ----------------------------------------------------------------------------------------
  GLI_HwElement.vert : vertex shader of the OpenGL driver's resident elements (the hardware
  branch, ogl_hw.c), drawn with the PC branch's states and fragment shader
  (GLI_TLVertex.frag); the Vulkan driver's shader of that name (GliVKvf.dll/shaders) in
  GL's form. The driver compiles it after GLI_HwLight.glsl (the per-draw data and the
  lighting, GliVKvf.dll/shaders) with GLI_GL defined.

  The object's point through its matrix, the camera's view and its projection to the
  screen's pixels, as the Vulkan shader: x, y over w and the PC branch's 1/z plus the draw's
  depth offset as the depth, written without a division by z (k = 1 / (z + offset * w)); the
  near plane clips it as a clip distance. GL's y points up and its depth range is [-1, 1]:
  y is turned over as in GLI_TLVertex.vert, and the depth d = 1 / (w * k) is written as
  z = 2 - w * k (z / w = 2 d - 1). The colours: the lighting of the PC light pipeline from
  the points' start colour (GLI_HwLight.glsl), or the CPU's for a draw lit on the CPU.
  A morph (GLI_DRV_xSendElementMorphTriangles) takes its point and normal between the start element's and the end element's (a_EndPosition,
  a_EndNormal) at the draw's ratio, as the engine's morph moves the copy's points.

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
in vec3 a_Position;
in vec3 a_Normal;
in vec2 a_UV;
in vec4 a_Tangent;
in uint a_Point;
in vec3 a_EndPosition;
in vec3 a_EndNormal;
uniform vec2 u_ScreenSize;
out vec4 v_Color;
out vec2 v_UV;
out float v_Fog;
void main()
{
    vec3 stPosition = a_Position;
    vec3 stNormal = a_Normal;
    if ( d.v_Lights.w != 0u )
    {
        float xRatio = uintBitsToFloat(d.v_Lights.w);

        stPosition = (a_EndPosition - a_Position) * xRatio + a_Position;
        stNormal = normalize(mix(a_Normal, a_EndNormal, xRatio));
    }
    vec4 cam = d.m_View * (d.m_Object * vec4(stPosition, 1.0));
    vec4 clip = d.m_Projection * cam;
    float k = 1.0 / (clip.z + d.v_Params.x * clip.w);
    vec2 xy = vec2((clip.x + 0.5 * clip.w) / u_ScreenSize.x * 2.0 - clip.w,
                   clip.w - (clip.y + 0.5 * clip.w) / u_ScreenSize.y * 2.0);
    gl_Position = vec4(xy * k, 2.0 - clip.w * k, clip.w * k);
    gl_ClipDistance[0] = cam.z - d.v_Params.y;
    uint ulColor = GLI_fn_ulPointWord(4u * a_Point);
    uint ulFog = GLI_fn_ulPointWord(4u * a_Point + 1u) >> 24;
    /* a draw whose lights the shader computes takes its own colour and fog; a draw marked lit
       on the CPU keeps the CPU's */
    if ( d.v_Flags.w == 0u )
    {
        ulColor = GLI_fn_ulPackColor(GLI_fn_vLightColor(GLI_fn_vStartColor(a_Point), stPosition, stNormal, cam.xyz));
        ulFog = GLI_fn_ulFog(cam.z);
    }
    /* the packed colour A, R, G, B from the high byte down, as the TL vertex's (BGRA bytes) */
    v_Color = vec4((uvec4(ulColor) >> uvec4(16u, 8u, 0u, 24u)) & 0xffu) / 255.0;
    v_UV = (a_UV + d.v_UV.xy) * d.v_UV.zw;
    v_Fog = d.v_Flags.x != 0u ? float(ulFog) / 255.0 : 1.0;
}
