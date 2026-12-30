#ifndef SAI_SAI_SAVE_H
#define SAI_SAI_SAVE_H

unsigned char __cdecl SAI_fn_ucSaveAllGameTableValues(
    SAI_tdstInternalStructure *p_stInternalStructure, char *_p_cFileName, SAI_tdeFlags _eFlags);

unsigned char __cdecl SAI_fn_ucLoadAllGameTableValues(
    SAI_tdstInternalStructure *p_stInternalStructure, char *_p_cFileName, SAI_tdeFlags _eFlags);

#endif
