/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Validate the streaming host's declaration in a Linux package. */
#include "native_json.h"
#include <stdio.h>
#include <string.h>

static bool equal(NativeJson *value, const char *want) {
    size_t n;
    const char *text = NativeJson_GetString(value, &n);
    return text && n == strlen(want) && !memcmp(text, want, n);
}

static bool valid_summary(NativeJson *value) {
    size_t n, chars = 0;
    const char *s = NativeJson_GetString(value, &n);
    if (!s) return false;
    for (size_t i = 0; i < n; ++i)
        if (((unsigned char)s[i] & 0xc0) != 0x80) ++chars;
    return chars > 0 && chars <= 400;
}

int main(void) {
    static char text[NATIVE_JSON_MAX_DOCUMENT_BYTES + 1];
    size_t n = fread(text, 1, sizeof text, stdin);
    if (ferror(stdin) || n == sizeof text) return 2;
    NativeJson *app = NativeJson_Parse(text, n);
    NativeJson *command = NativeJson_Member(app, "Command");
    NativeJson *art = NativeJson_Member(app, "Art");
    NativeJson *pads = NativeJson_Member(app, "HostGamepads");
    bool ok = equal(NativeJson_Member(app, "Name"), "MonkeyWars") &&
              equal(NativeJson_Member(app, "Kind"), "Program") &&
              equal(NativeJson_Member(app, "Instances"), "Shared") &&
              NativeJson_Type(command) == NATIVE_JSON_ARRAY && NativeJson_Size(command) == 1 &&
              equal(NativeJson_At(command, 0), "/usr/lib/games/monkeywars/launch") &&
              NativeJson_IsBool(pads) && NativeJson_GetBool(pads) &&
              !NativeJson_Member(app, "Owner") && valid_summary(NativeJson_Member(app, "Summary")) &&
              NativeJson_Size(art) == 1 &&
              equal(NativeJson_Member(art, "Portrait"), "/usr/share/pixmaps/monkeywars-cover.png");
    NativeJson_Free(app);
    if (!ok) fputs("Invalid MonkeyWars streaming declaration\n", stderr);
    return !ok;
}
