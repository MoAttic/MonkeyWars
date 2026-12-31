/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The profile of Player 1, the data files of the games, packs and mods, and what a finished match reports.
 * See PORT/ACHIEVEMENTS.H.
 */
#include "PORT/ACHIEVEMENTS.H"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/CAREER.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/HONORS_PLAYER.H"
#include "PORT/NET_GAME.H"
#include "PORT/RESULTS_AWARDS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "TYPES.H"
#include "assets/award_art.h"
#include "assets/builtin_art.h"
#include "assets/pack_additive.h"
#include "assets/pack_cast.h"
#include "assets/pack_manifest.h"
#include "motech/render.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_assets.h"
#include "ui/ui_screen.h"

enum { PATH_BYTES = 1024, GAMES_MOST = 128, NAME_BYTES = sizeof((Profile *)0)->name };
/** The profile record of the cartridge: where the medals and the count of the icons stand in it. */
enum { RECORD_BYTES = 400, RECORD_ICONS = 0x17, RECORD_MEDALS = 0x4A };
static_assert(sizeof(Profile) == RECORD_BYTES && offsetof(Profile, achievementFlags) == RECORD_MEDALS &&
                  offsetof(Profile, count) == RECORD_ICONS,
              "the trophy rule reads the record of the cartridge");

/** The two games the program knows. Every other one is a file that was found. */
static const char k_ragewars[] = "ragewars", k_port[] = "monkeywars";
/** The trophy, the one award that shows how far the player is. */
static const char k_platinum[] = "ragewars.platinum";
/** When PLAYER AWARDS was opened last, in seconds since 1970. It is kept as a counter, since a counter keeps its highest value. */
static const char k_opened[] = "awards.last_opened_at";

/** One data file. */
typedef struct Game {
    char id[PACK_ID_BYTES];
    char title[HONORS_NAME_BYTES]; /* what the pages call it, in capitals */
    void *file;
    size_t size;
} Game;

/** The flat medal of an award and the same one in dark steel, which the menus borrow. */
typedef struct Badge {
    char key[HONORS_KEY_BYTES], locked_key[HONORS_KEY_BYTES];
    uint8_t pixels[AWARD_ART_BYTES], locked[AWARD_ART_BYTES];
} Badge;
/** The pictures of an award in the menus. */
enum { BADGE_PICTURES = 2 };

static const MoTechFs *s_fs;
static char s_folder[PATH_BYTES];
static Game s_games[GAMES_MOST];
static int s_game_count;
static size_t s_packs;                /* the packs that were read */
static char s_mod[PACK_ID_BYTES];     /* the mod that was read, empty for none */
static char s_mounted[PACK_ID_BYTES]; /* the mod that is mounted, and what the player reads for it */
static char s_mounted_title[HONORS_NAME_BYTES];
/** The seat of Player 1, the one player with badges. */
enum { PLAYER_ONE = 0 };
/** The open profile. One that does not open stays closed until the data files are read again. */
static struct Store {
    MoTechAchievements *all;
    bool tried;
} s_store;
static MoTechAchievementSink s_sinks[MOTECH_ACHIEVEMENT_SINKS];
static size_t s_sink_count;
static MoTechAchievements *s_catalog; /* every award with no player, for its words */
static Badge *s_badges;
static uint8_t s_glow[AWARD_ART_GLOW_BYTES]; /* the light behind a new award */
static bool s_glow_shown;
static int s_badge_count;

/**
 * Tells whether a profile record holds a medal.
 * @param record The record.
 * @param medal The medal, from 0.
 * @return True for an earned one.
 */
static bool holds_medal(const uint8_t record[RECORD_BYTES], int medal) {
    const unsigned bits = record[RECORD_MEDALS + medal / 8];
    return (bits >> ((unsigned)medal % 8u) & 1u) != 0u;
}

/* ---- the trophy rule ------------------------------------------------------------------------------------------------ */

/**
 * The trophy rule of Rage Wars.
 * @param record The profile record.
 * @return True with all medals and all icons.
 */
