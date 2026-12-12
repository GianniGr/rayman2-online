/*
 ----------------------------------------------------------------------------------------
  GLI_HwShadow.vert : vertex shader of the OpenGL driver's shadow map (ogl_draw.c): a drawn
  actor's element (GLI_C_ulHwObjectCastsShadow) through its object matrix and the frame's
  shadow view (u_Shadow, the engine's: SHW/ShwLevel.h), straight down and orthographic, its
  depth from [0, 1] to GL's [-1, 1]. Compiled after GLI_HwLight.glsl (the per-draw data) with
  GLI_GL defined. A morph's point between its start and end elements' (GLI_HwElement.vert).
  The texture coordinates go on for a cut-out caster (GLI_HwShadow.frag). A moving light's
  map (u_Cube): u_Shadow is a face's perspective view, the world position goes on.

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
in vec3 a_Position;
in vec3 a_EndPosition;
in vec2 a_UV;
uniform mat4 u_Shadow;
uniform int u_Cube;
out vec2 v_UV;
out vec3 v_World;
void main()
{
    vec3 stPosition = a_Position;
    if ( d.v_Lights.w != 0u )
    {
        stPosition = (a_EndPosition - a_Position) * uintBitsToFloat(d.v_Lights.w) + a_Position;
    }
    vec4 stWorld = d.m_Object * vec4(stPosition, 1.0);
    vec4 stMap = u_Shadow * stWorld;
    gl_Position = u_Cube != 0 ? stMap : vec4(stMap.xy, stMap.z * 2.0 - 1.0, 1.0);
    v_World = stWorld.xyz;
    v_UV = (a_UV + d.v_UV.xy) * d.v_UV.zw;
}
