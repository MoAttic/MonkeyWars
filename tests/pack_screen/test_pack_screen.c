/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The page of a content pack in the real screen registry with real pad input: Rage Wars with the counts of the cartridge, an
 * additive pack that is on or off, a mod, an unknown id, the lines in every window shape and the Content Options rows that open
 * it. Only the packs, the mods and the game side of the seam are faked. */
#include <stdio.h>
#include <string.h>

#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "assets/pack_additive.h"
#include "assets/pack_parts.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/pack_mods.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/archive_art.h"
#include "ui/mwui_theme.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/pack_screen.h"
#include "ui/ui_screen.h"

/* A page has its title, its state, three counts and GO BACK. */
enum { MOST = 9, LINES = 6, BOXES = 64 };

static Pack_Character s_people[MOST];
static Pack_Weapon s_guns[MOST];
static Pack_Arena s_places[MOST];
static Pack_Additive s_pack;
static int s_mod; /* the mod in force */

size_t Pack_AdditiveCount(void) {
    return 1;
}

const Pack_Additive *Pack_AdditiveAt(size_t index) {
    return index == 0 ? &s_pack : nullptr;
}

int Mods_Count(void) {
    return 2;
}

const char *Mods_Id(int index) {
    static const char *const ids[] = {"", "gold"};
    return index >= 0 && index < 2 ? ids[index] : nullptr;
}

const char *Mods_Name(int index) {
    static const char *const names[] = {"Vanilla", "Gold Guns"};
    return index >= 0 && index < 2 ? names[index] : nullptr;
}

int Mods_Current(void) {
    return s_mod;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    if (owner == CONTENT_SCREEN_OWNER)
        return Content_Action(action);
    Test_Check(owner == PACK_SCREEN_OWNER, "only the pack page and Content Options take input");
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
}

static int focus(void) {
    return UI_SceneFocus(UI_LAYER_MENU);
}

static bool on_top(void) {
    return UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER;
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "the pad input is taken");
}

/** Reads the words of the page in their order. */
static void read_lines(const char *out[LINES]) {
    int at = 0, count = 0;
    const MwuiNode *root = PackScreen_Build(nullptr, &at);
    Test_Check(root && root->kind == MWUI_PAGE && root->square && root->chrome != 0, "the page stands on steel that slides");
    Test_Check(at == PACK_ROW_BACK, "GO BACK takes the cursor");
    for (int i = 0; i < root->child_count; ++i) {
        const MwuiNode *node = &root->children[i];
        if (node->kind != MWUI_LABEL)
            continue;
        Test_Check(count < LINES && node->text_key[0] == MWUI_LITERAL_PREFIX, "the page has no other words");
        out[count++] = node->text_key + 1;
    }
    Test_Check(count == LINES, "the page has all its lines");
}

/** Opens a pack and checks every line of its page. */
static void check_page(const char *id, const char *const want[LINES - 1]) {
    const char *got[LINES];
    Test_Check(PackScreen_Open(id) == MOTECH_OK && on_top(), "the page opens on top");
    Test_Check(focus() == PACK_ROW_BACK, "with the cursor on GO BACK");
    read_lines(got);
    for (int i = 0; i < LINES - 1; ++i)
        Test_Check(strcmp(got[i], want[i]) == 0, want[i]);
    Test_Check(strcmp(got[LINES - 1], "GO BACK") == 0, "GO BACK ends the page");
}

/* Rage Wars is always on and tells what the cartridge holds. The counts are those of the names the console knows. */
static void check_rage_wars(void) {
    int people = 0, guns = 0, places = 0;
    for (int i = 0; i < COM_MATCH_CHARACTERS; ++i) {
        char id[16];
        Com_Text(id, sizeof id, "%d", i);
        people += Com_MatchCharacterFind(id) == i;
    }
    for (int i = 0; i < COM_MATCH_WEAPONS; ++i)
        guns += Com_MatchWeaponName(i) != nullptr;
    for (int i = 0; i < COM_MATCH_LEVELS; ++i)
        places += Com_MatchLevelName(i) != nullptr;
    Test_Check(people == PACK_RAGE_WARS_CHARACTERS && guns == PACK_RAGE_WARS_WEAPONS && places == PACK_RAGE_WARS_LEVELS,
               "the counts are those of the cartridge");
    UI_ScreenReset();
    check_page("ragewars", (const char *const[]){"TUROK RAGE WARS", "STATUS ON", "17 CHARACTERS", "22 WEAPONS", "36 LEVELS"});
}

