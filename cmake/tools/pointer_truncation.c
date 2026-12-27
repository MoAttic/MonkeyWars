/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No game unit narrows a native pointer through uintptr_t: the check of
 * cmake/pointer_truncation.clang-tidy, run by the real clang-tidy. It must first report every line
 * marked TRUNCATES of tests/fixtures/pointer_truncation.c and no other line. Then it reads every game
 * unit that names uintptr_t or intptr_t, with the headers it includes, and must report nothing.
 *
 *   pointer_truncation CLANG_TIDY ROOT INCLUDES
 *
 * INCLUDES holds the directories of rw_game joined by |. The check_pointer_truncation target calls
 * it. */
#include "host_checked.h"
#include "host_run.h"

#include <ftw.h>
#include <string.h>
#include <sys/stat.h>

enum { PATH_ROOM = 4096, TEXT_ROOM = 1 << 22, UNITS = 4096, WORDS = 8192, LINE_ROOM = 1024 };

static const char mark[] = "/* TRUNCATES */";

static char *units[UNITS];
static int unit_count;
static char *words[WORDS];
static int word_count;
static char said[TEXT_ROOM];

static void word(const char *text) {
    Host_Require(word_count < WORDS - 1, "the command fits");
    words[word_count++] = (char *)text;
    words[word_count] = nullptr;
}

/** Runs clang-tidy and keeps what it prints in said. */
static bool tidy(void) {
    FILE *out = tmpfile();
    Host_Require(out != nullptr, "the output file opens");
    const bool ran = Host_Run(words, out, nullptr);
    Host_Require(fseek(out, 0, SEEK_SET) == 0, "the output rewinds");
    said[fread(said, 1, sizeof said - 1, out)] = '\0';
    Host_Require(!ferror(out) && fclose(out) == 0, "the output reads");
    return ran;
}

static void command(const char *program, const char *config) {
    word_count = 0;
    word(program);
    word("--experimental-custom-checks");
    word(config);
    word("--quiet");
}

/** Checks that exactly the marked lines of the fixture are reported. Answers their number, or 0. */
static int judge_fixture(const char *fixture) {
    FILE *file = fopen(fixture, "r");
    if (file == nullptr) {
        (void)fprintf(stderr, "pointer truncation: no fixture %s\n", fixture);
        return 0;
    }
    char line[LINE_ROOM];
    int marked = 0;
    bool held = true;
    for (int number = 1; fgets(line, sizeof line, file) != nullptr; number++) {
        line[strcspn(line, "\n")] = '\0';
        char at[64];
        Host_Require(Com_Format(at, sizeof at, "pointer_truncation.c:%d:", number), "a line fits");
        const bool reported = strstr(said, at) != nullptr;
        const size_t length = strlen(line), tail = sizeof mark - 1;
        if (length >= tail && strcmp(line + length - tail, mark) == 0) {
            marked++;
            if (!reported) {
                (void)fprintf(stderr, "pointer truncation: line %d is not reported: %s\n", number, line);
                held = false;
            }
        } else if (reported && strncmp(line, "#define", 7) != 0) {
            (void)fprintf(stderr, "pointer truncation: clean line %d is reported: %s\n", number, line);
            held = false;
        }
    }
    Host_Require(fclose(file) == 0, "the fixture closes");
    int findings = 0;
    static const char finding[] = "error: a native pointer is narrowed";
    for (const char *at = said; (at = strstr(at, finding)) != nullptr; at += sizeof finding - 1)
        findings++;
    if (held && marked > 0 && findings == marked)
        return marked;
    (void)fprintf(stderr, "pointer truncation: %d findings for %d marked lines\n%s", findings, marked,
                  said);
    return 0;
}

