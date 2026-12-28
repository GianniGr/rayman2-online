/*
 ----------------------------------------------------------------------------------------
  GLM_Picture.frag : the world's finished picture into the driver's target; one colour as
  long as no pass draws the scene
 ----------------------------------------------------------------------------------------
 */
#version 450
layout(location = 0) out vec4 o_Color;
void main()
{
    o_Color = vec4(0.25, 0.35, 0.5, 1.0);
}
