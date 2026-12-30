#if !defined(__PROT_FILD_H__)
#define __PROT_FILD_H__

#include "SPO/HieHand.h"

	#define M_DEFINE_FIELD(a,b,english,c,d,eeee,ffff) \
		unsigned char eeee(HIE_tdxHandleToSuperObject, struct tdstGetSetParam_ *); \
		unsigned char ffff(HIE_tdxHandleToSuperObject, struct tdstGetSetParam_ *);
    #include "AI/DefFild.h"
    #undef M_DEFINE_FIELD

	#define M_DEFINE_FIELD_TYPE(a,b,cccc,dddd) \
		void cccc(struct tdstGetSetParam_ *); \
		void dddd(struct tdstGetSetParam_ *);
	#include "AI/FildType.h"
    #undef M_DEFINE_FIELD_TYPE

#endif
