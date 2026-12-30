#ifndef MTH2D_H
#define MTH2D_H

#include <math.h>
#include <stdio.h>
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"

typedef struct MTH2D_tdstVector_
{
    MTH_tdxReal xX;
    MTH_tdxReal xY;
} MTH2D_tdstVector;

typedef struct MTH2D_tdstMatrix_
{
    MTH2D_tdstVector stCol_0;
    MTH2D_tdstVector stCol_1;
} MTH2D_tdstMatrix;

#define MTH2D_M_vAddVector( VectDest, VectA, VectB)                             \
       {        (VectDest)->xX = MTH_M_xAdd((VectA)->xX, (VectB)->xX);          \
                (VectDest)->xY = MTH_M_xAdd((VectA)->xY, (VectB)->xY); }

#define MTH2D_M_vSubVector( VectDest, VectA, VectB)                             \
        {       (VectDest)->xX = MTH_M_xSub((VectA)->xX, (VectB)->xX);          \
                (VectDest)->xY = MTH_M_xSub((VectA)->xY, (VectB)->xY); }

#define MTH2D_M_vNegVector( VectDest, VectA)                                    \
        {       (VectDest)->xX = MTH_M_xNeg( (VectA)->xX );                     \
                (VectDest)->xY = MTH_M_xNeg( (VectA)->xY ); }

#define MTH2D_M_bEqualVector( VectA, VectB)                                             \
                (                                                                       \
                     (MTH_M_bEqual((VectA)->xX, (VectB)->xX)) &&                        \
                     (MTH_M_bEqual((VectA)->xY, (VectB)->xY))                           \
                )

#define MTH2D_M_vAddScalarVector( VectDest, a, VectA)   \
  {                                                     \
    (VectDest)->xX = MTH_M_xAdd((VectA)->xX, (a));      \
    (VectDest)->xY = MTH_M_xAdd((VectA)->xY, (a));      \
  }

#define MTH2D_M_vSubScalarVector( VectDest, a, VectA)   \
  {                                                     \
    (VectDest)->xX = MTH_M_xSub((VectA)->xX, (a));      \
    (VectDest)->xY = MTH_M_xSub((VectA)->xY, (a));      \
  }

#define MTH2D_M_vMulScalarVector( VectDest, a, VectA)                   \
        {       (VectDest)->xX = MTH_M_xMul((a), (VectA)->xX);          \
                (VectDest)->xY = MTH_M_xMul((a), (VectA)->xY); }

#define MTH2D_M_vDivScalarVector( VectDest, VectA, a)                   \
        {       (VectDest)->xX = MTH_M_xDiv((VectA)->xX, (a));          \
                (VectDest)->xY = MTH_M_xDiv((VectA)->xY, (a)); }

#define MTH2D_M_xDotProductVector( VectA, VectB)                                \
                MTH_M_xAdd(                                                     \
                MTH_M_xMul((VectA)->xX, (VectB)->xX),                           \
            MTH_M_xMul((VectA)->xY, (VectB)->xY)                                \
                        )

#define MTH2D_M_xSqrVector( VectA)                                                              \
                MTH_M_xAdd(                                                                     \
                MTH_M_xSqr((VectA)->xX),                                                        \
            MTH_M_xSqr((VectA)->xY)                                                             \
                        )

#define MTH2D_M_xNormVector( VectA )                                                    \
                        MTH_M_xSqrt( MTH2D_M_xSqrVector( VectA ) )

#define MTH2D_M_xInvNormVector( VectA )                                                 \
                        MTH_M_xInvSqrt( MTH2D_M_xSqrVector( VectA ) )

#define MTH2D_M_xVectorGapSqr(VectA, VectB)                                     \
                        (MTH_M_xSqrAddSqr(                                      \
             MTH_M_xSub( (VectA)->xX, (VectB)->xX),                             \
             MTH_M_xSub( (VectA)->xY, (VectB)->xY) ) )

