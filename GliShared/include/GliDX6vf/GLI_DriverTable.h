#ifndef GLI_DRIVERTABLE_H
#define GLI_DRIVERTABLE_H
/*
 ----------------------------------------------------------------------------------------
  GLI_DriverTable.h : the entry points of a driver's table (GLI/Specif/GLI_Drivers.h) that
  the shared files implement, the same for every driver.
 ----------------------------------------------------------------------------------------
 */
#include "GLI/Specif/GLI_Drivers.h"
#include "GliDX6vf/GliDX6vf.h"

#define GLI_M_SHAREDENTRYPOINTS \
    .vCloseDriver = GLI_DRV_vCloseDriver, \
    .vActivateGli = GLI_DRV_vActivateGli, \
    .vClearZBufferRegion = GLI_DRV_vClearZBufferRegion, \
    .vAddBlackPolygon = GLI_DRV_vAddBlackPolygon, \
    .vNoBlackPolygon = GLI_DRV_vNoBlackPolygon, \
    .lGetSizeOfTexture = GLI_DRV_lGetSizeOfTexture, \
    .vDoOpaqueTextureSelection = GLI_DRV_vDoOpaqueTextureSelection, \
    .vComputeFogEffect = GLI_DRV_vComputeFogEffect, \
    .vSetZClip = GLI_DRV_vSetZClip, \
    .vSetClipWindow = GLI_DRV_vSetClipWindow, \
    .xClearViewingList = GLI_DRV_xClearViewingList, \
    .xSendListToViewport = GLI_DRV_xSendListToViewport, \
    .xSendElementTIToClip_TRIANGLES = GLI_DRV_xSendElementTIToClip_TRIANGLES, \
    .vSendSpriteToClip = (GLI_tdpfnSendSpriteToClip)GLI_DRV_vSendSpriteToClip, \
    .vSendSpriteToClipWithUV = (GLI_tdpfnSendSpriteToClipWithUV)GLI_DRV_vSendSpriteToClipWithUV, \
    .vSendSpriteToClipWithColors = (GLI_tdpfnSendSpriteToClipWithColors)GLI_DRV_vSendSpriteToClipWithColors, \
    .xSendSingleTriangleToClip_TRIANGLES = (GLI_tdpfnSendSingleTriangleToClip)GLI_DRV_xSendSingleTriangleToClip_TRIANGLES, \
    .vSendSingleLineToClip = (GLI_tdpfnSendSingleLineToClip)GLI_DRV_vSendSingleLineToClip

#endif /* GLI_DRIVERTABLE_H */
