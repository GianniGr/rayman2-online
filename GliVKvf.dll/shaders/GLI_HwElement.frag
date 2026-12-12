/*
 ----------------------------------------------------------------------------------------
  GLI_HwElement.frag : fragment shader of the Vulkan driver's resident elements with
  per-pixel lighting (the hardware branch's setting; GLI_HwElement.vert built with
  GLI_HW_PIXEL). A draw whose lights the shader computes is lit at each pixel with the PC
  light pipeline's formula (GLI_HwLight.glsl) from the interpolated position, normal and
  start colour, packed as the CPU packs a point's colour; a draw whose CPU colours hold more
  terms keeps its vertex colour. Texture stage, alpha test, colour key and fog as
  GLI_TLVertex.frag.
  Built with GLI_HW_SHADOW (ray-traced shadows, V4d2): a light term is added only where a
  ray from the pixel towards the light (parallel: against its axis; spherical: to its
  position, painting lights apart) meets nothing of the frame's top-level structure
  (set 1, binding 2: the frame's hardware draws, world space). The ray starts off the face,
  along its normal, so that the face does not hide its own light. Ambient occlusion (VKL4a):
  the lit colour is darkened by the share of short rays about the normal (cosine weighted, a
  fixed pattern per pixel) that meet something, times C_xAmbientStrength. One bounce (VKL4c2):
  the same rays add the light leaving what they meet, from the hit draw's record (its lights at
  the hit, unshadowed, its colour terms and its texture's mean colour).
 ----------------------------------------------------------------------------------------
 */
#version 460
#extension GL_GOOGLE_include_directive : require
#ifdef GLI_HW_SHADOW
#extension GL_EXT_ray_query : require
#endif
#include "GLI_HwLight.glsl"
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_Fog;
layout(location = 3) in vec4 v_Start;
layout(location = 4) in vec3 v_Object;
layout(location = 5) in vec3 v_Normal;
layout(location = 6) in vec3 v_Camera;
#ifdef GLI_HW_SHADOW_MAP
layout(location = 7) in vec3 v_Shadow;
#include "GLI_HwShadow.glsl"
#endif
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
#ifdef GLI_HW_SHADOW
layout(set = 1, binding = 2) uniform accelerationStructureEXT u_Scene;
/* the shadow rays' counts per object and light (vk_draw.c C_ulHwStopsOffset): rays, stopped */
layout(set = 1, binding = 1, std430) buffer GLI_tdstHwStops
{
    uint  a_ulCheck[64];
    uvec2 a_ulStops[];
} s;
/* the same buffer as the frame's records: a ray's hit reads its draw's record at its instance's
   custom index (vk_hw.c C_ulHwRecordUnit) */
layout(set = 1, binding = 1, std430) readonly buffer GLI_tdstHwRecords
{
    vec4  a_stRecord[];
} r;
#define C_lRecordView       4       /* in a record, in vec4: m_View */
#define C_lRecordParams     12      /* v_Params */
#define C_lRecordColorsMul  14      /* v_ColorsMul, v_ColorsAdd, v_Texture */
#define C_lRecordLights     19      /* v_Lights */
#define C_lRecordPoints     20      /* a_ulPoint */
#define C_xShadowOffset     0.02    /* the ray's start off the face, in world units */
#define C_xShadowParallel   1000.0  /* the length of a parallel light's ray */
#define C_lAmbientRays      8       /* the ambient occlusion's rays per pixel */
#define C_xAmbientStrength  0.7     /* the darkening where every ray meets something */
#define C_xBounceStrength   3.0     /* the bounce's light, times the light leaving what the rays meet */
vec3 g_stFace;                      /* the face's world space normal */

/* light i of the record at a ray's hit */
GLI_tdstHwLightData GLI_fn_stHitLight(uint ulRecord, uint i)
{
    uint ulAt = ulRecord + C_lRecordPoints + floatBitsToUint(r.a_stRecord[ulRecord + C_lRecordLights].y) / 4u + 5u * i;
    GLI_tdstHwLightData stLight;

    stLight.v_Color = r.a_stRecord[ulAt];
    stLight.v_Vector = r.a_stRecord[ulAt + 1u];
    stLight.v_CameraOrigin = r.a_stRecord[ulAt + 2u];
    stLight.v_Factors = r.a_stRecord[ulAt + 3u];
    stLight.v_Kind = floatBitsToUint(r.a_stRecord[ulAt + 4u]);
    return stLight;
}

/* the light leaving a ray's hit: the hit draw's lights at the hit (object space, the normal
   facing the ray, unshadowed), through its colour terms, times its texture's mean colour */
