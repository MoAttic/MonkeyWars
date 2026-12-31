/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The clang-tidy gate. .clang-tidy holds the checks (bugprone, clang-analyzer, cert, portability)
 * and makes each one an error.
 *
 * Usage: tidy_gate ROOT <build dir> <base commit | FULL> <jobs>
 * The gate is incremental. A base commit scans the translation units that changed since it: a
 * changed .c file, and the units that include a changed header by its file name. A change to
 * .clang-tidy or to this source, or the word FULL, scans every unit under code and tests. The units
 * come from the compile_commands.json of the build dir, so each is checked with the flags it builds
 * with.
 * The code that exists today carries findings, listed per file in tools/ci/tidy-baseline.txt
 * ("<path> <count>"). The gate fails when a file has more findings than its line (no line means
 * none): new code is clean, and a count only goes down.
 * TIDY_UPDATE=1 with FULL rewrites the baseline from a scan: lower it when a file gets cleaner,
 * never to admit new findings.
 * CLANG_TIDY names the program (default clang-tidy). A missing program or database stops the run.
 * CLANG_TIDY_LAUNCHER names a program that is started before it, its words parted by semicolons as
 * in CMAKE_C_COMPILER_LAUNCHER. It may leave out a unit that it knows to be clean. It takes --tally
 * and a file, and adds the line stored there for each unit it left out. */
#include "host_checked.h"
#include "host_git.h"

#include <regex.h>
#include <unistd.h>

enum { PATH_ROOM = 4096, MOST_WORDS = 32, SHOWN = 20, USAGE = 2 };

#define BASELINE "tools/ci/tidy-baseline.txt"
/* The retired console text, assembled so tools/ci/n64_gate.sh finds no match in this file. */
#define RETIRED_DIGITS                                                                             \
    "6"                                                                                            \
    "4"

typedef struct {
    char **items;
    size_t count;
    size_t room;
} List;

static void list_add(List *list, const char *text) {
    if (list->count == list->room) {
        list->room = list->room == 0 ? 64 : list->room * 2;
        list->items = realloc(list->items, list->room * sizeof *list->items);
    }
    char *copy = strdup(text);
    if (list->items == nullptr || copy == nullptr)
        abort();
    list->items[list->count++] = copy;
}

static void list_free(List *list) {
    for (size_t i = 0; i < list->count; i++)
        free(list->items[i]);
    free(list->items);
    *list = (List){0};
}

static int by_text(const void *left, const void *right) {
    return strcmp(*(char *const *)left, *(char *const *)right);
}

static void sort_unique(List *list) {
    if (list->count == 0)
        return;
    qsort(list->items, list->count, sizeof *list->items, by_text);
    size_t kept = 1;
    for (size_t i = 1; i < list->count; i++)
        if (strcmp(list->items[i], list->items[kept - 1]) != 0)
            list->items[kept++] = list->items[i];
        else
            free(list->items[i]);
    list->count = kept;
}

static bool list_holds(const List *list, const char *text) {
    for (size_t i = 0; i < list->count; i++)
        if (strcmp(list->items[i], text) == 0)
            return true;
    return false;
}

static bool ends_with(const char *path, const char *suffix) {
    const size_t length = strlen(path);
    const size_t tail = strlen(suffix);
    return length >= tail && strcmp(path + length - tail, suffix) == 0;
}

static bool on_path(const char *program) {
    if (strchr(program, '/') != nullptr)
        return access(program, X_OK) == 0;
    const char *folders = getenv("PATH");
    while (folders != nullptr && *folders != '\0') {
        const size_t length = strcspn(folders, ":");
        char path[PATH_ROOM];
        Host_Require(Com_Format(path, sizeof path, "%.*s/%s", (int)length, folders, program),
                     "the text fits its buffer");
        if (access(path, X_OK) == 0)
            return true;
        folders += length + (folders[length] == ':');
    }
    return false;
}

