/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Logging of the Input plugin through the MoTech host table.
 */
#include "in_log.h"

#include <stdarg.h>
#include <stdio.h>

#include "motech/engine.h"
#include "qcommon/com_format.h"
#include "sys/sys_engine.h"

/**
 * Writes one formatted line to the host log.
 * @param level A MoTechLogLevel value.
 * @param format printf style format, the text is limited to 255 bytes.
 */
void IN_Log(int level, const char *format, ...)
{
    if (!format)
        return;
    char text[256];
    va_list args;
    va_start(args, format);
    const int written = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    if (written < 0)
        Com_Text(text, sizeof text, "a log line could not be formatted: %s", format);
    const MoTechHost *host = Sys_Host();
    if (host && host->log)
        host->log(host, level, text);
    else
        (void)fprintf(stderr, "input: %s\n", text);
}
