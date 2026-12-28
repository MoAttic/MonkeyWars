/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file determinism.c
 * @brief One whole Create Match from the screen mode to the black screen, hashed. Two poisoned
 * fresh runs of the same input give the same bits, and another input gives another digest. The
 * units count built frames, so a tick rate is the number of ticks one second drives through the
 * wipe.
 */
#include <string.h>

#include "harness.h"
#include <math.h>

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

/* The viewport size of each screen mode. */
static const s32 SCREEN_SIZES[][2] = {{284, 222}, {480, 360}, {480, 240}};

typedef struct Input {
    s32 screen, hz;
    uint32_t seed;
    int humans, bots, skill, category, entry, time_limit;
} Input;

static uint64_t s_digest;

static void mix(const void *data, size_t size) {
    const uint8_t *bytes = data;
    for (size_t i = 0; i < size; i++) {
        s_digest = (s_digest ^ bytes[i]) * 0x100000001B3u;
    }
}

static void mix_int(int64_t value) {
    mix(&value, sizeof value);
}

/** Hashes the words the units write: rules, seats, bots, arena, cup and options. */
static void mix_match(void) {
    const MatchOptions *options = &Match_StateGet()->options;

    mix(&options->limit, sizeof options->limit);
    mix(&options->limit_off, sizeof options->limit_off);
    mix_int(options->kill_friend);
    mix_int(options->bots);
    mix_int(options->skill);
    mix_int(g_gameSettings.players);
    mix_int(g_gameSettings.laps);
    mix_int(g_gameSettings.trialScore);
    mix_int(g_gameSettings.trialOther);
    mix_int(g_gameSettings.multiplayerRuleBytes[0]);
    mix_int(g_selectedLevelId);
    mix_int(g_currentResultMode.kind);
    mix_int(g_currentResultMode.goal);
    mix_int(g_scenarioCupProgress.index);
    mix_int(g_scenarioCupProgress.stages);
    mix(g_scenarioCupProgress.played, sizeof g_scenarioCupProgress.played);
    for (int i = 0; i < SEATS; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        mix_int(seat->enabled);
        mix_int(seat->locked);
        if (seat->enabled != 1) {
            continue;
        }
        mix_int(seat->slot);
        mix_int(seat->character);
        if (seat->locked) {
            mix_int(seat->team);
            mix_int(seat->rank);
            mix_int(seat->variant);
            const u8 *end = memchr(seat->name, '\0', sizeof seat->name);
            Test_Check(end != nullptr, "a bot name ends inside its field");
            mix(seat->name, (size_t)(end - seat->name));
        } else {
            mix(seat->weapons, sizeof seat->weapons);
            mix(seat->loadout, sizeof seat->loadout);
        }
    }
}

static uint64_t run(const Input *in, int fill) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};

    s_digest = 0xCBF29CE484222325u;
    Harness_Fresh(fill, in->seed);
    Frontend_ApplyScreenModeValue(in->screen);
    Test_Check(g_hudReferenceViewportWidth == SCREEN_SIZES[in->screen][0] &&
                   g_hudReferenceViewportHeight == SCREEN_SIZES[in->screen][1],
               "the screen mode sets its viewport size");
    mix_int(g_hudReferenceViewportWidth);
    mix_int(g_hudReferenceViewportHeight);

    Harness_SeatHumans(in->humans);
    Test_Check(Equip_BeginSelection() == MOTECH_OK, "the loadout page opens");
    for (int player = 0; player < in->humans; player++) {
        Test_Check(Equip_ConfirmSelection(player) == MOTECH_OK, "a loadout confirms");
    }
    g_seen.stack_depth = 0;
    g_gameSettings.laps = (s8)in->time_limit;
    Harness_OpenOptions(in->category, in->entry);
    Harness_ChooseBots(in->bots, in->skill);
    Test_Check(Harness_Match(MATCH_SCREEN_OPTIONS, MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) ==
                       MOTECH_OK &&
                   G_PauseStartAction(&accept) == MOTECH_OK,
               "the match is accepted");

    /* One second of ticks. A tenth of a second in shows how far this rate has carried the wipe. */
    int black = 0;
    for (int tick = 0; tick < in->hz + SWEEP_STEPS(MENU_SWEEP_MATCH); tick++) {
        G_PauseStartTick(SWEEP_FRAME);
        black += G_PauseStartBlack();
        if (tick + 1 == in->hz / 10) {
            mix_int(MatchWipe_Active() ? (int)lround(MatchWipe_Seconds() * 1000.0) : -1);
        }
    }
    Test_Check(g_seen.starts == 1 && black == in->hz + 1,
               "the match starts once, after the last frame of the wipe at any rate");
    mix_int(black);
    mix_match();
    return s_digest;
}

static uint64_t agreed(const Input *in) {
    const uint64_t first = run(in, POISON_A);
    Test_Check(run(in, POISON_B) == first, "two poisoned fresh runs give the same bits");
    return first;
}

void Determinism_Run(void) {
    static const s32 rates[] = {37, 60, 144, 984};
    static const Input base = {.screen = 1,
                               .hz = 60,
                               .seed = 41,
                               .humans = 1,
                               .bots = 3,
                               .skill = 4,
                               .category = 0,
                               .entry = 1,
                               .time_limit = 10};
    enum { SCREENS = 3, RATES = 4, CHANGES = 7 };
    uint64_t digests[SCREENS * RATES + CHANGES];
    size_t count = 0;

    for (int screen = 0; screen < SCREENS; screen++) {
        for (int rate = 0; rate < RATES; rate++) {
            Input in = base;
            in.screen = screen;
            in.hz = rates[rate];
            digests[count++] = agreed(&in);
        }
    }
    /* Each of these differs from the second screen mode run at 60 ticks in one input. */
    Input changed[CHANGES] = {base, base, base, base, base, base, base};
    changed[0].seed = 42;
    changed[1].humans = 2;
    changed[1].bots = 2;
    changed[2].bots = 2;
    changed[3].skill = 0;
    changed[4].category = 1;
    changed[5].entry = 0;
    changed[6].time_limit = 11;
    for (int i = 0; i < CHANGES; i++) {
        digests[count++] = agreed(&changed[i]);
    }
    for (size_t i = 0; i < count; i++) {
        for (size_t j = i + 1; j < count; j++) {
            Test_Check(digests[i] != digests[j], "another input gives another digest");
        }
    }
}
