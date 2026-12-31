/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The test layer audit.
 *
 * Usage: layer_audit ROOT compiler <build dir> [sanitizers]
 *        layer_audit ROOT mocking <build dir>
 * compiler: the tree was configured with Clang (never gcc), and with sanitizers also with
 *   RAGE_SANITIZERS and CMAKE_COMPILE_WARNING_AS_ERROR on.
 * mocking: the layers of cmake/test_layers.cmake hold (unit, install, slice, audit):
 *   1. A test sits in one layer. A fast layer (unit, install) and a slow one (slice, audit) never
 *      meet on one test.
 *   2. A test of the fast layers never reaches a real ROM (RAGE_DECOMP_ROM, RAGE_INSTALL_ROM_DIR,
 *      or RAGE_TEST_ROM in its add_test statement), real hardware (SDL video or audio, Vulkan,
 *      sound devices) or the real disk outside the build tree (system and home paths, SDL
 *      preference paths) in its test source. It mocks each external seam.
 *   3. No test script defaults to gcc: the compiler is Clang.
 * A reviewed exception is one line in tools/ci/mock-audit-allow.txt: "rom <test>",
 * "hardware <path>" or "disk <path>". */
#include "host_checked.h"
#include "host_git.h"

#include <ctype.h>
#include <dirent.h>
#include <regex.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 1024, NAME_ROOM = 256, ROW_ROOM = 1024, TEXT_ROOM = 16384, USAGE = 2 };
enum { CLANG, SANITIZERS, WARNINGS, ROM, NAME, HARDWARE, DISK, GCC, PATTERNS };

/* Hardware: a video, audio or input subsystem started for real, a window, a GPU instance, a sound
 * or input device node. The events subsystem and /dev/zero and /dev/null are no hardware. Wrapped
 * or faked SDL calls are definitions, not calls.
 * Disk: a call that opens or changes a system or home path, or reads HOME or XDG variables. */
static const char *const expressions[PATTERNS] = {
    "set\\(CMAKE_C_COMPILER_ID \"(Apple)?Clang\"\\)",
    "^RAGE_SANITIZERS:[A-Z]*=ON$",
    "^CMAKE_COMPILE_WARNING_AS_ERROR:[A-Z]*=ON$",
    "RAGE_DECOMP_ROM|RAGE_INSTALL_ROM_DIR|RAGE_TEST_ROM",
    "NAME[[:space:]]+([A-Za-z0-9_.+-]+)",
    "SDL_Init(SubSystem)?[[:space:]]*\\([^)]*SDL_INIT_(VIDEO|AUDIO|GAMEPAD|JOYSTICK|HAPTIC|SENSOR|"
    "CAMERA)|SDL_CreateWindow[[:space:]]*\\(|vkCreateInstance[[:space:]]*\\(|snd_pcm_open"
    "[[:space:]]*\\(|\"/dev/(dri|snd|input|fb[0-9]|video|tty|hidraw|uinput)",
    "(fopen|open|opendir|freopen|stat|access|mkdir|unlink|remove|rename)[[:space:]]*\\([[:space:]]*"
    "\"/(etc|home|usr|var|root|opt|mnt|proc|sys)/|getenv[[:space:]]*\\(\"(HOME|XDG_[A-Z_]*)\"\\)",
    ":-gcc|CC=gcc|CC=\"gcc"};

static regex_t patterns[PATTERNS];
static int failures;

/* One test of the ctest listing: its name and its labels, spaced on both sides. */
typedef struct {
    char name[NAME_ROOM];
    char labels[ROW_ROOM];
} Row;

static Row *rows;
static size_t row_count;
static char *allowed;

static void bad(const char *subject, const char *what) {
    (void)fprintf(stderr, "layer-audit: %s %s\n", subject, what);
    failures++;
}

static bool matches(int pattern, const char *text) {
    return regexec(&patterns[pattern], text, 0, nullptr, 0) == 0;
}

/** True when a line of the file matches. */
static bool file_matches(const char *path, int pattern) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return false;
    char *line = nullptr;
    size_t room = 0;
    bool found = false;
    while (!found && getline(&line, &room, file) >= 0) {
        line[strcspn(line, "\n")] = '\0';
        found = matches(pattern, line);
    }
    free(line);
    Host_Require(fclose(file) == 0, "the file closes");
    return found;
}

