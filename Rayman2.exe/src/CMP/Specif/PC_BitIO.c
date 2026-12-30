#include <stdio.h>
#include <stdlib.h>

#include "ERM/CpaError.h"
#include "LDR/LZSS2.h"
#include "CMP/Specif/PC_Codec.h"
#include "CompU64/RAMBitIO.h"
#include "CMP/Specif/PC_BitIO.h"

/* 0x0048DA90 */
BIT_FILE *OpenOutputBitFile(char *name)
{
    BIT_FILE *bit_file;
    FILE *f;

    bit_file = NULL;
    f = fopen(name, "wb");
    if (f != NULL) {
        bit_file = (BIT_FILE *)calloc(1, sizeof(BIT_FILE));
        if (bit_file != NULL) {
            bit_file->file = f;
            bit_file->rack = 0;
            bit_file->mask = 0x80;
            bit_file->pacifier_counter = 0;
        }
    }
    return bit_file;
}

/* 0x0048DAE0 */
BIT_FILE *OpenInputBitFile(char *name)
{
    BIT_FILE *bit_file;
    FILE *f;

    bit_file = NULL;
    f = fopen(name, "rb");
    if (f != NULL) {
        bit_file = (BIT_FILE *)calloc(1, sizeof(BIT_FILE));
        if (bit_file != NULL) {
            bit_file->file = f;
            bit_file->rack = 0;
            bit_file->mask = 0x80;
            bit_file->pacifier_counter = 0;
        }
    }
    return bit_file;
}

/* 0x0048DB30 */
void CloseOutputBitFile(BIT_FILE *bit_file)
{
    if (bit_file->mask != 0x80)
        if (putc(bit_file->rack, bit_file->file) != bit_file->rack) {
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(0xb, g_ucCMPModuleId, 0, 4, -1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, 0);
        }
    fclose(bit_file->file);
    free((char *)bit_file);
}

/* 0x0048DBC0 */
void CloseInputBitFile(BIT_FILE *bit_file)
{
    fclose(bit_file->file);
    free((char *)bit_file);
}

/* 0x0048DBE0 */
void OutputBit(BIT_FILE *bit_file, int bit)
{
    if (bit)
        bit_file->rack |= bit_file->mask;
    bit_file->mask >>= 1;
    if (bit_file->mask == 0) {
        if (putc(bit_file->rack, bit_file->file) != bit_file->rack) {
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(0xb, g_ucCMPModuleId, 0, 5, -1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, 0);
        }
        bit_file->rack = 0;
        bit_file->mask = 0x80;
    }
}

/* 0x0048DC80 */
void OutputBits(BIT_FILE *bit_file, unsigned long code, int count)
{
    unsigned long mask;

    mask = 1L << (count - 1);
    while (mask != 0) {
        if (mask & code)
            bit_file->rack |= bit_file->mask;
        bit_file->mask >>= 1;
        if (bit_file->mask == 0) {
            if (putc(bit_file->rack, bit_file->file) != bit_file->rack) {
                Erm_fn_ClearLastError(0);
                Erm_fn_v_UpdateLastError(0xb, g_ucCMPModuleId, 0, 6, -1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, 0);
            }
            bit_file->rack = 0;
            bit_file->mask = 0x80;
        }
        mask >>= 1;
    }
}

/* 0x0048DD40 */
int InputBit(BIT_FILE *bit_file)
{
    int value;

    if (bit_file->mask == 0x80) {
        bit_file->rack = getc(bit_file->file);
        if (bit_file->rack == EOF) {
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(0xb, g_ucCMPModuleId, 0, 7, -1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, 0);
        }
    }
    value = bit_file->rack & bit_file->mask;
    bit_file->mask >>= 1;
    if (bit_file->mask == 0)
        bit_file->mask = 0x80;
    return (value ? 1 : 0);
}

/* 0x0048DDD0 */
unsigned long InputBits(BIT_FILE *bit_file, int bit_count)
{
    unsigned long mask;
    unsigned long return_value;

    mask = 1L << (bit_count - 1);
    return_value = 0;
    while (mask != 0) {
        if (bit_file->mask == 0x80) {
            bit_file->rack = getc(bit_file->file);
            if (bit_file->rack == EOF) {
                Erm_fn_ClearLastError(0);
                Erm_fn_v_UpdateLastError(0xb, g_ucCMPModuleId, 0, 8, -1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, 0);
            }
        }
        if (bit_file->rack & bit_file->mask)
            return_value |= mask;
        mask >>= 1;
        bit_file->mask >>= 1;
        if (bit_file->mask == 0)
            bit_file->mask = 0x80;
    }
    return return_value;
}
