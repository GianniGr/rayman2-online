#include <ctype.h>
#include <string.h>

#include "AI.h"
#include "AI/ActConst.h"
#include "AI/CFast.h"
#include "AI/ConvAct.h"
#include "AI/Action.h"
#include "AI/ProtAct.h"
#include "AI/ActParam.h"
#include "GAM.h"

#include "AI/ConvCst.h"

/* 0x00481120 */
tdstNodeInterpret *__cdecl fn_p_stDefaultActionInit(HIE_tdxHandleToSuperObject p_SuperObjPerso,
                                                       tdstNodeInterpret *p_stTree)
{
  char *szTypeParam=NULL;
  unsigned char ucNbParam=0;
  enum tdeMetaActionId_ eMetaActionId=M_eMetaActionIdInterpret(p_stTree-1);
  szTypeParam=szGetMetaActionTypeInParamFromId(eMetaActionId);
  ucNbParam= (unsigned char) strlen(szTypeParam);

  if (ucNbParam!=0)
  {
    tdstGetSetParam stParam;
    char cType;
    unsigned char ucParam=0;

    for (ucParam=0;ucParam<ucNbParam;ucParam++)
    {
      M_EvalNextParameter(&stParam);

      cType=(char) toupper(szTypeParam[ucParam]);

      if (cType==STRING1_TO_CHAR(C_LONG_PARAM))
      {
        M_Verify2TypesOfParamAction(&stParam, E_vt_Integer,E_vt_Float);
        fn_vSetActionParamlValue(ucParam, p_SuperObjPerso, M_ReturnParam_lValue(&stParam));
      }

      else if (cType==STRING1_TO_CHAR(C_REAL_PARAM))
      {
        M_Verify2TypesOfParamAction(&stParam, E_vt_Integer,E_vt_Float);
        fn_vSetActionParamxValue(ucParam, p_SuperObjPerso, M_ReturnParam_xValue(&stParam));
      }

      else if (cType==STRING1_TO_CHAR(C_VECTOR_PARAM))
      {
        M_VerifyTypeOfParamAction(&stParam, E_vt_Vector);
        fn_vSetActionParamp_stVertex(ucParam, p_SuperObjPerso, &M_GetSetParam_stVertexValue(&stParam));
      }

      else if (cType==STRING1_TO_CHAR(C_ACTION_PARAM))
      {
        M_VerifyTypeOfParamAction(&stParam, E_vt_Action);
        fn_vSetActionParamStateValue(ucParam, p_SuperObjPerso, M_GetSetParam_ActionValue(&stParam));
      }
    }
  }
  return p_stTree;
}
