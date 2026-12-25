/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_process.h"
#include "sys/sys_thread.h"
#include "test_check.h"

#include <signal.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

/* The stderr session log over memory files. A game process starts the log and a helper that inherits stderr, the way a
 * sanitizer's symbolizer or the crash helper does. The helper lives until the test sends it a byte, writes one last
 * line and ends. */

enum { TEXT_MAX = 131072, FLOOD_LINES = 1200 };

/** The memory files and the hold pipe of one run. */
typedef struct {
    int log;     /* The session log. */
    int console; /* What the game's own stderr was before the log started. */
    int hold[2]; /* The helper lives until a byte comes. */
} Run;

/**
 * Makes the files and the pipe of a run.
 *
 * @param run Receives the descriptors.
 */
static void run_open(Run *run) {
    run->log = memfd_create("session-log", 0);
    run->console = memfd_create("console", 0);
    Test_Check(run->log >= 0 && run->console >= 0 && pipe(run->hold) == 0, "the run's files open");
}

/**
 * Reads a memory file from its start.
 *
 * @param fd The file.
 * @param text Receives the text, TEXT_MAX bytes.
 */
static void read_text(int fd, char *text) {
    const ssize_t got = pread(fd, text, TEXT_MAX - 1, 0);
    Test_Check(got >= 0, "the file reads back");
    text[got] = '\0';
}

/**
 * The game process: starts the log, writes, starts the helper, writes more and ends.
 *
 * @param run The run's descriptors.
 * @param dies True to die by a signal, false to exit.
 */
static void game_main(const Run *run, bool dies) {
    alarm(5); /* A game that hangs at exit dies here and fails the test. */
    dup2(run->console, STDERR_FILENO);
    char path[64];
    (void)snprintf(path, sizeof path, "/proc/self/fd/%d", run->log);
    Sys_TeeStderr(path);
    (void)fprintf(stderr, "first line\n");
    const pid_t helper = fork();
    if (!helper) {
        alarm(8);
        char byte;
        const bool released = read(run->hold[0], &byte, 1) == 1;
        (void)signal(SIGPIPE, SIG_IGN);
        (void)fprintf(stderr, released ? "helper line\n" : "helper failed\n");
        _exit(0);
    }
    if (helper < 0)
        _exit(2);
    for (int i = 0; i < FLOOD_LINES; ++i)
        (void)fprintf(stderr, "flood %d of a pipe's worth of text at the end of the game\n", i);
    (void)fprintf(stderr, "last line\n");
    if (dies)
        (void)raise(SIGKILL);
    exit(0);
}

/**
 * Runs a game to its end while its helper still lives.
 *
 * @param run The run's descriptors.
 * @param dies True for a game that dies by a signal.
 * @return The game's wait status.
 */
static int run_game(const Run *run, bool dies) {
    const pid_t game = fork();
    Test_Check(game >= 0, "the game starts");
    if (!game)
        game_main(run, dies);
    int status = 0;
    Test_Check(waitpid(game, &status, 0) == game, "the game is reaped");
    return status;
}

/**
 * Lets the helper write its line and closes the run's descriptors but the log.
 *
 * @param run The run's descriptors.
 */
static void release_helper(const Run *run) {
    Test_Check(write(run->hold[1], "r", 1) == 1, "the helper is released");
    close(run->hold[0]);
    close(run->hold[1]);
    close(run->console);
}

/** A game that exits ends at once with a whole log, although the helper still holds stderr. */
static void test_exit_ignores_helper(void) {
    static char log[TEXT_MAX], console[TEXT_MAX];
    Run run;
    run_open(&run);
    const int status = run_game(&run, false);
    Test_Check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the game exits while a helper holds stderr");
    read_text(run.log, log);
    read_text(run.console, console);
    Test_Check(strncmp(log, "first line\n", 11) == 0, "the log starts with the first line");
    Test_Check(strstr(log, "flood 0 of") != NULL && strstr(log, "flood 1199 of") != NULL, "the log holds the flood");
    Test_Check(strlen(log) > 10 && strcmp(log + strlen(log) - 10, "last line\n") == 0, "the log ends with the last line");
    Test_Check(strcmp(log, console) == 0, "the original stderr got the same text");
    release_helper(&run);
    close(run.log);
}

/** A game that dies leaves the log running, so the crash helper's line reaches it. */
static void test_death_keeps_helper_lines(void) {
    static char log[TEXT_MAX];
    Run run;
    int done[2];
    run_open(&run);
    Test_Check(pipe(done) == 0, "the end pipe opens");
    const int status = run_game(&run, true);
    Test_Check(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "the game dies");
    close(done[1]);
    release_helper(&run);
    /* The log child and the helper hold copies of the end pipe: it closes when both ended. */
    char byte;
    Test_Check(read(done[0], &byte, 1) == 0, "the helper and the log end");
    read_text(run.log, log);
    Test_Check(strstr(log, "last line\n") != NULL, "the log holds the game's last line");
    Test_Check(strstr(log, "helper line\n") != NULL, "the log holds the line written after the game died");
    close(done[0]);
    close(run.log);
}

/** A sleep lasts to its deadline at both rates, and a quit signal ends a long one at once. */
static void test_sleep_and_wake(void) {
    static const uint64_t rates[] = {984, 37};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        const uint64_t deadline = Sys_ThreadClock() + 1000000000u / rates[i];
        Sys_SleepUntil(deadline);
        Test_Check(Sys_ThreadClock() >= deadline, "the sleep reaches its deadline");
    }
    Sys_SleepUntil(0);
    Test_Check(Sys_WakeInstall() == 0 && Sys_WakeFd() >= 0 && !Sys_WakeRequested(), "the wake installs");
    Test_Check(raise(SIGTERM) == 0 && Sys_WakeRequested(), "a quit signal asks for the quit");
    const uint64_t start = Sys_ThreadClock();
    Sys_SleepUntil(UINT64_MAX);
    Test_Check(Sys_ThreadClock() - start < 1000000000u, "an asked quit ends the longest sleep");
    Sys_WakeReset();
    Test_Check(Sys_WakeFd() == -1 && !Sys_WakeRequested(), "reset closes the wake");
    Sys_TeeStderr(NULL);
    Sys_TeeStderr("");
    Test_Check(!Sys_Traced(), "no debugger holds the test");
}

/**
 * Runs the sleeps and both ends of a game's session log.
 *
 * @return 0 when every check passed.
 */
int main(void) {
    test_sleep_and_wake();
    test_exit_ignores_helper();
    test_death_keeps_helper_lines();
    return 0;
}
