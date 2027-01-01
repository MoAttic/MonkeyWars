/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs MonkeyWars runner scenarios against one shared read only pack cache.
 *
 * Usage: run_scenarios CHECKOUT parallel --runner BIN --rom ROM --work DIR --run-root DIR
 *            [--floors FILE | --no-floors] [--rebuild-cache] [--jobs N] [--timeout SECONDS]
 *            [--scenarios NAME...] [--extra ARG...]
 *        run_scenarios CHECKOUT one --run-root DIR --runner BIN --rom ROM --name NAME
 *            --timeout SECONDS -- RUNNER_ARG...
 *
 * The ROM packs are extracted once into <run root>/pack-cache/<key>, set read only, and every run
 * links to them: a run never gets the ROM and never holds a .pk3 of its own. The key hashes the ROM
 * and the packaging/native sources of the checkout. Each run works in a fresh folder under
 * <run root>/runs, removed when it passed and kept when it failed.
 *
 * parallel writes <work>/parallel-summary.json, the reports and the logs, and exits 1 when any
 * scenario fails. one exits with the run's own status. A wrong command line exits 2.
 *
 * Without --jobs, parallel runs as many scenarios at once as JOBS says, or 4 when it is unset. */
#include "client/cl_runner_catalog.h"
#include "host_checked.h"
#include "host_run.h"
#include "qcommon/com_sha256.h"

#include <dirent.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum {
    PATH_ROOM = 4096,
    MOST_SCENARIOS = 256,
    MOST_EXTRA = 64,
    MOST_SOURCES = 512,
    LINE_ROOM = 1024,
    TAIL_LINES = 20,
    TAIL_ROOM = TAIL_LINES * LINE_ROOM,
    KEY_ROOM = 17,
};

static const char *const default_scenarios[] = {
    "4bot-demo-hopeless", "1p-hopeless", "2p-splitscreen-hopeless", "4p-splitscreen-hopeless",
    "menus",
    /* g_chickens 8: every chicken on a place of its
     * own, and none behind the menus. */
    "chickens-crossroads", "chickens-cathedral", "chickens-hopeless", "chickens-character-select"};

/* How the lines start that a passing run prints on stderr: the report of the runner itself, its
 * random record, the stills it was asked for and the answers of the console. Anything else there is
 * a warning or an error of the game and fails the run. */
static const char *const expected_lines[] = {"runner: ", "rng: step ", "capture: ", "console: "};

typedef struct {
    const char *runner, *rom, *work, *root, *floors, *name, *timeout;
    bool no_floors, rebuild;
    int jobs, widest;
    char *scenarios[MOST_SCENARIOS];
    int scenario_count;
    char *extra[MOST_EXTRA];
    int extra_count;
} Options;

typedef struct {
    char games[PATH_ROOM];
    char key[KEY_ROOM];
    bool extracted;
    double seconds;
} Pack;

typedef struct {
    const char *scenario;
    char folder[PATH_ROOM];
    long process;
    double started, seconds;
    int status;
} Run;

static int refuse(const char *what, const char *which) {
    (void)fprintf(stderr, "run_scenarios: %s%s\n", what, which);
    return 2;
}

[[gnu::format(printf, 2, 3)]] static void path_to(char out[PATH_ROOM], const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(out, PATH_ROOM, format, arguments);
    va_end(arguments);
    Host_Require(length >= 0 && length < PATH_ROOM, "the path fits");
}

static double now(void) {
    struct timespec time;
    Host_Require(clock_gettime(CLOCK_MONOTONIC, &time) == 0, "the clock reads");
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

static bool is_folder(const char *path) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISDIR(found.st_mode);
}

static bool is_file(const char *path) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISREG(found.st_mode);
}

static void make_folder(const char *path) {
    Host_Require(mkdir(path, 0755) == 0 || is_folder(path), path);
}

/** Makes a folder and each missing one above it. */
static void make_folders(const char *path) {
    char part[PATH_ROOM];
    path_to(part, "%s", path);
    for (char *slash = strchr(part + 1, '/'); slash != nullptr; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        make_folder(part);
        *slash = '/';
    }
    make_folder(part);
}

