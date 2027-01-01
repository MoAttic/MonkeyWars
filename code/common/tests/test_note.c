/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The notes of a run (qcommon/com_note.h) and the log of the engine: a note reaches its sink and never stderr, and only a
 * warning or an error of the engine is a line on stderr. */
#include "motech/engine.h"
#include "qcommon/com_note.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <stdio.h>
#include <string.h>

static char noted[2 * COM_NOTE_BYTES];
static int notes;

static void keep(const char *line) {
    Test_Check(snprintf(noted, sizeof noted, "%s", line) < (int)sizeof noted, "a note is bounded");
    ++notes;
}

static void sinks(void) {
    Com_Note("lost %d", 1);
    Test_Check(notes == 0, "a note with no sink is dropped");
    Com_NoteTo(keep);
    Com_Note("quick-match: arena %d", 27);
    Test_Check(notes == 1 && strcmp(noted, "quick-match: arena 27") == 0, "the sink takes the formatted line");
    static char longer[2 * COM_NOTE_BYTES];
    memset(longer, 'x', sizeof longer - 1);
    Com_Note("%s", longer);
    Test_Check(notes == 2 && strlen(noted) == COM_NOTE_BYTES - 1, "a long note is cut");
}

/* What the engine logs on a level, as stderr shows it. */
static void logged(int level, const char *message, char *text, size_t capacity) {
    FILE *const shown = stderr;
    FILE *file = tmpfile();
    Test_Check(file != nullptr, "a capture file");
    stderr = file;
    Sys_EngineLog(nullptr, level, message);
    stderr = shown;
    rewind(file);
    text[fread(text, 1, capacity - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, "the capture closes");
}

static void engine_levels(void) {
    static const struct {
        int level;
        const char *shown; /* nullptr for a note */
    } lines[] = {{MOTECH_LOG_DEBUG, nullptr},
                 {MOTECH_LOG_INFO, nullptr},
                 {MOTECH_LOG_WARN, "[warn] the line\n"},
                 {MOTECH_LOG_ERROR, "[error] the line\n"},
                 {MOTECH_LOG_ERROR + 1, "[error] the line\n"}};
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i) {
        char text[128];
        const int before = notes;
        logged(lines[i].level, "the line", text, sizeof text);
        Test_Check(strcmp(text, lines[i].shown ? lines[i].shown : "") == 0, "stderr holds warnings and errors alone");
        Test_Check(notes - before == (lines[i].shown ? 0 : 1), "an info line is a note");
    }
    Test_Check(strcmp(noted, "the line") == 0, "the note is the message alone");
}

int main(void) {
    sinks();
    engine_levels();
    return 0;
}
