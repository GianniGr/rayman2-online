# What the renderer drivers (GliGL3vf.dll, GliVKvf.dll) share: the clip pipeline, the viewing list,
# the texture formats and the resident elements' common part. It reaches the bound driver's device
# layer through GLI_g_p_stDevice (GliDX6vf/GliDX6vf_State.h).
add_library(GliShared STATIC
  src/core/GliDX6vf_State.c
  src/clip/GLI_DRV_vSendSingleLineToClip.c
  src/clip/GLI_DRV_vSendSpriteToClip.c
  src/clip/GLI_DRV_vSendSpriteToClipWithColors.c
  src/clip/GLI_DRV_vSendSpriteToClipWithUV.c
  src/clip/GLI_DRV_xSendSingleTriangleToClip_TRIANGLES.c
  src/clip/GLI_DRV_xClearViewingList.c
  src/clip/GLI_DRV_xSendListToViewport.c
  src/render/GLI_ApplyViewingListNodeRenderState.c
  src/clip/GLI_SendSpriteTrianglesViaClip.c
  src/clip/clip_pipeline_labels.c
  src/clip/GLI_InterpolatePackedColor.c
  src/clip/clip_send_triangles.c
  src/clip/clip_staging.c
  src/clip/GLI_ResetClipPipeline.c
  src/device/GLI_DRV_vClearZBufferRegion.c
  src/device/GLI_fn_bSetFullscreenMode.c
  src/driver/GLI_DRV_lGetSizeOfTexture.c
  src/driver/GLI_DRV_vActivateGli.c
  src/driver/GLI_DRV_vCloseDriver.c
  src/driver/GLI_DRV_vGetStats.c
  src/render/GLI_DRV_vAddBlackPolygon.c
  src/render/GLI_DRV_vComputeFogEffect.c
  src/render/GLI_DRV_vNoBlackPolygon.c
  src/render/GLI_DRV_vSetClipWindow.c
  src/render/GLI_DRV_vSetZClip.c
  src/render/GLI_DisableZWriteIfEnabled.c
  src/render/GLI_DrawBlackPolygons.c
  src/render/GLI_EnsureZFuncAlways.c
  src/render/GLI_EnsureZFuncGreaterequal.c
  src/render/GLI_EnsureZWriteEnabled.c
  src/render/GLI_SetBeginSceneOpaqueTextureState.c
  src/render/GLI_UpdateFogParameters.c
  src/texture/GLI_DRV_vDoOpaqueTextureSelection.c
  src/texture/GLI_lBitRunLength.c
  src/texture/GLI_lFindDefinedPixelFormat.c
  src/texture/GLI_lFindFirstSetBit.c
  src/texture/GLI_lGetOrAddDefinedPixelFormat.c
  src/texture/GLI_lMakeBitMask.c
  src/texture/GLI_lPixelFormatMasksMatch3.c
  src/texture/GLI_lPixelFormatMasksMatch4.c
  src/texture/GLI_ulGetTextureMemoryCost.c
  src/texture/GLI_vAnalyzeColorMask.c
  src/texture/GLI_vDerivePixelFormatRecord.c
  src/texture/GLI_vGetSelectedTextureFormat.c
  src/texture/GLI_vSelectPixelFormatForTexture.c
  src/texture/GLI_vTextureLoadError.c
  src/render/hw_shared.c
  src/texture/tex_convert.c)
target_include_directories(GliShared PUBLIC include PRIVATE ${CMAKE_SOURCE_DIR}/Rayman2.exe/include)
target_link_libraries(GliShared PUBLIC r2_common)