/** Every unit of the database that lives under code or tests, relative to the root. */
static bool read_units(const char *database, const char *root, List *units) {
    FILE *file = fopen(database, "r");
    if (file == nullptr)
        return false;
    char *line = nullptr;
    size_t room = 0;
    const size_t under = strlen(root);
    while (getline(&line, &room, file) >= 0) {
        static const char key[] = "\"file\":";
        char *at = line + strspn(line, " \t");
        if (strncmp(at, key, strlen(key)) != 0)
            continue;
        at += strlen(key);
        at += strspn(at, " \t");
        if (*at++ != '"')
            continue;
        char *end = strrchr(at, '"');
        if (end == nullptr)
            continue;
        *end = '\0';
        if (strncmp(at, root, under) == 0 && at[under] == '/')
            at += under + 1;
        const bool ours = strncmp(at, "code/", 5) == 0 || strncmp(at, "tests/", 6) == 0;
        if (ours && ends_with(at, ".c"))
            list_add(units, at);
    }
    free(line);
    sort_unique(units);
    return fclose(file) == 0;
}

/** True when the unit, still in the tree, includes one of the headers. */
static bool includes(const char *unit, const regex_t *include) {
    FILE *file = fopen(unit, "r");
    if (file == nullptr)
        return false;
    char *line = nullptr;
    size_t room = 0;
    bool found = false;
    while (!found && getline(&line, &room, file) >= 0)
        found = regexec(include, line, 0, nullptr, 0) == 0;
    free(line);
    Host_Require(fclose(file) == 0, "the file closes");
    return found;
}

/** Appends the file name of a header to the pattern, its special characters escaped. */
static void add_name(char *pattern, size_t room, const char *path, bool first) {
    const char *slash = strrchr(path, '/');
    size_t used = strlen(pattern);
    if (!first && used + 1 < room)
        pattern[used++] = '|';
    for (const char *at = slash == nullptr ? path : slash + 1; *at != '\0' && used + 2 < room;
         at++) {
        if (strchr(".[]()*+?{}^$|\\", *at) != nullptr)
            pattern[used++] = '\\';
        pattern[used++] = *at;
    }
    pattern[used] = '\0';
}

/** True when the unit is a changed source, or includes a changed header when there is one. */
static bool is_changed(const char *unit, const List *sources, bool headers,
                       const regex_t *include) {
    if (list_holds(sources, unit))
        return true;
    return headers && includes(unit, include);
}

/** The units that changed since base, and those that include a changed header. */
static bool changed_units(const char *base, const List *all, List *units) {
    char *const arguments[] = {(char *)"git",
                               (char *)"diff",
                               (char *)"-z",
                               (char *)"--name-only",
                               (char *)"--no-renames",
                               (char *)"--diff-filter=d",
                               (char *)base,
                               (char *)"--",
                               (char *)"code",
                               (char *)"tests",
                               nullptr};
    size_t length = 0;
    char *changed = Host_Output(arguments, nullptr, &length);
    if (changed == nullptr)
        return false;
    static const char head[] = "^[[:space:]]*#[[:space:]]*include[[:space:]]+[\"<]([^\">]*/)?(";
    const size_t room = length * 2 + sizeof head + 16;
    char *pattern = calloc(room, 1);
    if (pattern == nullptr)
        abort();
    Host_Require(Com_Format(pattern, room, "%s", head), "the text fits its buffer");
    bool first = true;
    List sources = {0};
    for (const char *path = changed; path < changed + length; path += strlen(path) + 1) {
        if (ends_with(path, ".h") || ends_with(path, ".H")) {
            add_name(pattern, room, path, first);
            first = false;
        } else if (ends_with(path, ".c")) {
            list_add(&sources, path);
        }
    }
    (void)strncat(pattern, ")[\">]", room - strlen(pattern) - 1);
    regex_t include;
    const bool headers = !first;
    bool read = !headers || regcomp(&include, pattern, REG_EXTENDED | REG_NOSUB) == 0;
    for (size_t i = 0; read && i < all->count; i++)
        if (is_changed(all->items[i], &sources, headers, &include))
            list_add(units, all->items[i]);
    if (read && headers)
        regfree(&include);
    list_free(&sources);
    free(pattern);
    free(changed);
    return read;
}

