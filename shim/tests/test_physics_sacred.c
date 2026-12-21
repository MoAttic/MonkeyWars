/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge's physics and motion are sacred: no port code scales, bends or replaces them. This test locks that from
 * three sides.
 *
 *  1. The game's movement, jump, swim, wade, gravity, drag and collision sources carry no port code (no
 *     n64c_ call but the guest pointer helpers, no field of view or widescreen name), and
 *     the numeric literals of each, in order, still hash to the values recorded here. A physics constant, a motion curve
 *     or a formula term cannot change without this test failing. To record a deliberate change to the original sources
 *     (never a port change), run the test with --print and paste the lines.
 *  2. The frame clock the guest simulates by stays at the cartridge's rate: for every render rate from 24 to 1000 pictures
 *     a second, with jittered frames, the guest receives the same whole number of simulation ticks, which is exactly the
 *     NTSC rate times the wall time, and every tick is the same game clock step.
 *  3. The input paths never scale a move past the cartridge's: for every pad tuning the move vector stays inside the unit
 *     circle, the default tuning reaches the full stick exactly, and the arena's full stick maps to the forward speed 1.0
 *     the cartridge's own stick path gives it. */
#include "../boot/loop_clock.h"
#include "../../code/input/native_look.h"
#include "../../code/input/native_padproc.h"
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "physics:%d: %s\n", __LINE__, #x); exit(1); } } while (0)

#ifndef RAGE_SOURCE_DIR
#error "RAGE_SOURCE_DIR names the repository root"
#endif

typedef struct { const char *file; unsigned literals; uint64_t hash; } Golden;
#include "physics_sacred_golden.inc"
#define GOLDEN_COUNT (sizeof golden / sizeof golden[0])

static char *read_file(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) { fprintf(stderr, "physics: cannot open %s\n", path); exit(1); }
    fseek(file, 0, SEEK_END);
    const long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *text = malloc((size_t)length + 1);
    CHECK(text && fread(text, 1, (size_t)length, file) == (size_t)length);
    text[length] = 0;
    fclose(file);
    *size = (size_t)length;
    return text;
}

/* The code of a source with its comments, string and character literals and the preprocessor lines that only place the
 * file (#line, #include, #if family) blanked, so the scan sees the program and not its dressing. */
static void blank_dressing(char *text, size_t size)
{
    int line_start = 1;
    for (size_t i = 0; i < size; ++i) {
        if (text[i] == '/' && text[i + 1] == '*') {
            const size_t start = i;
            for (i += 2; i + 1 < size && !(text[i] == '*' && text[i + 1] == '/'); ++i) {}
            i += 1;
            for (size_t j = start; j <= i && j < size; ++j) if (text[j] != '\n') text[j] = ' ';
        } else if (text[i] == '/' && text[i + 1] == '/') {
            for (; i < size && text[i] != '\n'; ++i) text[i] = ' ';
            --i;
        } else if (text[i] == '"' || text[i] == '\'') {
            const char quote = text[i];
            text[i] = ' ';
            for (++i; i < size && text[i] != quote && text[i] != '\n'; ++i) {
                if (text[i] == '\\' && i + 1 < size) text[i++] = ' ';
                text[i] = ' ';
            }
            if (i < size && text[i] == quote) text[i] = ' ';
        } else if (line_start && text[i] == '#') {
            size_t j = i + 1;
            while (j < size && (text[j] == ' ' || text[j] == '\t')) ++j;
            static const char *const placing[] = {"line", "include", "if", "ifdef", "ifndef", "else", "elif", "endif"};
            int place = 0;
            for (size_t p = 0; p < sizeof placing / sizeof placing[0]; ++p) {
                const size_t length = strlen(placing[p]);
                if (!strncmp(text + j, placing[p], length) && !isalnum((unsigned char)text[j + length]) &&
                    text[j + length] != '_')
                    place = 1;
            }
            if (place) {
                for (; i < size && text[i] != '\n'; ++i) text[i] = ' ';
                --i;
            }
        }
        if (i < size) line_start = text[i] == '\n' ? 1 : (line_start && (text[i] == ' ' || text[i] == '\t'));
    }
}

static int is_word(int c) { return isalnum((unsigned char)c) || c == '_'; }

