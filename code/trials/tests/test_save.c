/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The extended save of a player over a file table in memory: runs, bosses, scores and unlock steps come back as they were, a file
 * that is no save is never replaced, and a save in memory writes nothing. */
#include <stdlib.h>
#include <string.h>

#include "assets/pack_unlock.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "trials/player_save.h"

#define SAVE_PATH "user/saves/controller-pak-1.0.save.json"

/* ---- one file in memory -------------------------------------------------------------------------------------------- */

static char s_file[65536];
static size_t s_size;
static int s_read = MOTECH_OK, s_writes, s_folders;

/**
 * Tells what a path of the file system in memory is.
 * @param self Unused.
 * @param path The path.
 * @return The kind.
 */
static MoTechFsKind fs_kind(void *self, const char *path) {
    (void)self;
    return strcmp(path, "user") == 0 ? MOTECH_FS_DIR : MOTECH_FS_MISSING;
}
/**
 * Reads the file in memory.
 * @param self Unused.
 * @param path The path.
 * @param max The most bytes to read.
 * @param data Receives the bytes, which the caller frees.
 * @param size Receives how many.
 * @return MOTECH_OK or a refusal.
 */
static int fs_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    Test_Check(strcmp(path, SAVE_PATH) == 0 && s_size <= max, "the save reads its own file");
    if (s_read != MOTECH_OK || s_size == 0) {
        return s_read != MOTECH_OK ? s_read : MOTECH_ERR_NOT_FOUND;
    }
    char *copy = malloc(s_size + 1);
    Test_Check(copy != nullptr, "the test has memory");
    memcpy(copy, s_file, s_size);
    copy[s_size] = '\0';
    *data = copy;
    *size = s_size;
    return MOTECH_OK;
}
/**
 * Writes the file in memory.
 * @param self Unused.
 * @param path The path.
 * @param data The bytes.
 * @param size How many.
 * @return MOTECH_OK or a refusal.
 */
static int fs_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    Test_Check(strcmp(path, SAVE_PATH) == 0 && size < sizeof s_file, "the save writes its own file");
    memcpy(s_file, data, size);
    s_size = size;
    s_writes++;
    return MOTECH_OK;
}
/**
 * Makes the folder in memory.
 * @param self Unused.
 * @param path The path.
 * @return MOTECH_OK or a refusal.
 */
static int fs_mkdir(void *self, const char *path) {
    (void)self;
    Test_Check(strcmp(path, "user/saves") == 0 || strcmp(path, "user") == 0, "the missing folder is made with those over it");
    s_folders++;
    return MOTECH_OK;
}
static const MoTechFs k_fs = {.kind = fs_kind, .read = fs_read, .write = fs_write, .mkdir = fs_mkdir};

/**
 * Puts words in the file.
 * @param text The words of the file.
 */
static void set_file(const char *text) {
    s_size = strlen(text);
    memcpy(s_file, text, s_size);
}

/**
 * Opens the save of the file.
 * @return The save.
 */
static PlayerSave *open_save(void) {
    PlayerSave *save = nullptr;
    Test_Check(PlayerSave_Open(&k_fs, SAVE_PATH, &save) == MOTECH_OK && save != nullptr, "the save opens");
    return save;
}

/**
 * Writes a save, closes it and opens it again.
 * @param save The save of the player.
 * @return The save.
 */
static PlayerSave *again(PlayerSave *save) {
    Test_Check(PlayerSave_Write(save) == MOTECH_OK, "the save is written");
    PlayerSave_Close(save);
    return open_save();
}

/* ---- the tests ------------------------------------------------------------------------------------------------------ */

/**
 * Starts a climb of two seats with a seed that no double holds.
 * @return The run.
 */
static TrialsRun climb(void) {
    static const TrialsKit kits[TRIALS_RUN_SEATS] = {{.fighter = "fixture:scout", .melee = 0, .ranged = 3},
                                                 {.fighter = "base:14", .melee = 0, .ranged = TRIALS_NO_WEAPON, .fixed = true, .bot = true}};
    TrialsRun run;
    Test_Check(TrialsRun_Start(&run, Trials_Endless(), UINT64_C(0xFEDCBA9876543211), kits, 2) == MOTECH_OK, "a climb starts");
    return run;
}