vec3 GLI_fn_vHitColor(rayQueryEXT stQuery)
{
    uint ulRecord = uint(rayQueryGetIntersectionInstanceCustomIndexEXT(stQuery, true));
    float xT = rayQueryGetIntersectionTEXT(stQuery, true);
    vec3 stObjectRay = rayQueryGetIntersectionObjectRayDirectionEXT(stQuery, true);
    vec3 stPosition = rayQueryGetIntersectionObjectRayOriginEXT(stQuery, true) + stObjectRay * xT;
    vec3 stWorld = rayQueryGetWorldRayOriginEXT(stQuery) + rayQueryGetWorldRayDirectionEXT(stQuery) * xT;
    mat4 m_View = mat4(r.a_stRecord[ulRecord + C_lRecordView], r.a_stRecord[ulRecord + C_lRecordView + 1u],
                       r.a_stRecord[ulRecord + C_lRecordView + 2u], r.a_stRecord[ulRecord + C_lRecordView + 3u]);
    vec3 stCamera = (m_View * vec4(stWorld, 1.0)).xyz;
    vec3 stNormal = -normalize(stObjectRay);
    uint ulNbLights = floatBitsToUint(r.a_stRecord[ulRecord + C_lRecordLights].x);
    vec4 stColor = vec4(0.0);

    for ( uint i = 0u ; i < ulNbLights ; i++ )
    {
        GLI_tdstHwLightData stData = GLI_fn_stHitLight(ulRecord, i);
        float xFactor;

        if ( GLI_fn_bLightFactor(stData, stPosition, stNormal, stCamera, xFactor) )
            stColor = GLI_fn_vChannels(stColor, stData.v_Color * xFactor + stColor, stData.v_Kind.y);
    }
    stColor = clamp(stColor * r.a_stRecord[ulRecord + C_lRecordColorsMul] + r.a_stRecord[ulRecord + C_lRecordColorsMul + 1u],
                    0.0, 1.0);
    return stColor.rgb * r.a_stRecord[ulRecord + C_lRecordColorsMul + 2u].rgb;
}

/* the short rays about the normal (world space): a, the share that meets nothing within the ray
   length; rgb, the mean light from what they meet (with the bounce) */
vec4 GLI_fn_vAmbientRays(vec3 stWorld, vec3 stNormal, bool bBounce)
{
    vec3 stFace = dot(g_stFace, stNormal) < 0.0 ? -g_stFace : g_stFace;
    vec3 stT = normalize(abs(stNormal.z) < 0.9 ? cross(stNormal, vec3(0.0, 0.0, 1.0)) : cross(stNormal, vec3(1.0, 0.0, 0.0)));
    vec3 stB = cross(stNormal, stT);
    /* a fixed rotation per pixel of a 4 x 4 tile, so that neighbours sample other directions */
    uint ulPixel = (uint(gl_FragCoord.x) & 3u) | ((uint(gl_FragCoord.y) & 3u) << 2);
    float xTurn = float(ulPixel) * 0.3926991;
    float xShift = float((ulPixel * 7u) & 15u) * (1.0 / 16.0);
    int lOpen = 0;
    vec3 stBounce = vec3(0.0);

    for ( int i = 0 ; i < C_lAmbientRays ; i++ )
    {
        /* cosine weighted: the disc's points (a golden angle spiral) lifted onto the hemisphere */
        float xU = (float(i) + xShift) / float(C_lAmbientRays);
        float xR = sqrt(xU);
        float xA = float(i) * 2.3999632 + xTurn;
        vec3 stDirection = stT * (xR * cos(xA)) + stB * (xR * sin(xA)) + stNormal * sqrt(max(0.0, 1.0 - xU));
        rayQueryEXT stQuery;

        rayQueryInitializeEXT(stQuery, u_Scene, gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 0xFFu,
                              stWorld + stFace * C_xShadowOffset, 0.0, stDirection, d.v_Params.z);
        rayQueryProceedEXT(stQuery);
        if ( rayQueryGetIntersectionTypeEXT(stQuery, true) == gl_RayQueryCommittedIntersectionNoneEXT )
        {
            lOpen++;
            continue;
        }
        if ( bBounce )
            stBounce += GLI_fn_vHitColor(stQuery);
        if ( s.a_ulCheck[10] != 0u && ((uint(gl_FragCoord.x) | uint(gl_FragCoord.y)) & 3u) == 0u )
        {
            /* the hit check (R2_VK_HITCHECK): the record holds this frame's near plane */
            uint ulRecord = uint(rayQueryGetIntersectionInstanceCustomIndexEXT(stQuery, true));

            atomicAdd(s.a_ulCheck[8], 1u);
            if ( r.a_stRecord[ulRecord + C_lRecordParams].y == d.v_Params.y )
                atomicAdd(s.a_ulCheck[9], 1u);
        }
    }
    return vec4(stBounce, float(lOpen)) / float(C_lAmbientRays);
}

