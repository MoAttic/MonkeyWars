/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio cue table of inst_cues.h. */
#include "packaging/native/inst_cues.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/**
 * Adds a row.
 * @param list The list.
 * @param id The id.
 * @param path The pack relative file, at most 95 bytes, no quote, backslash or control character.
 * @param gain The gain, finite and not negative.
 * @param loop Whether the sound loops.
 * @return 0 on success, -1 with errno EINVAL or ENOMEM.
 */
int inst_cue_add(InstCueList *list, uint32_t id, const char *path, float gain, bool loop)
{
    if (!list || !path || strlen(path) >= sizeof list->rows->path || strpbrk(path, "\"\\") || !isfinite(gain) || gain < 0.0f) {
        errno = EINVAL;
        return -1;
    }
    for (const char *c = path; *c; ++c)
        if ((unsigned char)*c < 0x20) {
            errno = EINVAL;
            return -1;
        }
    if (list->count == list->capacity) {
        const size_t capacity = list->capacity ? 2 * list->capacity : 256;
        InstCue *grown = realloc(list->rows, capacity * sizeof *grown);
        if (!grown) return -1;
        list->rows = grown;
        list->capacity = capacity;
    }
    InstCue *row = &list->rows[list->count++];
    *row = (InstCue){.id = id, .gain = gain, .loop = loop};
    strcpy(row->path, path);
    return 0;
}

/**
 * Releases a list.
 * @param list The list, may be empty.
 */
void inst_cue_free(InstCueList *list)
{
    if (list) free(list->rows);
    if (list) *list = (InstCueList){0};
}

/**
 * Appends one array of rows to the text.
 * @param text The text, grown here.
 * @param size The text length so far.
 * @param capacity The text capacity so far.
 * @param name The array name.
 * @param list The rows.
 * @return 0 on success, -1 when memory is gone.
 */
static int append_rows(char **text, size_t *size, size_t *capacity, const char *name, const InstCueList *list)
{
    for (size_t i = 0; i <= list->count; ++i) {
        char piece[256];
        int n;
        if (i == 0) n = snprintf(piece, sizeof piece, "%s\"%s\":[", (*text)[*size - 1] == '{' ? "" : ",", name);
        else {
            const InstCue *r = &list->rows[i - 1];
            char gain[48];
            snprintf(gain, sizeof gain, "%.6g", (double)r->gain);
            for (char *c = gain; *c; ++c)
                if (*c == ',') *c = '.';
            n = snprintf(piece, sizeof piece, "%s{\"id\":%u,\"path\":\"%s\",\"gain\":%s,\"loop\":%s}", i > 1 ? "," : "", r->id,
                         r->path, gain, r->loop ? "true" : "false");
        }
        if (n < 0 || (size_t)n >= sizeof piece) return -1;
        if (*size + (size_t)n + 4 > *capacity) {
            size_t grown = *capacity ? 2 * *capacity : 4096;
            while (grown < *size + (size_t)n + 4) grown *= 2;
            char *bigger = realloc(*text, grown);
            if (!bigger) return -1;
            *text = bigger;
            *capacity = grown;
        }
        memcpy(*text + *size, piece, (size_t)n + 1);
        *size += (size_t)n;
    }
    memcpy(*text + *size, "]", 2);
    ++*size;
    return 0;
}

/**
 * Tells whether a list holds a row of one id.
 * @param list The list.
 * @param id The id.
 * @return True when a row has the id.
 */
static bool has_id(const InstCueList *list, uint32_t id)
{
    for (size_t i = 0; i < list->count; ++i)
        if (list->rows[i].id == id) return true;
    return false;
}

/**
 * Builds the JSON text of the table.
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param out Receives a malloc'd NUL terminated text, freed by the caller.
 * @param size Receives its length without the NUL.
 * @return 0 on success, -1 with errno EINVAL for an empty list, EILSEQ for a table without a required id, ENOMEM.
 */
int inst_cues_build(const InstCueList *cues, const InstCueList *tracks, char **out, size_t *size)
{
    char *text = nullptr;
    size_t length = 0, capacity = 0;
    if (!cues || !tracks || !out || !size || !cues->count || !tracks->count) {
        errno = EINVAL;
        return -1;
    }
    static const uint32_t required[] = INST_CUES_REQUIRED_CUES;
    bool complete = has_id(tracks, INST_CUES_REQUIRED_TRACK);
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i) complete = complete && has_id(cues, required[i]);
    if (!complete) {
        errno = EILSEQ; /* a table without a cue the screens play is refused, never a silent cue */
        return -1;
    }
    /* the opening brace, then the two arrays, then the closing brace */
    capacity = 4096;
    text = malloc(capacity);
    if (!text) return -1;
    text[length++] = '{';
    text[length] = 0;
    if (append_rows(&text, &length, &capacity, "cues", cues) || append_rows(&text, &length, &capacity, "tracks", tracks)) {
        free(text);
        errno = ENOMEM;
        return -1;
    }
    if (length + 2 > capacity) {
        char *bigger = realloc(text, length + 2);
        if (!bigger) {
            free(text);
            errno = ENOMEM;
            return -1;
        }
        text = bigger;
    }
    text[length++] = '}';
    text[length] = 0;
    *out = text;
    *size = length;
    return 0;
}

/**
 * Writes data/audio/cues.json below the staging folder.
 * @param stage The staging folder.
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_cues_write(const char *stage, const InstCueList *cues, const InstCueList *tracks, InstWriteFile write)
{
    char dir[4096], path[4096];
    char *text;
    size_t size;
    if (!stage || !write) {
        errno = EINVAL;
        return -1;
    }
    if (snprintf(dir, sizeof dir, "%s/data", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (mkdir(dir, 0755) && errno != EEXIST) return -1;
    if (snprintf(dir, sizeof dir, "%s/data/audio", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if ((mkdir(dir, 0755) && errno != EEXIST) || snprintf(path, sizeof path, "%s/" INST_CUES_FILE, stage) >= (int)sizeof path ||
        inst_cues_build(cues, tracks, &text, &size))
        return -1;
    const int result = write(path, (const uint8_t *)text, size);
    free(text);
    return result;
}
