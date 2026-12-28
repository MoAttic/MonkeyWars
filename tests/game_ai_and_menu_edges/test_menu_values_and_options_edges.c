/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the option reads over the real cvar table and a clock the test drives, and the bounds and terminators of
 * the resident menu, steering, video and dialog data. */
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/OSVISCALE.H"
#include "MENU/BUILD/DIALOGS.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "MULTI/MULTI_COMPLETEGAMEOVERDELAY.H"
#include "OVLGAME/MENU_HANDLESESSIONOPTIONPAGE.H"
#include "PORT/CENSORED_EFFECTS.H"
#include "PORT/GAME_OPTIONS.H"
#include "test_check.h"

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TICKS_PER_SECOND = 1000000000, VIDEO_MODES = 42, FLAG_BITS = 32, BEHAVIOURS = 40 };

extern s32 g_barrelPrimaryFlagSoundTable[66];
extern void *g_playerStatusMessage0;
extern void *g_playerSourceEffectOwnerFormat;
extern void *g_playerSourceEffectFinalMessage[16];
extern s32 g_actorBehaviorDispatchModes[BEHAVIOURS];
extern float g_wheelMinimumSectorAngle;
extern float g_wheelMaximumSectorAngle;
extern float g_wheelSectorConversionLimits[2];
extern float g_aiAggressionEasyScale;
extern float g_aiAggressionHardScale;
extern float g_routeFinalNodeReach;
extern float g_routeIntermediateNodeReach;
extern FrontendVideoDimensions g_frontendRegionVideoModes[2][5];

static MoTechEngine *s_engine;
static MoTechCvarRegistry *s_cvars;
static uint64_t s_ticks;

MoTechEngine *Sys_Engine(void) { return s_engine; }
uint64_t Game_ClockTicks(void) { return s_ticks; }

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

/* The handlers the dialog tables name. The test reads the tables and runs none of them. */
void Menu_DrawMenuOptionSprite(struct MenuBuildEntry *entry, struct CItemInfo_t *placed, struct CItemInfo_t *bounds,
                               struct MenuBuildState *menu) {
    (void)entry, (void)placed, (void)bounds, (void)menu;
}
void Menu_DrawMenuItemLabel(struct MenuBuildEntry *entry, struct CItemInfo_t *placed, struct CItemInfo_t *bounds,
                            struct MenuBuildState *menu) {
    (void)entry, (void)placed, (void)bounds, (void)menu;
}
void Player_DrawPulsingMenuSprite(struct MenuBuildEntry *entry, struct CItemInfo_t *placed, struct CItemInfo_t *bounds,
                                  struct MenuBuildState *menu) {
    (void)entry, (void)placed, (void)bounds, (void)menu;
}
int Player_RespawnItemPlayer(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
    return 0;
}
int Menu_ForwardRulesLock(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
    return 1;
}
int Menu_HandleSessionOptionPage(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
    return 2;
}
void Multi_DecreaseGameOverTimer(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
}
void Player_FormatPlayerPartnerStatus(struct MenuBuildEntry *entry, struct MenuBuildState *menu, struct MessageList *list) {
    (void)entry, (void)menu, (void)list;
}
void Player_ConfigurePlayerMenuFlags(struct MenuBuildState *menu, struct MessageList *list) {
    (void)menu, (void)list;
}
void Menu_DrawMenuEntries(struct MenuBuildState *menu, struct MessageList *list) { (void)menu, (void)list; }
int Player_UpdatePlayerRespawnDelay(struct MenuBuildState *menu, struct MessageList *list) {
    (void)menu, (void)list;
    return 0;
}
int Multi_CompleteGameOverDelay(struct MenuBuildState *menu, struct MessageList *list) {
    (void)menu, (void)list;
    return 1;
}

static void set_option(const char *name, const char *value) {
    Test_Check(motech_cvar_set(s_cvars, name, value) == MOTECH_OK, name);
}

static void test_weapon_models(void) {
    static const int modes[] = {INT_MIN, -1, 0, 2, 3, INT_MAX};
    static const char *const beyond[] = {"-1", "3", "2147483647", "-2147483648"};

    set_option("g_weaponModels", "1");
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        Test_Check(use_hd_weapon_models(modes[i]) == 0, "original is detailed in mode 1 only");
    }
    Test_Check(use_hd_actor_weapon_models(-1, 1) == 0, "any non zero actor is a computer");
    for (size_t i = 0; i < sizeof beyond / sizeof beyond[0]; ++i) {
        (void)motech_cvar_set(s_cvars, "g_weaponModels", beyond[i]);
        const int value = G_OptionInt("g_weaponModels");
        Test_Check(value >= 0 && value <= 2, "the option stays in its range");
    }
}

