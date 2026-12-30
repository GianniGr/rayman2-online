#ifndef __FONFONT_H__
#define __FONFONT_H__

#include "RND/RND_Main.h"

#undef EXTERN
#if !defined(FON_MainFile)
#define EXTERN extern
#else
#define EXTERN
#endif

#define FON_C_HandleOffsetForCommonLanguage 20000

typedef struct stLanguage_
{
  char **d_pTextsArray;
  unsigned short uwMaxNumberOfTexts;
  unsigned short uwNumberOfTexts;
} tdstLanguage;

typedef struct FON_tdstGeneral_
{
  unsigned long ulElapsedTime;
  RND_tdxHandleToRandomIndex hRandomHandle;

  unsigned short uwNumberOfLanguages;
  tdstLanguage *d_sLanguageArray;
  tdstLanguage *p_stCommonLanguage ;

} FON_tdstGeneral;

EXTERN FON_tdstGeneral FON_g_stGeneral;

#endif