bool Awards_RageWarsPlatinum(const uint8_t record[RECORD_BYTES]) {
    int medals = 0;
    for (int bit = 0; bit < BADGES_MEDAL_TOTAL; bit++) {
        medals += holds_medal(record, bit);
    }
    return medals == BADGES_MEDAL_TOTAL && record[RECORD_ICONS] >= BADGES_ICON_TOTAL;
}

/* ---- the data files ------------------------------------------------------------------------------------------------- */

/**
 * Copies words in capitals the menu font has.
 * @param out Receives them.
 * @param capacity Its bytes.
 * @param words The words.
 */
static void capitals(char *out, size_t capacity, const char *words) {
    Com_Text(out, capacity, "%s", words);
    for (char *at = out; *at != '\0'; at++) {
        const unsigned char byte = (unsigned char)*at;
        *at = byte >= ' ' && byte <= '~' ? (char)toupper(byte) : '?';
    }
}

/** Frees every data file. */
static void drop_games(void) {
    for (int i = 0; i < s_game_count; i++) {
        free(s_games[i].file);
        s_games[i] = (Game){0};
    }
    s_game_count = 0;
}

/**
 * Takes a data file when the contract accepts it.
 * @param id The game.
 * @param title What the pages call it.
 * @param file The bytes, which are copied.
 * @param size How many.
 * @return MOTECH_OK or the refusal, which is named on stderr.
 */
static int take_game(const char *id, const char *title, const void *file, size_t size) {
    int status = s_game_count < GAMES_MOST ? motech_achievement_load(s_catalog, id, file, size) : MOTECH_ERR_FULL;
    void *copy = status == MOTECH_OK ? malloc(size + 1) : nullptr;
    if (status == MOTECH_OK && copy == nullptr) {
        status = MOTECH_ERR_NOMEM;
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "awards: the achievements of %s are left out: %s\n", id, motech_status_name(status));
        return status;
    }
    memcpy(copy, file, size);
    Game *game = &s_games[s_game_count++];
    *game = (Game){.file = copy, .size = size};
    Com_Text(game->id, sizeof game->id, "%s", id);
    capitals(game->title, sizeof game->title, title);
    return MOTECH_OK;
}

/**
 * Reads the data file of a pack or a mod, data/<id>/achievements.json. Most have none.
 * @param id Its id.
 * @param title Its title.
 */
static void find_game(const char *id, const char *title) {
    char path[PATH_BYTES];
    void *file = nullptr;
    size_t size = 0;
    if (!Com_Format(path, sizeof path, "data/%s/achievements.json", id)) {
        return;
    }
    const int status = motech_vfs_read(Geometry_ModelsVfs(), path, &file, &size);
    if (status == MOTECH_OK) {
        (void)take_game(id, title, file, size); /* a refusal is named there and leaves the game out */
        motech_vfs_free(file);
    } else if (status != MOTECH_ERR_NOT_FOUND) {
        (void)fprintf(stderr, "awards: %s does not read: %s\n", path, motech_status_name(status));
    }
}

/**
 * Reads the files of the program, then those of the packs and of the mounted mod.
 * @return MOTECH_OK or the refusal of a file of the program.
 */
static int read_games(void) {
    size_t size = 0;
    const void *file = Builtin_Awards(k_ragewars, &size);
    drop_games();
    motech_achievements_close(s_catalog);
    int status = motech_achievements_open(s_fs, nullptr, &s_catalog);
    if (status == MOTECH_OK) {
        status = take_game(k_ragewars, "Rage Wars", file, size);
    }
    if (status == MOTECH_OK) {
        file = Builtin_Awards(k_port, &size);
        status = take_game(k_port, "Monkey Wars", file, size);
    }
    s_packs = Pack_AdditiveCount();
    for (size_t i = 0; status == MOTECH_OK && i < s_packs; i++) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        find_game(pack->id, pack->title);
    }
    if (status == MOTECH_OK && s_mod[0] != '\0') {
        find_game(s_mod, s_mounted_title);
    }
    return status;
}

/**
 * Says which mod is mounted.
 * @param id Its folder, empty or nullptr for none.
 * @param title What the player reads.
 */
