/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The showcase of a mod pack in the real screen registry with real pad input, over made packs: all
 * seven combinations of characters, weapons and levels, an empty pack, a pack that is off, hidden,
 * failed, boss and locked entries, scrolling, the cursor and the Content Options rows that open it.
 * Only the packs and the game side of the seam are faked. */
#include <stdio.h>
#include <string.h>

#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "assets/pack_additive.h"
#include "assets/pack_unlock.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "ui/screens.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/pack_screen.h"
#include "ui/ui_screen.h"

enum { MOST = 9 };

static Pack_Character s_people[MOST];
static Pack_Weapon s_guns[MOST];
static Pack_Arena s_places[MOST];
static Pack_Additive s_pack;

size_t Pack_AdditiveCount(void) {
    return 1;
}

const Pack_Additive *Pack_AdditiveAt(size_t index) {
    return index == 0 ? &s_pack : nullptr;
}

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    (void)pack;
    (void)list;
    (void)id;
    (void)why;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    if (owner == CONTENT_SCREEN_OWNER)
        return Content_Action(action);
    Test_Check(owner == PACK_SCREEN_OWNER, "only the showcase and Content Options take input");
    return PackScreen_Action(action);
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

/** Makes the one pack with so many characters, weapons and levels. */
static void make(int people, int guns, int places) {
    memset(s_people, 0, sizeof s_people);
    memset(s_guns, 0, sizeof s_guns);
    memset(s_places, 0, sizeof s_places);
    s_pack = (Pack_Additive){.id = "made",
                             .title = "Made",
                             .characters = s_people,
                             .character_count = (size_t)people,
                             .weapons = s_guns,
                             .weapon_count = (size_t)guns,
                             .arenas = s_places,
                             .arena_count = (size_t)places};
    for (int i = 0; i < MOST; ++i) {
        Com_Text(s_people[i].id, sizeof s_people[i].id, "p%d", i);
        Com_Text(s_people[i].name, sizeof s_people[i].name, "made:p%d", i);
        Com_Text(s_people[i].title, sizeof s_people[i].title, "person %d", i);
        Com_Text(s_guns[i].id, sizeof s_guns[i].id, "w%d", i);
        Com_Text(s_guns[i].name, sizeof s_guns[i].name, "made:w%d", i);
        Com_Text(s_guns[i].title, sizeof s_guns[i].title, "gun %d", i);
        Com_Text(s_places[i].id, sizeof s_places[i].id, "l%d", i);
        Com_Text(s_places[i].title, sizeof s_places[i].title, "place %d", i);
        s_places[i].level = (uint32_t)(PACK_LEVEL_FIRST + i);
    }
}

static int focus(void) {
    return UI_SceneFocus(UI_LAYER_MENU);
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "the pad input is taken");
}

static void open_on(Pack_Part part, const char *entry) {
    UI_ScreenReset();
    Test_Check(PackScreen_Open("made", part, entry) == MOTECH_OK, "the showcase opens");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER, "it stands on top");
}

static PackScreenShown shown(void) {
    PackScreenShown out;
    Test_Check(PackScreen_Shown(&out), "the screen says what it shows");
    return out;
}

/* Every combination opens on the first part it has, walks down its parts and ends on GO BACK. A
 * part it lacks takes no row. */
static void check_combinations(void) {
    for (unsigned mask = 1; mask < 8u; ++mask) {
        make(mask & 1u ? 2 : 0, mask & 2u ? 2 : 0, mask & 4u ? 2 : 0);
        open_on(PACK_PART_COUNT, nullptr);
        for (int part = 0; part < PACK_PART_COUNT; ++part) {
            if (!(mask >> (unsigned)part & 1u))
                continue;
            Test_Check(focus() == PackScreen_Cell((Pack_Part)part, 0) &&
                           shown().part == (Pack_Part)part,
                       "the parts follow in order");
            press(MWUI_IN_RIGHT);
            Test_Check(focus() == PackScreen_Cell((Pack_Part)part, 1),
                       "right takes the next entry");
            press(MWUI_IN_RIGHT);
            Test_Check(focus() == PackScreen_Cell((Pack_Part)part, 0), "a row goes round");
            press(MWUI_IN_DOWN);
        }
        Test_Check(focus() == PACK_ROW_BACK, "past the last part stands GO BACK");
        press(MWUI_IN_UP);
        Test_Check(focus() != PACK_ROW_BACK, "up returns to the chosen entry");
        for (int part = 0; part < PACK_PART_COUNT; ++part) {
            const bool has = (mask >> (unsigned)part & 1u) != 0;
            Test_Check((PackScreen_Open("made", (Pack_Part)part, nullptr) == MOTECH_OK) == has,
                       "only a held part opens");
        }
    }
}

