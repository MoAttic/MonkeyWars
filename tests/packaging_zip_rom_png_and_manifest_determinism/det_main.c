/* SPDX-License-Identifier: GPL-3.0-or-later */
/* usage: test_packaging_determinism AREA
 * Runs AREA in two fresh processes with different memory fills and compares their reports. */
#include "det.h"
#include "qcommon/com_sha256.h"
#include <errno.h>
#include <ftw.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define REPORT_CAPACITY ((size_t)64 * 1024)

/* Relative to the temporary folder, so every path and message is the same in both runs. */
static const char work[] = "work";
static uint8_t fill;
static char report[REPORT_CAPACITY];
static size_t report_size;

const uint8_t det_dynamic_zlib[] = {
    0x78, 0xda, 0xed, 0xd1, 0x41, 0x0e, 0xc0, 0x20, 0x08, 0x44, 0x51, 0x40, 0x2f, 0xf0, 0xef,
    0x7f, 0xd9, 0x22, 0xa0, 0x36, 0xdd, 0x99, 0x74, 0x29, 0xd1, 0xdd, 0xcb, 0xe8, 0xa8, 0x20,
    0x39, 0xaa, 0x8a, 0x6f, 0xb5, 0x18, 0xac, 0xd5, 0x74, 0x7a, 0x8c, 0xc8, 0x86, 0xba, 0xa1,
    0x6d, 0xd8, 0x5f, 0xd0, 0x53, 0x29, 0xc7, 0x48, 0x4b, 0x48, 0xac, 0x50, 0x9c, 0x26, 0xfe,
    0x0d, 0xb3, 0x77, 0x74, 0x26, 0xe1, 0xb8, 0x25, 0xe9, 0xc8, 0x1b, 0x0e, 0xc8, 0x4c, 0x24,
    0x6c, 0xbd, 0x0e, 0x33, 0x91, 0x7a, 0x1f, 0x99, 0x91, 0x59, 0x1b, 0xad, 0x40, 0x6b, 0x41,
    0x69, 0x55, 0xfa, 0xb4, 0x0c, 0x2c, 0x08, 0x0b, 0xc2, 0x82, 0x0e, 0xee, 0x17, 0xde, 0x2f,
    0xfc, 0x1e, 0xfd, 0x00, 0x4b, 0x0d, 0x0c, 0x6e,
};
const size_t det_dynamic_zlib_size = sizeof det_dynamic_zlib;

uint8_t det_dynamic_pixel(unsigned x, unsigned y) {
    return (uint8_t)((x * x + y * 3u) % 11u == 0 ? 17u : x / 8u);
}

void det_fail(const char *text, const char *file, int line) {
    (void)fprintf(stderr, "FAIL (fill 0x%02x) %s:%d: %s\n", fill, file, line, text);
    exit(EXIT_FAILURE);
}

void det_note(const char *name, const void *data, size_t size) {
    char digest[65];
    Com_SHA256(data ? data : "", size, digest);
    int n = snprintf(report + report_size, sizeof report - report_size, "%s %zu %s\n", name, size,
                     digest);
    CHECK(n > 0 && (size_t)n < sizeof report - report_size);
    report_size += (size_t)n;
}

void det_note_text(const char *name, const char *text) {
    det_note(name, text, strlen(text));
}

void det_note_number(const char *name, unsigned long long value) {
    char text[32];
    CHECK(snprintf(text, sizeof text, "%llu", value) > 0);
    det_note_text(name, text);
}

uint8_t det_fill(void) {
    return fill;
}

/* Called through a volatile pointer, so the compiler cannot drop the fill of a dead array. */
static void *(*volatile fill_memory)(void *, int, size_t) = memset;

__attribute__((noinline)) void det_poison_stack(void) {
    uint8_t region[(size_t)64 * 1024];
    (void)fill_memory(region, fill, sizeof region);
}

void *det_poisoned(size_t size) {
    void *block = malloc(size ? size : 1);
    CHECK(block != NULL);
    memset(block, fill, size ? size : 1);
    return block;
}

const char *det_path(const char *name) {
    static char paths[8][DET_PATH];
    static unsigned slot;
    char *out = paths[slot++ % 8u];
    int n = snprintf(out, DET_PATH, "%s/%s", work, name);
    CHECK(n > 0 && n < DET_PATH);
    return out;
}

void det_write_file(const char *path, const void *data, size_t size) {
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    CHECK(!size || fwrite(data, 1, size, file) == size);
    CHECK(fclose(file) == 0);
}

uint8_t *det_read_file(const char *path, size_t *size) {
    *size = 0;
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    CHECK(fseek(file, 0, SEEK_END) == 0);
    long end = ftell(file);
    CHECK(end >= 0 && fseek(file, 0, SEEK_SET) == 0);
    uint8_t *bytes = det_poisoned((size_t)end + 1);
    CHECK(fread(bytes, 1, (size_t)end, file) == (size_t)end);
    CHECK(fclose(file) == 0);
    *size = (size_t)end;
    return bytes;
}

bool det_exists(const char *path) {
    struct stat st;
    return lstat(path, &st) == 0;
}

static int remove_one(const char *path, const struct stat *st, int flag, struct FTW *walk) {
    (void)st;
    (void)flag;
    (void)walk;
    return remove(path);
}

void det_remove_tree(const char *path) {
    if (det_exists(path))
        CHECK(nftw(path, remove_one, 16, FTW_DEPTH | FTW_PHYS) == 0);
}

void det_le16(uint8_t *out, unsigned value) {
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8u);
}

