/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Movie replay overrides the live pad per guest poll, records what the game read,
 * hands the pad back to the live source after the movie, and exits cleanly a fixed
 * number of polls after the movie ends. NATIVE_INPUT feeds channel 0 from datagrams: the
 * newest wins, a press released before the poll still counts once, and every poll is recorded. */
#include "../../code/input/native_cont.h"
#include "../../code/debug/native_tas.h"
#include "../core/n64c_wake.h"
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

void n64c_host_sleep_until(const struct timespec *due); /* os/n64c_host.h */
void n64c_cont_close(void); /* n64c_internal.h: what n64c_shutdown calls, and it writes the Controller Pak whole */

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void live(int port, IN_PadState *pad, void *user)
{
    (void)port; (void)user;
    pad->button = 0x0020; /* L held on the live device; the movie must win */
}

static void send_pad(const char *path, const char *text)
{
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    socklen_t size = sizeof addr;
    strcpy(addr.sun_path, path);
    if (path[0] == '@') {
        addr.sun_path[0] = 0;
        size = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + strlen(path));
    }
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    CHECK(fd >= 0 && sendto(fd, text, strlen(text), 0, (struct sockaddr *)&addr, size) == (ssize_t)strlen(text));
    close(fd);
}

/* A child with only NATIVE_INPUT + NATIVE_TAS_RECORD: the parent drives it through the socket, a pipe paces the polls. */
static void live_input(void)
{
    const char *sock = "n64c_test_tas.sock", *log = "n64c_test_tas.live";
    remove(log);
    int go[2], ready[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0);
    pid_t child = fork();
    if (child == 0) {
        unsetenv("NATIVE_TAS_PLAY");
        unsetenv("NATIVE_TAS_EXIT_AFTER");
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        int code = 0;
        for (int i = 0; i < 4 && !code; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 0 && (pads[0].button || native_tas_live_seq() != 0)) code = 4; /* nothing sent yet: neutral */
            if (i == 1 && !(pads[0].button == 0x9000 && pads[0].stick_x == 10 && native_tas_live_seq() == 2)) code = 5;
            if (i == 2 && !(pads[0].button == 0x1000 && pads[0].stick_y == -20)) code = 6; /* A was released */
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) code = 7;
        }
        _Exit(code);
    }
    char c;
    CHECK(read(ready[0], &c, 1) == 1);
    send_pad(sock, "1 8000 0 0");     /* A tapped and let go before the next poll ... */
    send_pad(sock, "2 1000 10 0");    /* ... while START is held: the poll sees both */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    send_pad(sock, "3 1000 0 -20");
    send_pad(sock, "garbage");        /* refused, the pad stays */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char got[256] = {0};
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(got, 1, sizeof got - 1, f) > 0); fclose(f); }
    CHECK(strcmp(got, "0000 0 0\n9000 10 0\n1000 0 -20\n1000 0 -20\n") == 0);
    remove(log);
    remove(sock);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

/* A movie run taken over at its third poll: two movie polls, then the socket's pads; exit_after no longer ends it. */
static void take_over(const char *movie)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-%ld", (long)getpid()); /* the abstract namespace the page uses */
    const char *log = "n64c_test_tas.taken";
    remove(log);
    int go[2], ready[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0);
    pid_t child = fork();
    if (child == 0) {
        setenv("NATIVE_TAS_PLAY", movie, 1);
        setenv("NATIVE_TAS_EXIT_AFTER", "0", 1);
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        int code = 0;
        for (int i = 0; i < 6 && !code; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i < 2 && native_tas_live_taken()) code = 4;
            if (i == 2 && !(native_tas_live_taken() && pads[0].button == 0x0010)) code = 5;
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) code = 7;
        }
        _Exit(code);
    }
    char c;
    CHECK(read(ready[0], &c, 1) == 1);
    send_pad(sock, "7 0001 0 0"); /* before the take: dropped */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    send_pad(sock, "take");
    send_pad(sock, "8 0010 0 0");
    for (int i = 0; i < 4; i++) CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0); /* the movie is 3 polls with EXIT_AFTER 0: only the take kept it going */
    char got[256] = {0};
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(got, 1, sizeof got - 1, f) > 0); fclose(f); }
    CHECK(strcmp(got, "8000 0 0\n1000 -80 80\n0010 0 0\n0010 0 0\n0010 0 0\n0010 0 0\n") == 0);
    remove(log);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

/* take -> release: two movie polls, a taken pad for two polls, then "release": neutral input, the run keeps going (the
 * ended movie's EXIT_AFTER 0 does not end it) and keeps recording; a pad sent after the release is dropped. */
static void release_after_take(const char *movie)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-rel-%ld", (long)getpid());
    const char *log = "n64c_test_tas.released";
    remove(log);
    int go[2], ready[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0);
    pid_t child = fork();
    if (child == 0) {
        setenv("NATIVE_TAS_PLAY", movie, 1);
        setenv("NATIVE_TAS_EXIT_AFTER", "0", 1);
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        int code = 0;
        for (int i = 0; i < 7 && !code; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 2 && !(native_tas_live_taken() && !native_tas_live_released() && pads[0].button == 0x0010)) code = 5;
            if (i >= 4 && (native_tas_live_taken() || !native_tas_live_released() || pads[0].button || pads[0].stick_x)) code = 6;
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) code = 7;
        }
        _Exit(code);
    }
    char c;
    CHECK(read(ready[0], &c, 1) == 1); /* poll 1 done */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1); /* poll 2 done */
    send_pad(sock, "take");
    send_pad(sock, "8 0010 0 0");
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1); /* poll 3: taken pad */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1); /* poll 4: the pad is still held */
    send_pad(sock, "release");
    send_pad(sock, "9 0040 5 5"); /* after the release: dropped */
    for (int i = 0; i < 3; i++) CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1); /* polls 5, 6, 7 */
    CHECK(write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char got[256] = {0};
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(got, 1, sizeof got - 1, f) > 0); fclose(f); }
    CHECK(strcmp(got, "8000 0 0\n1000 -80 80\n0010 0 0\n0010 0 0\n0000 0 0\n0000 0 0\n0000 0 0\n") == 0);
    remove(log);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

