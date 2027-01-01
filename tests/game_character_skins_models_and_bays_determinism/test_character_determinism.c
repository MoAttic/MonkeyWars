/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_character_determinism.c
 * @brief Roster lookups, voices, stats, select bays, previews, team seats and loadouts of the real
 * game units give one digest from processes whose memory starts as 0xA5 or as 0x5A, and another
 * digest for another input. Each run is a CTest entry:
 *   run <suite> <cell> <fill 0|1> <folder>   writes the digest of one run
 *   check <suite> <folder>                   compares every run of the suite
 */
#include <limits.h>
#include <string.h>
#include <unistd.h>

#include "../test_fresh.h"
#include "../test_text.h"
#include "COMMON/AIPROFILE.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "FRONTEND/RANDOM_CHOOSERANDOMCHARACTER.H"
#include "FRONTEND/RANDOM_SETUPRANDOMTEAMS.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/MENU_SEAM.H"
#include "engine_seam.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/preview_blink.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern s32 Playerai_SelectCharacterSound(struct SharedPlayer *player, s32 baseSoundId);
extern s32 Player_GetMaxHealth(void *player);
extern int Player_GetAmmoCapacity(SharedPlayer *player, int slot);
extern s32 Random_AddStageOpponent(u8 *request);
extern void Preview_DrawModelPreview(ModelPreview *self);
extern void Equip_CycleEquipmentChoice(s32 player, s32 step);
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);

enum { ROSTER = 17, COSTUMES_AT = 0x57, COSTUME_STRIDE = 0x190, SEATS = 8, VOICE = 5015 };

typedef void Scenario(void);

/** Fills the stack a fresh run is about to use, so an unset local differs between the two fills. */
__attribute__((noinline)) static void smear_stack(uint8_t fill) {
    volatile unsigned char stack[64 * 1024];
    for (size_t i = 0; i < sizeof stack; i++) {
        stack[i] = fill;
    }
}

static const uint32_t k_sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const int k_rates[] = {37, 60, 144, 984};
enum { SIZES = sizeof k_sizes / sizeof k_sizes[0], RATES = sizeof k_rates / sizeof k_rates[0] };

/** Checks that no two of the digests are alike. */
static void check_distinct(const uint64_t *digests, size_t count) {
    for (size_t i = 0; i < count; i++) {
        for (size_t j = i + 1; j < count; j++) {
            Test_Check(digests[i] != digests[j], "distinct inputs give distinct digests");
        }
    }
}

/* ---- roster, voices and stats
 * ------------------------------------------------------------------------------------ */

/** Every number of the roster leads to its row and to its cell, and no other number is on it. */
static void check_lookups(void) {
    static const s32 outside[] = {INT_MIN, -1, 15, 16, 19, 255, INT_MAX};
    for (s32 row = 0; row < ROSTER; row++) {
        const s32 number = g_frontendKeyEntries[row].characterIndex;
        Test_Check(Fighter_OnRoster(number) && Fighter_RosterRow(number) == row && Fighter_Cell(number) == row &&
                       Fighter_OfCell(row) == number,
                   "a roster character resolves to its own row");
        Seam_MixInt(number);
    }
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        Test_Check(!Fighter_OnRoster(outside[i]), "a number outside the roster has no row");
    }
}

/** Each character loads its own preview model in each bay. A number or a bay outside the tables
 * loads none. */
static void check_previews(void) {
    static ModelPreview preview;
    static SelectionScreenPlayer entry;
    memset(&preview, g_seam.fill, sizeof preview);
    memset(&entry, g_seam.fill, sizeof entry);
    for (s32 character = -2; character <= 20; character++) {
        const bool known = character >= 0 && character <= 18 && character != 15 && character != 16;
        for (s32 player = -1; player <= UI_SELECT_PLAYERS; player++) {
            const bool seated = player >= 0 && player < UI_SELECT_PLAYERS;
            const int status = Menu_LoadLoadoutPreview(&preview, character, player);
            Test_Check(status == (known && seated ? MOTECH_OK : MOTECH_ERR_INVALID),
                       "only a roster character in a bay loads");
            Seam_MixInt(status);
            if (status == MOTECH_OK) {
                const s32 model = preview.sub190.modelIndex;
                Test_Check(preview.sub190.type == 75 && model == 1 + character % (SEAM_BUSTS - 1),
                           "the preview is the bust of the character among those that share its id");
                Seam_MixInt(model);
                Seam_MixFloat(preview.angleDegrees);
                Seam_MixInt(preview.pitchDegrees);
                Seam_Mix(&preview.position, sizeof preview.position);
                Seam_Mix(&preview.facing, sizeof preview.facing);
                Seam_Mix(&preview.sub190.scale,
                         sizeof preview.sub190.scale); /* scaled to the target */
            }
        }
    }
    entry.number = 16;
    Test_Check(Menu_LoadCharacterPreview(&entry, 0) == MOTECH_ERR_INVALID,
               "a number off the roster loads nothing");
}

