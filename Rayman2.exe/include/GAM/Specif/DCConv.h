/*
 =======================================================================================
  Name        : DCConv.h
  Description : Dreamcast levels: the structures whose Dreamcast layout differs from the
                PC's, rebuilt in the PC's layout (RAYMAN2_DREAMCAST_LEVELS,
                GAM/Specif/DCConv.c)
 =======================================================================================
 */
#ifndef __DCCONV_H__
#define __DCCONV_H__

/* The row each PC script table gets in Dreamcast mode, past its own (GAM/Specif/DCScript.h):
   the console rows the PC has no handler for */
#define GAM_C_uwDCConditionDummy    149
#define GAM_C_uwDCFunctionDummy     314
#define GAM_C_uwDCProcedureDummy    514
#define GAM_C_uwDCProcedureRumble   515     /* the vibration request (GAM/Specif/Rumble.h) */

typedef struct GAM_tdstDCConvResult_
{
    unsigned long ulRanges;     /* arrays rebuilt (a single structure is an array of one) */
    unsigned long ulElements;   /* structures rebuilt */
    unsigned long ulBytes;      /* size of the conversion image */
    unsigned long ulRedirected; /* slots pointed at a rebuilt structure */
    unsigned long ulUnmapped;   /* slots pointing into a rebuilt structure at a dropped field (0 for known data) */
    unsigned long ulEnds;       /* slots pointing right after a rebuilt array: at the next structure */
    unsigned long ulOverlaps;   /* rebuilt arrays overlapping another (0 for known data) */} GAM_tdstDCConvResult;

/* One rebuilt array: ulCount structures of kind ulKind (GAM_tdeDCVisit) at the console
   address ulOld, rebuilt at ulNew in the conversion image (GAM_C_lDCConv). */
typedef struct GAM_tdstDCConvRange_
{
    unsigned long ulOld;
    unsigned long ulCount;
    unsigned long ulNew;
    unsigned long ulKind;
    unsigned long ulOwner;      /* the walk's owner (an animation's events: the family) */
} GAM_tdstDCConvRange;

/* After fn_bDCWalk, before fn_lDCRelocateSlots: rebuilds the structures the walk visited
   whose layout differs, in the conversion image, and points every slot at the rebuilt
   copies (the Dreamcast originals stay in their images, unused). Returns 0 when memory ran
   out. */
extern unsigned char fn_bDCConvert(GAM_tdstDCConvResult *p_stResult);
/* The rebuilt arrays, sorted by their Dreamcast address; returns their count. Valid until
   fn_vDCConvFree or the next conversion. */
extern unsigned long fn_ulDCConvRanges(GAM_tdstDCConvRange **pp_stFirst);
extern void fn_vDCConvFree(void);
/* A Dreamcast matrix (0x68 bytes, the 4x4 form) in the PC's layout (0x58 bytes) */
extern void fn_vDCConvertMatrix(const unsigned char *p_ucOld, unsigned char *p_ucNew);

#endif /* __DCCONV_H__ */
