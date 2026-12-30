#ifndef __MMG_PrivMmg_h__
#define __MMG_PrivMmg_h__

#define C_ucMmgInvalidGroup	(0xFF)

#define C_ucFreeHeaderSize (2)

#define C_ucMallocHeaderSize (1)
#define C_ucMallocFooterSize (0)

#define C_uaCleanKey (0XAAAAAAAA)

#define C_uaCleanKeyForBlockWithoutFree (0XAA)

#define C_FirstFreeValueForBlockWithoutFree ((char *)(uintptr_t)0XFFFFFFFF)

#define C_TypeOfOverflowCheckKeyForBlockWithoutFree unsigned long
#define C_ulOverflowCheckKey				(0XE123456E)

typedef struct tdstInformationHeaderOfBolckWithoutFree_{
        unsigned char ucBoundededHeaderSize;
        unsigned char ucAlignment;
        unsigned char ucMode;
}tdstInformationHeaderOfBolckWithoutFree;

typedef void tdstMallocInfo;

typedef struct tdstBlockInfoPriv_{
        char * p_cBeginBlock;
        char * p_cEndBlock;
        char * p_cFirstFree;
        char * p_cMaxMem;
}tdstBlockInfoPriv;

#endif