static int by_name(const void *one, const void *other) {
    return strcmp(one, other);
}

typedef char Name[PATH_ROOM / 4];

/** Adds every file below folder whose name ends in one of the endings, relative to top. */
static void find_files(const char *top, const char *below, const char *const endings[], Name *found,
                       int *count) {
    char folder[PATH_ROOM];
    path_to(folder, "%s%s%s", top, *below != '\0' ? "/" : "", below);
    DIR *open_folder = opendir(folder);
    Host_Require(open_folder != nullptr, folder);
    for (struct dirent *entry = readdir(open_folder); entry != nullptr;
         entry = readdir(open_folder)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char name[PATH_ROOM];
        char path[PATH_ROOM];
        path_to(name, "%s%s%s", below, *below != '\0' ? "/" : "", entry->d_name);
        path_to(path, "%s/%s", top, name);
        struct stat kind;
        Host_Require(lstat(path, &kind) == 0, path);
        if (S_ISDIR(kind.st_mode)) {
            find_files(top, name, endings, found, count);
            continue;
        }
        const size_t length = strlen(name);
        for (int i = 0; S_ISREG(kind.st_mode) && endings[i] != nullptr; i++) {
            const size_t ending = strlen(endings[i]);
            if (length < ending || strcmp(name + length - ending, endings[i]) != 0)
                continue;
            Host_Require(*count < MOST_SOURCES && length < sizeof(Name), "the file list fits");
            memcpy(found[(*count)++], name, length + 1);
            break;
        }
    }
    Host_Require(closedir(open_folder) == 0, folder);
}

/** Removes a file, a link or a folder with all it holds, read only folders too. */
static void remove_tree(const char *path) {
    struct stat found;
    if (lstat(path, &found) != 0)
        return;
    if (S_ISDIR(found.st_mode)) {
        Host_Require(chmod(path, found.st_mode | S_IRWXU) == 0, path);
        DIR *folder = opendir(path);
        Host_Require(folder != nullptr, path);
        for (struct dirent *entry = readdir(folder); entry != nullptr; entry = readdir(folder)) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                continue;
            char below[PATH_ROOM];
            path_to(below, "%s/%s", path, entry->d_name);
            remove_tree(below);
        }
        Host_Require(closedir(folder) == 0, path);
    }
    Host_Require(remove(path) == 0, path);
}

/** Takes the write permission of a folder and all it holds. */
static void set_read_only(const char *path) {
    struct stat found;
    Host_Require(lstat(path, &found) == 0, path);
    if (S_ISDIR(found.st_mode)) {
        DIR *folder = opendir(path);
        Host_Require(folder != nullptr, path);
        for (struct dirent *entry = readdir(folder); entry != nullptr; entry = readdir(folder)) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                continue;
            char below[PATH_ROOM];
            path_to(below, "%s/%s", path, entry->d_name);
            set_read_only(below);
        }
        Host_Require(closedir(folder) == 0, path);
    }
    Host_Require(chmod(path, found.st_mode & (mode_t) ~(S_IWUSR | S_IWGRP | S_IWOTH)) == 0, path);
}

static void digest_file(const char *path, char digest[65]) {
    FILE *file = fopen(path, "rb");
    Host_Require(file != nullptr, path);
    ComSHA256 state;
    static unsigned char part[65536];
    Com_SHA256Begin(&state);
    for (size_t read = fread(part, 1, sizeof part, file); read > 0;
         read = fread(part, 1, sizeof part, file))
        Com_SHA256Update(&state, part, read);
    Com_SHA256End(&state, digest);
    Host_Require(!ferror(file) && fclose(file) == 0, path);
}

