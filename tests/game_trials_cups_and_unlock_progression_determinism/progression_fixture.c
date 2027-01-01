/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "progression_fixture.h"

#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "input/in_cpak.h"
#include "motech/engine.h"
#include "sys/sys_public.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/trials_screens.h"

enum {
    PRESET_HEADER = 22,
    LEVEL_FIGHTER_BYTE = 4,
    PRESET_ROWS = 4,
    PRESET_COLUMNS = 20,
    SCREEN_DEFS = 8,
    SCREEN_STACK = 8,
    NOTE_FIRST_PAGE = 5,
    CARD_PROFILE_BYTES = IN_PAKFMT_PROFILE_BYTES,
    WEAPON_BASE = 1219
};

const uint8_t k_reward_codes[TRIALS] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12,
                                        13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
                                        25, 26, 27, 28, 29, 30, 31, 33, 34, 37, 53, 57};

static constexpr size_t TABLE_BYTES =
    PRESET_HEADER + ((size_t)PRESET_ROWS * PRESET_COLUMNS * sizeof(Preset));

static MoTechEngine *s_engine;
static uint8_t s_tables[TRIALS][TABLE_BYTES];
static Preset s_match_preset;
static UI_ScreenDef s_defs[SCREEN_DEFS];
static int s_def_count;
static int s_stack[SCREEN_STACK];
static int s_stack_count;
static int s_match_starts;
static uint8_t s_card_file[IN_CPAK_BYTES];
static size_t s_card_size;

/* The level pack. A trial leads to the next one, and the last one names no trial with the 0xFF the
 * pack holds. */
static void build_tables(void) {
    for (int trial = 0; trial < TRIALS; trial++) {
        s_tables[trial][LEVEL_FIGHTER_BYTE] = (uint8_t)Fixture_LevelFighter(trial);
        for (int row = 0; row < PRESET_ROWS; row++) {
            for (int column = 0; column < PRESET_COLUMNS; column++) {
                Preset preset = {0};
                preset.recorded = k_reward_codes[trial];
                preset.header[0] = trial + 1 < TRIALS ? (u8)(trial + 2) : UINT8_MAX;
                preset.time = TIMED_PRESET_SECONDS;
                memcpy(s_tables[trial] + PRESET_HEADER +
                           (((row * PRESET_COLUMNS) + column) * sizeof preset),
                       &preset, sizeof preset);
            }
        }
    }
}

void Fixture_SideStages(int holder) {
    for (int column = 0; column < PRESET_COLUMNS; column++) {
        const bool holds = column == holder;
        for (int trial = 0; trial < TRIALS; trial++) {
            Preset preset = {0};
            if (holds || (trial != MYSTIC && trial != WICKED_DANCE)) {
                int next = trial + 1;
                while (!holds && (next == MYSTIC || next == WICKED_DANCE)) {
                    next++;
                }
                preset.recorded = k_reward_codes[trial];
                preset.header[0] = next < TRIALS ? (u8)(next + 1) : UINT8_MAX;
                preset.laps = 2;
                preset.targetCount = 7;
                preset.rounds = 3;
            }
            /* The one player presets are the first row. */
            memcpy(s_tables[trial] + PRESET_HEADER + ((size_t)column * sizeof preset), &preset, sizeof preset);
        }
    }
}

void *Scene_GetBlLevelData(void *table, s32 key) {
    (void)table;
    return key >= 0 && key < TRIALS ? s_tables[key] : nullptr;
}

void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Test_Text(name, (size_t)capacity, "level %d", (int)level);
}

/* Every character carries the weapons 1 to 8. */
void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 model_kind) {
    static struct Model model;
    (void)world;
    (void)selection;
    (void)model_kind;
    for (int i = 0; i < 8; i++) {
        model.slots[i] = WEAPON_BASE + 1 + i;
    }
    return &model;
}

MoTechEngine *Sys_Engine(void) {
    return s_engine;
}

int prompt_strap(const char *words, char *out, size_t capacity) {
    return snprintf(out, capacity, "%s", words) < (int)capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}

void Stage_StartConfiguredMatch(void) {
    s_match_starts++;
}

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(s_def_count < SCREEN_DEFS, "the registry holds every screen");
    s_defs[s_def_count++] = *def;
    return MOTECH_OK;
}

