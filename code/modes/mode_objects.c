/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one table of the arena objects that belong to one match type. The cartridge lists an arena under one match type
 * alone, so it has no rule to hide them. Here an arena plays other match types too, where such an object would stand with no use.
 */
#include <stddef.h>

#include "PORT/MODE_OBJECTS.H"
#include "modes/mode_state.h"
#include "modes/modes.h"

/** The objects of one match type, from a first to a last number. */
typedef struct ModeObjects {
    ModeObjectForm form;
    int32_t first, last;
    int kind;
} ModeObjects;

static const ModeObjects s_objects[] = {
    {MODE_OBJECT_ACTOR, MODE_ACTOR_MONKEY_PAD, MODE_ACTOR_MONKEY_PAD, MODES_KIND_FRAG_TAG},
    {MODE_OBJECT_ITEM, MODE_ITEM_RETALIATION, MODE_ITEM_RETALIATION, MODES_KIND_FRAG_TAG},
    {MODE_OBJECT_ACTOR, MODE_ACTOR_FLAG_BASE_FIRST, MODE_ACTOR_FLAG_BASE_LAST, MODES_KIND_CAPTURE_THE_FLAG},
    {MODE_OBJECT_ITEM, MODE_ITEM_FLAG, MODE_ITEM_FLAG, MODES_KIND_CAPTURE_THE_FLAG},
};
enum { OBJECTS = sizeof s_objects / sizeof s_objects[0] };

/**
 * Tells whether an object takes part in the match that runs.
 * @param form What the number counts.
 * @param number The number of the object.
 * @return False for an object of another match type, and true for any other.
 */
bool G_ModeHasObject(ModeObjectForm form, int32_t number) {
    for (size_t i = 0; i < OBJECTS; i++) {
        const ModeObjects *objects = &s_objects[i];
        if (objects->form == form && number >= objects->first && number <= objects->last) {
            return g_cartridge_host.match.mode == Modes_Cartridge(objects->kind);
        }
    }
    return true;
}

/**
 * Tells whether a match type needs objects of its own in the arena.
 * @param kind The match type.
 * @return True for a type that the table names.
 */
bool G_ModeNeedsObjects(int kind) {
    for (size_t i = 0; i < OBJECTS; i++) {
        if (s_objects[i].kind == kind) {
            return true;
        }
    }
    return false;
}