/** The key of the packs: the ROM, then each packaging source with its name. */
static bool pack_key(const char *checkout, const char *rom, char key[KEY_ROOM]) {
    static const char *const endings[] = {".c", ".h", ".H", nullptr};
    static Name sources[MOST_SOURCES];
    char folder[PATH_ROOM];
    path_to(folder, "%s/packaging/native", checkout);
    if (!is_folder(folder))
        return false;
    int count = 0;
    find_files(folder, "", endings, sources, &count);
    qsort(sources, (size_t)count, sizeof *sources, by_name);
    ComSHA256 state;
    char digest[65];
    Com_SHA256Begin(&state);
    digest_file(rom, digest);
    Com_SHA256Update(&state, digest, sizeof digest);
    for (int i = 0; i < count; i++) {
        char path[PATH_ROOM];
        path_to(path, "%s/%s", folder, sources[i]);
        Com_SHA256Update(&state, sources[i], strlen(sources[i]) + 1);
        digest_file(path, digest);
        Com_SHA256Update(&state, digest, sizeof digest);
    }
    Com_SHA256End(&state, digest);
    memcpy(key, digest, KEY_ROOM - 1);
    key[KEY_ROOM - 1] = '\0';
    return true;
}

static void copy_file(const char *from, const char *to) {
    FILE *in = fopen(from, "rb");
    FILE *out = fopen(to, "wb");
    Host_Require(in != nullptr && out != nullptr, to);
    static unsigned char part[65536];
    for (size_t read = fread(part, 1, sizeof part, in); read > 0;
         read = fread(part, 1, sizeof part, in))
        Host_Require(fwrite(part, 1, read, out) == read, to);
    Host_Require(!ferror(in) && fclose(in) == 0 && fclose(out) == 0, to);
}

/** Starts the runner under its time limit, or -1. */
static long start_runner(const Options *options, char *const words[], int count, FILE *out,
                         FILE *errors) {
    static char *arguments[MOST_EXTRA + 16];
    Host_Require(count + 4 < (int)(sizeof arguments / sizeof *arguments), "the arguments fit");
    int used = 0;
    arguments[used++] = (char *)"timeout";
    arguments[used++] = (char *)options->timeout;
    arguments[used++] = (char *)options->runner;
    for (int i = 0; i < count; i++)
        arguments[used++] = words[i];
    arguments[used] = nullptr;
    return Host_Spawn(arguments, out, errors);
}

/** Extracts the packs of the ROM into entry. The roms inbox extracts them at startup, and a script
 * that only waits for the Main Menu then ends the run, so no scenario has to pass for the packs. */
static bool extract_pack(const Options *options, const char *entry) {
    static const char *const endings[] = {".pk3", nullptr};
    static Name packs[MOST_SOURCES];
    char staging[PATH_ROOM];
    char path[PATH_ROOM];
    char user[PATH_ROOM];
    char steps[32];
    (void)snprintf(steps, sizeof steps, "owner=%d", RUNNER_OWNER_MAIN_MENU);
    path_to(staging, "%s.tmp", entry);
    remove_tree(staging);
    path_to(path, "%s/user/roms", staging);
    make_folders(path);
    const char *slash = strrchr(options->rom, '/');
    path_to(path, "%s/user/roms/%s", staging, slash != nullptr ? slash + 1 : options->rom);
    copy_file(options->rom, path);
    path_to(user, "%s/user", staging);
    path_to(path, "%s/log", staging);
    char *const words[] = {(char *)"--runner",       (char *)"menus",
                           (char *)"--runner-steps", steps,
                           (char *)"--user-dir",     user};
    FILE *log = fopen(path, "w+");
    Host_Require(log != nullptr, path);
    const long process = start_runner(options, words, 6, log, log);
    const int status = process < 0 ? 127 : Host_Reap(process);
    if (status != 0) {
        (void)fprintf(stderr, "pack extraction failed (rc=%d):\n", status);
        char line[LINE_ROOM];
        Host_Require(fseek(log, 0, SEEK_SET) == 0, path);
        while (fgets(line, sizeof line, log) != nullptr)
            (void)fputs(line, stderr);
    }
    Host_Require(fclose(log) == 0, path);
    int count = 0;
    char games[PATH_ROOM];
    path_to(games, "%s/user/games", staging);
    if (status == 0 && is_folder(games))
        find_files(games, "", endings, packs, &count);
    if (count == 0) {
        if (status == 0)
            (void)fputs("pack extraction succeeded but produced no .pk3 packs\n", stderr);
        remove_tree(staging);
        return false;
    }
    /* Only the packs are published, in one rename, so a half made entry is never read. The entry
     * itself stays writable: a folder without write permission cannot move to a new parent. */
    char publish[PATH_ROOM];
    char published[PATH_ROOM];
    path_to(publish, "%s/entry", staging);
    path_to(published, "%s/games", publish);
    make_folder(publish);
    Host_Require(rename(games, published) == 0, published);
    set_read_only(published);
    remove_tree(entry);
    Host_Require(rename(publish, entry) == 0, entry);
    remove_tree(staging);
    return true;
}

