/*
 =======================================================================================
  Name        : WideFon.c
  Description : fix data for targets with wide pointers: the languages and their texts,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data";
                no console loader: the original's consoles have no text module of this form)

  The fix's .gpt holds the font module's general structure (GAM/Initeng.c reads it whole):
  the number of languages, the language array and the common language. The fix image holds
  the languages, their text arrays and the texts. Every language of the array is created
  first (the common language may be one of them), then filled; a text array is an array of
  pointers, each text a string copied to its terminator.
 =======================================================================================
 */

#include <string.h>

#include "FON/FonPub.h"
#include "FON/fonfont.h"
#include "GAM/Specif/WideLoad.h"

/* tdstLanguage, retail layout (0x08 bytes, the stride of the language array) */
#define C_ulLanguageTextsArray          0x00
#define C_ulLanguageMaxNumberOfTexts    0x04
#define C_ulLanguageNumberOfTexts       0x06
#define C_ulSizeofLanguage              0x08

static void fn_vFillLanguage(tdstLanguage *_p_stLanguage, SNA_tdxWideAddress _xLanguage)
{
    char **d_szText;
    void **d_p_vOld;
    SNA_tdxWideAddress xArray;
    unsigned long ulText;

    _p_stLanguage->uwMaxNumberOfTexts = SNA_fn_uwWideReadWord(_xLanguage + C_ulLanguageMaxNumberOfTexts);
    _p_stLanguage->uwNumberOfTexts = SNA_fn_uwWideReadWord(_xLanguage + C_ulLanguageNumberOfTexts);
    xArray = SNA_fn_xWideReadPointer(_xLanguage + C_ulLanguageTextsArray);
    d_szText = (char **)GAM_fn_d_p_vWideNewPointers(xArray, _p_stLanguage->uwNumberOfTexts, &d_p_vOld);
    if (d_szText == NULL)
    {
        _p_stLanguage->d_pTextsArray = (char **)d_p_vOld;
        return;
    }
    _p_stLanguage->d_pTextsArray = d_szText;
    for (ulText = 0; ulText < _p_stLanguage->uwNumberOfTexts; ulText++)
        d_szText[ulText] = GAM_fn_szWideLoadString(SNA_fn_xWideReadPointer(xArray + 4 * ulText));
}

/* a language the array does not hold */
static tdstLanguage *fn_p_stLoadLanguage(SNA_tdxWideAddress _xLanguage)
{
    tdstLanguage *p_stLanguage;

    if (_xLanguage == 0)
        return NULL;
    p_stLanguage = (tdstLanguage *)SNA_fn_p_vWideFind(_xLanguage, eWideKindLanguage);
    if (p_stLanguage != NULL)
        return p_stLanguage;
    p_stLanguage = (tdstLanguage *)SNA_fn_p_vWideAlloc(_xLanguage, sizeof(tdstLanguage));
    if (p_stLanguage == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xLanguage, eWideKindLanguage, p_stLanguage);
    fn_vFillLanguage(p_stLanguage, _xLanguage);
    return p_stLanguage;
}

void FON_fn_vWideLoadLanguages(SNA_tdxWideAddress _xLanguageArray, unsigned long _ulNbLanguages,
                               SNA_tdxWideAddress _xCommonLanguage)
{
    tdstLanguage *d_stLanguage;
    unsigned long ulLanguage;

    if (_xLanguageArray != 0 && _ulNbLanguages != 0
        && SNA_fn_p_vWideFind(_xLanguageArray, eWideKindLanguage) == NULL)
    {
        d_stLanguage = (tdstLanguage *)SNA_fn_p_vWideAlloc(_xLanguageArray,
                                                              _ulNbLanguages * sizeof(tdstLanguage));
        if (d_stLanguage == NULL)
            return;
        for (ulLanguage = 0; ulLanguage < _ulNbLanguages; ulLanguage++)
            SNA_fn_bWideRemember(_xLanguageArray + C_ulSizeofLanguage * ulLanguage, eWideKindLanguage,
                                 &d_stLanguage[ulLanguage]);
        for (ulLanguage = 0; ulLanguage < _ulNbLanguages; ulLanguage++)
            fn_vFillLanguage(&d_stLanguage[ulLanguage], _xLanguageArray + C_ulSizeofLanguage * ulLanguage);
    }
    fn_p_stLoadLanguage(_xCommonLanguage);
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void FON_fn_vWideCheckLanguage(void *_p_vNative, void *_p_vEngine)
{
    tdstLanguage *p_stN = (tdstLanguage *)_p_vNative;
    tdstLanguage *p_stE = (tdstLanguage *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, uwMaxNumberOfTexts);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwNumberOfTexts);
    GAM_fn_vWideCheckPointers((void **)p_stN->d_pTextsArray, (void **)p_stE->d_pTextsArray, p_stE->uwNumberOfTexts,
                              eWideKindString, "d_pTextsArray");
}
