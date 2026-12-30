#if !defined(__PROT_FUNC_H__)
#define __PROT_FUNC_H__

#include "SPO/HieHand.h"

    #define M_DEFINE_FUNCTION(a,b,english,c,dddd,e,f,g) struct tdstNodeInterpret_ * dddd(HIE_tdxHandleToSuperObject, struct tdstNodeInterpret_ *, struct tdstGetSetParam_ *);
    #include "AI/DefFunc.h"
    #undef M_DEFINE_FUNCTION

#endif
