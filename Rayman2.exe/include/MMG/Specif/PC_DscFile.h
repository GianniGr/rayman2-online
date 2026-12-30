#ifndef MMG_SPECIF_PC_DSCFILE_H
#define MMG_SPECIF_PC_DSCFILE_H

/* 0x004B7464 */
extern unsigned char g_ucMemDescSnapshot;

/* 0x004B7468 */
extern unsigned long SNA_g_eFileCurrentlyOpened;

void __cdecl        SNA_fn_vReadSectionFromDscFile(unsigned short nCount);

void                SNA_fn_vOpenDscFileForReading(unsigned long ulArg); /* 0x0044F870 */

void __cdecl        SNA_fn_vCloseDscFile(void);                   /* 0x0044F510 */

/* 0x0044f4e0 */
unsigned char       SNA_fn_ucGetLoadType(void);

#endif
