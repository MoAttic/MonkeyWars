/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The processor time gate of the unit and install tests, the C form of MoTech's
 * ci/unit-duration-gate.sh.
 *
 *   unit_duration_gate BUILD_DIR [EXCEPTIONS_FILE]
 *
 * Each test labelled unit or install runs alone, and the user plus system time of the whole test
 * program, setup and teardown included, must stay within 100 ms. A test that is over runs again, up
 * to three times, and fails when no run is within. Wall time never fails the gate. It is printed as
 * a hint, and the TIMEOUT of CTest ends a test that hangs. A test that fails also fails the gate.
 *
 * The exceptions file names one slow test a line, with # comments. It only shrinks: a name that is
 * no test, or a test that is within 100 ms in three runs, fails the gate until its line is gone.
 * MonkeyWars keeps none. */
#include "host_checked.h"
#include "host_run.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { LIMIT_MS = 100, TRIES = 3, TEST_ROOM = 16384, NAME_ROOM = 192, TEXT_ROOM = 4096 };
/** What one test showed over its runs. */
typedef enum { UNSEEN, WITHIN, OVER, BROKEN, NO_RESULT } Seen;

static char tests[TEST_ROOM][NAME_ROOM];
static bool excepted[TEST_ROOM];
static int test_count;
static char log_path[TEXT_ROOM];
static char junit_path[TEXT_ROOM];

static int refuse(const char *why, const char *what) {
    (void)fprintf(stderr, "unit-duration-gate: %s%s\n", why, what);
    return 1;
}

/** Runs a program to its end and answers its exit status. */
static int run(char *const arguments[], FILE *out, FILE *errors) {
    const long process = Host_Spawn(arguments, out, errors);
    if (process < 0)
        return 127;
    int status = Host_Reap(process);
    while (status < 0)
        status = Host_Reap(process);
    return status;
}

/** Runs a program with its output in the log. Gives the processor time of it and of every child it
 * waited for, and answers its exit status, 127 when the program or its time cannot be had. */
static int meter(char *const arguments[], long *ms) {
    FILE *log = fopen(log_path, "w");
    if (log == NULL)
        return 127;
    const long before = Host_ChildrenMs();
    const int status = run(arguments, log, log);
    const long after = Host_ChildrenMs();
    *ms = after - before;
    return fclose(log) == 0 && before >= 0 && after >= 0 ? status : 127;
}

static void print_log(void) {
    FILE *log = fopen(log_path, "r");
    if (log == NULL)
        return;
    for (int byte = fgetc(log); byte != EOF; byte = fgetc(log))
        (void)fputc(byte, stderr);
    Host_Require(fclose(log) == 0, "the log closes");
}

/** The wall time in ms that the result file of a run holds, or a negative number without one. */
static long wall_ms(void) {
    FILE *junit = fopen(junit_path, "r");
    if (junit == NULL)
        return -1;
    char line[TEXT_ROOM];
    long wall = -1;
    while (wall < 0 && fgets(line, sizeof line, junit) != NULL) {
        const char *entry = strstr(line, "<testcase ");
        const char *time = entry == NULL ? NULL : strstr(entry, " time=\"");
        if (time != NULL)
            wall = (long)(strtod(time + strlen(" time=\""), NULL) * 1000.0 + 0.5);
    }
    Host_Require(fclose(junit) == 0, "the result file closes");
    return wall;
}

static int find_test(const char *name) {
    for (int at = 0; at < test_count; at++)
        if (strcmp(tests[at], name) == 0)
            return at;
    return -1;
}

/** Takes the names of the listing that ctest -N prints, without the disabled tests. */
static bool read_listing(FILE *listing) {
    char line[TEXT_ROOM];
    test_count = 0;
    while (fgets(line, sizeof line, listing) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        const char *at = line + strspn(line, " ");
        if (strncmp(at, "Test ", 5) != 0)
            continue;
        at += 4;
        at += strspn(at, " ");
        if (*at++ != '#')
            continue;
        at += strspn(at, "0123456789");
        if (strncmp(at, ": ", 2) != 0)
            continue;
        at += 2;
        const size_t length = strlen(at);
        const char *disabled = " (Disabled)";
        if (length >= strlen(disabled) && strcmp(at + length - strlen(disabled), disabled) == 0)
            continue;
        if (test_count == TEST_ROOM || length >= NAME_ROOM)
            return false;
        memcpy(tests[test_count], at, length + 1);
        excepted[test_count++] = false;
    }
    return true;
}

static int list_tests(char *build) {
    FILE *listing = tmpfile();
    if (listing == NULL)
        return refuse("no temporary file", "");
    char *arguments[] = {"ctest", "--test-dir",         build, "-N",
                         "-L",    "^(unit|install)$", NULL};
    int result = 0;
    if (run(arguments, listing, NULL) != 0 || fseek(listing, 0, SEEK_SET) != 0)
        result = refuse("ctest cannot list ", build);
    else if (!read_listing(listing))
        result = refuse("too many tests or too long a name in ", build);
    else if (test_count == 0)
        result = refuse("no unit or install test in ", build);
    Host_Require(fclose(listing) == 0, "the listing closes");
    return result;
}

