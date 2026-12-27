/* SPDX-License-Identifier: GPL-3.0-or-later */
/* capture and walkthrough over stand-in commands: the calls capture makes, and that its session is
 * deleted when the recording fails or the tool is asked to end. The Host functions linked here
 * answer for the commands, so nothing starts and nothing records. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#include <signal.h>
#include <stdlib.h>

#define main capture_main
#include "capture.c"
#undef main

#define main walkthrough_main
#include "walkthrough.c"
#undef main

typedef enum { GOOD, REFUSED, GONE, EARLY_END, DENIED, KEPT, NOTHING } Case;

static Case playing;
static char calls[4096];
/* What the walkthrough asked to become. */
static char started[2048];
static bool stopped;
static bool raised;

static void log_words(char *const arguments[]) {
    for (int i = 0; arguments[i] != nullptr; i++) {
        const size_t used = strlen(calls);
        Test_Check(Com_Format(calls + used, sizeof calls - used, "%s%c", arguments[i],
                              arguments[i + 1] != nullptr ? ' ' : '\n'),
                   "the text fits its buffer");
    }
}

void Host_Replace(char *const arguments[]) {
    for (int i = 1; arguments[i] != nullptr; i++) {
        const size_t used = strlen(started);
        Test_Check(Com_Format(started + used, sizeof started - used, "%s%s", used > 0 ? " " : "",
                              arguments[i]),
                   "the text fits its buffer");
    }
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)out;
    (void)errors;
    log_words(arguments);
    const bool create = strcmp(arguments[2], "Create") == 0;
    if (create && playing == EARLY_END)
        Test_Check(raise(SIGINT) == 0, "a caller interrupts");
    if (create)
        return playing != DENIED;
    return playing != DENIED && playing != KEPT;
}

long Host_Spawn(char *const arguments[], FILE *out, FILE *errors) {
    Test_Check(errors == nullptr, "the recorder keeps its error output");
    log_words(arguments);
    (void)fputs(playing == NOTHING ? "{\"Takes\":[{\"Status\":\"Unavailable\"}]}\n"
                                   : "{\"Takes\":[{\"Status\":\"Recorded\"}]}\n",
                out);
    Test_Check(fflush(out) == 0, "the recorder answers");
    return 42;
}

int Host_Reap(long process) {
    Test_Check(process == 42, "the recorder is waited for");
    if (playing == GONE && !raised) {
        /* The caller ends capture while the recording runs. */
        raised = true;
        Test_Check(raise(SIGTERM) == 0, "a caller goes away");
        return -1;
    }
    Test_Check(playing != GONE || stopped, "the recorder is ended before the next wait");
    return playing == REFUSED ? 1 : 0;
}

void Host_Stop(long process) {
    Test_Check(process == 42, "the recorder is ended");
    stopped = true;
    (void)strcat(calls, "recorder ended\n");
}

static int status_of;
static char printed[1024];

static const char *capture(Case which) {
    static char errors[1024];
    char *argv[] = {(char *)"capture", nullptr};
    playing = which;
    calls[0] = '\0';
    stopped = raised = false;
    const int kept = dup(STDOUT_FILENO);
    FILE *out = fopen("out", "w+");
    Test_Check(kept >= 0 && out != nullptr && fflush(stdout) == 0 &&
                   dup2(fileno(out), STDOUT_FILENO) >= 0,
               "the output is kept");
    tool_test_capture(capture_main, 1, argv, "errors", stderr, errors, sizeof errors, &status_of);
    Test_Check(fflush(stdout) == 0 && dup2(kept, STDOUT_FILENO) >= 0 && close(kept) == 0 &&
                   fseek(out, 0, SEEK_SET) == 0,
               "the output returns");
    printed[fread(printed, 1, sizeof printed - 1, out)] = '\0';
    Test_Check(fclose(out) == 0, "the output closes");
    return errors;
}

/** The call of each line of the log, one word each: create, record, ended, delete. */
static const char *order(void) {
    static char words[256];
    words[0] = '\0';
    for (const char *line = calls; *line != '\0'; line = strchr(line, '\n') + 1) {
        char text[1024];
        Test_Check(Com_Format(text, sizeof text, "%.*s", (int)strcspn(line, "\n"), line),
                   "the text fits its buffer");
        (void)strcat(words, strstr(text, "Session Create") != nullptr     ? "create,"
                            : strstr(text, "Recording Create") != nullptr ? "record,"
                            : strstr(text, "Session Delete") != nullptr   ? "delete,"
                                                                          : "ended,");
    }
    return words;
}

