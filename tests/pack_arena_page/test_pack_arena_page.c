/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The modes of Create Match, their teams and their arenas, and the rotation through them. Two packs are faked, so the order runs on
 * from one pack to the next, and the levels of the cartridge come in the order of the stages of a faked mission tree.
 */
#include <string.h>

#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "PORT/ARENA_ROTATION.H"
#include "TYPES.H"
#include "assets/pack_additive.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/ui_screen.h"

#include "../test_check.h"
#include "../test_text.h"

extern int Setup_Choose(int row);
extern int Setup_TurnMode(int delta);
extern int Setup_TurnSides(void);
extern int Setup_Confirm(void);
extern void Setup_Release(void);
extern int Setup_Return(int type, int level);
extern const Pack_Arena *Setup_PackArena(int index);

Shared_World g_world;
struct ResultsOptionEntry g_trialCatalogueStages[TRIAL_CATALOGUE_COUNT];
static MatchState s_match;
static size_t s_packs = 2;
static s32 s_kind, s_level;
static u32 s_random;

static constexpr uint32_t FRAG = 1u << PACK_MODE_FRAG, TEAM = 1u << PACK_MODE_TEAM, TAG = 1u << PACK_MODE_TAG;
static constexpr uint32_t FLAG = 1u << PACK_MODE_FLAG;
/** The levels of a list of the cartridge in this test: list n names the levels 10 * n + 1 to 10 * n + LISTED. */
enum { LISTED = 9, LISTS = 4 };

static Pack_Arena s_yard[] = {{.level = 64, .title = "yard", .modes = FRAG},
                              {.level = 65, .title = "Back Yard", .modes = FRAG | TEAM | TAG | FLAG}};
static const Pack_Arena s_spare[] = {{.level = 66, .title = "shed", .modes = TAG | TEAM},
                                     {.level = 67, .title = "lair", .modes = 1u << PACK_MODE_BOSS},
                                     {.level = 68, .title = "cage", .modes = TAG}};
static const Pack_Additive s_additive[] = {{.id = "fixture", .arenas = s_yard, .arena_count = 2},
                                           {.id = "spare", .arenas = s_spare, .arena_count = 3}};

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

void Awards_ModeRecord(int player, int type, MatchRecord *out) {
    (void)player;
    (void)type;
    *out = (MatchRecord){0};
}

int UI_ScreenRefresh(int owner) {
    Test_Check(owner == MATCH_SCREEN_MODE || owner == MATCH_SCREEN_MAPS, "a turn draws its own page again");
    return MOTECH_OK;
}

int ScenarioSetup_GetCategoryEntryCount(int index) {
    Test_Check(index >= 0 && index < LISTS, "a list of the cartridge");
    return LISTED + 1;
}

s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection) {
    return 10 * gameMode + arenaSelection;
}

s32 Graphu64_NextRandom(void) {
    s_random = s_random * 1103515245u + 12345u;
    return (s32)(s_random >> 16u & 0x7FFFu);
}

void Random_SetSelectedStage(s32 kind, s32 level) {
    s_kind = kind;
    s_level = level;
}

void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Test_Text(name, (size_t)capacity, level == 21 ? "Grim Retreat" : "base");
}

/** Lays the levels of the four lists over the stages of the tree, one of each list after another. */
static void lay_tree(void) {
    for (int stage = 0; stage < TRIAL_CATALOGUE_COUNT; stage++) {
        g_trialCatalogueStages[stage].second = 10 * (stage % LISTS) + stage / LISTS + 1;
    }
}

/** Turns the page to a mode by its title. */
static void go_to(const char *title) {
    for (int i = 0; i < s_match.mode_count && strcmp(s_match.mode.title, title) != 0; i++) {
        Test_Check(Setup_TurnMode(1) == MOTECH_OK, "the next mode");
    }
    Test_Check(strcmp(s_match.mode.title, title) == 0, "the page has the mode");
}

