/*
 =======================================================================================
  Name        : WideDnm.c
  Description : level data for targets with wide pointers: the mechanics identity cards,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit
                data"; the original engine's console loader: MEC/Specif/DNMLoadI.c,
                fn_hLoadMecIdCard, fn_hLoadBaseIdentityCard, fn_hLoadCameraIdentityCard;
                fn_h_LoadMecMatCharacteristics, a game material's mechanics material)

  The console loader takes the card's type from its binary record; the PC's image holds
  the card itself, its identity first (DNM_fn_eIdentityCardGetType), which names the type.
 =======================================================================================
 */

#include <string.h>

#include "MEC.h"
#include "MEC/mbase.h"
#include "MEC/MCAMIC.h"
#include "GAM/Specif/WideLoad.h"

/* DNM_tdstMecBaseIdCard, retail layout (0x3C bytes) */
#define C_ulBaseIdCardIdentity          0x00
#define C_ulBaseIdCardFlags             0x04
#define C_ulBaseIdCardGravity           0x08
#define C_ulBaseIdCardSlide             0x0C
#define C_ulBaseIdCardRebound           0x10
#define C_ulBaseIdCardSlopeLimit        0x14
#define C_ulBaseIdCardInertiaX          0x18
#define C_ulBaseIdCardInertiaY          0x1C
#define C_ulBaseIdCardInertiaZ          0x20
#define C_ulBaseIdCardTiltIntensity     0x24
#define C_ulBaseIdCardTiltInertia       0x28
#define C_ulBaseIdCardTiltOrigin        0x2C
#define C_ulBaseIdCardMaxSpeed          0x30

/* DNM_tdstMecCameraIdCard, retail layout (0x10 bytes) */
#define C_ulCameraIdCardIdentity        0x00
#define C_ulCameraIdCardLinearSpeed     0x04
#define C_ulCameraIdCardAngularSpeed    0x08
#define C_ulCameraIdCardSpeedingUp      0x0C

/* DNM_tdstMecMatCharacteristics, retail layout (0x08 bytes) */
#define C_ulMecMatSlide                 0x00
#define C_ulMecMatRebound               0x04

DNM_tdstMecMatCharacteristics *fn_h_LoadMecMatCharacteristics(SNA_tdxWideAddress _xMecMat)
{
    DNM_tdstMecMatCharacteristics *p_stMecMat;

    if (_xMecMat == 0)
        return NULL;
    p_stMecMat = (DNM_tdstMecMatCharacteristics *)SNA_fn_p_vWideFind(_xMecMat, eWideKindMecMatCharacteristics);
    if (p_stMecMat != NULL)
        return p_stMecMat;
    p_stMecMat = (DNM_tdstMecMatCharacteristics *)SNA_fn_p_vWideAlloc(_xMecMat, sizeof(DNM_tdstMecMatCharacteristics));
    if (p_stMecMat == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xMecMat, eWideKindMecMatCharacteristics, p_stMecMat);
    p_stMecMat->m_xSlide = SNA_fn_fWideReadFloat(_xMecMat + C_ulMecMatSlide);
    p_stMecMat->m_xRebound = SNA_fn_fWideReadFloat(_xMecMat + C_ulMecMatRebound);
    return p_stMecMat;
}

static void *fn_hLoadBaseIdentityCard(SNA_tdxWideAddress _xIdCard)
{
    DNM_tdstMecBaseIdCard *p_stBaseIdCard;

    p_stBaseIdCard = (DNM_tdstMecBaseIdCard *)SNA_fn_p_vWideAlloc(_xIdCard, sizeof(DNM_tdstMecBaseIdCard));
    if (p_stBaseIdCard == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xIdCard, eWideKindMecIdCard, p_stBaseIdCard);
    p_stBaseIdCard->m_eIdentity = (DNM_tdeMechanicsID)SNA_fn_ulWideReadDword(_xIdCard + C_ulBaseIdCardIdentity);
    p_stBaseIdCard->ulFlags = SNA_fn_ulWideReadDword(_xIdCard + C_ulBaseIdCardFlags);
    p_stBaseIdCard->m_xGravity = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardGravity);
    p_stBaseIdCard->m_xSlide = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardSlide);
    p_stBaseIdCard->m_xRebound = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardRebound);
    p_stBaseIdCard->m_xSlopeLimit = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardSlopeLimit);
    p_stBaseIdCard->m_xInertiaX = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardInertiaX);
    p_stBaseIdCard->m_xInertiaY = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardInertiaY);
    p_stBaseIdCard->m_xInertiaZ = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardInertiaZ);
    p_stBaseIdCard->m_xTiltIntensity = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardTiltIntensity);
    p_stBaseIdCard->m_xTiltInertia = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardTiltInertia);
    p_stBaseIdCard->m_xTiltOrigin = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardTiltOrigin);
    p_stBaseIdCard->m_stMaxSpeed.xX = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardMaxSpeed);
    p_stBaseIdCard->m_stMaxSpeed.xY = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardMaxSpeed + 4);
    p_stBaseIdCard->m_stMaxSpeed.xZ = SNA_fn_fWideReadFloat(_xIdCard + C_ulBaseIdCardMaxSpeed + 8);
    return p_stBaseIdCard;
}