void Awards_SetMod(const char *id, const char *title) {
    Com_Text(s_mounted, sizeof s_mounted, "%s", id != nullptr ? id : "");
    Com_Text(s_mounted_title, sizeof s_mounted_title, "%s", title != nullptr ? title : "");
    for (char *at = s_mounted; *at != '\0'; at++) {
        *at = (char)tolower((unsigned char)*at);
    }
}

/* ---- the profiles --------------------------------------------------------------------------------------------------- */

/**
 * Names the badge file a player had before all badges went to Player 1. The names of the cartridge are short and have no lower case.
 * A player with no name was the guest PLAYER1.
 * @param record The record of the player, or nullptr for the guest.
 * @param out Receives the path.
 * @return False for a path that is too long.
 */
static bool former_path(const Profile *record, char out[PATH_BYTES]) {
    char name[NAME_BYTES + 1] = "";
    for (size_t i = 0; record != nullptr && i < NAME_BYTES && record->name[i] != 0; i++) {
        const u8 letter = record->name[i];
        name[i] = isalnum(letter) ? (char)toupper(letter) : '_';
    }
    return Com_Format(out, PATH_BYTES, "%s/player-%s.json", s_folder, name[0] != '\0' ? name : "PLAYER1");
}

/**
 * Copies the badges Player 1 had under a name to the one file, once. That is the player at the first seat, else the one on the
 * Controller Pak of the first controller, else the guest. The file they came from stays as it is and is read no more.
 * @param path The file, which is not there yet.
 * @return False for badges that are there and could not be copied, so no empty file may take their place.
 */
static bool carry_over(const char *path) {
    static constexpr size_t MOST = (size_t)4 * 1024 * 1024;
    HonorsPlayer_Refresh();
    const Profile *seat = &g_localPlayerProfiles[PLAYER_ONE], *saved = HonorsPlayer_Record();
    const Profile *const players[] = {seat->name[0] != 0 ? seat : saved, saved, nullptr};
    for (size_t i = 0; i < sizeof players / sizeof players[0]; i++) {
        char before[PATH_BYTES];
        void *file = nullptr;
        size_t size = 0;
        if (!former_path(players[i], before) || s_fs->kind(s_fs->self, before) != MOTECH_FS_FILE) {
            continue;
        }
        int status = s_fs->read(s_fs->self, before, MOST, &file, &size);
        if (status == MOTECH_OK) {
            status = s_fs->write(s_fs->self, path, file, size);
            free(file);
        }
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: the badges of %s are not taken over: %s\n", before, motech_status_name(status));
        }
        return status == MOTECH_OK;
    }
    return true;
}

/** Closes the profile. */
static void close_store(void) {
    motech_achievements_close(s_store.all);
    s_store = (struct Store){0};
}

/**
 * Opens the profile with every data file and every service. A refusal is named on stderr.
 * @param path The file.
 */
static void open_store(const char *path) {
    const int opened = motech_achievements_open(s_fs, path, &s_store.all);
    if (opened != MOTECH_OK) {
        (void)fprintf(stderr, "awards: the profile %s is not used and stays as it is: %s\n", path, motech_status_name(opened));
        s_store.all = nullptr;
        return;
    }
    for (int i = 0; i < s_game_count; i++) {
        const int status = motech_achievement_load(s_store.all, s_games[i].id, s_games[i].file, s_games[i].size);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: the profile %s: %s\n", path, motech_status_name(status));
        }
    }
    for (size_t i = 0; i < s_sink_count; i++) {
        const int status = motech_achievement_add_sink(s_store.all, &s_sinks[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: a service is left out: %s\n", motech_status_name(status));
        }
    }
}

/**
 * Finds the profile of Player 1, whatever name the player goes by.
 * @return The profile, or nullptr for one that does not open.
 */
static MoTechAchievements *player_one(void) {
    char path[PATH_BYTES];
    if (s_fs == nullptr || s_store.tried) {
        return s_store.all;
    }
    s_store.tried = true;
    if (!Com_Format(path, sizeof path, "%s/player1.json", s_folder)) {
        (void)fprintf(stderr, "awards: the profile has a path that is too long\n");
        return nullptr;
    }
    if (s_fs->kind(s_fs->self, path) == MOTECH_FS_FILE || carry_over(path)) {
        open_store(path);
    }
    return s_store.all;
}

