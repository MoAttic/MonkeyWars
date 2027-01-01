/* SPDX-License-Identifier: GPL-3.0-or-later */
/* run_scenarios over a written checkout and ROM. The Host_Spawn, Host_Reap and Host_ReapAny linked
 * here answer for the runner under its time limit, so no program runs. Takes a work folder. */
#include "qcommon/com_json.h"
#include "tool_test.h"

#define main run_scenarios_main
#include "run_scenarios.c"
#undef main

enum { MOST_RUNS = 64, TEXT_ROOM = 16384 };

static struct {
    long process;
    int status;
    bool ended;
} spawned[MOST_RUNS];
static int spawn_count;
static int running;
static int most_running;
static bool extraction_fails;
static bool no_packs;
static bool nothing_starts;
static char last_words[4096];

static bool holds_pack(const char *path) {
    char text[16] = {0};
    FILE *file = fopen(path, "rb");
    if (file == nullptr)
        return false;
    const size_t read = fread(text, 1, sizeof text - 1, file);
    Test_Check(fclose(file) == 0, "the pack closes");
    return read == 7 && strcmp(text, "PK3MOCK") == 0;
}

/** The first start: the runner finds a ROM inbox and extracts the packs. */
static int extract(const char *user, FILE *out) {
    if (extraction_fails) {
        (void)fputs("no cartridge\n", out);
        return 1;
    }
    if (no_packs)
        return 0;
    char path[PATH_ROOM];
    path_to(path, "%s/games/ragewars", user);
    make_folders(path);
    path_to(path, "%s/games/ragewars/us-rev1.pk3", user);
    tool_test_text(path, "PK3MOCK");
    return 0;
}

/** A scenario run: it must find a link to a read only pack and no ROM. */
static int play(const char *user, const char *scenario, const char *report, FILE *out,
                FILE *errors) {
    char pack[PATH_ROOM];
    char inbox[PATH_ROOM];
    struct stat link;
    struct stat target;
    path_to(pack, "%s/games/ragewars/us-rev1.pk3", user);
    path_to(inbox, "%s/roms", user);
    Test_Check(lstat(pack, &link) == 0 && S_ISLNK(link.st_mode) && holds_pack(pack),
               "a run reads a link to the shared pack");
    Test_Check(stat(pack, &target) == 0 && (target.st_mode & 0222) == 0, "the pack is read only");
    Test_Check(!is_folder(inbox), "a run gets no ROM");
    if (strcmp(scenario, "fail-me") == 0) {
        (void)fputs("runner: scenario fail-me \"failed\"\n", errors);
        return 1;
    }
    (void)fputs("runner: scenario starts\nrng: step 600 00\ncapture: wrote menu 3 a.ppm\n"
                "console: runner: a\n",
                errors);
    if (strcmp(scenario, "long-line") == 0) { /* the later parts of one long line start as no line does */
        (void)fputs("runner: ", errors);
        for (int i = 0; i < 3 * LINE_ROOM; i++)
            (void)fputc('7', errors);
        (void)fputc('\n', errors);
    }
    if (strcmp(scenario, "refuse-me") == 0)
        (void)fputs("[warn] music refused\n", errors);
    if (report != nullptr)
        tool_test_text(report, "{\"ok\": true}");
    (void)fprintf(out, "  runner: scenario %s passed  \n", scenario);
    return 0;
}

long Host_Spawn(char *const arguments[], FILE *out, FILE *errors) {
    if (nothing_starts)
        return -1;
    Test_Check(strcmp(arguments[0], "timeout") == 0 && strcmp(arguments[2], "./runner") == 0,
               "the runner starts under its time limit");
    Test_Check(strcmp(getenv("SDL_VIDEODRIVER"), "offscreen") == 0 &&
                   strcmp(getenv("SDL_AUDIODRIVER"), "dummy") == 0,
               "no display and no sound device");
    const char *user = nullptr;
    const char *scenario = nullptr;
    const char *report = nullptr;
    size_t used = 0;
    for (int i = 1; arguments[i] != nullptr; i++) {
        used += (size_t)snprintf(last_words + used, sizeof last_words - used, "%s ", arguments[i]);
        Test_Check(used < sizeof last_words, "the words fit");
        Test_Check(strcmp(arguments[i], "--rom") != 0, "no run gets the ROM by name");
        if (strcmp(arguments[i], "--user-dir") == 0)
            user = arguments[i + 1];
        else if (strcmp(arguments[i], "--runner") == 0)
            scenario = arguments[i + 1];
        else if (strcmp(arguments[i], "--runner-report") == 0)
            report = arguments[i + 1];
    }
    Test_Check(user != nullptr && scenario != nullptr && spawn_count < MOST_RUNS, "a run");
    char inbox[PATH_ROOM];
    path_to(inbox, "%s/roms", user);
    Test_Check(!is_folder(inbox) || strstr(last_words, "--runner-steps owner=3 ") != nullptr,
               "the extraction waits for the Main Menu alone, no scenario script");
    spawned[spawn_count].process = 100 + spawn_count;
    spawned[spawn_count].ended = false;
    spawned[spawn_count].status =
        is_folder(inbox) ? extract(user, out) : play(user, scenario, report, out, errors);
    Test_Check(fflush(out) == 0 && fflush(errors) == 0, "the runner writes");
    running++;
    most_running = running > most_running ? running : most_running;
    return spawned[spawn_count++].process;
}

