/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The move names of a pack fighter, shared by the reader of pack.json and the reader of clips.json.
 */
#ifndef PACK_MOVES_H
#define PACK_MOVES_H

#include <string.h>

/** The named moves, in the order of Pack_ClipId. PACK_MOVE_OTHER stands for a source move with only a number. */
enum { PACK_MOVE_NAMES = 16, PACK_MOVE_OTHER = PACK_MOVE_NAMES };

static const char *const Pack_MoveNames[PACK_MOVE_NAMES] = {
    "portrait",     "idle_breath", "run",   "run_back",  "strafe_left",  "strafe_right", "jump",
    "climb",        "swim_idle",   "swim_forward", "shoot", "swing",     "stab",  "throw",
    "pain",         "death"};

/**
 * Reads a move name.
 * @param name The name.
 * @return Its place among the named moves, PACK_MOVE_OTHER for "move-" and four digits, -1 for no move name.
 */
static inline int Pack_MoveSlot(const char *name)
{
    for (int i = 0; i < PACK_MOVE_NAMES; ++i)
        if (!strcmp(name, Pack_MoveNames[i])) return i;
    if (strncmp(name, "move-", 5) != 0 || strlen(name) != 9) return -1;
    return strspn(name + 5, "0123456789") == 4 ? PACK_MOVE_OTHER : -1;
}

#endif
