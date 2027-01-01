/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the game says about a room of a Trials run: its name and its mode in the preview beside the map, and the lines over the flythrough of its
 * arena. The real flow, map page and flythrough run over the game library. The level names, the pack arena, the models and the
 * screen registry are stand ins, and the rooms are written into a started run. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "PORT/QUICKMATCH.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/pack.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Scene_ShowResultsGoal(void);
extern struct Preset *g_currentStagePreset;
extern struct ResultsOptionEntry g_trialCatalogueStages[];

enum { MODE_ONE_PLAYER = 1, LINES = 5, LINE_BYTES = 40 };

static const Pack_Arena s_yard = {.level = PACK_LEVEL_FIRST, .name = "fixture:yard", .title = "THE LONG YARD OF THE FIXTURE PACK, NO 1"};

/* ---- the stand ins ---- */

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    return level == PACK_LEVEL_FIRST ? &s_yard : nullptr;
}
void *Scene_FindActorDefinition(Shared_World *world, s32 kind, s32 character) {
    (void)world;
    (void)kind;
    (void)character;
    return nullptr;
}
int UI_ScreenRegister(const UI_ScreenDef *def) {
    (void)def;
    return MOTECH_OK;
}
static MoTechFsKind level_kind(void *user, const char *path) {
    (void)user;
    return strcmp(path, "pack") == 0 ? MOTECH_FS_DIR : MOTECH_FS_FILE;
}
/* Every level of the cartridge has the same name. */
static int level_read(void *user, const char *path, size_t max, void **data, size_t *size) {
    static const char name[] = "CATHEDRAL";
    (void)user;
    if (strstr(path, "section_08.bin") == nullptr || max < sizeof name) {
        return MOTECH_ERR_NOT_FOUND;
    }
    *data = calloc(1, sizeof name);
    if (*data == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    memcpy(*data, name, sizeof name);
    *size = sizeof name;
    return MOTECH_OK;
}

/* ---- the rooms ---- */

typedef struct Case {
    TrialsRoom room;
    const char *name, *mode;
    const char *line[LINES]; /* nullptr past the last one */
} Case;

static const Case cases[] = {
    {{.kind = TRIALS_MATCH, .level = 1, .mode = TRIALS_BLOODLUST, .goal = 6, .minutes = 5},
     "CATHEDRAL", "BLOOD LUST", {"CATHEDRAL", "BLOODLUST", "acquire 6 frags", "in 5 minutes or less"}},
    {{.kind = TRIALS_MATCH, .level = 1, .mode = TRIALS_BLOODLUST, .goal = 1, .minutes = 1},
     "CATHEDRAL", "BLOOD LUST", {"CATHEDRAL", "BLOODLUST", "acquire 1 frag", "in 1 minute or less"}},
    {{.kind = TRIALS_MATCH, .level = 1, .mode = TRIALS_FRAG_TAG, .goal = 1, .minutes = 2},
     "CATHEDRAL", "FRAG TAG", {"CATHEDRAL", "FRAG TAG", "tag the monkey 1 time", "in 2 minutes or less"}},
    {{.kind = TRIALS_BONUS, .level = 1, .mode = TRIALS_FRAG_TAG, .goal = 3, .minutes = 5},
     "CATHEDRAL", "FRAG TAG BONUS", {"CATHEDRAL", "FRAG TAG BONUS", "tag the monkey 3 times", "in 5 minutes or less"}},
    {{.kind = TRIALS_BONUS, .level = 1, .mode = TRIALS_BLOODLUST, .goal = 6},
     "CATHEDRAL", "BLOOD LUST BONUS", {"CATHEDRAL", "BLOODLUST BONUS", "acquire 6 frags"}},
    {{.kind = TRIALS_CHALLENGE, .level = 1, .mode = TRIALS_BLOODLUST, .goal = 18, .minutes = 5},
     "CATHEDRAL", "BLOOD LUST CHALLENGE", {"CATHEDRAL", "BLOODLUST CHALLENGE", "acquire 18 frags", "in 5 minutes or less"}},
    {{.kind = TRIALS_CHALLENGE, .level = 1, .mode = TRIALS_TEAM, .goal = 10, .minutes = 5},
     "CATHEDRAL", "TEAM CHALLENGE", {"CATHEDRAL", "TEAM BLOODLUST CHALLENGE", "acquire 10 team frags", "in 5 minutes or less"}},
    /* The arenas of the four bosses of the cartridge, in a room with no boss. */
    {{.kind = TRIALS_MATCH, .level = 4, .mode = TRIALS_TEAM, .goal = 8, .minutes = 5},
     "CATHEDRAL", "TEAM", {"CATHEDRAL", "TEAM BLOODLUST", "acquire 8 team frags", "in 5 minutes or less"}},
    {{.kind = TRIALS_MATCH, .level = 9, .mode = TRIALS_TEAM, .goal = 1, .minutes = 5},
     "CATHEDRAL", "TEAM", {"CATHEDRAL", "TEAM BLOODLUST", "acquire 1 team frag", "in 5 minutes or less"}},
    {{.kind = TRIALS_MATCH, .level = 22, .mode = TRIALS_TEAM, .goal = 8, .minutes = 5},
     "CATHEDRAL", "TEAM", {"CATHEDRAL", "TEAM BLOODLUST", "acquire 8 team frags", "in 5 minutes or less"}},
    {{.kind = TRIALS_MATCH, .level = 35, .mode = TRIALS_TEAM, .goal = 8, .minutes = 5},
     "CATHEDRAL", "TEAM", {"CATHEDRAL", "TEAM BLOODLUST", "acquire 8 team frags", "in 5 minutes or less"}},
    {{.kind = TRIALS_MINI_BOSS, .level = 1, .mode = TRIALS_TEAM, .boss = "lord-of-the-dead", .minutes = 10, .respawns = 1},
     "LORD OF THE DEAD", "MINI-BOSS", {"CATHEDRAL", "MINI-BOSS", "defeat LORD OF THE DEAD", "in 10 minutes or less", "with 1 life"}},
    {{.kind = TRIALS_BOSS, .level = 35, .mode = TRIALS_TEAM, .boss = "tal-set", .minutes = 10, .respawns = 3},
     "TAL SET", "BOSS", {"CATHEDRAL", "BOSS FIGHT", "defeat TAL SET", "in 10 minutes or less", "with 3 lives"}},
    /* A pack arena with a title and a champion of a pack with a name as long as a line. The name is cut to the line. */
    {{.kind = TRIALS_MINI_BOSS, .level = PACK_LEVEL_FIRST, .mode = TRIALS_TEAM, .boss = "fixture:the-longest-named-warden-of-all-packs",
      .minutes = 10, .respawns = 3},
     "THE LONGEST NAMED WARDEN OF ALL PACKS", "MINI-BOSS",
     {"THE LONG YARD OF THE FIXTURE PACK, NO 1", "MINI-BOSS", "defeat THE LONGEST NAMED WARDEN OF ALL ", "in 10 minutes or less",
      "with 3 lives"}},
    {{.kind = TRIALS_MATCH, .level = PACK_LEVEL_FIRST, .mode = TRIALS_BLOODLUST, .goal = 6, .minutes = 5},
     "THE LONG YARD OF THE FIXTURE PACK, NO 1", "BLOOD LUST",
     {"THE LONG YARD OF THE FIXTURE PACK, NO 1", "BLOODLUST", "acquire 6 frags", "in 5 minutes or less"}},
};

/**
 * Puts the run on a room, as the launch of its match does.
 * @param room The room.
 */
static void enter(const TrialsRoom *room) {
    static struct Preset preset;
    TrialsRun *run = TrialsFlow_Run();
    run->page.rooms = 1;
    run->page.room[0] = *room;
    run->at = room->id;
    g_selectedLevelId = room->level;
    g_currentResultMode = (LevelGoal){.kind = room->mode, .goal = room->level};
    Test_Check(TrialsMatch_FillPreset(room, &preset) == MOTECH_OK, "the room fits a preset");
    g_currentStagePreset = &preset;
}

static void check_words(void) {
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const Case *want = &cases[i];
        enter(&want->room);
        Test_Check(strcmp(G_TrialsName(), want->name) == 0, "the preview names the arena or the boss alone");
        Test_Check(strcmp(G_TrialsMode(), want->mode) == 0, want->mode);

        Scene_ShowResultsGoal();
        const struct Shared_MenuContext *intro = g_cinemaSequenceState;
        int lines = 0;
        for (; lines < LINES && want->line[lines] != nullptr; lines++) {
            Test_Check(lines < intro->messageCount && strcmp(intro->messages[lines], want->line[lines]) == 0, want->line[lines]);
            Test_Check(strlen(want->line[lines]) < LINE_BYTES, "a line fits its slot");
        }
        Test_Check(intro->messageCount == lines, "the flythrough has no other line");
    }
}