int UI_ScreenOpen(int owner) {
    Test_Check(s_stack_count < SCREEN_STACK, "the screen stack holds every screen");
    s_stack[s_stack_count++] = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    for (int i = 0; i < s_stack_count; i++) {
        if (s_stack[i] == owner) {
            memmove(&s_stack[i], &s_stack[i + 1],
                    (size_t)(s_stack_count - i - 1) * sizeof s_stack[0]);
            s_stack_count--;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

/* The one start of a match, with its notice on. */
int G_PauseOpenMatchStart(void) {
    return UI_ScreenOpen(PAUSE_SCREEN_START);
}
int G_PauseStartTrial(void) {
    return MOTECH_OK;
}
int G_PauseOpenMatchup(void) {
    return UI_ScreenOpen(TRIALS_OWNER_MATCHUP);
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU && s_stack_count > 0 ? s_stack[s_stack_count - 1] : -1;
}

int G_MenuOpenCharacterSelect(void) {
    return UI_ScreenOpen(TRIALS_NEXT_CHARACTER);
}

int Fixture_TopScreen(void) {
    return UI_ScreenTop(UI_LAYER_MENU);
}

void Fixture_ClearScreens(void) {
    G_TrialsMapClosed(); /* as the router says when a map closes */
    s_stack_count = 0;
    s_match_starts = 0;
}

const UI_ScreenDef *Fixture_Screen(int owner) {
    for (int i = 0; i < s_def_count; i++) {
        if (s_defs[i].owner == owner) {
            return &s_defs[i];
        }
    }
    return nullptr;
}

int Fixture_MatchStarts(void) {
    return s_match_starts;
}

static MoTechFsKind card_kind(void *self, const char *path) {
    (void)self;
    (void)path;
    return s_card_size == 0 ? MOTECH_FS_MISSING : MOTECH_FS_FILE;
}

static int card_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    (void)path;
    if (s_card_size == 0 || s_card_size > max) {
        return MOTECH_ERR_NOT_FOUND;
    }
    uint8_t *copy = malloc(s_card_size + 1);
    Test_Check(copy != nullptr, "the card file is copied");
    memcpy(copy, s_card_file, s_card_size);
    copy[s_card_size] = 0;
    *data = copy;
    *size = s_card_size;
    return MOTECH_OK;
}

static int card_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    (void)path;
    Test_Check(size <= sizeof s_card_file, "a card file is at most one card");
    memcpy(s_card_file, data, size);
    s_card_size = size;
    return MOTECH_OK;
}

static const MoTechFs k_card_fs = {.kind = card_kind, .read = card_read, .write = card_write};

void Fixture_Start(void) {
    const MoTechEngineConfig config = {.table = FIXTURE_TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = SYS_ENGINE_TICK_RATE};
    s_engine = motech_engine_create(&config);
    Test_Check(s_engine != nullptr, "the engine is created");
    MoTechCvarRegistry *cvars = motech_engine_cvars(s_engine);
    static const char *const options[] = {"g_unlockAllCharacters", "g_unlockAllWeapons", "g_unlockAllTrials",
                                          "g_enableAllCheats"};
    for (size_t i = 0; i < sizeof options / sizeof options[0]; ++i) {
        Test_Check(motech_cvar_register(cvars, options[i], "0", 0) != nullptr, "the option cvars register");
    }
    Test_Check(IN_PakInit(cvars, &k_card_fs) == MOTECH_OK, "the card slots start");
    build_tables();
    UI_ScreensTrials();
}

void Fixture_Option(const char *name, bool on) {
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), name, on ? "1" : "0") == MOTECH_OK,
               "the option cvars take a value");
}

void Fixture_Options(bool all_unlocks, bool all_cheats) {
    Fixture_Option("g_unlockAllCharacters", all_unlocks);
    Fixture_Option("g_unlockAllWeapons", all_unlocks);
    Fixture_Option("g_unlockAllTrials", all_unlocks);
    Fixture_Option("g_enableAllCheats", all_cheats);
}

void Fixture_Boot(uint8_t poison) {
    memset(g_localPlayerProfiles, poison, sizeof g_localPlayerProfiles);
    memset(&g_trialCatalogue, poison, sizeof g_trialCatalogue);
    memset(&s_match_preset, poison, sizeof s_match_preset);
    /* The boot zeroes the match settings. */
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_selectedLevelId = 0;
    g_currentStagePreset = nullptr;
    Player_InitializeProfiles();
    Fixture_Options(false, false);
    Fixture_ClearScreens();
    Cheat_Reset();
}

void Fixture_Seat(int seat, int character) {
    Shared_PlayerSettingsRecord *settings = &g_gameSettings.playerSettings[seat];
    settings->enabled = 1;
    settings->locked = 0;
    settings->slot = (u8)seat;
    settings->character = (s8)character;
    g_localPlayerProfiles[seat].player = 0;
    g_localPlayerProfiles[seat].fresh = 1;
}

