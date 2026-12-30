/*
 =======================================================================================
  Name        : DevQual.c
  Description : The renderer's quality settings (docs/PLAN.md
                "Vulkan renderer" VK3): the engine keeps each setting and the most the bound
                driver can do; the driver reads a setting through the common function
                GLD_PC_lGetQuality and gives its limit through GLD_PC_vSetQualityLimit.

  Every setting's default is the original's picture; a driver that gives no limit (limit 0)
  draws as the original whatever the setting says.
 =======================================================================================
 */

#include "GLI/GLD.h"

static long GLD_PC_s_a_lQuality[GLD_PC_C_lNbQualities] = { 1, 100, 1, 0, 1, 1, 1 };
static long GLD_PC_s_a_lQualityLimit[GLD_PC_C_lNbQualities];

void __cdecl GLD_PC_vSetQuality(long lQuality, long lValue)
{
    if (lQuality >= 0 && lQuality < GLD_PC_C_lNbQualities)
        GLD_PC_s_a_lQuality[lQuality] = lValue;
}

long __cdecl GLD_PC_lGetQuality(long lQuality)
{
    if (lQuality < 0 || lQuality >= GLD_PC_C_lNbQualities)
        return 0;
    return GLD_PC_s_a_lQuality[lQuality];
}

void __cdecl GLD_PC_vSetQualityLimit(long lQuality, long lLimit)
{
    if (lQuality >= 0 && lQuality < GLD_PC_C_lNbQualities)
        GLD_PC_s_a_lQualityLimit[lQuality] = lLimit;
}

long __cdecl GLD_PC_lGetQualityLimit(long lQuality)
{
    if (lQuality < 0 || lQuality >= GLD_PC_C_lNbQualities)
        return 0;
    return GLD_PC_s_a_lQualityLimit[lQuality];
}

/* No limits, as before a driver starts */
void __cdecl GLD_PC_vResetQualityLimits(void)
{
    long lQuality;

    for (lQuality = 0; lQuality < GLD_PC_C_lNbQualities; lQuality++)
        GLD_PC_s_a_lQualityLimit[lQuality] = 0;
}
