#include "GLI/matstack.h"
#include "MTH/MTH3D.h"

POS_tdstCompletePosition g_aDEF_stMatrixStack [ GLI_C_lMaxMatrixInStack ] ;
long                     g_lNbMatrixInStack ;

/* 0x00506b00 */
POS_tdstCompletePosition *g_p_stCurrentMatrix;

void GLI_xInitMatrixStack ( void )
{
    short i;

    g_lNbMatrixInStack = 0;
    for ( i = 0 ; i < GLI_C_lMaxMatrixInStack ; i++ )
    {
        MTH3D_M_vNullVector(&g_aDEF_stMatrixStack[i].stTranslationVectorPriv);
        MTH3D_M_vSetIdentityMatrix(&g_aDEF_stMatrixStack[i].stRotationMatrixPriv);
        MTH3D_M_vSetIdentityMatrix(&g_aDEF_stMatrixStack[i].stTransformMatrixPriv);
        g_aDEF_stMatrixStack[i].ulType = POS_C_ulIdentityMatrixFlag;
    }
    g_p_stCurrentMatrix = &g_aDEF_stMatrixStack[g_lNbMatrixInStack];
    g_lNbMatrixInStack++;
}