void Fixture_PrepareTrial(int mode, int trial) {
    g_gameSettings.controllerMode = (u8)mode;
    g_selectedLevelId = trial;
    const Preset *preset = Achieve_CopyPreset(trial, mode == MODE_ONE_PLAYER ? 0 : 1, 0);
    Test_Check(preset != nullptr, "every trial has a preset");
    s_match_preset = *preset;
    g_currentStagePreset = &s_match_preset;
}

int Fixture_PlayTrial(int mode, int trial, bool won) {
    Fixture_PrepareTrial(mode, trial);
    g_gameSettings.counters.humanWon = won ? 1 : 0;
    return Achieve_RecordTrialResult();
}

static void name_profile(uint8_t *record, const uint8_t name[8]) {
    static const uint8_t card_number[4] = {1, 2, 3, 4};
    in_pakfmt_profile_blank(record);
    memcpy(record, name, 8);
    memcpy(record + 8, card_number, sizeof card_number);
}

void Fixture_InsertCard(void) {
    static uint8_t card[IN_CPAK_BYTES];
    static const uint8_t title[9] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};
    static const uint8_t card_number[4] = {1, 2, 3, 4};
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};

    IN_CpakFormat(card);
    static const uint8_t alpha[8] = {'A', 'L', 'P', 'H', 'A'};
    static const uint8_t bravo[8] = {'B', 'R', 'A', 'V', 'O'};
    name_profile(packet, alpha);
    name_profile(packet + CARD_PROFILE_BYTES, bravo);
    in_pakfmt_profile_blank(packet + (size_t)2 * CARD_PROFILE_BYTES);
    in_pakfmt_profile_blank(packet + (size_t)3 * CARD_PROFILE_BYTES);
    memcpy(packet + IN_PAKFMT_PLAYER_CRC_BYTES, card_number, sizeof card_number);
    uint8_t *note = card + 0x300;
    memcpy(note, "NRWE", 4);
    note[4] = 0x35;
    note[5] = 0x31;
    note[7] = NOTE_FIRST_PAGE;
    memcpy(note + 0x10, title, sizeof title);
    for (unsigned page = NOTE_FIRST_PAGE; page < NOTE_FIRST_PAGE + PAK_PLAYER_NOTE_PAGES; page++) {
        card[0x100 + (page * 2) + 1] =
            page + 1 < NOTE_FIRST_PAGE + PAK_PLAYER_NOTE_PAGES ? (uint8_t)(page + 1) : 1;
    }
    Test_Check(Pak_PlayersWrite(card, 0, packet) == MOTECH_OK, "the player note is written");
    IN_CpakIndexSeal(card);
    memcpy(s_card_file, card, sizeof card);
    s_card_size = sizeof card;
    Test_Check(IN_PakShutdown() == MOTECH_OK, "the slots forget the old card");
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), "in_pak1", "card.mpk") == MOTECH_OK,
               "the slot takes the card file");
}

int Fixture_CountBits(const u8 *bits, int length) {
    int count = 0;
    for (int i = 0; i < length; i++) {
        count += (int)(((unsigned)bits[i / 8] >> ((unsigned)i % 8u)) & 1u);
    }
    return count;
}

uint64_t Fixture_Hash(uint64_t hash, const void *data, size_t size) {
    const uint8_t *bytes = data;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ bytes[i]) * UINT64_C(1099511628211);
    }
    return hash;
}

#define HASH_FIELD(field) hash = Fixture_Hash(hash, &profile->field, sizeof profile->field)

uint64_t Fixture_HashProfile(uint64_t hash, const Profile *profile) {
    HASH_FIELD(name);
    HASH_FIELD(time);
    HASH_FIELD(owner);
    HASH_FIELD(player);
    HASH_FIELD(fresh);
    HASH_FIELD(slot);
    HASH_FIELD(progress);
    HASH_FIELD(bonus2);
    HASH_FIELD(bonus0);
    HASH_FIELD(bonus1);
    HASH_FIELD(count);
    HASH_FIELD(levelProgress);
    HASH_FIELD(rank);
    HASH_FIELD(plays);
    HASH_FIELD(achievementFlags);
    /* The last byte of the kind flags is spare: no unit writes it. */
    hash = Fixture_Hash(hash, profile->kindFlags, sizeof profile->kindFlags - 1);
    HASH_FIELD(wins);
    HASH_FIELD(kills);
    HASH_FIELD(deaths);
    HASH_FIELD(statisticsTail);
    HASH_FIELD(unlockFlags);
    HASH_FIELD(groupFlags);
    HASH_FIELD(levelFlags);
    HASH_FIELD(times);
    HASH_FIELD(trackFlags);
    HASH_FIELD(slotLevels);
    HASH_FIELD(setting);
    return hash;
}
