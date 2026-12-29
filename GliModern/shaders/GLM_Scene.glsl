/*
 ----------------------------------------------------------------------------------------
  GLM_Scene.glsl : what the scene's shaders read (GLM_scene.c writes it once a frame)
 ----------------------------------------------------------------------------------------
 */
#define C_ulStartColors  0x0001u    /* the object has start colours */
#define C_ulFog          0x0002u
#define C_ulChrome       0x0004u    /* texture coordinates from the normal in camera space */
#define C_ulWave         0x0008u    /* the wave effect moves its points */
#define C_ulMorph        0x0010u
#define C_ulSampler      8          /* two bits */
#define C_ulTexture      0x0400u
#define C_ulAlphaFormat  0x0800u    /* the texture's format has alpha */
#define C_ulColourKey    0x1000u
#define C_ulAlphaTest    0x2000u
#define C_ulAdditive     0x4000u    /* blended: the texture's colour is added, not lit */
#define C_ulSolid        0x8000u    /* in the blended list, but nothing of what is behind it shows */

#define C_ulLightParallel   1u
#define C_ulLightSpherical  2u
#define C_ulLightPainting   3u

/* a light, in camera space (GLM_tdstLight) */
struct GLM_tdstLight
{
    vec4  v_Color;          /* 0 in the channels it does not light */
    vec3  v_Position;       /* a parallel one's: its axis */
    float xNear2;
    float xFar2;
    float xSpan;            /* 1 / (far^2 - near^2) */
    uint  ulKind;           /* C_ulLight* */
    uint  ulUnused;
};

/* one element of an object (GLM_tdstDraw) */
struct GLM_tdstDraw
{
    vec4  a3_v_Camera[3];   /* object to camera, by rows */
    vec4  v_UV;             /* xy: added, zw: scale */
    vec4  v_ColorsMul;      /* the element's colour terms */
    vec4  v_ColorsAdd;
    vec4  v_Fog;            /* offset, slope, end, what is left of the colour beyond the end */
    float xDepthOffset;
    float xMorphRatio;
    uint  ulFogColor;       /* R in the low byte */
    uint  ulTexture;        /* in the texture array */
    uint  ulFlags;          /* C_ul* */
    uint  ulFirstColor;     /* of the object's points in the start colours */
    uint  ulFirstLight;     /* in the objects' lists */
    uint  ulNbLights;
};
