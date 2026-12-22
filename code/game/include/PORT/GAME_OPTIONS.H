#ifndef PORT_GAME_OPTIONS_H
#define PORT_GAME_OPTIONS_H
/**
 * @module Reads of the player options the game acts on. Every option is an engine cvar registered by Sys_CvarsRegister.
 */
#include <stdbool.h>

#include "motech/engine.h"
#include "motech/status.h"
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

static inline bool G_OptionToggle(const char *name) {
    return G_OptionInt(name) != 0;
}

/**
 * Tells whether the player weapons draw as the enhanced and remastered models. The g_weaponModels option picks original
 * (0), enhanced (1, only for the models of the weapon class mode 1) or remastered (2).
 * @param player_weapon_class_mode Weapon class mode of the player.
 * @return Non zero for the high detail models.
 */
int use_hd_weapon_models(int player_weapon_class_mode);

/**
 * Same as use_hd_weapon_models for an actor, a computer player draws the high detail models for remastered only.
 * @param computer Non zero for a computer player.
 * @param player_weapon_class_mode Weapon class mode of the player.
 * @return Non zero for the high detail models.
 */
int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);

/**
 * Reads the frame rate the HUD counter shows. Call it once per drawn frame, it measures the rate over one second.
 * @return Frames per second, or -1 while the r_showFps option is off or the first second has not passed.
 */
int G_HudFrameRate(void);

#endif
