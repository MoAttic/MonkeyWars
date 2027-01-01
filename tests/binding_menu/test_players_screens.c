/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controls pages: every definition registers and passes the registry check, every tree builds, every text
 * and value key has words, every focusable id is unique, the focus starts on a row, and the page state edits the binds, the
 * tuning cvars it names. The HUD layout of one player is a cvar and no row.
 */
#include <ctype.h>
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_control_labels.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_script.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "sys/sys_cvars.h"
#include "input/in_seat.h"
#include "ui/binding_menu.h"
#include "ui/hud.h"
#include "ui/mwui_theme.h"
#include "ui/screens/players_state.h"
#include "ui/tests/ui_test_pack.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"

enum { OWNERS = 6, IDS = 128 };
static const int owners[OWNERS] = {PLAYERS_SCREEN_HUB, PLAYERS_SCREEN_BINDINGS, PLAYERS_SCREEN_RESET,
                                   PLAYERS_SCREEN_SELECT, PLAYERS_SCREEN_KEYBOARD, PLAYERS_SCREEN_GAMEPAD};

/**
 * Builds a page as an opening does.
 * @param owner The page.
 * @param focus Receives the id the focus starts on.
 * @return The root of the tree.
 */
static const MwuiNode *build(int owner, int *focus)
{
    const UI_ScreenDef *def = Players_ScreenDef(owner);
    TEST_CHECK(def != nullptr);
    *focus = 0;
    const MwuiNode *root = def->build(def->state, focus);
    TEST_CHECK(root != nullptr && root->child_count > 0);
    return root;
}

/**
 * Reads the words of a text key.
 * @param key The key.
 * @return The words, or nullptr.
 */
static const char *words(const char *key)
{
    const UI_ScreenDef *def = Players_ScreenDef(PLAYERS_SCREEN_HUB);
    return def->text(def->state, key);
}

/**
 * Finds a node by its id.
 * @param node The node to search from.
 * @param id The id.
 * @return The node, or nullptr.
 */
static const MwuiNode *find(const MwuiNode *node, int id)
{
    if (node->id == id)
        return node;
    for (int i = 0; i < node->child_count; ++i) {
        const MwuiNode *found = find(&node->children[i], id);
        if (found)
            return found;
    }
    return nullptr;
}

/**
 * Counts the focusable nodes of a tree and checks the words of every node.
 * @param def The screen definition that gives the words.
 * @param node The node to walk.
 * @param seen The ids met.
 * @param focusable Receives the count of focusable nodes added.
 */
static void walk(const UI_ScreenDef *def, const MwuiNode *node, bool seen[IDS], int *focusable)
{
    if (node->text_key)
        TEST_CHECK(def->text(def->state, node->text_key) != nullptr);
    if (node->value_key)
        TEST_CHECK(def->text(def->state, node->value_key) != nullptr);
    if (node->kind == MWUI_BUTTON || node->kind == MWUI_SLIDER || node->kind == MWUI_CHOICE || node->kind == MWUI_TABS) {
        TEST_CHECK(node->id > 0 && node->id < IDS && !seen[node->id]);
        seen[node->id] = true;
        if (!node->disabled)
            ++*focusable;
    }
    for (int i = 0; i < node->child_count; ++i)
        walk(def, &node->children[i], seen, focusable);
}

/**
 * Checks one page as it stands.
 * @param owner The page.
 */
static void check_page(int owner)
{
    int focus = 0;
    const MwuiNode *root = build(owner, &focus);
    bool seen[IDS] = {false};
    int focusable = 0;
    walk(Players_ScreenDef(owner), root, seen, &focusable);
    TEST_CHECK(focusable > 0 && focus > 0 && focus < IDS && seen[focus]);
    const MwuiNode *start = find(root, focus);
    TEST_CHECK(start && !start->disabled);
    /* A refresh keeps the row the focus stands on. */
    const UI_ScreenDef *def = Players_ScreenDef(owner);
    int kept = PLAYERS_ID_BACK;
    TEST_CHECK(def->build(def->state, &kept) != nullptr && kept == PLAYERS_ID_BACK);
}

