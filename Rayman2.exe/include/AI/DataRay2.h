#ifndef _DATARAY2_H
#define _DATARAY2_H

typedef struct
{
  int			iMagicPoints4Ray;
  int			iMagicPointsMax4Ray;

  MTH_tdxReal	xAirPoints4Ray;
  MTH_tdxReal	xAirPointsMax4Ray;

} tdstExtendDatas4Ray;

extern tdstExtendDatas4Ray stExtendDatas4Ray;

#endif
