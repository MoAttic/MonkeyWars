/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "TYPES.H"
#include "COMMON/SCREEN_SUBSTITUTION.H"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define M2CTX
#include "../../code/game/src/DATA/OVERLAYS/FOUR/RESOURCES/SKY_POSTSCALEDSCREENMESSAGE_DATA.c"

int main(void)
{
    ScreenMessageSubstitutionSource source;
    const char *message = g_SkyPostscaledscreenmessageEncodedBytes;
    memcpy(source, message, sizeof source);
    if (!ScreenMessage_UsesSubstitution((void *)(uintptr_t)0x3c757365u, &source) ||
        ScreenMessage_UsesSubstitution((void *)(uintptr_t)0x6573753cu, &source) ||
        ScreenMessage_UsesSubstitution(message, &source) ||
        memcmp(source, "<use", sizeof source) != 0 ||
        strcmp(message, "<use this to fade out cinema text>") != 0) {
        puts("FAIL US Rev 1 cinema substitution alias");
        return 1;
    }
#if UINTPTR_MAX > UINT32_MAX
    if (ScreenMessage_UsesSubstitution((void *)(uintptr_t)UINT64_C(0x13c757365), &source)) {
        puts("FAIL cinema substitution comparison truncated a pointer");
        return 1;
    }
#endif
    puts("ok US Rev 1 cinema substitution alias");
    return 0;
}