/**
 * Registers the pages, then checks each one, the bindings page once for every tab.
 */
static void pages_register_and_build(void)
{
    UI_ScreensPlayers();
    for (int i = 0; i < OWNERS; ++i) {
        const UI_ScreenDef *def = Players_ScreenDef(owners[i]);
        char why[96];
        TEST_CHECK(def != nullptr && UI_ScreenCheck(def, why, sizeof why) == MOTECH_OK);
        check_page(owners[i]);
    }
    static const char *const tabs[] = {"MOVEMENT", "COMBAT", "CAMERA", "MENU", "ACTIONS", "CONSOLE"};
    for (int tab = 0; tab < IN_BIND_CATEGORY_COUNT; ++tab) {
        TEST_CHECK(Players_Category() == tab && !strcmp(words("bind.page"), tabs[tab]));
        check_page(PLAYERS_SCREEN_BINDINGS);
        Players_CategoryTurn(1);
    }
    TEST_CHECK(Players_Category() == IN_BIND_MOVEMENT);
    Players_CategoryTurn(-1);
    TEST_CHECK(Players_Category() == IN_BIND_COMMANDS);
    Players_CategoryTurn(1);
    /* The retired tuning page and the separate menu bindings page are gone. */
    TEST_CHECK(Players_ScreenDef(20004) == nullptr && Players_ScreenDef(20017) == nullptr);
}

/**
 * The hub lists its four pages and Go Back, with Gamepad grey while no controller is connected, and the reset confirmation
 * starts on No.
 */
static void hub_and_reset_rows(void)
{
    int focus = 0;
    const MwuiNode *root = build(PLAYERS_SCREEN_HUB, &focus);
    TEST_CHECK(focus == PLAYERS_ID_SELECT);
    static const struct {
        int id;
        const char *text;
    } rows[] = {{PLAYERS_ID_SELECT, "CONTROLLERS"}, {PLAYERS_ID_BINDINGS, "KEY BINDINGS"},
                {PLAYERS_ID_KEYBOARD, "MOUSE AND KEYBOARD"}, {PLAYERS_ID_GAMEPAD, "GAMEPAD"}, {PLAYERS_ID_BACK, "GO BACK"}};
    int at = 0;
    for (int i = 0; i < root->child_count; ++i) {
        if (root->children[i].kind == MWUI_SPACER)
            continue;
        TEST_CHECK(at < 5 && root->children[i].id == rows[at].id && !strcmp(words(root->children[i].text_key), rows[at].text));
        ++at;
    }
    TEST_CHECK(at == 5 && find(root, PLAYERS_ID_GAMEPAD)->disabled);
    const UI_ScreenDef *hub = Players_ScreenDef(PLAYERS_SCREEN_HUB);
    int grey = PLAYERS_ID_GAMEPAD;
    TEST_CHECK(hub->build(hub->state, &grey) != nullptr && grey == PLAYERS_ID_KEYBOARD);
    root = build(PLAYERS_SCREEN_RESET, &focus);
    TEST_CHECK(focus == PLAYERS_ID_NO && root->child_count == 3 && root->children[1].id == PLAYERS_ID_YES &&
               root->children[2].id == PLAYERS_ID_NO && !strcmp(words("reset.title"), "RESET BINDINGS?"));
}

/**
 * Gives the height of a page in design units.
 * @param owner The page.
 * @return The height.
 */
static float height_of(int owner)
{
    int focus = 0;
    float w = 0.0f;
    float h = 0.0f;
    TEST_CHECK(mwui_measure(build(owner, &focus), mwui_theme_shared(), 1.0f, &w, &h));
    return h;
}

/**
 * Counts what is wrong with the gaps of a page as it stands: one under its title or tabs, one above its actions and no other.
 * @param owner The page.
 * @param head The place of the gap under the title or the tabs, or -1 for a page with neither.
 * @param actions The rows that end the page, 0 for a question, which ends in its answers.
 * @param missing The rows the longest tab has more than this one.
 * @return The number of nodes out of place, each told on stderr.
 */
