/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/menu.h"

/* Keep the host and guest SDK declarations in separate translation units. */
void Test_ConfigureBootOptions(int enable_skip)
{
    MwuiOptions options;
    const PresentationCaps caps = {0};
    options_default(&options);
    if (enable_skip) options.skip_intro = 1;
    menu_configure(&options, 0, &caps);
}

/* The game frame puts the player's saved game settings back once (code/ui/native_options_game.c). The boot input test
 * runs the frame without the options pages, so there is nothing to put back. */
void NativeOptions_BootGameSettings(void) {}

void Test_OpenTitlePrompt(void)
{
    enum { TITLE_SCREEN = 24 };
    menu_context_with_owner(MENU_MAIN, 1, TITLE_SCREEN, 2);
}