/** Keeps each .c file that names intptr_t. */
static int gather(const char *path, const struct stat *found, int kind, struct FTW *walk) {
    (void)found, (void)walk;
    const size_t length = strlen(path);
    if (kind != FTW_F || length < 2 || strcmp(path + length - 2, ".c") != 0)
        return 0;
    FILE *file = fopen(path, "r");
    Host_Require(file != nullptr, "a game unit opens");
    static char text[TEXT_ROOM];
    const size_t got = fread(text, 1, sizeof text - 1, file);
    text[got] = '\0';
    Host_Require(!ferror(file) && got < sizeof text - 1 && fclose(file) == 0, "a game unit reads");
    if (strstr(text, "intptr_t") == nullptr)
        return 0;
    Host_Require(unit_count < UNITS, "the units fit");
    char *kept = malloc(length + 1);
    Host_Require(kept != nullptr, "a path is kept");
    memcpy(kept, path, length + 1);
    units[unit_count++] = kept;
    return 0;
}

static int by_name(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

int main(int argc, char **argv) {
    if (argc != 4) {
        (void)fputs("usage: pointer_truncation CLANG_TIDY ROOT INCLUDES\n", stderr);
        return 2;
    }
    const char *program = argv[1], *root = argv[2];
    if (*program == '\0' || strstr(program, "-NOTFOUND") != nullptr) {
        (void)fputs("pointer truncation: clang-tidy is missing: run tools/ci/install-llvm.sh\n",
                    stderr);
        return EXIT_FAILURE;
    }
    static char config[PATH_ROOM], fixture[PATH_ROOM], sources[PATH_ROOM], tests[PATH_ROOM];
    Host_Require(Com_Format(config, sizeof config,
                            "--config-file=%s/cmake/pointer_truncation.clang-tidy", root) &&
                     Com_Format(fixture, sizeof fixture, "%s/tests/fixtures/pointer_truncation.c",
                                root) &&
                     Com_Format(sources, sizeof sources, "%s/code/game/src", root) &&
                     /* for the unit tests beside the game sources */
                     Com_Format(tests, sizeof tests, "-I%s/tests", root),
                 "a path fits");

    command(program, config);
    word(fixture);
    word("--");
    word("--target=x86_64-linux-gnu");
    word("-std=c23");
    (void)tidy(); /* the marked lines are errors, so it exits with one */
    const int marked = judge_fixture(fixture);
    if (marked == 0)
        return EXIT_FAILURE;

    unit_count = 0;
    Host_Require(nftw(sources, gather, 16, FTW_PHYS) == 0, "the game sources are read");
    if (unit_count == 0) {
        (void)fprintf(stderr, "pointer truncation: no game unit under %s names uintptr_t\n", sources);
        return EXIT_FAILURE;
    }
    qsort(units, (size_t)unit_count, sizeof *units, by_name);
    command(program, config);
    for (int i = 0; i < unit_count; i++)
        word(units[i]);
    static const char *const flags[] = {"--",
                                        "-std=gnu23",
                                        "-w",
                                        "-DNON_MATCHING",
                                        "-DVERSION_US_REV1",
                                        "-D_LANGUAGE_C",
                                        "-Wno-error=incompatible-pointer-types",
                                        "-Wno-error=int-conversion",
                                        "-Wno-error=incompatible-function-pointer-types"};
    for (size_t i = 0; i < sizeof flags / sizeof *flags; i++)
        word(flags[i]);
    for (char *include = strtok(argv[3], "|"); include != nullptr; include = strtok(nullptr, "|")) {
        const size_t room = strlen(include) + 3;
        char *flag = malloc(room);
        Host_Require(flag != nullptr && Com_Format(flag, room, "-I%s", include), "a flag fits");
        word(flag);
    }
    word(tests);
    /* A unit that does not parse is an error too, so a missing header never passes as clean code. */
    if (!tidy()) {
        (void)fprintf(stderr, "pointer truncation: native pointers must stay pointers\n%s", said);
        return EXIT_FAILURE;
    }
    Host_Require(printf("pointer truncation: ok, %d fixture lines reported and %d game units clean\n",
                        marked, unit_count) > 0,
                 "the result is reported");
    return EXIT_SUCCESS;
}