static void check_empty_and_off(void) {
    UI_ScreenReset();
    make(0, 0, 0);
    Test_Check(PackScreen_Open("made", PACK_PART_COUNT, nullptr) == MOTECH_ERR_NOT_FOUND,
               "an empty pack opens nothing");
    make(2, 2, 2);
    s_pack.off = true;
    Test_Check(PackScreen_Open("made", PACK_PART_COUNT, nullptr) == MOTECH_ERR_NOT_FOUND,
               "a pack that is off opens nothing");
    Test_Check(PackScreen_Open("other", PACK_PART_COUNT, nullptr) == MOTECH_ERR_NOT_FOUND,
               "an unknown pack opens nothing");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) < 0, "no refusal opens a page");
}

/* A hidden, a failed and a boss entry stay out of the grid and the counts. */
static void check_hidden(void) {
    make(5, 0, 0);
    s_people[0].hidden = true;
    s_people[1].boss = true;
    s_people[2].failed = true;
    Test_Check(Pack_PartCount(&s_pack, PACK_PART_CHARACTERS) == 2, "two of five are shown");
    open_on(PACK_PART_COUNT, nullptr);
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 0), "the row holds the two shown");
    static const char *const out[] = {"p0", "p1", "p2"};
    for (size_t i = 0; i < sizeof out / sizeof out[0]; ++i)
        Test_Check(PackScreen_Open("made", PACK_PART_CHARACTERS, out[i]) == MOTECH_ERR_NOT_FOUND,
                   "a hidden entry is unknown");
    Test_Check(PackScreen_Open("made", PACK_PART_CHARACTERS, "p4") == MOTECH_OK &&
                   focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 1),
               "a shown entry takes the cursor, and a refusal left the page open");
}

static bool nothing_open(void *user, const char *pack, Pack_List list, const char *id) {
    (void)user;
    (void)pack;
    (void)list;
    return strcmp(id, "w1") != 0;
}

/* A locked entry stands faded with its title and takes the cursor. */
static void check_locked(void) {
    static Pack_Opened opens[] = {{PACK_LIST_WEAPONS, "w1"}};
    static Pack_Unlock steps[] = {{.id = "step", .opens = opens, .open_count = 1}};
    make(0, 3, 0);
    s_pack.unlocks = steps;
    s_pack.unlock_count = 1;
    Pack_UnlockSources(nothing_open, nullptr, nullptr);
    Test_Check(!Pack_EntryOpen(&s_pack, PACK_LIST_WEAPONS, "w1") &&
                   Pack_EntryOpen(&s_pack, PACK_LIST_WEAPONS, "w0"),
               "one weapon is locked");
    open_on(PACK_PART_WEAPONS, "w1");
    Test_Check(focus() == PackScreen_Cell(PACK_PART_WEAPONS, 1),
               "the cursor stands on the locked one");
    UI_SceneRow rows[64];
    Test_Check(UI_SceneRows(UI_LAYER_MENU, rows, 64) > 0, "the page has rows");
    Pack_UnlockSources(nullptr, nullptr, nullptr);
}

/* A part with more entries than its rows hold scrolls by one row, and the other parts stay. */
static void check_scroll(void) {
    make(9, 2, 0);
    open_on(PACK_PART_COUNT, nullptr);
    press(MWUI_IN_DOWN);
    Test_Check(focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 4), "down takes the next row");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 8),
               "and the last, clamped to its one entry");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == PackScreen_Cell(PACK_PART_WEAPONS, 0),
               "past the last row stands the next part");
    press(MWUI_IN_UP);
    Test_Check(focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 8),
               "up returns to the row on show");
    press(MWUI_IN_UP);
    Test_Check(focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 4), "and scrolls back");
    const MwuiAction tab = {.kind = MWUI_ACT_ACTIVATE, .id = PACK_ROW_TAB + PACK_PART_CHARACTERS};
    Test_Check(PackScreen_Action(&tab) == MOTECH_OK &&
                   focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 8),
               "the tab brings in the next row");
    open_on(PACK_PART_CHARACTERS, "p8");
    Test_Check(focus() == PackScreen_Cell(PACK_PART_CHARACTERS, 8),
               "an entry far down is brought on the glass");
}

