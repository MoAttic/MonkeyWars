/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_note.h"

#include <stdarg.h>
#include <stdio.h>

static Com_NoteSink note_sink;

void Com_NoteTo(Com_NoteSink sink) {
    note_sink = sink;
}

void Com_Note(const char *format, ...) {
    if (!note_sink)
        return;
    char line[COM_NOTE_BYTES];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    note_sink(length < 0 ? format : line);
}
