/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The player item menu handlers: an absent player places nobody and the prompt pulse stays
 * drawable. The argument names the one case to run. Each case is a CTest entry, so it runs in its
 * own process and a crash in one is reported while the others still run. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "tick_clock.h"

extern s32 Player_UpdatePlayerRespawnDelay(MenuBuildState *menu, MessageList *unused);
extern s32 Player_RespawnItemPlayer(MenuBuildEntry *unused, MenuBuildState *menu,
                                    MessageList *unusedList);
extern s32 g_screenImageResourcesEnabled;
extern void Player_DrawPulsingMenuSprite(MenuBuildEntry *sprite, CItemInfo *caption,
                                         CItemInfo *unused, MenuBuildState *style);

enum { PLAYERS = COM_SEAT_MAX, ENTRIES = 16, DEATH_ENTRIES = 3, SHOWN = 0x01800000 };

static SharedPlayer s_players[PLAYERS];
static Shared_PlayerSettingsRecord s_record;
static ControllerProfile s_input;

static int s_placed;

void Player_PlacePlayerForRound(SharedPlayer *player) {
    Test_Check(player != NULL, "only a player is placed");
    s_placed++;
}

s32 Playerai_IsPlayerInactive(void *player) {
    (void)player;
    return 1;
}

unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile) {
    return profile->pressedButtons != 0;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue, (void)source, (void)voice;
    return MOTECH_OK;
}

static GameplayCamera s_camera;
static s32 s_alpha;

void *Menu_GetListContext(s8 *list) {
    (void)list;
    return &s_camera;
}

void OnScreen_SetupTextRendering(void) {}

void OnScreen_LoadTextTileModeOne(void) {}

void OnScreen_LoadTextTileModeTwo(void) {}

void OnScreen_SetTextColors(int red, int green, int blue, int shadowRed, int shadowGreen,
                            int shadowBlue) {
    (void)red, (void)green, (void)blue, (void)shadowRed, (void)shadowGreen, (void)shadowBlue;
}

void OnScreen_SetTextScale(float scaleX, float scaleY) {
    (void)scaleX, (void)scaleY;
}

void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                     f32 scaleY) {
    (void)text, (void)x, (void)y, (void)centred, (void)shadow, (void)scaleX, (void)scaleY;
    s_alpha = alpha;
}

/** Puts the eight players in the menu pool and gives the first one a record and a pad. */
static void seat_players(void) {
    g_gameSession.menu[0].m_Players = s_players;
    s_players[0].record = &s_record;
    s_players[0].controller = &s_input;
}

/** A menu of the death dialog's three entries, in room for sixteen. */
typedef struct {
    MenuBuildState menu;
    MenuBuildEntry entries[ENTRIES];
} Menu;

static void open_menu(Menu *menu, int count, SharedPlayer *player) {
    memset(menu, 0, sizeof *menu);
    menu->menu.entries = menu->entries;
    menu->menu.count = count;
    menu->menu.selectionPlayer = player;
    menu->menu.context = &s_camera;
}

static void case_respawn(void) {
    MenuBuildState menu = {.selectionPlayer = &s_players[0]};

    seat_players();
    Menu setup;
    open_menu(&setup, DEATH_ENTRIES, &s_players[0]);
    Player_ConfigurePlayerMenuFlags(&setup.menu, NULL);
    Test_Check(setup.entries[2].flags == SHOWN && s_players[0].roundResetWordA == 1,
               "the prompt entry is set and the player marked");
    open_menu(&setup, DEATH_ENTRIES, NULL);
    Player_ConfigurePlayerMenuFlags(&setup.menu, NULL);
    Test_Check(setup.entries[2].flags == SHOWN, "no player still shows the prompt");
    s_players[0].computerControlled = 1;
    open_menu(&setup, DEATH_ENTRIES, &s_players[0]);
    setup.entries[2].flags = SHOWN;
    Player_ConfigurePlayerMenuFlags(&setup.menu, NULL);
    Test_Check((setup.entries[2].flags & (u32)SHOWN) == 0, "the view of a bot has no prompt");
    s_players[0].computerControlled = 0;
    s_players[0].lapTimer = 74;
    Test_Check(Player_UpdatePlayerRespawnDelay(&menu, NULL) == 0 && s_placed == 0,
               "the player waits");
    Test_Check(Player_UpdatePlayerRespawnDelay(&menu, NULL) == 1 && s_placed == 1,
               "the 76th idle tick places them");
    Test_Check(Player_RespawnItemPlayer(NULL, &menu, NULL) == 1 && s_placed == 2,
               "the prompt places them");
}

static void case_respawn_without_player(void) {
    MenuBuildState menu = {.state = 2, .input = &s_input};

    Test_Check(Player_UpdatePlayerRespawnDelay(&menu, NULL) == 0,
               "no player leaves the dialog open");
    Test_Check(Player_RespawnItemPlayer(NULL, &menu, NULL) == 1 && s_placed == 0,
               "no player is placed");
}

/** The pulse wraps in its 512 steps at any number of draws, and the alpha stays drawable. */
static void case_pulse(void) {
    MenuBuildState owner = {0};
    MenuBuildState style = {.openA = 1.0f, .openB = 1.0f};
    MenuBuildEntry entry = {.selection = -1, .menu = &owner};
    CItemInfo caption = {0};

    g_screenImageResourcesEnabled = 0;
    for (int draw = 0; draw < 984; draw++) {
        Player_DrawPulsingMenuSprite(&entry, &caption, NULL, &style);
        Test_Check(entry.selection >= 0 && entry.selection < 512, "the pulse wraps");
        Test_Check(s_alpha >= 85 && s_alpha <= 255, "the prompt never disappears");
    }
    style.openA = -1.0f;
    Player_DrawPulsingMenuSprite(&entry, &caption, NULL, &style);
    Test_Check(s_alpha == 85, "a negative opening draws the faintest prompt");
}

/** Ten seconds of ticks move the pulse as far at any tick rate: 300 authored frames of 20 steps. */
static void case_pulse_rate(void) {
    MenuBuildState owner = {0};
    MenuBuildState style = {.openA = 1.0f, .openB = 1.0f};
    CItemInfo caption = {0};

    g_screenImageResourcesEnabled = 0;
    for (int i = 0; i < TICK_RATES; i++) {
        MenuBuildEntry entry = {.menu = &owner};
        int moved = 0;
        Tick_Start();
        for (int tick = 0; tick < 10 * k_tickRates[i]; tick++) {
            const int before = entry.selection;
            Tick_Next(k_tickRates[i]);
            Player_DrawPulsingMenuSprite(&entry, &caption, NULL, &style);
            moved += (entry.selection - before + 512) % 512;
        }
        Test_Check(moved == 6000, "the prompt pulses as fast at any tick rate");
    }
}

typedef struct {
    const char *name;
    void (*run)(void);
} Case;

#define CASE(name) {#name, case_##name}

static const Case CASES[] = {
    CASE(respawn),
    CASE(respawn_without_player),
    CASE(pulse),
    CASE(pulse_rate),
};

int main(int argc, char **argv) {
    for (size_t i = 0; argc == 2 && i < sizeof CASES / sizeof CASES[0]; i++) {
        if (strcmp(argv[1], CASES[i].name) == 0) {
            CASES[i].run();
            /* The game keeps what it allocates until the process ends. */
            Test_Check(fflush(NULL) == 0, "the streams flush");
            _Exit(EXIT_SUCCESS);
        }
    }
    (void)fprintf(stderr, "usage: %s <case>\n", argv[0]);
    return EXIT_FAILURE;
}