/* A level without a picture asks for its plan, one with a picture does not, and a plan shows once
 * it stands. */
static void check_levels(void) {
    make(0, 0, 4);
    Com_Text(s_places[1].portrait, sizeof s_places[1].portrait, "%s", "textures/place.png");
    open_on(PACK_PART_LEVELS, nullptr);
    const PackScreenShown first = shown();
    Test_Check(first.part == PACK_PART_LEVELS && first.number == -1, "a level has no model");
    int asked = 0;
    for (int i = 0; i < first.plan_count; ++i) {
        Test_Check(first.plans[i] != s_places[1].level, "a pictured level asks for no plan");
        ++asked;
    }
    Test_Check(asked >= 3, "the levels on show without a picture ask for their plans");
    Test_Check(PackScreen_PlanStands(s_places[0].level, true) &&
                   !PackScreen_PlanStands(s_places[0].level, true),
               "a plan is told once");
    Test_Check(PackScreen_PlanStands(s_places[0].level, false) &&
                   !PackScreen_PlanStands(s_places[0].level, false),
               "and leaves once");
    MwuiRect picture;
    Test_Check(PackScreen_WeaponPicture(1920.0f, 1080.0f, &picture) == MOTECH_OK &&
                   picture.x1 > picture.x0,
               "a picture");
    Test_Check(PackScreen_WeaponPicture(0.0f, 1080.0f, &picture) == MOTECH_ERR_INVALID,
               "no pixels, no picture");
}

static void check_back(void) {
    make(2, 0, 0);
    open_on(PACK_PART_COUNT, nullptr);
    press(MWUI_IN_BACK);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) != PACK_SCREEN_OWNER, "B closes");
    open_on(PACK_PART_COUNT, nullptr);
    press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) != PACK_SCREEN_OWNER, "GO BACK closes");
}

static int s_turns;

static bool row_entry(void *ctx, size_t index, ExpansionsEntry *out) {
    (void)ctx;
    *out = (ExpansionsEntry){.title = "Made", .on = true};
    return index == 0;
}

static void row_turn(void *ctx, size_t index, bool on) {
    (void)ctx;
    (void)index;
    (void)on;
    ++s_turns;
}

static int silent(uint32_t cue) {
    (void)cue;
    return MOTECH_OK;
}

/** Lets the closing and opening of pages end. */
static void settle_pages(void) {
    for (int i = 0; i < 120; ++i)
        Test_Check(UI_ScreenStep(1.0 / 60.0, silent) == MOTECH_OK, "the pages move");
}

static bool row_open(void *ctx, size_t index) {
    (void)ctx;
    return PackScreen_Open(Pack_AdditiveAt(index)->id, PACK_PART_COUNT, nullptr) == MOTECH_OK;
}

/* A opens the showcase from a pack row, left and right switch it, and B returns to the same row. */
static void check_content_row(void) {
    Expansions_Bind(&(ExpansionsHooks){.entry = row_entry, .turn = row_turn, .open = row_open});
    make(0, 0, 0);
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(CONTENT_SCREEN_OWNER) == MOTECH_OK, "Content Options opens");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == EXPANSIONS_ROW_PACK, "the pack row takes the cursor");
    press(MWUI_IN_ACCEPT);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == CONTENT_SCREEN_OWNER && s_turns == 0,
               "an empty pack opens and switches nothing");
    press(MWUI_IN_RIGHT);
    Test_Check(s_turns == 1, "right switches");
    make(2, 2, 2);
    press(MWUI_IN_ACCEPT);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER && s_turns == 1,
               "A opens and switches nothing");
    settle_pages();
    press(MWUI_IN_BACK);
    settle_pages();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == CONTENT_SCREEN_OWNER, "B returns to Content Options");
    Test_Check(focus() == EXPANSIONS_ROW_PACK, "with the cursor on the same pack");
}

int main(void) {
    UI_ScreensContent();
    UI_ScreensPack();
    check_combinations();
    check_empty_and_off();
    check_hidden();
    check_locked();
    check_scroll();
    check_levels();
    check_back();
    check_content_row();
    return 0;
}
