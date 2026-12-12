/*
 ----------------------------------------------------------------------------------------
  GLI_ToneMap.vert : vertex shader of the OpenGL driver's tone map pass (ogl_draw.c): one
  triangle over the whole picture, from the vertex index (no vertex buffer).

  No #version line: the driver passes its own first (ogl_draw.c).
 ----------------------------------------------------------------------------------------
 */
void main()
{
    vec2 xy = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));

    gl_Position = vec4(xy * 2.0 - 1.0, 0.0, 1.0);
}
