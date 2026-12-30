#ifndef RAYMAN2_GAM_MS_MICRO_H
#define RAYMAN2_GAM_MS_MICRO_H

struct tdstMicro_
{
   void *hMicroMatrix;
   ACP_tdxBool bIsActive;
};

#include "LST/LstDef2.h"
struct HIE_tdstSuperObject_;   /* file scope: the prototypes below name it */

#undef EXTERN
#if !defined(D_Micro_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

typedef struct tdstIndexMicros_ * MIC_tdxHandleToMicro;

#if defined(D_Micro_StructureDefine)

/* 0x411AD0 */
LST2_M_DynamicUseListOf(MIC_tdxHandleToMicro);

typedef struct tdstIndexMicrosList_
{
 LST2_M_DynamicAnchorDeclaration(MIC_tdxHandleToMicro) hMicrosList;
} tdstIndexMicrosList;

typedef struct tdstIndexMicros_
{
 LST2_M_DynamicElementDeclaration(MIC_tdxHandleToMicro)
 SND_tdxHandle lIndex;
 struct tdstEngineObject_ * hMicroObj;
} tdstIndexMicros;

#endif

typedef struct tdstMicro_ * MS_tdxHandleToMicro;

#define C_MSMicro_MinVolume   0
#define C_MSMicro_MaxVolume   127

/* 0x004FF770 */
EXTERN struct tdstIndexMicrosList_ g_stIndexMicrosList;

#include "SND/snddef.h"   /* SND_tdxHandle */
#include "GAM/InitEnum.h"
struct tdstEngineObject_;
/* 0x00411190 */
extern unsigned long fn_ulMicroSizeOf();
extern void fn_vMicroAlloc(struct tdstEngineObject_ *p_stObject);
extern MS_tdxHandleToMicro fn_h_MicroRealAlloc();
extern void fn_vMicroFree(struct tdstEngineObject_ *p_stObject);
extern void fn_vMicroInit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMicroDesinit(struct tdstEngineObject_ *p_stObject,enum tdeObjectTreeInit_ eObjectInit);
extern void fn_vMicroCopyClone(struct tdstEngineObject_ * _p_stObjectDest,struct tdstEngineObject_ * _p_stObjectSrc);

extern ACP_tdxBool fn_bMicroGetActivationFlag(MS_tdxHandleToMicro);

void                fn_vInitMicrosFunction(void); /* 0x00411c20 */
/* 0x00411B80 */
extern void fn_vRemoveAllMicros();

#include "SPO/HieHand.h"
extern void GAM_fn_vChangeCharacterForMicro(HIE_tdxHandleToSuperObject );
/* 0x00411CC0 */
extern struct tdstEngineObject_ * fn_p_stGetFirstEngineObjectInMicroList(void);
/* 0x00411450 */
extern struct tdstEngineObject_ * fn_hReturnHandleMicroFromIndex(SND_tdxHandle lIndex);

#endif
