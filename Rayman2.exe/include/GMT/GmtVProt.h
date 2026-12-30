#ifndef GMT_GMTVPROT_H
#define GMT_GMTVPROT_H

GMT_tdxHandleToGameMaterial    __cdecl GMT_fn_hCreateFor3DOS(void);

void                           __cdecl GMT_fn_vDestroyFor3DOS(GMT_tdxHandleToGameMaterial _hOld);

void                           __cdecl GMT_fn_vCopyFor3DOS(GMT_tdxHandleToGameMaterial _hDst,
                                                            GMT_tdxHandleToGameMaterial _hSrc);

#endif
