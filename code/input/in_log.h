/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Logging of the Input plugin through the MoTech host table.
 */
#ifndef IN_LOG_H
#define IN_LOG_H

#include "motech/engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Writes one formatted line to the host log.
 * @param level A MoTechLogLevel value.
 * @param format printf style format, the text is limited to 255 bytes.
 */
void IN_Log(int level, const char *format, ...) __attribute__((format(printf, 2, 3)));

#ifdef __cplusplus
}
#endif

#endif
