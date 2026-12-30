#ifndef MTH_FOPT_H
#define MTH_FOPT_H

#include "acp_base.h"

#define MTH_M_xQuickDiv MTH_M_xDivLow

#define MTH_M_xDivOpt MTH_M_xDivMedium

#define MTH_M_xQuickSqrt MTH_M_xSqrtLow

#define MTH_M_xSqrtOpt MTH_M_xSqrtMedium

#define MTH_M_xQuickInvSqrt MTH_M_xInvSqrtLow

#define MTH_M_xInvSqrtOpt MTH_M_xInvSqrtMedium

#define MTH_M_xQuickInv MTH_M_xInvLow

#define MTH_M_xInvOpt MTH_M_xInvMedium

#define MTH_M_xRealToLongRoundOpt MTH_M_xRealToLongRoundMedium

#define MTH_M_xRealToLongOpt MTH_M_xRealToLongMedium

#define MTH_M_xRealToLongRoundLow       MTH_fn_fFloat2LongRoundOpt

#define MTH_M_xRealToLongRoundMedium(A) (long) ( (long)(A*2.0F)-(long)(A) )

#define MTH_M_xRealToLongRoundHigh(A)   (long) ( (long)(A*2.0F)-(long)(A) )

#define MTH_M_xRealToLongLow            MTH_fn_fFloat2LongOpt

#define MTH_M_xRealToLongMedium(X)      (long) ( X )

#define MTH_M_xRealToLongHigh(X)        (long) ( X )

#define MTH_M_xSqrtLow( A )             \
 ( MTH_fn_fSquareRootOpt( A ) )

#define MTH_M_xSqrtMedium( A )          \
                ( (float) sqrt((double) (A)) )

#define MTH_M_xSqrtHigh( A )            \
                ( (float) sqrt((double) (A)) )

#define MTH_M_xInvLow( A )              \
 ( MTH_fn_fInverseOpt( A ) )

#define MTH_M_xInvMedium( A )           \
                (  MTH_C_ONE / (A) )

#define MTH_M_xInvHigh( A )             \
                (  MTH_C_ONE / (A) )

#define MTH_M_xDivLow( A, B )           \
 ( MTH_M_xMul( (A), ( MTH_fn_fInverseOpt( B ) ) ) )

#define MTH_M_xDivMedium( A, B)                 \
                ((A) / (B))

#define MTH_M_xDivHigh( A, B)                   \
                ((A) / (B))

#define MTH_M_xInvSqrtLow( A )          \
 ( MTH_fn_fInvSquareRootOpt( A ) )

#define MTH_M_xInvSqrtMedium( A )               \
                ( MTH_C_ONE / (float) sqrt((double) (A)) )

#define MTH_M_xInvSqrtHigh( A )         \
                ( MTH_C_ONE / (float) sqrt((double) (A)) )

#define MTH_M_vInit()                   \
 {   MTH_fn_vInit();                    \
  }

extern double MTH_gs_dDecal;

INLINE long MTH_fn_fFloat2LongRoundOpt (double f)
{
  long res;

  MTH_M_vCHK(f);

  f+= MTH_gs_dDecal;
  /* 4-byte integers (long has 8 bytes on x86_64 Linux) */
  res= *(int *)&f;

  return (res);
}

INLINE long  MTH_fn_fFloat2LongOpt  (double f)
{
  long res;
  static  double m=0.499999;

  MTH_M_vCHK(f);

  if( f>0)
    {
      f-= m;
      f+= MTH_gs_dDecal;
      /* 4-byte integers (long has 8 bytes on x86_64 Linux) */
      res= *(int *)&f;
      return (res);
    }
  else
    {
      f= -f;
      f-= m;
      f+= MTH_gs_dDecal;
      /* 4-byte integers (long has 8 bytes on x86_64 Linux) */
      res= *(int *)&f;
      return (-res);
    }
}

extern unsigned long MTH_g_a2048_fSquareRootTable[1024*2];

INLINE float MTH_CALL MTH_fn_fSquareRootOpt(float f)
{
  float res_sqrt;

  MTH_M_vCHK(f);

  {
    unsigned int ulF = *(unsigned int *)&f;

    *(unsigned int *)&res_sqrt = ((((ulF & 0x7F800000) + 0x3F800000) >> 1) & 0x7F800000)
                                  + MTH_g_a2048_fSquareRootTable[(ulF & 0x00FFE000) >> 13];
  }

  MTH_M_vCHK(res_sqrt);

  return (res_sqrt);
}

extern unsigned long MTH_g_a1024_fInverse[1024];

INLINE float MTH_CALL MTH_fn_fInverseOpt(float f)
{
  float res_inv;

  MTH_M_vCHK(f);

  {
    unsigned int ulF = *(unsigned int *)&f;

    *(unsigned int *)&res_inv = (0x7E800000 - (ulF & 0xFF800000))
                                 + MTH_g_a1024_fInverse[(ulF & 0x007FE000) >> 13];
  }

  MTH_M_vCHK(res_inv);

  return (res_inv);
}

extern unsigned long MTH_g_a2048_fInvSquareRootTable[1024*2];

INLINE float MTH_CALL MTH_fn_fInvSquareRootOpt(float f)
{
  float res_invsqrt;

  MTH_M_vCHK(f);

  {
    unsigned int ulF = *(unsigned int *)&f;

    *(unsigned int *)&res_invsqrt = (((0xBD800000 - (ulF & 0x7F800000)) >> 1) & 0x7F800000)
                                     + MTH_g_a2048_fInvSquareRootTable[(ulF & 0x00FFE000) >> 13];
  }

  MTH_M_vCHK(res_invsqrt);

  return (res_invsqrt);
}

extern void MTH_fn_vInit( void );

#endif