/** A climb whose bag holds more than its four places does not come back. */
static void a_bag_over_four_is_refused(void) {
    s_size = 0;
    PlayerSave *save = open_save();
    TrialsRun run = climb(), back;
    memset(run.bag, 0, sizeof run.bag);
    run.bag[TRIALS_ITEM_BULLETS] = TRIALS_BAG_PLACES;
    Test_Check(PlayerSave_PutRun(save, &run) == MOTECH_OK && PlayerSave_GetRun(save, Trials_Endless(), &back) == MOTECH_OK,
               "four items come back");
    run.bag[TRIALS_ITEM_ENERGY] = 1;
    Test_Check(PlayerSave_PutRun(save, &run) == MOTECH_OK &&
                   PlayerSave_GetRun(save, Trials_Endless(), &back) == MOTECH_ERR_FORMAT,
               "five do not");
    PlayerSave_Close(save);
}

/** A run comes back member by member, on every step of a climb. */
static void runs_come_back(void) {
    s_size = 0;
    PlayerSave *save = open_save();
    TrialsRun run = climb(), back;

    Test_Check(PlayerSave_GetRun(save, Trials_Endless(), &back) == MOTECH_ERR_NOT_FOUND, "an empty save has no run");
    for (int turn = 0; turn < 24; turn++) {
        for (int i = run.page.rooms; i-- > 0;) {
            if (TrialsRun_Focus(&run, run.page.room[i].id) == MOTECH_OK) {
                break;
            }
        }
        for (int item = TRIALS_ITEM_REROLL; item < TRIALS_ITEMS; item++) {
            if (TrialsRun_CanUse(&run, (TrialsItem)item)) {
                Test_Check(TrialsRun_Use(&run, (TrialsItem)item) == MOTECH_OK, "an item is used");
            }
        }
        Test_Check(PlayerSave_PutRun(save, &run) == MOTECH_OK, "the run is kept");
        save = again(save);
        Test_Check(PlayerSave_GetRun(save, Trials_Endless(), &back) == MOTECH_OK, "the run comes back");
        run.spoils = back.spoils; /* the spoils belong to the page of the results and are not kept */
        Test_Check(back.seed == run.seed && back.at == run.at && back.lives == run.lives && back.wins == run.wins &&
                       back.floor == run.floor && back.score == run.score && back.match == run.match &&
                       back.opened == run.opened && back.cleared == run.cleared && back.passed == run.passed && back.arsenal == run.arsenal &&
                       back.seats == run.seats && back.page.number == run.page.number,
                   "the numbers of the run");
        Test_Check(memcmp(back.bag, run.bag, sizeof run.bag) == 0 && memcmp(back.brought, run.brought, sizeof run.brought) == 0 &&
                       memcmp(&back.rerolls, &run.rerolls, sizeof run.rerolls) == 0,
                   "the bag and the rerolls");
        for (int i = 0; i < run.seats; i++) {
            const TrialsSeat *a = &back.seat[i], *b = &run.seat[i];
            Test_Check(strcmp(a->kit.fighter, b->kit.fighter) == 0 && a->kit.fixed == b->kit.fixed && a->kit.bot == b->kit.bot &&
                           a->kit.ranged == b->kit.ranged && memcmp(a->weapon, b->weapon, sizeof a->weapon) == 0,
                       "the seats");
        }
        /* A crash in a match: the run was kept in play and comes back on the map with every life. */
        Test_Check(TrialsRun_Enter(&run) == MOTECH_OK && PlayerSave_PutRun(save, &run) == MOTECH_OK &&
                       PlayerSave_GetRun(save, Trials_Endless(), &back) == MOTECH_OK && back.phase == TRIALS_PHASE_MAP &&
                       back.lives == run.lives && back.at == run.at,
                   "a crash costs no life");
        const TrialsResult won = {.won = true, .seconds_left = turn};
        Test_Check(TrialsRun_Finish(&run, &won) == MOTECH_OK, "the room is won");
    }
    PlayerSave_DropRun(save, TRIALS_ENDLESS_KEY);
    Test_Check(PlayerSave_GetRun(save, Trials_Endless(), &back) == MOTECH_ERR_NOT_FOUND, "a dropped run is gone");
    PlayerSave_Close(save);
}

