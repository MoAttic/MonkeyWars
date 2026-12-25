/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Checks, the wrapped allocator and the in memory files of these tests. */
#ifndef AMLP_SUPPORT_H
#define AMLP_SUPPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_pk3.h"
#include "motech/pack.h"

/* Counts a failed check and prints it. */
void Check_That(bool ok, const char *what, const char *file, int line);
/* The exit code of a test: 0 when every check held. */
int Check_Result(void);
/* Drops what the readers print to stderr during a sweep of refusals. Failed checks still print. */
void Stderr_Mute(bool mute);
#define CHECK(x) Check_That((x) ? true : false, #x, __FILE__, __LINE__)

/* Every new heap byte reads as this value, -1 leaves the heap alone. */
void Heap_Fill(int byte);
/* The allocation that many calls ahead returns NULL, 1 being the next one. 0 fails none. */
void Heap_FailAt(size_t nth);
/* True when the allocation asked to fail has been reached. */
bool Heap_Failed(void);
/* Blocks that were allocated by the linked code and not freed. */
long Heap_Live(void);

/* One file served from memory. */
typedef struct {
    const char *path;
    const void *data;
    size_t size;
} MemFile;

/* A stand in for a mounted VFS: files in memory, or the entries of an open .pk3 when pk3 is set. A
 * read returns a heap block of exactly the file size, so a read past it is a sanitizer report. */
typedef struct {
    uint32_t magic;
    const MemFile *files;
    size_t count;
    const Pack_Pk3 *pk3;
} MemVfs;

#define MEM_VFS_MAGIC 0x4D454D56u

/* The VFS handle of a MemVfs, which must start with MEM_VFS_MAGIC. */
static inline MoTechVfs *Mem_Handle(MemVfs *vfs) {
    return (MoTechVfs *)(void *)vfs;
}

/* FNV-1a over bytes, chained through hash. */
uint64_t Digest_Bytes(uint64_t hash, const void *data, size_t size);
#define DIGEST_SEED 0xCBF29CE484222325u

#endif
