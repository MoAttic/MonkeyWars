/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The unlock question of the additive packs. */
#include "assets/pack_unlock.h"

#include <string.h>

static Pack_UnlockAllFn unlock_all;
static Pack_StepDoneFn step_done;
static void *sources_user;

/**
 * Sets where the answers come from.
 * @param all The Unlock All switch, nullptr for on everywhere.
 * @param done The progress of the steps, nullptr for none done.
 * @param user Handed to both.
 */
void Pack_UnlockSources(Pack_UnlockAllFn all, Pack_StepDoneFn done, void *user)
{
    unlock_all = all;
    step_done = done;
    sources_user = user;
}

/**
 * The one question a menu or a draw asks.
 * @param pack The pack of the entry.
 * @param list The list the entry stands in.
 * @param id Its id.
 * @return true when the entry may be chosen.
 */
bool Pack_EntryOpen(const Pack_Additive *pack, Pack_List list, const char *id)
{
    const bool all = !unlock_all || unlock_all(sources_user, pack->id, list, id);
    if (all && !pack->earned_only[list]) return true;
    for (size_t i = 0; i < pack->unlock_count; ++i) {
        const Pack_Unlock *step = &pack->unlocks[i];
        for (size_t k = 0; k < step->open_count; ++k)
            if (step->opens[k].list == list && !strcmp(step->opens[k].id, id))
                return step_done && step_done(sources_user, pack->id, step->id);
    }
    return true;
}