/** Every character, the three special models and every Frag Tag skin speak with their own voice. */
static void check_voices(void) {
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    memset(&player, g_seam.fill, sizeof player);
    memset(&record, g_seam.fill, sizeof record);
    player.record = &record;
    player.actor.type = 1120;
    /* The voice of each number a seat takes. Characters 17 and 18 have that of their special model before they wear it. */
    static const s32 voices[] = {0,   1100, 200,  300,  1200, 100,  600, 900,  800, 700,
                                 500, 1600, 1700, 1800, 1900, 700,  1800, 400, 1000};
    for (s32 character = 0; character < (s32)(sizeof voices / sizeof voices[0]); character++) {
        record.character = (s8)character;
        const s32 sound = Playerai_SelectCharacterSound(&player, VOICE);
        Test_Check(sound == VOICE + voices[character] && record.character == character,
                   "a character speaks with its voice and stays in its seat");
        Seam_MixInt(sound);
        Seam_MixInt(record.character);
    }
    player.actor.type = (u16)g_playerSpecialModelIds[0];
    Test_Check(Playerai_SelectCharacterSound(&player, VOICE) == VOICE + 400,
               "the first special model");
    player.actor.type = (u16)g_playerSpecialModelIds[1];
    Test_Check(Playerai_SelectCharacterSound(&player, VOICE) == VOICE + 1000,
               "the second special model");
    player.actor.type = (u16)g_playerSpecialModelIds[2];
    static const s32 skins[] = {1300, 1500, 1400};
    for (s32 skin = -2; skin <= 5; skin++) {
        g_gameSettings.counters.m_nFragTagSkin = skin;
        const bool known = skin >= 0 && skin < 3;
        Test_Check(Playerai_SelectCharacterSound(&player, VOICE) ==
                           VOICE + skins[known ? skin : 0] &&
                       g_gameSettings.counters.m_nFragTagSkin == (known ? skin : 0),
                   "a Frag Tag skin outside the three is reset to the first");
        Seam_MixInt(g_gameSettings.counters.m_nFragTagSkin);
    }
    for (int i = 0; i < 19; i++) {
        Seam_MixInt(g_characterModelIds[i]);
    }
}

/** Health and ammunition of every character, in a match and in a trial, for a person and for a bot.
 */
static void check_stats(void) {
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    static union {
        ActorHealthDefinition health;
        struct Character record;
    } definition;
    memset(&player, g_seam.fill, sizeof player);
    memset(&record, g_seam.fill, sizeof record);
    memset(&definition, g_seam.fill, sizeof definition);
    definition.health.health = 137;
    for (int slot = 0; slot < 3; slot++) {
        definition.record.caps[slot] = 40 + slot;
    }
    player.actor.definition = &definition;
    player.record = &record;
    record.stamina = 0; /* each match start clears it */
    for (int i = 0; i < SEAM_PLAYERS; i++) {
        g_localPlayerProfiles[i].progress = 100 * (i + 1);
        g_localPlayerProfiles[i].bonus0 = i + 1;
        g_localPlayerProfiles[i].bonus1 = i + 2;
        g_localPlayerProfiles[i].bonus2 = i + 3;
    }
    for (unsigned combo = 0; combo < 16u; combo++) {
        g_gameSettings.counters.enabled = (combo & 1u) != 0;
        record.controlMode = (combo & 2u) != 0;
        g_gameSettings.controllerMode = (combo & 4u) != 0;
        player.computerControlled = (combo & 8u) != 0;
        for (s32 character = 0; character < 19; character++) {
            record.character = (s8)character;
            player.playerIndex = character % SEAM_PLAYERS;
            Seam_MixInt(Player_GetMaxHealth(&player));
            for (int slot = -1; slot < 3; slot++) {
                const int capacity = Player_GetAmmoCapacity(&player, slot);
                Test_Check(slot >= 0 || capacity == 0, "no ammunition slot holds nothing");
                Seam_MixInt(capacity);
            }
        }
    }
}

