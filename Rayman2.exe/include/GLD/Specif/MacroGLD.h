#ifndef _MacroGLD_
#define _MacroGLD_

#define _szPersonalMsg_ "V5.9.0 - August 11th 1997"

#include "TMP/Tmp_Ext.h"

#define M_GLDAlloc( Var, cast, ulSize, error )	Var = (cast)TMP_M_p_Malloc(ulSize)
#define M_GLDFree( p_cAdr )											TMP_M_Free( p_cAdr );

#endif