static bool is_file(const char *path) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISREG(found.st_mode);
}

/** The first CMakeCCompiler.cmake below folder. */
static bool find_compiler(const char *folder, char found[PATH_ROOM]) {
    DIR *entries = opendir(folder);
    if (entries == nullptr)
        return false;
    bool done = false;
    for (const struct dirent *entry = readdir(entries); !done && entry != nullptr;
         entry = readdir(entries)) {
        if (entry->d_name[0] == '.')
            continue;
        char path[PATH_ROOM];
        struct stat status;
        Host_Require(Com_Format(path, sizeof path, "%s/%s", folder, entry->d_name),
                     "the text fits its buffer");
        if (lstat(path, &status) != 0)
            continue;
        if (S_ISDIR(status.st_mode)) {
            done = find_compiler(path, found);
        } else if (strcmp(entry->d_name, "CMakeCCompiler.cmake") == 0) {
            Host_Require(Com_Format(found, PATH_ROOM, "%s", path), "the text fits its buffer");
            done = true;
        }
    }
    (void)closedir(entries);
    return done;
}

static int check_compiler(const char *build, bool sanitizers) {
    char cache[PATH_ROOM];
    char folder[PATH_ROOM];
    char compiler[PATH_ROOM];
    Host_Require(Com_Format(cache, sizeof cache, "%s/CMakeCache.txt", build),
                 "the text fits its buffer");
    Host_Require(Com_Format(folder, sizeof folder, "%s/CMakeFiles", build),
                 "the text fits its buffer");
    if (!is_file(cache)) {
        bad(cache, "is missing");
        return EXIT_FAILURE;
    }
    if (!find_compiler(folder, compiler)) {
        bad(build, "holds no CMakeCCompiler.cmake");
        return EXIT_FAILURE;
    }
    if (!file_matches(compiler, CLANG))
        bad(build, "does not use Clang as its C compiler");
    if (sanitizers && !file_matches(cache, SANITIZERS))
        bad(build, "has RAGE_SANITIZERS off");
    if (sanitizers && !file_matches(cache, WARNINGS))
        bad(build, "has CMAKE_COMPILE_WARNING_AS_ERROR off");
    return EXIT_SUCCESS;
}

/** The tracked files that match the patterns, each ended by a NUL. */
static char *tracked(const char *const wanted[], size_t count, size_t *length) {
    char *arguments[8] = {(char *)"git", (char *)"ls-files", (char *)"-z", (char *)"--"};
    for (size_t i = 0; i < count; i++)
        arguments[4 + i] = (char *)wanted[i];
    arguments[4 + count] = nullptr;
    return Host_Output(arguments, nullptr, length);
}

static bool is_allowed(const char *kind, const char *subject) {
    char line[PATH_ROOM];
    const int length = snprintf(line, sizeof line, "%s %s", kind, subject);
    for (const char *at = allowed; at != nullptr; at = strchr(at, '\n')) {
        at += *at == '\n';
        if (strncmp(at, line, (size_t)length) != 0)
            continue;
        if (at[length] == '\n' || at[length] == '\0')
            return true;
    }
    return false;
}

static void read_allowed(void) {
    FILE *file = fopen("tools/ci/mock-audit-allow.txt", "r");
    allowed = calloc(TEXT_ROOM, 1);
    if (allowed == nullptr)
        abort();
    if (file != nullptr) {
        if (fread(allowed, 1, TEXT_ROOM - 1, file) == TEXT_ROOM - 1)
            bad("tools/ci/mock-audit-allow.txt", "is larger than the audit reads");
        Host_Require(fclose(file) == 0, "the file closes");
    }
}

