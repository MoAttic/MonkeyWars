/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The rows of the pack arenas set the match to them, list the modes they play and start the chosen one with no cup. Two packs
 * are faked, so the order runs on from one pack to the next.
 */
#include <string.h>

#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "assets/pack_additive.h"
#include "audio/s_events.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/ui_screen.h"

#include "../test_check.h"
#include "../test_text.h"

extern int Setup_Choose(int row);
extern int Setup_ChooseKind(int row);
extern int Setup_TurnMode(int delta);
extern int Setup_ChooseHead(int row);
extern int Setup_Confirm(void);
extern void Setup_Release(void);
extern const Pack_Arena *Setup_PackArena(int index);

Shared_World g_world;
static MatchState s_match;
static size_t s_packs = 2;
static s32 s_cup, s_stages, s_kind, s_level;

static constexpr uint32_t FRAG = 1u << PACK_MODE_FRAG, TEAM = 1u << PACK_MODE_TEAM, TAG = 1u << PACK_MODE_TAG;
static constexpr uint32_t FLAG = 1u << PACK_MODE_FLAG;

static Pack_Arena s_yard[] = {{.level = 64, .title = "yard", .modes = FRAG},
                              {.level = 65, .title = "Back Yard", .modes = FRAG | TEAM | TAG | FLAG}};
static const Pack_Arena s_spare[] = {{.level = 66, .title = "shed", .modes = TAG},
                                     {.level = 67, .title = "lair", .modes = 1u << PACK_MODE_BOSS}};
static const Pack_Additive s_additive[] = {{.id = "fixture", .arenas = s_yard, .arena_count = 2},
                                           {.id = "spare", .arenas = s_spare, .arena_count = 2}};

size_t Pack_AdditiveCount(void) {
    return s_packs;
}

const Pack_Additive *Pack_AdditiveAt(size_t index) {
    return index < s_packs ? &s_additive[index] : nullptr;
}

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    (void)pack;
    (void)list;
    (void)id;
    (void)why;
}

MatchState *Match_StateGet(void) {
    return &s_match;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    (void)voice;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

int ScenarioSetup_GetCategoryEntryCount(int index) {
    (void)index;
    return 5;
}

int ScenarioSetup_CategoryToList(int category) {
    Test_Check(category >= 0 && category < MATCH_CATEGORY_COUNT, "the cup tables never see the pack category");
    return category;
}

s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection) {
    (void)gameMode;
    return arenaSelection;
}

void ScenarioSetup_ClearFlagBits(void) {
}

void ScenarioSetup_SetCupCategory(s32 value) {
    s_cup = value;
}

void ScenarioSetup_SetCupStageCount(s32 value) {
    s_stages = value;
}

s32 ScenarioSetup_StartRandomCupStage(void) {
    return 1;
}

void Random_SetSelectedStage(s32 kind, s32 level) {
    s_kind = kind;
    s_level = level;
}

void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity) {
    (void)world;
    (void)level;
    Test_Text(name, (size_t)capacity, "base");
}

/** Finds a mode of the game by its place on a page, where one that takes teams stands twice, alone and in teams. */
static MatchKind own_mode(int place) {
    const MoTechGameModes *modes = Modes_All();
    for (uint32_t i = 0; i < modes->count; i++) {
        const int ways = (modes->defs[i]->traits & MOTECH_GAME_TRAIT_TEAMS) != 0 ? 2 : 1;
        if (!Modes_PlaysAnywhere(modes->defs[i])) {
            continue;
        }
        if (place < ways) {
            return (MatchKind){MODES_KIND_FIRST + (int)i, modes->defs[i]->title, place == 1};
        }
        place -= ways;
    }
    return (MatchKind){0};
}

/** Counts the modes of the game a page has. */
static int own_modes(void) {
    int count = 0;
    while (own_mode(count).title) {
        count++;
    }
    return count;
}

