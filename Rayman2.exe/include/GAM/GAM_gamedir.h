/*
 =======================================================================================
  Name        : GAM_gamedir.h
  Description : The game folder (holds the retail Data folder) as the working directory
                before the engine opens anything (SDL builds, GAM/GAM_gamedir.c)
 =======================================================================================
 */
#ifndef __GAM_GAMEDIR_H__
#define __GAM_GAMEDIR_H__

/* Makes the game folder the working directory: RAYMAN2_GAME_DIR, else the working
   directory itself, else the recorded folder, else the one the player picks (recorded
   then). Returns 0 when there is none: the player was told why, the engine stops. */
extern int GAM_fn_bSetGameFolder(void);

#endif /* __GAM_GAMEDIR_H__ */
