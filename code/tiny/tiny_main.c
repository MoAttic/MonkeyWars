/* SPDX-License-Identifier: GPL-3.0-or-later */
/* motech:cartridge-boundary this program names the size of its picture */
/* The Tiny benchmark.
 * usage: monkeywars_tiny_bench [--frames N] [--warm N] [--width N] [--height N] [--threads N]
 *            [--filter linear|nearest] [--fog off|original|enhanced] [--light on|off]
 *            [--stages on|off] [--picture FILE]
 * It prints what it measured. It draws on every core it may run on, unless --threads names a
 * number. --light adds lights, shadows, baked walls and normal maps.
 * --stages prints the processor time of each step. --picture writes the last picture as a PPM file.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "soft/soft_pool.h"
#include "tiny/tiny_bench.h"
#include "tiny_host.h"

/* The processor time of an average frame that is 60 pictures in a second inside a quarter of a core,
 * the goal at 1920 by 1080 on the Tiny target. */
static constexpr double CPU_BUDGET_MS = 4.2;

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

/** A word of an option and what it stands for. */
typedef struct Word {
    const char *option, *word;
    int value;
} Word;

/** Finds the word that an option is given. Returns nullptr for one that it does not take. */
static const Word *find_word(const char *option, const char *word) {
    static const Word words[] = {{"--filter", "linear", R_TEXFILTER_HARDWARE},
                                 {"--filter", "nearest", R_TEXFILTER_POINT},
                                 {"--fog", "off", R_FOG_LEVEL_OFF},
                                 {"--fog", "original", R_FOG_LEVEL_LINEAR},
                                 {"--fog", "enhanced", R_FOG_LEVEL_ENHANCED},
                                 {"--light", "off", false},
                                 {"--light", "on", true},
                                 {"--stages", "off", false},
                                 {"--stages", "on", true}};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
        if (strcmp(option, words[i].option) == 0 && strcmp(word, words[i].word) == 0)
            return &words[i];
    return nullptr;
}

/** Reads an option that takes one of a few words. */
static bool read_word(TinyRun *run, const char *name, const char *text) {
    const Word *word = find_word(name, text);
    if (word == nullptr)
        return false;
    if (strcmp(name, "--filter") == 0)
        run->scene.texture_filter = (uint32_t)word->value;
    else if (strcmp(name, "--fog") == 0)
        run->scene.fog_level = word->value;
    else if (strcmp(name, "--light") == 0)
        run->scene.lit = word->value != 0;
    else
        run->stages = word->value != 0;
    return true;
}

/** Reads one option. False for a name or a value that is none. */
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
                   {"--height", &options->run.height},
                   {"--threads", &options->run.threads}};
    for (size_t i = 0; i < sizeof numbers / sizeof numbers[0]; i++)
        if (strcmp(name, numbers[i].name) == 0)
            return read_number(text, numbers[i].value);
    return read_word(&options->run, name, text);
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
    Options options = {.run = {.frames = 720,
                               .warm = 60,
                               .width = 1920,
                               .height = 1080,
                               .threads = Soft_PoolCores(),
                               .scene = {.texture_filter = R_TEXFILTER_HARDWARE,
                                         .fog_level = R_FOG_LEVEL_LINEAR},
                               .cpu_budget_ms = CPU_BUDGET_MS}};
    bool read = argc % 2 == 1;
    for (int i = 1; read && i < argc; i += 2)
        read = read_option(&options, argv[i], argv[i + 1]);
    if (!read) {
        (void)fprintf(
            stderr, "usage: monkeywars_tiny_bench [--frames N] [--warm N] [--width N] [--height N] "
                    "[--threads N] [--filter linear|nearest] [--fog off|original|enhanced] "
                    "[--light on|off] [--stages on|off] [--picture FILE]\n");
        return 2;
    }
    char path[4096] = "";
    if (options.picture != nullptr) {
        if (strlen(options.picture) >= sizeof path)
            return EXIT_FAILURE;
        memcpy(path, options.picture, strlen(options.picture) + 1u);
    }
    const MoTechTinyHost host = motech_tiny_host_real();
    const MoTechTinySink sink = {write_picture, path};
    MoTechTinyResult result;
    if (!Tiny_Bench(&options.run, &host, options.picture != nullptr ? &sink : nullptr, &result)) {
        (void)fprintf(stderr, "monkeywars_tiny_bench: the run failed\n");
        return EXIT_FAILURE;
    }
    return Tiny_Report(stdout, &options.run, &result) ? EXIT_SUCCESS : EXIT_FAILURE;
}
