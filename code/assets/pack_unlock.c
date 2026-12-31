/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The unlock question of the additive packs. */
#include "assets/pack_unlock.h"

#include <string.h>

static Pack_UnlockAllFn unlock_all;
static void *unlock_all_user;
static Pack_StepDoneFn step_done;
static void *step_done_user;

/**
 * Sets who answers for the Unlock All switches. The progress of the steps stays as it is.
 * @param all The switch, nullptr for on everywhere.
 * @param user Handed to it.
 */
void Pack_UnlockSwitches(Pack_UnlockAllFn all, void *user)
{
    unlock_all = all;
    unlock_all_user = user;
}

/**
 * Sets who answers for the progress of the steps. The Unlock All switches stay as they are.
 * @param done The progress, nullptr for none done.
 * @param user Handed to it.
 */
void Pack_UnlockProgress(Pack_StepDoneFn done, void *user)
{
    step_done = done;
    step_done_user = user;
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
    const bool all = !unlock_all || unlock_all(unlock_all_user, pack->id, list, id);
    if (all && !pack->earned_only[list]) return true;
    for (size_t i = 0; i < pack->unlock_count; ++i) {
        const Pack_Unlock *step = &pack->unlocks[i];
        for (size_t k = 0; k < step->open_count; ++k)
            if (step->opens[k].list == list && !strcmp(step->opens[k].id, id))
                return step_done && step_done(step_done_user, pack->id, step->id);
    }
    return true;
}
