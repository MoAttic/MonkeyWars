/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_public.h"
#include "test_check.h"
#include "qcommon/com_format.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static enum { NONE, WRITE, CLOSE, RENAME } fault;
static char opened[SYS_PATH_SIZE];
/* The linker names each wrapped call and its real one with a reserved name, so the symbol is stated beside the name. */
SDL_IOStream *real_io_open(const char *path, const char *mode) __asm__("__real_SDL_IOFromFile");
size_t real_io_write(SDL_IOStream *stream, const void *ptr, size_t size) __asm__("__real_SDL_WriteIO");
bool real_io_close(SDL_IOStream *stream) __asm__("__real_SDL_CloseIO");
bool real_rename(const char *oldpath, const char *newpath) __asm__("__real_SDL_RenamePath");
SDL_IOStream *wrap_io_open(const char *path, const char *mode) __asm__("__wrap_SDL_IOFromFile");
size_t wrap_io_write(SDL_IOStream *stream, const void *ptr, size_t size) __asm__("__wrap_SDL_WriteIO");
bool wrap_io_close(SDL_IOStream *stream) __asm__("__wrap_SDL_CloseIO");
bool wrap_rename(const char *oldpath, const char *newpath) __asm__("__wrap_SDL_RenamePath");
SDL_IOStream *wrap_io_open(const char *path, const char *mode) {
    if (!strcmp(mode, "wb")) Com_Text(opened, sizeof opened, "%s", path);
    return real_io_open(path, mode);
}
size_t wrap_io_write(SDL_IOStream *stream, const void *ptr, size_t size) {
    return real_io_write(stream, ptr, fault == WRITE && size ? size - 1 : size);
}
bool wrap_io_close(SDL_IOStream *stream) {
    bool result = real_io_close(stream);
    return fault != CLOSE && result;
}
bool wrap_rename(const char *oldpath, const char *newpath) {
    return fault != RENAME && real_rename(oldpath, newpath);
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
    Com_Text(path, sizeof path, "%s/archive.cfg", directory);
    Com_Text(stage, sizeof stage, "%s/archive.cfg.tmp", directory);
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