static int wrong_gaps(int owner, int head, int actions, int missing)
{
    int focus = 0;
    const MwuiNode *root = build(owner, &focus);
    const MwuiSpacing *spacing = &mwui_theme_shared()->spacing;
    const int foot = actions > 0 ? root->child_count - 1 - actions : -1;
    const float room = MWUI_ACTIONS_GAP + (float)missing * (spacing->compact_h + spacing->gap);
    int wrong = 0;
    for (int i = 0; i < root->child_count; ++i) {
        const MwuiNode *node = &root->children[i];
        float want = 0.0f;
        if (i == head)
            want = MWUI_SUBPAGE_HEAD_GAP;
        else if (i == foot)
            want = room;
        const float have = node->kind == MWUI_SPACER ? node->min_h : 0.0f;
        if (have > want - 0.01f && have < want + 0.01f)
            continue;
        (void)fprintf(stderr, "screen %d node %d: a gap of %.2f, wanted %.2f\n", owner, i, (double)have, (double)want);
        ++wrong;
    }
    return wrong;
}

/**
 * Every page has the gaps of the other pages under Options and no blank room of its own.
 */
static void pages_share_their_gaps(void)
{
    static const struct {
        int owner, head, actions;
    } pages[] = {{PLAYERS_SCREEN_HUB, -1, 1},      {PLAYERS_SCREEN_SELECT, 1, 1},   {PLAYERS_SCREEN_KEYBOARD, -1, 1},
                 {PLAYERS_SCREEN_BINDINGS, 2, 2}, {PLAYERS_SCREEN_RESET, -1, 0}, {PLAYERS_SCREEN_GAMEPAD, 2, 2}};
    int wrong = 0;
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; ++i)
        wrong += wrong_gaps(pages[i].owner, pages[i].head, pages[i].actions, 0) != 0;
    if (wrong > 0)
        (void)fprintf(stderr, "%d of 6 pages have gaps of their own\n", wrong);
    TEST_CHECK(wrong == 0);
}

/**
 * Every tab names the targets of its page in order and stands as tall as the others, with the reset right above Go Back.
 */