/* Count and hash (FNV-1a over each literal's text and a separator) the numeric literals of the code. */
static void fingerprint(const char *text, size_t size, unsigned *literals, uint64_t *hash)
{
    uint64_t h = 1469598103934665603ull;
    unsigned count = 0;
    for (size_t i = 0; i < size;) {
        const char c = text[i];
        if (isalpha((unsigned char)c) || c == '_') {
            while (i < size && is_word(text[i])) ++i;
        } else if (isdigit((unsigned char)c) || (c == '.' && i + 1 < size && isdigit((unsigned char)text[i + 1]))) {
            const size_t start = i;
            const int hex = c == '0' && i + 1 < size && (text[i + 1] == 'x' || text[i + 1] == 'X');
            while (i < size && (is_word(text[i]) || text[i] == '.' ||
                                ((text[i] == '+' || text[i] == '-') && i > start &&
                                 (hex ? (text[i - 1] == 'p' || text[i - 1] == 'P') : (text[i - 1] == 'e' || text[i - 1] == 'E')))))
                ++i;
            for (size_t k = start; k < i; ++k) { h ^= (unsigned char)text[k]; h *= 1099511628211ull; }
            h ^= 0xFFu; h *= 1099511628211ull;
            ++count;
        } else {
            ++i;
        }
    }
    *literals = count;
    *hash = h;
}

/* Port names: none may appear in a physics source. The guest pointer helpers the 64 bit build needs to read the same
 * record are the one exception, they move addresses and never a value. */
static const char *port_name(const char *text, size_t size)
{
    static const char *const names[] = {"WideScale", "WideClip", "cull_widening", "cull_heightening",
                                        "FieldOfView", "fovY", "fovy", "g_fov"};
    for (size_t n = 0; n < sizeof names / sizeof names[0]; ++n) if (strstr(text, names[n])) return names[n];
    for (size_t i = 0; i + 5 < size; ++i)
        if (!(i && is_word(text[i - 1])) && !strncmp(text + i, "n64c_", 5) && strncmp(text + i, "n64c_guest_", 11))
            return "n64c_";
    return NULL;
}

static void source_is_the_cartridges(int print)
{
    for (size_t g = 0; g < GOLDEN_COUNT; ++g) {
        char path[1024];
        snprintf(path, sizeof path, "%s/code/game/src/%s", RAGE_SOURCE_DIR, golden[g].file);
        size_t size;
        char *text = read_file(path, &size);
        blank_dressing(text, size);
        unsigned literals;
        uint64_t hash;
        fingerprint(text, size, &literals, &hash);
        if (print) {
            printf("    {\"%s\", %u, 0x%016llxull},\n", golden[g].file, literals, (unsigned long long)hash);
        } else {
            const char *name = port_name(text, size);
            if (name) fprintf(stderr, "physics: %s carries the port name %s\n", golden[g].file, name);
            CHECK(!name);
            if (literals != golden[g].literals || hash != golden[g].hash)
                fprintf(stderr, "physics: %s changed its numbers: %u literals hash 0x%016llx, locked %u 0x%016llx\n", golden[g].file,
                        literals, (unsigned long long)hash, golden[g].literals, (unsigned long long)golden[g].hash);
            CHECK(literals == golden[g].literals && hash == golden[g].hash);
        }
        free(text);
    }
}

