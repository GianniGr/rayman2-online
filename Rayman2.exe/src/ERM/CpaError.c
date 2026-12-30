#include "cpa_std.h"

#include "ERM/CpaError.h"
#include "ERM/PrivErm.h"
#include "GLI/Init_Gli.h"
#include "GAM/Specif/PC_GameITF.h"

/* 0x004fb620 */
tdstLastErrorInfo g_stErmTheLastErrorInfo[C_ucErmNbOfErrorChannel];

unsigned char g_ucErmNbOfModule = 0;
void (*p_fn_ExitAppliCallBack)() = NULL;

unsigned char g_ucErmModuleId = 0xFF;

void Erm_fn_vSetCallBackForExit(void (*_p_fn_ExitAppliCallBack)())
{
    p_fn_ExitAppliCallBack = _p_fn_ExitAppliCallBack;
}

unsigned char Erm_fn_ucInitErrMsg (void)
{
    unsigned char ucI;

    if (g_ucErmNbOfModule == 0)
    {
        {

            for (ucI=0; ucI<C_ucErmNbOfErrorChannel; ucI++)
            {
                g_stErmTheLastErrorInfo[ucI].uwLastErr = C_uwErmNoErr;
                g_stErmTheLastErrorInfo[ucI].ulChannelId = C_ucErmDefaultChannel;
            }
        }
    }
    return (g_ucErmNbOfModule++);
}

unsigned short Erm_fn_uwCheckError(unsigned char ucModuleId, unsigned long ulChannelId)
{
    unsigned char ucI;
    for (ucI=0;
         (  ucI < C_ucErmNbOfErrorChannel)&&
            (g_stErmTheLastErrorInfo[ucI].uwLastErr != C_uwErmNoErr) &&
            (g_stErmTheLastErrorInfo[ucI].ulChannelId != ulChannelId);
        ucI++){};

    if (ucI >= C_ucErmNbOfErrorChannel)
        return C_uwErmNoErr;
    else
    {
        if ((g_stErmTheLastErrorInfo[ucI].ulChannelId == ulChannelId) &&
            (g_stErmTheLastErrorInfo[ucI].uwLastErr !=C_uwErmNoErr) &&
            (g_stErmTheLastErrorInfo[ucI].ucLastFailedModuleId != ucModuleId))
        {
            char szTxt[C_ucSizeOfErrTxt];
            Erm_M_CheckLenOfTxt (szTxt);
            Erm_fn_v_PrintErrMsg(szTxt,"");
            Erm_M_PrintInfoWindow(szTxt,"");
        }
        return g_stErmTheLastErrorInfo[ucI].uwLastErr;
    }
}

tdstLastErrorInfo *Erm_fn_p_stFindstMyLastErrorInfo(unsigned long ulChannelId)
{
    unsigned char ucI;
    for (ucI = 0;
         (  ucI < C_ucErmNbOfErrorChannel) &&
            (g_stErmTheLastErrorInfo[ucI].uwLastErr != C_uwErmNoErr) &&
            (g_stErmTheLastErrorInfo[ucI].ulChannelId != ulChannelId);
         ucI++) {};

    if (ucI >= C_ucErmNbOfErrorChannel)
    {

        return NULL;
    }
    else
    {

        return g_stErmTheLastErrorInfo + ucI;
    }
}

void Erm_fn_ClearLastError(unsigned long ulChannelId)
{
    unsigned char ucJ;
    unsigned char ucI;

    for (ucI = 0;
         (  ucI < C_ucErmNbOfErrorChannel) &&
            (g_stErmTheLastErrorInfo[ucI].uwLastErr != C_uwErmNoErr) &&
            (g_stErmTheLastErrorInfo[ucI].ulChannelId != ulChannelId);
         ucI++) {};

    if (ucI < C_ucErmNbOfErrorChannel && (g_stErmTheLastErrorInfo[ucI].uwLastErr != C_uwErmNoErr))
    {
        (g_stErmTheLastErrorInfo + ucI)->uwLastErr = C_uwErmNoErr;
        Erm_M_AffectUlChannelId((g_stErmTheLastErrorInfo + ucI)->ulChannelId, C_ucErmDefaultChannel);
        Erm_fn_v_PrintErrMsg("Explicit request for clear of the last error", "");
        Erm_M_PrintTraceClearWindow();

        ucJ = (unsigned char)(ucI + 1);
        if ((ucJ < C_ucErmNbOfErrorChannel) && (g_stErmTheLastErrorInfo[ucJ].uwLastErr != C_uwErmNoErr))
        {
            for (;
                 (  ucJ < C_ucErmNbOfErrorChannel) &&
                    (g_stErmTheLastErrorInfo[ucJ].uwLastErr != C_uwErmNoErr);
                 ucJ++)
            {
                g_stErmTheLastErrorInfo[ucJ - 1] = g_stErmTheLastErrorInfo[ucJ];
                g_stErmTheLastErrorInfo[ucJ].uwLastErr = C_uwErmNoErr;
                Erm_M_AffectUlChannelId(g_stErmTheLastErrorInfo[ucJ].ulChannelId, C_ucErmDefaultChannel);
            }
        }
    }
    else
    {
        Erm_M_PrintTraceUnUsefullClearWindow();
        Erm_fn_v_PrintErrMsg("Explicit request for clear of the last error.\n But there is no error !", "");
        Erm_M_StopForDebugForTraceClear("Erm_fn_ClearLastError not necessary" ,p_cFileName, uwLineNumber);
    }
}

