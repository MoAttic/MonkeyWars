/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_JSON_TEXT_H
#define INST_JSON_TEXT_H
/**
 * @module The growing text the JSON writers of the pack append to: the asset catalog (inst_catalog.h) and the audio cue
 * table and sound bank (inst_cues.h).
 */
#include <stddef.h>

/** A growing text, NUL terminated once something was put. An empty one is all zero. */
typedef struct {
    char *bytes; /**< freed by the owner of the text */
    size_t size, capacity;
} InstJsonText;

/**
 * Appends formatted text.
 *
 * @param t The text.
 * @param format The text to add, 511 bytes at most.
 * @return 0 on success, -1 with errno ENOMEM or EOVERFLOW.
 */
[[gnu::format(printf, 2, 3)]] int inst_json_put(InstJsonText *t, const char *format, ...);
#endif