#define MTH2D_M_xVectorGap(VectA, VectB)                                                \
                        (MTH_M_xSqrt( MTH2D_M_xVectorGapSqr(VectA, VectB) ))

#define MTH2D_M_vFillVector( VectDest, a)                                               \
        {               (VectDest)->xX = (a);                                           \
                        (VectDest)->xY = (a); }

#define MTH2D_M_vNormalizeVector(VectDest, VectA)                               \
                {                                                               \
         MTH_tdxReal inv_norm;                                                  \
         inv_norm= MTH2D_M_xInvNormVector( VectA);                              \
         MTH2D_M_vMulScalarVector(VectDest, inv_norm, VectA );                  \
         }

#define MTH2D_M_vGetVectorElements( Vx, Vy, VectA)                              \
        {       *Vx = (VectA)->xX;                                              \
                *Vy = (VectA)->xY; }

#define MTH2D_M_vSetVectorElements( VectDest, Vx, Vy)                   \
        {               (VectDest)->xX = (Vx);                          \
                        (VectDest)->xY = (Vy); }

#define MTH2D_M_xGetXofVector( VectA )                                                  \
                        (VectA)->xX

#define MTH2D_M_vSetXofVector( VectDest, Vx)                                    \
                {       (VectDest)->xX = (Vx); }

#define MTH2D_M_xGetYofVector( VectA )                                                  \
                        (VectA)->xY

#define MTH2D_M_vSetYofVector( VectDest, Vy)                                    \
                {       (VectDest)->xY = (Vy); }

#define MTH2D_M_vCopyVector( VectDest, VectA)                                   \
                { memcpy(VectDest, VectA, sizeof(MTH2D_tdstVector)); }

#define MTH2D_M_vNullVector( VectDest)                                                  \
                {       (VectDest)->xX = MTH_C_ZERO;                                    \
                        (VectDest)->xY = MTH_C_ZERO; }

#define MTH2D_M_vScaleVector( VectDest, VectA, VectB )                          \
                {       (VectDest)->xX = MTH_M_xMul( (VectA)->xX, (VectB)->xX); \
                        (VectDest)->xY = MTH_M_xMul( (VectA)->xY, (VectB)->xY); }

#define MTH2D_M_vMiddleVector( VectDest, VectA, VectB )                         \
                {       MTH2D_M_vAddVector( VectDest, VectA, VectB );           \
                        MTH2D_M_vMulScalarVector( VectDest, MTH_C_Inv2 , VectDest); }

#define MTH2D_M_vLinearInterpolVector( VectDest, VectA, VectB, t)       \
                {       (VectDest)->xX= MTH_M_xLinearInterpol( (VectA)->xX, (VectB)->xX, (t) ); \
                        (VectDest)->xY= MTH_M_xLinearInterpol( (VectA)->xY, (VectB)->xY, (t) ); }

#define MTH2D_M_vMaxVector( VectDest, VectA, VectB)     \
                {       (VectDest)->xX= MTH_M_xMax( (VectA)->xX, (VectB)->xX ); \
                        (VectDest)->xY= MTH_M_xMax( (VectA)->xY, (VectB)->xY ); }

#define MTH2D_M_vMinVector( VectDest, VectA, VectB)     \
                {       (VectDest)->xX= MTH_M_xMin( (VectA)->xX, (VectB)->xX ); \
                        (VectDest)->xY= MTH_M_xMin( (VectA)->xY, (VectB)->xY ); }

#define MTH2D_M_bIsNullVector( VectA )  \
                ( MTH_M_bEqualZero((VectA)->xX) && MTH_M_bEqualZero((VectA)->xY) )

#define MTH2D_M_vMulAddVector( VectDest, x,  VectA, VectB)                                      \
        {       (VectDest)->xX = MTH_M_xAdd(MTH_M_xMul((x),(VectA)->xX) , (VectB)->xX);         \
                (VectDest)->xY = MTH_M_xAdd(MTH_M_xMul((x),(VectA)->xY), (VectB)->xY); }