bool GLI_fn_bLightReaches(uint i, vec3 stPosition)
{
    if ( (uint(d.v_Params.w) & 1u) == 0u )
        return true;
    vec3 stWorld = (d.m_Object * vec4(stPosition, 1.0)).xyz;
    vec3 stDirection;
    float xLength;
    rayQueryEXT stQuery;
    GLI_tdstHwLightData stLight = GLI_fn_stLight(i);

    if ( stLight.v_Kind.x == 1u )
    {
        stDirection = -(mat3(d.m_Object) * stLight.v_Vector.xyz);
        xLength = length(stDirection);
        if ( xLength <= 0.0 )
            return true;
        stDirection /= xLength;
        xLength = C_xShadowParallel;
    }
    else
    {
        stDirection = (d.m_Object * vec4(stLight.v_Vector.xyz, 1.0)).xyz - stWorld;
        xLength = length(stDirection);
        if ( xLength <= 2.0 * C_xShadowOffset )
            return true;
        stDirection /= xLength;
        /* a moving light: its actor's own model lies within its near radius */
        if ( (stLight.v_Kind.z & 2u) != 0u )
        {
            xLength -= max(0.0, sqrt(stLight.v_Vector.w) - 2.0 * C_xShadowOffset);
            if ( xLength <= 2.0 * C_xShadowOffset )
                return true;
        }
    }
    vec3 stOffset = (dot(g_stFace, stDirection) < 0.0 ? -g_stFace : g_stFace) * C_xShadowOffset;
    rayQueryInitializeEXT(stQuery, u_Scene, gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 0xFFu,
                          stWorld + stOffset, 0.0, stDirection, xLength - 2.0 * C_xShadowOffset);
    rayQueryProceedEXT(stQuery);
    bool bReaches = rayQueryGetIntersectionTypeEXT(stQuery, true) == gl_RayQueryCommittedIntersectionNoneEXT;
    /* the object's class of the light measured (one pixel in 16); a fill light, or one not
       decided yet, unshadowed */
    if ( stLight.v_Kind.w != 0u && ((uint(gl_FragCoord.x) | uint(gl_FragCoord.y)) & 3u) == 0u )
    {
        atomicAdd(s.a_ulStops[stLight.v_Kind.w - 1u].x, 1u);
        if ( !bReaches )
            atomicAdd(s.a_ulStops[stLight.v_Kind.w - 1u].y, 1u);
    }
    return bReaches || (stLight.v_Kind.z & 1u) != 0u;
}
#endif
void main()
{
    vec4 t;
    vec4 c = v_Color;
    if ( d.v_Flags.w == 0u )
    {
#ifdef GLI_HW_SHADOW
        vec3 stWorld = (d.m_Object * vec4(v_Object, 1.0)).xyz;
        vec3 stFace = cross(dFdx(stWorld), dFdy(stWorld));
        float xFace = length(stFace);

        g_stFace = xFace > 0.0 ? stFace / xFace : vec3(0.0);
#endif
        /* the normal interpolated between the points is no longer of unit length */
        float xLength = length(v_Normal);
        vec3 stNormal = xLength > 0.0 ? v_Normal / xLength : v_Normal;

        c = unpackUnorm4x8(GLI_fn_ulPackColor(GLI_fn_vLightColor(v_Start, v_Object, stNormal, v_Camera))).zyxw;
#ifdef GLI_HW_SHADOW
        if ( d.v_Params.z > 0.0 )
        {
            vec3 stWorldNormal = mat3(d.m_Object) * stNormal;
            float xWorldNormal = length(stWorldNormal);

            if ( xWorldNormal > 0.0 )
            {
                uint ulRays = uint(d.v_Params.w);
                vec4 stRays = GLI_fn_vAmbientRays(stWorld, stWorldNormal / xWorldNormal, (ulRays & 4u) != 0u);

                if ( (ulRays & 2u) != 0u )
                    c.rgb *= 1.0 - C_xAmbientStrength * (1.0 - stRays.a);
                c.rgb = min(c.rgb + C_xBounceStrength * stRays.rgb, vec3(1.0));
            }
        }
#endif
    }
    vec4 c0 = c;
    if (pc.u_HasTexture != 0) {
        t = texture(u_Texture, v_UV);
        if (pc.u_ColorKey != 0 && t.a < 0.5 / 255.0) discard;
        if (pc.u_AlphaFormat == 0) t.a = 1.0;
        if (pc.u_ColorOp == 2) c.rgb = t.rgb;
        else if (pc.u_ColorOp == 4) c.rgb = t.rgb * c0.rgb;
        if (pc.u_AlphaOp == 2) c.a = t.a;
        else if (pc.u_AlphaOp == 4) c.a = t.a * c0.a;
    }
    if (pc.u_AlphaTest != 0 && c.a < pc.u_AlphaRef) discard;
#ifdef GLI_HW_SHADOW_MAP
    c.rgb *= GLI_fn_xShadowShade(v_Shadow);    /* the drawn actors' shadow (GLI_HwShadow.glsl) */
#endif
    if (pc.u_Fog != 0) c.rgb = mix(pc.u_FogColor.rgb, c.rgb, v_Fog);
    o_Color = c;
}