static void roster_scenario(void) {
    check_lookups();
    check_previews();
    check_voices();
    check_stats();
}

/* ---- the select bays
 * --------------------------------------------------------------------------------------------- */

/** Sets every field a new match starts the select pages from. */
static void fresh_match(void) {
    g_gameSettings.controllerMode = 0;
    g_gameSettings.flags = 0;
    g_gameSettings.language = 0;
    for (int i = 0; i < SEATS; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
    }
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        g_localPlayerProfiles[i].player = -1;
        ProfilePlayerBytes()[(size_t)i * COSTUME_STRIDE] = 0;
        memset(ProfileStorage() + COSTUMES_AT + (size_t)i * COSTUME_STRIDE, i + 1, 19);
    }
}

/** Draws the pages of one frame. */
static void draw_frame(void) {
    Menu_DrawCharacterPreviews(true);
    Menu_DrawModels();
}

/**
 * Draws one second of frames at the run's rate, on the game's 60 ticks a second. A few frames of
 * its first tick go before: they take up the time since the previews were last drawn and give each
 * preview its idle slot again, however many other previews were drawn between, so the poses count
 * the second alone.
 */
static void draw_second(void) {
    static int first_tick;
    const int start = first_tick;
    first_tick += 100;
    g_gameFrameCounter = start;
    for (int primer = 0; primer < 3; primer++) {
        draw_frame();
    }
    memset(g_seamPose, 0, sizeof g_seamPose);
    for (int frame = 1; frame <= g_seam.rate; frame++) {
        g_gameFrameCounter = start + frame * 60 / g_seam.rate;
        draw_frame();
    }
}

static void mix_selection(const SelectionScreenState *menu) {
    for (int i = 0; i < SEAM_PLAYERS; i++) {
        const SelectionScreenPlayer *entry = &menu->players[i];
        Seam_MixInt(entry->selectionState);
        if (entry->selectionState != 0) {
            Seam_MixInt(entry->number);
            Seam_MixInt(entry->choice);
            Seam_MixInt(entry->model.sub190.modelIndex);
        }
    }
}

/**
 * Seats a number of players, who choose, share, swap, confirm and take back characters while the
 * bays draw, then confirm all and turn their loadouts.
 */