/**
 * Finds the profile a seat reports to.
 * @param player The seat.
 * @return The profile, or nullptr for every seat but the first.
 */
static MoTechAchievements *profile_of(int player) {
    return player == PLAYER_ONE ? player_one() : nullptr;
}

/**
 * Names a refused report. The unlock stands in memory and is written with the next one.
 * @param status The status of the report.
 */
static void name_refusal(int status) {
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "awards: a report is not written: %s\n", motech_status_name(status));
    }
}

/**
 * Reports a counter of a game for a player. Only Player 1 keeps one.
 * @param player The player.
 * @param game The game.
 * @param counter The counter.
 * @param value Its value.
 */
void Awards_Report(int player, const char *game, const char *counter, uint32_t value) {
    MoTechAchievements *all = profile_of(player);
    if (all != nullptr) {
        name_refusal(motech_achievement_report(all, game, counter, value));
    }
}

/**
 * Reports the medals of the cartridge and the trophy of a record, each medal under its own counter. What a player brings on a
 * Controller Pak the profile has never seen is taken over in silence and has no time. While a mod that changes the rules is active the
 * record belongs to that mod (PORT/PLAYER_STORE.H), and what is won there is no medal of the cartridge.
 * @param profile The record of Player 1, or nullptr for none.
 * @param ended A match has just ended, so the medals it gave are earned now.
 */
static void report_ragewars(const Profile *profile, bool ended) {
    MoTechAchievements *all = player_one();
    const uint8_t *record = (const uint8_t *)profile;
    if (all == nullptr || record == nullptr || Pack_GameplayMod() != nullptr) {
        return;
    }
    int (*const report)(MoTechAchievements *, const char *, const char *, uint32_t) =
        motech_achievement_counter(all, k_ragewars, "seen") != 0u ? motech_achievement_report : motech_achievement_adopt;
    motech_achievements_begin(all);
    for (int medal = 0; medal < BADGES_MEDAL_TOTAL; medal++) {
        char counter[16];
        const bool fresh = ended && G_ResultsNewMedal(PLAYER_ONE, medal);
        if (holds_medal(record, medal)) {
            Com_Text(counter, sizeof counter, "medal.%02d", medal + 1);
            name_refusal((fresh ? motech_achievement_report : report)(all, k_ragewars, counter, 1));
        }
    }
    name_refusal(report(all, k_ragewars, "icons", record[RECORD_ICONS]));
    name_refusal(report(all, k_ragewars, "platinum", Awards_RageWarsPlatinum(record) ? 1u : 0u));
    name_refusal(report(all, k_ragewars, "seen", 1));
    name_refusal(motech_achievements_commit(all));
}

/* ---- the badges ----------------------------------------------------------------------------------------------------- */

/**
 * Finds the game of an award.
 * @param id The id of the game.
 * @return The game, or nullptr for one that is not loaded.
 */
static const Game *game_of(const char *id) {
    for (int i = 0; i < s_game_count; i++) {
        if (strcmp(s_games[i].id, id) == 0) {
            return &s_games[i];
        }
    }
    return nullptr;
}

/**
 * Reads an award. The first achievements are the medals, which the pages know as the medals of the cartridge.
 * @param index The award, from 0.
 * @param out Receives it.
 * @return False past the last one.
 */
static bool award_at(int index, MoTechAchievement *out) {
    return index >= 0 && motech_achievement_at(s_catalog, (size_t)BADGES_MEDAL_TOTAL + (size_t)index, out, nullptr);
}

/**
 * Counts the awards beside the medals.
 * @return How many are loaded.
 */
static int award_count(void) {
    const size_t total = motech_achievement_total(s_catalog);
    return total > BADGES_MEDAL_TOTAL ? (int)(total - BADGES_MEDAL_TOTAL) : 0;
}

/** Takes the light out of the menus. */
static void drop_glow(void) {
    if (s_glow_shown) {
        (void)UI_ScreenImageRemove(HONORS_GLOW_KEY); /* its pixels outlive the menus */
        s_glow_shown = false;
    }
}