/* NATIVE_TAS_TAKE_AT=2: two movie polls, then the socket's pad from poll 3 with no "take" sent; the pad sent before
 * that poll counts, exit_after no longer ends the run. */
static void take_at(const char *movie)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-at-%ld", (long)getpid());
    const char *log = "n64c_test_tas.at";
    remove(log);
    int go[2], ready[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0);
    pid_t child = fork();
    if (child == 0) {
        setenv("NATIVE_TAS_PLAY", movie, 1);
        setenv("NATIVE_TAS_EXIT_AFTER", "0", 1);
        setenv("NATIVE_TAS_TAKE_AT", "2", 1);
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        int code = 0;
        for (int i = 0; i < 5 && !code; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i < 2 && native_tas_live_taken()) code = 4;
            if (i == 2 && !(native_tas_live_taken() && pads[0].button == 0x0010)) code = 5;
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) code = 7;
        }
        _Exit(code);
    }
    char c;
    CHECK(read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    send_pad(sock, "1 0010 0 0"); /* waiting when poll 3 comes: the take at that poll applies it */
    for (int i = 0; i < 3; i++) CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char got[256] = {0};
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(got, 1, sizeof got - 1, f) > 0); fclose(f); }
    CHECK(strcmp(got, "8000 0 0\n1000 -80 80\n0010 0 0\n0010 0 0\n0010 0 0\n") == 0);
    remove(log);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

/* NATIVE_PADS=2: the guest sees two controllers, a movie line holds two triples, a recording writes both, and a live
 * datagram ending in a pad index drives that pad alone. */
static void two_pads(void)
{
    const char *movie = "n64c_test_tas.movie2", *log = "n64c_test_tas.log2", *sock = "n64c_test_tas.sock2";
    FILE *f = fopen(movie, "w");
    CHECK(f != NULL);
    fputs("# two pads\n8000 0 0 0001 5 6\n1000 1 1 0002 -3 4\n", f);
    fclose(f);
    remove(log);
    int go[2], ready[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0);
    pid_t child = fork();
    if (child == 0) {
        setenv("NATIVE_PADS", "2", 1);
        setenv("NATIVE_TAS_PLAY", movie, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_TAKE_AT", "2", 1);
        unsetenv("NATIVE_TAS_EXIT_AFTER");
        unsetenv("NATIVE_TAS_HASH");
        native_cont_set_input(NULL, NULL);
        OSContStatus status[MAXCONTROLLERS];
        u8 pattern = 0;
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        int code = 0;
        if (n64c_cont_init(NULL, &pattern, status) || pattern != 3 || status[1].errno_ || !status[2].errno_) code = 4;
        for (int i = 0; i < 3 && !code; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 0 && !(pads[0].button == 0x8000 && pads[1].button == 0x0001 && pads[1].stick_x == 5 && pads[1].stick_y == 6)) code = 5;
            if (i == 1 && !(pads[0].button == 0x1000 && pads[1].button == 0x0002 && pads[1].stick_x == -3)) code = 6;
            if (i == 2 && !(pads[0].button == 0 && pads[1].button == 0x0010 && pads[2].errno_)) code = 7;
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) code = 8;
        }
        _Exit(code);
    }
    char c;
    CHECK(read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    send_pad(sock, "1 0010 0 0 1"); /* pad index 1: pad 0 stays neutral */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1);
    CHECK(write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    f = fopen("n64c_test_tas.lsan", "r"); /* the EXIT_AFTER end ran the leak check */
    CHECK(f != NULL);
    if (f) fclose(f);
    remove("n64c_test_tas.lsan");
    char got[256] = {0};
    f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(got, 1, sizeof got - 1, f) > 0); fclose(f); }
    CHECK(strcmp(got, "8000 0 0 0001 5 6\n1000 1 1 0002 -3 4\n0000 0 0 0010 0 0\n") == 0);
    remove(movie);
    remove(log);
    remove(sock);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

/* Reads the child's stderr into `got` until it holds `line`: the gate's own "held at poll P" is the signal that the run sits
 * in the gate, so a datagram sent after it can never be drained before the gate is reached. */
static int wait_line(int fd, char *got, size_t size, size_t *used, const char *line)
{
    while (!strstr(got, line)) {
        if (*used + 1 >= size) return 0;
        ssize_t n = read(fd, got + *used, size - 1 - *used);
        if (n <= 0) return 0;
        got[*used += (size_t)n] = 0;
    }
    return 1;
}

/* The take's hold line never came (a shim that feeds the guest a neutral poll instead, whose child then exits): fail and reap
 * the child now, so the parent never blocks on pipe ends it holds itself. */