static int read_exceptions(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL)
        return refuse("not a file: ", path);
    char line[TEXT_ROOM];
    int result = 0;
    while (result == 0 && fgets(line, sizeof line, file) != NULL) {
        line[strcspn(line, "#\n")] = '\0';
        char *save = NULL;
        const char *name = strtok_r(line, " \t", &save);
        if (name == NULL)
            continue;
        const int at = find_test(name);
        const bool more = strtok_r(NULL, " \t", &save) != NULL;
        const bool twice = at >= 0 && excepted[at];
        if (more || twice)
            result = refuse("not one test name a line, each once: ", path);
        else if (at < 0)
            result = refuse("the exceptions name no such test: ", name);
        else
            excepted[at] = true;
    }
    Host_Require(fclose(file) == 0, "the exceptions close");
    return result;
}

/** The ctest pattern that matches one name and no other. */
static void pattern_of(const char *name, char pattern[2 * NAME_ROOM + 3]) {
    size_t length = 0;
    pattern[length++] = '^';
    for (; *name != '\0'; name++) {
        if (strchr("[]\\.*^$+?()|", *name) != NULL)
            pattern[length++] = '\\';
        pattern[length++] = *name;
    }
    pattern[length++] = '$';
    pattern[length] = '\0';
}

/** Runs one test until it shows the wanted result, three times at most. */
static Seen measure(char *build, const char *name, Seen want, long *cpu, long *wall) {
    char pattern[2 * NAME_ROOM + 3];
    pattern_of(name, pattern);
    char *test[] = {"ctest",  "--test-dir",          build,          "-R",
                    pattern,  "--no-tests=error",    "--output-on-failure",
                    "--output-junit", junit_path,    NULL};
    char *list[] = {"ctest", "--test-dir", build, "-N", "-R", pattern, NULL};
    Seen seen = UNSEEN;
    for (int attempt = 0; seen != want && attempt < TRIES; attempt++) {
        (void)unlink(junit_path);
        long ran = 0;
        if (meter(test, &ran) != 0) {
            print_log();
            return BROKEN;
        }
        *wall = wall_ms();
        if (*wall < 0)
            return NO_RESULT;
        /* ctest costs processor time too: a listing of the same test costs what the run cost
         * without the test. */
        long listed = 0;
        if (meter(list, &listed) != 0) {
            print_log();
            return BROKEN;
        }
        *cpu = ran - listed;
        seen = *cpu <= LIMIT_MS ? WITHIN : OVER;
    }
    return seen;
}

static int gate(char *build, const char *exceptions) {
    int result = list_tests(build);
    if (result == 0 && exceptions != NULL)
        result = read_exceptions(exceptions);
    if (result != 0)
        return result;
    int failed = 0;
    int excepted_count = 0;
    for (int at = 0; at < test_count; at++) {
        const char *name = tests[at];
        /* A test must show one run within the limit. An excepted test must show one run over. */
        const Seen want = excepted[at] ? OVER : WITHIN;
        excepted_count += excepted[at] ? 1 : 0;
        long cpu = 0;
        long wall = 0;
        const Seen seen = measure(build, name, want, &cpu, &wall);
        if (seen == NO_RESULT)
            return refuse("its run reported no result: ", name);
        if (seen == BROKEN) {
            (void)fprintf(stderr, "unit-duration-gate: FAIL %s: the test itself failed\n", name);
        } else if (seen != want && want == WITHIN) {
            (void)fprintf(stderr,
                          "unit-duration-gate: FAIL %s: %ld ms of CPU alone, the limit is %d ms\n",
                          name, cpu, LIMIT_MS);
        } else if (seen != want) {
            (void)fprintf(stderr,
                          "unit-duration-gate: FAIL %s is within %d ms, remove it from %s\n", name,
                          LIMIT_MS, exceptions);
        } else {
            if (want == WITHIN && wall > LIMIT_MS)
                (void)printf("unit-duration-gate: hint: %s took %ld ms of wall time with %ld ms of "
                             "CPU, look for an unmocked wait\n",
                             name, wall, cpu);
            continue;
        }
        failed++;
    }
    if (failed != 0) {
        (void)fprintf(stderr, "unit-duration-gate: FAIL %d of %d tests\n", failed, test_count);
        return 1;
    }
    (void)printf("unit-duration-gate: ok, %d tests, %d excepted\n", test_count, excepted_count);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 && argc != 3)
        return refuse("usage: unit_duration_gate BUILD_DIR [EXCEPTIONS_FILE]", "");
    const char *temporary = getenv("TMPDIR");
    char work[TEXT_ROOM / 2];
    const int length = snprintf(work, sizeof work, "%s/unit-duration-gate.XXXXXX",
                                temporary != NULL && *temporary != '\0' ? temporary : "/tmp");
    if (length < 0 || (size_t)length >= sizeof work || mkdtemp(work) == NULL)
        return refuse("no work folder", "");
    Host_Require(Com_Format(log_path, sizeof log_path, "%s/log", work), "the log has a path");
    Host_Require(Com_Format(junit_path, sizeof junit_path, "%s/junit.xml", work),
                 "the result file has a path");
    const int result = gate(argv[1], argc == 3 ? argv[2] : NULL);
    (void)unlink(log_path);
    (void)unlink(junit_path);
    (void)rmdir(work);
    return result;
}
