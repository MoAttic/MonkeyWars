/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "support.h"
#include "../test_text.h"

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int report_fd = STDERR_FILENO;
static int failures;
static int fill_byte = -1;
static size_t fail_countdown;
static bool failed;
static long live;

/* The linker's two halves of each wrapped symbol, under ordinary C names. */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_calloc(size_t count, size_t size) __asm__("__real_calloc");
void *real_realloc(void *block, size_t size) __asm__("__real_realloc");
void real_free(void *block) __asm__("__real_free");
int real_vfs_read(const MoTechVfs *vfs, const char *path, void **data,
                  size_t *size) __asm__("__real_motech_vfs_read");
void *wrap_malloc(size_t size) __asm__("__wrap_malloc");
void *wrap_calloc(size_t count, size_t size) __asm__("__wrap_calloc");
void *wrap_realloc(void *block, size_t size) __asm__("__wrap_realloc");
void wrap_free(void *block) __asm__("__wrap_free");
int wrap_vfs_read(const MoTechVfs *vfs, const char *path, void **data,
                  size_t *size) __asm__("__wrap_motech_vfs_read");

#if __has_feature(address_sanitizer)
void set_report_fd(void *fd) __asm__("__sanitizer_set_report_fd");
#endif

/* A sanitizer report must stay visible while stderr is muted. */
static void sanitizer_reports_to(int fd) {
#if __has_feature(address_sanitizer)
    set_report_fd((void *)(intptr_t)fd);
#else
    (void)fd;
#endif
}

void Check_That(bool ok, const char *what, const char *file, int line) {
    if (ok)
        return;
    (void)dprintf(report_fd, "%s:%d: check failed: %s\n", file, line, what);
    failures++;
}

int Check_Result(void) {
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}

void Stderr_Mute(bool mute) {
    Test_Flush(stderr);
    if (mute && report_fd == STDERR_FILENO) {
        const int saved = dup(STDERR_FILENO);
        FILE *sink = fopen("/dev/null", "w");
        if (saved >= 0 && sink && dup2(fileno(sink), STDERR_FILENO) >= 0)
            report_fd = saved;
        if (sink)
            Test_Close(sink);
        sanitizer_reports_to(report_fd);
    } else if (!mute && report_fd != STDERR_FILENO) {
        sanitizer_reports_to(STDERR_FILENO);
        if (dup2(report_fd, STDERR_FILENO) >= 0)
            (void)close(report_fd);
        report_fd = STDERR_FILENO;
    }
}

void Heap_Fill(int byte) {
    fill_byte = byte;
}

void Heap_FailAt(size_t nth) {
    fail_countdown = nth;
    failed = false;
}

bool Heap_Failed(void) {
    return failed;
}

long Heap_Live(void) {
    return live;
}

static bool refuse(void) {
    if (!fail_countdown)
        return false;
    fail_countdown--;
    if (fail_countdown)
        return false;
    failed = true;
    return true;
}

/* Fills the block from byte from to its end. */
static void poison(void *block, size_t from) {
    const size_t usable = malloc_usable_size(block);
    if (fill_byte >= 0 && usable > from)
        memset((unsigned char *)block + from, fill_byte, usable - from);
}

void *wrap_malloc(size_t size) {
    if (refuse())
        return nullptr;
    void *block = real_malloc(size);
    if (block) {
        live++;
        /* The sanitizer calls one byte of an empty block usable and reports a write to it. */
        if (size)
            poison(block, 0);
    }
    return block;
}

void *wrap_calloc(size_t count, size_t size) {
    if (refuse())
        return nullptr;
    void *block = real_calloc(count, size);
    if (block)
        live++;
    return block;
}

void *wrap_realloc(void *block, size_t size) {
    if (refuse())
        return nullptr;
    const size_t old = block ? malloc_usable_size(block) : 0;
    void *grown = real_realloc(block, size);
    if (grown) {
        if (!block)
            live++;
        poison(grown, old);
    }
    return grown;
}

void wrap_free(void *block) {
    if (block)
        live--;
    real_free(block);
}

int wrap_vfs_read(const MoTechVfs *vfs, const char *path, void **data, size_t *size) {
    const MemVfs *memory = (const MemVfs *)(const void *)vfs;
    uint32_t magic = 0;
    if (vfs)
        memcpy(&magic, vfs, sizeof magic);
    if (magic != MEM_VFS_MAGIC)
        return real_vfs_read(vfs, path, data, size);
    if (memory->pk3)
        return Pack_Pk3Read(memory->pk3, path, SIZE_MAX - 1u, data, size);
    for (size_t i = 0; i < memory->count; ++i) {
        if (strcmp(memory->files[i].path, path) != 0)
            continue;
        const size_t length = memory->files[i].size;
        void *copy = malloc(length);
        if (!copy && length)
            return MOTECH_ERR_NOMEM;
        if (length)
            memcpy(copy, memory->files[i].data, length);
        *data = copy;
        *size = length;
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

uint64_t Digest_Bytes(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * 0x100000001B3u;
    return hash;
}
