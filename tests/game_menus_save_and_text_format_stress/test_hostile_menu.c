/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu cursor, spinners, sliders, packed options, label formatters, layout and option routers
 * against indices outside their tables, the ends of their types, short text buffers, numbers that
 * are no number and odd screen sizes. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "PORT/CHEATS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/options_rows.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

extern int G_MenuOptionsSetLevel(int owner, int id, float level);
extern s32 g_hudReferenceViewportWidth;
extern void Menu_MoveMenuCursor(MenuBuildState *menu, u8 dir);
extern s32 Menu_UpdateMenuEntries(MenuBuildState *menu, MessageList *list);
extern void Menu_MeasureMenuText(MenuBuildEntry *text, CItemInfo *metrics);
extern s32 Menu_AdjustValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum,
                            s32 wrap);
extern int Menu_CountLineChars(MenuBuildEntry *item);
extern s32 Items_FormatPackedGameOption(LayeredText *field);
extern s32 Player_FormatPlayerResultScore(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerResultHalfword(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerRewardScore(LayeredText *field, MenuBuildState *holder);
extern char *Items_GetPlayerSettingsText(MenuBuildState *menu);
extern s32 Items_SelectSceneMaskText(MenuBuildEntry *item);
extern s32 Items_CycleSceneMask(void);
extern void Items_SetDefaultPlayerName(u8 *record);
extern s32 Menu_CountCostumes(s32 player, s32 key);
extern bool Menu_PlayerIsChoosing(s32 player);
extern int Menu_ChoosePlayerCharacter(s32 player, s32 row);
extern int Menu_StepPlayerCostume(s32 player);
extern int Menu_ConfirmPlayerCharacter(s32 player);
extern int Menu_ReopenPlayerCharacter(s32 player);
extern void Menu_RandomizeCharacterPreview(s32 player);
extern s32 Menu_CountPendingCharacterSelections(void);
extern void *g_characterSelectionMenu;

/* The texts the rows point at. The game library holds no copy of them. */
s32 g_menuOptionBit0EnabledText, g_menuOptionBit0DisabledText, g_menuOptionBit1EnabledText,
    g_menuOptionBit1DisabledText;
#define ROW_TEXTS(bit)                                                                             \
    char g_menuOptionBit##bit##EnabledText[1], g_menuOptionBit##bit##DisabledText[1]
ROW_TEXTS(2);
ROW_TEXTS(3);
ROW_TEXTS(4);
ROW_TEXTS(5);
ROW_TEXTS(6);
ROW_TEXTS(7);
ROW_TEXTS(8);
ROW_TEXTS(9);
ROW_TEXTS(10);
ROW_TEXTS(11);
ROW_TEXTS(12);
ROW_TEXTS(13);
ROW_TEXTS(14);
ROW_TEXTS(15);
u8 g_sceneMaskLabelTable8[1], g_sceneMaskLabelTable0x10[1], g_sceneMaskLabelTable0x20[1];
char g_gameOptionOneFZeroText, g_gameOptionOneFOneText;
s32 g_controllerPakProbeState;
void *g_packedGameOptionZeroText[1], *g_packedGameOptionSixteenText[1];
void *g_packedGameOptionValueText;

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

enum { ENTRIES = 3 };
static const u32 PICKABLE = 0x1800000u, PAD_LEFT = 2u, PAD_RIGHT = 1u;

static int confirm_refuses(MenuBuildEntry *entry, MenuBuildState *menu, MessageList *list) {
    return 0;
}

/** A menu of three entries with the step bytes of every direction at one value. */
static void build_menu(MenuBuildState *menu, MenuBuildEntry *entries, MenuBuildItem *item,
                       u32 flags, s8 step) {
    memset(menu, 0, sizeof *menu);
    memset(entries, 0, ENTRIES * sizeof *entries);
    for (int i = 0; i < ENTRIES; ++i) {
        entries[i].flags = flags;
        entries[i].definition = item;
        entries[i].red = entries[i].green = entries[i].blue = entries[i].alpha = (u8)step;
    }
    menu->entries = entries;
    menu->count = ENTRIES;
}

/** The cursor stays inside its table whatever the step bytes, the direction and the start say. */
static void check_cursor(void) {
    static const s8 steps[] = {INT8_MIN, -3, -1, 0, 1, 3, INT8_MAX};
    static const s16 starts[] = {INT16_MIN, -1, ENTRIES, INT16_MAX};
    MenuBuildState menu;
    MenuBuildEntry *entries = malloc(ENTRIES * sizeof *entries);
    MenuBuildItem item = {0};

    item.confirm = confirm_refuses;
    for (size_t s = 0; s < COUNT_OF(steps); ++s) {
        for (int dir = 0; dir <= UINT8_MAX; ++dir) {
            build_menu(&menu, entries, &item, PICKABLE | 0x3C0000u, steps[s]);
            menu.selected = 1;
            Menu_MoveMenuCursor(&menu, (u8)dir);
            Test_Check(menu.selected >= 0 && menu.selected < ENTRIES,
                       "the cursor stays in the table");
            if (dir < 16 || dir > 19)
                Test_Check(menu.selected == 1, "no such direction moves nothing");
        }
        build_menu(&menu, entries, &item, 0, steps[s]);
        menu.selected = 2;
        Menu_MoveMenuCursor(&menu, 18);
        Test_Check(menu.selected == 2, "a menu with nothing to pick keeps its cursor");
    }
    build_menu(&menu, entries, &item, PICKABLE, 1);
    for (size_t i = 0; i < COUNT_OF(starts); ++i) {
        menu.selected = starts[i];
        Menu_MoveMenuCursor(&menu, 19);
        Test_Check(menu.selected == starts[i], "a cursor outside the table is left alone");
    }
    menu.count = 0;
    menu.selected = 0;
    Menu_MoveMenuCursor(&menu, 19);
    menu.count = INT_MIN;
    Menu_MoveMenuCursor(&menu, 19);
    Test_Check(menu.selected == 0, "an empty menu has no step");
    free(entries);
}

/** A tick over a cursor outside the table does nothing, and the slider stops at both ends. */
static void check_update_and_slider(void) {
    MenuBuildState menu;
    MenuBuildEntry *entries = malloc(ENTRIES * sizeof *entries);
    MenuBuildItem item = {0};
    MenuBuildDefinition definition = {0};
    static struct ControllerProfile pad;
    static const s16 outside[] = {INT16_MIN, -1, ENTRIES, INT16_MAX};

    build_menu(&menu, entries, &item, 0, 0);
    menu.definition = &definition;
    menu.input = &pad;
    for (size_t i = 0; i < COUNT_OF(outside); ++i) {
        menu.selected = outside[i];
        Test_Check(Menu_UpdateMenuEntries(&menu, NULL) == 0 && menu.fade == 0.0f,
                   "no entry, no tick");
    }
    menu.selected = 0;
    entries[0].type = 2;
    menu.state = 2;
    pad.buttons = (s32)PAD_LEFT;
    for (int i = 0; i < 4; ++i)
        Menu_UpdateMenuEntries(&menu, NULL);
    Test_Check(entries[0].selection == 0, "the slider stops at zero");
    entries[0].selection = 254;
    pad.buttons = (s32)PAD_RIGHT;
    for (int i = 0; i < 4; ++i)
        Menu_UpdateMenuEntries(&menu, NULL);
    Test_Check(entries[0].selection == 255, "the slider stops at its last step");
    pad.buttons = -1;
    pad.buttonState = UINT32_MAX;
    menu.state = INT16_MIN;
    Test_Check(Menu_UpdateMenuEntries(&menu, NULL) == 0, "an unknown state takes no input");
    pad.buttons = 0;
    pad.buttonState = 0;
    free(entries);
}

/** The spinner clamps and wraps at the ends of the word. */
static void check_spinner(void) {
    static struct ControllerProfile pad;
    MenuBuildState menu = {0};

    menu.input = &pad;
    Test_Check(Menu_AdjustValue(&menu, INT_MAX, 1, INT_MIN, 7, 0) == 7, "above the range clamps");
    Test_Check(Menu_AdjustValue(&menu, INT_MIN, 1, -7, INT_MAX, 0) == -7, "below the range clamps");
    Test_Check(Menu_AdjustValue(&menu, INT_MAX, 1, 0, 15, 1) == 0, "above the range wraps");
    Test_Check(Menu_AdjustValue(&menu, INT_MIN, 1, 0, 15, 1) == 15, "below the range wraps");
    pad.buttonState = PAD_RIGHT;
    Test_Check(Menu_AdjustValue(&menu, 15, 1, 0, 15, 1) == 0, "one step past the last wraps");
    pad.buttonState = PAD_LEFT;
    Test_Check(Menu_AdjustValue(&menu, 0, 1, 0, 15, 0) == 0, "one step before the first clamps");
    pad.buttonState = 0;
}

/** A label row over a heap line of exactly its bytes. */
static char *line_field(MenuBuildEntry *row, char **slot, const char *text) {
    memset(row, 0, sizeof *row);
    *slot = malloc(strlen(text) + 1);
    memcpy(*slot, text, strlen(text) + 1);
    row->resource = (intptr_t)slot;
    return *slot;
}

/** The line length stops at the end of line, and a line under two columns takes no number. */
static void check_packed_option(void) {
    MenuBuildEntry row;
    char *line;
    static const struct {
        const char *text, *expected;
        u16 packed;
    } cases[] = {
        {"", "", 0x630},     {"7", "7", 0x630},       {"\n", "\n", 0x630}, {"00", "99", 0x630},
        {"00", "01", 0x010}, {"N 00", "N 17", 0x110}, {"00", "15", 0x0FF},
    };

    for (size_t i = 0; i < COUNT_OF(cases); ++i) {
        line = line_field(&row, (char **)&g_packedGameOptionValueText, cases[i].text);
        row.resource = (intptr_t)&g_packedGameOptionValueText;
        g_gameSettings.packedOptions = cases[i].packed;
        Items_FormatPackedGameOption((LayeredText *)&row);
        Test_Check(strcmp(line, cases[i].expected) == 0,
                   "the number takes the last two columns or none");
        free(line);
    }
    g_gameSettings.packedOptions = 15;
    Items_FormatPackedGameOption((LayeredText *)&row);
    Test_Check(((LayeredText *)&row)->text == (void *)g_packedGameOptionZeroText,
               "the low bits count for nothing");
    g_gameSettings.packedOptions = 0x100;
    Items_FormatPackedGameOption((LayeredText *)&row);
    Test_Check(((LayeredText *)&row)->text == (void *)g_packedGameOptionSixteenText,
               "sixteen has its own text");

    char *two_lines = line_field(&row, &line, "ab\ncd");
    Test_Check(Menu_CountLineChars(&row) == 2, "the first line only");
    free(two_lines);
    line = NULL;
    Test_Check(Menu_CountLineChars(&row) == 0, "a missing line is empty");
    g_gameSettings.packedOptions = 0;
}

/** The result columns take four digits from the ends of the halfword into a four column line. */
static void check_result_columns(void) {
    static const struct {
        s16 value;
        const char *expected;
    } cases[] = {{0, "0000"}, {7, "0007"}, {9999, "9999"}, {-999, "-999"}};
    SharedPlayer *players = calloc(8, sizeof *players);
    MenuRules rules = {0};
    MenuBuildState menu = {0};

    g_gameSession.menu[0].m_Players = players;
    for (size_t i = 0; i < COUNT_OF(cases); ++i) {
        for (int player = 0; player < 8; ++player) {
            Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
            MenuBuildEntry row;
            char *slot;
            char *line;

            record->resultScore = record->unknown02 = record->score = cases[i].value;
            rules.player = &players[player];
            menu.selectionPlayer = &players[player];
            line = line_field(&row, &slot, "0000");
            Player_FormatPlayerResultScore((LayeredText *)&row, &rules);
            Test_Check(strcmp(line, cases[i].expected) == 0, "the result score fills its columns");
            memcpy(line, "0000", 5);
            Player_FormatPlayerResultHalfword((LayeredText *)&row, &rules);
            Test_Check(strcmp(line, cases[i].expected) == 0,
                       "the result halfword fills its columns");
            memcpy(line, "0000", 5);
            Player_FormatPlayerRewardScore((LayeredText *)&row, &menu);
            Test_Check(strcmp(line, cases[i].expected) == 0, "the reward score fills its columns");
            free(line);
        }
    }
    g_gameSession.menu[0].m_Players = NULL;
    free(players);
}

/** Rows over a settings record that names no player, a mask no table has and a kind byte of any
 * value. */
static void check_option_values(void) {
    static SharedPlayer player;
    MenuBuildState menu = {0};
    static const int masks[] = {0, 7, 9, 64, 127, 128, 255};

    Test_Check(Items_GetPlayerSettingsText(&menu) == (char *)&g_gameSettings.defaults,
               "no player, the defaults");
    menu.selectionPlayer = &player;
    Test_Check(Items_GetPlayerSettingsText(&menu) == (char *)&g_gameSettings.defaults,
               "no record, the defaults");

    g_combinedControllerProfile.buttonState = PAD_LEFT | PAD_RIGHT;
    for (size_t i = 0; i < COUNT_OF(masks); ++i) {
        MenuBuildEntry row = {0};
        row.resource = 1337;
        g_gameSettings.sceneMask = masks[i];
        const u32 stored = g_gameSettings.sceneMask;
        Items_CycleSceneMask();
        Items_SelectSceneMaskText(&row);
        Test_Check(g_gameSettings.sceneMask == stored && row.resource == 1337,
                   "an unknown mask is left alone");
    }
    g_combinedControllerProfile.buttonState = 0;

    CPlayerOptions *record = calloc(1, sizeof *record);
    Test_Check(record != NULL, "memory");
    for (int kind = INT8_MIN; kind <= INT8_MAX; ++kind) {
        memset(record, 0, sizeof *record);
        record->controller = (s8)kind;
        Items_SetDefaultPlayerName((u8 *)record);
        if (kind >= 4)
            Test_Check(record->name[0] == 0 && record->name[7] == 0,
                       "a seat past the controllers keeps its name");
        else
            Test_Check(record->name[0] == 'p' && record->name[7] != 0 && record->name[8] == 0,
                       "every other kind takes a preset of eight");
    }
    free(record);
}

/** Cheats, costumes and the character selection with indices outside their tables and no selection
 * open. */
static void check_indices(void) {
    static const s32 bad[] = {INT_MIN, -1, CHEAT_COUNT, 1337, INT_MAX};

    g_gameSettings.flags = 0;
    Cheat_Reset();
    Test_Check(!Cheat_Enter(0) && !Cheat_Enter(UINT_MAX), "a wrong code opens nothing");
    Test_Check(Cheat_Enter(0x433) && Cheat_Total() == 40, "the code opens every cheat");
    for (size_t i = 0; i < COUNT_OF(bad); ++i) {
        Cheat_Set((int)bad[i], 1);
        Test_Check(!Cheat_IsOn((int)bad[i]) && Cheat_Locked((int)bad[i]),
                   "no such cheat is on or open");
        Test_Check(Cheat_Need((int)bad[i]) == 40, "no such cheat needs every achievement");
        Test_Check(g_gameSettings.flags == 0, "no such cheat changes a setting");
    }
    Cheat_Reset();
    Test_Check(Credits_Line(-1) == NULL && Credits_Line(INT_MIN) == NULL,
               "no line before the first");

    g_characterSelectionMenu = NULL;
    static const s32 players[] = {INT_MIN, -1, 0, 3, 4, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(players); ++i) {
        const s32 player = players[i];
        Test_Check(!Menu_PlayerIsChoosing(player), "no selection, nobody chooses");
        Test_Check(Menu_ChoosePlayerCharacter(player, INT_MIN) == MOTECH_ERR_INVALID,
                   "no selection to choose in");
        Test_Check(Menu_StepPlayerCostume(player) == MOTECH_ERR_INVALID, "no costume to step");
        Test_Check(Menu_ConfirmPlayerCharacter(player) == MOTECH_ERR_INVALID,
                   "no character to confirm");
        Test_Check(Menu_ReopenPlayerCharacter(player) == MOTECH_ERR_NOT_FOUND,
                   "no character to reopen");
        Menu_RandomizeCharacterPreview(player);
    }
    Test_Check(Menu_CountPendingCharacterSelections() == 0, "nothing pends");
    Test_Check(Menu_CountCostumes(INT_MIN, 0) == 1 && Menu_CountCostumes(-1, 0) == 1 &&
                   Menu_CountCostumes(4, 0) == 1 && Menu_CountCostumes(INT_MAX, INT_MIN) == 1,
               "a player outside the profiles has the first costume");
    Test_Check(Menu_CountCostumes(0, INT_MIN) >= 1 && Menu_CountCostumes(3, INT_MAX) >= 1,
               "an unknown character still has a costume");
}

/** Layout of the box, image font and unknown kinds on odd screens, with boxes and views no screen
 * holds. */
static void check_layout(void) {
    static const s32 sizes[][2] = {{0, 0}, {1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const f32 views[] = {0.0f, 1.0f, -1.0f, 1.0e30f, FLT_MAX, INFINITY, -INFINITY, NAN};
    static const s32 extents[] = {INT_MIN, -1, 0, 1, INT_MAX};
    GameplayCamera *camera = calloc(1, sizeof *camera);
    MenuBuildState menu = {0};
    TextBoundsRecord23 box = {0};
    const s32 width = g_hudReferenceViewportWidth, height = g_hudReferenceViewportHeight;

    menu.owner = &camera->messageList;
    for (size_t s = 0; s < COUNT_OF(sizes); ++s) {
        g_hudReferenceViewportWidth = sizes[s][0];
        g_hudReferenceViewportHeight = sizes[s][1];
        for (size_t v = 0; v < COUNT_OF(views); ++v) {
            for (size_t e = 0; e < COUNT_OF(extents); ++e) {
                MenuBuildEntry entry = {0};
                CItemInfo metrics = {0};

                camera->viewWidth = camera->viewHeight = views[v];
                box.width = box.height = extents[e];
                entry.type = 3;
                entry.menu = &menu;
                entry.resource = (intptr_t)&box;
                entry.x = INT16_MIN;
                entry.y = INT16_MAX;
                Menu_MeasureMenuText(&entry, &metrics);
                Test_Check(metrics.left == INT16_MIN * sizes[s][0] / 284,
                           "the left edge follows the screen");
                Test_Check(metrics.m_Top == INT16_MAX * sizes[s][1] / 222,
                           "the top edge follows the screen");
                if (isnan(views[v]))
                    Test_Check(metrics.width == 0 && metrics.height == 0,
                               "a view that is no number has no extent");
                entry.type = INT16_MIN;
                Menu_MeasureMenuText(&entry, &metrics);
                Test_Check(metrics.width == 1 && metrics.height == 1,
                           "an unknown kind measures one pixel");
                entry.type = 4;
                entry.flags = 0x3FE0u;
                Menu_MeasureMenuText(&entry, &metrics);
            }
        }
    }
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    free(camera);
}

/** The option pages refuse a missing action, an unknown page, a row outside the page and a level
 * that is no number. */
static void check_option_router(void) {
    static const int owners[] = {INT_MIN, -1, 0, 1337, INT_MAX};
    static const float levels[] = {NAN, -INFINITY, INFINITY, -0.001f, 1.001f, FLT_MAX};
    MwuiAction action = {0};

    for (size_t i = 0; i < COUNT_OF(owners); ++i) {
        Test_Check(G_MenuOptionsAction(owners[i], NULL) == MOTECH_ERR_NOT_FOUND,
                   "no page, no action");
        Test_Check(G_MenuOptionsAction(owners[i], &action) == MOTECH_ERR_NOT_FOUND, "no such page");
        Test_Check(G_MenuOptionsSetLevel(owners[i], 1, 0.5f) == MOTECH_ERR_NOT_FOUND,
                   "no such page to set");
    }
    for (int index = 0; index < Options_PageCount(); ++index) {
        const OptPage *page = Options_PageAt(index);
        const int ids[] = {INT_MIN, -1, 0, page->count + 1, INT_MAX};

        Test_Check(G_MenuOptionsAction(page->owner, NULL) == MOTECH_ERR_INVALID,
                   "a page needs an action");
        for (size_t i = 0; i < COUNT_OF(ids); ++i) {
            action.kind = MWUI_ACT_ACTIVATE;
            action.id = ids[i];
            if (ids[i] == OPT_TAB_ID && page->tab_count > 0)
                continue;
            Test_Check(G_MenuOptionsAction(page->owner, &action) == MOTECH_ERR_INVALID,
                       "no such row");
            Test_Check(G_MenuOptionsSetLevel(page->owner, ids[i], 0.5f) == MOTECH_ERR_INVALID,
                       "no such row to set");
        }
        action.kind = 1337;
        Test_Check(G_MenuOptionsAction(page->owner, &action) == MOTECH_ERR_INVALID, "no such kind");
        for (size_t i = 0; page->tab_count > 0 && i < COUNT_OF(levels); ++i)
            Test_Check(G_MenuOptionsSetLevel(page->owner, OPT_TAB_ID, levels[i]) ==
                           MOTECH_ERR_INVALID,
                       "no tab at that level");
    }
    Test_Check(Options_PageAt(INT_MIN) == NULL && Options_PageAt(Options_PageCount()) == NULL,
               "no page past the table");
}

int main(void) {
    check_cursor();
    check_update_and_slider();
    check_spinner();
    check_packed_option();
    check_result_columns();
    check_option_values();
    check_indices();
    check_layout();
    check_option_router();
    return 0;
}