static void play_bays(int players) {
    static SelectionScreenState menu;
    memset(&menu, g_seam.fill, sizeof menu);
    fresh_match();
    menu.first = 0;
    menu.crew = (SelectCrew){0};
    menu.teams = 0;
    menu.all_ready = 0.0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        menu.players[i].bot = menu.players[i].leveled = false;
        menu.players[i].selectionState = i < players ? 1 : 0;
        menu.players[i].number = 18;
        menu.players[i].blink = 0.0;
    }
    g_characterSelectionMenu = &menu;
    g_seamScreenTop = UI_SELECT_OWNER_CHARACTER;
    Menu_AssignPicks();

    for (int i = 0; i < players; i++) {
        Test_Check(Menu_ChoosePlayerCharacter(i, -1) == MOTECH_ERR_INVALID &&
                       Menu_ChoosePlayerCharacter(i, ROSTER) == MOTECH_ERR_INVALID,
                   "a row outside the roster is refused");
        Test_Check(Menu_ChoosePlayerCharacter(i, 0) == MOTECH_OK,
                   "every player may stand on one character");
        Test_Check(Menu_StepPlayerCostume(i, -1) == MOTECH_OK && menu.players[i].choice == i,
                   "the costume turns back to the last one");
        Test_Check(Menu_StepPlayerCostume(i, 1) == MOTECH_OK && Menu_StepPlayerCostume(i, 1) == MOTECH_OK &&
                       menu.players[i].choice == 1 % (i + 1) && menu.players[i].model.sub190.modelIndex == 1,
                   "and on, and its bay keeps the bust of its fighter");
    }
    Test_Check(Menu_CountCostumes(-1, 0) == 1 && Menu_CountCostumes(UI_SELECT_PLAYERS, 0) == 1,
               "no seat has one costume");
    Test_Check(Menu_ChoosePlayerCharacter(players, 0) == MOTECH_ERR_INVALID,
               "a free or missing seat chooses nothing");
    /* Each takes a character of its own, then the seats trade theirs in turn. */
    for (int round = 0; round < 2; round++) {
        for (int i = 0; i < players; i++) {
            Test_Check(Menu_ChoosePlayerCharacter(i, 5 + (i + round) % players * 3) == MOTECH_OK,
                       "a character is taken");
        }
        mix_selection(&menu);
    }
    Menu_RandomizeCharacterPreview(players - 1);
    mix_selection(&menu);

    draw_second();
    for (int i = 0; i < players; i++) {
        /* One second is 60 game ticks, whatever the frame rate is. */
        Test_Check(g_seamPose[i].advanced == 60.0f && g_seamPose[i].draws == g_seam.rate,
                   "an idle pose runs at the tick rate of the game");
    }

    /* The last player is ready: it blinks and breathes on beside the others. */
    if (players > 1) {
        const s32 worn = menu.players[players - 1].choice;
        Test_Check(Menu_ConfirmPlayerCharacter(players - 1) == MOTECH_OK &&
                       !Menu_PlayerIsChoosing(players - 1),
                   "ready");
        Test_Check(Menu_StepPlayerCostume(players - 1, 1) == MOTECH_ERR_INVALID,
                   "a ready player turns no costume");
        draw_second();
        Test_Check(g_seamPose[players - 1].advanced == 60.0f && g_seamPose[players - 1].draws == g_seam.rate &&
                       g_seamPose[0].advanced == 60.0f,
                   "a ready fighter breathes as an idle one does");
        Test_Check(menu.players[players - 1].blink == PREVIEW_BLINK_SECONDS && menu.players[0].blink == 0.0,
                   "the one who is ready blinks");
        Test_Check(G_MenuReadyStep(PREVIEW_BLINK_SECONDS) == MOTECH_OK && menu.players[players - 1].blink == 0.0 &&
                       PREVIEW_BLINK_SECONDS < MENU_READY_SECONDS,
                   "and the blink ends before the page leads on");
        Test_Check(Menu_ReopenPlayerCharacter(players - 1) == MOTECH_OK &&
                       Menu_ReopenPlayerCharacter(players - 1) == MOTECH_ERR_NOT_FOUND,
                   "a choice is taken back once");
        Test_Check(menu.players[players - 1].choice == worn, "and the fighter keeps its skin");
        mix_selection(&menu);
    }
    for (int i = 0; i < players; i++) {
        Test_Check(Menu_ConfirmPlayerCharacter(i) == MOTECH_OK, "every player confirms");
    }
    Test_Check(G_MenuReadyStep(MENU_READY_SECONDS) == MOTECH_OK && g_seamScreenTop == UI_SELECT_OWNER_EQUIPMENT &&
                   g_characterSelectionMenu == nullptr && g_equipmentAndResultsScreen != nullptr,
               "the last confirm opens the loadouts");
    for (int i = 0; i < SEATS; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        Test_Check(seat->enabled == (i < players), "the roster seats the players");
        if (i < players) {
            Seam_MixInt(seat->slot);
            Seam_MixInt(seat->character);
            Seam_MixInt(seat->variant);
            Seam_MixInt(seat->locked);
        }
    }
    g_seamScreenTop = UI_SELECT_OWNER_EQUIPMENT;
    draw_second();
    for (int i = 0; i < players; i++) {
        for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
            Equip_SelectEquipmentColumn(i, column);
            Equip_CycleEquipmentChoice(i, i % 2 ? -1 : 1);
        }
        Test_Check(Equip_ConfirmSelection(i) == MOTECH_OK, "a loadout is confirmed");
    }
    Test_Check(G_EquipReadyStep(MENU_READY_SECONDS) == MOTECH_OK, "and the page leads on");
    Test_Check(g_equipmentAndResultsScreen == nullptr, "the last loadout closes the page");
    for (int i = 0; i < players; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        Seam_Mix(seat->weapons, sizeof seat->weapons);
        Seam_Mix(seat->loadout, sizeof seat->loadout);
    }
    Seam_MixInt(g_seamScreenTop);
}

