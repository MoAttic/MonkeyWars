/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Only Turok: Rage Wars writes a Controller Pak. Each kind of match is recorded and saved by the real game, and the test looks at
 * what reached the card, the save file and the record in memory. The card, the shelf, the packs and the disk are stand ins. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "PORT/PLAYER_STORE.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "game/g_public.h"
#include "input/in_pakfmt.h"
#include "modes/modes.h"
#include "modes/tests/mode_sample.h"
#include "motech/status.h"
#include "qcommon/com_game.h"
#include "test_check.h"

extern void Player_InitializeProfiles(void);
extern void G_ResultsRecordMatch(void);

enum { ARENA = 6, SHOTS = 80, NO_TEAM = 0xFF, SLOT = 2, PLACE = 1, FRAGS = 12, DEATHS = 3, WINS_BEFORE = 40 };
#define SAVE_FILE "user/saves/friends.mpk.0a0b0c0d.save.json"

/* ---- the card and the shelf ------------------------------------------------------------------------------------------ */

static Profile s_card; /* the player on the card */
static int s_card_writes, s_card_status;
static const char *s_pak;

int Pak_PlayerRead(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    if (player != SLOT || place != PLACE) {
        return MOTECH_ERR_NOT_FOUND;
    }
    memcpy(record, &s_card, sizeof s_card);
    return MOTECH_OK;
}

int Pak_PlayerIdentify(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    return Pak_PlayerRead(player, place, record);
}

int Pak_PlayerSave(int player, int place, const uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    Test_Check(player == SLOT && place == PLACE, "the player goes back to its own place");
    s_card_writes++;
    if (s_card_status == MOTECH_OK) {
        memcpy(&s_card, record, sizeof s_card);
    }
    return s_card_status;
}

const char *IN_PakShelfPath(int player)
{
    return player == SLOT ? s_pak : "";
}

/* ---- the packs ------------------------------------------------------------------------------------------------------- */

static const Pack_Additive k_packs[] = {{.id = "turok1"}, {.id = "turok2"}, {.id = "turok3"}};
static const Pack_Arena k_arena = {.level = PACK_LEVEL_FIRST, .pack = "turok1", .id = "hub"};
static const Pack_Character k_fighter = {.pack = "turok2", .id = "adon"};
static const Pack_Weapon k_weapon = {.pack = "turok3", .id = "bow"};
static const char *s_mod;

size_t Pack_AdditiveCount(void)
{
    return sizeof k_packs / sizeof k_packs[0];
}

const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index < Pack_AdditiveCount() ? &k_packs[index] : nullptr;
}

const Pack_Arena *Pack_ArenaByLevel(uint32_t level)
{
    return level == k_arena.level ? &k_arena : nullptr;
}

const Pack_Character *Pack_CastByNumber(int number)
{
    return number == PACK_CHARACTER_FIRST ? &k_fighter : nullptr;
}

const Pack_Weapon *Pack_ArsenalByNumber(int number)
{
    return number == PACK_WEAPON_FIRST ? &k_weapon : nullptr;
}

const char *Pack_GameplayMod(void)
{
    return s_mod;
}

/* ---- the disk -------------------------------------------------------------------------------------------------------- */

static char s_file[32768];
static size_t s_size;
static int s_file_writes, s_file_status;

