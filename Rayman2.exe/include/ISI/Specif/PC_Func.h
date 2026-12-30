#ifndef ISI_SPECIF_PC_FUNC_H
#define ISI_SPECIF_PC_FUNC_H

ACP_tdxHandleToRadiosity ISI_fn_hCreateISI(ACP_tdxIndex xNbLOD);

ISI_tdstColor *ISI_fn_hCreateISILOD(ACP_tdxHandleToRadiosity hRLI, ACP_tdxIndex xLOD, ACP_tdxIndex xNbVertices);

ISI_tdstColor *ISI_fn_dGetVertexRLILOD(ACP_tdxHandleToRadiosity hRLI, ACP_tdxIndex xLOD);

ACP_tdxIndex __cdecl ISI_fn_xGetNbVertexRLILOD(ACP_tdxHandleToRadiosity hRLI, ACP_tdxIndex xLOD);

void ISI_ColISIToGEO(float *pfDst, const short *psSrc, long lCount);   /* 0x00431400 */

void ISI_ColGEOToISI(short *psDst, const float *pfSrc, long lCount);

/* 0x004315A0 */
ACP_tdxIndex ISI_fn_xGetNbLOD(ACP_tdxHandleToRadiosity hRLI);

/* 0x004311B0 */
void ISI_fn_vFreeISI(ACP_tdxHandleToRadiosity hRLI);

typedef struct ISI_tdstLODRLI_
{
    ACP_tdxIndex   xNbVertices;
    ISI_tdstColor *d_stVertexColor;
} ISI_tdstLODRLI;

typedef struct ISI_tdstRLI_
{
    ACP_tdxIndex    xNbLOD;
    ISI_tdstLODRLI *d_stLODRLI;
} ISI_tdstRLI;

#define ISI_M_p_stGetRLI(_hRLI)	((ISI_tdstRLI *)(_hRLI))

#endif