static void bindings_tabs(void)
{
    static const char *const labels[IN_BIND_CATEGORY_COUNT][IN_BINDING_PAGE_ROWS + 1] = {
        {"MOVE FORWARD", "MOVE BACK", "STRAFE LEFT", "STRAFE RIGHT", "WALK", "JUMP", nullptr},
        {"WEAPON SELECT", "WEAPON MODE", "FIRE", "USE ITEM", "PREVIOUS WEAPON", "NEXT WEAPON", nullptr},
        {"LOOK UP", "LOOK DOWN", "LOOK LEFT", "LOOK RIGHT", nullptr},
        {"MENU UP", "MENU DOWN", "MENU LEFT", "MENU RIGHT", "PREVIOUS PAGE", "NEXT PAGE", nullptr},
        {"PAUSE", "MENU CONFIRM", "MENU BACK", "MENU OPTIONS", nullptr},
        {"NEXT CHARACTER", "PREV CHARACTER", nullptr},
    };
    const float tall = height_of(PLAYERS_SCREEN_BINDINGS);
    /* The rows fit the glass of the console, 176 of the 222 rows of the screen. */
    TEST_CHECK(tall - 2.0f * mwui_theme_shared()->spacing.pad <= mwui_theme_shared()->design_h * 176.0f / 222.0f);
    for (int tab = 0; tab < IN_BIND_CATEGORY_COUNT; ++tab) {
        const float h = height_of(PLAYERS_SCREEN_BINDINGS);
        TEST_CHECK(h > tall - 0.01f && h < tall + 0.01f);
        int focus = 0;
        const MwuiNode *page = build(PLAYERS_SCREEN_BINDINGS, &focus);
        TEST_CHECK(page->children[page->child_count - 2].id == PLAYERS_ID_RESET &&
                   page->children[page->child_count - 1].id == PLAYERS_ID_BACK);
        char key[24];
        int row = 0;
        for (; labels[tab][row]; ++row) {
            TEST_CHECK(Com_Format(key, sizeof key, "bind.row.%d", row));
            const char *text = words(key);
            TEST_CHECK(text && !strcmp(text, labels[tab][row]));
        }
        TEST_CHECK(Com_Format(key, sizeof key, "bind.row.%d", row));
        TEST_CHECK(words(key) == nullptr && !Players_CaptureCell(row, 0));
        TEST_CHECK(wrong_gaps(PLAYERS_SCREEN_BINDINGS, 2, 2, IN_BINDING_PAGE_ROWS - row) == 0);
        Players_CategoryTurn(1);
    }
    TEST_CHECK(IN_CategoryLabel(-1) == nullptr && IN_CategoryLabel(IN_BIND_CATEGORY_COUNT) == nullptr);
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    TEST_CHECK(IN_CategoryRows(IN_BIND_CATEGORY_COUNT, rows) == 0);
    static const struct {
        IN_BindKind kind;
        int count;
    } kinds[] = {{IN_BIND_KIND_GAME, IN_ACT_GAME_COUNT},
                 {IN_BIND_KIND_MENU, IN_MENU_COUNT},
                 {IN_BIND_KIND_COMMAND, IN_COMMAND_COUNT}};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i)
        TEST_CHECK(IN_BindRowLabel((IN_BindRow){.kind = kinds[i].kind, .target = kinds[i].count}) == nullptr &&
                   IN_BindRowLabel((IN_BindRow){.kind = kinds[i].kind, .target = -1}) == nullptr);
    const IN_BindRow next = {.kind = IN_BIND_KIND_COMMAND, .target = IN_COMMAND_VIEW_NEXT};
    TEST_CHECK(!strcmp(IN_BindRowCommand(next), "view_next"));
    TEST_CHECK(IN_BindRowCommand((IN_BindRow){.kind = IN_BIND_KIND_COMMAND, .target = IN_COMMAND_COUNT}) == nullptr &&
               IN_BindRowCommand((IN_BindRow){.kind = IN_BIND_KIND_GAME, .target = IN_ACT_A}) == nullptr);
}

/**
 * The cells show the keycaps of the keyboard binds, the mouse motion that drives the look, and NONE for an empty cell.
 */
static void bindings_cells(void)
{
    TEST_CHECK(!strcmp(Players_CellKey(0, 0), "w") && Players_CellKey(0, 1) == nullptr);
    TEST_CHECK(!strcmp(words("bind.cell.0"), MWUI_CAP_MARK "cap/=W" MWUI_CAP_MARK));
    TEST_CHECK(!strcmp(words("bind.cell.1"), "NONE") && words("bind.cell.12") == nullptr);
    TEST_CHECK(!strcmp(Players_CellKey(4, 0), "lshift") &&
               !strcmp(words("bind.cell.8"), MWUI_CAP_MARK "cap/=LSHIFT" MWUI_CAP_MARK));
    Players_CategoryTurn(1);
    /* Fire is on Left Ctrl and on the left mouse button. */
    TEST_CHECK(!strcmp(Players_CellKey(2, 0), "lctrl") && !strcmp(Players_CellKey(2, 1), "mouse1") &&
               !strcmp(words("bind.cell.4"), MWUI_CAP_MARK "cap/=LCTRL" MWUI_CAP_MARK));
    /* Previous and Next Weapon are on the mouse wheel beside their key. */
    TEST_CHECK(!strcmp(Players_CellKey(4, 0), "f") && !strcmp(words("bind.cell.9"), MWUI_CAP_MARK "cap/mouse_wheel_up" MWUI_CAP_MARK));
    Players_CategoryTurn(1);
    TEST_CHECK(Players_CellKey(0, 0) == nullptr && !strcmp(words("bind.cell.0"), MWUI_CAP_MARK "cap/mouse_look_up" MWUI_CAP_MARK) &&
               !strcmp(words("bind.cell.1"), "NONE"));
    Players_CategoryTurn(1);
    Players_CategoryTurn(1);
    TEST_CHECK(!strcmp(Players_CellKey(1, 0), "enter") && !strcmp(Players_CellKey(1, 1), "mouse1"));
    Players_CategoryTurn(1);
    Players_CategoryTurn(1);
}

