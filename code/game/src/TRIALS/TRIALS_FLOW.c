/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The way through a Trials run and the saves of its players.
 */
#include "TRIALS/TRIALS_FLOW.H"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PLAYER_STORE.H"
#include "PORT/QUICKMATCH.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_ITEMS.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_cast.h"
#include "assets/pack_unlock.h"
#include "motech/rng.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "sys/sys_cvars.h"
#include "sys/sys_public.h"
#include "trials/trials_boss.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trial_map.h"
#include "ui/ui_screen.h"

extern struct Model *Scene_FindActorDefinition(Shared_World *world, s32 kind, s32 character);
extern void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);
extern void Random_NameSeat(Shared_PlayerSettingsRecord *player);
extern void Random_SetSelectedStage(s32 kind, s32 level);

/** The seats with a profile and the bytes of a name on the map. */
enum { NAME_BYTES = 64 };
/** Definition class of a playable character in the world, and the weapon slots it lists. */
enum { CHARACTER_CLASS = 11, CHARACTER_SLOTS = 8 };
/** The ticks of the match clock in a second. */
static constexpr float CLOCK_TICKS = 15.0f;
/** The reward codes of the cartridge start here. A code is also the id of its model. */
enum { REWARD_BASE = 5000, REWARD_NONE = -1, REWARD_LIFE = REWARD_BASE + 1 };

static TrialsRun s_run;
static TrialsCampaign s_campaign; /* the Trial of the run */
static int s_seat[TRIALS_RUN_SEATS]; /* the settings record of each player of the run */
static int s_best; /* the highest floor an earlier run of the fighter came to on this map, 0 for none */

/** The reward code of the cartridge each weapon has, 0 for none. */
static const uint8_t k_weapon_codes[TRIALS_WEAPONS] = {
    [1] = 33, [4] = 3, [5] = 31, [6] = 11, [7] = 7, [8] = 18, [9] = 26, [10] = 15, [11] = 37, [12] = 14, [13] = 25, [14] = 5, [15] = 19};

/* ---- the saves --------------------------------------------------------------------------------------------------------- */

/**
 * Writes a save and names a refusal. The game goes on: the save is written again with the next step.
 * @param save The save, or nullptr for none.
 */
static void write_save(const PlayerSave *save) {
    const int status = save != nullptr ? PlayerSave_Write(save) : MOTECH_OK;
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "trials: the save is not written: %s\n", motech_status_name(status));
    }
}

/** Keeps the run in the save of the first player. */
static void keep_run(void) {
    PlayerSave *save = PlayerStore_Save(s_seat[0]);
    if (save == nullptr) {
        return;
    }
    const int status = PlayerSave_PutRun(save, &s_run);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "trials: the run is not kept: %s\n", motech_status_name(status));
        return;
    }
    write_save(save);
}

/**
 * Answers whether the first player finished an unlock step of a pack.
 * @param user Unused.
 * @param pack The id of the pack.
 * @param step The id of the step.
 * @return True when it is so.
 */
static bool step_done(void *user, const char *pack, const char *step) {
    (void)user;
    const PlayerSave *save = PlayerStore_Save(0);
    return save != nullptr && PlayerSave_StepDone(save, pack, step);
}

/**
 * Reads the Trials of the packs and says where the saves are. The boot calls it once, after the packs are mounted.
 * @param folder The folder of the saves, <user>/saves.
 * @param fs The file seam, which outlives the game.
 * @return MOTECH_OK or the refusal of the maps.
 */
int TrialsFlow_Boot(const char *folder, const MoTechFs *fs) {
    PlayerStore_Open(folder, fs);
    Pack_UnlockProgress(step_done, nullptr);
    return Trials_AuthoredOpen();
}

/** Lets go of the maps and the saves. */
void TrialsFlow_Shutdown(void) {
    Pack_UnlockProgress(nullptr, nullptr);
    PlayerStore_Close();
    s_run.phase = TRIALS_PHASE_NONE;
    Trials_AuthoredClose();
}

/* ---- the players ------------------------------------------------------------------------------------------------------- */

/**
 * The run in play, or nullptr.
 * @return The run in play, or nullptr.
 */
TrialsRun *TrialsFlow_Run(void) {
    return s_run.phase != TRIALS_PHASE_NONE ? &s_run : nullptr;
}

/**
 * Finds the settings of a player of the run.
 * @param seat The seat of the run, 0 or 1.
 * @return The settings record.
 */
Shared_PlayerSettingsRecord *TrialsFlow_Seat(int seat) {
    return &g_gameSettings.playerSettings[s_seat[seat]];
}

/**
 * Finds the map of a Trial.
 * @param campaign The Trial.
 * @return The map, or nullptr for a Trial with none.
 */
static const TrialsProvider *map_of(const TrialsCampaign *campaign) {
    if (strcmp(campaign->graph, TRIALS_ENDLESS_KEY) == 0) {
        return Trials_Endless();
    }
    return campaign->graph[0] != '\0' ? Trials_AuthoredFind(campaign->graph) : nullptr;
}

/**
 * Writes down the fighter of a seat as the run starts.
 * @param record The seat.
 * @param kit Receives the fighter and its first two weapons.
 */
static void read_kit(const Shared_PlayerSettingsRecord *record, TrialsKit *kit) {
    const struct Model *model = Scene_FindActorDefinition(&g_world, CHARACTER_CLASS, record->character);
    const int number = Fighter_Number(record);

    *kit = (TrialsKit){.melee = 0, .ranged = TRIALS_NO_WEAPON, .fixed = Equip_IsFixed(record->character), .bot = record->partner != PARTNER_NONE};
    if (number >= PACK_CHARACTER_FIRST) {
        Com_Text(kit->fighter, sizeof kit->fighter, "%s", Pack_CastName(number));
    } else {
        Com_Text(kit->fighter, sizeof kit->fighter, "base:%d", number);
    }
    for (int slot = 0; model != nullptr && slot < CHARACTER_SLOTS && kit->ranged == TRIALS_NO_WEAPON; slot++) {
        const s32 weapon = Weapon_IndexOfModelId(model->slots[slot]);
        if (weapon > 0 && weapon < TRIALS_WEAPONS) {
            kit->ranged = (int8_t)weapon;
        }
    }
}