static void check_good_recording(void) {
    Test_Check(*capture(GOOD) == '\0' && status_of == EXIT_SUCCESS, "a good recording");
    const char *named = strstr(calls, "mw-capture-");
    Test_Check(named != nullptr, "the session is named");
    char session[64];
    char tail[32];
    Test_Check(Com_Format(session, sizeof session, "%.*s", (int)strcspn(named, "\n"), named),
               "the text fits its buffer");
    Test_Check(Com_Format(tail, sizeof tail, "-%ld", (long)getpid()), "the text fits its buffer");
    Test_Check(strlen(session) > strlen(tail) &&
                   strcmp(session + strlen(session) - strlen(tail), tail) == 0,
               "two runs at once share no session: the name ends with the process");
    char expected[2048];
    Test_Check(
        Com_Format(expected, sizeof expected,
                   "session Session Create --App monkeywars --Person ann --Subject.Person ann "
                   "--Subject.Session %s\n"
                   "recorder Recording Create --Address guest.test --Hop Compositor --Into /clips "
                   "--Seconds 8 --Size.Width 1920 --Size.Height 1080 --Rate 60 --Sound true "
                   "--Session.Person ann --Session.Session %s --output=json\n"
                   "session Session Delete --Subject.Person ann --Subject.Session %s\n",
                   session, session, session),
        "the text fits its buffer");
    Test_Check(strcmp(calls, expected) == 0, "a recording makes three calls");
    Test_Check(strcmp(printed, "{\"Takes\":[{\"Status\":\"Recorded\"}]}\n") == 0,
               "the answer of TestBench is shown");
}

static void check_failed_recordings(void) {
    (void)capture(REFUSED);
    Test_Check(status_of == 1 && strcmp(order(), "create,record,delete,") == 0,
               "a refused recording ends its session");
    (void)capture(GONE);
    Test_Check(status_of == 128 + SIGTERM && strcmp(order(), "create,record,ended,delete,") == 0,
               "a caller that goes away ends the recorder and the session");
    (void)capture(EARLY_END);
    Test_Check(status_of == 128 + SIGINT && strcmp(order(), "create,delete,") == 0,
               "a caller that goes away during Create gets no recording");
    Test_Check(strstr(capture(NOTHING), "nothing was recorded") != nullptr && status_of == 1 &&
                   strcmp(order(), "create,record,delete,") == 0,
               "a run that recorded nothing fails");
    Test_Check(strstr(capture(DENIED), "was not deleted") == nullptr && status_of == 1 &&
                   strcmp(order(), "create,delete,") == 0,
               "a refused session is not reported as left behind");
    Test_Check(strstr(capture(KEPT), "was not deleted") != nullptr && status_of == 1,
               "a session that stays is reported");
}

static const char *const settings[] = {
    "MW_SESSION_CMD", "MW_RECORDER_CMD", "MW_PERSON", "MW_ADDRESS", "MW_INTO",
    "MW_SECONDS",     "MW_WIDTH",        "MW_HEIGHT", "MW_RATE",    "MW_SOUND"};
static const char *const values_of[] = {"session", "recorder", "ann",  "guest.test", "/clips",
                                        "8",       "1920",     "1080", "60",         "true"};

/** Every setting is required: without one, no call is made. */
static void check_settings(void) {
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; i++) {
        Test_Check(unsetenv(settings[i]) == 0, settings[i]);
        const char *errors = capture(GOOD);
        Test_Check(status_of == 2 && strstr(errors, settings[i]) != nullptr && *calls == '\0',
                   settings[i]);
        Test_Check(setenv(settings[i], values_of[i], 1) == 0, settings[i]);
    }
}

static const char *walkthrough(int argc, int *status) {
    static char errors[1024];
    char *argv[] = {(char *)"walkthrough", (char *)"27", (char *)"--portable", nullptr};
    started[0] = '\0';
    tool_test_capture(walkthrough_main, argc, argv, "errors", stderr, errors, sizeof errors,
                      status);
    return errors;
}

static void check_walkthrough(void) {
    int status = 0;
    Test_Check(setenv("MW_EXE", "/bin/sh", 1) == 0, "a program");
    const char *errors = walkthrough(3, &status);
    Test_Check(strcmp(started, "--portable +set g_skipIntro 1 +set g_lightingCycle 1 "
                               "+demo 2 1 27") == 0 &&
                   status == 127 && strstr(errors, "cannot run") != nullptr,
               "the walkthrough asks for its scenario");
    (void)walkthrough(1, &status);
    Test_Check(status == 2 && *started == '\0', "a walkthrough without an arena starts nothing");
    Test_Check(setenv("MW_EXE", "nonexistent", 1) == 0, "no program");
    errors = walkthrough(2, &status);
    Test_Check(status == 2 && *started == '\0' && strstr(errors, "no program") != nullptr,
               "a walkthrough without a game starts nothing");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; i++)
        Test_Check(setenv(settings[i], values_of[i], 1) == 0, settings[i]);
    check_good_recording();
    check_failed_recordings();
    check_walkthrough();
    check_settings();
    return EXIT_SUCCESS;
}
