/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The profiles of the local players, the data files of the games, packs and mods, and what a finished match reports.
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
#include "PORT/HONORS_ROSTER.H"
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
/** When a player opened PLAYER AWARDS last, in seconds since 1970. It is kept as a counter, since a counter keeps its highest value. */
static const char k_opened[] = "awards.last_opened_at";

/** One data file. */
typedef struct Game {
    char id[PACK_ID_BYTES];
    char title[HONORS_NAME_BYTES]; /* what the pages call it, in capitals */
    void *file;
    size_t size;
} Game;

/** One open profile. Two seats with the same player share it. */
typedef struct Store {
    char path[PATH_BYTES];
    MoTechAchievements *all;
} Store;

/** The flat badge of an award, which the menus borrow. */
typedef struct Badge {
    char key[HONORS_KEY_BYTES];
    uint8_t pixels[AWARD_ART_BYTES];
} Badge;

static const MoTechFs *s_fs;
static char s_folder[PATH_BYTES];
static Game s_games[GAMES_MOST];
static int s_game_count;
static size_t s_packs;                /* the packs that were read */
static char s_mod[PACK_ID_BYTES];     /* the mod that was read, empty for none */
static char s_mounted[PACK_ID_BYTES]; /* the mod that is mounted, and what the player reads for it */
static char s_mounted_title[HONORS_NAME_BYTES];
/** A store for each seat and one for the player the pages of HONORS show. */
enum { SHOWN_SLOT = AWARDS_PLAYERS, STORE_SLOTS };
static Store s_stores[STORE_SLOTS];
static int s_store_of[] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
static_assert(sizeof s_store_of / sizeof s_store_of[0] == STORE_SLOTS, "every slot starts with no profile");
static MoTechAchievementSink s_sinks[MOTECH_ACHIEVEMENT_SINKS];
static size_t s_sink_count;
static MoTechAchievements *s_catalog; /* every award with no player, for its words */
static Badge *s_badges;
static uint8_t s_glow[AWARD_ART_BYTES], s_locked[AWARD_ART_LOCKED_BYTES];
/** The pictures all awards share: the light behind a new one and the padlock of one that is not earned. */
static struct Shared {
    const char *key;
    void (*draw)(uint8_t *out);
    uint8_t *pixels;
    uint32_t side;
    bool shown;
} s_shared[] = {
    {.key = HONORS_GLOW_KEY, .draw = AwardArt_Glow, .pixels = s_glow, .side = AWARD_ART_SIDE},
    {.key = HONORS_LOCKED_KEY, .draw = AwardArt_Locked, .pixels = s_locked, .side = AWARD_ART_LOCKED_SIDE},
};
constexpr int SHARED_COUNT = sizeof s_shared / sizeof s_shared[0];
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
 * Names the profile file of a player after the player. The names of the cartridge are short and have no lower case. A seat with no
 * name is the guest of that seat and has the file of PLAYER and its number: Player_InitializeProfileSlot gives a guest that name.
 * @param record The record of the player.
 * @param number The number of the seat or of the place in the list of HONORS, from 0.
 * @param out Receives the path.
 * @return False for a path that is too long, which is named on stderr.
 */
static bool profile_path(const Profile *record, int number, char out[PATH_BYTES]) {
    char name[NAME_BYTES + 1] = "";
    const u8 *held = record->name;
    for (size_t i = 0; i < NAME_BYTES && held[i] != 0; i++) {
        name[i] = isalnum(held[i]) ? (char)toupper(held[i]) : '_';
    }
    const bool named = name[0] != '\0' || Com_Format(name, sizeof name, "PLAYER%d", number + 1);
    if (!named || !Com_Format(out, PATH_BYTES, "%s/player-%s.json", s_folder, name)) {
        (void)fprintf(stderr, "awards: the profile of player %d has a path that is too long\n", number + 1);
        return false;
    }
    return true;
}

/**
 * Closes a profile.
 * @param store The profile.
 */
static void close_store(Store *store) {
    motech_achievements_close(store->all);
    *store = (Store){0};
}

/** Closes every profile. */
static void close_stores(void) {
    for (int i = 0; i < STORE_SLOTS; i++) {
        close_store(&s_stores[i]);
        s_store_of[i] = -1;
    }
}

/**
 * Opens a profile with every data file and every service.
 * @param store Receives it.
 * @param path The file.
 * @return True for an open profile. A refusal is named on stderr.
 */