/**
 * Stands in for a view command.
 * @param console Unused.
 * @param user Unused.
 * @param argc Unused.
 * @param argv Unused.
 */
static void view_command(MoTechConsole *console, void *user, int argc, const char *const *argv)
{
    (void)console;
    (void)user;
    (void)argc;
    (void)argv;
}

/**
 * Presses and releases a key for the running capture and applies it.
 * @param scancode The key.
 */
static void capture_key(int scancode)
{
    InTest_Key(scancode, true);
    (void)InTest_Frame();
    Players_CapturePoll();
    TEST_CHECK(!Players_Capturing());
    InTest_Key(scancode, false);
    (void)InTest_Frame();
}

/**
 * The cells of the Console tab bind the two view commands and no other. A command the console does not have starts no
 * capture. The light and the frame counter have no row, and the bind of the console still takes both. Restores the factory binds.
 */
static void command_cells(void)
{
    while (Players_Category() != IN_BIND_COMMANDS)
        Players_CategoryTurn(1);
    TEST_CHECK(Players_CellKey(0, 0) == nullptr && !strcmp(words("bind.cell.0"), "NONE"));
    TEST_CHECK(!Players_CaptureCell(0, 0) && !Players_Capturing() && strstr(UI_BindingError(), "view_next") != nullptr);
    MoTechConsole *console = motech_engine_console(InTest_Engine());
    static const char *const commands[] = {"view_next", "view_prev", "dynamic_light"};
    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; ++i)
        TEST_CHECK(motech_console_register(console, commands[i], view_command, nullptr, "") == MOTECH_OK);
    static const struct {
        int scancode;
        const char *key, *bind;
    } rows[] = {{SDL_SCANCODE_V, "v", "view_next"},
                {SDL_SCANCODE_B, "b", "view_prev"}};
    TEST_CHECK(IN_COMMAND_COUNT == 2);
    for (int row = 0; row < IN_COMMAND_COUNT; ++row) {
        TEST_CHECK(Players_CaptureCell(row, 0));
        capture_key(rows[row].scancode);
        TEST_CHECK(Players_CellKey(row, 0) && !strcmp(Players_CellKey(row, 0), rows[row].key) &&
                   Players_CellKey(row, 1) == nullptr);
        TEST_CHECK(!strcmp(motech_config_binding(IN_Config(), rows[row].key), rows[row].bind));
    }
    TEST_CHECK(!strcmp(words("bind.cell.0"), MWUI_CAP_MARK "cap/=V" MWUI_CAP_MARK));
    TEST_CHECK(IN_KeymapAssignCommand(IN_Config(), "l", "dynamic_light") == MOTECH_OK &&
               !strcmp(motech_config_binding(IN_Config(), "l"), "dynamic_light"));
    TEST_CHECK(IN_KeymapAssignCommand(IN_Config(), "f3", "toggle r_showFps") == MOTECH_OK &&
               !strcmp(motech_config_binding(IN_Config(), "f3"), "toggle r_showFps"));
    TEST_CHECK(UI_BindingReset() && Players_CellKey(0, 0) == nullptr);
    Players_CategoryTurn(1);
    TEST_CHECK(Players_Category() == IN_BIND_MOVEMENT);
}

/**
 * A capture runs on one cell at a time and ends on cancel with nothing bound.
 */
static void capture_starts_and_cancels(void)
{
    TEST_CHECK(Players_CaptureCell(0, 1) && Players_Capturing() && !strcmp(words("bind.cell.1"), "PRESS KEY"));
    TEST_CHECK(!Players_CaptureCell(1, 0));
    Players_CaptureCancel();
    TEST_CHECK(!Players_Capturing() && !strcmp(words("bind.cell.1"), "NONE"));
    TEST_CHECK(!Players_CaptureCell(0, PLAYERS_SLOTS) && !Players_CaptureCell(-1, 0) && !Players_CaptureCell(IN_BINDING_PAGE_ROWS, 0));
}

