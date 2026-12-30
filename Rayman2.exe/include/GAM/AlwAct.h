#ifndef RAYMAN2_GAM_ALWACT_H
#define RAYMAN2_GAM_ALWACT_H

#include "GAM.h"

#if defined(D_AlwAct_StructureDefine)

typedef struct tdstAlwaysActiveCharacter_
{
 struct HIE_tdstSuperObject_ *hAlwActSuperObject;
 LST2_M_DynamicElementDeclaration(tdxHandleToAlwaysActiveCharacterNode)
} tdstAlwaysActiveCharacter;

static __inline void fn_vSetCharacterInAlwaysActiveCharacterNode(tdxHandleToAlwaysActiveCharacterNode hCharNode,HIE_tdxHandleToSuperObject hCharacter)
{
	tdstAlwaysActiveCharacter *p_stCharNode;

	p_stCharNode = (tdstAlwaysActiveCharacter *)hCharNode;
	p_stCharNode->hAlwActSuperObject = hCharacter;
}

#endif

HIE_tdxHandleToSuperObject fn_hGetCharacterInAlwaysActiveCharacterNode(tdxHandleToAlwaysActiveCharacterNode hCharNode);

extern ACP_tdxBool fn_bGetIfCharacterIsInAlwaysActiveCharacterList(HIE_tdxHandleToSuperObject hCharacter);

tdxHandleToAlwaysActiveCharacterNode fn_hGetFirstAlwaysActiveCharNode(void);

tdxHandleToAlwaysActiveCharacterNode fn_hGetNextAlwaysActiveCharNode(tdxHandleToAlwaysActiveCharacterNode hCharNode);

#define M_ForEachAlwaysActiveCharacterNode(_hCharNode,_i) \
for														\
(														\
	_i=0,(_hCharNode)=fn_hGetFirstAlwaysActiveCharNode();		\
	_hCharNode;									\
	_i++,(_hCharNode)=fn_hGetNextAlwaysActiveCharNode(_hCharNode)			\
)

#endif
