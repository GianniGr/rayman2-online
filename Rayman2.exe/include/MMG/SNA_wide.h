/*
 =======================================================================================
  Name        : SNA_wide.h
  Description : level data for targets with wide pointers: the 32-bit images of the level
                data blocks and their pointer slots, read at their retail layout
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data")

  The level files store 32-bit pointers. On targets whose pointers (or longs) are wider, the
  structures are built from the images by per-module loaders, as the original engine's
  non-PC targets build theirs from their own data. This module keeps the images as the files
  hold them (unrelocated), the pointer slots their relocation tables name, and a memo of the
  native objects already built from a source address.
 =======================================================================================
 */
#ifndef __SNA_WIDE_H__
#define __SNA_WIDE_H__

/* An address in the images: the 32-bit address the data were written for (0 = none). */
typedef unsigned long SNA_tdxWideAddress;

/* One block's counts, for the coverage check: slots its table names, slots read as pointers,
   and pointer reads of a dword the table does not name. */
typedef struct SNA_tdstWideCount_
{
    unsigned char ucModule;
    unsigned char ucBlock;
    unsigned long ulBase;           /* address the block was written for */
    unsigned long ulSize;
    unsigned long ulSlots;
    unsigned long ulReached;
    unsigned long ulNotSlot;        /* nonzero dwords read as pointers without a slot */
    unsigned long ulWrongTarget;    /* slots whose value is not in the block the table names */
} SNA_tdstWideCount;

/* The .sna file just loaded by SNA_fn_bReadAllMemoryBlocks, with the same load key
   (SNA_g_ucNextRelocationTableToLoad, kind 0): keeps each block it holds (replacing an earlier
   image of the same block) and the block's slots. Returns 0 when a file or table is missing.
   _bEngineImage 0: the engine did not load the file (its blocks hold no relocated image to
   compare with or poison). */
extern unsigned char SNA_fn_bWideLoadFile(char *_szFile, unsigned char _bEngineImage);

/* The image readers. A dword, a long (4 bytes, sign-extended to the native long), and a
   pointer slot: its target's source address (in the image kept: moved as the engine moves it,
   when the file was written with its target block elsewhere), 0 for a null slot; the slot is
   marked reached.
   Addresses outside every image read 0. The images are little-endian; the readers put the
   bytes together, so they read the same on any target. */
extern unsigned long      SNA_fn_ulWideReadDword(SNA_tdxWideAddress _xAddress);
extern long               SNA_fn_lWideReadLong(SNA_tdxWideAddress _xAddress);
extern SNA_tdxWideAddress SNA_fn_xWideReadPointer(SNA_tdxWideAddress _xSlot);
extern unsigned short     SNA_fn_uwWideReadWord(SNA_tdxWideAddress _xAddress);
extern unsigned char      SNA_fn_ucWideReadByte(SNA_tdxWideAddress _xAddress);
/* a 32-bit float (the dword's bits) */
extern float              SNA_fn_fWideReadFloat(SNA_tdxWideAddress _xAddress);
/* 1 for an address in a block of the fix (loaded with the fix's key, 0xFF) */
extern unsigned char      SNA_fn_bWideIsFix(SNA_tdxWideAddress _xAddress);

/* Memory for the native objects built from a block: zeroed, freed with the block (when the
   block is loaded again: a level's at the next level). _xSource names the block. */
extern void              *SNA_fn_p_vWideAlloc(SNA_tdxWideAddress _xSource, unsigned long _ulSize);

/* The .gpt stream (key kind 1): read whole with its slot table, then in the engine's order. */
extern unsigned char      SNA_fn_bWideOpenGpt(char *_szFile);
/* a dword of the stream that the engine relocates (SNA_fn_vReadPointerFromGlobalPointersFile): its value;
   *_p_bPointer tells whether the stream's table names it a pointer (may be NULL) */
extern unsigned long      SNA_fn_ulWideGptLong(unsigned char *_p_bPointer);
/* bytes the engine reads raw (SNA_fn_vReadArrayWithoutPointerFromGlobalPointersFile: padded to a dword) */
extern void               SNA_fn_vWideGptRaw(void *_p_vBuffer, unsigned long _ulBytes);
/* closes the stream; returns 1 when it ended where the file ends and every slot was met */
extern unsigned char      SNA_fn_bWideCloseGpt(void);

