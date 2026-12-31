/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The messages of a match intro: the level name, the goal and the limit. A level name of any length stays inside the buffer
 * of the intro and ends in a terminator. The real game library runs over a pack held in memory. */
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

extern void Scene_ShowResultsGoal(void);
extern struct Preset *g_currentStagePreset;

enum { LEVEL = 27, MODE_NO_GOAL = 0, MODE_TIME_TRIAL = 3, GOAL_LAPS = 1, LINE = 40 };

static const char k_root[] = "pack";
static const char k_nameFile[] = "pack/levels/0027/section_08.bin";
static const char *level_name;

static MoTechFsKind memory_kind(void *, const char *path)
{
    if (strcmp(path, k_root) == 0) return MOTECH_FS_DIR;
    return strcmp(path, k_nameFile) == 0 ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

/* The section holds the bytes of the name and no terminator. */
static int memory_read(void *, const char *path, size_t max, void **data, size_t *size)
{
    const size_t length = strlen(level_name);
    if (strcmp(path, k_nameFile) != 0) return MOTECH_ERR_NOT_FOUND;
    Test_Check(length <= max, "the name fits a pack section");
    char *bytes = calloc(length + 1, 1);
    if (bytes == nullptr) return MOTECH_ERR_NOMEM;
    memcpy(bytes, level_name, length + 1);
    *data = bytes;
    *size = length;
    return MOTECH_OK;
}

/* Shows the intro of a level with this name and gives its messages. */
static const struct Shared_MenuContext *show(const char *name)
{
    level_name = name;
    Scene_ShowResultsGoal();
    return g_cinemaSequenceState;
}

int main(void)
{
    static const char long_name[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const MoTechFs memory = {.kind = memory_kind, .read = memory_read};
    struct Preset preset = {.laps = 2, .timeLimit = 95};
    MoTechVfs *vfs = motech_vfs_create();

    Test_Check(vfs != nullptr, "the pack is created");
    motech_vfs_set_fs(vfs, &memory);
    Test_Check(motech_vfs_add_layer(vfs, "pack", k_root) == MOTECH_OK && Scene_LevelsBind(vfs) == MOTECH_OK,
               "the pack is mounted");
    g_selectedLevelId = LEVEL;
    g_currentStagePreset = &preset;
    g_currentResultMode.kind = GOAL_LAPS;

    g_gameSettings.controllerMode = MODE_TIME_TRIAL;
    const struct Shared_MenuContext *intro = show("HOPELESS");
    Test_Check(intro->messageCount == 3 && strcmp(intro->messages[0], "HOPELESS") == 0, "the level name is the first line");
    Test_Check(strcmp(intro->messages[1], "tag the monkey 2 times") == 0, "the goal is the second line");
    Test_Check(strcmp(intro->messages[2], "in 1 minute and 35 seconds or less") == 0, "the limit is the third line");

    /* Each side of the steps from seconds to one minute and from one minute to two. */
    static const struct {
        int seconds;
        const char *line;
    } limits[] = {
        {1, "in 01 seconds or less"},
        {60, "in 60 seconds or less"},
        {61, "in 1 minute and 01 seconds or less"},
        {119, "in 1 minute and 59 seconds or less"},
        {120, "in 2 minutes or less"},
        {121, "in 2 minutes and 01 seconds or less"},
    };
    preset.laps = 1;
    for (size_t i = 0; i < sizeof limits / sizeof limits[0]; i++) {
        preset.timeLimit = limits[i].seconds;
        intro = show("HOPELESS");
        Test_Check(intro->messageCount == 3 && strcmp(intro->messages[1], "tag the monkey 1 time") == 0,
                   "one lap is one tag");
        Test_Check(strcmp(intro->messages[2], limits[i].line) == 0, limits[i].line);
    }

    /* The line of a trial that is not in play, as the mission tree shows it. */
    static const struct {
        LevelGoal goal;
        struct Preset preset;
        int mode;
        const char *line;
    } goals[] = {
        {{2, 0}, {.laps = 5}, 2, "acquire 5 frags"},          {{2, 0}, {.laps = 1}, 2, "acquire 1 frag"},
        {{0, 1}, {.rounds = 3}, 2, "acquire 3 team captures"}, {{0, 1}, {.rounds = 3}, 1, "capture the flag 3 times"},
        {{1, 2}, {.laps = 4}, 2, "acquire 4 creature tags"},  {{3, 1}, {.targetCount = 7}, 2, "acquire 7 team frags"},
        {{9, 1}, {.laps = 4}, 2, ""},
        /* A room of a run asks for team frags in the arenas of the cartridge bosses too. */
        {{3, 4}, {.targetCount = 7}, PLAY_MODE_TRIALS_GRAPH, "acquire 7 team frags"},
        {{3, 9}, {.targetCount = 1}, PLAY_MODE_TRIALS_GRAPH, "acquire 1 team frag"},
        {{3, 22}, {.targetCount = 7}, PLAY_MODE_TRIALS_GRAPH, "acquire 7 team frags"},
        {{3, 35}, {.targetCount = 7}, PLAY_MODE_TRIALS_GRAPH, "acquire 7 team frags"},
    };
    for (size_t i = 0; i < sizeof goals / sizeof goals[0]; i++) {
        char line[LINE] = "before";
        Scene_GoalLine(&goals[i].goal, &goals[i].preset, goals[i].mode, line, sizeof line);
        Test_Check(strcmp(line, goals[i].line) == 0, goals[i].line);
    }

    /* A stage of the cartridge in those arenas still asks for its boss. */
    static const int bosses[] = {4, 9, 22, 35};
    for (size_t i = 0; i < sizeof bosses / sizeof bosses[0]; i++) {
        char line[LINE] = "";
        Scene_GoalLine(&(LevelGoal){.kind = 3, .goal = bosses[i]}, &preset, 1, line, sizeof line);
        Test_Check(strncmp(line, "defeat ", 7) == 0, "a cartridge trial names its boss");
    }

    g_gameSettings.controllerMode = MODE_NO_GOAL;
    intro = show("");
    Test_Check(intro->messageCount == 1 && intro->messages[0][0] == '\0', "a level with an empty name shows an empty line");

    /* One byte short of the line, the exact line, one byte over it, and a name longer than the buffer. */
    static const size_t lengths[] = {LINE - 2, LINE - 1, LINE, LINE + 1, sizeof long_name - 1};
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; i++) {
        char name[sizeof long_name] = "";
        const size_t shown = lengths[i] < LINE - 1 ? lengths[i] : LINE - 1;
        memcpy(name, long_name, lengths[i]);
        intro = show(name);
        Test_Check(strlen(intro->messages[0]) == shown && memcmp(intro->messages[0], long_name, shown) == 0,
                   "a long level name is cut to the line");
    }
    motech_vfs_destroy(vfs);
    puts("results_goal: ok");
    return 0;
}