/** Checks the modes of the arena the match is set to: some of the cartridge, then every mode that needs only start points. */
static void check_kinds(const int *types, int count) {
    Test_Check(s_match.kind_count == count + own_modes() && s_match.kind_count <= MATCH_KIND_ROWS && s_match.kind_chosen == 0,
               "the page has room for the modes and starts on the first");
    for (int i = 0; i < s_match.kind_count; i++) {
        const MatchKind *kind = &s_match.kind[i];
        const bool cartridge = i < count;
        const int type = cartridge ? types[i] : own_mode(i - count).type;
        const bool sides = cartridge ? types[i] == PACK_MODE_TEAM || types[i] == PACK_MODE_FLAG : own_mode(i - count).sides;
        Test_Check(kind->type == type && kind->sides == sides && kind->title,
                   "the listed modes come first, then those of the game alone and in teams, each with its title");
    }
}

/** An arena starts in the mode chosen on its page, and only in one that it plays. */
static void check_modes(void) {
    static const int one[] = {PACK_MODE_FRAG}, four[] = {PACK_MODE_FRAG, PACK_MODE_TEAM, PACK_MODE_TAG, PACK_MODE_FLAG};
    static const int tag[] = {PACK_MODE_TAG};
    Test_Check(Setup_Choose(MATCH_ROW_PACK) == MOTECH_OK, "the first arena");
    check_kinds(one, 1);
    Test_Check(Setup_Choose(MATCH_ROW_PACK + 2) == MOTECH_OK, "the arena of Frag Tag");
    check_kinds(tag, 1);
    Test_Check(Setup_Choose(MATCH_ROW_PACK + 1) == MOTECH_OK, "the arena that lists the most");
    check_kinds(four, 4);
    for (int place = 0; place < s_match.kind_count; place++) {
        Test_Check(Setup_ChooseKind(MATCH_ROW_KIND + place) == MOTECH_OK && s_match.kind_chosen == place &&
                       Setup_Confirm() == MOTECH_OK && s_kind == s_match.kind[place].type && s_level == 65,
                   "the match starts in the chosen mode");
    }
    const int last = s_match.kind_chosen;
    Test_Check(Setup_ChooseKind(MATCH_ROW_KIND - 1) == MOTECH_ERR_NOT_FOUND &&
                   Setup_ChooseKind(MATCH_ROW_KIND + s_match.kind_count) == MOTECH_ERR_NOT_FOUND && s_match.kind_chosen == last,
               "a row past the modes is refused");
}

/** The mode of the map page turns through the four heads, the modes past them and the pack arenas, around both ends. */
static void check_turns(void) {
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY + 2) == MOTECH_OK && s_match.map_first == 0 && s_match.map_count == 5 &&
                   s_match.map_end == 5 && strcmp(s_match.map[0], "GAUNTLET") == 0 && strcmp(s_match.map[2], "BASE") == 0,
               "the page lists the Gauntlet and every map of the mode");
    for (int category = 1; category < MATCH_CATEGORY_COUNT; category++)
        Test_Check(Setup_TurnMode(1) == MOTECH_OK && s_match.category == category && s_match.selection == 0, "the next head");
    const int extras = own_modes();
    int teamed = 0;
    for (int i = 0; i < extras; i++) {
        const MatchKind mode = own_mode(i);
        teamed += mode.sides;
        Test_Check(Setup_TurnMode(1) == MOTECH_OK && s_match.category == 0 && s_match.selection == 2 && s_match.extra.title &&
                       s_match.extra.type == mode.type && s_match.extra.sides == mode.sides && Match_HasSides(&s_match) == mode.sides,
                   "a mode past the four stands on the map of the first head that was chosen last");
        Test_Check(s_match.map_first == 1 && s_match.map_count == 4, "and lists its maps with no Gauntlet");
        Test_Check(Setup_Confirm() == MOTECH_OK && s_cup == -1 && s_kind == s_match.extra.type && s_level == 2, "it starts as that mode there");
    }
    Test_Check(teamed > 0 && extras > teamed, "the game has modes past the four, and those with teams stand twice");
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY + 3) == MOTECH_OK && s_match.extra.title, "another map keeps the mode");
    Test_Check(Setup_TurnMode(1) == MOTECH_OK && s_match.category == MATCH_CATEGORY_PACK && !s_match.extra.title, "the pack arenas come last");
    Test_Check(Setup_TurnMode(1) == MOTECH_OK && s_match.category == 0 && s_match.selection == 3 && !s_match.extra.title &&
                   Setup_TurnMode(-1) == MOTECH_OK && s_match.category == MATCH_CATEGORY_PACK,
               "and the first head follows them, on the map it was left on");
    Test_Check(Setup_ChooseHead(MATCH_ROW_HEAD + 2) == MOTECH_OK && s_match.category == 2 &&
                   Setup_ChooseHead(MATCH_ROW_HEAD + MATCH_CATEGORY_PACK) == MOTECH_OK && s_match.category == MATCH_CATEGORY_PACK &&
                   Setup_ChooseHead(MATCH_ROW_HEAD) == MOTECH_OK && s_match.category == 0,
               "a press on a head chooses its mode");
    Test_Check(Setup_ChooseHead(MATCH_ROW_HEAD - 1) == MOTECH_ERR_NOT_FOUND &&
                   Setup_ChooseHead(MATCH_ROW_HEAD + MATCH_CATEGORY_PACK + 1) == MOTECH_ERR_NOT_FOUND && s_match.category == 0,
               "a row that is no head is refused");
}