/* The sound table (.snd, key kind 2: the engine's key with the sound table's kind): the
   (bank id, slot) pairs SNA_fn_vReadAndUpdateSoundPointers writes the sound events from, kept per
   file (the fix's, the level's). Read before the loaders. Returns 0 when the file is missing
   or a pair does not match the .rts table. */
extern unsigned char      SNA_fn_bWideLoadSoundTable(char *_szFile);
/* A sound event field: the event of the slot's bank id (SND_fn_pGetBinEvent, as the engine's
   .snd load), NULL for a slot the table does not name; _p_vField: a pointer-sized field. The
   field is kept for the x86 check, which reads the engine's after its .snd load. */
extern void               SNA_fn_vWideLoadSoundEvent(void *_p_vField, SNA_tdxWideAddress _xSlot);
/* the fields kept, one by one: *_p_ulCursor 0 first; returns 0 after the last and forgets
   them */
extern unsigned char      SNA_fn_bWideNextSoundField(unsigned long *_p_ulCursor, void **_pp_vField,
                                                     SNA_tdxWideAddress *_p_xSlot);
/* the tables' counts, the fix's and the level's: slots, slots reached, bad pairs; and the
   nonzero sound fields whose slot no table names */
extern void               SNA_fn_vWideSoundCounts(unsigned long *_a3_ulFix, unsigned long *_a3_ulLevel,
                                                  unsigned long *_p_ulNotSlot);

/* The memo: the native object built from a source address as one kind of structure. */
extern void              *SNA_fn_p_vWideFind(SNA_tdxWideAddress _xAddress, unsigned long _ulKind);
extern unsigned char      SNA_fn_bWideRemember(SNA_tdxWideAddress _xAddress, unsigned long _ulKind,
                                               void *_p_vNative);
/* the memo's entries one by one: *_p_ulCursor 0 first; returns 0 after the last */
extern unsigned char      SNA_fn_bWideNextMemo(unsigned long *_p_ulCursor, SNA_tdxWideAddress *_p_xAddress,
                                               unsigned long *_p_ulKind, void **_pp_vNative);

/* A field pointing at an object of one kind that may be built later (the original console
   loader's fn_vPushRef): written now when the memo has the object, else when the references
   are resolved. _ucSize: the field's size (a pointer, or an unsigned long holding one). */
extern void               SNA_fn_vWideLoadRef(void *_p_vField, unsigned char _ucSize,
                                              SNA_tdxWideAddress _xTarget, unsigned long _ulKind);
/* after the level's loaders: the references still open written; returns how many found no
   object (their fields stay NULL); *_p_ulPushed: how many were open */
extern unsigned long      SNA_fn_ulWideResolveRefs(unsigned long *_p_ulPushed);
/* 1 for an address the relocation tables name a pointer slot (marks nothing) */
extern unsigned char      SNA_fn_bWideIsSlot(SNA_tdxWideAddress _xAddress);

/* The x86 check (native layout = retail layout): where SNA_fn_bReadAllMemoryBlocks put a source
   address, and the source address of an engine pointer (0 outside the blocks kept). */
extern void              *SNA_fn_p_vWideEngine(SNA_tdxWideAddress _xAddress);
extern SNA_tdxWideAddress SNA_fn_xWideSource(void *_p_vEngine);
/* The x86 test of the native objects: the engine's copy of every source a native was built
   from, in the fix's blocks or in the level's, overwritten with a pattern (each allocation's
   size); returns the bytes written. */
extern unsigned long      SNA_fn_ulWidePoison(unsigned char _ucPattern, unsigned char _bFix);

/* The coverage check: the blocks kept, then the .gpt streams read since the last call. */
extern long               SNA_fn_lWideCounts(SNA_tdstWideCount *_d_stCount, long _lMax);
extern void               SNA_fn_vWideGptCounts(unsigned long *_p_ulSlots, unsigned long *_p_ulReached,
                                                unsigned long *_p_ulStreams, unsigned long *_p_ulBad);

#endif /* __SNA_WIDE_H__ */