/**
 * Gives the menus a picture.
 * @param key Its key.
 * @param image The picture.
 * @return False for one they refuse, which is named on stderr.
 */
static bool add_image(const char *key, const MoTechImage *image) {
    const int status = UI_ScreenImageAdd(key, image);
    const bool shown = status == MOTECH_OK || status == MOTECH_ERR_EXISTS;
    if (!shown) {
        (void)fprintf(stderr, "awards: the menus refuse %s: %s\n", key, motech_status_name(status));
    }
    return shown;
}

/** Takes the badges out of the menus. No page that shows them is open. */
static void drop_badges(void) {
    for (int i = 0; i < s_badge_count * BADGE_PICTURES; i++) {
        const Badge *badge = &s_badges[i / BADGE_PICTURES];
        const char *key = i % BADGE_PICTURES == 0 ? badge->key : badge->locked_key;
        const int status = UI_ScreenImageRemove(key);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND && status != MOTECH_ERR_INVALID) {
            (void)fprintf(stderr, "awards: %s stays in the menus: %s\n", key, motech_status_name(status));
            return; /* the menus still read its pixels */
        }
    }
    drop_glow();
    free(s_badges);
    s_badges = nullptr;
    s_badge_count = 0;
}

/**
 * Draws the flat medal of an award. One with no picture, or with one that does not read, is the bare ball.
 * @param index The award.
 * @param badge Receives it.
 */
static void draw_badge(int index, Badge *badge) {
    MoTechAchievement award;
    Pack_Image picture = {0};
    Com_Text(badge->key, sizeof badge->key, "award/%d", index);
    Com_Text(badge->locked_key, sizeof badge->locked_key, "award/%d/locked", index);
    if (!award_at(index, &award)) {
        return;
    }
    if (award.badge != nullptr) {
        const int status = Builtin_ImageLoad(Geometry_ModelsVfs(), award.badge, &picture);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: the badge %s of %s does not read: %s\n", award.badge, award.id, motech_status_name(status));
        }
    }
    AwardArt_Medal(&picture, badge->pixels);
    memcpy(badge->locked, badge->pixels, sizeof badge->locked);
    AwardArt_Lock(badge->locked);
    Pack_ImageFree(&picture);
}

/** Draws the badges that are missing and gives the menus those they have not, as after a reload of their pictures. */
static void load_badges(void) {
    const int room = (UI_ASSETS_AWARDS - 1) / BADGE_PICTURES, count = award_count() < room ? award_count() : room; /* and the light */
    const MoTechImage glow = {.width = AWARD_ART_GLOW_SIDE, .height = AWARD_ART_GLOW_SIDE, .rgba = s_glow};
    AwardArt_Glow(s_glow);
    s_glow_shown = add_image(HONORS_GLOW_KEY, &glow);
    if (s_badges == nullptr && count > 0) {
        s_badges = calloc((size_t)count, sizeof *s_badges);
        if (s_badges == nullptr) {
            (void)fprintf(stderr, "awards: no memory for %d badges\n", count);
            return;
        }
        s_badge_count = count;
        for (int i = 0; i < count; i++) {
            draw_badge(i, &s_badges[i]);
        }
    }
    for (int i = 0; i < s_badge_count; i++) {
        const MoTechImage earned = {.width = AWARD_ART_WIDE, .height = AWARD_ART_HIGH, .rgba = s_badges[i].pixels};
        const MoTechImage locked = {.width = AWARD_ART_WIDE, .height = AWARD_ART_HIGH, .rgba = s_badges[i].locked};
        if (!add_image(s_badges[i].key, &earned) || !add_image(s_badges[i].locked_key, &locked)) {
            return;
        }
    }
}

bool Awards_Face(int index, bool held, AwardFace *out) {
    MoTechAchievement award;
    if (!award_at(index, &award)) {
        return false;
    }
    out->metal = held ? AwardArt_Metal(award.metal) : AWARD_METAL_DARK;
    const char *kind = held ? AWARD_ART_MEDAL : AWARD_ART_LOCKED;
    const char *picture = award.badge != nullptr ? award.badge : "";
    return Com_Format(out->picture, sizeof out->picture, "%s%s", kind, picture);
}