static void bays_scenario(void) {
    for (int players = 1; players <= SEAM_PLAYERS; players++) {
        play_bays(players);
    }
}

/* ---- team seats and fixed loadouts
 * ------------------------------------------------------------------------------- */

static void mix_seats(void) {
    for (int i = 0; i < SEATS; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        Seam_MixInt(seat->enabled);
        if (seat->enabled) {
            Seam_MixInt(seat->character);
            Seam_MixInt(seat->team);
            Seam_MixInt(seat->variant);
            Seam_MixInt(seat->locked);
            Seam_Mix(seat->name, strlen((const char *)seat->name));
        }
    }
}

/**
 * A joining player takes the highest free seat of the cartridge, then the next one past them, the team color as its skin, and a team outside the
 * three the last. A request is the character plus one (20 for a random one), the team (3 for a
 * random one) and the rank. Character 18 stays off the third color: the joiner name table ends one
 * row before it.
 */
static void check_joins(void) {
    static const u8 requests[][3] = {{1, 0, 0},  {4, 1, 1},  {16, 2, 2}, {17, 3, 3},
                                     {18, 4, 4}, {19, 1, 0}, {20, 3, 1}, {5, 200, 2}};
    fresh_match();
    for (int i = 0; i < SEATS; i++) {
        u8 request[3];
        memcpy(request, requests[i], sizeof request);
        const s32 slot = Random_AddStageOpponent(request);
        Test_Check(slot == SEATS - 1 - i, "a player takes the highest free seat");
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[slot];
        Test_Check((u8)seat->team < 3 && seat->variant == (u8)seat->team,
                   "the skin follows the team color");
        Test_Check(request[1] <= 2 || request[1] == 3 || seat->team == 2,
                   "a team outside the colors is the last one");
    }
    u8 extra[3] = {1, 0, 0};
    for (int i = SEATS; i < COM_SEAT_MAX; i++) {
        Test_Check(Random_AddStageOpponent(extra) == i, "the seats past the cartridge fill upward");
    }
    Test_Check(Random_AddStageOpponent(extra) == -1, "a full match seats nobody more");
    mix_seats();
}

/** Random characters 0 and 5 are seated once at most. */
static void check_random_teams(void) {
    fresh_match();
    for (int draw = 0; draw < 64; draw++) {
        const s32 character = Random_ChooseRandomCharacter();
        Test_Check(character >= 0 && character < 11,
                   "a random character is one of the first eleven");
        Seam_MixInt(character);
    }
    Random_SetupRandomTeams();
    mix_seats();
    Seam_MixInt(g_currentResultMode.goal);
}

/** The three characters with their own weapons turn no column, and a character the world lacks
 * refuses the page. */
static void check_loadouts(void) {
    for (s32 character = 0; character <= 19; character++) {
        fresh_match();
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[0];
        seat->enabled = 1;
        seat->character = (s8)character;
        const int status = Equip_BeginSelection();
        /* Characters 15 and 16 have no roster row for a preview, and the faked world ends at 18. */
        const int expected = character == 19                      ? MOTECH_ERR_NOT_FOUND
                             : character == 15 || character == 16 ? MOTECH_ERR_INVALID
                                                                  : MOTECH_OK;
        Test_Check(status == expected,
                   "only a character with a roster row and a model opens the loadouts");
        Seam_MixInt(status);
        if (status != MOTECH_OK) {
            Test_Check(g_equipmentAndResultsScreen == nullptr, "a refused page keeps no state");
            continue;
        }
        const bool fixed = character == 14 || character == 17 || character == 18;
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[0];
        Test_Check(panel->mode == (fixed ? EQUIP_MODE_FIXED : EQUIP_MODE_FREE),
                   "the loadout mode of the character");
        Seam_MixInt(panel->selection);
        g_seamScreenTop = UI_SELECT_OWNER_EQUIPMENT;
        Test_Check(Equip_ConfirmSelection(0) == MOTECH_OK && G_EquipReadyStep(MENU_READY_SECONDS) == MOTECH_OK &&
                       g_equipmentAndResultsScreen == nullptr,
                   "the loadout is confirmed");
        Seam_Mix(seat->weapons, sizeof seat->weapons);
        Seam_Mix(seat->loadout, sizeof seat->loadout);
    }
}

