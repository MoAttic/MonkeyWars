/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The three dialogs a match opens over a dead player, from their real tables through the real menu units: each one is built,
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
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/NET_SEAM.H"
#include "test_check.h"
#include "test_matrix.h"
#include "qcommon/com_format.h"

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

/* No dialog of this test may stop the game. */
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}

enum {
    TINT_SPRITE = 901,
    WAIT_SPRITE = 100,
    MENU_OPEN = 2,
    MENU_CONFIRMED = 3,
    MENU_CLOSING = 4,
    CHOICE_NO = 2,
    DEATH_CAPTION = 1,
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
s32 g_creditsTextDrawingEnabled;
s32 g_screenImageResourcesEnabled;
int g_sessionOptionResetMode;
const NetSeam *g_netSeam; /* no network match */
u32 g_gameLoopFrameCount;
float g_frameElapsedTime = 1.0f;
f32 literals_Scene_GetPlatformRoutePoint = 1.0f;
const f32 g_pakMenuAnimationLimits[4] = {1.0f};
float g_menuPanelOpenRate = 0.4f;
float g_menuPanelOpenLimit = 1.0f;
float g_menuPanelCloseRate = 0.4f;
const float g_menuCenterFraction = 0.5f;

static struct {
    int sprite, sprites, texts, respawns, resets;
    bool confirm;
    char caption[DEATH_CAPTION_SIZE]; /* the first line drawn since the dialog was built */
} s_seen;

float Hud_TextAspectScale(void) { return 1.0f; }
float Hud_ContentScaleSet(float scale) { (void)scale; return 1.0f; }
int IsModeThirteen(void) { return 0; }
u8 *Menu_GetDynamicItemText(MenuBuildEntry *) { return NULL; }
f32 Menu_MeasureLine(u8 *text, f32 scale, f32) { return (f32)strlen((const char *)text) * scale; }

void OnScreen_GetImageDimensions(s32, s32, s32 *width, s32 *height) {
    *width = 64;
    *height = 32;
}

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
    if (s_seen.texts == 0)
        Test_Check(Com_Format(s_seen.caption, sizeof s_seen.caption, "%s", (const char *)text), "the text fits");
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
const char *Fighter_Label(const Shared_PlayerSettingsRecord *record) { return (const char *)record->name; }
void Player_PlacePlayerForRound(void *) { ++s_seen.respawns; }
void Match_ResetMatchControllerState(void *) { ++s_seen.resets; }

/* The open menu with its entries behind it, as the cache hands it out. */
static MenuBuildState *s_menu;
static GameplayCamera s_camera = {.viewWidth = 284.0f, .viewHeight = 222.0f};
static int s_computer; /* a bot plays the player of the next dialog */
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
    s_player.computerControlled = s_computer;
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
static void check_death_dialog(void) {
    MenuBuildDefinition *const dialog = &g_playerDeathDialog;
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

/** The death dialog in the view of a watched bot: the same tint and line, no prompt, no button and no respawn. It closes once the
 * bot is back. */
static void check_bot_dialog(void) {
    MenuBuildDefinition *const dialog = &g_playerDeathDialog;
    static SharedPlayer killer;
    static Shared_PlayerSettingsRecord record;
    Test_Check(Com_Format((char *)record.name, sizeof record.name, "MO"), "the text fits");
    killer.record = &record;
    s_computer = 1;
    MenuBuildState *menu = build(dialog);
    s_player.lastKiller = &killer;
    s_player.deathReactionVariant = 1;
    Test_Check(s_player.roundResetWordA == 1, "the setup marks a bot as it marks a person");
    run_to(menu, MENU_OPEN);
    dialog->draw(menu, &s_camera.messageList);
    Test_Check(s_seen.sprites == 1 && s_seen.sprite == TINT_SPRITE, "the view of a bot takes the tint of a death");
    Test_Check(s_seen.texts == 1 && strcmp(s_seen.caption, "Fragged by MO.") == 0,
               "the view of a bot says who killed it and asks for no button");
    s_seen.confirm = true;
    s_pad.pressedButtons = 0xFFFFFFFFu;
    for (int tick = 0; tick < 10 * TICKS; ++tick)
        Test_Check(Menu_UpdateMenuEntries(menu, &s_camera.messageList) == 0, "the dialog of a dead bot stays");
    Test_Check(menu->state == MENU_OPEN && s_seen.respawns == 0, "no pad and no wait of the dialog brings a bot back");
    s_player.health = 1;
    run_to(menu, MENU_CLOSING);
    Test_Check(s_seen.respawns == 0, "a bot that is back closes its dialog and is not placed again");
    s_pad.pressedButtons = 0;
    s_computer = 0;
}

/** Every view has a line of its own, so the deaths of two views at once never share their words. */
static void check_lines(void) {
    const char *lines[COM_SEAT_MAX];
    for (int view = 0; view < COM_SEAT_MAX; ++view) {
        s_camera.index = view;
        const MenuBuildState *menu = build(&g_playerDeathDialog);
        lines[view] = *(char *const *)menu->entries[DEATH_CAPTION].resource;
        Test_Check(lines[view][0] == '\0', "the line of a view starts empty");
        for (int other = 0; other < view; ++other)
            Test_Check(lines[other] != lines[view], "two views have two lines");
    }
    s_camera.index = 0;
}

/**
 * Opens a death dialog and checks the line it draws.
 * @param killer Who the player died by, NULL for the arena.
 * @param variant The variant drawn at the death.
 * @param want The line.
 */
static void check_caption(SharedPlayer *killer, int variant, const char *want) {
    MenuBuildDefinition *const dialog = &g_playerDeathDialog;
    MenuBuildState *menu = build(dialog);
    s_player.lastKiller = killer;
    s_player.deathReactionVariant = variant;
    run_to(menu, MENU_OPEN);
    dialog->draw(menu, &s_camera.messageList);
    if (strcmp(s_seen.caption, want) != 0)
        (void)fprintf(stderr, "the death dialog says %s, not %s\n", s_seen.caption, want);
    Test_Check(strcmp(s_seen.caption, want) == 0, "the death dialog says how the player died");
}

/** The line of a death dialog names the killer, or how a player died with none, and never shows an unfilled field. */
static void check_death_captions(void) {
    static const char *const by_killer[] = {"Mangled by MO.",    "Fragged by MO.",   "Smacked by MO.", "MO obliterated you.",
                                            "MO butchered you.", "MO crushed you.", "Pounded by MO."};
    static const char *const by_arena[] = {"your other left.", "Oops...", "Bad move...", "Um... Watch your step?",
                                           "Munch.",           "Oops...", "You were bested."};
    static SharedPlayer killer;
    static Shared_PlayerSettingsRecord record;
    Test_Check(Com_Format((char *)record.name, sizeof record.name, "MO   "), "the text fits");
    killer.record = &record;
    for (int variant = 0; variant < 7; ++variant) {
        check_caption(&killer, variant, by_killer[variant]);
        check_caption(NULL, variant, by_arena[variant]);
        check_caption(&s_player, variant, "You fragged yourself.");
    }
    /* A dialog over no player has no line, and the line of the death before is gone. */
    MenuBuildState *menu = build(&g_playerDeathDialog);
    menu->selectionPlayer = NULL;
    run_to(menu, MENU_OPEN);
    Test_Check(**(char *const *)menu->entries[DEATH_CAPTION].resource == '\0', "a dialog over no player says nothing");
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
    check_death_dialog();
    check_bot_dialog();
    check_lines();
    check_death_captions();
    check_continue_dialog();
    check_wait_dialog();
    Test_Check(TestMatrix_EachRate(check_wait_rate, NULL) == 0, "every display rate ends the wait");
    free(s_menu);
    (void)puts("dialog_handlers: every handler of the three dialogs runs through its own field");
    return 0;
}
