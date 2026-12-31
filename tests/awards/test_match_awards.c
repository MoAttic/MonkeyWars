/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A finished match reports to the profile of each human, over files in memory: the medals of the cartridge one to one, the trophy from
 * the medals and the icon count alone, the counters of the port and of a mod, the career, and the badges the results screens show. The
 * profile record is never written. */
#include <stdlib.h>
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/CAREER_TALLY.H"
#include "PORT/RESULTS_AWARDS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_manifest.h"
#include "modes/modes.h"
#include "motech/pack.h"
#include "qcommon/com_badge_seed.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "ui/ui_screen.h"

enum { FILES = 16, FILE_BYTES = 32768, RECORD = 400 };

/* ---- the disk ----------------------------------------------------------------------------------------------------------- */

static struct File {
    char path[128];
    char bytes[FILE_BYTES];
    size_t size;
} s_files[FILES];

static struct File *file_of(const char *path) {
    for (int i = 0; i < FILES; i++) {
        if (strcmp(s_files[i].path, path) == 0) {
            return &s_files[i];
        }
    }
    return nullptr;
}

static MoTechFsKind fs_kind(void *self, const char *path) {
    (void)self;
    return file_of(path) != nullptr ? MOTECH_FS_FILE : MOTECH_FS_DIR;
}
static int fs_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    const struct File *file = file_of(path);
    (void)self;
    if (file == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    Test_Check(file->size <= max, "the file fits");
    char *copy = calloc(1, file->size + 1);
    Test_Check(copy != nullptr, "the test has memory");
    memcpy(copy, file->bytes, file->size);
    *data = copy;
    *size = file->size;
    return MOTECH_OK;
}
static int fs_write(void *self, const char *path, const void *data, size_t size) {
    struct File *file = file_of(path);
    (void)self;
    file = file != nullptr ? file : file_of("");
    Test_Check(file != nullptr && size < FILE_BYTES, "the disk has room");
    Com_Text(file->path, sizeof file->path, "%s", path);
    memcpy(file->bytes, data, size);
    file->bytes[size] = '\0';
    file->size = size;
    return MOTECH_OK;
}
static int fs_mkdir(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_OK;
}
static const MoTechFs k_fs = {.kind = fs_kind, .read = fs_read, .write = fs_write, .mkdir = fs_mkdir};

static bool file_has(const char *path, const char *text) {
    const struct File *file = file_of(path);
    return file != nullptr && strstr(file->bytes, text) != nullptr;
}

/* ---- the game around the reports ------------------------------------------------------------------------------------------ */

static MoTechVfs *s_vfs;
static int s_winner = -1, s_shown[AWARDS_PLAYERS], s_images;
static char s_keys[AWARDS_PLAYERS][2][HONORS_KEY_BYTES];
static bool s_online, s_padlock;
static const char *s_rules; /* the active mod that changes the rules, nullptr for none */
static HonorsSource s_source; /* what the pages read */

MoTechVfs *Geometry_ModelsVfs(void) {
    return s_vfs;
}
const char *Pack_GameplayMod(void) {
    return s_rules;
}
bool Net_GameInMatch(void) {
    return s_online;
}
int G_ResultsWinner(void) {
    return s_winner;
}
void G_ResultsSetAwards(int player, int count, char keys[][HONORS_KEY_BYTES]) {
    s_shown[player] = count;
    for (int i = 0; i < count; i++) {
        memcpy(s_keys[player][i], keys[i], HONORS_KEY_BYTES);
    }
}
/** The finished match gave the first player the third medal. */
bool G_ResultsNewMedal(int player, int medal) {
    return player == 0 && medal == 2;
}
/** The players the pages of HONORS show are those of the seats here. */
const Profile *G_HonorsRecord(int player) {
    return &g_localPlayerProfiles[player];
}
void Honors_SetSource(const HonorsSource *source) {
    s_source = source != nullptr ? *source : (HonorsSource){0};
}
int UI_ScreenImageAdd(const char *key, const MoTechImage *image) {
    const uint32_t side = strcmp(key, HONORS_LOCKED_KEY) == 0 ? 64 : 32;
    Test_Check(strncmp(key, "award/", 6) == 0 && image->width == side && image->height == side &&
                   image->rgba[4 * (side / 2 * side + side / 2) + 3] == 255 && image->rgba[3] == 0,
               "a flat badge and the padlock are octagons and the light is round");
    s_padlock = s_padlock || side == 64;
    s_images++;
    return MOTECH_OK;
}
int UI_ScreenImageRemove(const char *key) {
    (void)key;
    return MOTECH_OK;
}