/**
 * Finds the number of a fighter by the name a run keeps.
 * @param fighter "base:<number>" or "<pack>:<character>".
 * @return The number, or -1 for a fighter that is gone.
 */
static int fighter_number(const char *fighter) {
    enum { BASE_LAST = 18, PREFIX = 5, TEN = 10 };
    if (strncmp(fighter, "base:", PREFIX) == 0) {
        char *end = nullptr;
        const long base = strtol(fighter + PREFIX, &end, TEN);
        const bool whole = end != fighter + PREFIX && *end == '\0';
        return whole && base >= 0 && base <= BASE_LAST ? (int)base : -1;
    }
    const int number = Pack_CastFind(fighter);
    const Pack_Character *character = number >= 0 ? Pack_CastByNumber(number) : nullptr;
    return character != nullptr && !character->hidden ? number : -1;
}

/** The bots on the side of the people, in the order they are given a view. The last one is every other seat. */
typedef enum AllyKind { ALLY_CHOSEN, ALLY_OF_RUN, ALLY_OF_TEAM, ALLY_NONE } AllyKind;

/** The views the g_allyBotSplit option gave in the match in play: how many it asked for and the seats that got one. */
static struct {
    int asked;
    Com_SeatMask seats;
} s_ally_views;

/**
 * Tells whether a bot is on the team of a person.
 * @param bot The seat of the bot.
 * @return True in a match with teams for a team that holds a person.
 */
static bool beside_person(const Shared_PlayerSettingsRecord *bot) {
    bool beside = false;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        const bool person = seat->enabled == 1 && seat->locked == 0;
        const bool mate = person && seat->rank == bot->rank;
        beside = beside || mate;
    }
    return beside && g_gameSettings.counters.teams != 0;
}

/**
 * Tells why a seat is one of an ally bot.
 * @param record The seat.
 * @return The kind of ally, ALLY_NONE for a person, an opponent and an empty seat.
 */
static AllyKind ally_kind(const Shared_PlayerSettingsRecord *record) {
    if (record->enabled != 1 || record->locked == 0) {
        return ALLY_NONE;
    }
    if (Seat_IsTrialPartner(record)) {
        return record->partner == PARTNER_CHOSEN ? ALLY_CHOSEN : ALLY_OF_RUN;
    }
    return beside_person(record) ? ALLY_OF_TEAM : ALLY_NONE;
}

/** Marks the first ally bots as watched, as many as the option asks for, and the others as not. A seat has one view at most. */
static void deal_ally_views(void) {
    int left = s_ally_views.asked;
    for (AllyKind kind = ALLY_CHOSEN; kind < ALLY_NONE; kind++) {
        for (int order = 0; order < RUNNER_SLOTS; order++) {
            const int seat = Runner_JoinSlot(order);
            Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
            if (ally_kind(record) != kind) {
                continue;
            }
            record->watched = left > 0;
            if (left > 0) {
                s_ally_views.seats |= Com_SeatBit(seat);
                left--;
            }
        }
    }
}

void TrialsFlow_ViewPartners(void) {
    s_ally_views.asked = G_OptionInt("g_allyBotSplit");
    s_ally_views.seats = 0;
    if (g_netSeam == nullptr) {
        deal_ally_views();
    }
}

/**
 * Gives a bot in play the camera its seat asks for, or takes the one it has.
 * @param player The player.
 * @return True when it lost its camera.
 */
static bool follow_view(SharedPlayer *player) {
    const bool watched = player->record->watched != 0;
    if (Player_IsHumanSeat(player) || watched == (player->view != nullptr)) {
        return false;
    }
    if (watched) {
        player->view = Pools_RecycleModel(g_gameSession.players);
        return false;
    }
    Pools_ReleaseCamera(g_gameSession.players, (GameplayCamera *)player->view);
    player->view = nullptr;
    return true;
}

void TrialsFlow_FollowViews(void) {
    const int asked = G_OptionInt("g_allyBotSplit");
    bool lost = false;

    if (asked == s_ally_views.asked || g_netSeam != nullptr) {
        return;
    }
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        if (Com_SeatIn(s_ally_views.seats, i)) {
            g_gameSettings.playerSettings[i].watched = 0; /* a mode may have moved the bot to another team since */
        }
    }
    s_ally_views.asked = asked;
    s_ally_views.seats = 0;
    deal_ally_views();
    for (SharedPlayer *player = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; player != nullptr; player = player->next) {
        lost = follow_view(player) || lost;
    }
    if (lost) {
        Camera_ListenFromViews();
    }
}

/**
 * Seats a fighter of a kept run as character select would.
 * @param seat The seat of the match.
 * @param number The fighter.
 * @param bot A bot plays it.
 */
static void seat_fighter(int seat, int number, bool bot) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
    record->enabled = 1;
    record->locked = bot;
    record->partner = bot ? PARTNER_CHOSEN : PARTNER_NONE;
    record->watched = 0; /* the match start gives the views */
    record->slot = (u8)seat;
    record->variant = 0;
    Fighter_Seat(record, number);
    if (bot) {
        Random_NameSeat(record);
    }
}

/* ---- the start --------------------------------------------------------------------------------------------------------- */