static MoTechFsKind fs_kind(void *self, const char *path)
{
    (void)self;
    if (strcmp(path, SAVE_FILE) != 0) {
        return strstr(path, ".save.json") != nullptr ? MOTECH_FS_MISSING : MOTECH_FS_DIR;
    }
    return s_size ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

static int fs_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    Test_Check(s_size <= max, "the file fits");
    if (strcmp(path, SAVE_FILE) != 0 || s_size == 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    char *copy = malloc(s_size + 1);
    Test_Check(copy != nullptr, "the test has memory");
    memcpy(copy, s_file, s_size);
    copy[s_size] = '\0';
    *data = copy;
    *size = s_size;
    return MOTECH_OK;
}

static int fs_write(void *self, const char *path, const void *data, size_t size)
{
    (void)self;
    Test_Check(strcmp(path, SAVE_FILE) == 0 && size < sizeof s_file, "the store writes the file of this player and no other");
    if (s_file_status != MOTECH_OK) {
        return s_file_status;
    }
    memcpy(s_file, data, size);
    s_file[size] = '\0';
    s_size = size;
    s_file_writes++;
    return MOTECH_OK;
}

static int fs_mkdir(void *self, const char *path)
{
    (void)self;
    (void)path;
    return MOTECH_OK;
}

static const MoTechFs k_fs = {.kind = fs_kind, .read = fs_read, .write = fs_write, .mkdir = fs_mkdir};

/* ---- a match --------------------------------------------------------------------------------------------------------- */

static Preset s_preset;

/** Seats the player of the card and a second human with no card, who both fired enough for medals. */
static void match(int mode, int level, int kind)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_preset, 0, sizeof s_preset);
    g_currentStagePreset = &s_preset;
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.laps = 10;
    g_gameSettings.players = 20;
    g_currentResultMode.kind = kind;
    g_selectedLevelId = level;
    for (int seat = 0; seat < 2; seat++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        record->enabled = 1;
        record->rank = NO_TEAM;
        record->score = (s16)(seat == 0 ? FRAGS : 1);
        record->unknown02 = DEATHS;
        g_playerCountedShots[seat] = SHOTS;
    }
}

/** A new machine: one player on the card, no save file, and the player seated from the card. */
static void begin(const char *mod)
{
    PlayerStore_Close();
    Player_InitializeProfiles();
    s_card = g_localPlayerProfiles[0];
    memcpy(s_card.name, "ADON\0\0\0", sizeof s_card.name);
    s_card.time = 0x01020304;
    memcpy(s_card.identityHigh, (const u8[]){0x0A, 0x0B}, sizeof s_card.identityHigh);
    memcpy(s_card.identityLow, (const u8[]){0x0C, 0x0D}, sizeof s_card.identityLow);
    s_card.fresh = 0;
    s_card.deaths = WINS_BEFORE;
    s_card_writes = s_file_writes = 0;
    s_card_status = s_file_status = MOTECH_OK;
    s_size = 0;
    s_file[0] = '\0';
    s_pak = "user/saves/friends.mpk";
    s_mod = mod;
    match(0, ARENA, MODES_KIND_BLOOD_LUST);
    PlayerStore_GameChanged();
    Test_Check(PlayerStore_Load(0, SLOT, PLACE) == MOTECH_OK && PlayerStore_Has(0) && !PlayerStore_Has(1), "the player is seated");
}

/** Tells whether the save file holds a text. */
static bool file_has(const char *text)
{
    return strstr(s_file, text) != nullptr;
}

/** Tells whether two records are the same to the byte, padding too. Take the earlier one with memcpy. */
static bool same_bytes(const void *left, const void *right, size_t size)
{
    return memcmp(left, right, size) == 0;
}

/** Tells whether the level flags of one game mode hold the arena. */
static bool holds_arena(const u8 *flags)
{
    return (flags[0] & (1U << (unsigned)ARENA)) != 0;
}

/* ---- the tests ------------------------------------------------------------------------------------------------------- */