static int end_of(int at) {
    spawned[at].ended = true;
    running--;
    return spawned[at].status;
}

int Host_Reap(long process) {
    for (int i = 0; i < spawn_count; i++)
        if (spawned[i].process == process && !spawned[i].ended)
            return end_of(i);
    Test_Check(false, "a reap of a running process");
    return 127;
}

/* The newest run ends first, so no order of the starts is assumed. */
long Host_ReapAny(int *status) {
    for (int i = spawn_count - 1; i >= 0; i--)
        if (!spawned[i].ended) {
            *status = end_of(i);
            return spawned[i].process;
        }
    return -1;
}

static int status_of;
static char printed[TEXT_ROOM];
static char errors_printed[TEXT_ROOM];

static void read_file(const char *path, char text[TEXT_ROOM]) {
    FILE *file = fopen(path, "r");
    Test_Check(file != nullptr, path);
    text[fread(text, 1, TEXT_ROOM - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, path);
}

/** Runs the tool over the words, which end with a nullptr. */
static void run(const char *command, const char *const words[]) {
    char *argv[64] = {(char *)"run_scenarios", (char *)"checkout", (char *)command};
    int argc = 3;
    for (int i = 0; words[i] != nullptr; i++)
        argv[argc++] = (char *)words[i];
    spawn_count = running = most_running = 0;
    const int kept = dup(STDOUT_FILENO);
    FILE *out = fopen("out", "w");
    Test_Check(kept >= 0 && out != nullptr && fflush(stdout) == 0 &&
                   dup2(fileno(out), STDOUT_FILENO) >= 0,
               "the output is kept");
    tool_test_capture(run_scenarios_main, argc, argv, "errors", stderr, errors_printed,
                      sizeof errors_printed, &status_of);
    Test_Check(fflush(stdout) == 0 && dup2(kept, STDOUT_FILENO) >= 0 && close(kept) == 0 &&
                   fclose(out) == 0,
               "the output returns");
    read_file("out", printed);
}

#define PARALLEL(work, ...)                                                                        \
    run("parallel", (const char *const[]){"--runner", "./runner", "--rom", "fake.z64", "--work",   \
                                          work, "--run-root", "root", __VA_ARGS__, nullptr})
#define ONE(...)                                                                                   \
    run("one", (const char *const[]){"--run-root", "root", "--runner", "./runner", "--rom",        \
                                     "fake.z64", __VA_ARGS__, nullptr})

static const char *summary_of(const char *work) {
    static char text[TEXT_ROOM];
    char path[PATH_ROOM];
    path_to(path, "%s/parallel-summary.json", work);
    read_file(path, text);
    Com_Json *summary = Com_JsonParse(text, strlen(text));
    Test_Check(Com_JsonMember(summary, "scenarios") != nullptr, "the summary is JSON");
    Com_JsonFree(summary);
    return text;
}

static void says(const char *text, const char *part) {
    Test_Check(strstr(text, part) != nullptr, part);
}

static void key_of(const char *work, char key[KEY_ROOM]) {
    const char *found = strstr(summary_of(work), "\"cache_key\": \"");
    Test_Check(found != nullptr, "a cache key");
    memcpy(key, found + strlen("\"cache_key\": \""), KEY_ROOM - 1);
    key[KEY_ROOM - 1] = '\0';
}

/** The number of run folders of a scenario, or of all with an empty name. */
static int run_folders(const char *name) {
    DIR *folder = opendir("root/runs");
    Test_Check(folder != nullptr, "the run folders");
    int count = 0;
    for (struct dirent *entry = readdir(folder); entry != nullptr; entry = readdir(folder))
        count += entry->d_name[0] != '.' && strncmp(entry->d_name, name, strlen(name)) == 0;
    Test_Check(closedir(folder) == 0, "the run folders close");
    return count;
}

static void check_cache(void) {
    char first[KEY_ROOM];
    char other[KEY_ROOM];
    PARALLEL("work1", "--no-floors", "--jobs", "2", "--scenarios", "demo", "solo", "menus");
    Test_Check(status_of == 0, "three scenarios pass");
    Test_Check(spawn_count == 4 && most_running == 2, "one extraction, then two at once");
    says(printed, "extracted in");
    says(printed, "runner: scenario menus passed\n");
    says(printed, "3/3 passed");
    says(summary_of("work1"), "\"cache_extracted\": true");
    says(summary_of("work1"), "\"passed\": 3, \"failed\": 0");
    says(summary_of("work1"), "\"summary\": \"runner: scenario solo passed\"");
    Test_Check(is_file("work1/reports/menus.json") && is_file("work1/results/menus.log"),
               "a report and a log");
    Test_Check(run_folders("") == 0, "no passing run folder is kept");
    key_of("work1", first);

    PARALLEL("work2", "--no-floors", "--scenarios", "menus");
    Test_Check(status_of == 0 && spawn_count == 1, "the second run extracts nothing");
    says(printed, "cache hit");
    says(summary_of("work2"), "\"cache_extracted\": false");
    key_of("work2", other);
    Test_Check(strcmp(first, other) == 0, "the same inputs, the same key");

    Test_Check(rename("fake.z64", "moved.z64") == 0, "the ROM moves");
    run("parallel",
        (const char *const[]){"--runner", "./runner", "--rom", "moved.z64", "--work", "work 7",
                              "--run-root", "root", "--scenarios", "menus", nullptr});
    Test_Check(status_of == 0 && rename("moved.z64", "fake.z64") == 0, "the ROM returns");
    says(printed, "cache hit");
    says(summary_of("work 7"), "\"passed\": 1");

    tool_test_text("checkout/packaging/native/inst_export.c", "int version = 2;\n");
    PARALLEL("work3", "--scenarios", "menus");
    says(printed, "extracted in");
    key_of("work3", other);
    Test_Check(strcmp(first, other) != 0, "a packaging change, a new key");
    PARALLEL("work3", "--rebuild-cache", "--scenarios", "menus");
    Test_Check(status_of == 0 && spawn_count == 2, "a rebuild extracts again");
    says(printed, "extracted in");
}

static void check_words(void) {
    PARALLEL("work", "--scenarios", "menus", "--extra", "--runner-speed", "0");
    says(last_words, "180 ./runner --user-dir ");
    says(last_words, "--runner-speed 0 ");
    Test_Check(strstr(last_words, "--runner-floors") == nullptr, "no floors file, no floors");
    tool_test_text("checkout/tests/e2e/runner/fps-floors.txt", "menus 30\n");
    PARALLEL("work", "--scenarios", "menus");
    says(last_words, "--runner-floors checkout/tests/e2e/runner/fps-floors.txt");
    PARALLEL("work", "--no-floors", "--scenarios", "menus");
    Test_Check(strstr(last_words, "--runner-floors") == nullptr, "floors are switched off");
    PARALLEL("work", "--timeout", "45");
    Test_Check(status_of == 0 && spawn_count == 9 && most_running == 4,
               "the default scenarios, four at once");
    says(printed, "9/9 passed");
    says(last_words, "45 ./runner ");
    Test_Check(setenv("JOBS", "8", 1) == 0, "a wider host");
    PARALLEL("work", "--no-floors");
    Test_Check(status_of == 0 && most_running == 8, "as many at once as JOBS allows");
    Test_Check(setenv("JOBS", "2", 1) == 0, "a narrow share of a host");
    PARALLEL("work", "--no-floors");
    Test_Check(status_of == 0 && spawn_count == 9 && most_running == 2,
               "never more at once than JOBS allows");
    Test_Check(setenv("JOBS", "soon", 1) == 0, "a bad width");
    PARALLEL("work", "--no-floors");
    Test_Check(status_of == 2 && spawn_count == 0, "a JOBS that is no number is refused");
    says(errors_printed, "JOBS takes a number");
    Test_Check(unsetenv("JOBS") == 0, "the usual width");
}

static void check_failures(void) {
    PARALLEL("work4", "--jobs", "2", "--scenarios", "menus", "fail-me");
    Test_Check(status_of == 1, "a failing scenario exits 1");
    says(printed, "FAIL(rc=1)");
    says(errors_printed, "scenario fail-me \"failed\"");
    says(errors_printed, "run folder kept: ");
    says(summary_of("work4"), "\"passed\": 1, \"failed\": 1");
    says(summary_of("work4"), "scenario fail-me \\\"failed\\\"");
    Test_Check(run_folders("fail-me") == 1 && run_folders("menus") == 0,
               "the failed run folder alone is kept");

    ONE("--name", "solo", "--timeout", "20", "--", "--runner", "solo");
    Test_Check(status_of == 0 && run_folders("solo") == 0, "a passing run leaves no folder");
    says(printed, "runner: scenario solo passed");
    ONE("--name", "refuse-me", "--timeout", "20", "--", "--runner", "refuse-me");
    Test_Check(status_of == 1 && run_folders("refuse-me") == 1, "a refusal fails the run");
    says(errors_printed, "unexpected line on stderr: [warn] music refused\n");
    says(errors_printed, "folder kept: ");
    ONE("--name", "long-line", "--timeout", "20", "--", "--runner", "long-line");
    Test_Check(status_of == 0 && run_folders("long-line") == 0, "the lines of the runner pass");
    Test_Check(strstr(errors_printed, "unexpected line") == nullptr, "and none of them is named");

    PARALLEL("work5", "--rebuild-cache", "--scenarios", "menus");
    extraction_fails = true;
    PARALLEL("work5", "--rebuild-cache", "--scenarios", "menus");
    Test_Check(status_of == 1 && spawn_count == 1, "a failed extraction runs no scenario");
    says(errors_printed, "pack extraction failed (rc=1)");
    says(errors_printed, "no cartridge");
    extraction_fails = false;
    no_packs = true;
    PARALLEL("work5", "--scenarios", "menus");
    Test_Check(status_of == 1, "an extraction with no pack fails");
    says(errors_printed, "produced no .pk3 packs");
    no_packs = false;
    PARALLEL("work5", "--scenarios", "menus");
    nothing_starts = true;
    PARALLEL("work5", "--scenarios", "menus");
    Test_Check(status_of == 1, "a runner that does not start fails");
    says(printed, "FAIL(rc=127)");
    nothing_starts = false;
}

static void refused(const char *message) {
    Test_Check(status_of == 2 && spawn_count == 0, message);
    says(errors_printed, message);
}

static void check_command_line(void) {
    run("parallel", (const char *const[]){"--rom", "fake.z64", nullptr});
    refused("--runner is required");
    run("parallel", (const char *const[]){"--runner", "./runner", "--rom", "fake.z64", "--work",
                                          "work", nullptr});
    refused("--run-root is required");
    run("parallel", (const char *const[]){"--cache-dir", "cache", nullptr});
    refused("unknown option: --cache-dir");
    run("parallel", (const char *const[]){"--source-dir", "checkout", nullptr});
    refused("unknown option: --source-dir");
    run("parallel", (const char *const[]){"--runner", nullptr});
    refused("--runner needs a value");
    run("many", (const char *const[]){nullptr});
    refused("usage:");
    PARALLEL("work", "--extra", "--rom", "fake.z64");
    refused("--extra takes no --rom");
    PARALLEL("work", "--jobs", "0");
    refused("--jobs takes a number");
    PARALLEL("work", "--timeout", "soon");
    refused("--timeout takes seconds");
    ONE("--name", "x");
    refused("--timeout is required");
    ONE("--timeout", "20");
    refused("--name is required");
    ONE("--name", "x", "--timeout", "20", "--", "--user-dir=here");
    refused("a run takes no --user-dir=here");
    run("one", (const char *const[]){"--run-root", "root", "--runner", "./none", "--rom",
                                     "fake.z64", "--name", "x", "--timeout", "20", nullptr});
    refused("--runner names no program");
    run("one", (const char *const[]){"--run-root", "root", "--runner", "./runner", "--rom", "none",
                                     "--name", "x", "--timeout", "20", nullptr});
    refused("--rom names no file");
}

/** An empty root and a checkout with one packaging source. */
static void write_inputs(void) {
    static const char *const made[] = {"root",  "checkout", "work",  "work1", "work2",
                                       "work3", "work4",    "work5", "work 7"};
    for (size_t i = 0; i < sizeof made / sizeof *made; i++)
        remove_tree(made[i]);
    make_folders("checkout/packaging/native");
    make_folders("checkout/tests/e2e/runner");
    tool_test_text("checkout/packaging/native/inst_export.c", "int version = 1;\n");
    tool_test_text("fake.z64", "ROMDATA-1234");
    tool_test_text("runner", "not run\n");
    Test_Check(chmod("runner", 0755) == 0, "the runner is a program");
}

/** The set that a run with no names plays starts chickens in the arenas that once had none, and
 * walks the menus with them. */
static void check_standard_set(void) {
    static const char *const wanted[] = {"chickens-crossroads", "chickens-cathedral",
                                         "chickens-hopeless", "chickens-character-select"};
    for (size_t i = 0; i < sizeof wanted / sizeof *wanted; i++) {
        bool held = false;
        for (size_t k = 0; k < sizeof default_scenarios / sizeof *default_scenarios; k++)
            held = held || strcmp(default_scenarios[k], wanted[i]) == 0;
        Test_Check(held, wanted[i]);
    }
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0 && unsetenv("JOBS") == 0, "the work folder is entered");
    write_inputs();
    check_standard_set();
    check_cache();
    check_words();
    check_failures();
    check_command_line();
    return EXIT_SUCCESS;
}
