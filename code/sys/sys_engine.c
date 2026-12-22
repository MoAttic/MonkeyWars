/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The engine instance the plugins reach through the composition root.
 */
#include "sys_engine.h"

static MoTechEngine *active;

void Sys_EngineBind(MoTechEngine *engine) {
    active = engine;
}

MoTechEngine *Sys_Engine(void) {
    return active;
}

const MoTechHost *Sys_Host(void) {
    return active ? motech_engine_host(active) : nullptr;
}
