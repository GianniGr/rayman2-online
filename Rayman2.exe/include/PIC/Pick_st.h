#ifndef PICKING_ST_H
#define PICKING_ST_H

#define GLI_C_DepthPickingElements PIC_C_DepthPickingElements
#define GLI_C_ModePickingFace PIC_C_ModePickingFace
#define GLI_C_ModePickingEdge PIC_C_ModePickingEdge
#define GLI_C_ModePickingPoint PIC_C_ModePickingPoint
#define GLI_tdeModePicking_ PIC_tdeModePicking_
#define GLI_tdeModePicking PIC_tdeModePicking
#define PIC_tdstDataOfElement_ GLI_tdstDataOfElement_
#define GLI_tdstDataOfElement PIC_tdstDataOfElement
#define GLI_tdstPickedObject_ PIC_tdstPickedObject_
#define GLI_tdstPickedObject PIC_tdstPickedObject

#define PIC_C_DepthPickingElements 3

typedef enum PIC_tdeModePicking_
{
  PIC_C_ModePickingFace,
  PIC_C_ModePickingEdge,
  PIC_C_ModePickingPoint

} PIC_tdeModePicking;

typedef struct GLI_tdstDataOfElement_
{
  MTH3D_tdstVector        stHit;
  MTH_tdxReal             xDistance;
  ACP_tdxHandleOfElement  xElements;

    ACP_tdxIndex          xIndexOfFace;
    ACP_tdxIndex          xIndexOfEdge;
    ACP_tdxIndex          xIndexOfPoint;

} PIC_tdstDataOfElement;

typedef struct PIC_tdstPickedObject_
{
  PIC_tdeModePicking      xModePicking;
  ACP_tdxIndex            xNbElements;
  PIC_tdstDataOfElement   aDEF_stDataOfElement[PIC_C_DepthPickingElements];

} PIC_tdstPickedObject;

#endif