/** The three modes follow each other around both ends, two of them are played one way alone, and a choice of teams outlives them. */
static void check_modes(void) {
    static const struct {
        const char *title;
        bool fixed, sides;
        int arenas;
    } modes[] = {{"mode_blood_lust", false, false, TRIAL_CATALOGUE_COUNT + 2},  {"mode_frag_tag", true, false, LISTED},
                 {"mode_capture_the_flag", true, true, LISTED + 1}};
    enum { MODES = sizeof modes / sizeof modes[0] };
    Test_Check(s_match.mode_count == MODES && s_match.entry == MATCH_ENTRY_RANDOM, "there are three, and the page opens on the question mark");
    for (int teams = 0; teams < 2; teams++) {
        go_to(modes[0].title);
        Test_Check(teams == 0 || (Setup_TurnSides() == MOTECH_OK && s_match.mode.type == MODES_KIND_TEAM_BLOOD_LUST), "Blood Lust in teams");
        for (int i = 0; i < MODES; i++) {
            bool found = false;
            for (int k = 0; k < MODES; k++) {
                if (strcmp(s_match.mode.title, modes[k].title) == 0) {
                    const bool sides = modes[k].fixed ? modes[k].sides : teams == 1;
                    const int arenas = modes[k].arenas; /* two pack arenas take teams, and two play alone */
                    found = true;
                    Test_Check(s_match.mode.fixed == modes[k].fixed && s_match.mode.sides == sides && s_match.arenas == arenas,
                               "each has its teams and its arenas");
                    const MatchMode before = s_match.mode;
                    Test_Check(!before.fixed || (Setup_TurnSides() == MOTECH_OK && s_match.mode.sides == before.sides), "a fixed one does not turn");
                }
            }
            Test_Check(found && Setup_TurnMode(1) == MOTECH_OK, "it is one of the three");
        }
        Test_Check(s_match.mode_place == 0 && Setup_TurnMode(-1) == MOTECH_OK && s_match.mode_place == MODES - 1 && Setup_TurnMode(1) == MOTECH_OK,
                   "they go round both ways");
    }
    Test_Check(Setup_TurnSides() == MOTECH_OK && s_match.mode.type == MODES_KIND_BLOOD_LUST, "and back without teams");
}

