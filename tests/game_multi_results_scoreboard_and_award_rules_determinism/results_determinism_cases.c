/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A finished match gives the same record, sweep, snapshot, tree and layout whatever filled the
 * memory before it, at odd sizes and tick rates, and each of those inputs shows in the digest. A
 * match leaves nothing behind for the next one. */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "results_fixture.h"
#include "test_matrix.h"

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

static uint64_t s_digest;

/** FNV-1a over some bytes. */
static void mix(const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++) {
        s_digest = (s_digest ^ bytes[i]) * 1099511628211u;
    }
}

static void mix_int(int value) {
    mix(&value, sizeof value);
}

static void mix_text(const char *text) {
    mix(text ? text : "", text ? strlen(text) + 1 : 1);
}

/** The words of the snapshot and every number of it. */
static void mix_view(const ResultsView *view) {
    mix_int((int)view->goal);
    mix_int(view->seats);
    mix_text(view->level);
    mix_text(view->save);
    mix_int(view->can_save);
    mix_int(view->quick);
    for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
        const ResultsSeat *seat = &view->seat[i];
        mix_text(seat->name);
        mix_text(seat->title);
        const int numbers[] = {seat->portrait, seat->team,        seat->frags,
                               seat->deaths,   seat->hit_percent, seat->objective,
                               seat->medals,   seat->medal[0],    seat->medal[1]};
        mix(numbers, sizeof numbers);
    }
}

/** Every node of a page: what it is, what it says and where it stands. */
static void mix_tree(const MwuiNode *node) {
    mix_int((int)node->kind);
    mix_int(node->id);
    mix_int(node->alpha);
    mix_int(node->disabled);
    mix_int(node->child_count);
    mix_text(node->text_key);
    mix(&node->cells, sizeof node->cells);
    for (int i = 0; i < node->child_count; i++) {
        mix_tree(&node->children[i]);
    }
}

/** A team match of four humans and four bots with something in every column. */
static void team_match(int poison, int first_frags) {
    Fixture_Match(RESULTS_GOAL_TEAM_FRAGS, poison);
    static const char *const names[] = {"ANA", "BEN", "CAL", "DEE", "EVE", "FOX", "GUS", "HAL"};
    for (int slot = 0; slot < SLOTS; slot++) {
        Shared_PlayerSettingsRecord *record = slot < HUMANS
                                                  ? Fixture_Human(slot, names[slot], slot * 3)
                                                  : Fixture_Bot(slot, names[slot], slot);
        record->rank = (u8)(slot % 2);
        record->unknown02 = (s16)(slot % 3);
        record->total = (s16)(slot == 2 ? 5 : 0);
        g_playerHitCounts[slot] = slot * 7;
    }
    g_gameSettings.playerSettings[0].score = (s16)first_frags;
    g_gameSettings.counters.scores[0] = 12;
    g_gameSettings.counters.scores[1] = 16;
}

/**
 * Finishes one match from poisoned memory, plays one second of ticks and solves the page at a size.
 * @return The digest of the run.
 */
static uint64_t run(int poison, const TestMatrixSize *size, unsigned hz, int first_frags) {
    static MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const UI_ScreenDef *def = Fixture_Screen(RESULTS_OWNER_RESULTS);
    ResultsView view;

    team_match(poison, first_frags);
    memset(boxes, poison, sizeof boxes);
    memset(&view, poison, sizeof view);
    s_digest = 14695981039346656037u;

    Frontend_InitMatchResultsMenu();
    unsigned swept = 0;
    for (unsigned tick = 0; tick < hz + SWEEP_STEPS(MENU_SWEEP_MATCH); tick++) {
        G_ResultsFrameTick(SWEEP_FRAME);
        swept += (unsigned)ResultsSweep_Active();
        mix_int(ResultsSweep_Active());
        mix_int((int)lround(ResultsSweep_Seconds() * 1000.0));
    }
    Test_Check(swept == (unsigned)SWEEP_STEPS(MENU_SWEEP_MATCH) - 1u && g_log.refreshes == SWEEP_STEPS(MENU_SWEEP_MATCH) - 1 &&
                   g_log.top == RESULTS_OWNER_RESULTS,
               "the sweep lasts the same ticks at every rate");

    G_ResultsSnapshot(&view);
    Test_Check(view.seats == SLOTS, "eight seats");
    mix_view(&view);
    for (int player = 0; player < HUMANS; player++) {
        const Profile *profile = &g_localPlayerProfiles[player];
        const s32 counts[] = {profile->wins, profile->kills, profile->deaths, profile->rank};
        mix(counts, sizeof counts);
        mix(profile->plays, sizeof profile->plays);
        mix(profile->achievementFlags, sizeof profile->achievementFlags);
    }

    int focus = 0;
    const MwuiNode *root = def->build(def->state, &focus);
    Test_Check(root != nullptr, "the page builds");
    mix_int(focus);
    mix_tree(root);

    const MwuiTheme *theme = mwui_theme_shared();
    const float scale =
        fminf((float)size->width / theme->design_w, (float)size->height / theme->design_h);
    const MwuiRect area = {0.0f, 0.0f, theme->design_w * scale, theme->design_h * scale};
    const int count = mwui_layout(root, theme, area, scale, boxes, UI_SCENE_MAX_BOXES);
    Test_Check(count > 0, "the page solves");
    mix_int(count);
    for (int i = 0; i < count; i++) {
        mix(&boxes[i].rect, sizeof boxes[i].rect);
    }
    return s_digest;
}

void Case_PoisonedMatrix(void) {
    static const TestMatrixSize sizes[] = {{20000, 10984, "20000x10984"},
                                           {1337, 777, "1337x777"},
                                           {419, 1999, "419x1999"},
                                           {640, 480, "640x480"}};
    static const unsigned rates[] = {37, 60, 144, 984};
    enum { SIZES = 4, RATES = 4 };
    uint64_t seen[SIZES * RATES];

    for (int s = 0; s < SIZES; s++) {
        for (int r = 0; r < RATES; r++) {
            const uint64_t first = run(0xA5, &sizes[s], rates[r], 4);
            Test_Check(run(0x5A, &sizes[s], rates[r], 4) == first, sizes[s].label);
            for (int i = 0; i < s * RATES + r; i++) {
                Test_Check(seen[i] != first, "another size or rate gives another digest");
            }
            seen[s * RATES + r] = first;
        }
    }
    Test_Check(run(0xA5, &sizes[3], 60, 40) != seen[3 * RATES + 1],
               "another score gives another digest");
}

/** The second of two matches gives what it gives alone, and a short table holds nothing of a long
 * one before it. */
void Case_RoundIsolation(void) {
    static const TestMatrixSize size = {1337, 777, "1337x777"};
    const uint64_t alone = run(0xA5, &size, 37, 4);
    (void)run(0x5A, &size, 144, 90);
    Test_Check(run(0xA5, &size, 37, 4) == alone, "a match leaves nothing for the next");

    ResultsView view;
    team_match(0xA5, 4);
    G_ResultsSnapshot(&view);
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0x5A);
    Fixture_Human(2, "SOLO", 1);
    G_ResultsSnapshot(&view);
    static const ResultsSeat empty;
    Test_Check(view.seats == 1, "one player, one row");
    for (int i = 1; i < RESULTS_MAX_SEATS; i++) {
        Test_Check(memcmp(&view.seat[i], &empty, sizeof empty) == 0, "no row of the match before");
    }
}