#define MTH2D_M_vMullAddVector  MTH2D_M_vMulAddVector

#define MTH2D_M_vSetBaseIVector( VectDest )     \
 {      (VectDest)->xX = MTH_C_ONE;             \
        (VectDest)->xY = MTH_C_ZERO;            \
 }

#define MTH2D_M_vSetBaseJVector( VectDest )     \
 {      (VectDest)->xX = MTH_C_ZERO;            \
        (VectDest)->xY = MTH_C_ONE;             \
 }

#define MTH2D_M_vCopyMatrix( MatDest, MatA)                                                     \
                 {      memcpy(MatDest, MatA, sizeof(MTH2D_tdstMatrix)); }

#define MTH2D_M_vAddMatrix( MatDest, MatA, MatB)                                \
        {          MTH2D_M_vAddVector( &((MatDest)->stCol_0),                   \
                                &((MatA)->stCol_0), &((MatB)->stCol_0));        \
                   MTH2D_M_vAddVector( &((MatDest)->stCol_1),                   \
                               &((MatA)->stCol_1), &((MatB)->stCol_1)); }

#define MTH2D_M_vSubMatrix( MatDest, MatA, MatB)                                \
        {          MTH2D_M_vSubVector( &((MatDest)->stCol_0),                   \
                                &((MatA)->stCol_0), &((MatB)->stCol_0));        \
                   MTH2D_M_vSubVector( &((MatDest)->stCol_1),                   \
                               &((MatA)->stCol_1), &((MatB)->stCol_1)); }

#define MTH2D_M_vNegMatrix( MatDest, MatA)                                      \
        {          MTH2D_M_vNegVector( &((MatDest)->stCol_0),                   \
                                &((MatA)->stCol_0));                            \
                   MTH2D_M_vNegVector( &((MatDest)->stCol_1),                   \
                               &((MatA)->stCol_1)); }

#define MTH2D_M_vMulMatrixMatrixWithoutBuffer(MatDest, MatA, MatB)      \
        {               (MatDest)->stCol_0.xX =  MTH_M_xMulAddMul(              \
                (MatA)->stCol_0.xX, (MatB)->stCol_0.xX,                         \
                (MatA)->stCol_1.xX, (MatB)->stCol_0.xY );                       \
            (MatDest)->stCol_0.xY =  MTH_M_xMulAddMul(                          \
                (MatA)->stCol_0.xY, (MatB)->stCol_0.xX,                         \
                (MatA)->stCol_1.xY, (MatB)->stCol_0.xY );                       \
                    (MatDest)->stCol_1.xX =  MTH_M_xMulAddMul(                  \
                (MatA)->stCol_0.xX, (MatB)->stCol_1.xX,                         \
                (MatA)->stCol_1.xX, (MatB)->stCol_1.xY );                       \
                    (MatDest)->stCol_1.xY =  MTH_M_xMulAddMul(                  \
                (MatA)->stCol_0.xY, (MatB)->stCol_1.xX,                         \
                (MatA)->stCol_1.xY, (MatB)->stCol_1.xY ); }

#define MTH2D_M_vMulMatrixMatrix(Mat_Dest, Mat_A, Mat_B)                \
                        if( (Mat_Dest==Mat_A) || (Mat_Dest==Mat_B) )    \
            {                                                           \
              MTH2D_tdstMatrix Mtemp;                                   \
                                                                        \
              MTH2D_M_vMulMatrixMatrixWithoutBuffer(                    \
                                        &Mtemp, Mat_A, Mat_B);          \
              MTH2D_M_vCopyMatrix( Mat_Dest, &Mtemp);                   \
            }                                                           \
            else                                                        \
            {                                                           \
             MTH2D_M_vMulMatrixMatrixWithoutBuffer(Mat_Dest,            \
                                        Mat_A,  Mat_B);                 \
             }