/** A row of the map page sets its arena, whose level starts, and an arena stays chosen in the next mode that plays on it. */
static void check_rows(void) {
    enum { FIRST = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA };
    go_to("mode_blood_lust");
    for (int entry = 0; entry < MATCH_ENTRY_ARENA + s_match.arenas; entry++) {
        Test_Check(Setup_Choose(MATCH_ROW_ENTRY + entry) == MOTECH_OK && s_match.entry == entry, "a row and its entry");
    }
    Test_Check(Setup_Choose(FIRST + 2) == MOTECH_OK && strcmp(s_match.arena, "GRIM RETREAT") == 0 && s_match.level == 21 && !s_match.packed,
               "the arenas stand in the order of the mission tree");
    Test_Check(Setup_Confirm() == MOTECH_OK && s_kind == MODES_KIND_BLOOD_LUST && s_level == 21 && !Rotation_Runs(), "one starts with no rotation");
    Test_Check(Setup_Choose(FIRST + 1) == MOTECH_OK && s_match.level == 11 && Setup_TurnMode(1) == MOTECH_OK && s_match.mode.type == MODES_KIND_FRAG_TAG &&
                   s_match.level == 11 && Setup_TurnMode(-1) == MOTECH_OK && s_match.level == 11,
               "one that Frag Tag lists stays in both modes");
    Test_Text(s_match.plan, sizeof s_match.plan, "plan/64");
    Test_Check(Setup_Choose(FIRST + TRIAL_CATALOGUE_COUNT + 1) == MOTECH_OK && s_match.packed && s_match.level == -1 && s_match.plan[0] == '\0' &&
                   strcmp(s_match.arena, "BACK YARD") == 0 && Setup_Confirm() == MOTECH_OK && s_level == 65,
               "those of the packs follow, and their plan is asked for");
    Test_Check(Setup_TurnMode(-1) == MOTECH_OK && s_match.mode.type == MODES_KIND_CAPTURE_THE_FLAG, "the mode before Blood Lust");
    Test_Check(s_match.packed && s_match.entry == FIRST - MATCH_ROW_ENTRY + LISTED, "and one stays in a mode it lists");
    go_to("mode_frag_tag");
    for (int place = 0; place < LISTED; place++) {
        Test_Check(Setup_Choose(FIRST + place) == MOTECH_OK && s_match.level / 10 == MODES_KIND_FRAG_TAG, "Frag Tag plays on its own levels alone");
    }
    go_to("mode_capture_the_flag");
    Test_Check(s_match.entry == MATCH_ENTRY_RANDOM, "a mode that does not play on the arena starts on the question mark");
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY) == MOTECH_OK && strcmp(s_match.arena, "RANDOM") == 0 && Setup_TurnMode(1) == MOTECH_OK &&
                   s_match.entry == MATCH_ENTRY_RANDOM,
               "and RANDOM stands in every mode");
    const int strangers[] = {-1, 0, MATCH_ROW_STRAP, MATCH_ROW_ENTRY - 1, FIRST + s_match.arenas, INT32_MAX, INT32_MIN};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        Test_Check(Setup_Choose(strangers[i]) == MOTECH_ERR_NOT_FOUND, "any other row is no entry");
    }
}

/** GAUNTLET plays every arena once in the order of the map, and RANDOM never the same twice in a row, without end. */
static void check_rotation(void) {
    go_to("mode_blood_lust");
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET) == MOTECH_OK && strcmp(s_match.arena, "GAUNTLET") == 0 && Setup_Confirm() == MOTECH_OK && Rotation_Runs(),
               "the Gauntlet starts");
    for (int place = 0; place < s_match.arenas; place++) {
        Test_Check(s_kind == MODES_KIND_BLOOD_LUST && s_level == Arenas_Level(MODES_KIND_BLOOD_LUST, place), "in the order of the map");
        Test_Check(Rotation_Leads() == (place + 1 < s_match.arenas) && Rotation_Next() == (place + 1 < s_match.arenas),
                   "and ends after the last arena");
    }
    Test_Check(!Rotation_Next(), "for good");
    bool seen[80] = {false};
    int different = 0;
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY + MATCH_ENTRY_RANDOM) == MOTECH_OK && Setup_Confirm() == MOTECH_OK, "RANDOM starts");
    for (int i = 0; i < 2000; i++) {
        const s32 before = s_level;
        different += !seen[s_level];
        seen[s_level] = true;
        Test_Check(Rotation_Leads() && Rotation_Next() && s_level != before && s_kind == MODES_KIND_BLOOD_LUST, "another arena follows each match");
    }
    Test_Check(different == s_match.arenas, "and each of them comes");
    Rotation_End();
    Test_Check(!Rotation_Runs() && !Rotation_Leads() && !Rotation_Next(), "a rotation that was ended starts no match");
    Test_Check(Arenas_Level(MODES_KIND_FRAG_TAG, -1) == -1 && Arenas_Level(MODES_KIND_FRAG_TAG, INT32_MAX) == -1 &&
                   Arenas_Pack(MODES_KIND_FRAG_TAG, -1) == nullptr,
               "no arena stands outside the list");
}