/* The Trials of the cartridge say the match type of the stage under the cursor, whatever run was left. */
static void check_other_modes(void) {
    static const char *const words[] = {"CAPTURE THE FLAG", "FRAG TAG", "BLOOD LUST", "TEAM BLOOD LUST"};
    g_gameSettings.controllerMode = MODE_ONE_PLAYER;
    for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
        g_trialCatalogue.selection = i;
        const int kind = g_trialCatalogueStages[i].first;
        Test_Check(kind >= 0 && kind < 4 && strcmp(G_TrialsMode(), words[kind]) == 0, "a stage of the mission tree says its mode");
    }
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    TrialsFlow_Run()->phase = TRIALS_PHASE_NONE;
    Test_Check(G_TrialsMode()[0] == '\0' && TrialsFlow_ModeTitle()[0] == '\0' && TrialsFlow_Room() == nullptr, "no run has no mode");
}

int main(void) {
    const MoTechFs memory = {.kind = level_kind, .read = level_read};
    MoTechEngine *engine = motech_engine_create(nullptr);
    MoTechVfs *vfs = motech_vfs_create();

    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options are there");
    Sys_EngineBind(engine);
    Test_Check(vfs != nullptr, "the pack is created");
    motech_vfs_set_fs(vfs, &memory);
    Test_Check(motech_vfs_add_layer(vfs, "pack", "pack") == MOTECH_OK && Scene_LevelsBind(vfs) == MOTECH_OK, "the pack is mounted");

    UI_ScreensTrials();
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_localPlayerProfiles[0].fresh = 1; /* a player with no card, whose save stays in memory */
    UI_SelectStateGet()->trial.campaign = (TrialsCampaign){.graph = TRIALS_ENDLESS_KEY};
    Test_Check(TrialsFlow_Begin() == MOTECH_OK && TrialsFlow_Run() != nullptr, "a run starts");
    check_words();
    check_other_modes();

    TrialsFlow_Shutdown();
    motech_vfs_destroy(vfs);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("trials_room_words: ok");
    return 0;
}