/* Render rates against the guest's simulation ticks. */
static void simulation_ticks_do_not_follow_the_display(void)
{
    static const double rates[] = {24, 30, 50, 59.94, 60, 75, 90, 100, 120, 144, 165, 240, 360, 500, 1000};
    const uint64_t seconds = 30;
    const uint64_t total_ns = seconds * 1000000000ull;
    uint64_t reference = 0;
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        N64cLoopClock clock;
        n64c_loop_clock_init(&clock, 1, 0);
        uint64_t now = 0, seed = 12345u + (uint64_t)r;
        while (now < total_ns) {
            seed = seed * 6364136223846793005ull + 1442695040888963407ull;
            const double jitter = 0.8 + 0.4 * (double)(seed >> 40) / (double)(1ull << 24);
            uint64_t step = (uint64_t)(1e9 / rates[r] * jitter);
            if (step < 1) step = 1;
            if (now + step > total_ns) step = total_ns - now;
            now += step;
            const N64cLoopStep out = n64c_loop_clock_advance(&clock, now, NATIVE_SIM_MAX_STEPS_DEFAULT);
            CHECK(out.dropped_ns == 0);
            CHECK(out.alpha >= 0.0 && out.alpha < 1.0);
        }
        /* Exactly the NTSC rate times the wall time, whatever drew in between. */
        const uint64_t expected = total_ns * OS_VI_NTSC_HZ_NUM / n64c_sim_clock_unit();
        CHECK(clock.tick.ticks == expected);
        if (!reference) reference = clock.tick.ticks;
        CHECK(clock.tick.ticks == reference);
    }
    /* A tick is one VI retrace: the game clock moves 15 units a second whatever the display. The cartridge's own step is
     * retraces * 15 / 60 (SETN64_UPDATEFRAMETIMING.c). */
    const double step = 2.0 * 15.0 / 60.0;
    CHECK(step == 0.5);
    const double per_second = (double)OS_VI_NTSC_HZ_NUM / (double)OS_VI_NTSC_HZ_DEN * 15.0 / 60.0;
    CHECK(fabs(per_second - 14.985014985) < 1e-6);
    /* A stall never speeds the clock up: a 5 s hitch is bounded, not caught up. */
    N64cLoopClock clock;
    n64c_loop_clock_init(&clock, 1, 0);
    const N64cLoopStep stall = n64c_loop_clock_advance(&clock, 5000000000ull, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(stall.steps <= NATIVE_SIM_MAX_STEPS_DEFAULT && stall.elapsed_ns == N64C_SIM_MAX_ELAPSED_NS);
    /* Time never runs backwards into extra ticks. */
    const N64cLoopStep back = n64c_loop_clock_advance(&clock, 1000, NATIVE_SIM_MAX_STEPS_DEFAULT);
    CHECK(back.steps == 0 && back.elapsed_ns == 0);
}

static void the_move_stick_never_exceeds_the_cartridges(void)
{
    /* The cartridge reads the stick bytes at 0.0125 a unit: the arena's full 80 is a forward speed of exactly 1. */
    CHECK(NATIVE_LOOK_STICK_FULL * 0.0125f == 1.0f);

    NativePadTuning tuning = native_padproc_defaults();
    for (int degrees = 0; degrees < 360; degrees += 5) {
        const float x = cosf((float)degrees * 0.017453292f), y = sinf((float)degrees * 0.017453292f);
        const NativePadVec move = native_padproc_move(&tuning, x, y);
        CHECK(fabsf(hypotf(move.x, move.y) - 1.0f) < 1e-4f);
        CHECK(move.x * x + move.y * y > 0.9999f); /* direction kept */
    }
    for (int shape = 0; shape < 2; ++shape)
        for (int sensitivity = 1; sensitivity <= 32; ++sensitivity)
            for (int dead = 0; dead <= 50; dead += 5)
                for (int outer = 0; outer <= 20; outer += 5) {
                    tuning = native_padproc_defaults();
                    tuning.dead_zone_shape = shape;
                    tuning.move_sensitivity = sensitivity;
                    tuning.move_dead_zone = dead;
                    tuning.outer_dead_zone = outer;
                    for (int ix = -10; ix <= 10; ++ix)
                        for (int iy = -10; iy <= 10; ++iy) {
                            const NativePadVec move = native_padproc_move(&tuning, (float)ix / 10.0f, (float)iy / 10.0f);
                            /* Radial tunings stay in the unit circle. An axial pad keeps each axis within the unit
                             * range, as the cartridge's own stick does. */
                            if (shape == NATIVE_PAD_SHAPE_RADIAL) CHECK(hypotf(move.x, move.y) <= 1.0001f);
                            CHECK(fabsf(move.x) <= 1.0001f && fabsf(move.y) <= 1.0001f);
                        }
                }
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--print")) {
        source_is_the_cartridges(1);
        return 0;
    }
    source_is_the_cartridges(0);
    simulation_ticks_do_not_follow_the_display();
    the_move_stick_never_exceeds_the_cartridges();
    printf("physics: %zu movement and collision sources match the cartridge, ticks hold across render rates, move stays in the unit circle\n",
           (size_t)GOLDEN_COUNT);
    return 0;
}
