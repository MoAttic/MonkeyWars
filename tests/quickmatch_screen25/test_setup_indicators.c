/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A multiplayer transition without its setup scene must report the missing owner. */
#include <stdio.h>
#include <string.h>

#include "TYPES.H"

extern void ScenarioSetup_ResetSelectionIndicators(void);

#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_setupScreen;
void *n64c_guest_pointer(u32 word)
{
    (void)word;
    return NULL;
}
u32 n64c_guest_word(const void *host)
{
    (void)host;
    return 0u;
}
#else
void *g_setupScreen;
#endif

static int stops;
long long n64c_boot_missing(const char *symbol)
{
    if (!strcmp(symbol, "selection indicators require scenario setup")) ++stops;
    return 0;
}

static int flags_set;
void Widget_SetWidgetFlag08(void *widget, s32 value)
{
    (void)widget; (void)value;
    ++flags_set;
}

int main(void)
{
    ScenarioSetup_ResetSelectionIndicators();
    if (flags_set || stops != 1) {
        fputs("expected a named stop before touching indicators\n", stderr);
        return 1;
    }
    puts("missing setup reported");
    return 0;
}