/** One row per test of ctest's verbose listing. */
static bool list_tests(const char *build) {
    char *const arguments[] = {(char *)"ctest", (char *)"--test-dir", (char *)build,
                               (char *)"-N",    (char *)"-V",         nullptr};
    size_t length = 0;
    char *listing = Host_Output(arguments, nullptr, &length);
    if (listing == nullptr) {
        bad(build, "cannot be listed: ctest failed");
        return false;
    }
    char labels[ROW_ROOM] = "";
    char *rest = nullptr;
    for (char *line = strtok_r(listing, "\n", &rest); line != nullptr;
         line = strtok_r(nullptr, "\n", &rest)) {
        if (strncmp(line, "Labels: ", strlen("Labels: ")) == 0) {
            Host_Require(Com_Format(labels, sizeof labels, "%s", line + strlen("Labels: ")),
                         "the text fits its buffer");
            continue;
        }
        const char *at = line + strspn(line, " ");
        if (strncmp(at, "Test ", strlen("Test ")) != 0)
            continue;
        at += strlen("Test");
        at += strspn(at, " ");
        if (*at++ != '#')
            continue;
        at += strspn(at, "0123456789");
        if (strncmp(at, ": ", 2) != 0)
            continue;
        rows = realloc(rows, (row_count + 1) * sizeof *rows);
        if (rows == nullptr)
            abort();
        Row *row = &rows[row_count++];
        Host_Require(Com_Format(row->name, sizeof row->name, "%s", at + 2),
                     "the text fits its buffer");
        Host_Require(Com_Format(row->labels, sizeof row->labels, " %s ", labels),
                     "the text fits its buffer");
        labels[0] = '\0';
    }
    free(listing);
    if (row_count == 0)
        bad(build, "lists no test");
    return row_count > 0;
}

static bool has(const Row *row, const char *label) {
    char spaced[NAME_ROOM];
    Host_Require(Com_Format(spaced, sizeof spaced, " %s ", label), "the text fits its buffer");
    return strstr(row->labels, spaced) != nullptr;
}

/** True when the test carries one of the labels. */
static bool has_any(const Row *row, const char *const labels[], size_t count) {
    for (size_t i = 0; i < count; i++)
        if (has(row, labels[i]))
            return true;
    return false;
}

/** 1. One layer per test. */
static void check_layers(void) {
    static const char *const others[] = {"e2e", "iface", "image", "permutation"};
    for (size_t i = 0; i < row_count; i++) {
        const Row *row = &rows[i];
        const bool fast = has(row, "unit") || has(row, "install");
        const bool slow = has(row, "slice") || has(row, "audit");
        if (fast && slow)
            bad(row->name, "is in a fast and a slow layer");
        const bool layered = fast || slow;
        if (!layered && !has_any(row, others, sizeof others / sizeof others[0]))
            bad(row->name, "has no layer (unit, install, slice or audit)");
    }
}

static void check_rom_test(const char *statement) {
    regmatch_t found[2];
    if (!matches(ROM, statement) || regexec(&patterns[NAME], statement, 2, found, 0) != 0)
        return;
    char name[NAME_ROOM];
    Host_Require(Com_Format(name, sizeof name, "%.*s", (int)(found[1].rm_eo - found[1].rm_so),
                            statement + found[1].rm_so),
                 "the text fits its buffer");
    for (size_t i = 0; i < row_count; i++) {
        if (strcmp(rows[i].name, name) != 0)
            continue;
        const bool fast = has(&rows[i], "unit") || has(&rows[i], "install");
        if (fast && !is_allowed("rom", name))
            bad(name, "reaches a real ROM and sits in a fast layer: move it to slice in "
                      "cmake/test_layers.cmake");
    }
}

/** 2a. The add_test statements that name a ROM belong to a slow layer. */
static void check_rom_statements(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return;
    static char statement[TEXT_ROOM];
    size_t used = 0;
    bool open = false;
    char *line = nullptr;
    size_t room = 0;
    while (getline(&line, &room, file) >= 0) {
        if (strstr(line, "add_test(") != nullptr) {
            used = 0;
            open = true;
        }
        if (!open)
            continue;
        const int added = snprintf(statement + used, sizeof statement - used, "%s", line);
        used += added < 0 || (size_t)added >= sizeof statement - used ? 0 : (size_t)added;
        size_t length = strlen(line);
        while (length > 0 && isspace((unsigned char)line[length - 1]) != 0)
            length--;
        if (length > 0 && line[length - 1] == ')') {
            open = false;
            check_rom_test(statement);
        }
    }
    free(line);
    Host_Require(fclose(file) == 0, "the file closes");
}

