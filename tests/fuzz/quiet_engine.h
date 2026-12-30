/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An engine that starts the same way every time: it finds no file, keeps none, and draws its boot seed from no clock. */
#ifndef FUZZ_QUIET_ENGINE_H
#define FUZZ_QUIET_ENGINE_H

#include <stdlib.h>

#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/status.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"

static MoTechFsKind quiet_kind(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_FS_MISSING;
}

static int quiet_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    (void)path;
    (void)max;
    (void)data;
    (void)size;
    return MOTECH_ERR_NOT_FOUND;
}

static int quiet_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    (void)path;
    (void)data;
    (void)size;
    return MOTECH_OK;
}

static int quiet_change(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_OK;
}

static int quiet_list(void *self, const char *dir, MoTechFsNameFn fn, void *user) {
    (void)self;
    (void)dir;
    (void)fn;
    (void)user;
    return MOTECH_ERR_NOT_FOUND;
}

static uint64_t quiet_seed(void *user) {
    (void)user;
    return 1;
}

/** Gives a new engine that holds every option of the game. The caller destroys it. */
static inline MoTechEngine *Fuzz_EngineCreate(void) {
    static const MoTechFs files = {.kind = quiet_kind, .read = quiet_read, .write = quiet_write, .mkdir = quiet_change,
                                   .list = quiet_list, .remove_all = quiet_change};
    static const MoTechEngineConfig config = {
        .table = {(uint32_t)sizeof(MoTechEngineConfig), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
        .fs = &files,
        .entropy = quiet_seed};
    MoTechEngine *engine = motech_engine_create(&config);
    if (engine == nullptr) {
        abort();
    }
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    if (Sys_CvarsRegister(cvars) != MOTECH_OK || Sys_CommandCvarsRegister(cvars) != MOTECH_OK) {
        abort();
    }
    return engine;
}

#endif
