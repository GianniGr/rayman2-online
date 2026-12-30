#if !defined(__PROT_KEY_H__)
#define __PROT_KEY_H__

#include "SPO/HieHand.h"

    #define M_DEFINE_KEYWORD(a,b,english,c,dddd,e,f)  struct tdstNodeInterpret_ * dddd(HIE_tdxHandleToSuperObject, struct tdstNodeInterpret_ *, struct tdstGetSetParam_ *);
    #include "AI/DefKey.h"
    #undef M_DEFINE_KEYWORD

#endif
