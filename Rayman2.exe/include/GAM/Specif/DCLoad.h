/*
 =======================================================================================
  Name        : DCLoad.h
  Description : Dreamcast levels: the fix, level and text images and their pointer slots
                (RAYMAN2_DREAMCAST_LEVELS, GAM/Specif/DCLoad.c)
 =======================================================================================
 */
#ifndef __DCLOAD_H__
#define __DCLOAD_H__

/* the images, in the order they are searched for an address */
#define GAM_C_lDCFix        0   /* FIX.DAT */
#define GAM_C_lDCLevel      1   /* LEVEL/LEVEL.DAT */
#define GAM_C_lDCTexts      2   /* TEXTS/LANGUAGE.LNG, mapped right after the level by the console */
#define GAM_C_lDCConv       3   /* the structures rebuilt in the PC's layout (GAM/Specif/DCConv.c) */
#define GAM_C_lDCNbImages   4

/* One image as the console maps it: its first byte is at the console address ulBase. */
typedef struct GAM_tdstDCImage_
{
    unsigned char *p_ucData;
    unsigned long ulBase;
    unsigned long ulSize;
    unsigned char *p_ucSlot;    /* one bit per dword: a pointer slot found by the walk */
} GAM_tdstDCImage;

extern GAM_tdstDCImage GAM_g_a_stDCImage[GAM_C_lDCNbImages];

/* Reads FIX.DAT, LEVEL/LEVEL.DAT and TEXTS/LANGUAGE.LNG of the folder szFolder, and sets the
   sound references FIX.TMP and LEVEL/LEVEL.TMP name to NULL (no Dreamcast sound yet).
   Returns 0 when a file is missing or does not look like the Dreamcast data. */
extern unsigned char fn_bDCLoadImages(const char *szFolder, const char *szLevel, const char *szLanguage);
extern void fn_vDCFreeImages(void);
/* Memory of the Dreamcast data (images, the animation bank's buffers): the game module's
   dynamic allocation, zeroed; NULL when it runs out */
extern void *fn_p_vDCAlloc(unsigned long ulSize);
extern void fn_vDCFree(void *p_vMemory);
/* A whole file of at least ulMinSize bytes into memory of fn_p_vDCAlloc (*p_ulSize its size);
   NULL when it is missing, shorter or cannot be read */
extern unsigned char *fn_p_ucDCReadFile(const char *szPath, unsigned long ulMinSize, unsigned long *p_ulSize);
/* Allocates image lImage (zeroed, no slots) at a console address above every loaded image.
   Returns 0 when memory runs out or the addresses would pass 4 GB. */
extern unsigned char fn_bDCNewImage(long lImage, unsigned long ulSize);

/* Console address -> the byte in its image, NULL outside the images. */
extern unsigned char *fn_p_ucDCAddress(unsigned long ulAddress);
/* Little-endian reads at a console address; 0 outside the images. */
extern unsigned long fn_ulDCRead32(unsigned long ulAddress);
extern unsigned short fn_uwDCRead16(unsigned long ulAddress);
extern unsigned char fn_ucDCRead8(unsigned long ulAddress);

/* Pointer slots. A slot is a dword of an image (4-byte aligned); 0 when it is not. */
extern unsigned char fn_bDCMarkSlot(unsigned long ulSlot);
extern unsigned char fn_bDCIsSlot(unsigned long ulSlot);

/* Rewrites every marked slot from its console address to the address of its byte in the
   images. Reads by console address are only right before it. Returns the number of slots
   whose value is not in an image (0 after a complete walk), or -1 when the host's pointers
   do not fit a slot (4 bytes). */
extern long fn_lDCRelocateSlots(void);

/* The engine's two calls (GAM/Initeng.c), each after the PC's own reader: in Dreamcast mode
   the fix and level images replace the globals that reader filled; otherwise they return
   (GAM/Specif/DCLevel.c). */
extern void fn_vDCLoadFix(void);
extern void fn_vDCLoadLevel(void);

#endif /* __DCLOAD_H__ */