/**
 * Loads the 3D model of an award.
 * @param index The award.
 * @param out Receives the model.
 * @return MOTECH_OK or the refusal of the load.
 */
int Awards_LoadModel(int index, Pack_Model *out) {
    MoTechAchievement award;
    AwardFace face;
    *out = (Pack_Model){0};
    if (!award_at(index, &award)) {
        return MOTECH_ERR_NOT_FOUND;
    }
    if (award.model != nullptr) {
        return Builtin_ModelLoad(Geometry_ModelsVfs(), award.model, out);
    }
    return Awards_Face(index, true, &face) ? AwardArt_Coin(Geometry_ModelsVfs(), &face, 1, out) : MOTECH_ERR_INVALID;
}

/* ---- what the pages read -------------------------------------------------------------------------------------------- */

/**
 * Counts the awards the pages show: those that have a badge.
 * @return How many.
 */
static int shown_count(void) {
    return s_badge_count;
}

/**
 * Gives the time and the day of an unlock.
 * @param state The unlock.
 * @return Both, with nothing in them for one that is locked or has no time.
 */
static HonorsWhen when_of(const MoTechAchievementState *state) {
    static const char *const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    HonorsWhen when = {.at = state->when};
    const time_t seconds = (time_t)state->when;
    struct tm day = {0};
#ifdef _WIN32
    const bool known = state->when > 0 && localtime_s(&day, &seconds) == 0;
#else
    const bool known = state->when > 0 && localtime_r(&seconds, &day) != nullptr;
#endif
    if (known) {
        Com_Text(when.day, sizeof when.day, "%s %d", months[day.tm_mon], day.tm_mday);
    }
    return when;
}

/**
 * Reads a medal of the cartridge. One that was earned stays earned, whatever name Player 1 goes by now.
 * @param medal The medal.
 * @return Whether it is earned, with the time and the day. One that came with a Controller Pak has none.
 */
static HonorsMedal read_medal(int medal) {
    MoTechAchievementState state = {0};
    /* With no profile nothing is earned. The medals are the first achievements. */
    (void)motech_achievement_at(player_one(), (size_t)medal, nullptr, &state);
    return (HonorsMedal){.held = state.unlocked, .when = when_of(&state)};
}

/**
 * Notes that PLAYER AWARDS opens.
 * @return When that was the last time, 0 for never.
 */
static int64_t visit_awards(void) {
    MoTechAchievements *all = player_one();
    const int64_t before = motech_achievement_counter(all, k_port, k_opened);
    if (all != nullptr) {
        name_refusal(motech_achievement_report(all, k_port, k_opened, (uint32_t)time(nullptr)));
    }
    return before;
}

/**
 * Reads the career counters of Player 1.
 * @param out Receives them.
 */
static void read_career(HonorsCareer *out) {
    Career_Read(player_one(), out);
}

void Awards_ModeRecord(int player, int type, MatchRecord *out) {
    Career_ReadMode(profile_of(player), type, out);
}

/**
 * Tells how many icons of the 36 the trophy asks for Player 1 has.
 * @param out Receives the words.
 */
static void count_icons(char out[HONORS_NAME_BYTES]) {
    const uint32_t icons = motech_achievement_counter(player_one(), k_ragewars, "icons"), most = BADGES_ICON_TOTAL;
    Com_Text(out, HONORS_NAME_BYTES, "%u OF %u ICONS", icons < most ? icons : most, most);
}

/**
 * Reads an award for the pages.
 * @param index The award.
 * @param out Receives it.
 * @return False past the last one.
 */