/** ARENAS after a match finds the mode, its teams and the arena again, though the start of the match forgot the choice. */
static void check_return(void) {
    static const int types[] = {MODES_KIND_BLOOD_LUST, MODES_KIND_TEAM_BLOOD_LUST, MODES_KIND_FRAG_TAG, MODES_KIND_CAPTURE_THE_FLAG};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        const int level = Arenas_Level(types[i], 1);
        Setup_Release();
        Test_Check(Setup_Return(types[i], level) == MOTECH_OK && Setup_Prepare() == MOTECH_OK && s_match.mode.type == types[i] &&
                       s_match.entry == MATCH_ENTRY_ARENA + 1 && s_match.arenas == Arenas_Count(types[i]),
                   "the page stands on the match that was played");
        Test_Check(Setup_Choose(MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA) == MOTECH_OK && Setup_Confirm() == MOTECH_OK && s_kind == types[i] &&
                       s_level == Arenas_Level(types[i], 0),
                   "and another arena starts in its mode");
    }
    Test_Check(Setup_Return(MODES_KIND_BLOOD_LUST, -1) == MOTECH_OK && s_match.entry == MATCH_ENTRY_RANDOM, "a level it lacks stands on the question mark");
    Test_Check(Setup_Return(INT32_MAX, 0) == MOTECH_ERR_NOT_FOUND, "a type no mode has is refused");
    Setup_Release();
    s_match.teams_wanted = false;
    Test_Check(Setup_Prepare() == MOTECH_OK, "a new visit starts over");
}

/** The map of a mode has the pack arenas with the places it needs, and no square for any other one. None has the pads of Frag Tag. */
static void check_omitted(void) {
    static const char *const titles[] = {"YARD", "BACK YARD", "SHED", "LAIR", "CAGE"};
    enum : unsigned { YARD = 1, BACK = 2, SHED = 4 };
    static const struct {
        const char *mode;
        bool teams;
        unsigned shown;
    } cases[] = {{"mode_blood_lust", false, YARD | BACK},          {"mode_blood_lust", true, BACK | SHED},
                 {"mode_frag_tag", false, 0},                      {"mode_capture_the_flag", true, BACK}};
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
        go_to(cases[c].mode);
        Test_Check(s_match.mode.fixed || s_match.mode.sides == cases[c].teams || Setup_TurnSides() == MOTECH_OK, "the teams of the case");
        unsigned shown = 0;
        for (int place = 0; place < s_match.arenas; place++) {
            for (size_t t = 0; t < sizeof titles / sizeof titles[0]; t++) {
                shown |= strcmp(G_MatchArenaName(place), titles[t]) == 0 ? 1U << t : 0U;
            }
        }
        Test_Check(shown == cases[c].shown, "the map has the arenas the mode can play alone");
        Test_Check(G_MatchArenaName(s_match.arenas)[0] == '\0', "and no square past them");
        Test_Check(s_match.mode.fixed || !s_match.mode.sides || Setup_TurnSides() == MOTECH_OK, "back without teams");
    }
}

/**
 * Runs the checks of the setup.
 * @return 0 when every check passed.
 */
int main(void) {
    lay_tree();
    Test_Check(Setup_Confirm() == MOTECH_ERR_INVALID && Setup_TurnMode(1) == MOTECH_ERR_INVALID, "nothing starts before the first page");
    Test_Check(Setup_Prepare() == MOTECH_OK && Setup_Prepare() == MOTECH_OK, "a visit is prepared once");
    Test_Check(Setup_PackArena(2) == &s_spare[0] && !Setup_PackArena(3) && !Setup_PackArena(-1),
               "the packs run on, without an arena that no menu can start");
    check_modes();
    check_rows();
    check_rotation();
    check_return();
    check_omitted();

    Setup_Release();
    s_yard[0].hidden = true;
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.arenas == TRIAL_CATALOGUE_COUNT + 1 && s_match.entry == MATCH_ENTRY_RANDOM && s_match.mode_place == 0,
               "a new visit starts over, without a hidden arena");
    Setup_Release();
    s_packs = 0;
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.arenas == TRIAL_CATALOGUE_COUNT,
               "with no pack there are those of the cartridge");
    return 0;
}
