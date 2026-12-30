#ifndef GLI_MATSTACK_H
#define GLI_MATSTACK_H

#include "POS/PosPubSt.h"

extern POS_tdstCompletePosition *g_p_stCurrentMatrix ;   /* 0x00506B00 */

#define GLI_C_lMaxMatrixInStack 100
#define GLI_C_lStackFull 200
#define GLI_C_lStackEmpty 201

extern POS_tdstCompletePosition g_aDEF_stMatrixStack [ GLI_C_lMaxMatrixInStack ] ;

extern long g_lNbMatrixInStack ;

extern void
GLI_xInitMatrixStack ( void ) ;

#endif