/**
 * The keyboard page lists its eight rows and each one turns its cvar. The mouse starts raw and linear.
 */
static void keyboard_rows(void)
{
    int focus = 0;
    Players_PageEnter(false);
    (void)build(PLAYERS_SCREEN_KEYBOARD, &focus);
    TEST_CHECK(focus == PLAYERS_ID_ROW_FIRST && Players_Player() == 0 &&
               Players_Device() == PLAYERS_DEVICE_KEYBOARD && Players_DeviceRows() == 8);
    static const int tunes[] = {IN_TUNE_MOUSE_SENSITIVITY, IN_TUNE_MOUSE_RAW, IN_TUNE_MOUSE_ACCEL, IN_TUNE_MOUSE_ACCEL_STRENGTH,
                                IN_TUNE_MOUSE_SMOOTHING, IN_TUNE_MOUSE_INVERT, IN_TUNE_WHEEL_KEY,
                                IN_TUNE_NUMBER_KEYS};
    static const struct {
        const char *name, *value;
    } mouse[] = {{"RAW MOUSE INPUT", "ON"}, {"MOUSE ACCELERATION", "OFF"}, {"ACCEL STRENGTH", "20%"}, {"MOUSE SMOOTHING", "0%"}};
    for (int i = 0; i < 4; ++i) {
        char key[24];
        TEST_CHECK(Com_Format(key, sizeof key, "device.row.%d", i + 1));
        TEST_CHECK(!strcmp(words(key), mouse[i].name));
        TEST_CHECK(Com_Format(key, sizeof key, "device.value.%d", i + 1));
        TEST_CHECK(!strcmp(words(key), mouse[i].value));
    }
    for (int row = 0; row < 8; ++row) {
        TEST_CHECK(Players_DeviceTune(row) == tunes[row]);
        const int before = UI_BindingTuneGet(0, tunes[row]);
        TEST_CHECK(Players_DeviceAdjust(row, 1) && UI_BindingTuneGet(0, tunes[row]) != before);
        TEST_CHECK(Players_DeviceAdjust(row, -1) && UI_BindingTuneGet(0, tunes[row]) == before);
    }
    TEST_CHECK(!strcmp(words("device.value.0"), "8.0") && !strcmp(words("device.value.6"), "HOLD"));
    TEST_CHECK(Players_DeviceAdjust(6, -1) && !strcmp(words("device.value.6"), "OFF") && Players_DeviceAdjust(6, 1));
    TEST_CHECK(!Players_DeviceAdjust(8, 1) && Players_DeviceTune(8) == -1 && Players_DeviceTune(-1) == -1);
    TEST_CHECK(words("device.row.8") == nullptr);
}

/**
 * No page of a player names the HUD layout, and the config and the console still set it for each seat alone.
 */
static void hud_layout_is_a_cvar(void)
{
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    TEST_CHECK(Players_ScreenDef(20031) == nullptr && words("settings.hud") == nullptr && words("settings.hud.value") == nullptr &&
               words("hub.settings") == nullptr);
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        char name[32];
        TEST_CHECK(Com_SeatCvarName("r_hudCorners", seat, name, sizeof name) == COM_SEAT_OK);
        const MoTechCvar *corners = motech_cvar_find(cvars, name);
        TEST_CHECK(corners && corners->integer == 1 && ((unsigned)corners->flags & (unsigned)MOTECH_CVAR_ARCHIVE) != 0u);
        TEST_CHECK(motech_cvar_set(cvars, name, "0") == MOTECH_OK && corners->integer == 0);
        TEST_CHECK(motech_cvar_find(cvars, "r_hudCorners")->integer == 1);
        TEST_CHECK(motech_cvar_set(cvars, name, "1") == MOTECH_OK && corners->integer == 1);
    }
}

/**
 * With one player plugged in, Controllers offers that player and the seat above, and Key Bindings offers no turn. A pad opens the
 * next seat and the Gamepad page, whose controller is apart from the player of the other pages.
 */