static int hold_came(int ok, pid_t child)
{
    if (!ok) {
        printf("FAIL %s:%d the take did not hold the guest for its first live pad\n", __FILE__, __LINE__);
        fails++;
        waitpid(child, NULL, 0);
    }
    return ok;
}

/* A take with no live pad yet holds the guest in the poll that reads it (no poll, VI or clock, as the options screen
 * does): the child's stderr says it is held, the pad sent after that is the taken poll's pad, never a neutral fill, and
 * the recording holds only the movie's polls and the sent pad. */
static void take_holds(const char *movie)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-hold-%ld", (long)getpid());
    const char *log = "n64c_test_tas.takehold";
    remove(log);
    int go[2], ready[2], errp[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0 && pipe(errp) == 0);
    pid_t child = fork();
    if (child == 0) {
        setenv("NATIVE_TAS_PLAY", movie, 1);
        setenv("NATIVE_TAS_EXIT_AFTER", "0", 1);
        unsetenv("NATIVE_TAS_HASH");
        unsetenv("NATIVE_TAS_HOLD_AT");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        if (dup2(errp[1], 2) < 0) _Exit(7);
        close(errp[0]); close(errp[1]);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        int code = 0;
        for (int i = 0; i < 4 && !code; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 2 && !(native_tas_live_taken() && pads[0].button == 0x0010 && native_tas_poll_count() == 3)) _Exit(5); /* ends its stderr: the parent never waits on a hold that did not come */
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) code = 7;
        }
        _Exit(code);
    }
    close(errp[1]);
    char got[1024] = {0}, c;
    size_t used = 0;
    CHECK(read(ready[0], &c, 1) == 1); /* poll 1 done */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1); /* poll 2 done */
    send_pad(sock, "take");
    CHECK(write(go[1], "g", 1) == 1);
    if (!hold_came(wait_line(errp[0], got, sizeof got, &used, "n64c-tas: held for live input at poll 2\n"), child)) { /* base: a neutral poll 3, then exit */
        close(errp[0]); close(go[0]); close(go[1]); close(ready[0]); close(ready[1]); remove(log);
        return;
    }
    send_pad(sock, "8 0010 0 0");
    CHECK(read(ready[0], &c, 1) == 1); /* poll 3: the sent pad */
    CHECK(write(go[1], "g", 1) == 1 && read(ready[0], &c, 1) == 1); /* poll 4 */
    CHECK(write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char rec[256] = {0};
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(rec, 1, sizeof rec - 1, f) > 0); fclose(f); }
    CHECK(strcmp(rec, "8000 0 0\n1000 -80 80\n0010 0 0\n0010 0 0\n") == 0);
    remove(log);
    close(errp[0]); close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

/* The poll gate: a run held at poll 2 by NATIVE_TAS_HOLD_AT is stepped, sought and let go through its socket; the
 * pipes pace the polls and the child's stderr says when it is held, so nothing here waits on a clock. */
static void gate(void)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-gate-%ld", (long)getpid());
    const char *log = "n64c_test_tas.gate";
    remove(log);
    int go[2], ready[2], errp[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0 && pipe(errp) == 0);
    pid_t child = fork();
    if (child == 0) {
        unsetenv("NATIVE_TAS_PLAY");
        unsetenv("NATIVE_TAS_EXIT_AFTER");
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        setenv("NATIVE_TAS_HOLD_AT", "2", 1);
        if (dup2(errp[1], 2) < 0) _Exit(7);
        close(errp[0]); close(errp[1]);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        for (int i = 0; i < 9; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (native_tas_poll_count() != i + 1) _Exit(4);
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) _Exit(5);
        }
        _Exit(0);
    }
    close(errp[1]);
    char got[1024] = {0}, c;
    size_t used = 0;
#define POLLS(n) for (int i = 0; i < (n); i++) CHECK(read(ready[0], &c, 1) == 1 && write(go[1], "g", 1) == 1)
#define HELD(p) CHECK(wait_line(errp[0], got, sizeof got, &used, "held at poll " #p "\n"))
    POLLS(2);                  /* polls 1 and 2, then the child sits in the gate before poll 3 */
    HELD(2);
    send_pad(sock, "step 1");  /* poll 3 only, held again at 3 */
    POLLS(1);
    HELD(3);
    send_pad(sock, "step 2");  /* polls 4 and 5 */
    POLLS(2);
    HELD(5);
    send_pad(sock, "seek 7");  /* polls 6 and 7, unpaced */
    POLLS(2);
    HELD(7);
    send_pad(sock, "seek 3");  /* behind the run: refused, still held at 7 */
    CHECK(wait_line(errp[0], got, sizeof got, &used, "bad gate datagram seek 3 at poll 7\n"));
    send_pad(sock, "run");     /* polls 8 and 9 */
    POLLS(2);
#undef POLLS
#undef HELD
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(wait_line(errp[0], got, sizeof got, &used, "running from poll 7\n") && !strstr(got, "held at poll 8"));
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    int lines = 0;
    if (f) { while (fgets(got, sizeof got, f)) lines++; fclose(f); }
    CHECK(lines == 9); /* every poll through the gate is recorded once */
    remove(log);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]); close(errp[0]);
}

/* A take sent while the gate holds the run (a movie, HOLD_AT 2, then "take" and "run" together, as a live proof drives it) holds the
 * guest in that same poll until the first live pad: poll 3 is the sent pad, never a neutral fill, and so is the recording. */
