#if !defined(__PROT_COND_H__)
#define __PROT_COND_H__

#include "SPO/HieHand.h"

    #define M_DEFINE_CONDITION(a,b,english,c,dddd,e,f)  struct tdstNodeInterpret_ * dddd(HIE_tdxHandleToSuperObject, struct tdstNodeInterpret_ *, long *);
    #include "AI/DefCond.h"
    #undef M_DEFINE_CONDITION

#endif