/** Makes the shared packs of this ROM and checkout, once for all callers. */
static int lay_pack(const char *checkout, const Options *options, const char *root, Pack *pack) {
    if (!pack_key(checkout, options->rom, pack->key))
        return refuse("no packaging/native under ", checkout);
    char entry[PATH_ROOM];
    char lock[PATH_ROOM];
    path_to(entry, "%s/pack-cache/%s", root, pack->key);
    path_to(lock, "%s.lock", entry);
    path_to(pack->games, "%s/games", entry);
    const int held = open(lock, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
    struct flock whole = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    Host_Require(held >= 0 && fcntl(held, F_SETLKW, &whole) == 0, lock);
    if (options->rebuild)
        remove_tree(entry);
    pack->extracted = false;
    pack->seconds = 0;
    bool laid = true;
    if (!is_folder(pack->games)) {
        const double started = now();
        laid = extract_pack(options, entry);
        pack->seconds = now() - started;
        pack->extracted = laid;
    }
    Host_Require(close(held) == 0, lock);
    return laid ? 0 : 1;
}

/** Makes a fresh run folder whose user folder links to each shared pack. */
static void lay_run(const char *root, const Pack *pack, const char *name, char folder[PATH_ROOM]) {
    static const char *const endings[] = {".pk3", nullptr};
    static Name packs[MOST_SOURCES];
    path_to(folder, "%s/runs/%s.XXXXXX", root, name);
    Host_Require(mkdtemp(folder) != nullptr && chmod(folder, 0755) == 0, folder);
    char user[PATH_ROOM];
    path_to(user, "%s/user", folder);
    make_folder(user);
    int count = 0;
    find_files(pack->games, "", endings, packs, &count);
    for (int i = 0; i < count; i++) {
        char target[PATH_ROOM];
        char link[PATH_ROOM];
        char above[PATH_ROOM];
        path_to(target, "%s/%s", pack->games, packs[i]);
        path_to(link, "%s/games/%s", user, packs[i]);
        path_to(above, "%s", link);
        *strrchr(above, '/') = '\0';
        make_folders(above);
        Host_Require(symlink(target, link) == 0, link);
    }
}

/** A run takes no ROM and no user folder of the caller: it reads the shared packs. */
static const char *takes_packs(char *const words[], int count) {
    for (int i = 0; i < count; i++)
        if (strcmp(words[i], "--rom") == 0 || strncmp(words[i], "--rom=", 6) == 0 ||
            strcmp(words[i], "--user-dir") == 0 || strncmp(words[i], "--user-dir=", 11) == 0)
            return words[i];
    return nullptr;
}

static FILE *run_file(const char *folder, const char *name, const char *mode) {
    char path[PATH_ROOM];
    path_to(path, "%s/%s", folder, name);
    FILE *file = fopen(path, mode);
    Host_Require(file != nullptr, path);
    return file;
}

/** Starts one run with its output in <folder>/out and <folder>/err. */
static long start_run(const Options *options, const char *folder, char *const words[], int count) {
    static char *arguments[MOST_EXTRA + 12];
    char user[PATH_ROOM];
    path_to(user, "%s/user", folder);
    Host_Require(count + 3 < (int)(sizeof arguments / sizeof *arguments), "the arguments fit");
    arguments[0] = (char *)"--user-dir";
    arguments[1] = user;
    for (int i = 0; i < count; i++)
        arguments[i + 2] = words[i];
    FILE *out = run_file(folder, "out", "w");
    FILE *errors = run_file(folder, "err", "w");
    const long process = start_runner(options, arguments, count + 2, out, errors);
    Host_Require(fclose(out) == 0 && fclose(errors) == 0, folder);
    return process;
}

static bool is_expected(const char *line) {
    for (size_t i = 0; i < sizeof expected_lines / sizeof *expected_lines; i++)
        if (strncmp(line, expected_lines[i], strlen(expected_lines[i])) == 0)
            return true;
    return false;
}

/** True when the run wrote a warning or an error on stderr. Each one is named. */
static bool warned(const char *folder) {
    FILE *file = run_file(folder, "err", "r");
    char line[LINE_ROOM];
    bool found = false;
    bool starts = true; /* a line longer than the room comes in parts, and its start tells of all */
    while (fgets(line, sizeof line, file) != nullptr) {
        if (starts && !is_expected(line)) {
            (void)fprintf(stderr, "unexpected line on stderr: %.*s\n", (int)strcspn(line, "\n"), line);
            found = true;
        }
        starts = strchr(line, '\n') != nullptr;
    }
    Host_Require(!ferror(file) && fclose(file) == 0, folder);
    return found;
}

static int judged(const Run *run, int status) {
    return status == 0 && warned(run->folder) ? 1 : status;
}

static void copy_stream(const char *folder, const char *name, FILE *to) {
    FILE *file = run_file(folder, name, "r");
    char part[4096];
    for (size_t read = fread(part, 1, sizeof part, file); read > 0;
         read = fread(part, 1, sizeof part, file))
        Host_Require(fwrite(part, 1, read, to) == read, "the output is written");
    Host_Require(!ferror(file) && fclose(file) == 0, folder);
}

static int run_one(const char *checkout, const Options *options, const char *root) {
    const char *taken = takes_packs(options->extra, options->extra_count);
    if (taken != nullptr)
        return refuse("a run takes no ", taken);
    Pack pack;
    const int laid = lay_pack(checkout, options, root, &pack);
    if (laid != 0)
        return laid;
    Run run = {.scenario = options->name};
    lay_run(root, &pack, options->name, run.folder);
    (void)printf("run folder: %s\n", run.folder);
    Host_Require(fflush(stdout) == 0, "the output is written");
    run.process = start_run(options, run.folder, options->extra, options->extra_count);
    const int status = judged(&run, run.process < 0 ? 127 : Host_Reap(run.process));
    copy_stream(run.folder, "out", stdout);
    copy_stream(run.folder, "err", stderr);
    if (status == 0)
        remove_tree(run.folder);
    else
        (void)fprintf(stderr, "run failed (rc=%d), folder kept: %s\n", status, run.folder);
    return status;
}

static void json_text(FILE *out, const char *text) {
    (void)fputc('"', out);
    for (const unsigned char *at = (const unsigned char *)text; *at != '\0'; at++) {
        if (*at == '"' || *at == '\\')
            (void)fprintf(out, "\\%c", *at);
        else if (*at == '\n')
            (void)fputs("\\n", out);
        else if (*at < 0x20)
            (void)fprintf(out, "\\u%04x", *at);
        else
            (void)fputc(*at, out);
    }
    (void)fputc('"', out);
}

/** The last line of the log that names the runner, without the space around it, and the last lines
 * of a failed run. */
static void read_log(const char *path, char summary[LINE_ROOM], char tail[TAIL_ROOM]) {
    static char lines[TAIL_LINES][LINE_ROOM];
    FILE *file = fopen(path, "r");
    Host_Require(file != nullptr, path);
    int count = 0;
    summary[0] = '\0';
    while (fgets(lines[count % TAIL_LINES], LINE_ROOM, file) != nullptr) {
        const char *line = lines[count++ % TAIL_LINES];
        if (strstr(line, "runner:") == nullptr)
            continue;
        line += strspn(line, " \t");
        size_t length = strlen(line);
        while (length > 0 && strchr(" \t\r\n", line[length - 1]) != nullptr)
            length--;
        memcpy(summary, line, length);
        summary[length] = '\0';
    }
    Host_Require(!ferror(file) && fclose(file) == 0, path);
    size_t used = 0;
    tail[0] = '\0';
    for (int i = count > TAIL_LINES ? count - TAIL_LINES : 0; i < count; i++) {
        const size_t length = strlen(lines[i % TAIL_LINES]);
        memcpy(tail + used, lines[i % TAIL_LINES], length + 1);
        used += length;
    }
    while (used > 0 && tail[used - 1] == '\n')
        tail[--used] = '\0';
}

/** Writes the log of an ended run and its row of the summary, and removes a passing folder. */
static void end_run(const Options *options, const Run *run, FILE *rows) {
    char log[PATH_ROOM];
    char report[PATH_ROOM];
    static char summary[LINE_ROOM];
    static char tail[TAIL_ROOM];
    path_to(log, "%s/results/%s.log", options->work, run->scenario);
    path_to(report, "%s/reports/%s.json", options->work, run->scenario);
    FILE *out = fopen(log, "w");
    Host_Require(out != nullptr, log);
    copy_stream(run->folder, "out", out);
    copy_stream(run->folder, "err", out);
    Host_Require(fclose(out) == 0, log);
    read_log(log, summary, tail);
    char label[32];
    if (run->status == 0)
        (void)snprintf(label, sizeof label, "PASS");
    else
        (void)snprintf(label, sizeof label, "FAIL(rc=%d)", run->status);
    (void)printf("  %-12s %-26s %6.2fs  %s\n", label, run->scenario, run->seconds, summary);
    (void)fprintf(rows, "{\"scenario\": ");
    json_text(rows, run->scenario);
    (void)fprintf(rows, ", \"rc\": %d, \"seconds\": %.2f, \"report\": ", run->status, run->seconds);
    json_text(rows, report);
    (void)fputs(", \"summary\": ", rows);
    json_text(rows, summary);
    (void)fputs(", \"tail\": ", rows);
    json_text(rows, run->status == 0 ? "" : tail);
    (void)fputs(", \"run_folder\": ", rows);
    json_text(rows, run->status == 0 ? "" : run->folder);
    (void)fputc('}', rows);
    if (run->status == 0)
        remove_tree(run->folder);
    else
        (void)fprintf(stderr, "%s\nrun folder kept: %s\n", tail, run->folder);
}

static void start_scenario(const Options *options, const char *root, const Pack *pack, Run *run) {
    static char *words[MOST_EXTRA + 8];
    char report[PATH_ROOM];
    path_to(report, "%s/reports/%s.json", options->work, run->scenario);
    lay_run(root, pack, run->scenario, run->folder);
    int count = 0;
    words[count++] = (char *)"--runner";
    words[count++] = (char *)run->scenario;
    words[count++] = (char *)"--runner-report";
    words[count++] = report;
    if (options->floors != nullptr) {
        words[count++] = (char *)"--runner-floors";
        words[count++] = (char *)options->floors;
    }
    for (int i = 0; i < options->extra_count; i++)
        words[count++] = options->extra[i];
    run->started = now();
    run->process = start_run(options, run->folder, words, count);
}

/** Runs every scenario, at most jobs at once. */
static void run_all(const Options *options, const char *root, const Pack *pack, Run runs[],
                    int jobs) {
    int started = 0;
    int running = 0;
    while (started < options->scenario_count || running > 0) {
        while (started < options->scenario_count && running < jobs) {
            Run *run = &runs[started++];
            start_scenario(options, root, pack, run);
            if (run->process < 0)
                run->status = 127;
            else
                running++;
        }
        if (running == 0)
            continue;
        int status = 0;
        const long ended = Host_ReapAny(&status);
        Host_Require(ended > 0, "a run ends");
        for (int i = 0; i < started; i++) {
            if (runs[i].process != ended)
                continue;
            runs[i].seconds = now() - runs[i].started;
            runs[i].status = judged(&runs[i], status);
            runs[i].process = 0;
            running--;
            break;
        }
    }
}

static int run_parallel(const char *checkout, Options *options, const char *root) {
    const char *taken = takes_packs(options->extra, options->extra_count);
    if (taken != nullptr)
        return refuse("--extra takes no ", taken);
    const double started = now();
    make_folders(options->work);
    static char work[PATH_ROOM];
    Host_Require(realpath(options->work, work) != nullptr, options->work);
    options->work = work;
    Pack pack;
    const int laid = lay_pack(checkout, options, root, &pack);
    if (laid != 0)
        return laid;
    char games[PATH_ROOM];
    path_to(games, "%s", pack.games);
    if (pack.extracted)
        (void)printf("pack cache %s: extracted in %.2fs (%s)\n", pack.key, pack.seconds, games);
    else
        (void)printf("pack cache %s: cache hit (0.00s) (%s)\n", pack.key, games);
    Host_Require(fflush(stdout) == 0, "the output is written");

    static Run runs[MOST_SCENARIOS];
    for (int i = 0; i < options->scenario_count; i++)
        runs[i] = (Run){.scenario = options->scenarios[i]};
    int jobs = options->jobs;
    if (jobs == 0)
        jobs =
            options->scenario_count < options->widest ? options->scenario_count : options->widest;

    char results[PATH_ROOM];
    char reports[PATH_ROOM];
    char path[PATH_ROOM];
    path_to(results, "%s/results", options->work);
    path_to(reports, "%s/reports", options->work);
    remove_tree(results);
    make_folder(results);
    make_folder(reports);
    run_all(options, root, &pack, runs, jobs);

    FILE *rows = tmpfile();
    Host_Require(rows != nullptr, "a work file opens");
    int failed = 0;
    for (int i = 0; i < options->scenario_count; i++) {
        if (i > 0)
            (void)fputs(",\n  ", rows);
        end_run(options, &runs[i], rows);
        failed += runs[i].status != 0;
    }
    const double wall = now() - started;
    const int passed = options->scenario_count - failed;
    path_to(path, "%s/parallel-summary.json", options->work);
    FILE *summary = fopen(path, "w");
    Host_Require(summary != nullptr && fseek(rows, 0, SEEK_SET) == 0, path);
    (void)fprintf(summary,
                  "{\"cache_key\": \"%s\", \"cache_extracted\": %s, \"extract_seconds\": %.2f, "
                  "\"jobs\": %d, \"wall_seconds\": %.2f, \"passed\": %d, \"failed\": %d, "
                  "\"scenarios\": [\n  ",
                  pack.key, pack.extracted ? "true" : "false", pack.seconds, jobs, wall, passed,
                  failed);
    char part[4096];
    for (size_t read = fread(part, 1, sizeof part, rows); read > 0;
         read = fread(part, 1, sizeof part, rows))
        Host_Require(fwrite(part, 1, read, summary) == read, path);
    (void)fputs("\n]}\n", summary);
    Host_Require(!ferror(rows) && fclose(rows) == 0 && !ferror(summary) && fclose(summary) == 0,
                 path);
    (void)printf("parallel runner: %d/%d passed in %.2fs (jobs=%d)\n", passed,
                 options->scenario_count, wall, jobs);
    return failed == 0 ? 0 : 1;
}

/** A whole number from 1 to 86400, or 0. */
static int number_of(const char *text) {
    char *end = nullptr;
    const long number = strtol(text, &end, 10);
    return end != text && *end == '\0' && number > 0 && number <= 86400 ? (int)number : 0;
}

/** Where the value of an option that takes one goes, or nullptr. */
static const char **value_of(Options *options, const char *option, bool parallel,
                             const char **jobs) {
    if (strcmp(option, "--runner") == 0)
        return &options->runner;
    if (strcmp(option, "--rom") == 0)
        return &options->rom;
    if (strcmp(option, "--run-root") == 0)
        return &options->root;
    if (strcmp(option, "--timeout") == 0)
        return &options->timeout;
    if (!parallel)
        return strcmp(option, "--name") == 0 ? &options->name : nullptr;
    if (strcmp(option, "--work") == 0)
        return &options->work;
    if (strcmp(option, "--floors") == 0)
        return &options->floors;
    return strcmp(option, "--jobs") == 0 ? jobs : nullptr;
}

static int read_options(int argc, char **argv, bool parallel, Options *options) {
    const char *jobs = nullptr;
    int i = 3;
    while (i < argc) {
        const char *option = argv[i++];
        const char **value = value_of(options, option, parallel, &jobs);
        if (value != nullptr) {
            if (i >= argc)
                return refuse(option, " needs a value");
            *value = argv[i++];
        } else if (parallel && strcmp(option, "--no-floors") == 0) {
            options->no_floors = true;
        } else if (parallel && strcmp(option, "--rebuild-cache") == 0) {
            options->rebuild = true;
        } else if (parallel && strcmp(option, "--scenarios") == 0) {
            while (i < argc && strncmp(argv[i], "--", 2) != 0) {
                if (options->scenario_count >= MOST_SCENARIOS)
                    return refuse("too many scenarios", "");
                options->scenarios[options->scenario_count++] = argv[i++];
            }
        } else if (strcmp(option, parallel ? "--extra" : "--") == 0) {
            while (i < argc) {
                if (options->extra_count >= MOST_EXTRA)
                    return refuse("too many runner arguments", "");
                options->extra[options->extra_count++] = argv[i++];
            }
        } else {
            return refuse("unknown option: ", option);
        }
    }
    if (options->runner == nullptr)
        return refuse("--runner is required", "");
    if (options->rom == nullptr)
        return refuse("--rom is required", "");
    if (options->root == nullptr)
        return refuse("--run-root is required", "");
    if (parallel && options->work == nullptr)
        return refuse("--work is required", "");
    if (!parallel && options->name == nullptr)
        return refuse("--name is required", "");
    if (options->timeout == nullptr) {
        if (!parallel)
            return refuse("--timeout is required", "");
        options->timeout = "180";
    }
    if (number_of(options->timeout) == 0)
        return refuse("--timeout takes seconds, not ", options->timeout);
    if (jobs != nullptr && (options->jobs = number_of(jobs)) == 0)
        return refuse("--jobs takes a number, not ", jobs);
    options->widest = 4;
    const char *wide = getenv("JOBS");
    if (parallel && jobs == nullptr && wide != nullptr && *wide != '\0') {
        const int number = number_of(wide);
        if (number == 0)
            return refuse("JOBS takes a number, not ", wide);
        options->widest = number;
    }
    if (access(options->runner, X_OK) != 0 || !is_file(options->runner))
        return refuse("--runner names no program: ", options->runner);
    if (!is_file(options->rom))
        return refuse("--rom names no file: ", options->rom);
    return 0;
}

int main(int argc, char **argv) {
    static Options options;
    options = (Options){0};
    const bool parallel = argc > 2 && strcmp(argv[2], "parallel") == 0;
    if (!parallel && (argc <= 2 || strcmp(argv[2], "one") != 0))
        return refuse("usage: run_scenarios CHECKOUT parallel|one OPTIONS", "");
    const int read = read_options(argc, argv, parallel, &options);
    if (read != 0)
        return read;
    const char *checkout = argv[1];
    static char floors[PATH_ROOM];
    if (parallel && options.floors == nullptr) {
        path_to(floors, "%s/tests/e2e/runner/fps-floors.txt", checkout);
        if (is_file(floors))
            options.floors = floors;
    }
    if (options.no_floors)
        options.floors = nullptr;
    if (options.scenario_count == 0)
        for (size_t i = 0; i < sizeof default_scenarios / sizeof *default_scenarios; i++)
            options.scenarios[options.scenario_count++] = (char *)default_scenarios[i];
    Host_Require(setenv("SDL_VIDEODRIVER", "offscreen", 1) == 0 &&
                     setenv("SDL_AUDIODRIVER", "dummy", 1) == 0,
                 "the runner's environment");
    /* The physical path, so that the pack links stay valid from any folder. */
    static char root[PATH_ROOM];
    char folder[PATH_ROOM];
    path_to(folder, "%s/runs", options.root);
    make_folders(folder);
    path_to(folder, "%s/pack-cache", options.root);
    make_folder(folder);
    Host_Require(realpath(options.root, root) != nullptr, options.root);
    return parallel ? run_parallel(checkout, &options, root) : run_one(checkout, &options, root);
}
