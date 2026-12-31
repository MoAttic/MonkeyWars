/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Styles the installer M with its floating glow for the Android installer's header asset, through
 * the same inst_icon_glow_rgba the desktop installers run. */
#include "packaging/native/inst_icon.h"
#include "shimmy/render.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_all(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t *bytes = NULL;
    long len = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        len = ftell(f);
    if (len > 0 && fseek(f, 0, SEEK_SET) == 0)
        bytes = malloc((size_t)len);
    if (bytes && fread(bytes, 1, (size_t)len, f) != (size_t)len) {
        free(bytes);
        bytes = NULL;
    }
    fclose(f);
    *size = bytes ? (size_t)len : 0;
    return bytes;
}

/* A positive decimal int with nothing after it, else 0. */
static int parse_size(const char *text) {
    char *end = NULL;
    errno = 0;
    long value = strtol(text, &end, 10);
    const bool unread = errno || end == text || *end;
    if (unread || value <= 0 || value > INT_MAX)
        return 0;
    return (int)value;
}

int main(int argc, char **argv) {
    const char *input = NULL, *output = NULL;
    int size = 0;
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--input"))
            input = argv[i + 1];
        else if (!strcmp(argv[i], "--output"))
            output = argv[i + 1];
        else if (!strcmp(argv[i], "--size"))
            size = parse_size(argv[i + 1]);
    }
    const bool named = input && output;
    if (!named || size <= 0 || argc != 7) {
        (void)fprintf(stderr, "usage: glow_icon --input M.png --output OUT.png --size N\n");
        return 2;
    }
    size_t len = 0;
    uint8_t *png = read_all(input, &len);
    uint8_t *rgba = NULL;
    int w = 0, h = 0;
    if (!png || !shimmy_png_decode(png, len, &rgba, &w, &h)) {
        (void)fprintf(stderr, "glow_icon: %s: not a readable PNG\n", input);
        free(png);
        return 1;
    }
    free(png);
    uint8_t *styled = inst_icon_glow_rgba(rgba, w, h, size);
    free(rgba);
    if (!styled || !inst_icon_write_png(output, styled, size, size, size * 4)) {
        (void)fprintf(stderr, "glow_icon: %s: could not style or write the icon\n", output);
        free(styled);
        return 1;
    }
    free(styled);
    return 0;
}