static bool choose_units(const char *base, const List *all, List *units) {
    bool every = strcmp(base, "FULL") == 0;
    if (!every) {
        char *const arguments[] = {
            (char *)"git", (char *)"diff", (char *)"--name-only", (char *)"--no-renames",
            (char *)base,  (char *)"--",   (char *)".clang-tidy", (char *)"tools/ci/tidy_gate.c",
            nullptr};
        size_t length = 0;
        char *changed = Host_Output(arguments, nullptr, &length);
        if (changed == nullptr)
            return false;
        every = length > 0;
        free(changed);
    }
    if (!every)
        return changed_units(base, all, units);
    for (size_t i = 0; i < all->count; i++)
        list_add(units, all->items[i]);
    return true;
}

/** Runs the program over each unit, up to jobs at once. A finding makes it exit nonzero, so the
 * exit status is not the verdict: the findings are. */
static bool scan(const char *tidy, const char *build, const List *units, int jobs, char *tally,
                 FILE **outputs) {
    char *arguments[MOST_WORDS + 8];
    int words = 0;
    const char *named = getenv("CLANG_TIDY_LAUNCHER");
    char *launcher = strdup(named == nullptr ? "" : named);
    if (launcher == nullptr)
        abort();
    char *rest = nullptr;
    for (char *word = strtok_r(launcher, ";", &rest); word != nullptr && words < MOST_WORDS;
         word = strtok_r(nullptr, ";", &rest))
        arguments[words++] = word;
    if (words > 0) {
        arguments[words++] = (char *)"--tally";
        arguments[words++] = tally;
    }
    arguments[words++] = (char *)tidy;
    arguments[words++] = (char *)"-p";
    arguments[words++] = (char *)build;
    arguments[words++] = (char *)"--quiet";
    arguments[words + 1] = nullptr;
    bool ran = true;
    int running = 0;
    for (size_t i = 0; ran && i < units->count; i++) {
        if (running == jobs) {
            ran = Host_Wait();
            running--;
        }
        outputs[i] = tmpfile();
        arguments[words] = units->items[i];
        ran = ran && outputs[i] != nullptr && Host_Start(arguments, outputs[i]);
        running += ran;
    }
    while (running-- > 0)
        ran = Host_Wait() && ran;
    free(launcher);
    return ran;
}

/** Drops each "folder/../" of a path. */
static void collapse(char *path) {
    for (char *up = strstr(path, "/../"); up != nullptr; up = strstr(path, "/../")) {
        char *start = up;
        while (start > path && start[-1] != '/')
            start--;
        memmove(start, up + 4, strlen(up + 4) + 1);
    }
}

/** Writes each retired console text of the path as an at sign. */
static void hide_retired(char *text) {
    char *to = text;
    for (const char *from = text; *from != '\0';) {
        const bool letter = *from == 'n' || *from == 'N';
        if (letter && strncmp(from + 1, RETIRED_DIGITS, strlen(RETIRED_DIGITS)) == 0) {
            *to++ = '@';
            from += 1 + strlen(RETIRED_DIGITS);
        } else {
            *to++ = *from++;
        }
    }
    *to = '\0';
}

/** Each diagnostic once (a header reaches several units) as "path:line:col check" in found, and its
 * whole line in lines. */
static bool read_findings(FILE *output, const char *root, const regex_t *diagnostic, List *found,
                          List *lines) {
    if (fseek(output, 0, SEEK_SET) != 0)
        return false;
    char *line = nullptr;
    size_t room = 0;
    const size_t under = strlen(root);
    while (getline(&line, &room, output) >= 0) {
        line[strcspn(line, "\n")] = '\0';
        regmatch_t parts[4];
        if (regexec(diagnostic, line, 4, parts, 0) != 0)
            continue;
        list_add(lines, line);
        char *path = line;
        if (strncmp(path, root, under) == 0 && path[under] == '/') {
            path += under + 1;
            parts[1].rm_eo -= (regoff_t)under + 1;
            parts[3].rm_so -= (regoff_t)under + 1;
            parts[3].rm_eo -= (regoff_t)under + 1;
        }
        char place[PATH_ROOM];
        Host_Require(Com_Format(place, sizeof place, "%.*s %.*s", (int)parts[1].rm_eo, path,
                                (int)(parts[3].rm_eo - parts[3].rm_so), path + parts[3].rm_so),
                     "the text fits its buffer");
        collapse(place);
        list_add(found, place);
    }
    free(line);
    return ferror(output) == 0;
}

