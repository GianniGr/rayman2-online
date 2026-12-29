#ifndef GLM_PRIV_H
#define GLM_PRIV_H
/*
 ----------------------------------------------------------------------------------------
  GLM_priv.h : between the modern renderer's files
 ----------------------------------------------------------------------------------------
 */
#include "GliVKvf/GliVKvf.h"

struct GLD_tdstViewportAttributes_;

/* the scene (SCT/SctScene.h) seen through _p_stVpt into the driver's target, outside its rendering */
long GLM_fn_bDrawScene(const GLI_tdstVKHandOver *_p_stFrame, struct GLD_tdstViewportAttributes_ *_p_stVpt);
/* the device closes, idle */
void GLM_fn_vCloseScene(void);

#endif /* GLM_PRIV_H */
