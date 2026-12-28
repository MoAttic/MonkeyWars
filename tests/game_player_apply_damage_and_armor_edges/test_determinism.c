/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One scripted fight, run at odd tick rates on players whose unset bytes are poisoned two ways. */
#include "harness.h"

extern void Playerai_ApplyDamageOverTime(SharedPlayer *player, void *source, f32 frameStep);
extern void Playerai_StartDamageTimer(void *player, f32 target, f32 rate, void *source, s32 tag);
extern void Playerai_UpdateDamageTimers(void *player, f32 frameStep);
extern void Player_ResetRespawnedPlayer(SharedPlayer *player);

typedef struct Fight {
    s32 hit;
    int mounted;
    int friendly_fire;
} Fight;

static uint64_t mix(uint64_t digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        digest = (digest ^ bytes[i]) * 1099511628211ULL;
    }
    return digest;
}
#define MIX(value) digest = mix(digest, &(value), sizeof(value))

static uint64_t observe(uint64_t digest) {
    for (int i = 0; i < PLAYERS; ++i) {
        const SharedPlayer *player = &g_players[i];
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        MIX(player->health);
        MIX(player->shield);
        MIX(player->reserve);
        MIX(player->surfaced);
        MIX(player->actionState);
        MIX(player->roundResetWordB);
        MIX(player->forceMarkerCounter);
        MIX(player->killHistoryIndex);
        MIX(record->score);
        MIX(record->total);
    }
    MIX(g_log.states);
    MIX(g_log.last_state);
    MIX(g_log.deaths);
    MIX(g_log.flashes);
    MIX(g_log.last_intensity);
    MIX(g_log.rumbles);
    MIX(g_log.last_rumble);
    MIX(g_log.hit_sounds);
    MIX(g_log.messages);
    return digest;
}

/** Four times the tick rate in frames: the other player shoots, the ground and a burn work on the
 * victim, and the dead return. */
static uint64_t run(uint8_t fill, int hz, Fight fight) {
    static int s_mount;
    uint64_t digest = 14695981039346656037ULL;

    Harness_Reset(fill);
    g_gameSettings.counters.teams = 1;
    g_gameSettings.multiplayerRuleBytes[0] = (u8)fight.friendly_fire;
    g_players[VICTIM].mount = fight.mounted ? (void *)&s_mount : 0;
    g_frameElapsedTime = 60.0f / (f32)hz;
    for (int frame = 0; frame < hz * 4; ++frame) {
        if (frame % (hz / 2) == 0) {
            Harness_Packet(VICTIM, &g_players[OTHER].actor, fight.hit, 0);
        }
        if (frame == hz) {
            Playerai_StartDamageTimer(&g_players[VICTIM], 40.0f, 2.0f, 0, 0);
        }
        Playerai_UpdateDamageTimers(&g_players[VICTIM], g_frameElapsedTime);
        if (frame % (hz / 8) == 0) {
            g_players[VICTIM].surfaced = 300;
            Playerai_ApplyDamageOverTime(&g_players[VICTIM], 0, g_frameElapsedTime);
        }
        if (g_players[VICTIM].health == 0 && frame % hz == hz - 1) {
            g_players[VICTIM].computerControlled = 1;
            Player_ResetRespawnedPlayer(&g_players[VICTIM]);
            g_players[VICTIM].computerControlled = 0;
            g_players[VICTIM].shield = 0.0f;
        }
        digest = observe(digest);
    }
    Test_Check(g_log.deaths >= 1, "the scripted fight reaches a death");
    return digest;
}

void Test_Determinism(void) {
    static const int s_rates[] = {37, 60, 144, 984};
    const Fight base = {.hit = 80 * POINT, .mounted = 0, .friendly_fire = 1};
    const Fight harder = {.hit = 80 * POINT + 1, .mounted = 0, .friendly_fire = 1};
    const Fight mounted = {.hit = 80 * POINT, .mounted = 1, .friendly_fire = 1};
    const Fight spared = {.hit = 80 * POINT, .mounted = 0, .friendly_fire = 0};

    for (int i = 0; i < 4; ++i) {
        const int hz = s_rates[i];
        const uint64_t digest = run(0xA5, hz, base);
        Test_Check(run(0x5A, hz, base) == digest, "the poison of unset bytes changes nothing");
        Test_Check(run(0xA5, hz, base) == digest, "a rerun repeats itself");
        Test_Check(run(0xA5, hz, harder) != digest, "one more unit of damage changes the fight");
        Test_Check(run(0xA5, hz, mounted) != digest, "a mount changes the fight");
        Test_Check(run(0xA5, hz, spared) != digest, "friendly fire changes the fight");
    }
}
