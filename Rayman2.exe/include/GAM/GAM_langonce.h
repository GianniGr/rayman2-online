/*
 =======================================================================================
  Name        : GAM_langonce.h
  Description : Language screen only until a language was chosen
                (GAM/GAM_langonce.c)
 =======================================================================================
 */
#ifndef __GAM_LANGONCE_H__
#define __GAM_LANGONCE_H__

/* ubi.ini key beside the original's Language, in its section */
#define GAM_C_szIniLanguageChosen   "LanguageChosen"

/* The language screen set the language (procedure 0xF2): remember it in ubi.ini. */
extern void GAM_fn_vLanguageChosen(void);

/* End of a level load: when a language was chosen at an earlier start, the global actor
   is told so, and the Menu level goes to the main menu instead of the language screen. */
extern void GAM_fn_vLanguageOnceAfterLoad(void);

#endif /* __GAM_LANGONCE_H__ */
