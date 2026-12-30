/*
 ----------------------------------------------------------------------------------------
  GLM_Motion.glsl : where a point was in the last picture (GLM_motion.c writes the constants)
 ----------------------------------------------------------------------------------------
 */
layout(push_constant) uniform GLM_tdstMotion
{
    vec4  a3_v_Last[3];     /* to the last picture's camera, by rows: from the object, or from this picture's camera */
    vec4  v_LastProjection; /* as the frame's v_Projection */
    vec4  v_Viewport;       /* in the target: left, top, size */
    float xLastRatio;       /* a morph's */
} m;

/* a point of the last picture's camera, on its target; behind the camera: far outside */
vec2 GLM_fn_vLastPixel(vec3 q)
{
    if ( q.z <= f.v_Screen.z * 0.5 )
        return vec2(-1e4);
    return ((q.xy * m.v_LastProjection.xy) / q.z + m.v_LastProjection.zw + 0.5) / f.v_Screen.xy * m.v_Viewport.zw + m.v_Viewport.xy;
}

vec3 GLM_fn_vToLast(vec4 p)
{
    return vec3(dot(m.a3_v_Last[0], p), dot(m.a3_v_Last[1], p), dot(m.a3_v_Last[2], p));
}
