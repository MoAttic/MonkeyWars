#ifndef PORT_GAME_OPTIONS_H
#define PORT_GAME_OPTIONS_H
/**
 * @module Reads of the player options the game acts on. Every option is an engine cvar registered by Sys_CvarsRegister.
 */
#include <stdbool.h>
#include <stdint.h>

#include "motech/engine.h"
#include "motech/rng.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "PORT/GAME_FAIL.H"

/**
 * Reads a toggle cvar. A cvar that was never registered stops the game, there is no default.
 * @param name Registered cvar name.
 * @return True when the cvar is non zero.
 */
static inline int G_OptionInt(const char *name) {
    int value = 0;
    if (Sys_CvarInt(motech_engine_cvars(Sys_Engine()), name, &value) != MOTECH_OK) {
        G_Fatal("the option cvar %s is not registered", name);
    }
    return value;
}

/**
 * Reads the seed the player pinned, the g_rngSeed cvar of the engine in its whole 64 bit range.
 * @return The seed, or 0 when the run has no pinned seed.
 */
static inline uint64_t G_PinnedSeed(void) {
    const MoTechCvar *cvar = motech_cvar_find(motech_engine_cvars(Sys_Engine()), MOTECH_CVAR_G_RNGSEED);
    uint64_t seed = 0;
    if (!cvar || motech_rng_parse_seed(cvar->string, &seed) != MOTECH_OK) {
        G_Fatal("the seed cvar %s holds no seed", MOTECH_CVAR_G_RNGSEED);
    }
    return seed;
}

/**
 * Restarts every random layer at a match start when the player pinned a seed, so the match repeats.
 * An unpinned run is left alone: a reset there would make every next Quickmatch repeat the first.
 * The intro and title levels have each drawn one event number before the first match loads, so a pinned match starts past
 * those two and its level load makes the sixth event draw, as in the original game.
 */
static inline void G_MatchReseed(void) {
    if (G_PinnedSeed() == 0) {
        return;
    }
    if (motech_engine_reset_rng(Sys_Engine()) != MOTECH_OK) {
        G_Fatal("the engine refused to reset its random numbers at the match start");
    }
    (void)Com_RngSharedEvent();
    (void)Com_RngSharedEvent();
}

static inline bool G_OptionToggle(const char *name) {
    return G_OptionInt(name) != 0;
}

/**
 * Tells whether two views divide side by side. The g_twoPlayerLayout cvar is the one store of the choice: 0 is side by
 * side, 1 is stacked.
 * @return True for side by side columns.
 */
static inline bool G_TwoPlayerColumns(void) {
    return G_OptionInt("g_twoPlayerLayout") == 0;
}

/**
 * Chooses the two player layout through the g_twoPlayerLayout cvar, so the live apply and the camera see it at once.
 * @param columns True for side by side columns, false for stacked rows.
 */
static inline void G_TwoPlayerColumnsSet(bool columns) {
    if (motech_cvar_set(motech_engine_cvars(Sys_Engine()), "g_twoPlayerLayout", columns ? "0" : "1") != MOTECH_OK) {
        G_Fatal("the option cvar g_twoPlayerLayout refused the layout");
    }
}

/**
 * Tells whether the player weapons draw as the high detail models. The g_weaponModels option picks high (0, always),
 * original (1, the cartridge rule: only in weapon class mode 1) or low (2, never).
 * @param player_weapon_class_mode Weapon class mode of the player.
 * @return Non zero for the high detail models.
 */
int use_hd_weapon_models(int player_weapon_class_mode);

/**
 * Same as use_hd_weapon_models for an actor, a computer player draws the high detail models for high only.
 * @param computer Non zero for a computer player.
 * @param player_weapon_class_mode Weapon class mode of the player.
 * @return Non zero for the high detail models.
 */
int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);

/**
 * Counts one picture for the HUD counter. The game calls it once for every picture it hands to the display. The HUD is
 * built 30 times a second and repeated between, so a count of built frames would read 30 at every rate.
 */
void G_PictureShown(void);

/**
 * Reads the frame rate the HUD counter shows, measured over one second of G_PictureShown.
 * @return Pictures per second, or -1 while the r_showFps option is off or the first second has not passed.
 */
int G_HudFrameRate(void);

#endif
