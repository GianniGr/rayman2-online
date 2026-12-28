/*
 ----------------------------------------------------------------------------------------
  GLM_Picture.vert : one triangle over the whole target, the finished picture's draw
 ----------------------------------------------------------------------------------------
 */
#version 450
void main()
{
    vec2 stCorner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);

    gl_Position = vec4(stCorner * 2.0 - 1.0, 0.0, 1.0);
}