#define MTH2D_M_vMulScalarMatrix(MatDest, a, MatA)                              \
                {       MTH2D_M_vMulScalarVector( &((MatDest)->stCol_0),        \
                                        (a), &((MatA)->stCol_0));               \
                        MTH2D_M_vMulScalarVector( &((MatDest)->stCol_1),        \
                                                  (a), &((MatA)->stCol_1)); }

#define MTH2D_M_vDivScalarMatrix(MatDest, MatA, a)                              \
                {       MTH2D_M_vDivScalarVector( &((MatDest)->stCol_0),        \
                                        &((MatA)->stCol_0), (a));               \
                        MTH2D_M_vDivScalarVector( &((MatDest)->stCol_1),        \
                                                  &((MatA)->stCol_1), (a)); }

#define MTH2D_M_vSqrMatrix(MatDest, MatA)                                               \
                { MTH2D_M_vMulMatrixMatrix( MatDest, MatA, MatA); }

#define MTH2D_M_vTranspMatrixWithoutBuffer(MatDest, MatA)               \
        {   (MatDest)->stCol_0.xX = (MatA)->stCol_0.xX;                 \
            (MatDest)->stCol_0.xY = (MatA)->stCol_1.xX;                 \
            (MatDest)->stCol_1.xX = (MatA)->stCol_0.xY;                 \
            (MatDest)->stCol_1.xY = (MatA)->stCol_1.xY; }

#define MTH2D_M_vTranpMatrixWithoutBuffer MTH2D_M_vTranspMatrixWithoutBuffer

#define MTH2D_M_vTranspMatrix(Mat_Dest, Mat_A)                          \
                        if( Mat_Dest==Mat_A )                           \
            {                                                           \
              MTH2D_tdstMatrix Mtemp;                                   \
                                                                        \
              MTH2D_M_vTranspMatrixWithoutBuffer(&Mtemp, Mat_A);                \
              MTH2D_M_vCopyMatrix( Mat_Dest, &Mtemp);                   \
            }                                                           \
            else                                                        \
            {                                                           \
             MTH2D_M_vTranspMatrixWithoutBuffer(Mat_Dest, Mat_A);       \
            }

#define MTH2D_M_vTranpMatrix  MTH2D_M_vTranspMatrix

#define MTH2D_M_xTraceMatrix(MatA)                                      \
          MTH_M_xAdd((MatA)->stCol_0.xX, (MatA)->stCol_1.xY)

#define MTH2D_M_vSetIdentityMatrix(MatDest)                             \
        {               (MatDest)->stCol_0.xX = MTH_C_ONE;              \
            (MatDest)->stCol_0.xY = MTH_C_ZERO;                         \
            (MatDest)->stCol_1.xX = MTH_C_ZERO;                         \
            (MatDest)->stCol_1.xY = MTH_C_ONE; }

#define MTH2D_M_bEqualMatrix(MatA, MatB)                                \
                        (                                               \
            MTH_M_bEqual( (MatA)->stCol_0.xX, (MatB)->stCol_0.xX) &&    \
            MTH_M_bEqual( (MatA)->stCol_0.xY, (MatB)->stCol_0.xY) &&    \
            MTH_M_bEqual( (MatA)->stCol_1.xX, (MatB)->stCol_1.xX) &&    \
            MTH_M_bEqual( (MatA)->stCol_1.xY, (MatB)->stCol_1.xY)       \
            )

#define MTH2D_M_bMatchMatrix(MatA, MatB, eps)                                           \
                        (                                                               \
            MTH_M_bEqualWithEpsilon( (MatA)->stCol_0.xX, (MatB)->stCol_0.xX, eps) &&    \
            MTH_M_bEqualWithEpsilon( (MatA)->stCol_0.xY, (MatB)->stCol_0.xY, eps) &&    \
            MTH_M_bEqualWithEpsilon( (MatA)->stCol_1.xX, (MatB)->stCol_1.xX, eps) &&    \
            MTH_M_bEqualWithEpsilon( (MatA)->stCol_1.xY, (MatB)->stCol_1.xY, eps) &&    \
            )

