/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A finished match reports to the profile of each human, over files in memory: the medals of the cartridge one to one, the trophy from
 * the medals and the icon count alone, the counters of the port and of a mod, and the badges the results screens show. The profile
 * record is never written. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/RESULTS_AWARDS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "motech/pack.h"
#include "qcommon/com_badge_seed.h"
#include "qcommon/pack_mods.h"
#include "test_check.h"
#include "ui/ui_screen.h"

enum { FILES = 8, FILE_BYTES = 32768, RECORD = 400 };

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
    (void)snprintf(file->path, sizeof file->path, "%s", path);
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
static const char *s_mod = "";
static int s_winner = -1, s_shown[4], s_images;
static char s_keys[4][2][HONORS_KEY_BYTES];
static bool s_online;

MoTechVfs *Geometry_ModelsVfs(void) {
    return s_vfs;
}
int Mods_Current(void) {
    return 0;
}
const char *Mods_Id(int index) {
    (void)index;
    return s_mod;
}
const char *Mods_Name(int index) {
    (void)index;
    return "Arcade";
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
int UI_ScreenImageAdd(const char *key, const MoTechImage *image) {
    Test_Check(strncmp(key, "award/", 6) == 0 && image->width == 32 && image->rgba[4 * (16 * 32 + 16) + 3] == 255 && image->rgba[3] == 0,
               "a flat badge is an octagon");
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
        record[COM_PROFILE_AWARDS + bit / 8] ^= (uint8_t)(1u << (bit % 8));
        Test_Check(!Awards_RageWarsPlatinum(record), "every medal counts");
        record[COM_PROFILE_AWARDS + bit / 8] ^= (uint8_t)(1u << (bit % 8));
    }
    record[COM_PROFILE_AWARDS + 6] = 0x01 | 0xFC;
    Test_Check(!Awards_RageWarsPlatinum(record), "the bits past the last medal do not count");
}

static void boot(void) {
    Test_Check(Awards_Boot("user/achievements", &k_fs) == MOTECH_OK, "the files of the program are good");
}

/** A match of 16 with two humans: each has a file of the own name, and the results show the new badge of the port once. */
static void a_match(void) {
    name_player(0, "MO");
    name_player(1, "BETA");
    g_localPlayerProfiles[0].achievementFlags[0] = 0x05;
    g_localPlayerProfiles[0].count = 3;
    const Profile before = g_localPlayerProfiles[0];
    seat(16, 2);
    g_gameSettings.playerSettings[0].score = 12;
    s_winner = 0;
    boot();
    Awards_MatchEnd();
    Test_Check(memcmp(&before, &g_localPlayerProfiles[0], sizeof before) == 0, "the record of the cartridge is only read");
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
    Test_Check(s_images >= 5 && s_shown[0] == 1 && s_shown[1] == 1 && s_shown[2] == 0 && strcmp(s_keys[0][0], "award/1") == 0,
               "the results show PACKED ARENA and none of the medals the cartridge shows itself");
    Awards_MatchEnd();
    Test_Check(s_shown[0] == 0, "an award is new once");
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

/** The active mod counts for itself and its file is read from its folder. */
static void a_mod(void) {
    static const char json[] = "{\"game\": \"arcade\", \"achievements\": [{\"id\": \"arcade.first_win\", \"name\": \"Insert Coin\","
                               " \"goal\": \"Win\", \"metal\": \"bronze\", \"counter\": \"match.wins\", \"target\": 1}]}";
    struct File *file = file_of("");
    Test_Check(file != nullptr, "room for the mod");
    (void)snprintf(file->path, sizeof file->path, "mods/arcade/achievements.json");
    memcpy(file->bytes, json, sizeof json);
    file->size = sizeof json - 1;
    Test_Check(motech_vfs_add_layer(s_vfs, "arcade", "mods/arcade") == MOTECH_OK, "the mod mounts");
    s_mod = "Arcade";
    s_online = true;
    Awards_Prepare();
    name_player(0, "MO");
    seat(2, 1);
    s_winner = 0;
    Awards_MatchEnd();
    Test_Check(s_shown[0] == 2 && strcmp(s_keys[0][0], "award/2") == 0 && strcmp(s_keys[0][1], "award/5") == 0,
               "FIRST CONTACT and the award of the mod are new");
    Test_Check(file_has("user/achievements/player-MO.json", "\"arcade.first_win\"") &&
                   file_has("user/achievements/player-MO.json", "\"ragewars.platinum\""),
               "one file holds them all");
}

int main(void) {
    s_vfs = motech_vfs_create();
    Test_Check(s_vfs != nullptr, "the test has a file system");
    motech_vfs_set_fs(s_vfs, &k_fs);
    trophy_rule();
    a_match();
    the_trophy();
    a_mod();
    Awards_Shutdown();
    motech_vfs_destroy(s_vfs);
    return 0;
}