/** A match and each trial of the cartridge go to the card and make no save file. */
static void cartridge_goes_to_the_card(void)
{
    begin(nullptr);
    G_ResultsRecordMatch();
    Test_Check(s_card_writes == 0 && s_file_writes == 0, "a match waits for SAVE");
    Test_Check(Achieve_CanSavePlayers() && Achieve_SavePlayers() == MOTECH_OK && s_card_writes == 1, "SAVE writes the card");
    Test_Check(s_card.wins == FRAGS && s_card.deaths == WINS_BEFORE + DEATHS && s_card.kills == 1, "with the counts of the match");
    Test_Check(s_file_writes == 0, "and no save file");
    for (int mode = 1; mode <= 4; mode++) {
        begin(nullptr);
        match(mode, ARENA, MODES_KIND_BLOOD_LUST);
        if (mode == 3) {
            continue; /* the preset of a timed trial comes from the cartridge */
        }
        Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && s_card_writes == 1 && s_file_writes == 0, "a won trial writes the card");
        Test_Check(holds_arena(s_card.levelFlags[mode - 1]), "which holds the trial");
    }
    begin(nullptr);
    s_card_status = MOTECH_ERR_IO;
    Test_Check(Achieve_SavePlayers() == MOTECH_ERR_IO && s_file_writes == 0, "a refused card is told and nothing takes its place");
}

/** A match with something of a pack or with a registered mode counts in the save file. The card and the record stay. */
static void the_rest_goes_to_the_file(void)
{
    static const struct {
        const char *what, *entry;
        int level, kind, look, weapon;
    } rows[] = {
        {"a pack arena", "\"turok1\"", PACK_LEVEL_FIRST, MODES_KIND_BLOOD_LUST, 0, 0},
        {"a pack fighter", "\"turok2\"", ARENA, MODES_KIND_BLOOD_LUST, 1, 0},
        {"a pack weapon", "\"turok3\"", ARENA, MODES_KIND_BLOOD_LUST, 0, PACK_WEAPON_FIRST},
        {"a registered mode", "\"sample\"", ARENA, MODES_KIND_FIRST, 0, 0},
        {"a mode on a pack arena", "\"turok1\"", PACK_LEVEL_FIRST, MODES_KIND_FIRST, 0, 0},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        begin(nullptr);
        const Profile card = s_card;
        Profile before;
        memcpy(&before, &g_localPlayerProfiles[0], sizeof before);
        match(0, rows[i].level, rows[i].kind);
        g_gameSettings.playerSettings[0].look = (u16)rows[i].look;
        g_gameSettings.playerSettings[0].packWeapons[1] = (s16)rows[i].weapon;
        Test_Check(!PlayerStore_KeepsRecord(0), rows[i].what);
        G_ResultsRecordMatch();
        Test_Check(s_file_writes == 1 && file_has(rows[i].entry) && file_has("\"matches\": 1") && file_has("\"frags\": 12") &&
                       file_has("\"wins\": 1"),
                   rows[i].what);
        Test_Check(same_bytes(&g_localPlayerProfiles[0], &before, sizeof before), "the record in memory stays as it was");
        Test_Check(Achieve_CanSavePlayers() && Achieve_SavePlayers() == MOTECH_OK && s_card_writes == 0 && s_file_writes == 2 &&
                       strcmp(Achieve_SaveText(), "PLAYER SAVED") == 0,
                   "SAVE writes the file and never the card");
        /* The next match of the cartridge carries nothing of this one to the card. */
        match(0, ARENA, MODES_KIND_BLOOD_LUST);
        Test_Check(Achieve_SavePlayers() == MOTECH_OK && s_card_writes == 1 && memcmp(&s_card.wins, &card.wins, sizeof card.wins) == 0 &&
                       s_card.deaths == card.deaths && s_card.kills == card.kills,
                   "a later save leaves the card without it");
    }
}

/** A pack that gives the arena, the fighter and a weapon counts a match once, and each other pack counts it too. */
static void packs_count_once(void)
{
    begin(nullptr);
    match(0, PACK_LEVEL_FIRST, MODES_KIND_BLOOD_LUST);
    g_gameSettings.playerSettings[0].look = 1;
    g_gameSettings.playerSettings[0].packWeapons[0] = PACK_WEAPON_FIRST;
    g_gameSettings.playerSettings[0].packWeapons[3] = PACK_WEAPON_FIRST;
    G_ResultsRecordMatch();
    Test_Check(file_has("\"turok1\"") && file_has("\"turok2\"") && file_has("\"turok3\"") && !file_has("\"matches\": 2"),
               "three packs count one match each");
}