/* A pack tells its own counts, on or off. What did not load and a boss body are not counted. */
static void check_additive(void) {
    UI_ScreenReset();
    make(5, 1, 0);
    s_people[0].boss = true;
    s_people[1].failed = true;
    check_page("made", (const char *const[]){"MADE", "STATUS ON", "3 CHARACTERS", "1 WEAPON", "0 LEVELS"});
    s_pack.off = true;
    for (int i = 0; i < MOST; ++i)
        s_people[i].hidden = s_guns[i].hidden = true;
    check_page("made", (const char *const[]){"MADE", "STATUS OFF", "3 CHARACTERS", "1 WEAPON", "0 LEVELS"});
    make(0, 0, 0);
    check_page("made", (const char *const[]){"MADE", "STATUS ON", "0 CHARACTERS", "0 WEAPONS", "0 LEVELS"});
}

/* No title keeps a colon, and no space is left doubled where one stood. */
static void check_colons(void) {
    UI_ScreenReset();
    make(0, 0, 0);
    s_pack.off = false;
    Com_Text(s_pack.title, sizeof s_pack.title, "%s", "Turok: Dinosaur Hunter");
    check_page("made", (const char *const[]){"TUROK DINOSAUR HUNTER", "STATUS ON", "0 CHARACTERS", "0 WEAPONS", "0 LEVELS"});
    Com_Text(s_pack.title, sizeof s_pack.title, "%s", "One : Two::");
    check_page("made", (const char *const[]){"ONE TWO", "STATUS ON", "0 CHARACTERS", "0 WEAPONS", "0 LEVELS"});
    /* A pack that is a game shows the title of the table, whatever its file says. */
    Com_Text(s_pack.id, sizeof s_pack.id, "%s", "turok1");
    Com_Text(s_pack.title, sizeof s_pack.title, "%s", "Turok: Dinosaur Hunter");
    check_page("turok1", (const char *const[]){"TUROK 1", "STATUS ON", "0 CHARACTERS", "0 WEAPONS", "0 LEVELS"});
}

/* A mod changes files and adds nothing. */
static void check_mod(void) {
    UI_ScreenReset();
    s_mod = 0;
    check_page("gold", (const char *const[]){"GOLD GUNS", "STATUS OFF", "0 CHARACTERS", "0 WEAPONS", "0 LEVELS"});
    s_mod = 1;
    check_page("gold", (const char *const[]){"GOLD GUNS", "STATUS ON", "0 CHARACTERS", "0 WEAPONS", "0 LEVELS"});
}

static void check_unknown(void) {
    static const char *const unknown[] = {nullptr, "", "other", "MADE", "Vanilla"};
    const char *got[LINES];
    UI_ScreenReset();
    make(1, 1, 1);
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; ++i)
        Test_Check(PackScreen_Open(unknown[i]) == MOTECH_ERR_NOT_FOUND && UI_ScreenTop(UI_LAYER_MENU) < 0, "an unknown id opens nothing");
    Test_Check(PackScreen_Open("made") == MOTECH_OK && PackScreen_Open("other") == MOTECH_ERR_NOT_FOUND && on_top(),
               "a refusal leaves the open page");
    read_lines(got);
    Test_Check(strcmp(got[0], "MADE") == 0, "as it was");
}

