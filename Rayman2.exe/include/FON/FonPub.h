#if !defined(__FONPUB_H__)
#define __FONPUB_H__

#undef EXTERN
#if !defined(FON_MainFile)
#define EXTERN extern
#else
#define EXTERN
#endif

typedef long FON_tdxHandleOfText;
#define FON_C_xInvalidTextHandle ((FON_tdxHandleOfText) (-1))

#undef EXTERN

extern void FON_fn_vInitLoad(void);
extern void FON_fn_vInitFonts(void);
extern void FON_fn_vDesInitFonts(void);

extern void FON_fn_vFirstInitFONMemory(unsigned long _ulFontTextMemorySize);
extern void FON_fn_vDesinitFONMemory(void);
extern void FON_fn_vReinitFONMemory(void);
extern void FON_PrintUsedStaticMemory(void);

#endif