static void name_player(int player, const char *name) {
    memset(&g_localPlayerProfiles[player], 0, sizeof g_localPlayerProfiles[player]);
    memcpy(g_localPlayerProfiles[player].name, name, strlen(name));
}

static void seat(int fighters, int humans) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int i = 0; i < fighters; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].locked = i < humans ? 0 : 1;
    }
}

/* ---- the cases -------------------------------------------------------------------------------------------------------------- */

/** All 50 medal bits and 36 icons, and nothing else in the record decides. */
static void trophy_rule(void) {
    uint8_t record[RECORD] = {0};
    memset(record + COM_PROFILE_TRIALS, 0xFF, 5);
    Test_Check(!Awards_RageWarsPlatinum(record), "the bits of the last Trial give nothing");
    memset(record + COM_PROFILE_AWARDS, 0xFF, 6);
    record[COM_PROFILE_AWARDS + 6] = 0x03;
    record[0x17] = 35;
    Test_Check(!Awards_RageWarsPlatinum(record), "35 icons are too few");
    record[0x17] = 36;
    Test_Check(Awards_RageWarsPlatinum(record), "50 medals and 36 icons give the trophy");
    memset(record + COM_PROFILE_TRIALS, 0, 5);
    record[0x17] = 200;
    Test_Check(Awards_RageWarsPlatinum(record), "with no bit of the last Trial too, and with more icons");
    for (int bit = 0; bit < 50; bit++) {
        uint8_t *byte = &record[COM_PROFILE_AWARDS + bit / 8];
        const uint8_t whole = *byte;
        *byte = (uint8_t)(whole & ~(1u << ((unsigned)bit % 8u)));
        Test_Check(!Awards_RageWarsPlatinum(record), "every medal counts");
        *byte = whole;
    }
    record[COM_PROFILE_AWARDS + 6] = 0xFD;
    Test_Check(!Awards_RageWarsPlatinum(record), "the bits past the last medal do not count");
}

static void boot(void) {
    Test_Check(Awards_Boot("user/achievements", &k_fs) == MOTECH_OK, "the files of the program are good");
}

/** Gives each of the first seats its own frags and deaths of a round, with a suicide that is no death to another player. */
static void frag(int seats) {
    for (int player = 0; player < seats; player++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
        record->score = (s16)(3 + player);
        record->unknown02 = (s16)(1 + player);
        record->total = 1;
    }
}

/** Every local seat holds a guest and all of them finish two matches. Between the two the main menu takes the names off the seats
 * and the program starts again, and each seat still has the matches, the win, the kills and the deaths of its own file. */
