#ifndef _MGTPROTO_H_
#define _MGTPROTO_H_

#include "SPO/HieHand.h"

extern void MGT_fn_vAddObjectToMagnetList        ( HIE_tdxHandleToSuperObject p_stObject );
extern void MGT_fn_vDeleteObjectFromMagnetList   ( HIE_tdxHandleToSuperObject p_stObject );

extern void MGT_fn_vLastDesInitMagnet			( void );

extern void MGT_fn_vTreatMagnets                 ( void );

#endif