static bool open_store(Store *store, const char *path) {
    Com_Text(store->path, sizeof store->path, "%s", path);
    const int opened = motech_achievements_open(s_fs, path, &store->all);
    if (opened != MOTECH_OK) {
        (void)fprintf(stderr, "awards: the profile %s is not used and stays as it is: %s\n", path, motech_status_name(opened));
        return false;
    }
    for (int i = 0; i < s_game_count; i++) {
        const int status = motech_achievement_load(store->all, s_games[i].id, s_games[i].file, s_games[i].size);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: the profile %s: %s\n", path, motech_status_name(status));
        }
    }
    for (size_t i = 0; i < s_sink_count; i++) {
        const int status = motech_achievement_add_sink(store->all, &s_sinks[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: a service is left out: %s\n", motech_status_name(status));
        }
    }
    return true;
}

/**
 * Finds the profile of a file in a slot, which opens when the slot had another file before.
 * @param slot A seat or SHOWN_SLOT.
 * @param path The file.
 * @return The profile, or nullptr for one that does not open.
 */
static MoTechAchievements *profile_at(int slot, const char *path) {
    const int now = s_store_of[slot];
    if (now >= 0 && strcmp(s_stores[now].path, path) == 0) {
        return s_stores[now].all;
    }
    s_store_of[slot] = -1;
    int free_place = -1;
    for (int i = 0; i < STORE_SLOTS; i++) {
        bool used = false;
        for (int other = 0; other < STORE_SLOTS; other++) {
            used = used || s_store_of[other] == i;
        }
        if (used && strcmp(s_stores[i].path, path) == 0) {
            s_store_of[slot] = i; /* another slot has the same player */
            return s_stores[i].all;
        }
        free_place = used ? free_place : i;
    }
    /* The slots never use more profiles than there are slots, so one is free. */
    Store *store = &s_stores[free_place];
    close_store(store);
    s_store_of[slot] = free_place;
    (void)open_store(store, path); /* one that does not open stays without a profile until the slot changes */
    return store->all;
}

/**
 * Finds the profile of a seat.
 * @param player The seat.
 * @return The profile, or nullptr for one that does not open.
 */
