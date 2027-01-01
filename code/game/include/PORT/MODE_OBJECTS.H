/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The objects of an arena that belong to one match type: the pad and the banana of Frag Tag, the bases and the flag of
 * Capture the Flag. One table names them, code/modes/mode_objects.c. Everything that shows, wakes, lights or offers such an object
 * asks it, and so does the list of the arenas of a match type.
 */
#ifndef PORT_MODE_OBJECTS_H
#define PORT_MODE_OBJECTS_H

#include <stdbool.h>
#include <stdint.h>

/** What the number of an object counts: the type of a placed actor, or the object id of an item that a spawner offers. */
typedef enum ModeObjectForm { MODE_OBJECT_ACTOR, MODE_OBJECT_ITEM } ModeObjectForm;

/** The actors and the items of the match types, by number. */
enum {
    MODE_ACTOR_MONKEY_PAD = 1614,
    MODE_ACTOR_FLAG_BASE_FIRST = 1619,
    MODE_ACTOR_FLAG_BASE_LAST = 1622,
    MODE_ITEM_RETALIATION = 3030,
    MODE_ITEM_FLAG = 3031
};

/**
 * Tells whether an object takes part in the match that runs.
 * @param form What the number counts.
 * @param number The number of the object.
 * @return False for an object of another match type. True for an object of this one, and for every object of none.
 */
bool G_ModeHasObject(ModeObjectForm form, int32_t number);

/**
 * Tells whether a match type needs objects of its own in the arena. Such a type plays on the arenas made for it alone.
 * @param kind g_currentResultMode.kind.
 * @return True for a type that the table names.
 */
bool G_ModeNeedsObjects(int kind);

#endif
