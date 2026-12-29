/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The pack bosses as the Trials ask for them. See TRIALS/BOSS_SOURCE.H. */
#include "TRIALS/BOSS_SOURCE.H"

#include "TRIALS/BOSS_MATCH.H"
#include "trials/boss_catalog.h"
#include "trials/trials_boss.h"

/**
 * Names a pack boss.
 * @param user Unused.
 * @param place Its place in the order of the names.
 * @return The name, or null past the last one.
 */
static const char *source_at(void *user, int place) {
    (void)user;
    const BossSpec *spec = place < 0 ? nullptr : BossCatalog_At((size_t)place);
    return spec ? spec->name : nullptr;
}

/**
 * Gives the arena of a pack boss.
 * @param user Unused.
 * @param id The name of the boss.
 * @return The level, or -1.
 */
static int source_level(void *user, const char *id) {
    (void)user;
    return BossCatalog_Level(id);
}

/**
 * Tells whether a pack boss is a mini-boss.
 * @param user Unused.
 * @param id The name of the boss.
 * @return True for a mini-boss.
 */
static bool source_mini(void *user, const char *id) {
    (void)user;
    return BossCatalog_IsMini(id);
}

/**
 * Gives the body of a pack boss.
 * @param user Unused.
 * @param id The name of the boss.
 * @return The character number, or -1.
 */
static int source_body(void *user, const char *id) {
    (void)user;
    return BossCatalog_Body(id);
}

/**
 * The run counts the falls of its rooms, so the fight counts none.
 * @param user Unused.
 * @param fight The fight of the room.
 * @return MOTECH_OK or the refusal.
 */
static int source_begin(void *user, const TrialsBossFight *fight) {
    (void)user;
    const BossMatchSetup setup = {.name = fight->id, .tier = fight->tier, .respawns = 0};
    return BossMatch_Begin(&setup);
}

/**
 * Ends the fight of a room.
 * @param user Unused.
 */
static void source_end(void *user) {
    (void)user;
    BossMatch_End();
}

/**
 * Lets the Trials reach the fights of the packs.
 */
void G_BossSourceBind(void) {
    const TrialsBossSource source = {
        .at = source_at, .level = source_level, .mini = source_mini, .body = source_body, .begin = source_begin,
        .end = source_end};
    TrialsBoss_SetSource(&source);
}
