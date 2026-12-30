#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"

#define M_ZList ((GLI_tdstZListe *)GLI_BIG_GLOBALS->p_TheZListe)

void __cdecl GLI_DRV_xClearViewingList(void)
{
    unsigned long i;

    if (M_ZList != NULL) {
        M_ZList->p_ucAllocCursor = M_ZList->p_ucAllocBase;
        M_ZList->p_stNodeCursor = M_ZList->a_stNode;
        for (i = 0; i < GLI_C_lZListeNbSelectors; i++) {
            M_ZList->a_lMinBucket[i] = GLI_C_lZListeNbBuckets;
            M_ZList->a_lMaxBucket[i] = 0;
        }
    }
}

#undef M_ZList
