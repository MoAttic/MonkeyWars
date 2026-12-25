/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What stands between a hit and health: the mount's soak, the spawn shield, the protected states,
 * the bastille shield pool, and the feedback a hit that gets through raises. */
#include "harness.h"

#include "COMMON/RENDERCOUNTERS.H"

/** Health lost by one hit on a fresh player with a mount and a shield. */
static s32 lost(int mounted, f32 shield, s32 amount, s32 kind) {
    static int s_mount;

    Harness_Reset(0);
    g_players[VICTIM].mount = mounted ? (void *)&s_mount : 0;
    g_players[VICTIM].shield = shield;
    Harness_Hit(VICTIM, amount, 0, kind);
    return FULL_HEALTH - g_players[VICTIM].health;
}

static void soak(void) {
    Test_Check(lost(0, 0.0f, 10 * POINT, -1) == 10 * POINT,
               "with no mount and no shield a hit lands in full");
    Test_Check(lost(1, 0.0f, 10 * POINT, -1) == 2 * POINT,
               "a mount lets one fifth of a hit through");
    Test_Check(lost(1, 0.0f, 2561, -1) == 512, "the mount's fifth rounds down");
    Test_Check(lost(1, 0.0f, 4, -1) == 0, "a mount soaks a hit under five units whole");
    Test_Check(lost(1, 0.0f, 5, -1) == 1, "five units are the smallest hit a mount passes on");
    Test_Check(lost(0, 60.0f, 10 * POINT, -1) == 0, "a shield soaks a hit whole");
    Test_Check(lost(0, 0.001f, LETHAL_HIT, -1) == 0,
               "the last moment of a shield still soaks a lethal hit");
    Test_Check(lost(0, -1.0f, 10 * POINT, -1) == 10 * POINT,
               "a shield run past zero protects nothing");
    Test_Check(lost(0, 60.0f, 10 * POINT, 32) == 10 * POINT, "kind 32 goes through a shield");
    Test_Check(lost(1, 60.0f, 10 * POINT, 32) == 2 * POINT, "kind 32 is still soaked by a mount");
}

static void protected_states(void) {
    static const int s_round_end[] = {19, 20, 21};

    for (int i = 0; i < 3; ++i) {
        Harness_Reset(0);
        g_players[VICTIM].actionState = (s16)s_round_end[i];
        Harness_Hit(VICTIM, LETHAL_HIT, 0, 32);
        Test_Check(g_players[VICTIM].health == FULL_HEALTH, "a round end state refuses all damage");
    }
    for (int state = 0; state < 2; ++state) {
        Harness_Reset(0);
        g_players[VICTIM].actionState = (s16)state;
        Harness_Hit(VICTIM, LETHAL_HIT, 0, -1);
        Test_Check(g_players[VICTIM].health == FULL_HEALTH && g_log.states == 0,
                   "a player who has not entered play refuses damage");
    }
    Harness_Reset(0);
    g_world.frozen = 1;
    Harness_Hit(VICTIM, LETHAL_HIT, 0, 32);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH, "a frozen world refuses all damage");

    Harness_Reset(0);
    g_gameSettings.flags = 1;
    Harness_Hit(VICTIM, 10 * POINT, 0, -1);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH,
               "the protected game flag refuses ordinary damage");
    Harness_Hit(VICTIM, 10 * POINT, 0, 32);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH - 10 * POINT,
               "kind 32 passes the protected game flag");
}

static void arm_bastille(s32 pool, int team) {
    Harness_Reset(0);
    g_gameSettings.counters.enabled = 1;
    g_gameSettings.counters.m_nBastilleShield = pool;
    g_gameSettings.playerSettings[VICTIM].character = 11;
    g_gameSettings.playerSettings[VICTIM].team = (u8)team;
}

