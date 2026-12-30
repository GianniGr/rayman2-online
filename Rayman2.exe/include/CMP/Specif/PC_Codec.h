#ifndef CMP_SPECIF_PC_CODEC_H
#define CMP_SPECIF_PC_CODEC_H

/* 0x004A6784 */
extern unsigned char g_ucCMPModuleId;

/* 0x0048D2A0 */
void CMP_fn_vFirstInit(void);

/* 0x0048D2C0 */
void CMP_PC_fn_vEncodeFile(char *src, char *dst, char mode);

unsigned char CMP_PC_fn_bDecodeFile(char *src, char *dst, char mode);

#endif
