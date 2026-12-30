#include <stdio.h>
#include <string.h>

#include "IPT/IPT.h"
#include "IPT/Specif/PC_Main.h"
#include "IPT/IPT_Main.h"
#include "IPT/IPT_Save.h"

/* 0x0042E8F0 */
unsigned char __cdecl IPT_fn_bSaveOptionsInFile(FILE *p_stFile)
{
    unsigned long          ulI;
    unsigned char          ucLength;
    IPT_tdstEntryElement  *hEntryElement;

    for (ulI = 0; ulI < IPT_g_hInputStructure.ulNumberOfEntryElement; ulI++)
    {
        hEntryElement = &IPT_g_hInputStructure.d_stEntryElementArray[ulI];
        if (hEntryElement->pc_bSaveInOptions != 0
            && hEntryElement->p_szEntryName != NULL
            && hEntryElement->d_stKeyWordElementArray != NULL)
        {
            ucLength = (unsigned char)(strlen(hEntryElement->p_szEntryName) + 1);
            fwrite(&ucLength, 1, 1, p_stFile);
            fwrite(hEntryElement->p_szEntryName, 1, ucLength, p_stFile);
            /* 0x42E980 */
            if (hEntryElement->d_stKeyWordElementArray[0].u_ElementUnion.swKeyWord == IPT_E_KeyWord_KeyPressed)
            {
                fwrite(&hEntryElement->d_stKeyWordElementArray[1].u_ElementUnion.swKey, 2, 1, p_stFile);
            }
            else if (hEntryElement->d_stKeyWordElementArray[0].u_ElementUnion.swKeyWord == IPT_E_KeyWord_JoystickOrPadPressed)
            {
                fwrite(&hEntryElement->d_stKeyWordElementArray[1].u_ElementUnion.swPadNumber, 2, 1, p_stFile);
                fwrite(&hEntryElement->d_stKeyWordElementArray[2].u_ElementUnion.swKey, 2, 1, p_stFile);
            }
        }
    }
    ucLength = 0xff;
    fwrite(&ucLength, 1, 1, p_stFile);
    return IPT_C_TRUE;
}

unsigned char __cdecl IPT_fn_bLoadOptionsFromFile(FILE *p_stFile)
{
    unsigned char          ucLength;
    char                   szName[256];
    IPT_tdstEntryElement  *hEntryElement;

    /* FIX(BUGS.md#7) */
    /* A damaged file: an unknown entry name dereferenced NULL, a short read repeated the last
       length forever, a name without its terminator was read past its end and a key code
       outside 0..255 indexed past p_ucKeyboardCounter. Stop at the first such entry (the size
       of an unknown entry's values is not known, so the rest cannot be read); the entries read
       so far stay, the others keep their current values. */
    if (fread(&ucLength, 1, 1, p_stFile) != 1)
        return IPT_C_TRUE;
    while (ucLength != 0xff)
    {
        short swValue1, swValue2;

        if (fread(szName, 1, ucLength, p_stFile) != ucLength)
            break;
        szName[ucLength] = '\0';
        hEntryElement = IPT_PC_fn_p_stFindEntryByName(szName);
        if (hEntryElement == NULL || hEntryElement->d_stKeyWordElementArray == NULL)
            break;
        if (hEntryElement->d_stKeyWordElementArray[0].u_ElementUnion.swKeyWord
            == IPT_E_KeyWord_KeyPressed)
        {
            if (fread(&swValue1, 2, 1, p_stFile) != 1
                || (unsigned short)swValue1 >= sizeof(IPT_g_hInputStructure.p_ucKeyboardCounter))
                break;
            hEntryElement->d_stKeyWordElementArray[1].u_ElementUnion.swKey = swValue1;
        }
        else if (hEntryElement->d_stKeyWordElementArray[0].u_ElementUnion.swKeyWord
                 == IPT_E_KeyWord_JoystickOrPadPressed)
        {
            if (fread(&swValue1, 2, 1, p_stFile) != 1 || fread(&swValue2, 2, 1, p_stFile) != 1)
                break;
            hEntryElement->d_stKeyWordElementArray[1].u_ElementUnion.swPadNumber = swValue1;
            hEntryElement->d_stKeyWordElementArray[2].u_ElementUnion.swPadAction = swValue2;
        }
        if (fread(&ucLength, 1, 1, p_stFile) != 1)
            break;
    }
    return IPT_C_TRUE;
}
