/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the controls store as the command lines config.cfg keeps it in. A store written as text and run back through
 * the console commands comes back whole, with the pads in the order of their use, and a line that does not check changes
 * nothing. The platform I/O under Com_Print is stubbed. */
#include "../../code/input/in_controls.h"
#include "../../code/qcommon/com_config_controls.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    return false;
}

static const char *last_line(const Com_Context *common) {
    return common->console[(common->console_line - 1) % COM_CONSOLE_LINES];
}
static void run(Com_Context *common, const char *text) {
    Test_Check(Com_CommandAppend(&common->commands, text), "queue lines");
    Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
}

static N64cControlSettings sample(void) {
    N64cControlSettings store;
    N64cControls_Defaults(&store);
    store.auto_assign = 0;
    store.kbm_player = 2;
    store.mouse.sensitivity = 123;
    store.mouse.invert_y = 1;
    store.keyboard.walk_speed = 70;
    store.gamepad_default.look_sensitivity = 21;
    snprintf(store.kbm_keyboard, sizeof store.kbm_keyboard, "v0Ab-_");
    snprintf(store.pad_template, sizeof store.pad_template, "wTemplate");
    const char *const ids[] = {"pad:0300aaaa:0", "pad:0300bbbb:1", "pad:0300cccc:2"};
    /* Touch the pads in an order that is not the order of the array, so the seen order has to survive. */
    N64cStoredPad *pad = N64cControls_TouchPad(&store, ids[1]);
    Test_Check(pad != NULL, "pad one");
    pad->player = 3;
    pad->settings.look_sensitivity = 5;
    snprintf(pad->bindings, sizeof pad->bindings, "vPad1");
    pad = N64cControls_TouchPad(&store, ids[0]);
    Test_Check(pad != NULL, "pad two");
    pad->player = N64C_CTL_UNSET;
    pad->settings.vibration = 0;
    pad = N64cControls_TouchPad(&store, ids[2]);
    Test_Check(pad != NULL, "pad three");
    pad->player = 1;
    pad->settings.trigger_threshold = 77;
    return store;
}

int main(void) {
    N64cControlSettings store = sample();
    char text[8192];
    const size_t length = IN_ControlsFormatCommands(&store, text, sizeof text);
    Test_Check(length > 0 && length < sizeof text && text[length] == '\0', "the store formats");
    Test_Check(strstr(text, "ctl assign auto_assign 0\n") && strstr(text, "ctl assign kbm 2\n") &&
                   strstr(text, "ctl mouse sensitivity 123\n") && strstr(text, "ctl bindings keyboard v0Ab-_\n") &&
                   strstr(text, "padbind \"pad:0300bbbb:1\" vPad1\n"),
               "the lines name each value");
    Test_Check(strstr(text, "pad:0300bbbb:1") < strstr(text, "pad:0300aaaa:0") &&
                   strstr(text, "pad:0300aaaa:0") < strstr(text, "pad:0300cccc:2"),
               "pads come oldest first");
    char tiny[16];
    Test_Check(IN_ControlsFormatCommands(&store, tiny, sizeof tiny) == 0 && IN_ControlsFormatCommands(&store, tiny, 0) == 0,
               "a buffer that is too small gives nothing");

    Com_Context common = {0};
    Test_Check(Com_ConfigControlsInit(&common) && common.commands.count == 3 && !Com_ConfigControlsInit(&common),
               "three commands register once");
    {
        N64cControlSettings defaults;
        char why[128];
        N64cControls_Defaults(&defaults);
        Test_Check(IN_ControlsSet(&defaults, why, sizeof why), "the live store starts from the factory values");
    }
    run(&common, text);
    N64cControlSettings back;
    IN_ControlsGet(&back);
    Test_Check(back.auto_assign == 0 && back.kbm_player == 2 && back.mouse.sensitivity == 123 && back.mouse.invert_y == 1 &&
                   back.keyboard.walk_speed == 70 && back.gamepad_default.look_sensitivity == 21 &&
                   !strcmp(back.kbm_keyboard, "v0Ab-_") && !strcmp(back.pad_template, "wTemplate") && !back.kbm_mouse[0],
               "the settings come back");
    Test_Check(back.pad_count == 3 && !strcmp(back.pads[0].id, "pad:0300bbbb:1") && !strcmp(back.pads[1].id, "pad:0300aaaa:0") &&
                   !strcmp(back.pads[2].id, "pad:0300cccc:2") && back.pads[0].player == 3 && back.pads[1].player == N64C_CTL_UNSET &&
                   back.pads[2].player == 1 && back.pads[0].settings.look_sensitivity == 5 && back.pads[1].settings.vibration == 0 &&
                   back.pads[2].settings.trigger_threshold == 77 && !strcmp(back.pads[0].bindings, "vPad1") &&
                   !back.pads[1].bindings[0] && back.pads[0].seen < back.pads[1].seen && back.pads[1].seen < back.pads[2].seen,
               "the pads come back in the order of their use");
    char again[8192];
    Test_Check(IN_ControlsFormatCommands(&back, again, sizeof again) == length && !strcmp(again, text),
               "the same text writes again");

    /* A line that does not check changes nothing and says why. */
    run(&common, "ctl mouse sensitivity 99999");
    Test_Check(strstr(last_line(&common), "ctl:"), "a value out of range is refused");
    run(&common, "ctl mouse nonesuch 1");
    Test_Check(strstr(last_line(&common), "no such control setting"), "no such setting");
    run(&common, "ctl dial sensitivity 1");
    Test_Check(strstr(last_line(&common), "no such control group"), "no such group");
    run(&common, "ctl assign kbm 9");
    Test_Check(strstr(last_line(&common), "ctl:"), "no player 9");
    run(&common, "ctl bindings keyboard \"not allowed!\"");
    Test_Check(strstr(last_line(&common), "not a binding text"), "a binding text keeps its alphabet");
    run(&common, "padbind \"pad:0300dddd:3\" vX");
    Test_Check(strstr(last_line(&common), "padcfg has not set"), "padbind names a stored pad");
    run(&common, "padcfg \"notapad\" 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1");
    Test_Check(strstr(last_line(&common), "padcfg:"), "a pad id has the pad: form");
    run(&common, "padcfg \"pad:0300eeee:4\" 1");
    Test_Check(strstr(last_line(&common), "usage: ctl"), "padcfg needs every setting");
    IN_ControlsGet(&back);
    Test_Check(back.mouse.sensitivity == 123 && back.pad_count == 3 && back.kbm_player == 2,
               "nothing of that changed the store");

    /* A pad id the command parser could not read back is left out of the text. */
    N64cControlSettings odd = sample();
    snprintf(odd.pads[1].id, sizeof odd.pads[1].id, "pad:semi;colon");
    Test_Check(IN_ControlsFormatCommands(&odd, text, sizeof text) > 0 && !strstr(text, "semi;colon") &&
                   strstr(text, "pad:0300bbbb:1") && strstr(text, "pad:0300cccc:2"),
               "an id that cannot round trip is not written, the others are");

    Com_ConfigControlsShutdown(&common);
    Test_Check(common.commands.count == 0, "shutdown removes the commands");
    Com_CommandBufferFree(&common.commands);
    puts("config controls ok");
    return 0;
}
