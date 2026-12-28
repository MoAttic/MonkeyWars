/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Enabling and disabling every Controller Pak writes the ports from the last pad down to 0. This
 * reads CONTROL.c and runs nothing of it. */
#include "qcommon/com_format.h"
#include "test_check.h"

#include <ctype.h>
#include <string.h>

enum { SOURCE_BYTES = 4 * 1024 * 1024, NAME_BYTES = 64, LINE_BYTES = 512 };

/** Reads the whole file with every run of white space made one space. */
static char *squeezed(const char *path) {
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "CONTROL.c opens");
    char *text = malloc(SOURCE_BYTES);
    Test_Check(text != nullptr, "the source buffer is there");
    size_t length = 0;
    bool space = false;
    for (int c = fgetc(file); c != EOF; c = fgetc(file)) {
        const bool white = c == ' ' || c == '\t' || c == '\r' || c == '\n';
        Test_Check(length + 1 < SOURCE_BYTES, "CONTROL.c fits the buffer");
        if (!white || !space)
            text[length++] = white ? ' ' : (char)c;
        space = white;
    }
    text[length] = '\0';
    Test_Check(!ferror(file) && fclose(file) == 0, "CONTROL.c reads");
    return text;
}

/** Past the text when at starts with it, else nullptr. */
static const char *take(const char *at, const char *text) {
    return at != nullptr && strncmp(at, text, strlen(text)) == 0 ? at + strlen(text) : nullptr;
}

static const char *take_space(const char *at) {
    return at != nullptr && *at == ' ' ? at + 1 : at;
}

static bool writes_in_order(const char *source, const char *action, const char *value) {
    char head[LINE_BYTES];
    Test_Check(Com_Format(head, sizeof head, "void Control_%sAllControllerPaks(void)", action),
               "the text fits its buffer");
    for (const char *found = strstr(source, head); found != nullptr;
         found = strstr(found + 1, head)) {
        const char *at = take_space(found + strlen(head));
        at = take(take_space(take(at, "{")), "s32 ");
        if (at == nullptr)
            continue;
        char i[NAME_BYTES];
        size_t length = 0;
        while (length + 1 < sizeof i && (isalnum((unsigned char)at[length]) || at[length] == '_')) {
            i[length] = at[length];
            length++;
        }
        i[length] = '\0';
        if (length == 0 || isdigit((unsigned char)i[0]) || at[length] != ';')
            continue;
        char loop[LINE_BYTES];
        Test_Check(Com_Format(loop, sizeof loop,
                              " for (%s = IN_PLAYERS - 1; %s >= 0; --%s)"
                              " { g_controllerPakEnabledBytes[%s] = %s; } }",
                              i, i, i, i, value),
                   "the text fits its buffer");
        if (take(at + length + 1, loop) != nullptr)
            return true;
    }
    return false;
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "the path of CONTROL.c is given");
    char *source = squeezed(argv[1]);
    Test_Check(writes_in_order(source, "Enable", "1"),
               "Enable writes 1 to every port from the last pad down to 0");
    Test_Check(writes_in_order(source, "Disable", "0"),
               "Disable writes 0 to every port from the last pad down to 0");
    free(source);
    return EXIT_SUCCESS;
}