/** What a bot plays with moves nobody, a guest has no store and a bot leaves nothing. */
static void only_the_player_decides(void)
{
    begin(nullptr);
    g_gameSettings.playerSettings[5].enabled = 1;
    g_gameSettings.playerSettings[5].locked = 1;
    g_gameSettings.playerSettings[5].look = 1;
    G_ResultsRecordMatch();
    Test_Check(PlayerStore_KeepsRecord(0) && s_file_writes == 0 && g_localPlayerProfiles[0].wins == FRAGS,
               "a bot of a pack leaves the match with the cartridge");

    begin(nullptr);
    g_localPlayerProfiles[0].player = -1;
    match(0, PACK_LEVEL_FIRST, MODES_KIND_BLOOD_LUST);
    G_ResultsRecordMatch();
    Test_Check(!Achieve_CanSavePlayers() && Achieve_SavePlayers() == MOTECH_OK && s_file_writes == 0 && s_card_writes == 0,
               "a guest writes neither store");
    Test_Check(PlayerStore_Write(0) == MOTECH_ERR_NOT_FOUND && PlayerStore_Write(-1) == MOTECH_ERR_NOT_FOUND &&
                   PlayerStore_Write(4) == MOTECH_ERR_NOT_FOUND && PlayerStore_Save(-1) == nullptr && !PlayerStore_KeepsRecord(4),
               "and no other number has one");

    begin(nullptr);
    s_pak = ""; /* the pak left its controller */
    match(0, PACK_LEVEL_FIRST, MODES_KIND_BLOOD_LUST);
    G_ResultsRecordMatch();
    Test_Check(s_file_writes == 0 && s_card_writes == 0, "a player whose pak left writes neither store");
}

/** The end of a room of a Trials run never reaches the card, also when a player saves on the results. */
static void a_run_stays_off_the_card(void)
{
    begin(nullptr);
    Profile before;
    memcpy(&before, &g_localPlayerProfiles[0], sizeof before);
    match(PLAY_MODE_TRIALS_GRAPH, ARENA, MODES_KIND_BLOOD_LUST);
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && s_card_writes == 0, "a won room writes no card");
    Test_Check(Achieve_SavePlayers() == MOTECH_OK && s_card_writes == 0 && s_file_writes == 1, "SAVE writes the file");
    Test_Check(same_bytes(&g_localPlayerProfiles[0], &before, sizeof before), "the record stays as it was");
}

