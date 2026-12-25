/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pak_boot.c
 * @brief The Accessing Controller Pak boot screen: the probe visits the four slots in turn, keeps what each one answers, ends
 *        after the last one so the boot goes on to the first logo, and the screen opens over the menu layer.
 */
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../screens/pak_boot.h"
#include "../ui_screen.h"

#define CHECK(condition) Test_Check((condition), #condition)

int G_MenuAction(int owner, const MwuiAction *action)
{
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner)
{
    (void)owner;
}

void G_MenuClosed(int owner)
{
    (void)owner;
}

static int g_probed[16];
static int g_probe_count;

/* Answers each slot by its number: 0 ready, 1 absent, 2 unusable, 3 ready. */
static PakBootResult fake_probe(int port)
{
    if (g_probe_count < 16)
        g_probed[g_probe_count] = port;
    ++g_probe_count;
    static const PakBootResult answers[PAK_BOOT_PORTS] = {PAK_BOOT_READY, PAK_BOOT_ABSENT, PAK_BOOT_UNUSABLE,
                                                          PAK_BOOT_READY};
    return answers[port];
}

int main(void)
{
    /* The title is the words of the screen, in capitals the prompt font holds. */
    CHECK(strcmp(PakBoot_Title(), "ACCESSING CONTROLLER PAK") == 0);
    for (const char *c = PakBoot_Title(); *c; ++c)
        CHECK(*c >= 32);

    /* A new probe has looked at nothing. */
    PakBoot_Begin();
    CHECK(PakBoot_Port() == 0);
    for (int i = 0; i < PAK_BOOT_PORTS; ++i)
        CHECK(PakBoot_Result(i) == PAK_BOOT_PENDING);
    CHECK(PakBoot_Result(-1) == PAK_BOOT_PENDING && PakBoot_Result(PAK_BOOT_PORTS) == PAK_BOOT_PENDING);

    /* Each slot waits its ticks, so the screen shows, then is looked at once, in order, and the probe moves on. */
    int ticks = 0;
    bool done = false;
    while (!done) {
        const int before = g_probe_count;
        done = PakBoot_Tick(fake_probe);
        ++ticks;
        const bool slot_end = ticks % PAK_BOOT_TICKS_PER_PORT == 0;
        CHECK(g_probe_count == before + (slot_end ? 1 : 0));
        CHECK(PakBoot_Port() == ticks / PAK_BOOT_TICKS_PER_PORT);
        CHECK(done == (ticks == PAK_BOOT_PORTS * PAK_BOOT_TICKS_PER_PORT));
        CHECK(ticks <= PAK_BOOT_PORTS * PAK_BOOT_TICKS_PER_PORT);
    }
    CHECK(g_probe_count == PAK_BOOT_PORTS);
    for (int i = 0; i < PAK_BOOT_PORTS; ++i)
        CHECK(g_probed[i] == i);
    CHECK(PakBoot_Result(0) == PAK_BOOT_READY && PakBoot_Result(1) == PAK_BOOT_ABSENT);
    CHECK(PakBoot_Result(2) == PAK_BOOT_UNUSABLE && PakBoot_Result(3) == PAK_BOOT_READY);
    CHECK(PakBoot_Port() == PAK_BOOT_PORTS);

    CHECK(PakBoot_Result(INT_MIN) == PAK_BOOT_PENDING && PakBoot_Result(INT_MAX) == PAK_BOOT_PENDING);

    /* A finished probe stays finished and looks at nothing more, with or without a probe. */
    CHECK(PakBoot_Tick(fake_probe));
    CHECK(PakBoot_Tick(nullptr));
    CHECK(g_probe_count == PAK_BOOT_PORTS);

    /* A new probe starts clean. */
    PakBoot_Begin();
    CHECK(PakBoot_Port() == 0 && PakBoot_Result(0) == PAK_BOOT_PENDING);
    CHECK(!PakBoot_Tick(fake_probe));

    /* The screen registers once and opens over the menu layer, and closes. */
    PakBoot_Register();
    CHECK(UI_ScreenOpen(PAK_BOOT_OWNER) == MOTECH_OK);
    CHECK(UI_ScreenTop(UI_LAYER_MENU) == PAK_BOOT_OWNER);
    CHECK(UI_ScreenClose(PAK_BOOT_OWNER) == MOTECH_OK);
    puts("pak_boot: ok");
    return 0;
}
