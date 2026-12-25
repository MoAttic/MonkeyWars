/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "sys/sys_public.h"
#include "test_check.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static enum { NONE, WRITE, CLOSE, RENAME } fault;
static char opened[SYS_PATH_SIZE];
SDL_IOStream *__real_SDL_IOFromFile(const char *path, const char *mode);
size_t __real_SDL_WriteIO(SDL_IOStream *stream, const void *ptr, size_t size);
bool __real_SDL_CloseIO(SDL_IOStream *stream);
bool __real_SDL_RenamePath(const char *oldpath, const char *newpath);
SDL_IOStream *__wrap_SDL_IOFromFile(const char *path, const char *mode) {
    if (!strcmp(mode, "wb")) (void)snprintf(opened, sizeof opened, "%s", path);
    return __real_SDL_IOFromFile(path, mode);
}
size_t __wrap_SDL_WriteIO(SDL_IOStream *stream, const void *ptr, size_t size) {
    return __real_SDL_WriteIO(stream, ptr, fault == WRITE && size ? size - 1 : size);
}
bool __wrap_SDL_CloseIO(SDL_IOStream *stream) {
    bool result = __real_SDL_CloseIO(stream);
    return fault != CLOSE && result;
}
bool __wrap_SDL_RenamePath(const char *oldpath, const char *newpath) {
    return fault != RENAME && __real_SDL_RenamePath(oldpath, newpath);
}
bool Sys_IfaceFault(const char *name) { (void)name; return false; }
void *Sys_Alloc(size_t size) { return calloc(1, size); }
void Sys_Free(void *memory) { free(memory); }
static void read_bytes(const char *path, const char *expect) {
    char bytes[128]; FILE *file = fopen(path, "rb");
    Test_Check(file != NULL, "destination still readable");
    size_t size = fread(bytes, 1, sizeof bytes, file);
    Test_Check(!ferror(file) && fclose(file) == 0 && size == strlen(expect) &&
               !memcmp(bytes, expect, size), "destination contains exact expected bytes");
}
int main(void) {
    char directory[] = "config-io-XXXXXX";
    Test_Check(mkdtemp(directory) != NULL, "isolated same-filesystem fixture");
    char path[SYS_PATH_SIZE], stage[SYS_PATH_SIZE];
    (void)snprintf(path, sizeof path, "%s/archive.cfg", directory);
    (void)snprintf(stage, sizeof stage, "%s/archive.cfg.tmp", directory);
    const char *old = "previous complete archive\n", *next = "complete replacement\nwith all bytes\n";
    Test_Check(Sys_WriteFile(path, old, strlen(old)), "seed old archive through real writer");
    for (fault = WRITE; fault <= RENAME; ++fault) {
        Test_Check(!Sys_WriteFile(path, next, strlen(next)), "injected IO refusal returned");
        Test_Check(!strcmp(opened, stage), "staging is beside destination");
        read_bytes(path, old);
        Test_Check(access(stage, F_OK) != 0, "failed staging file removed");
    }
    fault = NONE;
    Test_Check(Sys_WriteFile(path, next, strlen(next)), "publish complete replacement");
    read_bytes(path, next);
    Test_Check(access(stage, F_OK) != 0, "successful stage renamed");
    Test_Check(!Sys_WriteFile(NULL, next, strlen(next)) && !Sys_WriteFile("", next, strlen(next)),
               "invalid destination refused");
    Test_Check(unlink(path) == 0 && rmdir(directory) == 0, "fixture removed");
    return 0;
}
