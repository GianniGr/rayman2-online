#ifndef ZBUFFER_H
#define ZBUFFER_H

extern void GLI_GetZBufferFromViewport(struct GLD_tdstViewportAttributes_ *p_stVpt ,long lOutSizeX,long OutSizeY,float *p_ZBufferOut,long lPitchOutInByte);
extern void GLI_ZBufferClearNearestAndCompareInverted();
extern void GLI_ZBufferCompareRestored();
extern void GLI_ClearZBufferRegion(long lXStart,long lXEnd,long lYStart,long lYEnd);

#endif
