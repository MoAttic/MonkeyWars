/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Composition root for the MonkeyWars MoTech engine instance.
 */
#ifndef SYS_ENGINE_H
#define SYS_ENGINE_H

#include "motech/engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Runs the MonkeyWars engine lifecycle from command line arguments through shutdown.
 * @param argc Argument count passed to the executable.
 * @param argv Argument vector passed to the executable.
 * @return Process exit status, zero on clean shutdown.
 */
int Sys_Main(int argc, char **argv);

/**
 * Publishes the engine that Sys_Engine and Sys_Host answer with. Sys_Main binds the engine it creates and binds nullptr
 * before it destroys it.
 * @param engine The engine to publish, or nullptr to withdraw it.
 */
void Sys_EngineBind(MoTechEngine *engine);

/**
 * Returns the active MoTech engine instance.
 * @return Active engine pointer, or nullptr before Sys_Main creates it.
 */
MoTechEngine *Sys_Engine(void);

/**
 * Returns the host service table lent to registered plugins.
 * @return Host service table pointer, or nullptr before Sys_Main creates it.
 */
const MoTechHost *Sys_Host(void);

#ifdef __cplusplus
}
#endif

#endif
