#if !defined(__LZSS2_H__)
#define __LZSS2_H__
#include "CMP/Specif/PC_BitIO.h"

#define INDEX_BIT_COUNT      12
#define LENGTH_BIT_COUNT     4
#define WINDOW_SIZE          ( 1 << INDEX_BIT_COUNT )
#define RAW_LOOK_AHEAD_SIZE  ( 1 << LENGTH_BIT_COUNT )
#define BREAK_EVEN           ( ( 1 + INDEX_BIT_COUNT + LENGTH_BIT_COUNT ) / 9 )
#define LOOK_AHEAD_SIZE      ( RAW_LOOK_AHEAD_SIZE + BREAK_EVEN )
#define TREE_ROOT            WINDOW_SIZE
#define END_OF_STREAM        0
#define UNUSED               0
#define MOD_WINDOW( a )      ( ( a ) & ( WINDOW_SIZE - 1 ) )

void InitTree(int r);                              /* 0x0048DE80 */

void ContractNode(int old_node, int new_node);     /* 0x0048DEB0 */

void ReplaceNode(int old_node, int new_node);      /* 0x0048DF10 */

int  FindNextNode(int node);                       /* 0x0048DFA0 */

void DeleteString(int p);                          /* 0x0048DFD0 */

int  AddString(int new_node, int *match_position); /* 0x0048E040 */

void CompressFile(FILE *input, BIT_FILE *output);  /* 0x0048E120 */

void ExpandFile(BIT_FILE *input, FILE *output);    /* 0x0048E290 */

#endif
