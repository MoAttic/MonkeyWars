/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_profiles_determinism.c
 * @brief The options record and the owner records over the real game library: the defaults, new
 * profiles, finished matches with their kills, deaths, wins, medals and rank titles, the count
 * caps, the record a Controller Pak takes and the reset back to a new player. The card and the
 * screen stack are stand ins.
 */
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/HONORS_ROSTER.H"
#include "FRONTEND/SCREEN.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "det.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);
extern void Player_InitializeProfileSlot(s32 slot);
extern int Achieve_SavePlayers(void);
extern const char *Achieve_SaveText(void);

enum { PROFILES = 4, SEATS = 8, MATCHES = 3, SHOTS = 80, CAP = 99999, NO_TEAM = 0xFF };

/* The bytes of a profile that a new player does not set: the last kind flag byte and the two gaps
 * the compiler pads. */
enum { KIND_TAIL = 0x6B, GAP_TIMES = 0x92, GAP_END = 0x18E };

static int s_top = -1;
static Det *s_det;

int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    Profile loaded;
    static_assert(sizeof loaded == IN_PAKFMT_PROFILE_BYTES,
                  "a card holds the profile record of the game");
    memcpy(&loaded, record, sizeof loaded);
    Test_Check(
        slot >= 0 && slot < PROFILES &&
            memcmp(record, (const uint8_t *)&g_localPlayerProfiles[profile], sizeof loaded) == 0 &&
            loaded.wins == g_localPlayerProfiles[profile].wins,
        "the record a card takes reads back as the profile");
    det_int(s_det, slot);
    det_int(s_det, profile);
    det_bytes(s_det, record, KIND_TAIL);
    det_bytes(s_det, record + KIND_TAIL + 1, GAP_TIMES - KIND_TAIL - 1);
    det_bytes(s_det, record + GAP_TIMES + 2, GAP_END - GAP_TIMES - 2);
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? s_top : -1;
}

int UI_ScreenOpen(int owner) {
    s_top = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    (void)owner;
    s_top = -1;
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)how;
    s_top = owner;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    return owner == s_top ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/** Adds the bytes of a profile a new player or a finished match sets. */
static void record_profile(Det *det, const Profile *profile) {
    const unsigned char *bytes = (const unsigned char *)profile;
    det_bytes(det, bytes, KIND_TAIL);
    det_bytes(det, bytes + KIND_TAIL + 1, GAP_TIMES - KIND_TAIL - 1);
    det_bytes(det, bytes + GAP_TIMES + 2, GAP_END - GAP_TIMES - 2);
}

static void record_player_options(Det *det, const CPlayerOptions *player, bool named) {
    det_int(det, player->active);
    det_int(det, player->horizAnalog);
    det_int(det, player->vertAnalog);
    det_int(det, player->controlType);
    det_int(det, player->controlSide);
    det_int(det, player->lookSpring);
    det_int(det, player->autoAim);
    det_int(det, player->controller);
    det_int(det, player->character);
    det_int(det, player->characterSkin);
    det_int(det, player->weaponSelect);
    det_int(det, player->handicap);
    det_int(det, player->isBoss);
    det_int(det, player->talsetPosse);
    if (named) {
        det_bytes(det, player->name, 8);
    }
}

/** Resets a poisoned options record and records every setting the reset gives. */
static void record_defaults(Det *det, int fill) {
    COptions *options = malloc(sizeof *options);
    Test_Check(options != nullptr, "the test has memory");
    memset(options, fill, sizeof *options);
    det_poison_stack(fill);
    Items_ResetGameOptions(options);
    const int values[] = {(int)options->cheatFlags,
                          (int)options->cheatEnabledFlags,
                          (int)options->difficulty,
                          (int)options->lightingGamma,
                          options->realOpacity,
                          options->opacity,
                          options->stereo,
                          options->musicVolume,
                          options->sfxVolume,
                          options->speechVolume,
                          options->blood,
                          options->debug,
                          options->multiPlayer,
                          options->maxPlayers,
                          options->twoPlayerScreenPref,
                          options->overallGameType,
                          options->blTimedGame,
                          options->blFragLimit,
                          options->blFlagLimit,
                          options->blTagLimit,
                          options->blFriendlyFire,
                          options->blLevel,
                          options->blLevelTextureSet,
                          options->blCrosshairs,
                          options->singleTrainingLevel,
                          options->singleTrainingNoOfLaps,
                          options->multiTrainingLevel,
                          options->multiTrainingNoOfLaps};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        det_int(det, values[i]);
    }
    det_bytes(det, &options->multiplayerSpeedScaler, sizeof options->multiplayerSpeedScaler);
    det_bytes(det, options->multiWeapon, sizeof options->multiWeapon);
    record_player_options(det, &options->singlePlayerOptions, true);
    for (int i = 0; i < SEATS; i++) {
        /* Controllers 4 to 7 have no default name, so theirs stays as it was. */
        record_player_options(det, &options->multiPlayerOptions[i], i < PROFILES);
    }
    free(options);
}

