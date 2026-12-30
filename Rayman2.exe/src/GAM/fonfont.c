#include "RND/RND.h"

#define FON_MainFile

#include "FON/fonmem.h"
#include "FON/fonerm.h"

#include "FON/FonPub.h"
#include "FON/fonfont.h"
#include "FON/fontext.h"

/* 0x00407760 */
void FON_fn_vInitFonts(void)
{
    FON_g_stGeneral.uwNumberOfLanguages = 0;
    FON_g_stGeneral.d_sLanguageArray    = 0;
    FON_g_stGeneral.p_stCommonLanguage  = 0;
    FON_g_stGeneral.ulElapsedTime       = 0;
    FON_g_stGeneral.hRandomHandle       = RND_fn_hReserveANewHandleIndex();
}

/* 0x00419360 */
void FON_fn_vDesInitFonts(void)
{
    FON_fn_vDesinitFONMemory();
}