static void bastille_pool(void) {
    static const s32 s_timers[] = {75, 60, 60};

    arm_bastille(50, 0);
    Harness_Hit(VICTIM, 10 * POINT, 0, -1);
    Test_Check(g_gameSettings.counters.m_nBastilleShield == 40,
               "the bastille pool drains by whole points");
    Test_Check(g_players[VICTIM].health == FULL_HEALTH && g_log.states == 0,
               "the pool takes the hit for health");
    Harness_Hit(VICTIM, POINT - 1, 0, -1);
    Test_Check(g_gameSettings.counters.m_nBastilleShield == 40 &&
                   g_players[VICTIM].health == FULL_HEALTH,
               "a hit under a point is soaked without draining the pool");

    for (int team = 0; team < 3; ++team) {
        arm_bastille(50, team);
        Harness_Hit(VICTIM, LETHAL_HIT, 0, -1);
        Test_Check(g_gameSettings.counters.m_nBastilleShield == 0,
                   "an overkill leaves the pool at zero");
        Test_Check(g_players[VICTIM].health == FULL_HEALTH,
                   "the breaking hit does not spill into health");
        Test_Check(g_log.states == 1 && g_log.last_state == 45,
                   "a broken pool sends the player to state 45");
        Test_Check(g_gameSettings.counters.m_nBastilleTimer == s_timers[team],
                   "the team picks the pool's timer");
        Harness_Hit(VICTIM, 10 * POINT, 0, -1);
        Test_Check(g_players[VICTIM].health == FULL_HEALTH - 10 * POINT,
                   "after the pool breaks health takes hits");
    }
}

/** Set health, then hit a player whose weapon model follows the health thresholds. */
static int places_after(s32 health, s32 amount) {
    Harness_Reset(0);
    g_players[VICTIM].fxFlags = 0x100;
    g_players[VICTIM].health = health;
    Harness_Hit(VICTIM, amount, 0, -1);
    return g_log.places;
}

static void thresholds(void) {
    Test_Check(places_after(13000, 1000) == 1,
               "dropping through half health places the player again");
    Test_Check(g_log.last_place_model == 7 && g_log.last_place_reset == 1,
               "the current item is placed with a reset");
    Test_Check(places_after(12800, 1000) == 0,
               "starting on half health does not count as dropping through it");
    Test_Check(places_after(13800, 1000) == 0, "landing on half health does not drop through it");
    Test_Check(places_after(6500, 200) == 1, "the quarter threshold counts");
    Test_Check(places_after(3300, 200) == 1, "the eighth threshold counts");
    Test_Check(places_after(13000, LETHAL_HIT) == 0, "a lethal hit places nobody");
}

static void feedback(void) {
    Harness_Reset(0);
    g_players[VICTIM].health = 3841;
    Harness_Hit(VICTIM, 1, 0, -1);
    Test_Check(g_log.messages == 1, "reaching fifteen points warns once");
    Harness_Hit(VICTIM, 1, 0, -1);
    Test_Check(g_log.messages == 1, "a player already low is not warned again");
    Test_Check(g_log.rumbles == 0, "a hit under a point does not rumble");

    Harness_Reset(0);
    Harness_Hit(VICTIM, POINT, 0, -1);
    Test_Check(g_log.flashes == 1 && g_log.last_intensity == 128 && g_log.last_delay == 30,
               "a small hit flashes at the floor intensity");
    Test_Check(g_log.rumbles == 1 && g_log.last_rumble > 0.066f && g_log.last_rumble < 0.067f,
               "one point rumbles at the rumble scale");
    Harness_Hit(VICTIM, 40 * POINT, 0, -1);
    Test_Check(g_log.last_intensity == 255 && g_log.last_rumble == 1.0f,
               "a heavy hit clamps flash and rumble");
    Test_Check(g_players[VICTIM].forceMarkerCounter == 100, "the hit counter caps at one hundred");
    Test_Check(g_players[VICTIM].actor.behavior.health == g_players[VICTIM].health &&
                   g_players[VICTIM].weapon.behavior.health == g_players[VICTIM].health,
               "the body and weapon actors mirror the health");
}

void Test_Protection(void) {
    soak();
    protected_states();
    bastille_pool();
    thresholds();
    feedback();
}
