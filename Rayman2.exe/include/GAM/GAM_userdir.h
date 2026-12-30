/*
 =======================================================================================
  Name        : GAM_userdir.h
  Description : The user's folders for ubi.ini, the options and the saves
                and the log files (GAM/GAM_userdir.c)
 =======================================================================================
 */
#ifndef __GAM_USERDIR_H__
#define __GAM_USERDIR_H__

/* What a folder holds: ubi.ini, Game.dsb's options folder, Game.dsb's save folder, the
   log files (GAM/GAM_errlog.c; created by the log, a missing one keeps the others used) */
#define GAM_C_lUserIni          0
#define GAM_C_lUserOptions      1
#define GAM_C_lUserSave         2
#define GAM_C_lUserLog          3
#define GAM_C_lNbUserFolders    4
/* longest user folder, with its end */
#define GAM_C_lMaxUserFolder    160

/* The folder in place of the game folder's: "." for ubi.ini, the data folder for the
   options and the saves. No separator at the end, as theirs. */
extern char *GAM_fn_szGetUserFolder(long lKind);

/* szPath = that folder followed by szName (a Windows path part, "\\SaveGame"). When the
   user's folder has no such file or folder yet, the game folder's is copied there first.
   In the folder $RAYMAN2_USER_DIR names, a ubi.ini it has gets the game folder's keys
   it lacks. */
extern void GAM_fn_vGetUserPath(long lKind, const char *szName, char *szPath);

#endif /* __GAM_USERDIR_H__ */