static void every_guest(void) {
    for (int player = 0; player < AWARDS_PLAYERS; player++) {
        char name[sizeof g_localPlayerProfiles[0].name + 1];
        Test_Check(Com_Format(name, sizeof name, "PLAYER%d", player + 1), "a guest has a name");
        name_player(player, name);
    }
    seat(AWARDS_PLAYERS, AWARDS_PLAYERS);
    frag(AWARDS_PLAYERS);
    s_winner = 1;
    boot();
    Awards_MatchEnd();
    Awards_Shutdown();
    for (int player = 0; player < AWARDS_PLAYERS; player++) {
        name_player(player, "");
    }
    boot();
    for (int player = 0; player < AWARDS_PLAYERS; player++) {
        HonorsCareer career;
        s_source.career(player, &career);
        Test_Check(career.matches == 1 && career.wins == (player == 1 ? 1u : 0u), "each guest keeps the match of its seat");
        Test_Check(career.kills == 3u + (uint32_t)player && career.deaths == 1u + (uint32_t)player,
                   "each guest keeps the kills and deaths of its seat");
    }
    seat(AWARDS_PLAYERS, AWARDS_PLAYERS);
    frag(AWARDS_PLAYERS);
    g_gameSettings.playerSettings[0].score = -2; /* more suicides than frags */
    Awards_MatchEnd();
    for (int player = 0; player < AWARDS_PLAYERS; player++) {
        HonorsCareer career;
        s_source.career(player, &career);
        Test_Check(career.matches == 2 && career.wins == (player == 1 ? 2u : 0u), "a seat with no name adds to the same guest");
        Test_Check(career.kills == (player == 0 ? 3u : 2u * (3u + (uint32_t)player)) && career.deaths == 2u * (1u + (uint32_t)player),
                   "the kills and deaths add up, and a match below 0 frags takes no kill away");
    }
    Awards_Shutdown();
    memset(s_files, 0, sizeof s_files);
    s_images = 0;
}

/** A match of 16 with two humans: each has a file of the own name, and the results show the new badge of the port once. */
static void a_match(void) {
    name_player(0, "MO");
    name_player(1, "BETA");
    g_localPlayerProfiles[0].achievementFlags[0] = 0x05;
    g_localPlayerProfiles[0].count = 3;
    uint8_t before[RECORD], after[RECORD];
    memcpy(before, &g_localPlayerProfiles[0], sizeof before);
    seat(16, 2);
    g_currentResultMode.kind = MODES_KIND_BLOOD_LUST;
    Shared_PlayerSettingsRecord *mo = &g_gameSettings.playerSettings[0];
    mo->score = 12;
    mo->character = 6;
    mo->rewardStatistic = 2;
    mo->total = 1;
    mo->unknown02 = 5;
    mo->career = (CareerTally){.killed = 11, .gibbed = 4, .monkeys = 3, .streak = 1, .longest = 5, .chickens = 3};
    g_playerCountedShots[0] = 40;
    g_playerHitCounts[0] = 10;
    s_winner = 0;
    boot();
    Awards_MatchEnd();
    memcpy(after, &g_localPlayerProfiles[0], sizeof after);
    Test_Check(memcmp(before, after, sizeof before) == 0, "the record of the cartridge is only read");
    Test_Check(file_has("user/achievements/player-MO.json", "\"ragewars.medal.01\"") &&
                   file_has("user/achievements/player-MO.json", "\"ragewars.medal.03\"") &&
                   !file_has("user/achievements/player-MO.json", "\"ragewars.medal.02\"") &&
                   !file_has("user/achievements/player-MO.json", "ragewars.platinum"),
               "each medal is one achievement");
    Test_Check(file_has("user/achievements/player-MO.json", "\"match.kills\": 12") &&
                   file_has("user/achievements/player-MO.json", "\"match.wins\": 1") &&
                   file_has("user/achievements/player-BETA.json", "\"match.played\": 1") &&
                   !file_has("user/achievements/player-BETA.json", "\"match.wins\": 1"),
               "the match counts for both, the win for one");
    Test_Check(s_padlock && s_images >= 6 && s_shown[0] == 1 && s_shown[1] == 1 && s_shown[2] == 0 && strcmp(s_keys[0][0], "award/1") == 0,
               "the results show PACKED ARENA and none of the medals the cartridge shows itself");
    Test_Check(s_source.medal(0, 0).at == 0 && s_source.medal(0, 0).day[0] == '\0' && s_source.medal(0, 2).at > 0 &&
                   s_source.medal(0, 2).day[0] != '\0',
               "a medal of this match has its time and one from before has none");
    HonorsCareer career;
    s_source.career(1, &career);
    Test_Check(career.matches == 1 && career.wins == 0 && career.killed == 0 && career.streak == 0, "each player has a career of its own");
    Awards_MatchEnd();
    Test_Check(s_shown[0] == 0, "an award is new once");
}

