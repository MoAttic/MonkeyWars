/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Game Bindings cells' steel caps: bound by widget, read back by the game's text widget, unbound one at a time or all
 * at once, and a full table refuses a new widget without disturbing the bound ones. */
#include "ui/ui_bind_caps.h"
#include "tests/test_check.h"
#include <string.h>

enum { CELLS = 200 };
static char widgets[CELLS];

static SteelCap cap_named(const char *code)
{
    SteelCap cap;
    memset(&cap, 0, sizeof cap);
    strncpy(cap.code, code, sizeof cap.code - 1);
    return cap;
}

int main(void)
{
    SteelCap got;
    const SteelCap first = cap_named("A");
    UI_BindCapClear();
    Test_Check(!UI_BindCapGet(&widgets[0], &got), "an unbound widget has no cap");

    UI_BindCapSet(&widgets[0], &first);
    Test_Check(UI_BindCapGet(&widgets[0], &got) && !strcmp(got.code, "A"), "a bound widget reads its cap");
    const SteelCap second = cap_named("B");
    UI_BindCapSet(&widgets[0], &second);
    Test_Check(UI_BindCapGet(&widgets[0], &got) && !strcmp(got.code, "B"), "binding again replaces the cap");

    UI_BindCapSet(&widgets[0], NULL);
    Test_Check(!UI_BindCapGet(&widgets[0], &got), "a null cap unbinds the widget");

    for (int i = 0; i < CELLS; ++i) {
        const SteelCap cap = cap_named("X");
        UI_BindCapSet(&widgets[i], &cap);
    }
    int bound = 0;
    for (int i = 0; i < CELLS; ++i)
        bound += UI_BindCapGet(&widgets[i], &got);
    Test_Check(bound == 128 && UI_BindCapGet(&widgets[0], &got),
               "a full table keeps its 128 widgets and refuses the rest");

    UI_BindCapClear();
    Test_Check(!UI_BindCapGet(&widgets[0], &got), "clear unbinds every widget");
    return 0;
}