/**
 * Tells whether the first player has a run to go on with on the map of a Trial.
 * @param campaign The Trial.
 * @return True when it is so.
 */
bool TrialsFlow_HasRun(const TrialsCampaign *campaign) {
    const TrialsProvider *map = map_of(campaign);
    PlayerSave *save = map != nullptr ? PlayerStore_Save(0) : nullptr;
    TrialsRun run;

    if (save == nullptr) {
        return false;
    }
    const int status = PlayerSave_GetRun(save, map, &run);
    if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND) {
        (void)fprintf(stderr, "trials: the kept run of %s is dropped: %s\n", map->title, motech_status_name(status));
        PlayerSave_DropRun(save, map->key);
        write_save(save);
    }
    return status == MOTECH_OK;
}

int TrialsFlow_NewRun(void) {
    const bool netherscape = strcmp(UI_SelectStateGet()->trial.campaign.graph, TRIALS_ENDLESS_KEY) == 0;
    return netherscape ? UI_ScreenOpen(TRIALS_OWNER_INTRO) : G_MenuOpenCharacterSelect();
}

/**
 * Opens the first page of a player on a Trial with a map: the choice to go on with the kept run, or a new run with none.
 * @return MOTECH_OK or the refusal of the page.
 */
int TrialsFlow_Enter(void) {
    return TrialsFlow_HasRun(&UI_SelectStateGet()->trial.campaign) ? UI_ScreenOpen(TITLE_OWNER_NEW_GAME) : TrialsFlow_NewRun();
}

/** Reads the highest floor of the board of the run that starts or goes on. A board changes only as a run ends. */
static void read_best(void) {
    TrialsScore board[TRIALS_BOARD_ROWS];
    const PlayerSave *save = PlayerStore_Save(s_seat[0]);
    const int rows = save != nullptr ? PlayerSave_Board(save, s_run.provider->key, s_run.seat[0].kit.fighter, board) : 0;
    s_best = 0;
    for (int i = 0; i < rows; i++) {
        s_best = board[i].floor > s_best ? board[i].floor : s_best;
    }
}

/**
 * Draws the seed of a new run: the pinned one, else one that no run before had.
 * @return The seed.
 */
static uint64_t draw_seed(void) {
    const uint64_t pinned = G_PinnedSeed();
    static uint32_t runs;
    MoTechRng rng;

    if (pinned != 0) {
        return pinned;
    }
    motech_rng_seed(&rng, motech_engine_rng_seed(Sys_Engine()) + runs++, (uint64_t)time(nullptr));
    const uint64_t high = motech_rng_next_u32(&rng);
    return high << 32U | motech_rng_next_u32(&rng);
}

/**
 * Starts a run on the map of the chosen Trial with the players that character select seated. It takes the place of the one
 * before.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a map that is gone or the refusal of the map.
 */
int TrialsFlow_Begin(void) {
    const TrialsCampaign *campaign = &UI_SelectStateGet()->trial.campaign;
    const TrialsProvider *map = map_of(campaign);
    TrialsKit kits[TRIALS_RUN_SEATS];
    int seats = 0;

    if (map == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    for (int i = 0; i < IN_PLAYERS && seats < TRIALS_RUN_SEATS; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1) {
            read_kit(&g_gameSettings.playerSettings[i], &kits[seats]);
            s_seat[seats++] = i;
        }
    }
    const int status = TrialsRun_Start(&s_run, map, draw_seed(), kits, seats);
    if (status != MOTECH_OK) {
        s_run.phase = TRIALS_PHASE_NONE;
        return status;
    }
    s_campaign = *campaign;
    read_best();
    keep_run();
    return MOTECH_OK;
}

/**
 * Goes on with the run of the chosen Trial: seats its fighters and opens the map.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for no run or for a fighter whose pack is gone, or the refusal of the run or the
 *        page.
 */
int TrialsFlow_Resume(void) {
    UI_SelectTrial *trial = &UI_SelectStateGet()->trial;
    const TrialsProvider *map = map_of(&trial->campaign);
    PlayerSave *save = map != nullptr ? PlayerStore_Save(0) : nullptr;
    int number[TRIALS_RUN_SEATS];
    TrialsRun run;

    const int status = save != nullptr ? PlayerSave_GetRun(save, map, &run) : MOTECH_ERR_NOT_FOUND;
    if (status != MOTECH_OK) {
        return status;
    }
    for (int i = 0; i < run.seats; i++) {
        number[i] = fighter_number(run.seat[i].kit.fighter);
        if (number[i] < 0) {
            (void)fprintf(stderr, "trials: the run plays %s, which no pack has now\n", run.seat[i].kit.fighter);
            return MOTECH_ERR_NOT_FOUND;
        }
    }
    s_run = run;
    s_campaign = trial->campaign;
    const int bots = run.seats > 1 && run.seat[1].kit.bot;
    trial->count = (Headcount){.humans = run.seats - bots, .bots = bots};
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
    }
    for (int i = 0; i < run.seats; i++) {
        s_seat[i] = i;
        seat_fighter(i, number[i], run.seat[i].kit.bot);
    }
    read_best();
    return UI_ScreenOpen(TRIALS_OWNER_CATALOG);
}

/* ---- the map ------------------------------------------------------------------------------------------------------------ */

/**
 * Raises small letters.
 * @param text The words.
 */
static void capitalize(char *text) {
    for (; *text != '\0'; text++) {
        *text = (char)toupper((unsigned char)*text);
    }
}

/**
 * Names a room: its boss, or its arena.
 * @param room The room.
 * @param out Receives the name in capitals.
 */
