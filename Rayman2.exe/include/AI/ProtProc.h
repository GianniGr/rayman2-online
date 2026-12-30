#if !defined(__PROT_PROC_H__)
#define __PROT_PROC_H__

#include "SPO/HieHand.h"

	#define M_DEFINE_PROCEDURE(a,b,english,c,dddd,e,f)  struct tdstNodeInterpret_ * dddd(HIE_tdxHandleToSuperObject, struct tdstNodeInterpret_ *);
	#include "AI/DefProc.h"
	#undef M_DEFINE_PROCEDURE

#endif
