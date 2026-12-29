/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The line the audio layer sends to the host log.
 */
#ifndef S_LOG_H
#define S_LOG_H

#include "motech/engine.h"

/**
 * Sends a message to the host log. Nothing is sent without a host that takes one.
 * @param host The engine host table, or null.
 * @param level The MoTechLogLevel.
 * @param text The message.
 */
static inline void S_HostLog(const MoTechHost *host, int level, const char *text)
{
    if (host && host->log)
        host->log(host, level, text);
}

#endif