static bool is_test_source(const char *path) {
    if (strncmp(path, "tests/", strlen("tests/")) == 0)
        return true;
    if (strncmp(path, "code/", strlen("code/")) != 0)
        return false;
    const char *folder = path + strlen("code/");
    folder += strspn(folder, "abcdefghijklmnopqrstuvwxyz0123456789_");
    return strncmp(folder, "/tests/", strlen("/tests/")) == 0;
}

/** 2b. Test sources: real hardware and the real disk. Each seam is a fake in a unit test. */
static void check_test_source(const char *path) {
    if (!is_test_source(path) || !is_file(path))
        return;
    if (file_matches(path, HARDWARE) && !is_allowed("hardware", path))
        bad(path, "touches real hardware: mock the seam, or move its test to slice and list the "
                  "file in tools/ci/mock-audit-allow.txt");
    if (file_matches(path, DISK) && !is_allowed("disk", path))
        bad(path, "touches the real disk outside the build tree: mock the seam, or list the file "
                  "in tools/ci/mock-audit-allow.txt");
}

/** 3. Always Clang: no test script falls back to gcc. */
static void check_script(const char *path) {
    if (is_file(path) && file_matches(path, GCC))
        bad(path, "defaults the compiler to gcc: use clang");
}

static bool check_tracked(const char *const wanted[], size_t count, void (*check)(const char *)) {
    size_t length = 0;
    char *files = tracked(wanted, count, &length);
    if (files == nullptr)
        return false;
    for (const char *path = files; path < files + length; path += strlen(path) + 1)
        check(path);
    free(files);
    return true;
}

static int check_mocking(const char *build) {
    static const char *const cmake_files[] = {"*CMakeLists.txt", "*.cmake"};
    static const char *const sources[] = {"*.c", "*.h"};
    static const char *const scripts[] = {"tools/*.sh", "tests/*.sh", "cmake/*.sh"};
    /* The sources come from git: outside a checkout every list is empty and every rule would
     * pass. */
    size_t length = 0;
    char *const inside[] = {(char *)"git", (char *)"rev-parse", (char *)"--is-inside-work-tree",
                            nullptr};
    char *answer = Host_Output(inside, nullptr, &length);
    if (answer == nullptr) {
        bad("the root", "is not a git checkout");
        return EXIT_FAILURE;
    }
    free(answer);
    read_allowed();
    bool read = list_tests(build);
    if (read) {
        check_layers();
        read = check_tracked(cmake_files, 2, check_rom_statements) &&
               check_tracked(sources, 2, check_test_source) &&
               check_tracked(scripts, 3, check_script);
    }
    free(rows);
    free(allowed);
    rows = nullptr;
    allowed = nullptr;
    row_count = 0;
    return read ? EXIT_SUCCESS : EXIT_FAILURE;
}

/** Compiles the expressions in order. Returns how many compiled before the first that did not. */
static int compile_patterns(void) {
    int compiled = 0;
    while (compiled < PATTERNS &&
           regcomp(&patterns[compiled], expressions[compiled], REG_EXTENDED) == 0)
        compiled++;
    return compiled;
}

static int usage(void) {
    (void)fprintf(stderr, "usage: layer_audit ROOT compiler|mocking <build dir> [sanitizers]\n");
    return USAGE;
}

int main(int argc, char **argv) {
    const bool compiler = argc >= 4 && strcmp(argv[2], "compiler") == 0;
    const bool mocking = argc == 4 && strcmp(argv[2], "mocking") == 0;
    const bool sanitizers = argc == 5 && strcmp(argv[4], "sanitizers") == 0;
    const bool shaped = argc == 4 || sanitizers;
    const bool compiling = compiler && shaped;
    if (!mocking && !compiling)
        return usage();
    if (chdir(argv[1]) != 0)
        return usage();
    int compiled = compile_patterns();
    failures = 0;
    int status = EXIT_FAILURE;
    if (compiled == PATTERNS)
        status = compiler ? check_compiler(argv[3], sanitizers) : check_mocking(argv[3]);
    while (compiled > 0)
        regfree(&patterns[--compiled]);
    if (failures > 0 || status != EXIT_SUCCESS)
        return EXIT_FAILURE;
    (void)printf("layer-audit: %s ok\n", argv[2]);
    return EXIT_SUCCESS;
}
