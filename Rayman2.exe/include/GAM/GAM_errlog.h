/*
 =======================================================================================
  Name        : GAM_errlog.h
  Description : Why the game stopped (SDL builds): one exit code per startup failure,
                a launcher shows its own line for each (recomplauncher.json exit_codes;
                the values stay below 128, the signal exits, and differ from 1), and
                the log file (GAM/GAM_errlog.c)
 =======================================================================================
 */
#ifndef __GAM_ERRLOG_H__
#define __GAM_ERRLOG_H__

#define GAM_C_lExitGameFolder       10  /* no game folder (GAM/GAM_gamedir.c) */
#define GAM_C_lExitSecondGame       11  /* another game is running (Windows) */
#define GAM_C_lExitSDLVideo         12  /* SDL video does not start */
#define GAM_C_lExitDisplayProbe     13  /* the desktop display mode cannot be read */
#define GAM_C_lExitWindow           14  /* the game window or its handle */
#define GAM_C_lExitDisplayDevice    15  /* display modes or the display device */
#define GAM_C_lExitRenderer         16  /* the renderer gets no OpenGL 3.3 context or Vulkan 1.3 device */
#define GAM_C_lExitErmFatal         17  /* a fatal engine error (ERM message box) */

/* SDL's log messages also go to the log file; until it opens they wait in memory */
extern void GAM_fn_vInitLog(void);

/* Opens this run's log file (once the game folder is the working directory) in the
   user's log folder (GAM/GAM_userdir.c), the oldest removed so that 5 runs' stay; from
   then on a crash writes its fault and address to it before the game ends */
extern void GAM_fn_vOpenLog(void);

/* The engine ends the game on an error of its own: a crash line and the call stack in the
   log, so the next start offers the report as after a crash */
extern void GAM_fn_vLogFatalError(const char *szError);

/* The GitHub report's settings from ubi.ini: CrashReport (on by default) and the renderer
   named in the report */
extern void GAM_fn_vSetReport(int bOn, const char *szRenderer);

/* When the previous run crashed, asks whether to report it on GitHub (a start that fails
   is asked about as the game ends) */
extern void GAM_fn_vOfferCrashReport(void);

#endif /* __GAM_ERRLOG_H__ */
