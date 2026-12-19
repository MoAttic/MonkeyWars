/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host overlay text the game draws in its own list (render/native_overlay_text.h): set, read, replace and clear,
 * a text of any length, and the switch that says the game draws it. */
#include "render/native_overlay_text.h"
#include "render/native_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    char buf[64];
    int selected = 7, scale = 7;
    check(n64c_native_overlay_text_get(buf, sizeof buf, &selected, &scale) == 0 && buf[0] == '\0',
          "no overlay reads as empty");
    n64c_native_overlay_text_set("OPTIONS\nVIDEO\nAUDIO", 1, 3);
    check(n64c_native_overlay_text_get(NULL, 0, NULL, NULL) == strlen("OPTIONS\nVIDEO\nAUDIO"),
          "a cap of 0 asks the length alone");
    check(n64c_native_overlay_text_get(buf, sizeof buf, &selected, &scale) == 18 && !strcmp(buf, "OPTIONS\nVIDEO\nAUDIO") &&
              selected == 1 && scale == 3,
          "the text, the selected line and the scale are read back");
    char small[8];
    check(n64c_native_overlay_text_get(small, sizeof small, NULL, NULL) == 18 && !strcmp(small, "OPTIONS"),
          "a short buffer takes the start and still names the full length");
    n64c_native_overlay_text_set("ONE LINE", -1, 0);
    check(n64c_native_overlay_text_get(buf, sizeof buf, &selected, &scale) == 8 && !strcmp(buf, "ONE LINE") &&
              selected == -1 && scale == 1,
          "a new text replaces the old one and a scale below 1 is 1");
    /* A text far past any fixed buffer. */
    const size_t big = 300000;
    char *text = malloc(big + 1);
    if (!text)
        return EXIT_FAILURE;
    memset(text, 'A', big);
    text[big] = '\0';
    n64c_native_overlay_text_set(text, 0, 2);
    char *back = malloc(big + 1);
    if (!back)
        return EXIT_FAILURE;
    check(n64c_native_overlay_text_get(back, big + 1, NULL, NULL) == big && !memcmp(back, text, big + 1),
          "a text of any length is held whole");
    free(text);
    free(back);
    n64c_native_overlay_text_set("", -1, 2);
    check(n64c_native_overlay_text_get(buf, sizeof buf, NULL, NULL) == 0, "an empty text takes the overlay away");
    n64c_native_overlay_text_set("SHOWN", 0, 2);
    n64c_native_overlay_text_set(NULL, 0, 2);
    check(n64c_native_overlay_text_get(buf, sizeof buf, NULL, NULL) == 0, "a null text takes the overlay away");
    n64c_native_ui_set_enabled(false);
    check(!n64c_native_overlay_text_wanted(), "the game draws no overlay with the native switch off");
    n64c_native_ui_set_enabled(true);
    check(n64c_native_overlay_text_wanted(), "and draws it with the switch on");
    n64c_native_ui_set_enabled(false);
    if (failures) {
        fprintf(stderr, "native_overlay_text: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native_overlay_text: set, read, replace and clear hold for any length");
    return EXIT_SUCCESS;
}
