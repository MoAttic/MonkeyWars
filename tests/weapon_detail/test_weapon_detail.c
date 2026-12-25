/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weapon model choice over a real engine and the real cvar table: high (0, the default) always draws the detailed
 * models, original (1) only in weapon class mode 1 and low (2) never. A computer player draws them for high only. */
#include "PORT/GAME_OPTIONS.H"

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "test_check.h"

static MoTechEngine *s_engine;

MoTechEngine *Sys_Engine(void) { return s_engine; }
uint64_t Game_ClockTicks(void) { return 0; }

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

/**
 * Checks the choice of the current option value for one, two and four players.
 * @param one Expected player choice in weapon class mode 1.
 * @param more Expected player choice in every other mode.
 * @param computer Expected choice of a computer player in every mode.
 * @param what Description of the option value.
 */
static void check_choice(int one, int more, int computer, const char *what) {
    static const int modes[] = {INT_MIN, -1, 0, 1, 2, 3, 4, INT_MAX};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        const int player = modes[i] == 1 ? one : more;
        Test_Check(use_hd_weapon_models(modes[i]) == player, what);
        Test_Check(use_hd_actor_weapon_models(0, modes[i]) == player, what);
        Test_Check(use_hd_actor_weapon_models(1, modes[i]) == computer, what);
    }
}

int main(void) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr, "the engine is created");
    MoTechCvarRegistry *cvars = motech_engine_cvars(s_engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    check_choice(1, 1, 1, "the default is high");
    Test_Check(motech_cvar_set(cvars, "g_weaponModels", "1") == MOTECH_OK, "original is taken");
    check_choice(1, 0, 0, "original is detailed in weapon class mode 1 only");
    Test_Check(motech_cvar_set(cvars, "g_weaponModels", "2") == MOTECH_OK, "low is taken");
    check_choice(0, 0, 0, "low is never detailed");
    Test_Check(motech_cvar_set(cvars, "g_weaponModels", "0") == MOTECH_OK, "high is taken");
    check_choice(1, 1, 1, "high is always detailed");
    motech_engine_destroy(s_engine);
    return 0;
}