static void *fn_hLoadCameraIdentityCard(SNA_tdxWideAddress _xIdCard)
{
    DNM_tdstMecCameraIdCard *p_stCameraIdCard;

    p_stCameraIdCard = (DNM_tdstMecCameraIdCard *)SNA_fn_p_vWideAlloc(_xIdCard, sizeof(DNM_tdstMecCameraIdCard));
    if (p_stCameraIdCard == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xIdCard, eWideKindMecIdCard, p_stCameraIdCard);
    p_stCameraIdCard->m_eIdentity = (DNM_tdeMechanicsID)SNA_fn_ulWideReadDword(_xIdCard + C_ulCameraIdCardIdentity);
    p_stCameraIdCard->m_xLinearSpeed = SNA_fn_fWideReadFloat(_xIdCard + C_ulCameraIdCardLinearSpeed);
    p_stCameraIdCard->m_xAngularSpeed = SNA_fn_fWideReadFloat(_xIdCard + C_ulCameraIdCardAngularSpeed);
    p_stCameraIdCard->m_xSpeedingUp = SNA_fn_fWideReadFloat(_xIdCard + C_ulCameraIdCardSpeedingUp);
    return p_stCameraIdCard;
}

void *fn_hLoadMecIdCard(SNA_tdxWideAddress _xIdCard)
{
    void *hIdCard;

    if (_xIdCard == 0)
        return NULL;
    hIdCard = SNA_fn_p_vWideFind(_xIdCard, eWideKindMecIdCard);
    if (hIdCard != NULL)
        return hIdCard;
    switch ((DNM_tdeMechanicsID)SNA_fn_ulWideReadDword(_xIdCard + C_ulBaseIdCardIdentity))
    {
    case DNM_eBase:
        hIdCard = fn_hLoadBaseIdentityCard(_xIdCard);
        break;
    case DNM_eCamera:
        hIdCard = fn_hLoadCameraIdentityCard(_xIdCard);
        break;
    default:
        /* an unknown card: none (the check shows it) */
        hIdCard = NULL;
        break;
    }
    return hIdCard;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void DNM_fn_vWideCheckMecIdCard(void *_p_vNative, void *_p_vEngine)
{
    DNM_tdstMecBaseIdCard *p_stN = (DNM_tdstMecBaseIdCard *)_p_vNative;
    DNM_tdstMecBaseIdCard *p_stE = (DNM_tdstMecBaseIdCard *)_p_vEngine;
    DNM_tdstMecCameraIdCard *p_stCameraN = (DNM_tdstMecCameraIdCard *)_p_vNative;
    DNM_tdstMecCameraIdCard *p_stCameraE = (DNM_tdstMecCameraIdCard *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, m_eIdentity);
    if (p_stE->m_eIdentity == DNM_eCamera)
    {
        GAM_M_vWideCheckValue(p_stCameraN, p_stCameraE, m_xLinearSpeed);
        GAM_M_vWideCheckValue(p_stCameraN, p_stCameraE, m_xAngularSpeed);
        GAM_M_vWideCheckValue(p_stCameraN, p_stCameraE, m_xSpeedingUp);
        return;
    }
    GAM_M_vWideCheckValue(p_stN, p_stE, ulFlags);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xGravity);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xSlide);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xRebound);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xSlopeLimit);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xInertiaX);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xInertiaY);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xInertiaZ);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xTiltIntensity);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xTiltInertia);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xTiltOrigin);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_stMaxSpeed);
}

void DNM_fn_vWideCheckMecMatCharacteristics(void *_p_vNative, void *_p_vEngine)
{
    DNM_tdstMecMatCharacteristics *p_stN = (DNM_tdstMecMatCharacteristics *)_p_vNative;
    DNM_tdstMecMatCharacteristics *p_stE = (DNM_tdstMecMatCharacteristics *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, m_xSlide);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_xRebound);
}
