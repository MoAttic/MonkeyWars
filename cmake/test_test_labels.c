/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every CTest declared in a CMake file carries a label run by tools/ci/check.sh, or one of the
 * layer labels audit, slice and permutation (cmake/test_layers.cmake and
 * tests/e2e/runner/CMakeLists.txt). Files under code/<subsys>/tests and tests/e2e/<suite> are
 * labelled unit and e2e by cmake/test_discovery.cmake, so they set none. Takes the checkout. */
#include "qcommon/com_format.h"
#include "test_check.h"

#include <dirent.h>
#include <regex.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { TEXT_ROOM = 262144, PATH_ROOM = 1024, NAME_ROOM = 256, MOST_NAMES = 512, LABEL_ROOM = 64 };
enum { TEST, DIRECTORY, PROPERTIES, LABELS, PATTERNS };

static const char *const expressions[PATTERNS] = {
    "add_test\\([[:space:]]*NAME[[:space:]]+([^[:space:])]+)",
    "get_property\\([[:space:]]*([A-Za-z0-9_]+)[[:space:]]+DIRECTORY[[:space:]]+PROPERTY"
    "[[:space:]]+TESTS[[:space:]]*\\)",
    "set_tests_properties\\(([^)]*)\\)", "LABELS[[:space:]]+\"?([A-Za-z0-9_;]+)"};

static regex_t patterns[PATTERNS];
static int unlabelled;
static int declared;

typedef struct {
    char items[MOST_NAMES][NAME_ROOM];
    int count;
} Names;

static Names tests;
static Names directory_variables;
static Names labelled;

static bool holds(const Names *names, const char *name) {
    for (int i = 0; i < names->count; i++)
        if (strcmp(names->items[i], name) == 0)
            return true;
    return false;
}

static void add(Names *names, const char *name, size_t length) {
    Test_Check(names->count < MOST_NAMES && length < NAME_ROOM, "the names of one file fit");
    Test_Check(Com_Format(names->items[names->count++], NAME_ROOM, "%.*s", (int)length, name),
               "the text fits its buffer");
}

/** Adds group 1 of every match to names. */
static void collect(int pattern, const char *text, Names *names) {
    regmatch_t found[2];
    for (const char *at = text; regexec(&patterns[pattern], at, 2, found, 0) == 0;
         at += found[0].rm_eo)
        add(names, at + found[1].rm_so, (size_t)(found[1].rm_eo - found[1].rm_so));
}

static bool gates(const char *labels, size_t length) {
    static const char *const known[] = {"unit",  "iface", "install",    "image",
                                        "slice", "audit", "permutation"};
    char list[LABEL_ROOM * 4];
    Test_Check(Com_Format(list, sizeof list, "%.*s", (int)length, labels),
               "the text fits its buffer");
    char *rest = nullptr;
    for (char *label = strtok_r(list, ";", &rest); label != nullptr;
         label = strtok_r(nullptr, ";", &rest))
        for (size_t i = 0; i < sizeof known / sizeof known[0]; i++)
            if (strcmp(label, known[i]) == 0)
                return true;
    return false;
}

/** Marks the targets of one set_tests_properties call that gives a gate label. */
static void label_targets(char *call) {
    char *properties = strstr(call, "PROPERTIES");
    regmatch_t found[2];
    if (properties == nullptr || regexec(&patterns[LABELS], properties, 2, found, 0) != 0 ||
        !gates(properties + found[1].rm_so, (size_t)(found[1].rm_eo - found[1].rm_so)))
        return;
    *properties = '\0';
    char *rest = nullptr;
    for (char *target = strtok_r(call, " \t\n", &rest); target != nullptr;
         target = strtok_r(nullptr, " \t\n", &rest)) {
        const size_t length = strlen(target);
        char variable[NAME_ROOM] = "";
        if (length > 3 && strncmp(target, "${", 2) == 0 && target[length - 1] == '}')
            Test_Check(Com_Format(variable, sizeof variable, "%.*s", (int)(length - 3), target + 2),
                       "the text fits its buffer");
        if (holds(&directory_variables, variable))
            for (int i = 0; i < tests.count; i++)
                add(&labelled, tests.items[i], strlen(tests.items[i]));
        else
            add(&labelled, target, length);
    }
}

/** Reports each test of one CMake text, whose comments it cuts, that no gate label names. */
static void check_text(const char *path, char *text) {
    char *to = text;
    for (const char *from = text; *from != '\0';) {
        if (*from == '#')
            from += strcspn(from, "\n");
        else
            *to++ = *from++;
    }
    *to = '\0';
    tests.count = directory_variables.count = labelled.count = 0;
    collect(TEST, text, &tests);
    collect(DIRECTORY, text, &directory_variables);
    regmatch_t found[2];
    for (char *at = text; regexec(&patterns[PROPERTIES], at, 2, found, 0) == 0;) {
        char *end = at + found[0].rm_eo;
        char *call = at + found[1].rm_so;
        at[found[1].rm_eo] = '\0';
        label_targets(call);
        at = end;
    }
    for (int i = 0; i < tests.count; i++)
        if (!holds(&labelled, tests.items[i])) {
            (void)fprintf(stderr, "FAIL: %s declares test %s without a gate label\n", path,
                          tests.items[i]);
            unlabelled++;
        }
    declared += tests.count;
}

