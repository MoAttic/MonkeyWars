/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Node_LoadLanguageStrings on 64 bit lays the string table as the 32 bit build does: one 4 byte guest word per string, so the
   guest heap takes a block of the same size and the table holds the same words. A table of 8 byte host pointers doubled the block,
   shifted every heap block after it and split the lockstep gate at frame 1. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/ARCHIVEDATA.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Node_LoadLanguageStrings(s32 languageIndex);
extern char *Node_GetStringByIndex(s32 index);

#define GUEST_BASE 0x1000u

/* All guest memory lives in one arena so a 4 byte guest word maps to a host pointer and back. */
static struct {
    char low[0x100];
    char heap[0x400];
} arena;
static unsigned int heap_used;
static unsigned int last_request;
static unsigned int requests;

t_resource g_frontendResourceState;

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

void *Cache_AllocateMemory(s32 size) {
    void *block = arena.heap + heap_used;
    last_request = (unsigned int)size;
    requests++;
    heap_used += ((unsigned int)size + 15u) & ~15u;
    assert(heap_used <= sizeof arena.heap);
    return block;
}

void Cache_FreeMemory(void *block) { (void)block; }

static const char k_text[] = "ab\0cd\0efg\0";

int n64c_ui_language(int language, const char **text, int *length, int *count) {
    (void)language;
    *text = k_text;
    *length = (int)sizeof k_text;
    *count = 3;
    return 1;
}

const char *n64c_frontend_translation(int id) {
    (void)id;
    return 0;
}

void XStdio_CloseStream(void) {}

void XPlus_CopyBytes(void *to, const void *from, s32 length) { memcpy(to, from, (size_t)length); }

int main(void) {
    const unsigned int *words;
    Node_LoadLanguageStrings(0);
    assert(requests == 2 && "the string buffer and the string table");
    assert(last_request == 3 * 4 && "one 4 byte guest word per string, as the 32 bit build");
    words = (const unsigned int *)n64c_guest_pointer(n64c_gp_word(g_frontendResourceState.StringTable));
    assert(words[0] == n64c_guest_word(n64c_guest_pointer(n64c_gp_word(g_frontendResourceState.StringBuffer))));
    assert(strcmp(Node_GetStringByIndex(0), "ab") == 0);
    assert(strcmp(Node_GetStringByIndex(1), "cd") == 0);
    assert(strcmp(Node_GetStringByIndex(2), "efg") == 0);
    assert(words[1] - words[0] == 3 && words[2] - words[1] == 3);
    puts("frontend_string_table64 ok");
    return 0;
}
