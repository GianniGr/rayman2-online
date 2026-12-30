#include <stdio.h>
#include <stdlib.h>

#include "ERM/CpaError.h"
#include "LDR/LZSS2.h"
#include "CMP/Specif/PC_Lzss.h"
#include "CompU64/RAMBitIO.h"

/* 0x004A67CC */
unsigned char window[WINDOW_SIZE];          /* 0x004E9740 */
SAI_tdstLZSSNode tree[WINDOW_SIZE + 1];     /* 0x004EA740 */

/* 0x0048DE80 */
void InitTree(int r)
{
    tree[TREE_ROOT].larger_child = r;
    tree[r].parent = TREE_ROOT;
    tree[r].larger_child = UNUSED;
    tree[r].smaller_child = UNUSED;
}

/* 0x0048DEB0 */
void ContractNode(int old_node, int new_node)
{
    tree[new_node].parent = tree[old_node].parent;
    if (tree[tree[old_node].parent].larger_child == old_node)
        tree[tree[old_node].parent].larger_child = new_node;
    else
        tree[tree[old_node].parent].smaller_child = new_node;
    tree[old_node].parent = UNUSED;
}

/* 0x0048DF10 */
void ReplaceNode(int old_node, int new_node)
{
    int parent;

    parent = tree[old_node].parent;
    if (tree[parent].smaller_child == old_node)
        tree[parent].smaller_child = new_node;
    else
        tree[parent].larger_child = new_node;
    tree[new_node] = tree[old_node];
    tree[tree[new_node].smaller_child].parent = new_node;
    tree[tree[new_node].larger_child].parent = new_node;
    tree[old_node].parent = UNUSED;
}

/* 0x0048DFA0 */
int FindNextNode(int node)
{
    int next;

    next = tree[node].smaller_child;
    while (tree[next].larger_child != UNUSED)
        next = tree[next].larger_child;
    return next;
}

/* 0x0048DFD0 */
void DeleteString(int p)
{
    int replacement;

    if (tree[p].parent == UNUSED)
        return;
    if (tree[p].larger_child == UNUSED)
        ContractNode(p, tree[p].smaller_child);
    else if (tree[p].smaller_child == UNUSED)
        ContractNode(p, tree[p].larger_child);
    else {
        replacement = FindNextNode(p);
        DeleteString(replacement);
        ReplaceNode(p, replacement);
    }
}

/* 0x0048E040 */
int AddString(int new_node, int *match_position)
{
    int i;
    int test_node;
    int delta;
    int match_length;
    int *child;

    if (new_node == END_OF_STREAM)
        return 0;
    test_node = tree[TREE_ROOT].larger_child;
    match_length = 0;
    for (;;) {
        for (i = 0; i < LOOK_AHEAD_SIZE; i++) {
            delta = window[MOD_WINDOW(new_node + i)] -
                    window[MOD_WINDOW(test_node + i)];
            if (delta != 0)
                break;
        }
        if (i >= match_length) {
            match_length = i;
            *match_position = test_node;
            if (match_length >= LOOK_AHEAD_SIZE) {
                ReplaceNode(test_node, new_node);
                return match_length;
            }
        }
        if (delta >= 0)
            child = &tree[test_node].larger_child;
        else
            child = &tree[test_node].smaller_child;
        if (*child == UNUSED) {
            *child = new_node;
            tree[new_node].parent = test_node;
            tree[new_node].larger_child = UNUSED;
            tree[new_node].smaller_child = UNUSED;
            return match_length;
        }
        test_node = *child;
    }
}

/* 0x0048E120 */
void CompressFile(FILE *input, BIT_FILE *output)
{
    int i;
    int c;
    int look_ahead_bytes;
    int current_position;
    int replace_count;
    int match_length;
    int match_position;

    current_position = 1;
    for (i = 0; i < LOOK_AHEAD_SIZE; i++) {
        if ((c = getc(input)) == EOF)
            break;
        window[current_position + i] = (unsigned char)c;
    }

    look_ahead_bytes = i;
    InitTree(current_position);
    match_length = 0;
    match_position = 0;

    while (look_ahead_bytes > 0) {
        if (match_length > look_ahead_bytes)
            match_length = look_ahead_bytes;

        if (match_length <= BREAK_EVEN) {
            replace_count = 1;
            OutputBit(output, 1);
            OutputBits(output, (unsigned long)window[current_position], 8);
        } else {
            OutputBit(output, 0);
            OutputBits(output, (unsigned long)match_position, INDEX_BIT_COUNT);
            OutputBits(output, (unsigned long)(match_length - (BREAK_EVEN + 1)), LENGTH_BIT_COUNT);
            replace_count = match_length;
        }

        for (i = 0; i < replace_count; i++) {
            DeleteString(MOD_WINDOW(current_position + LOOK_AHEAD_SIZE));

            if ((c = getc(input)) == EOF)
                look_ahead_bytes--;
            else
                window[MOD_WINDOW(current_position + LOOK_AHEAD_SIZE)] = (unsigned char)c;

            current_position = MOD_WINDOW(current_position + 1);

            if (look_ahead_bytes)
                match_length = AddString(current_position, &match_position);
        }
    }
    OutputBit(output, 0);
    OutputBits(output, (unsigned long)END_OF_STREAM, INDEX_BIT_COUNT);
}

/* 0x0048E290 */
void ExpandFile(BIT_FILE *input, FILE *output)
{
    int i;
    int current_position;
    int c;
    int match_length;
    int match_position;

    current_position = 1;
    for (;;) {
        if (InputBit(input)) {
            c = (int)InputBits(input, 8);
            putc(c, output);
            window[current_position] = (unsigned char)c;
            current_position = MOD_WINDOW(current_position + 1);
        } else {
            match_position = (int)InputBits(input, INDEX_BIT_COUNT);
            if (match_position == END_OF_STREAM)
                break;
            match_length = (int)InputBits(input, LENGTH_BIT_COUNT);
            match_length += BREAK_EVEN;
            for (i = 0; i <= match_length; i++) {
                c = window[MOD_WINDOW(match_position + i)];
                putc(c, output);
                window[current_position] = (unsigned char)c;
                current_position = MOD_WINDOW(current_position + 1);
            }
        }
    }
}