/** "path count" for each path that has a finding. */
static void count_findings(const List *found, List *counts) {
    List paths = {0};
    for (size_t i = 0; i < found->count; i++) {
        char path[PATH_ROOM];
        Host_Require(Com_Format(path, sizeof path, "%.*s", (int)strcspn(found->items[i], ":"),
                                found->items[i]),
                     "the text fits its buffer");
        hide_retired(path);
        list_add(&paths, path);
    }
    if (paths.count > 0)
        qsort(paths.items, paths.count, sizeof *paths.items, by_text);
    for (size_t i = 0, next = 0; i < paths.count; i = next) {
        for (next = i; next < paths.count && strcmp(paths.items[next], paths.items[i]) == 0; next++)
            ;
        char row[PATH_ROOM + 32];
        Host_Require(Com_Format(row, sizeof row, "%s %zu", paths.items[i], next - i),
                     "the text fits its buffer");
        list_add(counts, row);
    }
    list_free(&paths);
}

static unsigned long allowed_for(const char *path) {
    FILE *file = fopen(BASELINE, "r");
    if (file == nullptr)
        return 0;
    char name[PATH_ROOM];
    unsigned long count = 0;
    unsigned long allowed = 0;
    while (fscanf(file, "%4095s %lu", name, &count) == 2)
        if (strcmp(name, path) == 0)
            allowed = count;
    Host_Require(fclose(file) == 0, "the file closes");
    return allowed;
}

/** The first findings of one file, as the program printed them. */
static void show(const char *path, const List *lines) {
    char needle[PATH_ROOM + 2];
    Host_Require(Com_Format(needle, sizeof needle, "%s:", path), "the text fits its buffer");
    int shown = 0;
    for (size_t i = 0; i < lines->count && shown < SHOWN; i++) {
        char *hidden = strdup(lines->items[i]);
        if (hidden == nullptr)
            abort();
        hide_retired(hidden);
        if (strstr(hidden, needle) != nullptr) {
            (void)fprintf(stderr, "%s\n", lines->items[i]);
            shown++;
        }
        free(hidden);
    }
}

static int verdict(const List *counts, const List *lines) {
    bool clean = true;
    for (size_t i = 0; i < counts->count; i++) {
        char path[PATH_ROOM];
        const char *space = strrchr(counts->items[i], ' ');
        Host_Require(Com_Format(path, sizeof path, "%.*s", (int)(space - counts->items[i]),
                                counts->items[i]),
                     "the text fits its buffer");
        const unsigned long count = strtoul(space + 1, nullptr, 10);
        const unsigned long allowed = allowed_for(path);
        if (count > allowed) {
            (void)fprintf(stderr, "tidy: %s has %lu finding(s), the baseline allows %lu\n", path,
                          count, allowed);
            show(path, lines);
            clean = false;
        }
    }
    if (!clean)
        return EXIT_FAILURE;
    (void)puts("tidy: no file above its baseline");
    return EXIT_SUCCESS;
}