/**
 * Runs the checks of the pack rows.
 * @return 0 when every check passed.
 */
int main(void) {
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.packs == 3, "the arenas of all packs are counted");
    Test_Check(Setup_PackArena(2) == &s_spare[0] && !Setup_PackArena(3) && !Setup_PackArena(-1),
               "they run on by pack, without an arena that no menu can start");

    Test_Text(s_match.plan, sizeof s_match.plan, "plan/64");
    Test_Check(Setup_Choose(MATCH_ROW_PACK + 1) == MOTECH_OK && s_match.category == MATCH_CATEGORY_PACK &&
                   s_match.selection == 2 && s_match.selection_count == 4 && s_match.category_count == MATCH_CATEGORY_COUNT,
               "a pack row sets its arena, entry 0 stays a Gauntlet");
    Test_Check(strcmp(s_match.arena, "BACK YARD") == 0 && s_match.plan[0] == '\0', "its title shows and its plan is asked for");
    Test_Check(Setup_Confirm() == MOTECH_OK && s_cup == -1 && s_stages == 2 && s_kind == 2 && s_level == 65,
               "it starts as Blood Lust on its level with no cup");
    Test_Check(Setup_Choose(MATCH_ROW_PACK + 3) == MOTECH_ERR_NOT_FOUND && s_match.selection == 2,
               "a row past the last arena is no entry");
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY + 1) == MOTECH_OK && s_match.category == 0 && strcmp(s_match.arena, "BASE") == 0,
               "the maps of the cartridge are as before");
    Test_Check(s_match.kind_count == 0 && Setup_ChooseKind(MATCH_ROW_KIND) == MOTECH_ERR_NOT_FOUND,
               "and an arena of the cartridge has no mode page");
    check_modes();
    check_turns();

    Setup_Release();
    s_yard[0].hidden = true;
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.packs == 2 && Setup_PackArena(0) == &s_yard[1] &&
                   Setup_PackArena(1) == &s_spare[0] && !Setup_PackArena(2),
               "a hidden arena has no row");
    Setup_Release();
    s_packs = 0;
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.packs == 0 && Setup_Choose(MATCH_ROW_PACK) == MOTECH_ERR_NOT_FOUND &&
                   Setup_ChooseHead(MATCH_ROW_HEAD + MATCH_CATEGORY_PACK) == MOTECH_ERR_NOT_FOUND,
               "with no pack there is no pack row and no mark");
    Test_Check(Setup_TurnMode(-1) == MOTECH_OK && s_match.extra.title, "and back from the first head is the last mode");
    return 0;
}