/** The censored models option drops the five kinds the German cartridge leaves out, and nothing while it is off. */
static void test_censored_effects(void) {
    static const int kinds[] = {801, 1140, 1141, 1142, 1143}, kept[] = {INT_MIN, 0, 800, 802, 1036, 1139, 1144, INT_MAX};
    for (int on = 0; on < 2; ++on) {
        set_option("g_censoredModels", on ? "1" : "0");
        for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
            Test_Check(G_CensorsEffect(kinds[i]) == on, "a censored effect follows the option");
        }
        for (size_t i = 0; i < sizeof kept / sizeof kept[0]; ++i) {
            Test_Check(!G_CensorsEffect(kept[i]), "any other effect stays");
        }
    }
    set_option("g_censoredModels", "0");
}

/**
 * Drives the counter at a steady cadence until it has reported two windows. A window counts the frames at both of its
 * ends, so a steady cadence reads at its rate or one above.
 * @param hz Frames per second.
 * @param start Clock value of the first frame.
 */
static void check_cadence(int hz, uint64_t start) {
    set_option("r_showFps", "0");
    G_PictureShown();
    Test_Check(G_HudFrameRate() == -1, "a hidden counter has no rate");
    set_option("r_showFps", "1");
    for (int frame = 0; frame <= 3 * hz; ++frame) {
        s_ticks = start + (uint64_t)frame * TICKS_PER_SECOND / (uint64_t)hz;
        G_PictureShown();
        const int rate = G_HudFrameRate();
        if (frame < hz) {
            Test_Check(rate == -1, "no rate before the first second");
        } else if (frame > 2 * hz + 2) {
            Test_Check(rate >= hz && rate <= hz + 1, "a steady cadence reads its rate");
        }
    }
}

/** The HUD reads the counter 30 times a second, on the frames the game builds. The counter still reads the pictures shown. */
static void check_pictures_not_builds(int hz) {
    set_option("r_showFps", "0");
    G_PictureShown();
    set_option("r_showFps", "1");
    int read = -1;
    for (int picture = 0; picture <= 2 * hz; ++picture) {
        s_ticks = (uint64_t)picture * TICKS_PER_SECOND / (uint64_t)hz;
        G_PictureShown();
        if (picture % (hz / 30) == 0) {
            read = G_HudFrameRate();
        }
    }
    Test_Check(read == hz, "a HUD built 30 times a second reads the rate of the pictures");
}

static void test_frame_rate(void) {
    check_pictures_not_builds(60);
    check_pictures_not_builds(120);
    check_pictures_not_builds(990);
    check_cadence(1, 0);
    check_cadence(37, 0);
    check_cadence(984, 0);
    check_cadence(37, UINT64_MAX - TICKS_PER_SECOND / 2);

    set_option("r_showFps", "0");
    Test_Check(G_HudFrameRate() == -1, "turning the counter off drops the rate");
    G_PictureShown();
    set_option("r_showFps", "1");
    s_ticks = 0;
    G_PictureShown();
    Test_Check(G_HudFrameRate() == -1, "one frame is no rate");
    s_ticks = UINT64_C(1000) * TICKS_PER_SECOND;
    G_PictureShown();
    Test_Check(G_HudFrameRate() == 0, "a very long stall reads zero");
}

static void test_menu_values(void) {
    for (unsigned bit = 0; bit < FLAG_BITS; ++bit) {
        const uint32_t flag = (uint32_t)g_barrelPrimaryFlagSoundTable[(ptrdiff_t)bit * 2];
        Test_Check(flag == UINT32_C(1) << bit, "each flag bit has its own row");
        Test_Check(g_barrelPrimaryFlagSoundTable[(ptrdiff_t)bit * 2 + 1] > 0, "each flag row has a sound");
    }
    Test_Check(g_barrelPrimaryFlagSoundTable[64] == 0 && g_barrelPrimaryFlagSoundTable[65] == 0,
               "the flag table ends in a zero row");
    for (int i = 0; i < 16; ++i) {
        const char *message = g_playerSourceEffectFinalMessage[i];
        Test_Check(message != nullptr && message[0] != '\0', "every final message has text");
    }
    Test_Check(strstr(g_playerStatusMessage0, "%s") == nullptr, "a self frag names nobody");
    Test_Check(strstr(g_playerSourceEffectOwnerFormat, "%s") != nullptr, "the owner line takes a name");
}

