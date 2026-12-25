/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "prompt_marks.h"

#include <string.h>

int prompt_mark_find(const PromptMarkSet *sets, const char *cart, int language, int string_id,
                          PromptMark *out)
{
    if (!sets || !cart) return 0;
    for (; sets->cart; ++sets) {
        if (strcmp(sets->cart, cart) != 0) continue;
        for (size_t i = 0; sets->marks && i < sets->count; ++i) {
            if (sets->marks[i].language != language || sets->marks[i].string != string_id) continue;
            if (out) *out = sets->marks[i];
            return 1;
        }
        return 0;
    }
    return 0;
}