static void players_offered(void)
{
    int focus = 0;
    const MwuiNode *root = build(PLAYERS_SCREEN_BINDINGS, &focus);
    TEST_CHECK(find(root, PLAYERS_ID_PLAYER)->kind == MWUI_BUTTON);
    root = build(PLAYERS_SCREEN_SELECT, &focus);
    TEST_CHECK(find(root, PLAYERS_ID_PLAYER)->kind == MWUI_TABS && find(root, PLAYERS_ID_PLUGGED)->disabled &&
               !find(root, PLAYERS_ID_INPUT)->disabled);
    TEST_CHECK(!strcmp(words("select.plugged.value"), "ON") && !strcmp(words("select.input.value"), "KEYBOARD AND MOUSE"));
    Players_PlayerTurn(PLAYERS_SCREEN_SELECT, 1);
    TEST_CHECK(Players_Player() == 1);
    root = build(PLAYERS_SCREEN_SELECT, &focus);
    TEST_CHECK(!find(root, PLAYERS_ID_PLUGGED)->disabled && find(root, PLAYERS_ID_INPUT)->disabled);
    TEST_CHECK(!strcmp(words("select.plugged.value"), "OFF") && !strcmp(words("select.input.value"), "NONE"));
    /* A page that does not offer the player goes back to one it does. */
    (void)build(PLAYERS_SCREEN_BINDINGS, &focus);
    TEST_CHECK(Players_Player() == 0);

    TEST_CHECK(IN_ScriptPad(1, 0, 0, 0) == MOTECH_OK);
    root = build(PLAYERS_SCREEN_BINDINGS, &focus);
    TEST_CHECK(find(root, PLAYERS_ID_PLAYER)->kind == MWUI_TABS);
    Players_PlayerTurn(PLAYERS_SCREEN_BINDINGS, 1);
    TEST_CHECK(Players_Player() == 1);
    TEST_CHECK(!find(build(PLAYERS_SCREEN_HUB, &focus), PLAYERS_ID_GAMEPAD)->disabled);
    check_page(PLAYERS_SCREEN_GAMEPAD);
    TEST_CHECK(Players_Device() == PLAYERS_DEVICE_PAD && Players_DeviceRows() == 11 && Players_DeviceSeat() == 1 &&
               !strcmp(words("pad.name"), "GAMEPAD"));
    root = build(PLAYERS_SCREEN_GAMEPAD, &focus);
    TEST_CHECK(focus == PLAYERS_ID_PAD && find(root, PLAYERS_ID_PAD)->kind == MWUI_BUTTON && find(root, PLAYERS_ID_APPLY)->disabled &&
               !find(root, PLAYERS_ID_PLAYER));
    const UI_ScreenDef *def = Players_ScreenDef(PLAYERS_SCREEN_GAMEPAD);
    for (int row = 0; row < Players_DeviceRows(); ++row) {
        const int tune = Players_DeviceTune(row);
        TEST_CHECK(Players_DeviceAdjust(row, 1));
        TEST_CHECK(IN_TuneIsSeatRow(tune));
        const float level = def->level(def->state, PLAYERS_ID_ROW_FIRST + row);
        TEST_CHECK(level >= 0.0f && level <= 1.0f);
    }
    /* Rumble strength stood at its top, and the step past it stays there. */
    TEST_CHECK(UI_BindingTuneGet(1, IN_TUNE_VIBRATION_STRENGTH) == 100 && UI_BindingTuneGet(0, IN_TUNE_VIBRATION_STRENGTH) == 100);
    TEST_CHECK(!strcmp(words("device.value.10"), "EAST"));
    /* Every numeric setting is a bar that stops at both ends, and each row stands on one of the two tabs. */
    int bars = 0;
    int shown = 0;
    for (int tab = 0; tab < 2; ++tab) {
        TEST_CHECK(wrong_gaps(PLAYERS_SCREEN_GAMEPAD, 2, 2, tab ? 2 : 0) == 0);
        root = build(PLAYERS_SCREEN_GAMEPAD, &focus);
        for (int row = 0; row < Players_DeviceRows(); ++row) {
            char key[24];
            TEST_CHECK(snprintf(key, sizeof key, "device.value.%d", row) < (int)sizeof key);
            const int id = PLAYERS_ID_ROW_FIRST + row;
            const MwuiNode *node = find(root, id);
            if (!node)
                continue;
            ++shown;
            const bool numeric = isdigit((unsigned char)words(key)[0]) != 0;
            TEST_CHECK((node->kind == MWUI_SLIDER) == numeric);
            if (!numeric)
                continue;
            ++bars;
            for (int step = 0; step < 55; ++step)
                TEST_CHECK(Players_DeviceAdjust(row, 1));
            TEST_CHECK(def->level(def->state, id) == 1.0f);
            for (int step = 0; step < 55; ++step)
                TEST_CHECK(Players_DeviceAdjust(row, -1));
            TEST_CHECK(def->level(def->state, id) == 0.0f);
        }
        Players_PadTabTurn();
    }
    TEST_CHECK(shown == 11 && bars == 5);
    /* The next player takes the turn past the ones plugged in on Controllers, never past it. */
    Players_PlayerTurn(PLAYERS_SCREEN_SELECT, 1);
    TEST_CHECK(Players_Player() == 2);
    Players_PlayerTurn(PLAYERS_SCREEN_SELECT, 1);
    TEST_CHECK(Players_Player() == 0);
}

