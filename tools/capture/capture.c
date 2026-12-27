/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Records one clip of MonkeyWars in a session of its own. Arcade starts the game as it does for a
 * person, TestBench records that session and Arcade ends it. This tool starts no game, compositor,
 * sound sink or recorder.
 *
 * Usage: capture
 *
 * Environment, all required:
 *   MW_SESSION_CMD   the Arcade command, which creates and deletes the session
 *   MW_RECORDER_CMD  the TestBench command, which records it
 *   MW_PERSON        the person whose Arcade runs the game
 *   MW_ADDRESS       the address of that Arcade guest
 *   MW_INTO          an existing folder for the clip, on the guest too and writable there
 *   MW_SECONDS       the length of the clip
 *   MW_WIDTH         its width
 *   MW_HEIGHT        its height
 *   MW_RATE          its pictures a second
 *   MW_SOUND         true records the sound, false does not
 *
 * Two recordings can run at once. Give each its own MW_INTO. */
#include "host_checked.h"
#include "host_run.h"

#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { ANSWER_ROOM = 65536 };

static volatile sig_atomic_t caught;

static void note(int signal_number) {
    if (caught == 0)
        caught = signal_number;
}

/** Sets what a hangup, an interrupt and an end request do. They interrupt a wait. */
static void on_stop_signals(void (*handler)(int)) {
    struct sigaction action = {0};
    action.sa_handler = handler;
    (void)sigemptyset(&action.sa_mask);
    (void)sigaction(SIGHUP, &action, nullptr);
    (void)sigaction(SIGINT, &action, nullptr);
    (void)sigaction(SIGTERM, &action, nullptr);
}

enum { SESSIONS, RECORDER, PERSON, ADDRESS, INTO, SECONDS, WIDTH, HEIGHT, RATE, SOUND, SETTINGS };

/** Reads every setting. False, with the first one that is missing named, when one is not set. */
static bool read_settings(char *values[SETTINGS]) {
    static const char *const names[SETTINGS] = {
        "MW_SESSION_CMD", "MW_RECORDER_CMD", "MW_PERSON", "MW_ADDRESS", "MW_INTO",
        "MW_SECONDS",     "MW_WIDTH",        "MW_HEIGHT", "MW_RATE",    "MW_SOUND"};
    for (int i = 0; i < SETTINGS; i++) {
        values[i] = getenv(names[i]);
        if (values[i] == nullptr || *values[i] == '\0') {
            (void)fprintf(stderr, "capture: %s is not set\n", names[i]);
            return false;
        }
    }
    return true;
}

/** Waits for the recorder, and ends it when this tool is asked to end. */
static int finished(long recorder) {
    bool stopped = false;
    int status = -1;
    while (status < 0) {
        if (caught != 0 && !stopped) {
            Host_Stop(recorder);
            stopped = true;
        }
        status = Host_Reap(recorder);
    }
    return status;
}

/** Runs the recorder and judges its answer. */
static int record(char *const arguments[]) {
    static char answer[ANSWER_ROOM];
    FILE *out = tmpfile();
    if (out == nullptr)
        return EXIT_FAILURE;
    const long recorder = Host_Spawn(arguments, out, nullptr);
    int status = recorder < 0 ? 127 : finished(recorder);
    const size_t length =
        fseek(out, 0, SEEK_SET) == 0 ? fread(answer, 1, sizeof answer - 1, out) : 0;
    answer[length] = '\0';
    Host_Require(fclose(out) == 0, "the file closes");
    if (caught != 0)
        return status;
    (void)fputs(answer, stdout);
    /* TestBench also answers success when it recorded nothing: only the take says whether there is
     * a clip. */
    if (status == 0 && strstr(answer, "\"Status\":\"Recorded\"") == nullptr) {
        (void)fputs("capture: nothing was recorded\n", stderr);
        status = EXIT_FAILURE;
    }
    return status;
}

int main(int argc, char **argv) {
    (void)argv;
    if (argc != 1) {
        (void)fputs("capture: usage: capture\n", stderr);
        return 2;
    }
    char *values[SETTINGS];
    if (!read_settings(values))
        return 2;
    char *person = values[PERSON];
    /* The session is named here, so that it can be ended also after a call that was cut. */
    char session[64];
    Host_Require(Com_Format(session, sizeof session, "mw-capture-%lld-%ld",
                            (long long)time(nullptr), (long)getpid()),
                 "the text fits its buffer");
    char *const create[] = {values[SESSIONS],
                            (char *)"Session",
                            (char *)"Create",
                            (char *)"--App",
                            (char *)"monkeywars",
                            (char *)"--Person",
                            person,
                            (char *)"--Subject.Person",
                            person,
                            (char *)"--Subject.Session",
                            session,
                            nullptr};
    char *const recording[] = {values[RECORDER],
                               (char *)"Recording",
                               (char *)"Create",
                               (char *)"--Address",
                               values[ADDRESS],
                               (char *)"--Hop",
                               (char *)"Compositor",
                               (char *)"--Into",
                               values[INTO],
                               (char *)"--Seconds",
                               values[SECONDS],
                               (char *)"--Size.Width",
                               values[WIDTH],
                               (char *)"--Size.Height",
                               values[HEIGHT],
                               (char *)"--Rate",
                               values[RATE],
                               (char *)"--Sound",
                               values[SOUND],
                               (char *)"--Session.Person",
                               person,
                               (char *)"--Session.Session",
                               session,
                               (char *)"--output=json",
                               nullptr};
    char *const delete_session[] = {
        values[SESSIONS], (char *)"Session",           (char *)"Delete", (char *)"--Subject.Person",
        person,           (char *)"--Subject.Session", session,          nullptr};
    caught = 0;
    on_stop_signals(note);
    Host_Require(fflush(stdout) == 0, "the output is flushed");
    const bool created = Host_Run(create, stdout, nullptr);
    int status = created ? EXIT_SUCCESS : EXIT_FAILURE;
    if (created && caught == 0)
        status = record(recording);
    if (caught != 0)
        status = 128 + caught;
    on_stop_signals(SIG_IGN);
    Host_Require(fflush(stdout) == 0, "the output is flushed");
    /* A refused Create leaves no session, so only one that was made is reported as left behind. */
    if (!Host_Run(delete_session, stdout, nullptr) && created) {
        (void)fprintf(stderr, "capture: session %s was not deleted\n", session);
        if (status == EXIT_SUCCESS)
            status = EXIT_FAILURE;
    }
    on_stop_signals(SIG_DFL);
    return status;
}