/** Records the stats page, the badges page and the results page of every player. */
static void record_pages(Det *det, int fill) {
    HonorsRoster_Clear();
    for (int player = 0; player < PROFILES; player++) {
        (void)HonorsRoster_Add("TEST", (const uint8_t *)&g_localPlayerProfiles[player]);
    }
    for (int player = 0; player < PROFILES; player++) {
        for (int stat = BADGES_STAT_KILLS; stat <= BADGES_STAT_ICONS; stat++) {
            int value = 0;
            det_int(det, G_BadgesStat(player, stat, &value));
            det_int(det, value);
        }
        BadgesPlayer page;
        memset(&page, fill, sizeof page);
        det_int(det, G_BadgesPlayer(player, &page));
        det_text(det, page.name);
        det_text(det, page.rank);
        for (int medal = 0; medal < BADGES_MEDAL_TOTAL; medal++) {
            det_int(det, page.medal[medal]);
        }
    }
    ResultsView view;
    memset(&view, fill, sizeof view);
    det_poison_stack(fill);
    G_ResultsSnapshot(&view);
    det_int(det, view.goal);
    det_int(det, view.can_save);
    det_int(det, view.seats);
    det_text(det, view.save);
    for (int i = 0; i < view.seats; i++) {
        const ResultsSeat *seat = &view.seat[i];
        det_text(det, seat->name);
        det_text(det, seat->title);
        det_int(det, seat->portrait);
        det_int(det, seat->team);
        det_int(det, seat->frags);
        det_int(det, seat->deaths);
        det_int(det, seat->hit_percent);
        det_int(det, seat->objective);
        det_int(det, seat->medals);
        for (int medal = 0; medal < seat->medals; medal++) {
            det_int(det, seat->medal[medal]);
        }
    }
}

/** Ends one match: four players, one of them near every count cap, and two bots. */
static void finish_match(int seed, int match) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.laps = 10;
    g_gameSettings.players = 20;
    g_currentResultMode.kind = match == 2 ? RESULTS_GOAL_TEAM_FRAGS : RESULTS_GOAL_DEATHMATCH;
    g_selectedLevelId = 6 + seed;
    for (int slot = 0; slot < SEATS; slot++) {
        g_playerCountedShots[slot] = 0;
        g_playerHitCounts[slot] = 0;
    }
    for (int slot = 0; slot < 6; slot++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
        record->enabled = 1;
        record->locked = slot >= PROFILES;
        record->rank = match == 2 ? (u8)(slot % 2) : NO_TEAM;
        record->score = (s16)((slot * 7 + seed * 3 + match) % 23);
        record->unknown02 = (s16)((slot * 5 + seed + match) % 11);
        record->total = (s16)(slot == 1 ? 5 : 0);
        g_playerCountedShots[slot] = SHOTS;
        g_playerHitCounts[slot] = (slot * 13 + seed) % SHOTS;
    }
}

/** Plays finished matches into new profiles, saves them to their cards and resets them. */
static void scenario(const DetInput *input, Det *det) {
    s_det = det;
    g_frameElapsedTime = 1.0f / (f32)input->hz;
    record_defaults(det, input->fill);

    memset(g_localPlayerProfiles, input->fill, sizeof g_localPlayerProfiles);
    det_poison_stack(input->fill);
    Player_InitializeProfiles();
    Det fresh = {.value = 0};
    for (int player = 0; player < PROFILES; player++) {
        record_profile(&fresh, &g_localPlayerProfiles[player]);
    }
    det_int(det, (int64_t)fresh.value);

    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int player = 0; player < PROFILES; player++) {
        det_poison_stack(input->fill);
        Player_InitializeProfileSlot(player);
        g_localPlayerProfiles[player].fresh = 0;
        g_localPlayerProfiles[player].owner = (s8)player;
        record_profile(det, &g_localPlayerProfiles[player]);
    }
    /* The results record counts kills in the field named wins and wins in the field named kills. */
    g_localPlayerProfiles[input->seed].wins = CAP - 3;
    g_localPlayerProfiles[input->seed].deaths = CAP;
    g_localPlayerProfiles[input->seed].kills = CAP - 1;

    for (int match = 0; match < MATCHES; match++) {
        finish_match(input->seed, match);
        det_poison_stack(input->fill);
        Frontend_InitMatchResultsMenu();
        record_pages(det, input->fill);
    }
    for (int player = 0; player < PROFILES; player++) {
        const Profile *profile = &g_localPlayerProfiles[player];
        Test_Check(profile->kills <= CAP && profile->deaths <= CAP && profile->wins <= CAP,
                   "each count stops at its cap");
        record_profile(det, profile);
    }
    int kills = 0;
    int deaths = 0;
    Test_Check(G_BadgesStat(input->seed, BADGES_STAT_KILLS, &kills) == MOTECH_OK &&
                   G_BadgesStat(input->seed, BADGES_STAT_DEATHS, &deaths) == MOTECH_OK &&
                   kills == CAP && deaths == CAP,
               "a count near its cap reaches the cap and stays there");
    det_int(det, Achieve_SavePlayers());
    det_text(det, Achieve_SaveText());
    Test_Check(strcmp(Achieve_SaveText(), "PLAYER SAVED") == 0,
               "the players go back to their cards");

    Player_InitializeProfiles();
    Det reset = {.value = 0};
    for (int player = 0; player < PROFILES; player++) {
        /* A boot keeps no name, and the reset of a used profile clears the names too. */
        record_profile(&reset, &g_localPlayerProfiles[player]);
        Test_Check(g_localPlayerProfiles[player].kills == 0 &&
                       g_localPlayerProfiles[player].wins == 0 &&
                       g_localPlayerProfiles[player].player == -1,
                   "the reset gives a new player");
    }
    det_int(det, reset.value == fresh.value);
    Test_Check(reset.value == fresh.value, "a reset profile equals a new one");
}

/**
 * Runs the record checks over the determinism matrix.
 * @return 0 when every check passed
 */
int main(int argc, char **argv) {
    det_matrix(argc, argv, "profiles", scenario, (DetReads){.size = false, .rate = false});
    return 0;
}