/** A run that does not fit is refused by its reason. */
static void bad_runs_are_refused(void) {
    static const struct {
        const char *run;
        int status;
    } bad[] = {{"{\"generator\": 99}", MOTECH_ERR_VERSION},
               {"{}", MOTECH_ERR_VERSION},
               {"{\"generator\": 0}", MOTECH_ERR_VERSION},
               {"{\"generator\": 1}", MOTECH_ERR_FORMAT},
               {"{\"generator\": 1, \"seed\": \"-1\", \"page\": 0}", MOTECH_ERR_FORMAT},
               {"{\"generator\": 1, \"seed\": \"1\", \"page\": 0, \"at\": 1, \"lives\": 9}",
                MOTECH_ERR_FORMAT}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        char text[256];
        TrialsRun run;
        Com_Text(text, sizeof text, "{\"schema\": \"monkeywars.save/1\", \"trials\": {\"netherscape\": {\"run\": %s}}}", bad[i].run);
        set_file(text);
        PlayerSave *save = open_save();
        Test_Check(PlayerSave_GetRun(save, Trials_Endless(), &run) == bad[i].status && run.phase == TRIALS_PHASE_NONE, bad[i].run);
        PlayerSave_Close(save);
    }
}

/** A file that is no save, or that cannot be read, is refused and stays. A member of another build stays in the file. */
static void files_are_kept(void) {
    static const char *const bad[] = {"{", "[]", "{\"schema\": \"monkeywars.save/2\"}", "{\"schema\": 1}"};
    PlayerSave *save = nullptr;
    const int writes = s_writes;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        set_file(bad[i]);
        Test_Check(PlayerSave_Open(&k_fs, SAVE_PATH, &save) == MOTECH_ERR_FORMAT && save == nullptr, bad[i]);
    }
    s_read = MOTECH_ERR_IO;
    Test_Check(PlayerSave_Open(&k_fs, SAVE_PATH, &save) == MOTECH_ERR_IO && save == nullptr, "a file that cannot be read");
    s_read = MOTECH_OK;
    Test_Check(s_writes == writes, "no refused file is written");

    set_file("{\"schema\": \"monkeywars.save/1\", \"later\": 7}");
    save = again(open_save());
    s_file[s_size] = '\0';
    Test_Check(strstr(s_file, "\"later\": 7") != nullptr && s_folders > 0, "an unknown member stays");
    PlayerSave_Close(save);

    Test_Check(PlayerSave_Open(&k_fs, nullptr, &save) == MOTECH_OK, "a player with no card has a save");
    const int before = s_writes;
    Test_Check(PlayerSave_BeatBoss(save, "netherscape", "syra") == MOTECH_OK && PlayerSave_Write(save) == MOTECH_OK && s_writes == before,
               "which writes no file");
    PlayerSave_Close(save);
}

/** The board keeps the best ten of a fighter, and the rows of another fighter beside them. */
static void scores_rank(void) {
    s_size = 0;
    PlayerSave *save = open_save();
    TrialsRun run = climb();
    TrialsScore board[TRIALS_BOARD_ROWS];
    int rank = 0;

    Test_Check(PlayerSave_AddScore(save, &run, 1, &rank) == MOTECH_ERR_CONTRACT && rank == -1, "a run in play has no score yet");
    run.phase = TRIALS_PHASE_OVER;
    for (int i = 0; i < 12; i++) {
        run.score = INT64_C(100) * ((i * 5) % 12);
        Test_Check(PlayerSave_AddScore(save, &run, i, &rank) == MOTECH_OK, "a score is taken");
    }
    Test_Check(rank == 4, "700 stands behind 1100 to 800");
    run.score = 700;
    Test_Check(PlayerSave_AddScore(save, &run, 50, &rank) == MOTECH_OK && rank == 5, "the older entry stands first");
    Com_Text(run.seat[0].kit.fighter, sizeof run.seat[0].kit.fighter, "%s", "base:3");
    run.phase = TRIALS_PHASE_DONE;
    Test_Check(!PlayerSave_MapDone(save, TRIALS_ENDLESS_KEY) && PlayerSave_AddScore(save, &run, 60, &rank) == MOTECH_OK && rank == 0,
               "another fighter has a board of its own");
    save = again(save);
    Test_Check(PlayerSave_Board(save, TRIALS_ENDLESS_KEY, "fixture:scout", board) == TRIALS_BOARD_ROWS, "ten rows");
    for (int i = 1; i < TRIALS_BOARD_ROWS; i++) {
        Test_Check(board[i - 1].score >= board[i].score, "the best score first");
    }
    Test_Check(PlayerSave_Board(save, TRIALS_ENDLESS_KEY, "base:3", board) == 1 && board[0].done && board[0].seed == run.seed &&
                   PlayerSave_MapDone(save, TRIALS_ENDLESS_KEY),
               "the row of the other fighter");
    PlayerSave_Close(save);
}