static MoTechAchievements *profile_of(int player) {
    char path[PATH_BYTES];
    const bool player_in_range = player >= 0 && player < AWARDS_PLAYERS;
    if (s_fs == nullptr || !player_in_range || !profile_path(&g_localPlayerProfiles[player], player, path)) {
        return nullptr;
    }
    return profile_at(player, path);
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
 * Reports a counter of a game for a player.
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
 * @param all The profile, or nullptr for none.
 * @param profile The record.
 * @param player The seat of a match that has just ended, so the medals it gave are earned now, or -1.
 */
static void report_ragewars(MoTechAchievements *all, const Profile *profile, int player) {
    const uint8_t *record = (const uint8_t *)profile;
    if (all == nullptr || Pack_GameplayMod() != nullptr) {
        return;
    }
    int (*const report)(MoTechAchievements *, const char *, const char *, uint32_t) =
        motech_achievement_counter(all, k_ragewars, "seen") != 0u ? motech_achievement_report : motech_achievement_adopt;
    motech_achievements_begin(all);
    for (int medal = 0; medal < BADGES_MEDAL_TOTAL; medal++) {
        char counter[16];
        const bool fresh = player >= 0 && G_ResultsNewMedal(player, medal);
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

/**
 * Finds the profile of the player the pages of HONORS show. One that comes up takes over what the record holds.
 * @param player The place in the list of HONORS.
 * @return The profile, or nullptr for no player there or a profile that does not open.
 */
static MoTechAchievements *shown_profile(int player) {
    char path[PATH_BYTES];
    const Profile *record = G_HonorsRecord(player);
    if (s_fs == nullptr || record == nullptr || !profile_path(record, player, path)) {
        return nullptr;
    }
    const int before = s_store_of[SHOWN_SLOT];
    const bool stays = before >= 0 && strcmp(s_stores[before].path, path) == 0;
    MoTechAchievements *all = profile_at(SHOWN_SLOT, path);
    if (!stays) {
        report_ragewars(all, record, -1);
    }
    return all;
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

/** Takes the pictures all awards share out of the menus. */
static void drop_shared(void) {
    for (int i = 0; i < SHARED_COUNT; i++) {
        if (s_shared[i].shown) {
            (void)UI_ScreenImageRemove(s_shared[i].key); /* its pixels outlive the menus */
            s_shared[i].shown = false;
        }
    }
}

/** Gives the menus the pictures all awards share when they have them not. */
static void load_shared(void) {
    for (int i = 0; i < SHARED_COUNT; i++) {
        struct Shared *shared = &s_shared[i];
        const MoTechImage image = {.width = shared->side, .height = shared->side, .rgba = shared->pixels};
        shared->draw(shared->pixels);
        const int status = UI_ScreenImageAdd(shared->key, &image);
        shared->shown = status == MOTECH_OK || status == MOTECH_ERR_EXISTS;
        if (!shared->shown) {
            (void)fprintf(stderr, "awards: the menus refuse %s: %s\n", shared->key, motech_status_name(status));
        }
    }
}

/** Takes the badges out of the menus. No page that shows them is open. */
static void drop_badges(void) {
    for (int i = 0; i < s_badge_count; i++) {
        const int status = UI_ScreenImageRemove(s_badges[i].key);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND && status != MOTECH_ERR_INVALID) {
            (void)fprintf(stderr, "awards: %s stays in the menus: %s\n", s_badges[i].key, motech_status_name(status));
            return; /* the menus still read its pixels */
        }
    }
    drop_shared();
    free(s_badges);
    s_badges = nullptr;
    s_badge_count = 0;
}

/**
 * Draws the flat badge of an award. One with no picture, or with one that does not read, is the bare plate.
 * @param index The award.
 * @param badge Receives it.
 */
static void draw_badge(int index, Badge *badge) {
    MoTechAchievement award;
    Pack_Image picture = {0};
    Com_Text(badge->key, sizeof badge->key, "award/%d", index);
    if (!award_at(index, &award)) {
        return;
    }
    if (award.badge != nullptr) {
        const int status = Builtin_ImageLoad(Geometry_ModelsVfs(), award.badge, &picture);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "awards: the badge %s of %s does not read: %s\n", award.badge, award.id, motech_status_name(status));
        }
    }
    AwardArt_Draw(AwardArt_Metal(award.metal), &picture, badge->pixels);
    Pack_ImageFree(&picture);
}

/** Draws the badges that are missing and gives the menus those they have not, as after a reload of their pictures. */
static void load_badges(void) {
    const int room = UI_ASSETS_AWARDS - SHARED_COUNT, count = award_count() < room ? award_count() : room;
    load_shared();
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
        const MoTechImage image = {.width = AWARD_ART_SIDE, .height = AWARD_ART_SIDE, .rgba = s_badges[i].pixels};
        const int status = UI_ScreenImageAdd(s_badges[i].key, &image);
        if (status != MOTECH_OK && status != MOTECH_ERR_EXISTS) {
            (void)fprintf(stderr, "awards: the menus refuse %s: %s\n", s_badges[i].key, motech_status_name(status));
            return;
        }
    }
}

/**
 * Loads the 3D model of an award.
 * @param index The award.
 * @param out Receives the model.
 * @return MOTECH_OK or the refusal of the load.
 */