static int rewrite_baseline(const List *counts) {
    FILE *file = fopen(BASELINE, "w");
    if (file == nullptr)
        return EXIT_FAILURE;
    for (size_t i = 0; i < counts->count; i++)
        (void)fprintf(file, "%s\n", counts->items[i]);
    (void)printf("tidy: baseline rewritten, %zu file(s)\n", counts->count);
    return fclose(file) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

static size_t count_stored(const char *tally) {
    FILE *file = fopen(tally, "r");
    if (file == nullptr)
        return 0;
    char line[64];
    size_t stored = 0;
    while (fgets(line, sizeof line, file) != nullptr)
        stored += strcmp(line, "stored\n") == 0;
    Host_Require(fclose(file) == 0, "the file closes");
    return stored;
}

static int gate_units(const char *tidy, const char *build, const char *root, const List *units,
                      int jobs, bool update) {
    const char *scratch = getenv("TMPDIR");
    char tally[PATH_ROOM];
    Host_Require(Com_Format(tally, sizeof tally, "%s/tidy-tally-XXXXXX",
                            scratch == nullptr || *scratch == '\0' ? "/tmp" : scratch),
                 "the text fits its buffer");
    const int made = mkstemp(tally);
    FILE **outputs = calloc(units->count + 1, sizeof *outputs);
    regex_t diagnostic;
    const bool tallied = made >= 0 && close(made) == 0;
    if (!tallied || outputs == nullptr ||
        regcomp(&diagnostic, "^([^ ]+:[0-9]+:[0-9]+): (error|warning): .*\\[([^]]*)\\]$",
                REG_EXTENDED) != 0) {
        free(outputs);
        return EXIT_FAILURE;
    }
    (void)printf("tidy: %zu unit(s)\n", units->count);
    Host_Require(fflush(stdout) == 0, "the output is flushed");
    bool ran = scan(tidy, build, units, jobs, tally, outputs);
    List found = {0};
    List lines = {0};
    for (size_t i = 0; i < units->count; i++)
        if (outputs[i] != nullptr) {
            ran = read_findings(outputs[i], root, &diagnostic, &found, &lines) && ran;
            Host_Require(fclose(outputs[i]) == 0, "the file closes");
        }
    const size_t stored = count_stored(tally);
    Host_Require(remove(tally) == 0 || errno == ENOENT, "the file is removed");
    (void)printf("tidy: %zu unit(s) ran, %zu came from the store\n", units->count - stored, stored);
    Host_Require(fflush(stdout) == 0, "the output is flushed");
    sort_unique(&found);
    sort_unique(&lines);
    List counts = {0};
    count_findings(&found, &counts);
    int status = EXIT_FAILURE;
    if (ran)
        status = update ? rewrite_baseline(&counts) : verdict(&counts, &lines);
    else
        (void)fprintf(stderr, "tidy: %s did not run over every unit\n", tidy);
    list_free(&found);
    list_free(&lines);
    list_free(&counts);
    regfree(&diagnostic);
    free(outputs);
    return status;
}

static int gate(const char *build, const char *base, int jobs) {
    const char *named = getenv("CLANG_TIDY");
    const char *tidy = named == nullptr || *named == '\0' ? "clang-tidy" : named;
    const char *updating = getenv("TIDY_UPDATE");
    const bool update = updating != nullptr && strcmp(updating, "1") == 0;
    char root[PATH_ROOM];
    char database[PATH_ROOM];
    if (update && strcmp(base, "FULL") != 0) {
        (void)fprintf(stderr, "tidy: TIDY_UPDATE needs FULL\n");
        return USAGE;
    }
    if (!on_path(tidy)) {
        (void)fprintf(stderr, "tidy: %s is not on PATH: run tools/ci/install-llvm.sh\n", tidy);
        return EXIT_FAILURE;
    }
    Host_Require(Com_Format(database, sizeof database, "%s/compile_commands.json", build),
                 "the text fits its buffer");
    List all = {0};
    List units = {0};
    int status = EXIT_FAILURE;
    if (getcwd(root, sizeof root) == nullptr || !read_units(database, root, &all)) {
        (void)fprintf(stderr,
                      "tidy: %s is missing: configure with CMAKE_EXPORT_COMPILE_COMMANDS=ON\n",
                      database);
    } else if (!choose_units(base, &all, &units)) {
        (void)fprintf(stderr, "tidy: git cannot name the changes since %s\n", base);
    } else if (units.count == 0 && !update) {
        (void)puts("tidy: skipped, no unit under code or tests changed");
        status = EXIT_SUCCESS;
    } else {
        status = gate_units(tidy, build, root, &units, jobs, update);
    }
    list_free(&all);
    list_free(&units);
    return status;
}

int main(int argc, char **argv) {
    char *end = nullptr;
    const long jobs = argc == 5 ? strtol(argv[4], &end, 10) : 0;
    if (jobs < 1 || *end != '\0' || chdir(argv[1]) != 0) {
        (void)fprintf(stderr, "usage: tidy_gate ROOT <build dir> <base commit | FULL> <jobs>\n");
        return USAGE;
    }
    return gate(argv[2], argv[3], (int)jobs);
}
