#ifndef __GEO_COLOR_H
#define __GEO_COLOR_H

#include "MTH/MTH3D.h"

#define GLI_tdstColor GEO_tdstColor

typedef MTH_tdxReal GEO_tdxColorValue ;

typedef struct GEO_tdstColor_
{
  GEO_tdxColorValue xR ;
  GEO_tdxColorValue xG ;
  GEO_tdxColorValue xB ;
  GEO_tdxColorValue xA ;
}
  GEO_tdstColor ;

#endif
