#ifndef __ACP_BASE_H
#define __ACP_BASE_H

#include <stdint.h>

typedef signed short ACP_tdxIndex;

#define	INLINE		static __inline

typedef unsigned char ACP_tdxBool;
#define TRUE    1
#define FALSE   0

#define ACP_tdxAddress unsigned long

#if !defined(WIN64) && !defined(_WIN64) && !defined(__x86_64__) && !defined(__aarch64__)
#define ACP_PC_RETAIL_LAYOUT
#endif

#include "HDL/HDL.h"

#endif
