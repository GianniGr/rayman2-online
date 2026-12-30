#if !defined(__PROT_ACT_H__)
#define __PROT_ACT_H__

#include "SPO/HieHand.h"
#include "AI/TypePtr.h"

	#define M_DEFINE_METAACTION(a,b,english,c,dddd,eeee,f) \
		struct tdstNodeInterpret_ * dddd(HIE_tdxHandleToSuperObject, struct tdstNodeInterpret_ *); \
		tducActionReturn eeee(HIE_tdxHandleToSuperObject);
    #include "AI/DefAct.h"
    #undef M_DEFINE_METAACTION

#endif
