/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Validate the screencast host's declaration in a Linux package. */
#include "../../code/qcommon/com_json.h"
#include <stdio.h>
#include <string.h>

static bool equal(Com_Json *value, const char *want) {
    size_t n;
    const char *text = Com_JsonGetString(value, &n);
    return text && n == strlen(want) && !memcmp(text, want, n);
}

static bool valid_summary(Com_Json *value) {
    size_t n, chars = 0;
    const char *s = Com_JsonGetString(value, &n);
    if (!s) return false;
    for (size_t i = 0; i < n; ++i)
        if (((unsigned)(unsigned char)s[i] & 0xc0U) != 0x80U) ++chars;
    return chars > 0 && chars <= 400;
}

int main(void) {
    static char text[COM_JSON_MAX_DOCUMENT_BYTES + 1];
    size_t n = fread(text, 1, sizeof text, stdin);
    if (ferror(stdin) || n == sizeof text) return 2;
    Com_Json *app = Com_JsonParse(text, n);
    Com_Json *command = Com_JsonMember(app, "Command");
    Com_Json *art = Com_JsonMember(app, "Art");
    Com_Json *pads = Com_JsonMember(app, "HostGamepads");
    bool ok = equal(Com_JsonMember(app, "Name"), "MonkeyWars") &&
              equal(Com_JsonMember(app, "Kind"), "Program") &&
              equal(Com_JsonMember(app, "Instances"), "Shared") &&
              Com_JsonType(command) == COM_JSON_ARRAY && Com_JsonSize(command) == 1 &&
              equal(Com_JsonAt(command, 0), "/usr/lib/games/monkeywars/launch") &&
              Com_JsonIsBool(pads) && Com_JsonGetBool(pads) &&
              !Com_JsonMember(app, "Owner") && valid_summary(Com_JsonMember(app, "Summary")) &&
              Com_JsonSize(art) == 1 &&
              equal(Com_JsonMember(art, "Portrait"), "/usr/share/pixmaps/monkeywars-cover.png");
    Com_JsonFree(app);
    if (!ok) (void)fputs("Invalid MonkeyWars screencast declaration\n", stderr);
    return !ok;
}
