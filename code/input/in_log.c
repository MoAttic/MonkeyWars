/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Logging of the Input plugin through the MoTech host table.
 */
#include "in_log.h"

#include <stdarg.h>
#include <stdio.h>

#include "motech/engine.h"
#include "sys/sys_engine.h"

/**
 * Writes one formatted line to the host log.
 * @param level A MoTechLogLevel value.
 * @param format printf style format, the text is limited to 255 bytes.
 */
void IN_Log(int level, const char *format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    const MoTechHost *host = Sys_Host();
    if (host && host->log)
        host->log(host, level, text);
    else
        fprintf(stderr, "input: %s\n", text);
}
