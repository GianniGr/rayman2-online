#ifndef ERM_PRIVERM_H
#define ERM_PRIVERM_H

#define Erm_M_PrintInfoWindow(szTxt1, szTxt2)

#define Erm_M_PrintInfoWindowWithPersonalMsg(s1, s2, s3)

#define Erm_M_PrintTraceClearWindow()

#define Erm_M_PrintTraceUnUsefullClearWindow()

#define Erm_M_StopForDebugForTraceClear(szTxt, fn, ln)

#define Erm_M_CheckLenOfTxtWithoutUpdate(szTxt)

#define Erm_M_AnErrorWasRaised()

extern void (*p_fn_ExitAppliCallBack)();   /* 0x4a6ab8 */

#endif
