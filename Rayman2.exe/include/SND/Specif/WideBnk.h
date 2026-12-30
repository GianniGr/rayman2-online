/*
 =======================================================================================
  Name        : WideBnk.h
  Description : Sound banks read at the retail layout (RAYMAN2_WIDE_LEVELS)

  A bank file (.bnm) is the 32-bit memory image of its head, events, resources and the
  resources' arrays, followed by the sample data. SND/sndldbin.c reads that image as it
  is where the layouts agree; with wide pointers (or longs) it reads it through these
  functions, which build the same structures at the native layout (src/SND/Specif/WideBnk.c).
 =======================================================================================
 */
#ifndef SND_SPECIF_WIDEBNK_H
#define SND_SPECIF_WIDEBNK_H

#include "SND/sndres.h"
#include "SND/sndfile.h"

/* Reads the bank's head and primary part (the image up to its first sample data); fills
   _p_stHead at the native layout (list anchors as the file's offsets, data offsets moved by
   the native primary part's size). Returns the image to give SND_fn_bWideBankConvert, or
   NULL (the bank cannot be read) */
unsigned char *SND_fn_p_ucWideBankRead(tdhSndFile _hFile, tdstSndBankHead *_p_stHead, char *_szFileName);

/* Builds the events, resources and arrays of the image after the head _p_stData holds (its
   size: _p_stData->ulOffsetMPEG), list anchors as addresses; frees the image */
SndBool SND_fn_bWideBankConvert(unsigned char *_p_ucRetail, tdstSndBankHead *_p_stData);

#endif /* SND_SPECIF_WIDEBNK_H */