/** The counts of a pack finish its steps in order, and a room of a map may finish one by name. */
static void steps_finish(void) {
    /* The second step stands before the one it waits for. */
    static const Pack_Unlock steps[] = {{.id = "third", .after = "second", .of = PACK_NEED_MATCHES, .count = 1},
                                        {.id = "second", .after = "first", .of = PACK_NEED_FRAGS, .count = 20},
                                        {.id = "first", .of = PACK_NEED_WINS, .count = 2}};
    static const Pack_Additive pack = {.id = "fixture", .unlocks = steps, .unlock_count = 3};
    s_size = 0;
    PlayerSave *save = open_save();

    Test_Check(PlayerSave_CountMatch(save, &pack, 15, true) == MOTECH_OK && !PlayerSave_StepDone(save, "fixture", "first"), "one win");
    Test_Check(PlayerSave_CountMatch(save, &pack, 15, false) == MOTECH_OK && !PlayerSave_StepDone(save, "fixture", "second"),
               "enough frags wait for the step before");
    save = again(save);
    Test_Check(PlayerSave_CountMatch(save, &pack, 0, true) == MOTECH_OK && PlayerSave_StepDone(save, "fixture", "first") &&
                   PlayerSave_StepDone(save, "fixture", "second") && PlayerSave_StepDone(save, "fixture", "third"),
               "the second win finishes all three");
    Test_Check(!PlayerSave_StepDone(save, "other", "first"), "another pack has steps of its own");
    Test_Check(PlayerSave_FinishStep(save, "other", "first") == MOTECH_OK && PlayerSave_StepDone(save, "other", "first"), "by name");
    Test_Check(PlayerSave_BeatBoss(save, "other:map", "other:boss") == MOTECH_OK && PlayerSave_BeatBoss(save, "other:map", "other:boss") == MOTECH_OK &&
                   PlayerSave_BossBeaten(save, "other:map", "other:boss") && !PlayerSave_BossBeaten(save, "other:map", "syra"),
               "a beaten boss");
    PlayerSave_Close(save);
}

/**
 * Answers for an unlock step from a save.
 * @param user The save.
 * @param pack The id of the pack.
 * @param step The id of the step.
 * @return True when it is done.
 */
static bool step_of_save(void *user, const char *pack, const char *step) {
    return PlayerSave_StepDone(user, pack, step);
}

/**
 * Answers that no Unlock All switch is on.
 * @param user Unused.
 * @param pack Unused.
 * @param list Unused.
 * @param id Unused.
 * @return False.
 */
static bool switches_off(void *user, const char *pack, Pack_List list, const char *id) {
    (void)user;
    (void)pack;
    (void)list;
    (void)id;
    return false;
}

/** A fighter that a step of its pack opens stays open once the file is read again, and is open in the save that earned it alone. */
static void unlocks_persist(void) {
    static Pack_Opened opened[] = {{PACK_LIST_CHARACTERS, "brute"}};
    static const Pack_Unlock steps[] = {{.id = "first", .of = PACK_NEED_WINS, .count = 1, .opens = opened, .open_count = 1}};
    static const Pack_Additive pack = {.id = "fixture", .unlocks = steps, .unlock_count = 1};
    s_size = 0;
    PlayerSave *save = open_save(), *other = nullptr;
    Pack_UnlockSwitches(switches_off, nullptr);
    Pack_UnlockProgress(step_of_save, save);
    Test_Check(!Pack_EntryOpen(&pack, PACK_LIST_CHARACTERS, "brute"), "the fighter starts locked");
    Test_Check(PlayerSave_CountMatch(save, &pack, 0, true) == MOTECH_OK && Pack_EntryOpen(&pack, PACK_LIST_CHARACTERS, "brute"),
               "a win unlocks it");
    save = again(save);
    Pack_UnlockProgress(step_of_save, save);
    Test_Check(Pack_EntryOpen(&pack, PACK_LIST_CHARACTERS, "brute"), "it is unlocked after the file is read again");
    Test_Check(PlayerSave_Open(&k_fs, nullptr, &other) == MOTECH_OK, "another player has a save of its own");
    Pack_UnlockProgress(step_of_save, other);
    Test_Check(!Pack_EntryOpen(&pack, PACK_LIST_CHARACTERS, "brute"), "where the fighter is still locked");
    Pack_UnlockProgress(nullptr, nullptr);
    Pack_UnlockSwitches(nullptr, nullptr);
    PlayerSave_Close(other);
    PlayerSave_Close(save);
}

