/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The six dialogs a match opens over a dead player, from their real tables through the real menu units: each one is built,
 * opened, drawn and confirmed, so every handler of the tables runs through the callback field that holds it. A sanitizer
 * build stops at a handler whose type is not the type of its field, and at a write past the entries of a dialog: each menu
 * block is a heap block of the exact size the game allocates. The engine calls are recorded. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/BUILD/DIALOGS.H"
#include "MENU/MENU_BOX.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "MENU/PAK/MENU_INITIALIZEMENU.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "test_check.h"
#include "test_matrix.h"

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

enum {
    TINT_SPRITE = 901,
    WAIT_SPRITE = 100,
    MENU_OPEN = 2,
    MENU_CONFIRMED = 3,
    MENU_CLOSING = 4,
    CHOICE_NO = 2,
    DEATH_PROMPT = 2,
    DEATH_ENTRIES = 3,
    TICKS = 20
};
/* The two flags of an entry that is drawn and can be selected. */
static const u32 k_entry_shown = 0x01800000u;

/* The state the units read. */
s32 g_hudReferenceViewportWidth = 284;
s32 g_hudReferenceViewportHeight = 222;
struct Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
struct FontStyle g_tutorialStatusBars;
TextBoundsFont g_menuFontStyles[9];
MenuBoxCorner g_menuBoxCorners[8];
s32 g_multiplayerItemRenderState;
s32 g_creditsTextDrawingEnabled;
s32 g_screenImageResourcesEnabled;
int g_sessionOptionResetMode;
u32 g_gameLoopFrameCount;
float g_frameElapsedTime = 1.0f;
f32 literals_Scene_GetPlatformRoutePoint = 1.0f;
const f32 g_pakMenuAnimationLimits[4] = {1.0f};
float g_menuPanelOpenRate = 0.4f;
float g_menuPanelOpenLimit = 1.0f;
float g_menuPanelCloseRate = 0.4f;
const float g_menuCenterFraction = 0.5f;
float g_menuTextDefaultScale = 1.0f;
f32 g_menuTextScreenHeightScale = 0.108108111f;
f32 g_menuTextFontHeightPadding = 0.5f;
f32 g_menuTextFontHeightScale = 0.00450450461f;
f32 g_menuTextAlternateFontHeightScale = 0.00450450461f;
f32 g_menuTextScreenWidthScale = 0.00352112669f;
f32 g_menuTextAlternateScreenHeightScale = 0.00450450461f;
f32 g_menuSpriteAlphaScale = 255.0f;

static struct {
    int sprite, sprites, texts, respawns, resets;
    bool confirm;
} s_seen;

float Hud_TextAspectScale(void) { return 1.0f; }
int IsModeThirteen(void) { return 0; }
u32 Defs_GetMemorySize(void) { return 0x800000; }
u8 *Menu_GetDynamicItemText(MenuBuildEntry *) { return NULL; }
f32 Menu_MeasureLine(u8 *text, f32 scale, f32) { return (f32)strlen((const char *)text) * scale; }

void OnScreen_GetImageDimensions(s32, s32, s32 *width, s32 *height) {
    *width = 64;
    *height = 32;
}

void OnScreen_SetupFillMode(void) {}
void OnScreen_SetupTextRendering(void) {}
void OnScreen_LoadTextTileModeOne(void) {}
void OnScreen_LoadTextTileModeTwo(void) {}
void OnScreen_SetTextColors(int, int, int, int, int, int) {}
void OnScreen_SetTextScale(float, float) {}
void OnScreen_DrawBevelBox(s32, s32, s32, s32, s32, s32, s32, s32, s32, s32) {}

void OnScreen_DrawSpriteResource(s32 id, s32, f32, f32, f32, f32, s32, u32) {
    s_seen.sprite = id;
    ++s_seen.sprites;
}

void Onscrn_DrawText(void *text, s32, s32, s32, s32, s32, f32, f32) {
    Test_Check(text != NULL, "a drawn line has its words");
    ++s_seen.texts;
}

/* The pad presses its confirm button and nothing else. */
unsigned int Control_IsAButtonPressed(struct ControllerProfile *) { return s_seen.confirm ? 1u : 0u; }
int Control_IsLeftPressed(struct ControllerProfile *) { return 0; }
int Control_IsRightPressed(struct ControllerProfile *) { return 0; }
int Control_IsNavUp(void *) { return 0; }
int Control_IsNavDown(void *) { return 0; }

/* The screen images stay off, so no cache is reached. */
void *Scene_StartWorldEffect(void *, s32, s32, s32) { return NULL; }
void Cache_MarkResourceInUse(s32, void *) {}
void Cache_UnlockResource(void *, void *) {}

s32 Playerai_IsPlayerInactive(void *) { return 0; }
void Player_PlacePlayerForRound(void *) { ++s_seen.respawns; }
void Match_ResetMatchControllerState(void *) { ++s_seen.resets; }

/* The open menu with its entries behind it, as the cache hands it out. */
static MenuBuildState *s_menu;
static GameplayCamera s_camera = {.viewWidth = 284.0f, .viewHeight = 222.0f};
static SharedPlayer s_player;
static struct ControllerProfile s_pad;

/** Builds a dialog over the player, in a block with room for its own entries and no more, and gives its menu. */
static MenuBuildState *build(MenuBuildDefinition *dialog) {
    static void *allocation;
    free(s_menu);
    s_menu = calloc(1, sizeof *s_menu + (size_t)dialog->count * sizeof *s_menu->entries);
    Test_Check(s_menu != NULL, "the menu block is allocated");
    memset(&s_seen, 0, sizeof s_seen);
    memset(&s_player, 0, sizeof s_player);
    Menu_InitializeMenu(s_menu, &allocation, dialog, 0, (intptr_t)&s_player, &s_pad, 0, &s_camera.messageList);
    return s_menu;
}