static void name_room(const TrialsRoom *room, char out[NAME_BYTES]) {
    out[0] = '\0';
    if (room->boss[0] != '\0') {
        const char *own = strchr(room->boss, ':');
        Com_Text(out, NAME_BYTES, "%s", own != nullptr ? own + 1 : room->boss);
        for (char *dash = strchr(out, '-'); dash != nullptr; dash = strchr(dash, '-')) {
            *dash = ' ';
        }
    } else if (room->level >= PACK_LEVEL_FIRST) {
        const Pack_Arena *arena = Pack_ArenaByLevel((uint32_t)room->level);
        Com_Text(out, NAME_BYTES, "%s", arena != nullptr ? arena->title : "");
    } else {
        char name[NAME_BYTES] = "";
        Scene_CopyLevelName(&g_world, room->level, name, NAME_BYTES - 1);
        Com_Text(out, NAME_BYTES, "%s", name);
    }
    capitalize(out);
}

/**
 * The name in the preview beside the map: the arena or the boss of the room under the cursor.
 * @return The words.
 */
const char *TrialsFlow_Name(void) {
    static char name[NAME_BYTES];
    const TrialsRoom *room = TrialsPage_Room(&s_run.page, s_run.at);
    name[0] = '\0';
    if (room != nullptr) {
        name_room(room, name);
    }
    return name;
}

/**
 * The room under the cursor, which is the one in play during a match.
 * @return The room, or nullptr with no run.
 */
const TrialsRoom *TrialsFlow_Room(void) {
    return s_run.phase != TRIALS_PHASE_NONE ? TrialsPage_Room(&s_run.page, s_run.at) : nullptr;
}

/** The words for what a room plays. */
typedef struct RoomWords {
    const char *boss, *mini_boss;
    const char *mode[TRIALS_TEAM + 1]; /* by TrialsMode. TrialsPage_Check lets no room play TRIALS_NO_MODE */
} RoomWords;

/**
 * Tells what the room under the cursor plays. A bonus and a challenge say so behind their mode.
 * @param words The words to choose from.
 * @param out Receives them, empty with no run.
 */
static void name_mode(const RoomWords *words, char out[NAME_BYTES]) {
    static const char *const tags[] = {[TRIALS_MATCH] = "", [TRIALS_BONUS] = " BONUS", [TRIALS_CHALLENGE] = " CHALLENGE"};
    const TrialsRoom *room = TrialsFlow_Room();

    out[0] = '\0';
    if (room == nullptr) {
        return;
    }
    switch (room->kind) {
    case TRIALS_BOSS:
        Com_Text(out, NAME_BYTES, "%s", words->boss);
        break;
    case TRIALS_MINI_BOSS:
        Com_Text(out, NAME_BYTES, "%s", words->mini_boss);
        break;
    case TRIALS_MATCH:
    case TRIALS_BONUS:
    case TRIALS_CHALLENGE:
        Com_Text(out, NAME_BYTES, "%s%s", words->mode[room->mode], tags[room->kind]);
        break;
    }
}

/**
 * The short words in the preview beside the map: what the room under the cursor plays.
 * @return The words, empty with no run.
 */
const char *TrialsFlow_Mode(void) {
    static const RoomWords words = {
        "BOSS", "MINI-BOSS", {[TRIALS_FRAG_TAG] = "FRAG TAG", [TRIALS_BLOODLUST] = "BLOOD LUST", [TRIALS_TEAM] = "TEAM"}};
    static char mode[NAME_BYTES];
    name_mode(&words, mode);
    return mode;
}

/**
 * The long words over a match: what the room in play plays.
 * @return The words, empty with no run.
 */
const char *TrialsFlow_ModeTitle(void) {
    static const RoomWords words = {
        "BOSS FIGHT",
        "MINI-BOSS",
        {[TRIALS_FRAG_TAG] = "FRAG TAG", [TRIALS_BLOODLUST] = "BLOODLUST", [TRIALS_TEAM] = "TEAM BLOODLUST"}};
    static char title[NAME_BYTES];
    name_mode(&words, title);
    return title;
}

/**
 * Writes the goal of the room under the cursor as its match start shows it.
 * @param goal Receives the line, empty for a room with a boss, which ends when he is down, and with no run.
 * @param size The bytes of the line.
 */
void TrialsFlow_Goal(char *goal, size_t size) {
    const TrialsRoom *room = TrialsFlow_Room();
    Preset preset;
    goal[0] = '\0';
    if (room != nullptr && !TrialsKind_HasBoss(room->kind) && TrialsMatch_FillPreset(room, &preset) == MOTECH_OK) {
        Scene_GoalLine(&(LevelGoal){.kind = (s32)room->mode, .goal = room->level}, &preset, PLAY_MODE_TRIALS_GRAPH, goal, size);
    }
}

/**
 * The arena of the room under the cursor, -1 with no run.
 * @return The level.
 */
int TrialsFlow_Level(void) {
    const TrialsRoom *room = TrialsFlow_Room();
    return room != nullptr ? room->level : -1;
}

/**
 * Tells which pack themes the floor of the room under the cursor, which is the one in play during a match. Whoever dresses a
 * floor asks this alone.
 * @return The id of the pack, empty for the cartridge and with no run.
 */
const char *TrialsFlow_Theme(void) {
    const TrialsRoom *room = TrialsFlow_Room();
    return room != nullptr ? room->theme : "";
}

/** The pages the map shows as one strip: the one before the page of the run, that page and the next one. */
enum { STRIP_PAGES = 3 };
static struct {
    uint64_t seed;
    int number; /* the page of the run */
    const TrialsProvider *provider;
    TrialsPage page[STRIP_PAGES];
    bool there[STRIP_PAGES];
} s_strip = {.number = -1};

