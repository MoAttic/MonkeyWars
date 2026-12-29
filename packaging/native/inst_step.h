/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one text form of a step of an extraction, which an import reports through its progress callback and the
 * opening extraction screen reads back: an activity, a file and a count or a write rate. It is the form the line under the
 * bar of that screen has:
 *   Reading {file}  ({n} / {total})     Unpacking {file}  ({n} / {total})     Checking {file}  ({n} / {total})
 *   Writing {file}  {rate} MB/s         Building index  ({n} / {total})
 */
#ifndef INST_STEP_H
#define INST_STEP_H

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_format.h"

/** Bytes of the longest step text including the NUL. A longer file name is cut at its front. */
#define INST_STEP_TEXT_CAP 96
/** Bytes of the longest file name a step holds including the NUL. */
#define INST_STEP_FILE_CAP 56

/** What a step does. */
typedef enum InstStepActivity {
    INST_STEP_READING = 0,
    INST_STEP_UNPACKING,
    INST_STEP_WRITING,
    INST_STEP_CHECKING,
    INST_STEP_INDEXING,
} InstStepActivity;

/** A step read back from its text. INDEXING has no file, WRITING has a rate and no count. */
typedef struct InstStep {
    InstStepActivity activity;
    char file[INST_STEP_FILE_CAP];
    uint32_t done, total;
    double rate; /* MB written a second */
} InstStep;

/* The name as a step holds it: its end, with every character a screen cannot set as a question mark. */
static inline void inst_step_file(char out[INST_STEP_FILE_CAP], const char *file) {
    size_t length = strlen(file);
    const bool cut = length >= INST_STEP_FILE_CAP;
    if (cut) {
        file += length - (INST_STEP_FILE_CAP - 4);
        length = INST_STEP_FILE_CAP - 4;
    }
    size_t at = 0;
    for (; cut && at < 3; ++at)
        out[at] = '.';
    for (size_t i = 0; i < length; ++i, ++at)
        out[at] = file[i] >= ' ' && file[i] <= '~' ? file[i] : '?';
    out[at] = '\0';
}

/** Writes a step that counts: `done` of `total` files, of which done is held to total. */
static inline void inst_step_counted(char out[INST_STEP_TEXT_CAP], InstStepActivity activity, const char *file,
                                     size_t done, size_t total) {
    static const char *const verbs[] = {"Reading", "Unpacking", "Writing", "Checking", "Building index"};
    const uint32_t of = total ? (uint32_t)total : 1u;
    const uint32_t at = done < of ? (uint32_t)done : of;
    if (activity == INST_STEP_INDEXING) {
        Com_Text(out, INST_STEP_TEXT_CAP, "%s  (%" PRIu32 " / %" PRIu32 ")", verbs[activity], at, of);
        return;
    }
    char name[INST_STEP_FILE_CAP];
    inst_step_file(name, file);
    Com_Text(out, INST_STEP_TEXT_CAP, "%s %s  (%" PRIu32 " / %" PRIu32 ")", verbs[activity], name, at, of);
}

/** Writes a step that writes a file at `rate` MB a second. */
static inline void inst_step_written(char out[INST_STEP_TEXT_CAP], const char *file, double rate) {
    char name[INST_STEP_FILE_CAP];
    inst_step_file(name, file);
    Com_Text(out, INST_STEP_TEXT_CAP, "Writing %s  %.1f MB/s", name, rate >= 0.0 && rate < 1e6 ? rate : 0.0);
}

/* Reads "(n / total)" that ends the text at `open`. */
static inline bool inst_step_count(const char *open, InstStep *out) {
    char *end = nullptr;
    const unsigned long done = strtoul(open + 1, &end, 10);
    if (end == open + 1 || strncmp(end, " / ", 3) != 0)
        return false;
    const char *second = end + 3;
    const unsigned long total = strtoul(second, &end, 10);
    const bool closed = end != second && strcmp(end, ")") == 0;
    const bool counted = total > 0 && total <= UINT32_MAX;
    if (!closed || !counted || done > total)
        return false;
    out->done = (uint32_t)done;
    out->total = (uint32_t)total;
    return true;
}

/** Reads a step back. False, with out unchanged, for a text that is not one. */
static inline bool inst_step_parse(const char *text, InstStep *out) {
    static const struct {
        const char *lead;
        InstStepActivity activity;
    } leads[] = {{"Reading ", INST_STEP_READING},
                 {"Unpacking ", INST_STEP_UNPACKING},
                 {"Writing ", INST_STEP_WRITING},
                 {"Checking ", INST_STEP_CHECKING},
                 {"Building index", INST_STEP_INDEXING}};
    if (!text || !out)
        return false;
    for (size_t i = 0; i < sizeof leads / sizeof leads[0]; ++i) {
        const size_t lead = strlen(leads[i].lead);
        if (strncmp(text, leads[i].lead, lead) != 0)
            continue;
        InstStep step = {.activity = leads[i].activity};
        const char *rest = text + lead;
        const char *gap = nullptr;
        for (const char *at = strstr(rest, "  "); at; at = strstr(at + 1, "  "))
            gap = at;
        if (!gap)
            return false;
        const size_t length = (size_t)(gap - rest);
        if (length >= sizeof step.file || (length == 0) != (step.activity == INST_STEP_INDEXING))
            return false;
        memcpy(step.file, rest, length);
        if (step.activity == INST_STEP_WRITING) {
            char *end = nullptr;
            step.rate = strtod(gap + 2, &end);
            if (end == gap + 2 || strcmp(end, " MB/s") != 0 || !(step.rate >= 0.0))
                return false;
        } else if (gap[2] != '(' || !inst_step_count(gap + 2, &step)) {
            return false;
        }
        *out = step;
        return true;
    }
    return false;
}

#endif
