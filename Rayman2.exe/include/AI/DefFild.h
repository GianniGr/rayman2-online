#if !defined(M_DEFINE_FIELD)
#error You should define M_DEFINE_FIELD accordingly before including this file !
#endif

#include "AI/Specif/AIOption.h"

    M_DEFINE_FIELD(eField_Position           ,"Position"            ,"Position"         ,"Position"         , eFieldType_Vector , fn_ucGetFieldPosition, fn_ucSetFieldDefaultFunction)

    M_DEFINE_FIELD(eField_Orientation        ,"Orientation"         ,"Orientation"      ,"Orientation"       , eFieldType_Vector , fn_ucGetFieldOrientation, fn_ucSetFieldOrientation)
    M_DEFINE_FIELD(eField_Speed              ,"Speed"               ,"Speed"            ,"Speed"             , eFieldType_Vector , fn_ucGetFieldSpeed, fn_ucSetFieldDefaultFunction)
    M_DEFINE_FIELD(eField_NormSpeed          ,"NormSpeed"           ,"NormSpeed"        ,"NormSpeed"        , eFieldType_Float  , fn_ucGetFieldNormSpeed, fn_ucSetFieldDefaultFunction)

	M_DEFINE_FIELD(eField_AbsoluteAxisX      ,"AxeXEnAbsolu"        ,"AbsoluteAxisX"    ,"AbsoluteAxisX"     , eFieldType_Vector , fn_ucGetFieldAbsoluteAxisX, fn_ucSetFieldDefaultFunction)
    M_DEFINE_FIELD(eField_AbsoluteAxisY      ,"AxeYEnAbsolu"        ,"AbsoluteAxisY"    ,"AbsoluteAxisY"     , eFieldType_Vector , fn_ucGetFieldAbsoluteAxisY, fn_ucSetFieldDefaultFunction)
    M_DEFINE_FIELD(eField_AbsoluteAxisZ      ,"AxeZEnAbsolu"        ,"AbsoluteAxisZ"    ,"AbsoluteAxisZ"     , eFieldType_Vector , fn_ucGetFieldAbsoluteAxisZ, fn_ucSetFieldDefaultFunction)

    M_DEFINE_FIELD(eField_PrevComportIntell  ,"ComportIntelPrec"    ,"PrevComportIntell","PrevComportIntell" , eFieldType_Comport, fn_ucGetFieldPrevComportIntell, fn_ucSetFieldDefaultFunction)
    M_DEFINE_FIELD(eField_PrevComportReflex  ,"ComportReflexePrec"  ,"PrevComportReflex","PrevComportReflex" , eFieldType_Comport, fn_ucGetFieldPrevComportReflex, fn_ucSetFieldDefaultFunction)

	M_DEFINE_FIELD(eField_ShadowScaleX       ,"ShadowScaleX"        ,"ShadowScaleX"     ,"ShadowScaleX"     , eFieldType_Float  , fn_ucGetFieldShadowScaleX, fn_ucSetFieldShadowScaleX)
	M_DEFINE_FIELD(eField_ShadowScaleY       ,"ShadowScaleY"        ,"ShadowScaleY"     ,"ShadowScaleY"     , eFieldType_Float  , fn_ucGetFieldShadowScaleY, fn_ucSetFieldShadowScaleY)

	M_DEFINE_FIELD(AI_PC_C_FieldPadGlobalVector    ,""  ,""  ,""  , eFieldType_Vector , fn_ucGetFieldPadGlobalVector, fn_ucSetFieldPadGlobalVector)
	M_DEFINE_FIELD(AI_PC_C_FieldPadHorizontalAxis  ,""  ,""  ,""  , eFieldType_Integer, fn_ucGetFieldPadHorizontalAxis, fn_ucSetFieldPadHorizontalAxis)
	M_DEFINE_FIELD(AI_PC_C_FieldPadVerticalAxis    ,""  ,""  ,""  , eFieldType_Integer, fn_ucGetFieldPadVerticalAxis, fn_ucSetFieldPadVerticalAxis)
	M_DEFINE_FIELD(AI_PC_C_FieldPadAnalogForce     ,""  ,""  ,""  , eFieldType_Float  , fn_ucGetFieldPadAnalogForce, fn_ucSetFieldPadAnalogForce)
	M_DEFINE_FIELD(AI_PC_C_FieldPadTrueAnalogForce ,""  ,""  ,""  , eFieldType_Float  , fn_ucGetFieldPadTrueAnalogForce, fn_ucSetFieldPadTrueAnalogForce)
	M_DEFINE_FIELD(AI_PC_C_FieldPadRotationAngle   ,""  ,""  ,""  , eFieldType_Float  , fn_ucGetFieldPadRotationAngle, fn_ucSetFieldPadRotationAngle)
	M_DEFINE_FIELD(AI_PC_C_FieldPadSector          ,""  ,""  ,""  , eFieldType_Integer, fn_ucGetFieldPadSector, fn_ucSetFieldPadSector)

#if defined(M_DEFINE_FIELD)
#undef M_DEFINE_FIELD
#endif
