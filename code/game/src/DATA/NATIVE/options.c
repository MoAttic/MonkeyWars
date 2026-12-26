/**
 * @module Option reads the game code shares: the weapon model detail, the censored models and the frame rate counter.
 */
#include "PORT/GAME_OPTIONS.H"

#include <stdint.h>

#include "PORT/CENSORED_EFFECTS.H"
#include "PORT/GAME_LOOP.H"

enum { WEAPON_MODELS_HIGH = 0, WEAPON_MODELS_ORIGINAL = 1, WEAPON_MODELS_LOW = 2 };
enum { CLOCK_TICKS_PER_SECOND = 46875000 };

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
    return (Censored_IsAttachedEffect(kind) || Censored_IsAnimationVariant(kind)) && G_OptionToggle("g_censoredModels");
}

int G_HudFrameRate(void) {
    static bool counting;
    static uint64_t window_start;
    static int frames;
    static int rate = -1;

    if (!G_OptionToggle("r_showFps")) {
        counting = false;
        rate = -1;
        return -1;
    }
    const uint64_t now = Game_ClockTicks();
    if (!counting) {
        counting = true;
        window_start = now;
        frames = 0;
        return rate;
    }
    /* Frames are counted as intervals: the call that opens a window ends no frame of it. */
    ++frames;
    const uint64_t elapsed = now - window_start;
    if (elapsed >= CLOCK_TICKS_PER_SECOND) {
        rate = (int)(((uint64_t)frames * CLOCK_TICKS_PER_SECOND + elapsed / 2) / elapsed);
        window_start = now;
        frames = 0;
    }
    return rate;
}
