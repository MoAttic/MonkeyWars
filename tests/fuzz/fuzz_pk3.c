/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A .pk3 archive through both ways of its reader, the mapping and the plain reads. The reader takes a path, so the bytes lie
 * in a file in memory that has one. */
#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "assets/pack_pk3.h"
#include "fuzz.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "readers.h"

enum { ENTRY_MOST = 65536 };

/** Puts the bytes in the file in memory and gives its path. */
static const char *lay_file(const uint8_t *bytes, size_t size) {
    static char path[64];
    static int file = -1;
    if (file < 0) {
        file = memfd_create("fuzz.pk3", MFD_CLOEXEC);
        if (!Com_Format(path, sizeof path, "/proc/self/fd/%d", file)) {
            abort();
        }
    }
    if (file < 0 || ftruncate(file, 0) != 0 || pwrite(file, bytes, size, 0) != (ssize_t)size) {
        abort();
    }
    return path;
}

static int count_name(void *user, const char *name) {
    (void)name;
    ++*(size_t *)user;
    return MOTECH_OK;
}

/** Reads an entry both ways and tells whether they agree. */
static bool same_entry(const Pack_Pk3 *mapped, const Pack_Pk3 *read, const char *name) {
    void *first = nullptr;
    void *second = nullptr;
    size_t first_size = 0;
    size_t second_size = 0;
    const int status = Pack_Pk3Read(mapped, name, ENTRY_MOST, &first, &first_size);
    bool same = status == Pack_Pk3Read(read, name, ENTRY_MOST, &second, &second_size);
    if (same && status == MOTECH_OK) {
        same = first_size == second_size && memcmp(first, second, first_size) == 0;
    }
    free(first);
    free(second);
    return same;
}

static const char *walk(const Pack_Pk3 *mapped, const Pack_Pk3 *read) {
    char error[128];
    size_t names = 0;
    if (Pack_Pk3Count(mapped) != Pack_Pk3Count(read)) {
        return "both ways find the same entries";
    }
    for (size_t i = 0; i < Pack_Pk3Count(mapped); i++) {
        const char *name = Pack_Pk3Name(mapped, i);
        if (!Pack_Pk3Exists(mapped, name)) {
            return "a listed entry is found by its name";
        }
        if (!same_entry(mapped, read, name)) {
            return "both ways read an entry alike";
        }
    }
    (void)Pack_Pk3ListDir(mapped, "", count_name, &names);
    if (names > Pack_Pk3Count(mapped)) {
        return "the root lists each entry once at most";
    }
    const bool sound = Pack_Pk3Verify(mapped, error, sizeof error) == MOTECH_OK;
    return Fuzz_Promise(sound == (Pack_Pk3Verify(read, error, sizeof error) == MOTECH_OK),
                        "both ways judge an archive alike");
}

static const char *parse(const uint8_t *bytes, size_t size) {
    char error[128];
    const char *path = lay_file(bytes, size);
    Pack_Pk3 *mapped = Pack_Pk3Open(path, error, sizeof error);
    Pack_Pk3 *read = Pack_Pk3OpenPread(path, error, sizeof error);
    const char *broken = Fuzz_Promise((mapped == nullptr) == (read == nullptr), "both ways take the same archives");
    if (mapped != nullptr && read != nullptr) {
        broken = walk(mapped, read);
    }
    Pack_Pk3Close(mapped);
    Pack_Pk3Close(read);
    return broken;
}

static const MoTechFuzzParser PARSER = {.parse = parse};
const MoTechFuzzTarget motech_fuzz_target = {.parser = &PARSER};
