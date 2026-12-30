#include <stdio.h>
#include <stdlib.h>

#include "ERM/CpaError.h"
#include "LDR/LZSS2.h"
#include "CMP/Specif/PC_Codec.h"
#include "CMP/Specif/PC_Diff.h"
#include "CMP/Specif/PC_BitIO.h"

/* 0x004A6784 */
unsigned char g_ucCMPModuleId = C_ucModuleNotInitialized;

/* 0x0048D2A0 */
void CMP_fn_vFirstInit(void)
{
    Erm_M_InitErrMsg(CMP);
}

/* 0x0048D2C0 */
void CMP_PC_fn_vEncodeFile(char *src, char *dst, char mode)
{
    FILE *in;
    FILE *out;
    BIT_FILE *bit_out;

    if (mode == 1) {
        in = fopen(src, "rb");
        if (in != NULL) {
            bit_out = OpenOutputBitFile(dst);
            if (bit_out != NULL) {
                CompressFile(in, bit_out);
                CloseOutputBitFile(bit_out);
            }
            fclose(in);
        }
    }
    if (mode == 2) {
        in = fopen(src, "rb");
        if (in != NULL) {
            out = fopen(dst, "wb");
            if (out != NULL) {
                SAI_PC_fn_vEncodeBlockDictionary(in, out);
                fclose(out);
            }
            fclose(in);
        }
    }
}

/* 0x0048D370 */
unsigned char CMP_PC_fn_bDecodeFile(char *src, char *dst, char mode)
{
    BIT_FILE *bit_in;
    FILE *in;
    FILE *out;
    unsigned char ok;

    ok = 0;
    if (mode == 1) {
        bit_in = OpenInputBitFile(src);
        if (bit_in != NULL) {
            out = fopen(dst, "wb");
            if (out != NULL) {
                ExpandFile(bit_in, out);
                ok = 1;
                fclose(out);
            }
            CloseInputBitFile(bit_in);
        }
    }
    if (mode == 2) {
        in = fopen(src, "rb");
        if (in != NULL) {
            out = fopen(dst, "wb");
            if (out != NULL) {
                SAI_PC_fn_vDecodeBlockDictionary(in, out);
                ok = 1;
                fclose(out);
            }
            fclose(in);
        }
    }
    return ok;
}