static bool read_award(int index, HonorsAward *out) {
    MoTechAchievement award;
    MoTechAchievementState state = {0};
    if (index >= s_badge_count || !award_at(index, &award)) {
        return false;
    }
    /* With no profile nothing is earned. */
    (void)motech_achievement_at(player_one(), (size_t)BADGES_MEDAL_TOTAL + (size_t)index, nullptr, &state);
    const Game *game = game_of(award.game);
    *out = (HonorsAward){.held = state.unlocked, .when = when_of(&state)};
    capitals(out->name, sizeof out->name, award.name);
    capitals(out->goal, sizeof out->goal, award.goal);
    Com_Text(out->owner, sizeof out->owner, "%s", game != nullptr ? game->title : "");
    Com_Text(out->picture, sizeof out->picture, "%s", s_badges[index].key);
    Com_Text(out->locked, sizeof out->locked, "%s", s_badges[index].locked_key);
    if (strcmp(award.id, k_platinum) == 0) {
        count_icons(out->count);
    }
    return true;
}

/* ---- a finished match ----------------------------------------------------------------------------------------------- */

/** What a finished match was. */
typedef struct Finished {
    char games[2][PACK_ID_BYTES]; /* the games it counts for, empty for none */
    int fighters, humans;
} Finished;

/**
 * Finds the games a match of a player counts for: the pack of the arena and that of the fighter, else the mounted mod, else Rage
 * Wars.
 * @param record The seat of the player.
 * @param games Receives up to two ids.
 */
static void games_of(const Shared_PlayerSettingsRecord *record, char games[2][PACK_ID_BYTES]) {
    const Pack_Arena *arena = g_selectedLevelId >= PACK_LEVEL_FIRST ? Pack_ArenaByLevel((uint32_t)g_selectedLevelId) : nullptr;
    const int number = Fighter_Number(record);
    const Pack_Character *fighter = number >= PACK_CHARACTER_FIRST ? Pack_CastByNumber(number) : nullptr;
    const char *base = s_mod[0] != '\0' ? s_mod : k_ragewars;
    Com_Text(games[0], PACK_ID_BYTES, "%s", arena != nullptr ? arena->pack : base);
    Com_Text(games[1], PACK_ID_BYTES, "%s", fighter != nullptr && strcmp(fighter->pack, games[0]) != 0 ? fighter->pack : "");
}

/**
 * Counts the games a player has won a match in.
 * @param all The profile.
 * @return How many of the loaded games.
 */
static uint32_t games_won(const MoTechAchievements *all) {
    uint32_t won = 0;
    for (int i = 0; i < s_game_count; i++) {
        won += motech_achievement_counter(all, s_games[i].id, "match.wins") > 0u;
    }
    return won;
}

/**
 * Reports a match for Player 1: its counters under each game it counts for, and those of the port.
 * @param match The match.
 * @param won The player won it.
 */
static void report_match(const Finished *match, bool won) {
    MoTechAchievements *all = player_one();
    char games[2][PACK_ID_BYTES];
    if (all == nullptr) {
        return;
    }
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[PLAYER_ONE];
    const uint32_t kills = record->score > 0 ? (uint32_t)record->score : 0u;
    const struct {
        const char *counter;
        uint32_t by;
    } counts[] = {{"match.played", 1u}, {"match.wins", (uint32_t)won}, {"match.kills", kills}};
    games_of(record, games);
    motech_achievements_begin(all);
    for (int i = 0; i < 2; i++) {
        for (size_t at = 0; games[i][0] != '\0' && at < sizeof counts / sizeof counts[0]; at++) {
            name_refusal(motech_achievement_count(all, games[i], counts[at].counter, counts[at].by));
        }
    }
    name_refusal(motech_achievement_report(all, k_port, "match.fighters", (uint32_t)match->fighters));
    name_refusal(motech_achievement_report(all, k_port, "match.humans", (uint32_t)match->humans));
    name_refusal(motech_achievement_report(all, k_port, "match.online", Net_GameInMatch() ? 1u : 0u));
    name_refusal(motech_achievement_report(all, k_port, "games.won", games_won(all)));
    name_refusal(Career_AddMatch(all, PLAYER_ONE, won));
    name_refusal(motech_achievements_commit(all));
}

/**
 * Hands the results screen what a match brought Player 1. The medals of the cartridge stand there by its own rules.
 */