void det_le32(uint8_t *out, uint32_t value) {
    det_le16(out, value & 0xffffu);
    det_le16(out + 2, value >> 16u);
}

void det_be32(uint8_t *out, uint32_t value) {
    out[0] = (uint8_t)(value >> 24u);
    out[1] = (uint8_t)(value >> 16u);
    out[2] = (uint8_t)(value >> 8u);
    out[3] = (uint8_t)value;
}

uint32_t det_crc32(const uint8_t *data, size_t size) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = crc & 1u ? (crc >> 1u) ^ 0xedb88320u : crc >> 1u;
    }
    return ~crc;
}

uint32_t det_adler32(const uint8_t *data, size_t size) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < size; ++i) {
        a = (a + data[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    return b << 16u | a;
}

static const struct {
    const char *name;
    void (*run)(void);
} areas[] = {{"zip", det_zip_area},   {"rom", det_rom_area},           {"png", det_png_area},
             {"icon", det_icon_area}, {"manifest", det_manifest_area}, {"layout", det_layout_area}};

static int run_child(const char *area, int out) {
    for (size_t i = 0; i < sizeof areas / sizeof areas[0]; ++i) {
        if (strcmp(area, areas[i].name) != 0)
            continue;
        det_remove_tree(work);
        CHECK(mkdir(work, 0755) == 0);
        det_poison_stack();
        areas[i].run();
        det_remove_tree(work);
        CHECK(!det_exists(work));
        for (size_t at = 0; at < report_size;) {
            ssize_t n = write(out, report + at, report_size - at);
            CHECK(n > 0);
            at += (size_t)n;
        }
        return EXIT_SUCCESS;
    }
    (void)fprintf(stderr, "unknown area %s\n", area);
    return EXIT_FAILURE;
}

/* Appends the fill to what the sanitizer runtime reads at start, so its allocator poisons with the
 * same byte. */
static void sanitizer_environment(unsigned value) {
    const char *old = getenv("ASAN_OPTIONS");
    char options[1024];
    int n = snprintf(options, sizeof options,
                     "%s:malloc_fill_byte=%u:max_malloc_fill_size=16777216:detect_leaks=1",
                     old ? old : "", value);
    CHECK(n > 0 && (size_t)n < sizeof options);
    CHECK(setenv("ASAN_OPTIONS", options, 1) == 0);
    CHECK(setenv("UBSAN_OPTIONS", "halt_on_error=1:print_stacktrace=1", 1) == 0);
}

static size_t spawn(const char *area, unsigned value, char *out) {
    int ends[2];
    CHECK(pipe(ends) == 0);
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        char fill_text[8], fd_text[16];
        (void)close(ends[0]);
        sanitizer_environment(value);
        CHECK(snprintf(fill_text, sizeof fill_text, "%u", value) > 0);
        CHECK(snprintf(fd_text, sizeof fd_text, "%d", ends[1]) > 0);
        char program[] = "test_packaging_determinism";
        char name[16];
        CHECK(snprintf(name, sizeof name, "%s", area) > 0);
        char *arguments[] = {program, name, fill_text, fd_text, NULL};
        (void)execv("/proc/self/exe", arguments);
        _exit(127);
    }
    CHECK(close(ends[1]) == 0);
    size_t size = 0;
    for (;;) {
        ssize_t n = read(ends[0], out + size, REPORT_CAPACITY - size);
        CHECK(n >= 0);
        if (n == 0)
            break;
        size += (size_t)n;
    }
    CHECK(close(ends[0]) == 0);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    /* A failed check, a crash, a sanitizer report or a leak all end the child without success. */
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    return size;
}

/* The temporary folder both runs work in, held in memory so the fsync calls under test cost
 * nothing. */
static char root[] = "/dev/shm/packaging-determinism-XXXXXX";
static pid_t owner;

static void remove_root(void) {
    if (getpid() == owner) {
        (void)chdir("/");
        det_remove_tree(root);
    }
}

static const char *area_name(const char *wanted) {
    for (size_t i = 0; i < sizeof areas / sizeof areas[0]; ++i)
        if (strcmp(wanted, areas[i].name) == 0)
            return areas[i].name;
    return NULL;
}

int main(int argc, char **argv) {
    if (argc == 4) {
        fill = (uint8_t)strtoul(argv[2], NULL, 10);
        /* glibc fills fresh blocks with the complement of this value. The sanitizer allocator
         * ignores it. */
        (void)mallopt(M_PERTURB, (int)(fill ^ 0xffu));
        return run_child(argv[1], (int)strtol(argv[3], NULL, 10));
    }
    const char *area = argc == 2 ? area_name(argv[1]) : NULL;
    if (!area) {
        (void)fprintf(stderr,
                      "usage: test_packaging_determinism zip|rom|png|icon|manifest|layout\n");
        return EXIT_FAILURE;
    }
    CHECK(mkdtemp(root) != NULL);
    owner = getpid();
    CHECK(atexit(remove_root) == 0);
    CHECK(chdir(root) == 0);
    static char first[REPORT_CAPACITY], second[REPORT_CAPACITY];
    size_t a = spawn(area, 0xa5, first);
    size_t b = spawn(area, 0x5a, second);
    CHECK(a > 0);
    if (a != b || memcmp(first, second, a) != 0) {
        (void)fprintf(stderr, "reports differ\n--- 0xA5\n%.*s--- 0x5A\n%.*s", (int)a, first, (int)b,
                      second);
        return EXIT_FAILURE;
    }
    char digest[65];
    Com_SHA256(first, a, digest);
    (void)printf("%s: both fills report %s\n", area, digest);
    return EXIT_SUCCESS;
}
