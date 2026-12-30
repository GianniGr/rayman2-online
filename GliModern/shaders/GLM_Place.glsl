/*
 ----------------------------------------------------------------------------------------
  GLM_Place.glsl : where a point of the scene is, for GLM_Scene.vert and GLM_Shade.vert: both
  have to come to the same depth, bit by bit (their gl_Position is invariant)
 ----------------------------------------------------------------------------------------
 */
float GLM_fn_xWave(float xPhase)
{
    uint ulIndex = floatBitsToUint(xPhase) & 0x3fu;
    return f.a16_v_WaveSine[ulIndex >> 2][ulIndex & 3u];
}

/* GLI_vSinusEffetOn3DVertex: each sum rounded in its order, a neighbour drawn by the original's
   arithmetic has the same table index */
vec3 GLM_fn_vWave(vec3 p)
{
    precise float xX = f.v_WaveBase.w + f.v_WaveBase.x;
    precise float xY = p.x + f.v_WaveBase.w;
    precise float xZ = xY;

    xX = xX + p.y;
    xX = xX + p.z;
    xY = xY + f.v_WaveBase.y;
    xY = xY + p.z;
    xZ = xZ + f.v_WaveBase.z;
    xZ = xZ + p.y;
    return p + vec3(GLM_fn_xWave(xX), GLM_fn_xWave(xY), GLM_fn_xWave(xZ)) * f.v_WaveAmplitude.xyz;
}

/* object to camera */
vec3 GLM_fn_vToCamera(GLM_tdstDraw d, vec4 p)
{
    return vec3(dot(d.a3_v_Camera[0], p), dot(d.a3_v_Camera[1], p), dot(d.a3_v_Camera[2], p));
}

/* the depth is near / z (1 at the near plane, 0 far away) plus the draw's offset in the engine's 0.25 / z */
vec4 GLM_fn_vToScreen(vec3 cam, float xDepthOffset)
{
    vec2 stPixel = cam.xy * f.v_Projection.xy + cam.z * f.v_Projection.zw;

    return vec4((stPixel + 0.5 * cam.z) / f.v_Screen.xy * 2.0 - cam.z, f.v_Screen.z * (1.0 + 4.0 * xDepthOffset * cam.z), cam.z);
}

/* what is left of the colour in the fog */
float GLM_fn_xFog(GLM_tdstDraw d, float xZ)
{
    if ( (d.ulFlags & C_ulFog) == 0u )
        return 1.0;
    if ( xZ >= d.v_Fog.z )
        return d.v_Fog.w;
    return xZ > d.v_Fog.x ? clamp(round((1.0 - (xZ - d.v_Fog.x) * d.v_Fog.y) * 256.0), 0.0, 255.0) / 255.0 : 1.0;
}

/* for a shader that limits it at each pixel, to y and 1: up to there it changes evenly along the depth, so it is exact between the points */
vec2 GLM_fn_vPixelFog(GLM_tdstDraw d, float xZ)
{
    if ( (d.ulFlags & (C_ulFog | C_ulPixelFog)) != (C_ulFog | C_ulPixelFog) )
        return vec2(GLM_fn_xFog(d, xZ), 0.0);
    return vec2(1.0 - (xZ - d.v_Fog.x) * d.v_Fog.y, d.v_Fog.w);
}