/** Reads the pages around the one of the run, unless they are the ones that were read last. */
static void read_strip(void) {
    const int number = s_run.page.number;
    if (s_strip.number != number || s_strip.seed != s_run.seed || s_strip.provider != s_run.provider) {
        s_strip.number = number;
        s_strip.seed = s_run.seed;
        s_strip.provider = s_run.provider;
        for (int i = 0; i < STRIP_PAGES; i++) {
            const TrialsProvider *map = s_run.provider;
            const int of = number + i - 1;
            s_strip.there[i] = of >= 0 && map->page(map->self, s_run.seed, of, nullptr, &s_strip.page[i]) == MOTECH_OK;
        }
    }
    s_strip.page[1] = s_run.page; /* a reroll changes the rooms of the page in play */
}

/**
 * Finds the portrait of a boss.
 * @param boss The name of the boss.
 * @return The number for UI_PortraitKey. A boss whose body nobody names has the question mark.
 */
static int portrait_of(const char *boss) {
    /* The faces of the mission tree, from the character number of Bastille on. */
    static const uint8_t faces[] = {55, 56, 54, 57};
    enum { QUESTION_MARK = 53 };
    const int body = TrialsBoss_Body(boss);
    if (body < 0) {
        return QUESTION_MARK;
    }
    if (body >= TRIALS_BASTILLE && body <= TRIALS_TAL_SET) {
        return faces[body - TRIALS_BASTILLE];
    }
    Shared_PlayerSettingsRecord seat = {0};
    Fighter_Seat(&seat, body);
    return Fighter_Portrait(&seat);
}

/**
 * Fills a room of the strip.
 * @param room The room of the run.
 * @param choices The rooms that take the cursor.
 * @param out Receives it.
 */
static void fill_room(const TrialsRoom *room, uint64_t choices, TrialMapRoom *out) {
    static const TrialStage stages[] = {[TRIALS_SIGHT_FOG] = TRIAL_STAGE_HIDDEN, [TRIALS_SIGHT_LOST] = TRIAL_STAGE_LOST,
                                        [TRIALS_SIGHT_DIM] = TRIAL_STAGE_SHUT,
                                        [TRIALS_SIGHT_OPEN] = TRIAL_STAGE_PENDING, [TRIALS_SIGHT_CLEARED] = TRIAL_STAGE_FINISHED};
    static const TrialMapLook looks[] = {[TRIALS_MATCH] = TRIAL_MAP_ROOM, [TRIALS_BONUS] = TRIAL_MAP_SIDE_ROOM,
                                         [TRIALS_CHALLENGE] = TRIAL_MAP_ROOM, [TRIALS_BOSS] = TRIAL_MAP_BOSS,
                                         [TRIALS_MINI_BOSS] = TRIAL_MAP_MINI_BOSS};
    static const TrialsStep steps[] = {TRIALS_STEP_RIGHT, TRIALS_STEP_LEFT, TRIALS_STEP_UP, TRIALS_STEP_DOWN};

    *out = (TrialMapRoom){.number = room->id, .floor = TrialsRoom_Floor(room->id) - 1, .column = TrialsRoom_Column(room->id),
                          .stage = stages[TrialsRun_Sight(&s_run, room->id)], .look = looks[room->kind]};
    if (TrialsKind_HasBoss(room->kind)) {
        out->portrait = portrait_of(room->boss);
    }
    for (int way = 0; way < 4; way++) {
        out->next[way] = out->stage == TRIAL_STAGE_PENDING ? TrialsPage_Step(&s_run.page, choices, room->id, steps[way]) : TRIALS_NO_ROOM;
    }
}

/**
 * Joins the pages around the run to one strip of rooms and links.
 * @param map Receives it.
 */
static void join_strip(TrialMap *map) {
    int16_t place[STRIP_PAGES][TRIALS_CELLS];
    const uint64_t choices = TrialsRun_Choices(&s_run);
    const int first = s_run.page.number - 1;

    read_strip();
    *map = (TrialMap){.climb = s_run.seed, .frontier = TrialsRun_Frontier(&s_run) - 1, .focus = s_run.at,
                      .bottom = (first > 0 ? first : 0) * TRIALS_FLOORS,
                      .tally = {.floor = TrialsRun_Counter(&s_run), .best = s_best, .lives = s_run.lives}};
    memset(place, -1, sizeof place);
    for (int i = 0; i < STRIP_PAGES; i++) {
        for (int k = 0; s_strip.there[i] && k < s_strip.page[i].rooms; k++) {
            const TrialsRoom *room = &s_strip.page[i].room[k];
            place[i][TrialsRoom_Cell(room->id)] = (int16_t)map->rooms;
            fill_room(room, choices, &map->room[map->rooms++]);
        }
    }
    for (int i = 0; i < STRIP_PAGES; i++) {
        for (int k = 0; s_strip.there[i] && k < s_strip.page[i].rooms; k++) {
            const TrialsRoom *room = &s_strip.page[i].room[k];
            for (int link = 0; link < room->opens; link++) {
                const int page = TrialsRoom_Page(room->open[link]) - first, cell = TrialsRoom_Cell(room->open[link]);
                const int16_t to = page >= 0 && page < STRIP_PAGES ? place[page][cell] : -1;
                if (to >= 0 && map->links < TRIAL_MAP_LINKS) {
                    map->link[map->links++] = (TrialMapLink){place[i][TrialsRoom_Cell(room->id)], to};
                }
            }
        }
    }
}

/**
 * Fills the map page from the run.
 * @param catalog Receives the page.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND with no run.
 */
int TrialsFlow_Catalog(TrialsCatalog *catalog) {
    static TrialMap map;
    static_assert((int)TRIAL_MAP_ROOMS == (int)STRIP_PAGES * (int)TRIALS_PAGE_ROOMS && (int)TRIAL_MAP_LINKS == (int)STRIP_PAGES * (int)TRIALS_PAGE_LINKS,
                  "the strip has room for every page it joins");
    if (s_run.phase != TRIALS_PHASE_MAP) {
        return MOTECH_ERR_NOT_FOUND;
    }
    join_strip(&map);
    *catalog = (TrialsCatalog){.map = &map, .fighters = s_run.seats};
    return MOTECH_OK;
}

