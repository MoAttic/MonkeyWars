/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Accessing Controller Pak screen of the boot and the probe that fills it.
 */
#include "ui/screens/pak_boot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "motech/status.h"
#include "ui/ui_screen.h"

static PakBootResult results[PAK_BOOT_PORTS];
static int port_now;
static int ticks_on_port;

PakBootResult PakBoot_Look(int port)
{
    switch (IN_PakCheck(port)) {
    case IN_PAK_READY:
        return PAK_BOOT_READY;
    case IN_PAK_UNUSABLE:
        return PAK_BOOT_UNUSABLE;
    case IN_PAK_ABSENT:
        break;
    }
    return PAK_BOOT_ABSENT;
}

void PakBoot_Begin(void)
{
    memset(results, 0, sizeof results);
    port_now = 0;
    ticks_on_port = 0;
}

bool PakBoot_Tick(PakBootProbeFn probe)
{
    if (port_now >= PAK_BOOT_PORTS)
        return true;
    if (!probe) {
        (void)fprintf(stderr, "Accessing Controller Pak: no probe was given\n");
        abort();
    }
    if (++ticks_on_port < PAK_BOOT_TICKS_PER_PORT)
        return false;
    ticks_on_port = 0;
    results[port_now] = probe(port_now);
    if (results[port_now] == PAK_BOOT_PENDING) {
        (void)fprintf(stderr, "Accessing Controller Pak: the probe of slot %d gave no answer\n", port_now + 1);
        abort();
    }
    port_now++;
    return port_now >= PAK_BOOT_PORTS;
}

PakBootResult PakBoot_Result(int port)
{
    return port >= 0 && port < PAK_BOOT_PORTS ? results[port] : PAK_BOOT_PENDING;
}

int PakBoot_Port(void)
{
    return port_now;
}

const char *PakBoot_Title(void)
{
    return "ACCESSING CONTROLLER PAK";
}

/**
 * Gives the words of a key of the screen.
 * @param state Unused.
 * @param key A key the tree names.
 * @return The words, or nullptr for a key the screen does not name.
 */
static const char *boot_text(void *state, const char *key)
{
    static char lines[PAK_BOOT_PORTS][48];
    (void)state;
    if (!key)
        return nullptr;
    if (strcmp(key, "pak.boot.title") == 0)
        return PakBoot_Title();
    static const char line_prefix[] = "pak.boot.";
    if (strncmp(key, line_prefix, sizeof line_prefix - 1) != 0)
        return nullptr;
    const char *digits = key + sizeof line_prefix - 1;
    char *end = nullptr;
    const long number = strtol(digits, &end, 10);
    const bool is_number = end != digits && *end == '\0';
    const bool is_slot = number >= 0 && number < PAK_BOOT_PORTS;
    if (!is_number || !is_slot)
        return nullptr;
    const int slot = (int)number;
    static const char *const words[] = {"CHECKING", "PAK READY", "NO PAK", "PAK CANNOT BE USED"};
    const PakBootResult result = results[slot];
    const char *word = result == PAK_BOOT_PENDING && slot != port_now ? "WAITING" : words[result];
    const int length = snprintf(lines[slot], sizeof lines[slot], "PLAYER %d  %s", slot + 1, word);
    return length > 0 && length < (int)sizeof lines[slot] ? lines[slot] : nullptr;
}

/**
 * Builds the tree: the title over one line for each slot, all centred in the screen. Nothing takes focus.
 * @param state Unused.
 * @param focus_id Receives zero.
 * @return The root of the tree.
 */
static const MwuiNode *boot_build(void *state, int *focus_id)
{
#define BOOT_LINE(key) {.kind = MWUI_LABEL, .text_key = (key), .min_w = 200.0f, .min_h = 10.0f, .plain = 1, .bold = 1}
    static const MwuiNode lines[] = {
        BOOT_LINE("pak.boot.title"), BOOT_LINE("pak.boot.0"), BOOT_LINE("pak.boot.1"),
        BOOT_LINE("pak.boot.2"),     BOOT_LINE("pak.boot.3"),
    };
#undef BOOT_LINE
    static const MwuiNode column[] = {
        {.kind = MWUI_SPACER, .weight = 1.0f},
        {.kind = MWUI_VBOX, MWUI_CHILDREN(lines)},
        {.kind = MWUI_SPACER, .weight = 1.0f},
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = 0;
    return &root;
}

void PakBoot_Register(void)
{
    static const UI_ScreenDef def = {.owner = PAK_BOOT_OWNER,
                                     .backdrop = UI_BACKDROP_BLACK,
                                     .layer = UI_LAYER_MENU,
                                     .name = "Accessing Controller Pak",
                                     .build = boot_build,
                                     .type = &UI_SCREEN_BOOT,
                                     .text = boot_text};
    char why[96] = "";
    int status = UI_ScreenCheck(&def, why, sizeof why);
    if (status >= 0)
        status = UI_ScreenRegister(&def);
    if (status < 0) {
        (void)fprintf(stderr, "Accessing Controller Pak screen refused (%s): %s\n", motech_status_name(status), why);
        abort();
    }
}