#define MTH2D_M_vFillMatrix(MatDest, a)               \
           {    (MatDest)->stCol_0.xX = (a);          \
            (MatDest)->stCol_0.xY = (a);              \
            (MatDest)->stCol_1.xX = (a);              \
            (MatDest)->stCol_1.xY = (a); }

#define MTH2D_M_xDetMatrix(MatA)                                        \
                MTH_M_xSub(                                             \
                MTH_M_xMul( (MatA)->stCol_0.xX, (MatA)->stCol_1.xY ),   \
                MTH_M_xMul( (MatA)->stCol_0.xY, (MatA)->stCol_1.xX ))

#define MTH2D_M_vInverMatrix(MatDest, MatA)                                             \
        {                                                                               \
            MTH2D_tdstMatrix MatTmp;                                                    \
            MTH_tdxReal det;                                                            \
            MatTmp.stCol_0.xX = (MatA)->stCol_1.xY;                                     \
            MatTmp.stCol_0.xY = MTH_M_xNeg( (MatA)->stCol_0.xY );                       \
            MatTmp.stCol_1.xX = MTH_M_xNeg( (MatA)->stCol_1.xX );                       \
            MatTmp.stCol_1.xY = (MatA)->stCol_0.xX;                                     \
            det=MTH2D_M_xDetMatrix( MatA );                                             \
            MTH2D_M_vDivScalarMatrix(MatDest, &(MatTmp), det );                         \
            }

#define MTH2D_M_vGetMatrixColumnElements( Vx, Vy, col, MatA)  \
     if( col==0 )                                             \
       { *Vx= (MatA)->stCol_0.xX; *Vy= (MatA)->stCol_0.xY; }  \
     else                                                     \
       { *Vx= (MatA)->stCol_1.xX; *Vy= (MatA)->stCol_1.xY; }

#define MTH2D_M_vSetMatrixColumnElements( MatDest, Vx, Vy, col)      \
     if( col==0 )                                                    \
       {(MatDest)->stCol_0.xX= (Vx); (MatDest)->stCol_0.xY= (Vy); }  \
      else                                                           \
       {(MatDest)->stCol_1.xX= (Vx); (MatDest)->stCol_1.xY= (Vy); }

#define MTH2D_M_xGetMatrixElement( lin, col, MatA)                      \
        ( col==0 ) ?                                                    \
             ( lin==0 ? (MatA)->stCol_0.xX : (MatA)->stCol_0.xY) :      \
             ( lin==0 ? (MatA)->stCol_1.xX : (MatA)->stCol_1.xY)

#define MTH2D_M_vSetMatrixElement( MatDest, a, lin, col)                                \
            if( col==0 )                                                                \
            { if(lin==0){(MatDest)->stCol_0.xX=(a);}else{(MatDest)->stCol_0.xY=(a);}}   \
            else                                                                        \
            { if(lin==0){(MatDest)->stCol_1.xX=(a);}else{(MatDest)->stCol_1.xY=(a);}}

#define MTH2D_M_vMulMatrixVectorWithoutBuffer( VectDest, MatA, VectA)           \
        {     (VectDest)->xX = MTH_M_xAdd(                                      \
                                MTH_M_xMul( (MatA)->stCol_0.xX, (VectA)->xX),   \
                        MTH_M_xMul( (MatA)->stCol_1.xX, (VectA)->xY));          \
             (VectDest)->xY = MTH_M_xAdd(                                       \
                                MTH_M_xMul( (MatA)->stCol_0.xY, (VectA)->xX),   \
                        MTH_M_xMul( (MatA)->stCol_1.xY, (VectA)->xY)); }