void Erm_fn_v_UpdateLastError(unsigned short uwStartOfWarningsId,
                             unsigned char  ucModuleId,
                             unsigned long  ulChannelId,
                             unsigned short uwErrNum,
                             long           lDebugData,
                             unsigned char  ucOpenInfoWindow,
                             unsigned char  ucStopForDebug,
                             char          *szPersonalMsg)
{
    tdstLastErrorInfo *p_stMyLastErrorInfo;

    Erm_M_PrintSeparationBegin();
    p_stMyLastErrorInfo = Erm_M_p_stFindstMyLastErrorInfo(ulChannelId);
    if (p_stMyLastErrorInfo == NULL)
    {
        Erm_fn_v_PrintErrMsg("Error in the Erm:", "There is no more Channel error to raise the new error.\nPerhaps the constant C_ucErmNbOfErrorChannel is too low.");
        Erm_M_PrintInfoWindow("Error in the Erm:", "There is no more Channel error to raise the new error.\nPerhaps the constant C_ucErmNbOfErrorChannel is too low.");

        Erm_fn_vLogError(ucModuleId, uwErrNum, 1);
        if (p_fn_ExitAppliCallBack)
            p_fn_ExitAppliCallBack();
        GLI_FatalExitOrSleep();     /* 0x4011c0 */

    }
    else
    {
        if ((*p_stMyLastErrorInfo).uwLastErr != C_uwErmNoErr)
        {
            Erm_fn_v_PrintErrMsg("Strange!\nThe last error was never treated", "");
            Erm_M_PrintInfoWindow("Strange!\tThe last error was never treated\n\nThe last error was:", Erm_M_szGetLastErrorString(*p_stMyLastErrorInfo));
        }

        Erm_M_AffectLastErrorInfo((*p_stMyLastErrorInfo), ModuleName, uwErrNum, ulChannelId, lDebugData, ucModuleId, p_cFileName, uwLineNumber);
        Erm_fn_vLogError(ucModuleId, uwErrNum, uwErrNum < uwStartOfWarningsId);
        if ((*p_stMyLastErrorInfo).uwLastErr < uwStartOfWarningsId)
        {

            if (szPersonalMsg == NULL)
            {

                Erm_fn_v_PrintErrMsg("Fatale error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)));

                Erm_M_PrintInfoWindow("Fatale error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)));
            }
            else
            {
                Erm_fn_v_PrintErrMsgWithPersonalMsg("\nFatale error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)), szPersonalMsg);

                Erm_M_PrintInfoWindowWithPersonalMsg("Fatale error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)), szPersonalMsg);

            }

            if (p_fn_ExitAppliCallBack)
                p_fn_ExitAppliCallBack();
            GLI_FatalExitOrSleep();     /* 0x4011c0 */

        }
        else
        {

            if (szPersonalMsg == NULL)
            {

                Erm_fn_v_PrintErrMsg("Warning error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)));

                if (ucOpenInfoWindow)

                {
                    Erm_M_PrintInfoWindow("Warning error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)));
                }
            }
            else
            {
                Erm_fn_v_PrintErrMsgWithPersonalMsg("Warning error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)), szPersonalMsg);

                if (ucOpenInfoWindow)

                {

                    Erm_M_PrintInfoWindowWithPersonalMsg("Warning error: ", Erm_M_szGetLastErrorString((*p_stMyLastErrorInfo)), szPersonalMsg);

                }
            }

            DebugIf((ucStopForDebug != C_ucNeverStopForDebug), Erm_M_AnErrorWasRaised());

        }
    }
    Erm_M_PrintSeparationEnd();
}

void Erm_fn_v_PrintErrMsg(char *p_cTxt1, char *p_cTxt2)
{
}

void Erm_fn_v_PrintErrMsgWithPersonalMsg(char *p_cTxt1, char *p_cTxt2, char *p_cTxt3)
{
}