/**
 * Keeps the run and sets the match to the room under the cursor.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND with no room under the cursor.
 */
static int set_room(void) {
    const TrialsRoom *room = TrialsPage_Room(&s_run.page, s_run.at);
    if (room == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    keep_run();
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Random_SetSelectedStage((s32)room->mode, room->level);
    return MOTECH_OK;
}

int TrialsFlow_StartRoom(void) {
    const int status = set_room();
    return status == MOTECH_OK ? G_PauseStartTrial() : status;
}

/**
 * Goes on from a room that was tapped: to its matchup over the map, or on a map of two to the drawer, which asks about its match.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND with no room under the cursor, or the refusal of a page.
 */
static int choose_room(void) {
    if (s_run.seats == TRIALS_RUN_SEATS) {
        TrialDrawer_Show(TRIAL_DRAWER_MATCH);
        return UI_ScreenRefresh(TRIALS_OWNER_CATALOG);
    }
    const int status = set_room();
    return status == MOTECH_OK ? G_PauseOpenMatchup() : status;
}

/**
 * Opens the items over the map, with the cursor on the first kind the bag holds.
 * @return MOTECH_OK or the refusal of the page.
 */
static int open_bag(void) {
    int first = 0;
    while (first < TRIALS_ITEMS && s_run.bag[first] == 0) {
        first++;
    }
    UI_SelectStateGet()->bag.cursor = first < TRIALS_ITEMS ? first : 0;
    return UI_ScreenOpen(UI_SELECT_OWNER_BAG);
}

/**
 * Finds how an action moves the camera of the map.
 * @param action The action.
 * @return The floors to rise, below 0 to sink, 0 for an action that is no peek.
 */
static int peek_of(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_ADJUST) {
        return action->delta > 0 ? 1 : -1;
    }
    return (action->id == TRIALS_ID_PEEK_UP) - (action->id == TRIALS_ID_PEEK_DOWN);
}

/**
 * Opens the weapon chooser over the map.
 * @return MOTECH_OK or the refusal of the page.
 */
static int open_racks(void) {
    const int begun = Equip_BeginSelection();
    if (begun != MOTECH_OK) {
        return begun;
    }
    const int opened = UI_ScreenOpen(UI_SELECT_OWNER_EQUIPMENT);
    if (opened != MOTECH_OK) {
        Equip_EndSelection();
    }
    return opened;
}

/**
 * Moves the cursor to a room, and a tap chooses it. While the drawer asks about a match only a tap chooses another room. The camera follows a
 * step alone: under the pointer the map stands still.
 * @param room The number of the room.
 * @param action What moved it there.
 * @return MOTECH_OK or a refusal.
 */
static int take_room(int room, const MwuiAction *action) {
    const bool tapped = action->kind == MWUI_ACT_ACTIVATE, stepped = !tapped && !action->hovers;
    if (!tapped && TrialDrawer_Asks()) {
        return UI_ScreenRefresh(TRIALS_OWNER_CATALOG); /* the cursor goes back to the drawer */
    }
    int status = TrialsRun_Focus(&s_run, room);
    if (stepped) {
        TrialMap_Hold(false);
        TrialMap_EndPeek();
    } else if (action->hovers) {
        TrialMap_Hold(true);
    }
    if (status == MOTECH_OK) {
        status = UI_ScreenRefresh(TRIALS_OWNER_CATALOG);
    }
    return status == MOTECH_OK && tapped ? choose_room() : status;
}

/**
 * Slides the drawer in, or out with the list of the run.
 * @return MOTECH_OK or the refusal of the page.
 */
static int pull_drawer(void) {
    if (TrialDrawer_IsOut()) {
        TrialDrawer_Hide();
    } else {
        TrialDrawer_Show(TRIAL_DRAWER_LIST);
    }
    return UI_ScreenRefresh(TRIALS_OWNER_CATALOG);
}

/**
 * Answers the map of a run. A step and the pointer move the cursor to a room, and a step up past the last one or the wheel peeks. A tap on a
 * room leads to its matchup, or with two fighters to the drawer, which asks about its match. The strap slides the drawer out and in, and the
 * weapon chooser and the items open from the list in it alone.
 * @param action The action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the map does not own, or a refusal.
 */
