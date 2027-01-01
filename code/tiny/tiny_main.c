/* SPDX-License-Identifier: GPL-3.0-or-later */
/* motech:cartridge-boundary this program names the size of its picture */
/* The Tiny benchmark.
 * usage: monkeywars_tiny_bench [--frames N] [--warm N] [--width N] [--height N] [--picture FILE]
 * It prints what it measured. --picture writes the last picture as a PPM file. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tiny/tiny_bench.h"

/** The options of the program. */
typedef struct Options {
    TinyRun run;
    const char *picture;
} Options;

/** Reads a whole number from 0 to a million. */
static bool read_number(const char *text, uint32_t *out) {
    if (text[0] < '0' || text[0] > '9')
        return false;
    char *end = nullptr;
    errno = 0;
    const unsigned long value = strtoul(text, &end, 10);
    if (errno != 0 || *end != '\0' || value > 1000000u)
        return false;
    *out = (uint32_t)value;
    return true;
}

/** Reads one option. False for a name or a number that is none. */
static bool read_option(Options *options, const char *name, const char *text) {
    if (strcmp(name, "--picture") == 0) {
        options->picture = text;
        return true;
    }
    const struct {
        const char *name;
        uint32_t *value;
    } numbers[] = {{"--frames", &options->run.frames},
                   {"--warm", &options->run.warm},
                   {"--width", &options->run.width},
                   {"--height", &options->run.height}};
    for (size_t i = 0; i < sizeof numbers / sizeof numbers[0]; i++)
        if (strcmp(name, numbers[i].name) == 0)
            return read_number(text, numbers[i].value);
    return false;
}

/** Writes a picture as a PPM file to the path that self names. */
static bool write_picture(void *self, const uint32_t *pixels, uint32_t width, uint32_t height) {
    FILE *file = fopen((const char *)self, "wb");
    if (file == nullptr)
        return false;
    bool written = fprintf(file, "P6\n%u %u\n255\n", width, height) > 0;
    for (size_t i = 0; written && i < (size_t)width * height; i++) {
        const uint8_t rgb[3] = {(uint8_t)pixels[i], (uint8_t)(pixels[i] >> 8u),
                                (uint8_t)(pixels[i] >> 16u)};
        written = fwrite(rgb, sizeof rgb, 1, file) == 1;
    }
    return fclose(file) == 0 && written;
}

int main(int argc, char **argv) {
    Options options = {.run = {.frames = 720, .warm = 60, .width = 1920, .height = 1080}};
    bool read = argc % 2 == 1;
    for (int i = 1; read && i < argc; i += 2)
        read = read_option(&options, argv[i], argv[i + 1]);
    if (!read) {
        (void)fprintf(
            stderr, "usage: monkeywars_tiny_bench [--frames N] [--warm N] [--width N] [--height N] "
                    "[--picture FILE]\n");
        return 2;
    }
    char path[4096] = "";
    if (options.picture != nullptr) {
        if (strlen(options.picture) >= sizeof path)
            return EXIT_FAILURE;
        memcpy(path, options.picture, strlen(options.picture) + 1u);
    }
    const TinyHost host = Tiny_HostReal();
    const TinySink sink = {write_picture, path};
    TinyResult result;
    if (!Tiny_Bench(&options.run, &host, options.picture != nullptr ? &sink : nullptr, &result)) {
        (void)fprintf(stderr, "monkeywars_tiny_bench: the run failed\n");
        return EXIT_FAILURE;
    }
    return Tiny_Report(stdout, &options.run, &result) ? EXIT_SUCCESS : EXIT_FAILURE;
}
