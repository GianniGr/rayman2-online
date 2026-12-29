#ifndef GLIMODERN_H
#define GLIMODERN_H
/*
 ----------------------------------------------------------------------------------------
  GliModern.h : the modern renderer (docs/PLAN.md "Modern renderer"), as the engine sees it.

  The engine walks and sends the main view as always; between the two marks the Vulkan
  driver draws none of it. At the end mark the renderer draws the scene in the driver's
  frame, and the driver goes on with what comes on top (counters, menus).
 ----------------------------------------------------------------------------------------
*/

/* asked for (Port Options, ubi.ini ModernGraphics; R2_MODERN in the environment goes first), the Vulkan driver runs and its device
   has what it needs */
long GLM_fn_bIsOn(void);
/* a level is loaded: what its first picture needs is made now, not in that frame */
void GLM_fn_vLevelLoaded(void);
/* the marks around the world, which fills the clip window of _p_stVpt (smaller with the cinema
   bars); bShown 0: a draw no flip shows (its picture is left out) */
struct GLD_tdstViewportAttributes_;
void GLM_fn_vBeginWorld(void);
void GLM_fn_vSetDriverDraws(long bOn);
void GLM_fn_vEndWorld(struct GLD_tdstViewportAttributes_ *_p_stVpt, long bShown);

#endif /* GLIMODERN_H */