int Awards_LoadModel(int index, Pack_Model *out) {
    MoTechAchievement award;
    *out = (Pack_Model){0};
    if (!award_at(index, &award)) {
        return MOTECH_ERR_NOT_FOUND;
    }
    if (award.model != nullptr) {
        return Builtin_ModelLoad(Geometry_ModelsVfs(), award.model, out);
    }
    return AwardArt_Plate(Geometry_ModelsVfs(), AwardArt_Metal(award.metal), award.badge, out);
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
 * Tells when a player earned a medal of the cartridge.
 * @param player The player.
 * @param medal The medal.
 * @return The time and the day, nothing for one that came with a Controller Pak.
 */
static HonorsWhen medal_when(int player, int medal) {
    MoTechAchievementState state = {0};
    /* A player with no profile has no times. The medals are the first achievements. */
    (void)motech_achievement_at(shown_profile(player), (size_t)medal, nullptr, &state);
    return when_of(&state);
}

/**
 * Notes that a player opens PLAYER AWARDS.
 * @param player The player.
 * @return When that was the last time, 0 for never.
 */
static int64_t visit_awards(int player) {
    MoTechAchievements *all = shown_profile(player);
    const int64_t before = motech_achievement_counter(all, k_port, k_opened);
    if (all != nullptr) {
        name_refusal(motech_achievement_report(all, k_port, k_opened, (uint32_t)time(nullptr)));
    }
    return before;
}

/**
 * Reads the career counters of a player.
 * @param player The player.
 * @param out Receives them.
 */
static void read_career(int player, HonorsCareer *out) {
    Career_Read(shown_profile(player), out);
}

void Awards_ModeRecord(int player, int type, MatchRecord *out) {
    Career_ReadMode(profile_of(player), type, out);
}

/**
 * Reads an award of a player for the pages.
 * @param player The player.
 * @param index The award.
 * @param out Receives it.
 * @return False past the last one.
 */
static bool read_award(int player, int index, HonorsAward *out) {
    MoTechAchievement award;
    MoTechAchievementState state = {0};
    if (index >= s_badge_count || !award_at(index, &award)) {
        return false;
    }
    /* A player with no profile has earned nothing. */
    (void)motech_achievement_at(shown_profile(player), (size_t)BADGES_MEDAL_TOTAL + (size_t)index, nullptr, &state);
    const Game *game = game_of(award.game);
    *out = (HonorsAward){.held = state.unlocked, .when = when_of(&state)};
    capitals(out->name, sizeof out->name, award.name);
    capitals(out->goal, sizeof out->goal, award.goal);
    Com_Text(out->owner, sizeof out->owner, "%s", game != nullptr ? game->title : "");
    Com_Text(out->picture, sizeof out->picture, "%s", s_badges[index].key);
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
 * Reports a match for one player: its counters under each game it counts for, and those of the port.
 * @param player The player.
 * @param match The match.
 * @param won The player won it.
 */
static void report_match(int player, const Finished *match, bool won) {
    MoTechAchievements *all = profile_of(player);
    char games[2][PACK_ID_BYTES];
    if (all == nullptr) {
        return;
    }
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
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
    name_refusal(Career_AddMatch(all, player, won));
    name_refusal(motech_achievements_commit(all));
}

/**
 * Hands the results screen what a match brought a player. The medals of the cartridge stand there by its own rules.
 * @param player The player.
 */
static void show_new(int player) {
    static char keys[RESULTS_MAX_MEDALS][HONORS_KEY_BYTES];
    MoTechAchievements *all = profile_of(player);
    size_t index = 0;
    int count = 0;
    while (all != nullptr && motech_achievement_take_notice(all, &index)) {
        const int award = (int)index - BADGES_MEDAL_TOTAL;
        if (award >= 0 && award < s_badge_count && count < RESULTS_MAX_MEDALS) {
            Com_Text(keys[count++], HONORS_KEY_BYTES, "%s", s_badges[award].key);
        }
    }
    G_ResultsSetAwards(player, count, keys);
}

/**
 * Reports the finished match for every human in it and gives the results screen the badges it brought.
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
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
        if (record->enabled == 1 && record->locked == 0) {
            report_match(player, &match, trial ? g_gameSettings.counters.humanWon == 1 : winner == player);
            report_ragewars(profile_of(player), &g_localPlayerProfiles[player], player);
            show_new(player);
        } else {
            G_ResultsSetAwards(player, 0, nullptr);
        }
    }
}

/* ---- the start and the end ------------------------------------------------------------------------------------------ */

/**
 * Gives a service a place in every profile.
 * @param sink The service.
 * @return MOTECH_OK or why it is refused.
 */
int Awards_AddSink(const MoTechAchievementSink *sink) {
    if (s_sink_count == MOTECH_ACHIEVEMENT_SINKS) {
        return MOTECH_ERR_FULL;
    }
    int status = MOTECH_OK;
    for (int i = 0; status == MOTECH_OK && i < STORE_SLOTS; i++) {
        status = s_stores[i].all != nullptr ? motech_achievement_add_sink(s_stores[i].all, sink) : MOTECH_OK;
    }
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
        close_stores();
        drop_badges();
        Com_Text(s_mod, sizeof s_mod, "%s", s_mounted);
        (void)read_games(); /* a refused file is named there */
    }
    for (int player = 0; player < AWARDS_PLAYERS; player++) {
        report_ragewars(profile_of(player), &g_localPlayerProfiles[player], -1);
    }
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
        .count = shown_count, .read = read_award, .medal = medal_when, .visit = visit_awards, .career = read_career};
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
 * Lets go of the profiles.
 */
void Awards_Shutdown(void) {
    Honors_SetSource(nullptr);
    close_stores();
    drop_badges();
    drop_games();
    motech_achievements_close(s_catalog);
    s_catalog = nullptr;
    s_sink_count = 0;
    s_fs = nullptr;
}
