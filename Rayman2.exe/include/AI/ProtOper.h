#if !defined(__PROT_OPER_H__)
#define __PROT_OPER_H__

#include "SPO/HieHand.h"

	#define M_DEFINE_OPERATOR(a,b,c,dddd,e,f) struct tdstNodeInterpret_ * dddd(HIE_tdxHandleToSuperObject, struct tdstNodeInterpret_ *, struct tdstGetSetParam_ *);
    #include "AI/DefOper.h"
	#undef M_DEFINE_OPERATOR

#endif
