/**
 * @module Option reads the game code shares: the weapon model detail, the censored models and the frame rate counter.
 */
#include "PORT/GAME_OPTIONS.H"

#include <stdint.h>

#include "PORT/CENSORED_EFFECTS.H"
#include "PORT/GAME_LOOP.H"

enum { WEAPON_MODELS_HIGH = 0, WEAPON_MODELS_ORIGINAL = 1, WEAPON_MODELS_LOW = 2 };
enum { NANOSECONDS_PER_SECOND = 1000000000 };

int use_hd_weapon_models(int player_weapon_class_mode) {
    const int mode = G_OptionInt("g_weaponModels");

    if (mode == WEAPON_MODELS_HIGH) {
        return 1;
    }
    if (mode == WEAPON_MODELS_LOW) {
        return 0;
    }
    return player_weapon_class_mode == 1;
}

int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode) {
    if (!computer) {
        return use_hd_weapon_models(player_weapon_class_mode);
    }
    return G_OptionInt("g_weaponModels") == WEAPON_MODELS_HIGH;
}

int G_CensorsEffect(int kind) {
    const bool censored = Censored_IsAttachedEffect(kind) || Censored_IsAnimationVariant(kind);
    return censored && G_OptionToggle("g_censoredModels");
}

/* The pictures shown in the window that runs, and the rate of the last whole window, -1 before there is one. */
static bool counting;
static uint64_t window_start;
static int pictures;
static int shown_rate = -1;

void G_PictureShown(void) {
    if (!G_OptionToggle("r_showFps")) {
        counting = false;
        shown_rate = -1;
        return;
    }
    const uint64_t now = Game_ClockTicks();
    if (!counting) {
        counting = true;
        window_start = now;
        pictures = 0;
        return;
    }
    /* Pictures are counted as intervals: the one that opens a window ends no interval of it. */
    ++pictures;
    const uint64_t elapsed = now - window_start;
    if (elapsed >= NANOSECONDS_PER_SECOND) {
        shown_rate = (int)(((uint64_t)pictures * NANOSECONDS_PER_SECOND + elapsed / 2) / elapsed);
        window_start = now;
        pictures = 0;
    }
}

int G_HudFrameRate(void) {
    return G_OptionToggle("r_showFps") ? shown_rate : -1;
}