int TrialsFlow_MapAction(const MwuiAction *action) {
    const int peek = peek_of(action);
    if (peek != 0) {
        TrialMap_Peek(peek);
        return UI_ScreenRefresh(TRIALS_OWNER_CATALOG); /* the cursor goes back to its room */
    }
    if (action->kind != MWUI_ACT_ACTIVATE && action->kind != MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    if (action->id == TRIALS_ID_PULL) {
        return action->kind == MWUI_ACT_ACTIVATE ? pull_drawer() : MOTECH_OK;
    }
    if (action->id == TRIALS_ID_LOADOUT || action->id == TRIALS_ID_INVENTORY) {
        if (action->kind == MWUI_ACT_FOCUS) {
            return MOTECH_OK;
        }
        return action->id == TRIALS_ID_LOADOUT ? open_racks() : open_bag();
    }
    if (action->id < TRIALS_ID_ROOM_FIRST) {
        return MOTECH_ERR_NOT_FOUND;
    }
    return take_room(action->id - TRIALS_ID_ROOM_FIRST, action);
}

/* ---- the weapon chooser ------------------------------------------------------------------------------------------------- */

/**
 * Finds the seat of the run a player sits in.
 * @param player The player.
 * @return The seat, or -1 outside a run.
 */
static int run_seat(s32 player) {
    for (int i = 0; g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH && s_run.phase != TRIALS_PHASE_NONE && i < s_run.seats; i++) {
        if (s_seat[i] == player) {
            return i;
        }
    }
    return -1;
}

/**
 * Reads the pictures of the guns a player of the run carries into the next match. The record of the seat is armed only as that
 * match starts, so every page before it reads the run.
 * @param player The player.
 * @param badges Receives the pictures.
 * @param most The most pictures it takes.
 * @return How many were written, 0 for a player who sits outside the run.
 */
int TrialsFlow_Loadout(s32 player, int *badges, int most) {
    const int seat = run_seat(player);
    int count = 0;
    for (int column = EQUIP_FIRST_GUN; seat >= 0 && column < EQUIP_ITEM_COLUMNS && count < most; column++) {
        const EquipEntry *item = Equip_ColumnItem(column, Equip_ColumnEntry(column, s_run.seat[seat].weapon[column]));
        if (item != nullptr) {
            badges[count++] = item->item;
        }
    }
    return count;
}

/**
 * Tells whether a player may carry a weapon in the chooser. Outside a run every weapon goes.
 * @param player The player.
 * @param weapon The weapon.
 * @return True when it is so.
 */
bool TrialsFlow_WeaponOpen(s32 player, s32 weapon) {
    const int seat = run_seat(player);
    return seat < 0 || TrialsRun_Owns(&s_run, seat, weapon);
}

/**
 * Tells whether the chooser shows the weapons of a player from the top slot down with no gap, as it does in The Netherscape.
 * @param player The player.
 * @return True for a player of an endless run.
 */
bool TrialsFlow_RackPacked(s32 player) {
    return run_seat(player) >= 0 && s_run.provider->endless;
}

/**
 * Shows in the chooser what a player carries.
 * @param player The player.
 * @param values Receives the entry of each column, -1 for an empty one and for every one outside a run.
 */
void TrialsFlow_ReadRack(s32 player, s32 values[EQUIP_ITEM_COLUMNS]) {
    const int seat = run_seat(player);
    for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
        values[column] = seat >= 0 ? Equip_ColumnEntry(column, s_run.seat[seat].weapon[column]) : -1;
    }
}

/**
 * Takes the rack a player chose.
 * @param player The player.
 * @param values The item of each column, below 0 for an empty one.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for an item no weapon of the run stands for or a rack that TrialsRun_Arm refuses.
 */
int TrialsFlow_TakeRack(s32 player, const s32 values[EQUIP_ITEM_COLUMNS]) {
    const int seat = run_seat(player);
    int8_t weapon[TRIALS_WEAPON_SLOTS];

    if (seat < 0) {
        return MOTECH_ERR_INVALID;
    }
    for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
        const EquipEntry *item = Equip_ColumnItem(column, values[column]);
        if (item == nullptr && values[column] >= 0) {
            return MOTECH_ERR_INVALID;
        }
        weapon[column] = item != nullptr ? (int8_t)item->kind : TRIALS_NO_WEAPON;
    }
    return TrialsRun_Arm(&s_run, seat, weapon);
}

/**
 * Keeps the run with the racks it took and closes the weapon chooser, so the map stands again.
 * @return MOTECH_OK or the refusal of the page.
 */
int TrialsFlow_AfterRacks(void) {
    keep_run();
    return UI_ScreenClose(UI_SELECT_OWNER_EQUIPMENT);
}

/* ---- the items ---------------------------------------------------------------------------------------------------------- */

/**
 * Fills the page of the items.
 * @param bag Receives the items.
 */
void TrialsFlow_ReadBag(UI_SelectBag *bag) {
    static_assert((int)TRIALS_ITEMS == (int)UI_SELECT_BAG_ITEMS, "the page has a square for every kind of item");
    for (int i = 0; i < TRIALS_ITEMS; i++) {
        bag->item[i] = (UI_SelectItem){.name = TrialsItem_Look((TrialsItem)i)->name, .held = s_run.bag[i], .brought = s_run.brought[i],
                                       .usable = TrialsRun_CanUse(&s_run, (TrialsItem)i)};
    }
}

/**
 * Answers the page of the items: a square uses its item, and the strap and back return to the map.
 * @param action The action.
 * @return MOTECH_OK or the refusal of the page or the run.
 */
int TrialsFlow_BagAction(const MwuiAction *action) {
    const int item = action->id - UI_SELECT_ID_BAG_CELL;
    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(UI_SELECT_OWNER_BAG);
    }
    if (action->id == UI_SELECT_ID_BAG_GO) {
        return action->kind == MWUI_ACT_ACTIVATE ? UI_ScreenClose(UI_SELECT_OWNER_BAG) : MOTECH_OK;
    }
    if (item < 0 || item >= TRIALS_ITEMS) {
        return MOTECH_ERR_NOT_FOUND;
    }
    UI_SelectStateGet()->bag.cursor = item;
    if (action->kind != MWUI_ACT_ACTIVATE || !TrialsRun_CanUse(&s_run, (TrialsItem)item)) {
        return MOTECH_OK;
    }
    const int used = TrialsRun_Use(&s_run, (TrialsItem)item);
    if (used != MOTECH_OK) {
        return used;
    }
    keep_run();
    /* A reroll shows on the map, where the room can be chosen again. */
    return item == TRIALS_ITEM_REROLL ? UI_ScreenClose(UI_SELECT_OWNER_BAG) : MOTECH_OK;
}

/* ---- the match ---------------------------------------------------------------------------------------------------------- */

/**
 * Enters the room under the cursor and keeps the run.
 * @return MOTECH_OK or the refusal of the run.
 */