/* A title longer than its line stays in the picture, and every line has a place of its own on the steel in every window. */
static void check_layout(void) {
    UI_ScreenReset();
    make(MOST, MOST, MOST);
    memset(s_pack.title, 'w', sizeof s_pack.title - 1);
    memcpy(s_pack.title, "\xc3\xa9\002", 3);
    Test_Check(PackScreen_Open("made") == MOTECH_OK, "a long title opens");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        static MwuiBox boxes[BOXES];
        const MwuiRect window = {0.0f, 0.0f, (float)test_matrix_sizes[s].width, (float)test_matrix_sizes[s].height};
        int at = 0, lines = 0, steel = 0;
        const int count = mwui_layout(PackScreen_Build(nullptr, &at), mwui_theme_shared(), window, window.y1 / 240.0f, boxes, BOXES);
        Test_Check(count > 0, "the page solves");
        float foot = 0.0f;
        for (int i = 0; i < count; ++i) {
            const MwuiNode *node = boxes[i].node;
            const MwuiRect box = boxes[i].rect;
            steel += node->kind == MWUI_IMAGE && strcmp(node->text_key, UI_ART_PAK_FRAME_LEFT) == 0;
            if (node->kind != MWUI_LABEL)
                continue;
            Test_Check(box.y0 >= foot && box.y1 <= window.y1 && box.x0 >= 0.0f && box.x1 <= window.x1, "a line has a place of its own");
            foot = box.y1;
            ++lines;
        }
        Test_Check(lines == LINES && steel > 0, "the lines stand on the steel square");
    }
}

static void check_back(void) {
    static const MwuiInput ways[] = {MWUI_IN_BACK, MWUI_IN_ACCEPT};
    make(2, 0, 0);
    for (size_t i = 0; i < sizeof ways / sizeof ways[0]; ++i) {
        UI_ScreenReset();
        Test_Check(PackScreen_Open("made") == MOTECH_OK, "the page opens");
        press(MWUI_IN_DOWN);
        press(MWUI_IN_RIGHT);
        Test_Check(focus() == PACK_ROW_BACK && on_top(), "no direction leaves GO BACK");
        press(ways[i]);
        Test_Check(!on_top(), "B and GO BACK close");
    }
    Test_Check(PackScreen_Action(nullptr) == MOTECH_ERR_INVALID, "no action is refused");
}

static int s_turns;
static bool s_on = true;

static bool row_entry(void *ctx, size_t index, ExpansionsEntry *out) {
    (void)ctx;
    *out = (ExpansionsEntry){.title = "Made", .on = s_on};
    return index == 0;
}

static void row_turn(void *ctx, size_t index, bool on) {
    (void)ctx;
    (void)index;
    s_on = on;
    s_pack.off = !on;
    ++s_turns;
}

static bool row_open(void *ctx, size_t index) {
    (void)ctx;
    return PackScreen_Open(Pack_AdditiveAt(index)->id) == MOTECH_OK;
}

static bool row_open_rage_wars(void *ctx) {
    (void)ctx;
    return PackScreen_Open(PACK_RAGE_WARS_ID) == MOTECH_OK;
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

/** Opens the page of the row under the cursor and comes back to the same row. */
static void visit(const char *title) {
    const char *got[LINES];
    const int row = focus();
    press(MWUI_IN_ACCEPT);
    Test_Check(on_top(), "A opens the page of the row");
    read_lines(got);
    Test_Check(strcmp(got[0], title) == 0, "of that very pack");
    settle_pages();
    press(MWUI_IN_BACK);
    settle_pages();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == CONTENT_SCREEN_OWNER && focus() == row, "B returns to the same row");
}

/* Rage Wars is the first row and never turns. A pack opens while it is on and while it is off. */
static void check_content_rows(void) {
    Expansions_Bind(
        &(ExpansionsHooks){.entry = row_entry, .open = row_open, .open_rage_wars = row_open_rage_wars, .turn = row_turn});
    make(2, 2, 2);
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(CONTENT_SCREEN_OWNER) == MOTECH_OK, "Content Options opens");
    settle_pages();
    press(MWUI_IN_DOWN);
    Test_Check(focus() == EXPANSIONS_ROW_RAGE_WARS, "Rage Wars is the first row");
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_LEFT);
    Test_Check(s_turns == 0 && focus() == EXPANSIONS_ROW_RAGE_WARS, "and does not turn off");
    visit("TUROK RAGE WARS");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == EXPANSIONS_ROW_PACK && s_on, "the pack follows");
    visit("MADE");
    press(MWUI_IN_RIGHT);
    Test_Check(s_turns == 1 && !s_on, "right switches it off");
    visit("MADE");
    Test_Check(s_turns == 1, "and a visit switches nothing");
}

int main(void) {
    UI_ScreensContent();
    UI_ScreensPack();
    check_rage_wars();
    check_additive();
    check_colons();
    check_mod();
    check_unknown();
    check_layout();
    check_back();
    check_content_rows();
    return 0;
}