/** A mod that changes the rules starts from the player of the card and keeps a record of its own from then on. */
static void a_mod_keeps_its_own(void)
{
    begin("arcade");
    Profile card;
    memcpy(&card, &s_card, sizeof card);
    Test_Check(g_localPlayerProfiles[0].deaths == WINS_BEFORE, "the mod starts from the player of the card");
    match(1, ARENA, MODES_KIND_BLOOD_LUST);
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && s_card_writes == 0 && s_file_writes == 1 && file_has("\"arcade\""),
               "a trial of the mod goes to the save file");
    Test_Check(same_bytes(&s_card, &card, sizeof card), "the card stays as it was");

    Player_InitializeProfiles();
    PlayerStore_Close();
    Test_Check(PlayerStore_Load(0, SLOT, PLACE) == MOTECH_OK && holds_arena(g_localPlayerProfiles[0].levelFlags[0]) &&
                   g_localPlayerProfiles[0].player == SLOT && g_localPlayerProfiles[0].owner == PLACE,
               "the next visit goes on with the trial of the mod");

    /* Another mod, and the game without one, never see that trial. */
    static const char *const others[] = {"other", nullptr, "ragewars"};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        s_mod = others[i];
        PlayerStore_GameChanged();
        Test_Check(!PlayerStore_Has(0) && !Achieve_CanSavePlayers(), "a switch of the mod takes the player out");
        Test_Check(PlayerStore_Load(0, SLOT, PLACE) == MOTECH_OK && g_localPlayerProfiles[0].levelFlags[0][0] == 0,
                   "the record of one mod stays with it");
        PlayerStore_GameChanged();
        Test_Check(PlayerStore_Has(0), "a remount of the same mod keeps the player");
    }
    /* The folder of a mod may have the name of the game. It is a mod all the same. */
    match(1, ARENA, MODES_KIND_BLOOD_LUST);
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && s_card_writes == 0 && s_file_writes == 2, "and never writes the card");

    /* A rename keeps the record of the mod, under the new name. */
    s_mod = "arcade";
    memcpy(s_card.name, "NEWNAME", sizeof s_card.name);
    PlayerStore_GameChanged();
    Test_Check(PlayerStore_Load(0, SLOT, PLACE) == MOTECH_OK && holds_arena(g_localPlayerProfiles[0].levelFlags[0]) &&
                   memcmp(g_localPlayerProfiles[0].name, "NEWNAME", sizeof s_card.name) == 0,
               "a renamed player keeps the record of a mod");

    /* Another player in that place of the pak starts anew. */
    s_card.identityLow[1]++;
    PlayerStore_GameChanged();
    g_localPlayerProfiles[0].player = -1;
    Test_Check(PlayerStore_Load(0, SLOT, PLACE) == MOTECH_OK && g_localPlayerProfiles[0].levelFlags[0][0] == 0,
               "the record of a mod belongs to one player");
}

/** A save file that cannot be used or written is told, and the card never takes its place. */
static void refusals_are_told(void)
{
    begin(nullptr);
    match(0, PACK_LEVEL_FIRST, MODES_KIND_BLOOD_LUST);
    s_file_status = MOTECH_ERR_IO;
    Test_Check(Achieve_SavePlayers() == MOTECH_ERR_IO && s_card_writes == 0 &&
                   strcmp(Achieve_SaveText(), "THE PLAYER COULD NOT BE SAVED") == 0,
               "a disk that takes nothing");

    begin(nullptr);
    s_size = (size_t)snprintf(s_file, sizeof s_file, "%s", "no save");
    match(0, PACK_LEVEL_FIRST, MODES_KIND_BLOOD_LUST);
    G_ResultsRecordMatch();
    Test_Check(Achieve_SavePlayers() == MOTECH_ERR_FORMAT && s_card_writes == 0 && strcmp(s_file, "no save") == 0,
               "a file that is no save stays and is refused");
    s_mod = "arcade";
    PlayerStore_GameChanged();
    Test_Check(PlayerStore_Load(0, SLOT, PLACE) == MOTECH_ERR_FORMAT && !PlayerStore_Has(0), "and seats nobody in a mod");
    Test_Check(PlayerStore_Load(0, SLOT, PLACE + 1) == MOTECH_ERR_NOT_FOUND && PlayerStore_Load(IN_PLAYERS, SLOT, PLACE) == MOTECH_ERR_INVALID,
               "a place with no player and a profile that is none");
}

int main(void)
{
    Test_Check(strcmp(G_Plugin().name, COM_GAME_RAGEWARS) == 0, "the game module has the name of its game");
    Test_Check(Modes_Register(&k_mode_sample) == MOTECH_OK, "a mode registers");
    PlayerStore_Open("user/saves", &k_fs);
    cartridge_goes_to_the_card();
    the_rest_goes_to_the_file();
    packs_count_once();
    only_the_player_decides();
    a_run_stays_off_the_card();
    a_mod_keeps_its_own();
    refusals_are_told();
    PlayerStore_Close();
    puts("player store: ok");
    return 0;
}