#define MTH2D_M_vMulMatrixVector( VectDest, MatA, VectA)                        \
        if( VectA==VectDest )                                                   \
        {                                                                       \
          MTH2D_tdstVector Vtmp;                                                \
                                                                                \
          MTH2D_M_vCopyVector( &Vtmp, VectA);                                   \
          MTH2D_M_vMulMatrixVectorWithoutBuffer( VectDest, MatA, &Vtmp);        \
        }                                                                       \
        else                                                                    \
        {                                                                       \
          MTH2D_M_vMulMatrixVectorWithoutBuffer( VectDest, MatA, VectA);        \
        }

#define MTH2D_M_vGetColumnInMatrix( VectDest, MatA, col )       \
                        if( col==0 )                            \
            { (VectDest)->xX=(MatA)->stCol_0.xX;                \
              (VectDest)->xY=(MatA)->stCol_0.xY; }              \
            else                                                \
            { (VectDest)->xX=(MatA)->stCol_1.xX;                \
              (VectDest)->xY=(MatA)->stCol_1.xY; }

#define MTH2D_M_vSetColumnInMatrix( MatDest, VectA, col)        \
                        if( col==0 )                            \
            { (MatDest)->stCol_0.xX=(VectA)->xX;                \
              (MatDest)->stCol_0.xY=(VectA)->xY; }              \
            else                                                \
            { (MatDest)->stCol_1.xX=(VectA)->xX;                \
              (MatDest)->stCol_1.xY=(VectA)->xY; }

#define MTH2D_M_vGetLineInMatrix( VectDest, MatA, lin )         \
                        if( lin==0 )                            \
            { (VectDest)->xX=(MatA)->stCol_0.xX;                \
              (VectDest)->xY=(MatA)->stCol_1.xX; }              \
            else                                                \
            { (VectDest)->xX=(MatA)->stCol_0.xY;                \
              (VectDest)->xY=(MatA)->stCol_1.xY; }

#define MTH2D_M_vSetLineInMatrix( MatDest, VectA, lin)          \
                        if( lin==0 )                            \
            { (MatDest)->stCol_0.xX=(VectA)->xX;                \
              (MatDest)->stCol_1.xX=(VectA)->xY; }              \
            else                                                \
            { (MatDest)->stCol_0.xY=(VectDest)->xX;             \
              (MatDest)->stCol_1.xY=(VectDest)->xY; }

#define MTH2D_M_vGetDiagInMatrix( VectDest, MatA)               \
        {               (VectDest)->xX= (MatA)->stCol_0.xX;     \
                        (VectDest)->xY= (MatA)->stCol_1.xY; }

#define MTH2D_M_vSetDiagInMatrix( MatDest, VectA)               \
        {               (MatDest)->stCol_0.xX= (VectA)->xX;     \
                        (MatDest)->stCol_1.xY= (VectA)->xY; }

#define MTH2D_M_vGetVectorsInMatrix( VaDest, VbDest, MatA)              \
        {     (VaDest)->xX=(MatA)->stCol_0.xX;                          \
              (VaDest)->xY=(MatA)->stCol_0.xY;                          \
              (VbDest)->xX=(MatA)->stCol_1.xX;                          \
              (VbDest)->xY=(MatA)->stCol_1.xY; }

#define MTH2D_M_vSetVectorsInMatrix( MatDest, VectA, VectB)             \
        {    (MatDest)->stCol_0.xX=(VectA)->xX;                         \
             (MatDest)->stCol_0.xY=(VectA)->xY;                         \
             (MatDest)->stCol_1.xX=(VectB)->xX;                         \
             (MatDest)->stCol_1.xY=(VectB)->xY; }

#define MTH2D_M_vPrintfVector( Name, VectA)                             \
        {       printf("%s = \n |%e", (Name), (VectA)->xX);             \
                printf("\n |%e\n", (VectA)->xY); }

#define MTH2D_M_vPrintfMatrix( Name, MatA)                                                              \
        {       printf("%s = \n |%e %e|", (Name), (MatA)->stCol_0.xX, (MatA)->stCol_1.xX );             \
                printf("\n |%e %e|\n", (MatA)->stCol_0.xY, (MatA)->stCol_1.xY ); }

#endif