/**
 * One reset brings back the binds, the tuning of every seat and the confirm buttons.
 */
static void controls_reset_together(void)
{
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    TEST_CHECK(UI_BindingUnbind("w") && motech_config_binding(IN_Config(), "w") == nullptr);
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(UI_BindingTuneSet(seat, IN_TUNE_MOVE_DEAD_ZONE, 1 + seat) &&
                   UI_BindingTuneSet(seat, IN_TUNE_CONFIRM_BUTTON, IN_CONFIRM_EAST));
    TEST_CHECK(UI_BindingTuneSet(0, IN_TUNE_MOUSE_INVERT, 1));
    TEST_CHECK(UI_ControlsReset() && motech_config_binding(IN_Config(), "w") != nullptr);
    for (int row = 0; row < IN_TUNE_COUNT; ++row)
        for (int seat = 0; seat < IN_PLAYERS; ++seat) {
            const MoTechCvar *cvar = motech_cvar_find(cvars, IN_TuneName(seat, row));
            TEST_CHECK(cvar && !strcmp(cvar->string, cvar->reset));
        }
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(IN_SeatLayout(seat) == MOTECH_SEAT_SOUTH_CONFIRM);
}

/**
 * Inside a match the players and their inputs hold still, and the other rows work.
 */
static void roster_holds_in_a_match(void)
{
    int focus = 0;
    Players_PageEnter(true);
    Players_PlayerTurn(PLAYERS_SCREEN_SELECT, 1);
    const MwuiNode *root = build(PLAYERS_SCREEN_SELECT, &focus);
    TEST_CHECK(find(root, PLAYERS_ID_PLUGGED)->disabled && find(root, PLAYERS_ID_INPUT)->disabled &&
               !find(root, PLAYERS_ID_REFRESH)->disabled);
    TEST_CHECK(Players_PlugTurn() == MOTECH_ERR_INVALID && Players_InputTurn(1) == MOTECH_ERR_INVALID);
    Players_PageEnter(false);
    root = build(PLAYERS_SCREEN_SELECT, &focus);
    TEST_CHECK(!find(root, PLAYERS_ID_PLUGGED)->disabled);
}

/**
 * Runs the page tests on a plugin built over a memory file system.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    TEST_CHECK(Sys_CvarsRegister(motech_engine_cvars(InTest_Engine())) == MOTECH_OK);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    (void)InTest_Frame();
    ui_test_pack_load();
    pages_register_and_build();
    pages_share_their_gaps();
    hub_and_reset_rows();
    bindings_tabs();
    bindings_cells();
    command_cells();
    capture_starts_and_cancels();
    keyboard_rows();
    hud_layout_is_a_cvar();
    players_offered();
    roster_holds_in_a_match();
    controls_reset_together();
    IN_Shutdown();
    InTest_Destroy();
    printf("players screens passed\n");
    return 0;
}