/** The counters add up over the matches, the streak keeps its longest, and the page shows the fighter with the most matches. */
static void the_career(void) {
    HonorsCareer career;
    s_source.career(0, &career);
    Test_Check(career.matches == 2 && career.wins == 2 && career.kills == 24 && career.deaths == 10 && career.killed == 22 && career.gibbed == 8 && career.monkeys == 6 &&
                   career.snipes == 4 && career.suicides == 2 && career.shots == 80 && career.hits == 20 && career.streak == 5,
               "two matches add up");
    Test_Check(career.chickens == 6 && file_has("user/achievements/player-MO.json", "\"career.chickens_killed\": 6"),
               "the chickens of both matches are on the page and in the profile");
    Test_Check(career.fighter == 6 && career.fighter_matches == 2 && strcmp(career.fighter_name, "LORD OF THE DEAD") == 0, "the most played fighter");
    Test_Check(file_has("user/achievements/player-MO.json", "\"career.enemies_killed\": 22") &&
                   file_has("user/achievements/player-MO.json", "\"career.fighter.6\": 2"),
               "all of it stands in the local profile");
    MatchRecord record, team, other;
    Awards_ModeRecord(0, MODES_KIND_BLOOD_LUST, &record);
    Awards_ModeRecord(0, MODES_KIND_TEAM_BLOOD_LUST, &team);
    Awards_ModeRecord(0, MODES_KIND_FIRST, &other);
    Test_Check(record.matches == 2 && record.wins == 2 && record.kills == 24 && record.deaths == 10,
               "the mode of the matches has them too");
    Test_Check(memcmp(&record, &team, sizeof record) == 0 && other.matches == 0 && other.kills == 0,
               "alone and in teams it is one mode, and another mode has none of them");
    Awards_ModeRecord(AWARDS_PLAYERS, MODES_KIND_BLOOD_LUST, &other);
    Test_Check(other.matches == 0, "a seat past the players has done nothing");
    s_source.career(3, &career);
    Test_Check(career.matches == 0 && career.fighter == 0 && career.fighter_matches == 0 && strcmp(career.fighter_name, "TUROK") == 0,
               "a player with no match sees Turok");
    const int64_t first = s_source.visit(0), second = s_source.visit(0);
    Test_Check(first == 0 && second > 0 && file_has("user/achievements/player-MO.json", "awards.last_opened_at"),
               "a visit of PLAYER AWARDS notes its time");
}

/** Enemies count and teammates do not, and any fall ends a streak. */
static void the_tally(void) {
    seat(3, 1);
    Shared_PlayerSettingsRecord *me = &g_gameSettings.playerSettings[0], *foe = &g_gameSettings.playerSettings[1];
    Shared_PlayerSettingsRecord *mate = &g_gameSettings.playerSettings[2];
    foe->rank = 1;
    Career_CountFall(me, foe, false);
    Career_CountFall(me, foe, true);
    Career_CountGib(me, foe);
    Career_CountFall(foe, me, false);
    Career_CountFall(me, foe, false);
    Career_CountFall(me, me, false);
    Career_CountGib(me, me);
    Test_Check(me->career.killed == 3 && me->career.monkeys == 1 && me->career.gibbed == 1 && me->career.longest == 2 &&
                   me->career.streak == 0 && foe->career.killed == 1,
               "a fall ends a streak and a suicide counts for nobody");
    g_gameSettings.counters.teams = 2;
    Career_CountFall(me, mate, false);
    Career_CountGib(me, mate);
    Test_Check(me->career.killed == 3 && me->career.gibbed == 1, "a teammate is no enemy");
    g_gameSettings.counters.teams = 0;
    Career_CountFall(me, mate, false);
    Test_Check(me->career.killed == 4, "without teams everybody is one");
}

