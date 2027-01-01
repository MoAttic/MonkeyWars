/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The engine instance the plugins reach through the composition root.
 */
#include "sys_engine.h"

#include <stdio.h>

#include "qcommon/com_note.h"

static MoTechEngine *active;

void Sys_EngineBind(MoTechEngine *engine) {
    active = engine;
}

MoTechEngine *Sys_Engine(void) {
    return active;
}

void Sys_EngineLog(void *user, int level, const char *message) {
    (void)user;
    if (level == MOTECH_LOG_DEBUG || level == MOTECH_LOG_INFO)
        Com_Note("%s", message);
    else
        (void)fprintf(stderr, "[%s] %s\n", level == MOTECH_LOG_WARN ? "warn" : "error", message);
}

const MoTechHost *Sys_Host(void) {
    return active ? motech_engine_host(active) : nullptr;
}
