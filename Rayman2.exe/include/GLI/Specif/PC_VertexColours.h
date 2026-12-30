#ifndef GLI_SPECIF_PC_VERTEXCOLOURS_H
#define GLI_SPECIF_PC_VERTEXCOLOURS_H

struct GLI_tdstInternalGlobalValuesFor3dEngine_;
void GLI_vSerialComputeVertexColorIndexedNoAlpha(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stThis, short sCount, short *psIdx);       /* 0x0042D520 */

void GLI_vSerialComputeVertexColor2NoAlpha(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stThis, short sCount);                     /* 0x0042D680 */

void GLI_vSerialComputeVertexColorIndexedAlpha(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stThis, short sCount, short *psIdx);    /* 0x0042D7D0 */

void GLI_vSerialComputeVertexColor2Alpha(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stThis, short sCount);                  /* 0x0042D940 */

#endif