static void test_steering(void) {
    for (int i = 0; i < BEHAVIOURS; ++i) {
        Test_Check(g_actorBehaviorDispatchModes[i] >= 0 && g_actorBehaviorDispatchModes[i] <= 8, "a known mode");
    }
    Test_Check(g_wheelMinimumSectorAngle > 0.0f && g_wheelMinimumSectorAngle < g_wheelMaximumSectorAngle,
               "the wheel sector angles are ordered");
    Test_Check(g_wheelSectorConversionLimits[1] + 1.0f == g_wheelSectorConversionLimits[0],
               "the last sector is one below the count");
    Test_Check(g_aiAggressionEasyScale < 1.0f && g_aiAggressionHardScale > 1.0f, "easy is below hard");
    Test_Check(g_routeFinalNodeReach > 0.0f && g_routeFinalNodeReach < g_routeIntermediateNodeReach,
               "the last node is reached closer");
}

static void test_video(void) {
    for (int region = 0; region < 2; ++region) {
        Test_Check(g_frontendRegionVideoModes[region][0].width == 284 &&
                       g_frontendRegionVideoModes[region][0].height == 222,
                   "each region starts in the small mode");
        for (int mode = 0; mode < 5; ++mode) {
            const FrontendVideoDimensions *size = &g_frontendRegionVideoModes[region][mode];
            Test_Check((size->width == 0) == (size->height == 0), "a size has both sides or neither");
            Test_Check(size->width >= 0 && size->width <= 640 && size->height >= 0 && size->height <= 480,
                       "a size fits the screen");
        }
        Test_Check(g_frontendRegionVideoModes[region][4].width == 0, "the last row is empty");
    }
    // The game headers declare the table by its first byte.
    const Modep *const modes = (const Modep *)(const void *)&g_videoModeLabels;
    for (int i = 0; i < VIDEO_MODES; ++i) {
        const u32 width = modes[i].comRegs.width;
        Test_Check(modes[i].type == i, "a mode sits at its own index");
        Test_Check(width == 320 || width == 640 || width == 1280, "a known line width");
    }
}

static const char *item_text(const MenuBuildItem *item) {
    return *(const char *const *)item->resource; // the label resource is the address of its text pointer
}

static void test_dialogs(void) {
    const MenuBuildDefinition *const deaths[] = {&g_playerDeathDialogSlotFirst, &g_playerDeathDialogSlotSecond,
                                                 &g_playerDeathDialogSlotThird, &g_playerDeathDialogSlotFourth};

    for (size_t i = 0; i < sizeof deaths / sizeof deaths[0]; ++i) {
        const MenuBuildDefinition *dialog = deaths[i];
        Test_Check(dialog->count == 3 && dialog->initialize == Player_ConfigurePlayerMenuFlags, "a death dialog");
        Test_Check(dialog->draw == Menu_DrawMenuEntries && dialog->hold == Player_UpdatePlayerRespawnDelay,
                   "it draws and waits");
        Test_Check(dialog->items[2].confirm == Player_RespawnItemPlayer, "its last item respawns");
        Test_Check(dialog->items[1].update == Player_FormatPlayerPartnerStatus && item_text(&dialog->items[1])[0] == '\0',
                   "its line is written while it is up and starts empty");
        for (size_t other = 0; other < i; ++other)
            Test_Check(item_text(&dialog->items[1]) != item_text(&deaths[other]->items[1]), "each has a line of its own");
    }
    const MenuBuildItem *answers = g_playerRespawnCountDialog_de.items;
    Test_Check(g_playerRespawnCountDialog_de.count == 3, "the continue dialog");
    Test_Check(strcmp(item_text(&answers[1]), "yes") == 0 && answers[1].confirm == Menu_ForwardRulesLock, "yes");
    Test_Check(strcmp(item_text(&answers[2]), "no") == 0 && answers[2].confirm == Menu_HandleSessionOptionPage, "no");
    Test_Check(g_playerRespawnDialog.count == 2 && g_playerRespawnDialog.hold == Multi_CompleteGameOverDelay,
               "the game over dialog waits");
    Test_Check(item_text(&g_playerRespawnDialog.items[1])[0] == '\0', "its timer label starts empty");
}

int main(void) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr, "the engine is created");
    s_cvars = motech_engine_cvars(s_engine);
    Test_Check(Sys_CvarsRegister(s_cvars) == MOTECH_OK, "the cvar table registers");
    test_weapon_models();
    test_censored_effects();
    test_frame_rate();
    test_menu_values();
    test_steering();
    test_video();
    test_dialogs();
    motech_engine_destroy(s_engine);
    puts("menu values and options edges: pass");
    return 0;
}