static const char *read_text(const char *path) {
    static char text[TEXT_ROOM];
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    const size_t length = fread(text, 1, sizeof text - 1, file);
    Test_Check(ferror(file) == 0 && fclose(file) == 0 && length < sizeof text - 1, path);
    text[length] = '\0';
    return text;
}

static bool is_cmake(const char *name) {
    const size_t length = strlen(name);
    return strcmp(name, "CMakeLists.txt") == 0 ||
           (length > 6 && strcmp(name + length - 6, ".cmake") == 0);
}

/** True for code/<subsys>/tests/CMakeLists.txt and tests/e2e/<suite>/CMakeLists.txt. */
static bool discovered(const char *path) {
    const size_t length = strlen(path);
    static const char tail[] = "/tests/CMakeLists.txt";
    if (strncmp(path, "tests/e2e/", strlen("tests/e2e/")) == 0)
        return strstr(path + strlen("tests/e2e/"), "/CMakeLists.txt") != nullptr;
    return strncmp(path, "code/", strlen("code/")) == 0 && length >= sizeof tail - 1 &&
           strcmp(path + length - (sizeof tail - 1), tail) == 0;
}

static void check_file(const char *path) {
    if (!discovered(path))
        check_text(path, (char *)read_text(path));
}

static void walk(const char *folder) {
    DIR *entries = opendir(folder);
    if (entries == nullptr)
        return;
    for (const struct dirent *entry = readdir(entries); entry != nullptr;
         entry = readdir(entries)) {
        if (entry->d_name[0] == '.')
            continue;
        char path[PATH_ROOM];
        struct stat found;
        Test_Check(Com_Format(path, sizeof path, "%s/%s", folder, entry->d_name),
                   "the text fits its buffer");
        Test_Check(lstat(path, &found) == 0, path);
        if (S_ISDIR(found.st_mode))
            walk(path);
        else if (S_ISREG(found.st_mode) && is_cmake(entry->d_name))
            check_file(path);
    }
    Test_Check(closedir(entries) == 0, folder);
}

/** The gate runs exactly these labels. */
static void check_gate_labels(void) {
    static const char *const wanted[] = {"audit",   "e2e",   "iface", "image",
                                         "install", "slice", "unit"};
    enum { WANTED = sizeof wanted / sizeof wanted[0] };
    bool seen[WANTED] = {false};
    char *rest = nullptr;
    for (char *line = strtok_r((char *)read_text("tools/ci/check.sh"), "\n", &rest);
         line != nullptr; line = strtok_r(nullptr, "\n", &rest)) {
        if (strncmp(line, "ctest ", strlen("ctest ")) != 0)
            continue;
        const char *option = strstr(line, " -L ");
        if (option == nullptr)
            continue;
        option += strlen(" -L ");
        const size_t length = strcspn(option, " ");
        int at = 0;
        while (at < WANTED &&
               (strlen(wanted[at]) != length || strncmp(wanted[at], option, length) != 0))
            at++;
        Test_Check(at < WANTED, "tools/ci/check.sh runs an unknown label");
        seen[at] = true;
    }
    for (int i = 0; i < WANTED; i++)
        Test_Check(seen[i], "tools/ci/check.sh runs every gate label");
}

/** The check finds what it is for. */
static void check_the_check(void) {
    char missing[] = "add_test(NAME lost COMMAND t) # set_tests_properties(lost PROPERTIES LABELS "
                     "unit)\n";
    char given[] = "add_test(NAME a COMMAND t)\nget_property(all DIRECTORY PROPERTY TESTS)\n"
                   "set_tests_properties(${all} PROPERTIES LABELS \"slice;sanitize\")\n";
    check_text("given", given);
    Test_Check(unlabelled == 0, "a directory wide label counts");
    (void)fprintf(stderr, "expected next: one refusal of the test lost\n");
    check_text("missing", missing);
    Test_Check(unlabelled == 1, "a label in a comment does not count");
    unlabelled = declared = 0;
}

int main(int argc, char **argv) {
    Test_Check(argc == 2 && chdir(argv[1]) == 0, "the checkout is given");
    for (int i = 0; i < PATTERNS; i++)
        Test_Check(regcomp(&patterns[i], expressions[i], REG_EXTENDED) == 0, expressions[i]);
    check_gate_labels();
    check_the_check();
    static const char *const folders[] = {"ci",        "cmake", "code", "examples",
                                          "packaging", "tests", "tools"};
    check_file("CMakeLists.txt");
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
        walk(folders[i]);
    for (int i = 0; i < PATTERNS; i++)
        regfree(&patterns[i]);
    Test_Check(declared > 0, "the CMake files declare tests");
    Test_Check(unlabelled == 0, "every test carries a gate label");
    return EXIT_SUCCESS;
}