/**
 * Tells whether the written file holds a text.
 * @param text The text.
 * @return True when it does.
 */
static bool file_has(const char *text) {
    s_file[s_size] = '\0';
    return strstr(s_file, text) != nullptr;
}

/** A registered mode counts its matches apart from the packs. */
static void modes_count(void) {
    s_size = 0;
    PlayerSave *save = open_save();
    Test_Check(PlayerSave_CountMode(save, "sample", 4, true) == MOTECH_OK, "a match of a mode");
    save = again(save);
    Test_Check(PlayerSave_CountMode(save, "sample", 3, false) == MOTECH_OK, "and another one");
    save = again(save);
    Test_Check(file_has("\"modes\"") && file_has("\"sample\"") && !file_has("\"packs\""), "the mode has an entry of its own");
    Test_Check(file_has("\"frags\": 7") && file_has("\"wins\": 1") && file_has("\"matches\": 2"), "which holds both matches");
    PlayerSave_Close(save);
}

/** The record of a mod comes back byte for byte, each mod has its own and a damaged one is refused. */
static void mods_keep_a_record(void) {
    static const char *const bad[] = {"{}", "{\"record\": 7}", "{\"record\": \"00ff\"}", "{\"record\": \"00fF01\"}",
                                      "{\"record\": \"00ff0\"}"};
    static uint8_t long_record[PLAYER_RECORD_MOST + 1];
    uint8_t record[256], back[256];
    s_size = 0;
    PlayerSave *save = open_save();

    for (size_t i = 0; i < sizeof record; i++) {
        record[i] = (uint8_t)i;
    }
    Test_Check(PlayerSave_GetRecord(save, "arcade", back, sizeof back) == MOTECH_ERR_NOT_FOUND, "a new save has no record");
    Test_Check(PlayerSave_PutRecord(save, "arcade", record, 0) == MOTECH_ERR_INVALID &&
                   PlayerSave_PutRecord(save, "arcade", long_record, sizeof long_record) == MOTECH_ERR_INVALID,
               "a record of no size and one too long");
    Test_Check(PlayerSave_PutRecord(save, "arcade", record, sizeof record) == MOTECH_OK, "a record is kept");
    save = again(save);
    Test_Check(PlayerSave_GetRecord(save, "arcade", back, sizeof back) == MOTECH_OK && memcmp(back, record, sizeof back) == 0,
               "every byte comes back");
    Test_Check(PlayerSave_GetRecord(save, "arcade", back, sizeof back - 1) == MOTECH_ERR_FORMAT &&
                   PlayerSave_GetRecord(save, "other", back, sizeof back) == MOTECH_ERR_NOT_FOUND,
               "another size is refused and another mod has none");
    PlayerSave_Close(save);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        char text[128];
        uint8_t three[3] = {9, 9, 9};
        Com_Text(text, sizeof text, "{\"schema\": \"monkeywars.save/1\", \"mods\": {\"arcade\": %s}}", bad[i]);
        set_file(text);
        save = open_save();
        Test_Check(PlayerSave_GetRecord(save, "arcade", three, sizeof three) == MOTECH_ERR_FORMAT && three[0] == 9, bad[i]);
        PlayerSave_Close(save);
    }
}

/**
 * Runs the tests of the save.
 * @return 0 when every test passes.
 */
int main(void) {
    runs_come_back();
    a_bag_over_four_is_refused();
    bad_runs_are_refused();
    files_are_kept();
    scores_rank();
    steps_finish();
    unlocks_persist();
    modes_count();
    mods_keep_a_record();
    return 0;
}
