/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/RECORDRECATCV1.H"
#include "MENU/OPTIONEDITSTATE.H"

#include "../../code/game/src/MENU/PAK/SNAPSHOT/G_PAKFORMATDOTTEDTRIPLE.c"
#include "../../code/game/src/MENU/ITEMS/ITEMS/G_PAKFORMATSPACEDINT2.c"

/* Use the native formatter bound to Libc_FormatString by the seat. */
extern s32 n64c_sprintf(char *buffer, const char *format, ...);

_Static_assert(sizeof g_pakFormatDottedTriple == 14, "dotted format extent");
_Static_assert(sizeof g_pakFormatSpacedInt2 == 6, "spaced format extent");

int main(void)
{
    char output[32];

    if (__builtin_memcmp(g_pakFormatDottedTriple, "%3d.%02d.%02d", sizeof g_pakFormatDottedTriple) ||
            n64c_sprintf(output, g_pakFormatDottedTriple, 3, 4, 5) != 9 ||
            __builtin_strcmp(output, "  3.04.05")) {
        __builtin_puts("FAIL dotted Pak preview format");
        return 1;
    }
    if (__builtin_memcmp(g_pakFormatSpacedInt2, "  %2d", sizeof g_pakFormatSpacedInt2) ||
            n64c_sprintf(output, g_pakFormatSpacedInt2, 7) != 4 ||
            __builtin_strcmp(output, "   7")) {
        __builtin_puts("FAIL spaced Pak volume format");
        return 1;
    }
    __builtin_puts("ok Pak format bytes and native formatter output");
    return 0;
}
