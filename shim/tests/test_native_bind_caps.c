/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Game Bindings cells' steel caps: bound by widget, read back by the game's text widget, unbound one at a time or all
 * at once, and a full table refuses a new widget without disturbing the bound ones. */
#include "render/native_bind_caps.h"
#include "test_check.h"
#include <string.h>

enum { CELLS = 200 };
static char widgets[CELLS];

static N64cSteelCap cap_named(const char *code)
{
    N64cSteelCap cap;
    memset(&cap, 0, sizeof cap);
    strncpy(cap.code, code, sizeof cap.code - 1);
    return cap;
}

int main(void)
{
    N64cSteelCap got;
    const N64cSteelCap first = cap_named("A");
    n64c_native_ui_bind_cap_clear();
    Test_Check(!n64c_native_ui_bind_cap_get(&widgets[0], &got), "an unbound widget has no cap");

    n64c_native_ui_bind_cap_set(&widgets[0], &first);
    Test_Check(n64c_native_ui_bind_cap_get(&widgets[0], &got) && !strcmp(got.code, "A"), "a bound widget reads its cap");
    const N64cSteelCap second = cap_named("B");
    n64c_native_ui_bind_cap_set(&widgets[0], &second);
    Test_Check(n64c_native_ui_bind_cap_get(&widgets[0], &got) && !strcmp(got.code, "B"), "binding again replaces the cap");

    n64c_native_ui_bind_cap_set(&widgets[0], NULL);
    Test_Check(!n64c_native_ui_bind_cap_get(&widgets[0], &got), "a null cap unbinds the widget");

    for (int i = 0; i < CELLS; ++i) {
        const N64cSteelCap cap = cap_named("X");
        n64c_native_ui_bind_cap_set(&widgets[i], &cap);
    }
    int bound = 0;
    for (int i = 0; i < CELLS; ++i)
        bound += n64c_native_ui_bind_cap_get(&widgets[i], &got);
    Test_Check(bound == 128 && n64c_native_ui_bind_cap_get(&widgets[0], &got),
               "a full table keeps its 128 widgets and refuses the rest");

    n64c_native_ui_bind_cap_clear();
    Test_Check(!n64c_native_ui_bind_cap_get(&widgets[0], &got), "clear unbinds every widget");
    return 0;
}
