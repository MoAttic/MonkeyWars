/**
 * @module Option reads the game code shares: the weapon model detail and the frame rate counter.
 */
#include "PORT/GAME_OPTIONS.H"

#include <stdint.h>

#include "PORT/GAME_LOOP.H"

enum { WEAPON_MODELS_ORIGINAL = 0, WEAPON_MODELS_ENHANCED = 1, WEAPON_MODELS_REMASTERED = 2 };
enum { CLOCK_TICKS_PER_SECOND = 46875000 };

int use_hd_weapon_models(int player_weapon_class_mode) {
    const int mode = G_OptionInt("g_weaponModels");

    if (mode == WEAPON_MODELS_REMASTERED) {
        return 1;
    }
    if (mode == WEAPON_MODELS_ORIGINAL) {
        return 0;
    }
    return player_weapon_class_mode == 1;
}

int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode) {
    if (!computer) {
        return use_hd_weapon_models(player_weapon_class_mode);
    }
    return G_OptionInt("g_weaponModels") == WEAPON_MODELS_REMASTERED;
}

int G_HudFrameRate(void) {
    static uint64_t window_start;
    static int frames;
    static int rate = -1;
    uint64_t now;

    if (!G_OptionToggle("r_showFps")) {
        frames = 0;
        rate = -1;
        return -1;
    }
    now = Game_ClockTicks();
    if (frames == 0) {
        window_start = now;
    }
    ++frames;
    if (now - window_start >= CLOCK_TICKS_PER_SECOND) {
        rate = (int)(((uint64_t)frames * CLOCK_TICKS_PER_SECOND + (now - window_start) / 2) / (now - window_start));
        frames = 0;
    }
    return rate;
}