static void teams_scenario(void) {
    check_joins();
    check_random_teams();
    check_loadouts();
}

enum { BAY_RUNS = SIZES / 2 * RATES, RUNS_MAX = BAY_RUNS };

/** The scenario of a suite and the inputs it runs over, one for each cell. */
typedef struct {
    Scenario *scenario;
    size_t count;
    SeamInput inputs[RUNS_MAX];
} Suite;

/** The bays at half of the sizes, each at every rate. */
static void add_bays(Suite *suite, size_t first_size, SeamInput input) {
    for (size_t size = first_size; size < first_size + SIZES / 2; size++) {
        for (size_t rate = 0; rate < RATES; rate++) {
            input.width = k_sizes[size][0];
            input.height = k_sizes[size][1];
            input.rate = k_rates[rate];
            suite->inputs[suite->count++] = input;
        }
    }
}

static Suite suite_of(const char *name) {
    Suite suite = {.scenario = bays_scenario};
    SeamInput input = {.width = 640, .height = 480, .rate = 60, .seed = 7};
    if (strcmp(name, "roster") == 0) {
        suite.scenario = roster_scenario;
        for (size_t size = 0; size < SIZES; size++) {
            input.width = k_sizes[size][0];
            input.height = k_sizes[size][1];
            suite.inputs[suite.count++] = input;
        }
    } else if (strcmp(name, "bays-wide") == 0) {
        add_bays(&suite, 0, input);
    } else if (strcmp(name, "bays-small") == 0) {
        add_bays(&suite, SIZES / 2, input);
    } else {
        Test_Check(strcmp(name, "teams") == 0,
                   "the suite is roster, bays-wide, bays-small or teams");
        suite.scenario = teams_scenario;
        static const uint32_t seeds[] = {7, 37, 144, 984};
        for (size_t i = 0; i < sizeof seeds / sizeof seeds[0]; i++) {
            input.seed = seeds[i];
            suite.inputs[suite.count++] = input;
        }
    }
    return suite;
}

static void run_path(char *path, size_t size, const char *folder, const char *suite, size_t cell,
                     size_t fill) {
    Test_Text(path, size, "%s/%s.%zu.%zu", folder, suite, cell, fill);
}

static size_t number_below(const char *word, size_t limit) {
    char *end = nullptr;
    const unsigned long number = strtoul(word, &end, 10);
    Test_Check(end != word && *end == '\0' && number < limit, "a run of the suite");
    return number;
}

/**
 * Plays one run of a suite, or checks the digests of all of its runs.
 * @return 0 when every check passed
 */
int main(int argc, char **argv) {
    static const uint8_t fills[] = {0xA5, 0x5A};
    char path[4096];
    if (argc == 6 && strcmp(argv[1], "run") == 0) {
        const Suite suite = suite_of(argv[2]);
        const size_t cell = number_below(argv[3], suite.count);
        const size_t fill = number_below(argv[4], 2);
        if (cell >= RUNS_MAX)
            return EXIT_FAILURE;
        SeamInput input = suite.inputs[cell];
        input.fill = fills[fill];
        smear_stack(input.fill);
        Seam_Start(&input);
        suite.scenario();
        const uint64_t digest = Seam_Digest();
        run_path(path, sizeof path, argv[5], argv[2], cell, fill);
        Test_FreshWrite(path, &digest, sizeof digest);
        _exit(EXIT_SUCCESS);
    }
    Test_Check(argc == 4 && strcmp(argv[1], "check") == 0, "name a run or check");
    const Suite suite = suite_of(argv[2]);
    uint64_t digests[RUNS_MAX];
    for (size_t cell = 0; cell < suite.count; cell++) {
        uint64_t other = 0;
        run_path(path, sizeof path, argv[3], argv[2], cell, 0);
        Test_FreshRead(path, &digests[cell], sizeof digests[cell]);
        run_path(path, sizeof path, argv[3], argv[2], cell, 1);
        Test_FreshRead(path, &other, sizeof other);
        Test_Check(other == digests[cell], "both memory fills give one digest");
    }
    check_distinct(digests, suite.count);
    return 0;
}