int TrialsFlow_EnterMatch(void) {
    const int status = TrialsRun_Enter(&s_run);
    if (status == MOTECH_OK) {
        keep_run(); /* a crash from here on comes back to the map with every life */
    }
    return status;
}

/**
 * Counts the match for the packs that took part in it, and keeps the step and the boss of a won room.
 * @param save The save of the player.
 * @param room The room.
 * @param record The seat of the player.
 * @param won The room was won.
 * @return The first refusal, or MOTECH_OK.
 */
static int credit(PlayerSave *save, const TrialsRoom *room, const Shared_PlayerSettingsRecord *record, bool won) {
    int status = PlayerStore_CountPacks(save, record, room->level, won);

    if (status == MOTECH_OK && won && room->step[0] != '\0') {
        status = PlayerSave_FinishStep(save, s_campaign.pack, room->step);
    }
    if (status == MOTECH_OK && won && room->boss[0] != '\0') {
        status = PlayerSave_BeatBoss(save, s_run.provider->key, room->boss);
    }
    return status;
}

/**
 * Takes the result of the room under the cursor into the run and into the saves: the first player always, and Player 2 when a human
 * with a player of a Controller Pak plays it.
 * @param result The result.
 */
static void finish_room(const TrialsResult *result) {
    const TrialsRoom room = *TrialsPage_Room(&s_run.page, s_run.at); /* a page turn replaces the page */
    const int status = TrialsRun_Finish(&s_run, result);
    const bool over = s_run.phase == TRIALS_PHASE_OVER || s_run.phase == TRIALS_PHASE_DONE;

    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "trials: the result of %s does not count: %s\n", s_run.provider->title, motech_status_name(status));
    }
    for (int i = 0; i < s_run.seats; i++) {
        const bool kept_here = i == 0 || PlayerStore_Has(s_seat[i]);
        PlayerSave *save = kept_here && !s_run.seat[i].kit.bot ? PlayerStore_Save(s_seat[i]) : nullptr;
        if (save == nullptr) {
            continue;
        }
        int kept = credit(save, &room, TrialsFlow_Seat(i), result->won), rank = -1;
        if (kept == MOTECH_OK && over) {
            kept = PlayerSave_AddScore(save, &s_run, (int64_t)time(nullptr), &rank);
        }
        if (kept != MOTECH_OK) {
            (void)fprintf(stderr, "trials: the credit of player %d is not whole: %s\n", i + 1, motech_status_name(kept));
        }
        if (over && i == 0) {
            PlayerSave_DropRun(save, s_run.provider->key);
        }
        if (s_campaign.pack[0] != '\0') {
            Awards_Report(s_seat[i], s_campaign.pack, "trials.floor", (uint32_t)s_run.floor);
        }
        write_save(save);
    }
    if (!over) {
        keep_run();
    }
}

/**
 * Tells the page of the results what the room gave. Most weapons and a life have the words and the model of a reward of the cartridge.
 */
static void show_spoils(void) {
    const TrialsSpoils *spoils = &s_run.spoils;
    switch (spoils->reward) {
    case TRIALS_REWARD_WEAPON:
        if (k_weapon_codes[spoils->weapon] != 0) {
            Achieve_GiveReward(REWARD_BASE + k_weapon_codes[spoils->weapon], nullptr);
        } else {
            for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
                const EquipEntry *item = Equip_ColumnItem(column, Equip_ColumnEntry(column, spoils->weapon));
                if (item != nullptr) {
                    Achieve_GiveReward(REWARD_NONE, item->label);
                }
            }
        }
        break;
    case TRIALS_REWARD_LIFELINE:
        Achieve_GiveReward(REWARD_NONE, TrialsItem_Look(spoils->item)->name);
        break;
    case TRIALS_REWARD_LIFE:
        Achieve_GiveReward(REWARD_LIFE, nullptr);
        break;
    case TRIALS_REWARD_NONE:
        break;
    }
}

/**
 * Tells whether the room in play has a boss of an endless climb. The map counts on after it, so its fall is the one victory there is.
 * @return True in a match with such a boss.
 */
static bool meets_endless_boss(void) {
    const TrialsRoom *room = s_run.phase == TRIALS_PHASE_MATCH ? TrialsFlow_Room() : nullptr;
    return room != nullptr && s_run.provider->endless && TrialsKind_HasBoss(room->kind);
}

/** Takes the result of the round, credits the players and opens the trial results. A boss of an endless climb falls to the victory song. */
void TrialsFlow_EndMatch(void) {
    const CGameStatus *counters = &g_gameSettings.counters;
    const TrialsResult result = {.won = counters->humanWon == 1,
                                 .seconds_left = counters->timeLimit > 0.0f ? (int)(counters->timeLimit / CLOCK_TICKS) : 0};
    const bool victory = result.won && meets_endless_boss(); /* before the page turns */
    if (s_run.phase == TRIALS_PHASE_MATCH) {
        finish_room(&result);
    }
    if (victory) {
        G_MusicPlay(MUSIC_TRACK_VICTORY);
    }
    Achieve_OpenResultsFrontend();
    show_spoils();
}

/**
 * Finds the page after the results: the map, or the list for a run that is over.
 * @return The owner of the page.
 */
int TrialsFlow_NextPage(void) {
    return s_run.phase == TRIALS_PHASE_MAP ? TRIALS_OWNER_CATALOG : TRIALS_OWNER_SUBMENU;
}

/**
 * Leaves the match from the pause menu, which costs a life as a loss does.
 * @return The page that follows.
 */
int TrialsFlow_LeaveMatch(void) {
    if (s_run.phase == TRIALS_PHASE_MATCH) {
        const TrialsResult result = {.won = false};
        finish_room(&result);
    }
    return TrialsFlow_NextPage();
}