/** The trophy is announced when it is earned and stays silent for a player who brings it along. */
static void the_trophy(void) {
    memset(g_localPlayerProfiles[0].achievementFlags, 0xFF, 6);
    g_localPlayerProfiles[0].achievementFlags[6] = 0x03;
    g_localPlayerProfiles[0].count = 36;
    seat(2, 1);
    s_winner = 1;
    Awards_MatchEnd();
    Test_Check(s_shown[0] == 1 && strcmp(s_keys[0][0], "award/0") == 0, "the trophy comes first among the awards");
    const Profile full = g_localPlayerProfiles[0];
    g_localPlayerProfiles[1] = full;
    memcpy(g_localPlayerProfiles[1].name, "NEW\0\0\0\0", 8);
    seat(3, 2);
    Awards_MatchEnd();
    Test_Check(s_shown[1] == 0 && file_has("user/achievements/player-NEW.json", "ragewars.platinum"),
               "a player who had it before gets no late news");
}

/** A mod that changes the rules has a record of its own, and its medals are none of the cartridge. */
static void a_record_of_a_mod(void) {
    memset(g_localPlayerProfiles[1].name, 0, sizeof g_localPlayerProfiles[1].name);
    memcpy(g_localPlayerProfiles[1].name, "MODDER", 6);
    memset(g_localPlayerProfiles[1].achievementFlags, 0xFF, 6);
    seat(2, 2);
    s_winner = 1;
    s_rules = "arcade";
    Awards_MatchEnd();
    s_rules = nullptr;
    Test_Check(file_has("user/achievements/player-MODDER.json", "\"career.matches\": 1") &&
                   !file_has("user/achievements/player-MODDER.json", "ragewars.medal"),
               "the match counts for the career and no medal of the mod for Rage Wars");
}

/** The active mod counts for itself and its file is read from its folder. */
static void a_mod(void) {
    static const char json[] = "{\"game\": \"arcade\", \"achievements\": [{\"id\": \"arcade.first_win\", \"name\": \"Insert Coin\","
                               " \"goal\": \"Win\", \"metal\": \"bronze\", \"counter\": \"match.wins\", \"target\": 1}]}";
    struct File *file = file_of("");
    Test_Check(file != nullptr, "room for the mod");
    Com_Text(file->path, sizeof file->path, "mods/arcade/data/arcade/achievements.json");
    memcpy(file->bytes, json, sizeof json);
    file->size = sizeof json - 1;
    Test_Check(motech_vfs_add_layer(s_vfs, "arcade", "mods/arcade") == MOTECH_OK, "the mod mounts");
    Awards_SetMod("Arcade", "Arcade");
    s_online = true;
    Awards_Prepare();
    name_player(0, "MO");
    seat(2, 1);
    s_winner = 0;
    Awards_MatchEnd();
    Test_Check(s_shown[0] == 1 && strcmp(s_keys[0][0], "award/4") == 0, "only the award of the mod is new after an online match");
    Test_Check(file_has("user/achievements/player-MO.json", "\"arcade.first_win\"") &&
                   file_has("user/achievements/player-MO.json", "\"monkeywars.packed_arena\"") &&
                   !file_has("user/achievements/player-MO.json", "monkeywars.first_contact") &&
                   file_has("user/achievements/player-MO.json", "\"ragewars.platinum\""),
               "one file holds them all");
}

int main(void) {
    s_vfs = motech_vfs_create();
    Test_Check(s_vfs != nullptr, "the test has a file system");
    motech_vfs_set_fs(s_vfs, &k_fs);
    trophy_rule();
    every_guest();
    a_match();
    the_career();
    the_tally();
    the_trophy();
    a_record_of_a_mod();
    a_mod();
    Awards_Shutdown();
    motech_vfs_destroy(s_vfs);
    return 0;
}