static void take_at_gate(const char *movie)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-takegate-%ld", (long)getpid());
    const char *log = "n64c_test_tas.takegate";
    remove(log);
    int go[2], ready[2], errp[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0 && pipe(errp) == 0);
    pid_t child = fork();
    if (child == 0) {
        setenv("NATIVE_TAS_PLAY", movie, 1);
        setenv("NATIVE_TAS_EXIT_AFTER", "0", 1);
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        setenv("NATIVE_TAS_HOLD_AT", "2", 1);
        if (dup2(errp[1], 2) < 0) _Exit(7);
        close(errp[0]); close(errp[1]);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        for (int i = 0; i < 4; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 2 && pads[0].button != 0x0010) _Exit(5); /* ends its stderr: the parent never waits on a hold that did not come */
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) _Exit(6);
        }
        _Exit(0);
    }
    close(errp[1]);
    char got[1024] = {0}, c;
    size_t used = 0;
    for (int i = 0; i < 2; i++) CHECK(read(ready[0], &c, 1) == 1 && write(go[1], "g", 1) == 1);
    CHECK(wait_line(errp[0], got, sizeof got, &used, "held at poll 2\n"));
    send_pad(sock, "take");
    send_pad(sock, "run");
    if (!hold_came(wait_line(errp[0], got, sizeof got, &used, "held for live input at poll 2\n"), child)) { /* base: a neutral poll 3, then exit 5 */
        close(errp[0]); close(go[0]); close(go[1]); close(ready[0]); close(ready[1]); remove(log);
        return;
    }
    send_pad(sock, "1 0010 0 0");
    for (int i = 0; i < 2; i++) CHECK(read(ready[0], &c, 1) == 1 && write(go[1], "g", 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char rec[256] = {0};
    FILE *f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(rec, 1, sizeof rec - 1, f) > 0); fclose(f); }
    CHECK(strcmp(rec, "8000 0 0\n1000 -80 80\n0010 0 0\n0010 0 0\n") == 0);
    remove(log);
    close(errp[0]); close(go[0]); close(go[1]); close(ready[0]); close(ready[1]);
}

int native_tas_pe_code_range(const void *image, uintptr_t *lo, uintptr_t *hi); /* native_tas.c, not in the header */
/* SIGTERM while the guest sits in a hold (n64c_wake.h). The held poll comes back at the signal: no datagram, no timer, no
 * "run". With movie NULL the hold is the poll gate (HOLD_AT 2), else a take with no live pad yet. The child installs the
 * wake as the game does, reports the hold on its stderr, and exits 0 only when poll 3 returned with the quit seen. An
 * alarm turns a hold that ignored the signal into a failed test instead of a hung one. */
static void quit_while_held(const char *movie)
{
    char sock[64];
    snprintf(sock, sizeof sock, "@n64c-test-tas-quit-%ld-%d", (long)getpid(), movie != NULL);
    const char *log = "n64c_test_tas.quitheld";
    remove(log);
    int go[2], ready[2], errp[2];
    CHECK(pipe(go) == 0 && pipe(ready) == 0 && pipe(errp) == 0);
    pid_t child = fork();
    if (child == 0) {
        if (movie) {
            setenv("NATIVE_TAS_PLAY", movie, 1);
            setenv("NATIVE_TAS_EXIT_AFTER", "0", 1);
            unsetenv("NATIVE_TAS_HOLD_AT");
        } else {
            unsetenv("NATIVE_TAS_PLAY");
            unsetenv("NATIVE_TAS_EXIT_AFTER");
            setenv("NATIVE_TAS_HOLD_AT", "2", 1);
        }
        unsetenv("NATIVE_TAS_HASH");
        setenv("NATIVE_INPUT", sock, 1);
        setenv("NATIVE_TAS_RECORD", log, 1);
        if (dup2(errp[1], 2) < 0) _Exit(7);
        close(errp[0]); close(errp[1]);
        if (n64c_wake_install()) _Exit(6);
        alarm(30);
        native_cont_set_input(NULL, NULL);
        IN_PadState pads[MAXCONTROLLERS];
        char c;
        for (int i = 0; i < 3; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 2) { /* the unwind a quit takes: n64c_shutdown closes the controllers, which writes the Controller Pak whole */
                int ok = n64c_wake_requested() && native_tas_poll_count() <= 3;
                n64c_cont_close();
                _Exit(ok ? 0 : 5);
            }
            if (write(ready[1], "r", 1) != 1 || read(go[0], &c, 1) != 1) _Exit(4);
        }
        _Exit(3);
    }
    close(errp[1]);
    char got[1024] = {0}, c;
    size_t used = 0;
    CHECK(read(ready[0], &c, 1) == 1 && write(go[1], "g", 1) == 1);          /* poll 1 */
    CHECK(read(ready[0], &c, 1) == 1);                                          /* poll 2 done */
    if (movie) send_pad(sock, "take");
    CHECK(write(go[1], "g", 1) == 1);
    CHECK(wait_line(errp[0], got, sizeof got, &used, movie ? "held for live input at poll 2\n" : "held at poll 2\n"));
    CHECK(kill(child, SIGTERM) == 0);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    remove(log);
    close(go[0]); close(go[1]); close(ready[0]); close(ready[1]); close(errp[0]);
}

/* The frame loop's pacing wait is cut short by the quit: a run that seeked ahead of its clock owes a long sleep after the hold
 * lifts, and SIGTERM must not wait it out (seen on the build host as an exit by the backstop alarm after 4 s). */
