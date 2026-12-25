/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The resource cache and the unpacker as the loaders see them. Every block they hand out starts
 * poisoned. */
#include "stubs.h"
#include "test_check.h"

#include <stdarg.h>
#include <string.h>

/* The shape of a cache block: the data pointer comes first. */
typedef struct Block {
    void *data;
    int32_t byteCount;
    int32_t references;
    uint32_t flags;
} Block;

Run *g_stubRun;

static Block *new_block(size_t size) {
    Block *block = Run_Alloc(g_stubRun, sizeof *block);

    block->data = Run_Alloc(g_stubRun, size);
    block->byteCount = (int32_t)size;
    return block;
}

void *Run_Resource(Run *run, void *payload, size_t size) {
    Block *block = Run_Alloc(run, sizeof *block);
    Block **request = (Block **)Run_Alloc(run, sizeof(Block *));

    g_stubRun = run;
    block->data = payload;
    block->byteCount = (int32_t)size;
    *request = block;
    return (void *)request;
}

void *Run_ResourceData(void *request) {
    return (*(Block **)request)->data;
}

int32_t Ppdecom_UnpackResource(void **request, int32_t retainUncompressed) {
    if (retainUncompressed == 0) {
        const Block *source = *request;
        Block *copy = new_block((size_t)source->byteCount);

        memcpy(copy->data, source->data, (size_t)source->byteCount);
        *request = copy;
    }
    return 1;
}

void *Cache_AllocResourceBlock(int32_t cache, void *request, int32_t size) {
    (void)cache;
    (void)request;
    Run_Value(g_stubRun, size);
    return new_block((size_t)size);
}

void Cache_ReplaceResourceBlock(int32_t cache, void **request, void *block) {
    (void)cache;
    *request = block;
}

void Cache_UnlockResource(int32_t cache, void *resource) {
    (void)cache;
    (void)resource;
    Run_Value(g_stubRun, 1);
}

void R_RigClear(void) {}

/* Every level is one of the cartridge, whose intro is mode 12. */
int32_t G_LevelIntroMode(int32_t key) {
    (void)key;
    return 12;
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list arguments;

    va_start(arguments, format);
    (void)vfprintf(stderr, format, arguments);
    va_end(arguments);
    Test_Check(false, "the loaders accept the test packs");
    exit(EXIT_FAILURE);
}
