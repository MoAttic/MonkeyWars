/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The rows of the pack arenas set the match to them and start them as Blood Lust with no cup. Two packs are faked, so the
 * order runs on from one pack to the next.
 */
#include <string.h>

#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "assets/pack_additive.h"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/ui_screen.h"

#include "../test_check.h"
#include "../test_text.h"

extern int Setup_Choose(int row);
extern int Setup_Confirm(void);
extern void Setup_Release(void);
extern const Pack_Arena *Setup_PackArena(int index);

Shared_World g_world;
static MatchState s_match;
static size_t s_packs = 2;
static s32 s_cup, s_stages, s_kind, s_level;

static Pack_Arena s_yard[] = {{.level = 64, .title = "yard"}, {.level = 65, .title = "Back Yard"}};
static const Pack_Arena s_spare[] = {{.level = 66, .title = "shed"}};
static const Pack_Additive s_additive[] = {{.id = "fixture", .arenas = s_yard, .arena_count = 2},
                                           {.id = "spare", .arenas = s_spare, .arena_count = 1}};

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

/**
 * Runs the checks of the pack rows.
 * @return 0 when every check passed.
 */
int main(void) {
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.packs == 3, "the arenas of all packs are counted");
    Test_Check(Setup_PackArena(2) == &s_spare[0] && !Setup_PackArena(3) && !Setup_PackArena(-1), "they run on by pack");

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
               "the chains of the cartridge are as before");

    Setup_Release();
    s_yard[0].hidden = true;
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.packs == 2 && Setup_PackArena(0) == &s_yard[1] &&
                   Setup_PackArena(1) == &s_spare[0] && !Setup_PackArena(2),
               "a hidden arena has no row");
    Setup_Release();
    s_packs = 0;
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.packs == 0 && Setup_Choose(MATCH_ROW_PACK) == MOTECH_ERR_NOT_FOUND,
               "with no pack there is no pack row");
    return 0;
}