static void quit_cuts_pacing_sleep(void)
{
    pid_t child = fork();
    if (child == 0) {
        if (n64c_wake_install()) _Exit(2);
        alarm(30);
        struct timespec due, start;
        clock_gettime(CLOCK_MONOTONIC, &start);
        due = start;
        due.tv_sec += 600;
        raise(SIGTERM);
        n64c_host_sleep_until(&due);
        struct timespec end;
        clock_gettime(CLOCK_MONOTONIC, &end);
        _Exit(n64c_wake_requested() && end.tv_sec - start.tv_sec < 5 ? 0 : 3);
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

/* The first signal asks for the quit with no alarm timer armed; the second takes the default action and kills. */
static void quit_second_signal(void)
{
    int up[2], down[2];
    CHECK(pipe(up) == 0 && pipe(down) == 0);
    pid_t child = fork();
    if (child == 0) {
        if (n64c_wake_install() || n64c_wake_fd() < 0 || n64c_wake_requested()) _Exit(2);
        if (write(down[1], "i", 1) != 1) _Exit(5);
        struct pollfd w = {.fd = n64c_wake_fd(), .events = POLLIN};
        while (!n64c_wake_requested()) (void)poll(&w, 1, -1);
        if (alarm(0) != 0) _Exit(6);                     /* no wall-clock backstop alarm is armed */
        if (poll(&w, 1, 0) != 1) _Exit(3);               /* the pipe stays readable for every later wait */
        if (write(up[1], "r", 1) != 1) _Exit(4);
        for (;;) pause();                                /* only the second signal ends this */
    }
    char c;
    CHECK(read(down[0], &c, 1) == 1);                    /* the handler is in */
    CHECK(kill(child, SIGTERM) == 0);
    CHECK(read(up[0], &c, 1) == 1);                      /* the child saw the quit */
    CHECK(kill(child, SIGTERM) == 0);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM);
    close(up[0]); close(up[1]); close(down[0]); close(down[1]);
}

static void put32(unsigned char *p, uint32_t v) { memcpy(p, &v, 4); }
static void put16(unsigned char *p, uint16_t v) { memcpy(p, &v, 2); }
/* A synthetic loaded PE image as MinGW i686 lays it out: .text and .init executable, .data and .rdata not, with a
 * non-executable section between the two code sections so the range spans the first code byte to the last. */
static void test_pe_code_range(void)
{
    static unsigned char img[0x400];
    uintptr_t lo = 0, hi = 0, base = (uintptr_t)img;
    CHECK(!native_tas_pe_code_range(img, &lo, &hi));                    /* no MZ */
    img[0] = 'M'; img[1] = 'Z';
    put32(img + 0x3C, 0x80);
    CHECK(!native_tas_pe_code_range(img, &lo, &hi));                    /* no PE signature */
    unsigned char *nt = img + 0x80;
    memcpy(nt, "PE\0\0", 4);
    put16(nt + 4, 0x14C);                                             /* IMAGE_FILE_MACHINE_I386 */
    put16(nt + 20, 0xE0);                                             /* the PE32 optional header size */
    unsigned char *sec = nt + 24 + 0xE0;
    const struct { const char *name; uint32_t va, size, flags; } s[] = {
        {".text", 0x1000, 0x3a2f0, 0x60000020u},                      /* CNT_CODE | MEM_EXECUTE | MEM_READ */
        {".data", 0x3c000, 0x800, 0xC0000040u},
        {".rdata", 0x3d000, 0x5000, 0x40000040u},
        {".init", 0x42000, 0x24, 0x60000020u},
        {".bss", 0x43000, 0x9000, 0xC0000080u},
    };
    put16(nt + 6, 0);
    CHECK(!native_tas_pe_code_range(img, &lo, &hi));                    /* no sections: no code */
    for (unsigned i = 0; i < sizeof s / sizeof s[0]; i++, sec += 40) {
        memcpy(sec, s[i].name, strlen(s[i].name));
        put32(sec + 8, s[i].size);
        put32(sec + 12, s[i].va);
        put32(sec + 36, s[i].flags);
    }
    put16(nt + 6, 3);                                                 /* .text .data .rdata */
    CHECK(native_tas_pe_code_range(img, &lo, &hi) && lo == base + 0x1000 && hi == base + 0x3b2f0);
    put16(nt + 6, 5);                                                 /* .init extends the range past .rdata */
    CHECK(native_tas_pe_code_range(img, &lo, &hi) && lo == base + 0x1000 && hi == base + 0x42024);
    /* An i686 image at its default base 0x400000: callback table words into .text and .init read as CODE (the one
     * range also covers the sections between them); guest pointers, a header address below .text and the word just
     * past the code stay. */
    lo = 0x400000u + (lo - base); hi = 0x400000u + (hi - base);
    uint32_t w[6] = {0x00401000u, 0x0043b2efu, 0x00442020u, 0x00400800u, 0x00442024u, 0x801043d8u};
    CHECK(native_tas_canon_code(w, 6, lo, hi) == 3);
    CHECK(w[0] == NATIVE_TAS_CODE_WORD && w[1] == NATIVE_TAS_CODE_WORD && w[2] == NATIVE_TAS_CODE_WORD);
    CHECK(w[3] == 0x00400800u && w[4] == 0x00442024u && w[5] == 0x801043d8u);
}

void __sanitizer_report_error_summary(const char *summary);
/* LeakSanitizer's check as the sanitized flavour links it: the run's end through EXIT_AFTER must call it before _Exit. */
void __lsan_do_leak_check(void)
{
    FILE *f = fopen("n64c_test_tas.lsan", "w");
    if (f) fclose(f);
}
/* A 64 bit build holds a callback token where a 32 bit one holds a code address: both read as CODE, so one movie hashes
 * the same on both. A word that is no token (a guest address, a small number) stays. */
static void test_canon_tokens(void)
{
    uint32_t w[5] = {0xCB000114u, 0x80123456u, 0xCB000001u, 7u, 0xCA000114u};
    CHECK(native_tas_canon_tokens(w, 5) == 2);
    CHECK(w[0] == NATIVE_TAS_CODE_WORD && w[2] == NATIVE_TAS_CODE_WORD);
    CHECK(w[1] == 0x80123456u && w[3] == 7u && w[4] == 0xCA000114u);
}
/* A 64 bit build names a host object by a pin token where a 32 bit build holds its address: both read as CODE. */
static void test_canon_pins(void)
{
    uint32_t w[5] = {0xCE000003u, 0x80123456u, 0xCE000001u, 0xCF000003u, 0xCB000003u};
    CHECK(native_tas_canon_pins(w, 5) == 2);
    CHECK(w[0] == NATIVE_TAS_CODE_WORD && w[2] == NATIVE_TAS_CODE_WORD);
    CHECK(w[1] == 0x80123456u && w[3] == 0xCF000003u && w[4] == 0xCB000003u); /* a callback token is canon_tokens' */
    /* the host data of a 32 bit image and the pin token of the 64 bit build of the same object read alike */
    uint32_t x32[2] = {0x08a7ea7du, 0x08e8a340u}, x64[2] = {0xCE000005u, 0xCE00000Au}; /* not i386: gcc defines that name as 1 on a 32 bit target */
    CHECK(native_tas_canon_code(x32, 2, 0x08048000u, 0x09210ec8u) == 2);
    CHECK(native_tas_canon_pins(x64, 2) == 2);
    CHECK(!memcmp(x32, x64, sizeof x32));
    /* a game constant above the shared end stays a constant on both builds */
    uint32_t k[1] = {0x09214b52u};
    CHECK(native_tas_canon_code(k, 1, 0x08048000u, 0x09210ec8u) == 0 && k[0] == 0x09214b52u);
}

/* The address of a local of a guest thread differs by the depth of the call between the builds: both read as STKW. A word
 * outside the stacks stays, and the first byte past them too. */
static void test_canon_stack(void)
{
    uint32_t a[5] = {0x601e7848u, 0x80123456u, 0x601e7340u, 0x60000000u, 0x64000000u};
    CHECK(native_tas_canon_stack(a, 5, 0x60000000u, 0x64000000u) == 3);
    CHECK(a[0] == NATIVE_TAS_STACK_WORD && a[2] == NATIVE_TAS_STACK_WORD && a[3] == NATIVE_TAS_STACK_WORD);
    CHECK(a[1] == 0x80123456u && a[4] == 0x64000000u);
    uint32_t b[1] = {0x601e7848u};
    CHECK(native_tas_canon_stack(b, 1, 0x60000000u, 0x60000000u) == 0 && b[0] == 0x601e7848u); /* no stacks */
}

/* NATIVE_TAS_SKIP: the ranges named leave the hash and the dump, and the hash of each range before the skip is kept, so a
 * range two builds never differ in is told from one they do. */
static void test_skip(void)
{
    NativeTasSkip r[4];
    CHECK(native_tas_skip_parse("80103230-80104000,80156000-8015c000", r, 4) == 2);
    CHECK(r[0].lo == 0x80103230u && r[0].hi == 0x80104000u && r[1].lo == 0x80156000u && r[1].hi == 0x8015c000u);
    CHECK(native_tas_skip_parse("", r, 4) == 0);
    CHECK(native_tas_skip_parse("80103230", r, 4) == -1);       /* no end */
    CHECK(native_tas_skip_parse("80104000-80103230", r, 4) == -1); /* backwards */
    CHECK(native_tas_skip_parse("1-2,3-4,5-6", r, 2) == -1);    /* more than max */
    CHECK(native_tas_skip_parse("1-2x", r, 4) == -1);
    uint32_t a[8] = {1, 2, 3, 4, 5, 6, 7, 8}, b[8] = {1, 2, 9, 9, 5, 6, 7, 8}, c[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint64_t ha[2], hb[2], hc[2];
    NativeTasSkip s[2] = {{0x80000008u, 0x80000010u, "", ""}, {0x80000018u, 0x80000020u, "", ""}};
    CHECK(native_tas_skip_apply(a, 8, 0x80000000u, s, 2, ha) == 4);
    CHECK(native_tas_skip_apply(b, 8, 0x80000000u, s, 2, hb) == 4);
    CHECK(native_tas_skip_apply(c, 8, 0x80000000u, s, 2, hc) == 4);
    CHECK(!memcmp(a, b, sizeof a) && a[2] == 0 && a[3] == 0 && a[6] == 0 && a[7] == 0 && a[0] == 1 && a[4] == 5);
    CHECK(ha[0] != hb[0] && ha[1] == hb[1] && hc[0] == ha[0]); /* range 0 held other words in b, range 1 the same */
    NativeTasSkip out[1] = {{0x70000000u, 0x70000010u, "", ""}};        /* below the base: nothing to skip */
    uint64_t ho[1] = {7};
    uint32_t d[2] = {1, 2};
    CHECK(native_tas_skip_apply(d, 2, 0x80000000u, out, 1, ho) == 0 && d[0] == 1 && ho[0] == 0);
    NativeTasSkip over[1] = {{0x80000004u, 0x80000100u, "", ""}};       /* past the end: cut to the words held */
    CHECK(native_tas_skip_apply(d, 2, 0x80000000u, over, 1, ho) == 1 && d[0] == 1 && d[1] == 0);
}

/* A range named by the words that hold a buffer's address and length is read from the build at every poll, so a buffer the
 * game allocates in another place on another run is skipped where it stands and no address is written down. */
static void test_skip_read_from_the_build(void)
{
    /* word 0 holds the address of the buffer, word 1 its length in commands of 8 bytes, word 2 the index of a record, words 3 to 5 the
     * records of 4 bytes each; words 8 to 15 are the buffer when it sits at 0x80000020 */
    uint32_t ram[16] = {0x80000020u, 3, 1, 0x70, 0x71, 0x72, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};
    NativeTasSkip r[4];
    uint64_t v;
    CHECK(native_tas_expr_eval("[80000000]", ram, 16, 0x80000000u, &v) == 0 && v == 0x80000020u);
    CHECK(native_tas_expr_eval("[80000004]*8+4", ram, 16, 0x80000000u, &v) == 0 && v == 28);
    CHECK(native_tas_expr_eval("[80000000]-8-8", ram, 16, 0x80000000u, &v) == 0 && v == 0x80000010u);     /* - binds like + */
    CHECK(native_tas_expr_eval("[80000004]-4", ram, 16, 0x80000000u, &v) == -2);                           /* below 0 reads nothing */
    CHECK(native_tas_expr_eval("8-", ram, 16, 0x80000000u, &v) == -1 && native_tas_expr_eval("8--1", ram, 16, 0x80000000u, &v) == -1);
    CHECK(native_tas_expr_eval("[[80000000]]", ram, 16, 0x80000000u, &v) == 0 && v == 1); /* the word at 0x80000020 is in range and holds 1 */
    CHECK(native_tas_expr_eval("[[[80000000]]]", ram, 16, 0x80000000u, &v) == -2);        /* then 1 is not an address */
    CHECK(native_tas_expr_eval("[90000000]", ram, 16, 0x80000000u, &v) == -2);     /* outside the words */
    CHECK(native_tas_expr_eval("[80000002]", ram, 16, 0x80000000u, &v) == -2);     /* off a word */
    CHECK(native_tas_expr_eval("[8000", ram, 16, 0x80000000u, &v) == -1);          /* unclosed */
    CHECK(native_tas_expr_eval("1+", ram, 16, 0x80000000u, &v) == -1);
    CHECK(native_tas_expr_eval("", ram, 16, 0x80000000u, &v) == -1);
    CHECK(native_tas_skip_parse("[80000000]:[80000004]*8,80103230-80104000", r, 4) == 2);
    CHECK(!strcmp(r[0].start, "[80000000]") && !strcmp(r[0].size, "[80000004]*8") && r[1].start[0] == 0 && r[1].lo == 0x80103230u);
    CHECK(native_tas_skip_parse("[80000000]:", r, 4) == -1 && native_tas_skip_parse(":8", r, 4) == -1);
    CHECK(native_tas_skip_parse("[80000000:8", r, 4) == -1 && native_tas_skip_parse("[80000000]:8+", r, 4) == -1);
    NativeTasSkip fixed[2];
    CHECK(native_tas_skip_parse("[80000000]:[80000004]*8,80000008-8000000c", r, 4) == 2);
    native_tas_skip_resolve(ram, 16, 0x80000000u, r, 2, fixed);
    CHECK(fixed[0].lo == 0x80000020u && fixed[0].hi == 0x80000038u && fixed[1].lo == 0x80000008u && fixed[1].hi == 0x8000000cu);
    /* the same words at another place: the range follows the address the build holds */
    uint32_t moved[16] = {0x80000028u, 3, 1, 0x70, 0x71, 0x72, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};
    native_tas_skip_resolve(moved, 16, 0x80000000u, r, 1, fixed);
    CHECK(fixed[0].lo == 0x80000028u && fixed[0].hi == 0x80000040u);
    /* an address of 0 (the buffer is not allocated yet), a size of 0 and an address off a word skip nothing */
    uint32_t none[16] = {0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    native_tas_skip_resolve(none, 16, 0x80000000u, r, 1, fixed);
    CHECK(fixed[0].lo == 0 && fixed[0].hi == 0);
    none[0] = 0x80000021u;
    native_tas_skip_resolve(none, 16, 0x80000000u, r, 1, fixed);
    CHECK(fixed[0].lo == 0 && fixed[0].hi == 0);
    none[0] = 0x80000020u;
    none[1] = 0;
    native_tas_skip_resolve(none, 16, 0x80000000u, r, 1, fixed);
    CHECK(fixed[0].lo == 0 && fixed[0].hi == 0);
    /* a range that reads a word another range zeroes is resolved first: both read the image as it stood */
    uint32_t a[16], b[16];
    memcpy(a, ram, sizeof a);
    memcpy(b, ram, sizeof b);
    uint64_t ha[2], hb[2];
    NativeTasSkip two[2];
    CHECK(native_tas_skip_parse("80000000-80000008,[80000000]:[80000004]*8", two, 2) == 2);
    native_tas_skip_resolve(a, 16, 0x80000000u, two, 2, fixed);
    CHECK(native_tas_skip_apply(a, 16, 0x80000000u, fixed, 2, ha) == 8);
    CHECK(a[0] == 0 && a[1] == 0 && a[8] == 0 && a[13] == 0 && a[14] == 7);   /* 0x80000020 to 0x80000038 is words 8 to 13 */
    b[8] = 99;
    native_tas_skip_resolve(b, 16, 0x80000000u, two, 2, fixed);
    CHECK(native_tas_skip_apply(b, 16, 0x80000000u, fixed, 2, hb) == 8 && !memcmp(a, b, sizeof a) && ha[0] == hb[0] && ha[1] != hb[1]);
}
int main(void)
{
    test_skip();
    test_skip_read_from_the_build();
    test_canon_stack();
    test_canon_pins();
    test_pe_code_range();
    test_canon_tokens();
    const unsigned char a[11] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, b[11] = {2, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    CHECK(native_tas_hash_bytes(a, sizeof a) == native_tas_hash_bytes(a, sizeof a));
    CHECK(native_tas_hash_bytes(a, sizeof a) != native_tas_hash_bytes(b, sizeof b)); /* order sensitive */
    CHECK(native_tas_hash_bytes(a, 10) != native_tas_hash_bytes(a, 11));             /* the tail counts */
    {   /* the 2a14ec3b vs e9b5a50c poll-1 dumps: one callback table word, 0x180 apart between the builds */
        uint32_t x[4] = {0x08199e34u, 0x801043d8u, 0u, 0x081d0a10u}, y[4] = {0x08199cb4u, 0x801043d8u, 0u, 0x081d0890u};
        CHECK(native_tas_canon_code(x, 4, 0x08000000u, 0x08400000u) == 2);
        CHECK(native_tas_canon_code(y, 4, 0x08000000u, 0x08400000u) == 2);
        CHECK(!memcmp(x, y, sizeof x) && x[0] == NATIVE_TAS_CODE_WORD && x[1] == 0x801043d8u); /* guest data stays */
        CHECK(native_tas_canon_code(x, 4, 0x08400000u, 0x08400000u) == 0);                       /* an empty range */
    }
    const char *movie = "n64c_test_tas.movie", *log = "n64c_test_tas.log", *hashes = "n64c_test_tas.hash";
    FILE *f = fopen(movie, "w");
    CHECK(f != NULL);
    fputs("# raw movie\n8000 0 0\n1000 -80 80\n\n0400 5 -5\n", f);
    fclose(f);
    remove(log);
    remove("n64c_test_tas.lsan");
    setenv("NATIVE_TAS_PLAY", movie, 1);
    setenv("NATIVE_TAS_RECORD", log, 1);
    setenv("NATIVE_TAS_EXIT_AFTER", "2", 1);
    setenv("NATIVE_TAS_HASH", hashes, 1);
    native_cont_set_input(live, NULL);
    pid_t child = fork();
    if (child == 0) {
        IN_PadState pads[MAXCONTROLLERS];
        for (int i = 0; i < 10; i++) {
            n64c_cont_start_read_data(NULL);
            n64c_cont_get_read_data(pads);
            if (i == 1) {
                /* A sanitizer report is tagged with the poll it happened in: two polls are done. */
                if (native_tas_poll_count() != 2) _Exit(6);
                int saved = dup(2);
                FILE *tag = freopen("n64c_test_tas.san", "w", stderr);
                if (!tag) _Exit(7);
                __sanitizer_report_error_summary("SUMMARY: UndefinedBehaviorSanitizer: undefined-behavior a.c:1:2 in");
                fflush(stderr);
                dup2(saved, 2);
            }
            if (i == 1 && !(pads[0].button == 0x1000 && pads[0].stick_x == -80 && pads[0].stick_y == 80)) _Exit(4);
            if (i == 3 && pads[0].button != 0x0020) _Exit(5); /* the live pad takes over after the movie */
        }
        _Exit(3); /* EXIT_AFTER never fired */
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char got[256] = {0};
    f = fopen(log, "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(got, 1, sizeof got - 1, f) > 0); fclose(f); }
    CHECK(strcmp(got, "8000 0 0\n1000 -80 80\n0400 5 -5\n0020 0 0\n0020 0 0\n") == 0);
    f = fopen(hashes, "r");
    CHECK(f != NULL);
    int lines = 0;
    for (int c; f && (c = fgetc(f)) != EOF;) lines += c == '\n';
    if (f) fclose(f);
    CHECK(lines == 5); /* one RAM hash per poll the game made (no RAM here: hash 0) */
    char tagged[256] = {0};
    f = fopen("n64c_test_tas.san", "r");
    CHECK(f != NULL);
    if (f) { CHECK(fread(tagged, 1, sizeof tagged - 1, f) > 0); fclose(f); }
    CHECK(strcmp(tagged, "SUMMARY: UndefinedBehaviorSanitizer: undefined-behavior a.c:1:2 in\nn64c-san: poll=2\n") == 0);
    remove("n64c_test_tas.san");
    take_over(movie);
    take_at(movie);
    release_after_take(movie);
    take_holds(movie);
    take_at_gate(movie);
    quit_while_held(movie); /* SIGTERM while a take holds the guest */
    remove(movie);
    remove(log);
    remove(hashes);
    live_input();
    two_pads();
    gate();
    quit_while_held(NULL); /* SIGTERM while the poll gate holds the guest */
    quit_cuts_pacing_sleep();
    quit_second_signal();
    if (!fails) puts("native_tas ok");
    return fails != 0;
}