/** Runs a menu until it reaches a state. */
static void run_to(MenuBuildState *menu, int state) {
    for (int tick = 0; tick < TICKS && menu->state != state; ++tick)
        Test_Check(Menu_UpdateMenuEntries(menu, &s_camera.messageList) == 0, "an open dialog stays in the list");
    Test_Check(menu->state == state, "the dialog reaches its state");
}

/** Presses the confirm button on the selected entry of an open dialog. */
static void confirm(MenuBuildState *menu) {
    s_seen.confirm = true;
    Test_Check(Menu_UpdateMenuEntries(menu, &s_camera.messageList) == 0, "a confirmed dialog still fades out");
    Test_Check(menu->state == MENU_CONFIRMED, "the confirm closes the dialog");
}

/** The death dialog: a setup, a respawn check each tick, a tint, a caption and a prompt that respawns the player. */
static void check_death_dialog(MenuBuildDefinition *dialog) {
    Test_Check(dialog->count == DEATH_ENTRIES, "the death dialog has three entries");
    MenuBuildState *menu = build(dialog);
    Test_Check((menu->entries[DEATH_PROMPT].flags & k_entry_shown) == k_entry_shown, "the setup shows the respawn prompt");
    Test_Check(s_player.roundResetWordA == 1, "the setup of the death dialog marks the player");
    run_to(menu, MENU_OPEN);
    dialog->draw(menu, &s_camera.messageList);
    Test_Check(s_seen.sprites == 1 && s_seen.sprite == TINT_SPRITE, "the death dialog draws its tint once");
    Test_Check(s_seen.texts == 2, "the death dialog draws its caption and its prompt");
    Test_Check(s_seen.respawns == 0, "an open death dialog waits for the player");
    confirm(menu);
    Test_Check(s_seen.respawns == 1, "the prompt respawns the player");
}

/** The continue dialog: yes respawns the player, no gives the player up. */
static void check_continue_dialog(void) {
    MenuBuildState *menu = build(&g_playerRespawnCountDialog_de);
    run_to(menu, MENU_OPEN);
    g_playerRespawnCountDialog_de.draw(menu, &s_camera.messageList);
    Test_Check(s_seen.sprites == 0 && s_seen.texts == 3, "the continue dialog draws its question and its two answers");
    confirm(menu);
    Test_Check(s_seen.respawns == 1, "yes respawns the player");

    menu = build(&g_playerRespawnCountDialog_de);
    run_to(menu, MENU_OPEN);
    menu->selected = CHOICE_NO;
    s_player.controlKind = 1;
    confirm(menu);
    Test_Check(s_seen.respawns == 0 && s_player.controlKind == 0, "no takes the control from the player");
}

/** The wait dialog: its entry counts the timer down, and the dialog ends the match when the timer is out. */
static void check_wait_dialog(void) {
    MenuBuildState *menu = build(&g_playerRespawnDialog);
    g_gameSettings.counters.m_GameOverTimer = 5.0f;
    Test_Check(Menu_UpdateMenuEntries(menu, &s_camera.messageList) == 0, "the wait dialog opens");
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 4.0f, "a tick takes its time from the timer");
    g_playerRespawnDialog.draw(menu, &s_camera.messageList);
    Test_Check(s_seen.sprites == 1 && s_seen.sprite == WAIT_SPRITE && s_seen.texts == 1, "the wait dialog draws its two parts");
    Test_Check(s_seen.resets == 0, "the match runs while the timer does");
    run_to(menu, MENU_CLOSING);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f && s_seen.resets == 1, "the match ends when the timer is out");
}

/** The wait dialog ends the match after the same game time at any display rate, and never while time stands. */
static int check_wait_rate(const TestMatrixRate *rate, void *user) {
    (void)user;
    const f32 elapsed = 30.0f / (f32)rate->hz;
    MenuBuildState *menu = build(&g_playerRespawnDialog);
    g_gameSettings.counters.m_GameOverTimer = 5.0f;
    g_frameElapsedTime = 0.0f;
    for (int tick = 0; tick < TICKS; ++tick)
        Test_Check(Menu_UpdateMenuEntries(menu, &s_camera.messageList) == 0, rate->label);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 5.0f && s_seen.resets == 0, "a paused match keeps its timer");
    g_frameElapsedTime = elapsed;
    int ticks = 0;
    for (; ticks < 2000 && s_seen.resets == 0; ++ticks)
        Test_Check(Menu_UpdateMenuEntries(menu, &s_camera.messageList) == 0, rate->label);
    const f32 took = (f32)ticks * elapsed;
    Test_Check(s_seen.resets == 1 && took >= 5.0f - 0.01f && took <= 5.0f + 2.0f * elapsed + 0.01f, rate->label);
    g_frameElapsedTime = 1.0f;
    return 0;
}

int main(void) {
    for (size_t i = 0; i < sizeof g_menuFontStyles / sizeof g_menuFontStyles[0]; ++i)
        g_menuFontStyles[i] = (TextBoundsFont){.width = 6.0f, .height = 8.4f, .scaleX = 0.25f, .scaleY = 0.25f};
    check_death_dialog(&g_playerDeathDialogSlotFirst);
    check_death_dialog(&g_playerDeathDialogSlotSecond);
    check_death_dialog(&g_playerDeathDialogSlotThird);
    check_death_dialog(&g_playerDeathDialogSlotFourth);
    check_continue_dialog();
    check_wait_dialog();
    Test_Check(TestMatrix_EachRate(check_wait_rate, NULL) == 0, "every display rate ends the wait");
    free(s_menu);
    (void)puts("dialog_handlers: every handler of the six dialogs runs through its own field");
    return 0;
}
