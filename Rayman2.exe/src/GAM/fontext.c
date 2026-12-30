#include "FON/fonfont.h"
#include "GAM.h"
#include "FON/fontext.h"
#include "RND/RND.h"
#include "GAM/GAM_advset.h"

#include <stddef.h>

#include "FON/FonPub.h"

/* 0x004829D0 */
char *__cdecl FON_fn_szGetTextPointerForHandle(FON_tdxHandleOfText hString)
{
    if (hString == FON_C_xInvalidTextHandle)
        return NULL;
    if (hString >= GAM_C_hFirstAdvancedSettingsText
        && hString < GAM_C_hFirstAdvancedSettingsText + GAM_C_lNbAdvancedSettingsTexts)
        return GAM_fn_szGetAdvancedSettingsText(hString);

    if (hString < FON_C_HandleOffsetForCommonLanguage)
    {

        return FON_g_stGeneral.d_sLanguageArray[g_stEngineStructure.ucCurrentLanguage].d_pTextsArray[hString];
    }

    return FON_g_stGeneral.p_stCommonLanguage->
               d_pTextsArray[hString - FON_C_HandleOffsetForCommonLanguage];
}