static void show_new(void) {
    static char keys[RESULTS_MAX_MEDALS][HONORS_KEY_BYTES];
    MoTechAchievements *all = player_one();
    size_t index = 0;
    int count = 0;
    while (all != nullptr && motech_achievement_take_notice(all, &index)) {
        const int award = (int)index - BADGES_MEDAL_TOTAL;
        if (award >= 0 && award < s_badge_count && count < RESULTS_MAX_MEDALS) {
            Com_Text(keys[count++], HONORS_KEY_BYTES, "%s", s_badges[award].key);
        }
    }
    G_ResultsSetAwards(PLAYER_ONE, count, keys);
}

/**
 * Reports the finished match when Player 1 was in it and gives the results screen the badges it brought. The other players play for
 * the match alone.
 */
void Awards_MatchEnd(void) {
    Finished match = {0};
    const bool trial = g_gameSettings.controllerMode != 0;
    if (s_fs == nullptr) {
        return;
    }
    const int winner = trial ? -1 : G_ResultsWinner(); /* a trial is won by its goal and has no ranking */
    load_badges();
    for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        match.fighters += record->enabled == 1;
        match.humans += i < AWARDS_PLAYERS && record->enabled == 1 && record->locked == 0;
    }
    for (int player = 0; player < AWARDS_PLAYERS; player++) {
        G_ResultsSetAwards(player, 0, nullptr);
    }
    const Shared_PlayerSettingsRecord *first = &g_gameSettings.playerSettings[PLAYER_ONE];
    if (first->enabled == 1 && first->locked == 0) {
        const Profile *profile = &g_localPlayerProfiles[PLAYER_ONE];
        report_match(&match, trial ? g_gameSettings.counters.humanWon == 1 : winner == PLAYER_ONE);
        report_ragewars(profile, true);
        HonorsPlayer_Set(profile);
        show_new();
    }
}

/* ---- the start and the end ------------------------------------------------------------------------------------------ */

/**
 * Gives a service a place in the profile.
 * @param sink The service.
 * @return MOTECH_OK or why it is refused.
 */
int Awards_AddSink(const MoTechAchievementSink *sink) {
    if (s_sink_count == MOTECH_ACHIEVEMENT_SINKS) {
        return MOTECH_ERR_FULL;
    }
    const int status = s_store.all != nullptr ? motech_achievement_add_sink(s_store.all, sink) : MOTECH_OK;
    if (status == MOTECH_OK) {
        s_sinks[s_sink_count++] = *sink;
    }
    return status;
}

/**
 * Reads what changed, takes the medals over and loads the badges for the menus.
 */
void Awards_Prepare(void) {
    if (s_fs == nullptr) {
        return;
    }
    if (s_packs != Pack_AdditiveCount() || strcmp(s_mod, s_mounted) != 0) {
        close_store();
        drop_badges();
        Com_Text(s_mod, sizeof s_mod, "%s", s_mounted);
        (void)read_games(); /* a refused file is named there */
        HonorsPlayer_Clear(); /* the record of the last match may be that of the mod before */
        HonorsPlayer_Refresh();
    }
    report_ragewars(HonorsPlayer_Record(), false);
    load_badges();
}

/**
 * Reads the data files and hands the awards to the pages.
 * @param folder The folder of the profiles.
 * @param fs The file seam.
 * @return MOTECH_OK or the refusal of a file of the program.
 */
int Awards_Boot(const char *folder, const MoTechFs *fs) {
    static const HonorsSource source = {
        .count = shown_count, .read = read_award, .medal = read_medal, .visit = visit_awards, .career = read_career};
    s_fs = fs;
    Com_Text(s_folder, sizeof s_folder, "%s", folder);
    Com_Text(s_mod, sizeof s_mod, "%s", s_mounted);
    const int status = read_games();
    if (status != MOTECH_OK) {
        s_fs = nullptr;
        return status;
    }
    Honors_SetSource(&source);
    return MOTECH_OK;
}

/**
 * Lets go of the profile.
 */
void Awards_Shutdown(void) {
    Honors_SetSource(nullptr);
    close_store();
    HonorsPlayer_Clear();
    drop_badges();
    drop_games();
    motech_achievements_close(s_catalog);
    s_catalog = nullptr;
    s_sink_count = 0;
    s_fs = nullptr;
}
