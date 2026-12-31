/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Split screen network play, driven by console lines alone. A host with three players and room for two machines, a machine
 * with two players and one with four make nine people. A third machine is refused. Every machine draws its own seats alone,
 * and the digest of the world on each equals that of the host, also when one datagram in ten is lost. */
#include "net_proof.h"
#include "qcommon/com_format.h"

#include "test_check.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { MACHINES = 4, HEARD_BYTES = 65536, LINE = 512, WAIT_SECONDS = 10, WALK_SECONDS = 4, REST_SECONDS = 1 };

/* A process of the proof and everything it printed. */
typedef struct Machine {
    const char *name;
    pid_t pid;
    int input, output;
    char heard[HEARD_BYTES];
    size_t length;
    size_t read; /* what a wait has passed */
} Machine;

static Machine s_machines[MACHINES];
static int s_open; /* machines in use */
static pid_t s_relay;
static int s_relay_input;

static double now(void) {
    struct timespec time;
    (void)clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

/* Reads what the machines print until a time, so no pipe fills up. */
static void listen_until(double until) {
    for (;;) {
        struct pollfd waits[MACHINES];
        for (int i = 0; i < s_open; i++) {
            waits[i] = (struct pollfd){.fd = s_machines[i].output, .events = POLLIN};
        }
        const double left = until - now();
        if (poll(waits, (nfds_t)s_open, left > 0.0 ? (int)(left * 1000.0) + 1 : 0) <= 0) {
            return;
        }
        bool heard = false;
        for (int i = 0; i < s_open; i++) {
            Machine *machine = &s_machines[i];
            if (waits[i].revents == 0) {
                continue;
            }
            Test_Check(machine->length + LINE < HEARD_BYTES, "a machine prints less than the test keeps");
            const ssize_t length = read(machine->output, machine->heard + machine->length, LINE);
            if (length > 0) {
                machine->length += (size_t)length;
                machine->heard[machine->length] = '\0';
                heard = true;
            } else {
                close(machine->output);
                machine->output = -1; /* poll leaves a negative descriptor out */
                heard = true;
            }
        }
        if (heard || left <= 0.0) {
            return;
        }
    }
}

/* Ends the proof with everything that every machine said. */
static void fail(const Machine *machine, const char *wanted) {
    (void)fprintf(stderr, "%s: \"%s\"\n", machine->name, wanted);
    if (s_relay > 0) {
        (void)kill(s_relay, SIGKILL);
    }
    for (int i = 0; i < s_open; i++) {
        int status = 0;
        const pid_t ended = waitpid(s_machines[i].pid, &status, WNOHANG);
        (void)kill(s_machines[i].pid, SIGKILL);
        (void)fprintf(stderr, "--- %s, %s %d\n%s", s_machines[i].name,
                      ended == 0 ? "still running" : WIFSIGNALED(status) ? "ended by signal" : "ended with code",
                      WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status), s_machines[i].heard);
    }
    exit(1);
}

/* Waits for a text past what earlier waits read, and gives the line it stands in. */
static const char *expect(Machine *machine, const char *wanted) {
    const double until = now() + WAIT_SECONDS;
    static char line[LINE];
    for (;;) {
        const char *found = strstr(machine->heard + machine->read, wanted);
        const char *end = found ? strchr(found, '\n') : NULL;
        if (end != NULL) {
            const char *start = found;
            while (start > machine->heard && start[-1] != '\n') {
                start--;
            }
            Com_Text(line, sizeof line, "%.*s", (int)(end - start), start);
            machine->read = (size_t)(end + 1 - machine->heard);
            return line;
        }
        if (now() > until || machine->output < 0) {
            fail(machine, wanted);
        }
        listen_until(until);
    }
}

__attribute__((format(printf, 2, 3))) static void type(Machine *machine, const char *format, ...) {
    char line[LINE];
    va_list args;
    va_start(args, format);
    int length = vsnprintf(line, sizeof line - 1, format, args);
    va_end(args);
    line[length++] = '\n';
    Test_Check(write(machine->input, line, (size_t)length) == length, "a machine takes a line");
}

/* Types a command and drops what was printed before it. */
static void ask(Machine *machine, const char *line) {
    listen_until(0.0);
    machine->read = machine->length;
    type(machine, "%s", line);
}

static void pass_time(double seconds) {
    for (const double until = now() + seconds; now() < until;) {
        listen_until(until);
    }
}

static Machine *start_machine(const char *name) {
    int down[2], up[2];
    Test_Check(s_open < MACHINES && pipe(down) == 0 && pipe(up) == 0, "pipes");
    if (fflush(NULL) != 0)
        perror("fflush");
    Machine *machine = &s_machines[s_open];
    const pid_t pid = fork();
    Test_Check(pid >= 0, "a process");
    if (pid == 0) {
        for (int fd = 3; fd < 256; fd++) { /* the pipes of the others, or their machines never see the end */
            if (fd != down[0] && fd != up[1]) {
                close(fd);
            }
        }
        _exit(Proof_Machine(down[0], up[1]));
    }
    close(down[0]);
    close(up[1]);
    *machine = (Machine){.name = name, .pid = pid, .input = down[1], .output = up[0]};
    s_open++;
    (void)expect(machine, "ready");
    type(machine, "net_name %s", name);
    return machine;
}

static void stop_machine(Machine *machine) {
    int status = 0;
    char ending[LINE];
    type(machine, "quit");
    Test_Check(waitpid(machine->pid, &status, 0) == machine->pid, "a machine ends");
    listen_until(0.0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        Com_Text(ending, sizeof ending, "ended with wait status %d", status);
        fail(machine, ending);
    }
    close(machine->input);
}

/* A bound UDP socket on this machine and its port. */
static int bind_any(uint16_t *port) {
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof address;
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    Test_Check(fd >= 0 && bind(fd, (const struct sockaddr *)&address, size) == 0 &&
                   getsockname(fd, (struct sockaddr *)&address, &size) == 0,
               "a UDP socket");
    *port = ntohs(address.sin_port);
    return fd;
}

static uint16_t free_port(void) {
    uint16_t port = 0;
    close(bind_any(&port));
    return port;
}

/* Starts the relay before a host and gives the port that clients use. */
static uint16_t start_relay(uint16_t host_port, unsigned loss_percent) {
    uint16_t port = 0;
    int down[2];
    const int listener = bind_any(&port);
    Test_Check(pipe(down) == 0, "a pipe");
    s_relay = fork();
    Test_Check(s_relay >= 0, "a process");
    if (s_relay == 0) {
        close(down[1]);
        _exit(Proof_Relay(down[0], listener, host_port, loss_percent));
    }
    close(down[0]);
    close(listener);
    s_relay_input = down[1];
    return port;
}

static void stop_relay(void) {
    int status = 0;
    close(s_relay_input);
    Test_Check(waitpid(s_relay, &status, 0) == s_relay && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the relay ends well");
}

static int count_lines(Machine *machine, const char *needle) {
    int count = 0;
    for (const char *at = strstr(machine->heard + machine->read, needle); at != NULL; at = strstr(at + 1, needle)) {
        count++;
    }
    return count;
}

/* What net_status says about a machine at rest. */
typedef struct Status {
    unsigned seats, views, people, players;
    unsigned long long digest, equal, checked;
} Status;

/* Reads the number that follows a text of a line. */
static unsigned long long number_after(const char *line, const char *text, int base) {
    const char *at = strstr(line, text);
    char *end = NULL;
    Test_Check(at != NULL, line);
    at += strlen(text);
    const unsigned long long value = strtoull(at, &end, base);
    Test_Check(end != at, line);
    return value;
}

static Status status_of(Machine *machine, bool joined) {
    Status status = {0};
    ask(machine, "net_status");
    const char *line = expect(machine, "local seats");
    status.seats = (unsigned)number_after(line, "local seats ", 10);
    status.views = (unsigned)number_after(line, "local views ", 10);
    line = expect(machine, "people");
    status.players = (unsigned)number_after(line, "players ", 10);
    status.people = (unsigned)number_after(line, "people ", 10);
    line = expect(machine, "digest ");
    status.digest = number_after(line, "digest ", 16);
    if (joined) {
        line = expect(machine, "digests equal to the host");
        status.equal = number_after(line, "digests equal to the host: ", 10);
        status.checked = number_after(line, " of ", 10);
    }
    return status;
}

/* The whole scenario of the owner at a loss. */
static void play(unsigned loss_percent) {
    const uint16_t host_port = free_port();
    const uint16_t join_port = start_relay(host_port, loss_percent);
    Machine *host = start_machine("Hosta");
    type(host, "net_host %u hopeless 3 2 12", host_port);
    (void)expect(host, "3 local seats, up to 2 other machines, 12 players");

    Machine *two = start_machine("Bert");
    type(two, "net_connect 127.0.0.1:%u 2", join_port);
    (void)expect(two, "joined with 2 players");
    (void)expect(host, "Bert joined");
    Machine *four = start_machine("Cora");
    type(four, "net_connect 127.0.0.1:%u 4", join_port);
    (void)expect(four, "joined with 4 players");
    (void)expect(host, "Cora joined");

    Machine *third = start_machine("Dora");
    type(third, "net_connect 127.0.0.1:%u 1", join_port);
    (void)expect(third, "the match is over: the match is full");
    ask(third, "net_status");
    (void)expect(third, "no network match is running");

    ask(host, "net_players");
    (void)expect(host, "slot 11");
    host->read = 0;
    Test_Check(count_lines(host, ", local, ") == 3 && count_lines(host, ", remote, ") == 6 && count_lines(host, ", bot") == 3,
               "nine people on three machines and three bots");
    host->read = host->length;

    /* Everyone walks, looks around and shoots. */
    for (int i = 0; i < 3; i++) {
        type(&s_machines[i], "proof_move 1");
    }
    pass_time(WALK_SECONDS);
    type(four, "say hello from the big couch");
    (void)expect(host, "Cora: hello from the big couch");
    (void)expect(two, "Cora: hello from the big couch");
    (void)expect(four, "Cora: hello from the big couch");
    type(host, "say welcome all");
    (void)expect(two, "Hosta: welcome all");
    (void)expect(four, "Hosta: welcome all");
    for (int i = 0; i < 3; i++) {
        type(&s_machines[i], "proof_move 0");
    }
    pass_time(REST_SECONDS);

    const Status on_host = status_of(host, false);
    const Status on_two = status_of(two, true);
    const Status on_four = status_of(four, true);
    printf("loss %u percent: digest %016llx, %016llx and %016llx, equal steps %llu of %llu and %llu of %llu\n", loss_percent,
           on_host.digest, on_two.digest, on_four.digest, on_two.equal, on_two.checked, on_four.equal, on_four.checked);
    Test_Check(on_host.seats == 3 && on_host.views == 3, "the host draws its three seats alone");
    Test_Check(on_two.seats == 2 && on_two.views == 2, "the second machine draws its two seats alone");
    Test_Check(on_four.seats == 4 && on_four.views == 4, "the third machine draws its four seats alone");
    Test_Check(on_host.people == 9 && on_two.people == 9 && on_four.people == 9, "all machines count nine people");
    Test_Check(on_host.players == 12 && on_two.players == 12 && on_four.players == 12, "and twelve fighters");
    Test_Check(on_host.digest == on_two.digest && on_host.digest == on_four.digest, "the worlds at rest are equal");
    Test_Check(on_two.checked > PROOF_STEPS / 4 && on_two.equal == on_two.checked && on_four.checked > PROOF_STEPS / 4 &&
                   on_four.equal == on_four.checked,
               "every step that a machine received whole equals that of the host");

    /* The host sends the machine of one player away, and its place is free again. */
    ask(host, "net_players");
    const char *line = expect(host, "Bert 2");
    const unsigned slot = (unsigned)number_after(line, "slot ", 10);
    type(host, "net_kick %u", slot);
    (void)expect(host, "Bert left: the host sent it away");
    (void)expect(two, "the match is over: the host sent it away");
    (void)expect(four, "Bert left");
    type(third, "net_connect 127.0.0.1:%u 1", join_port);
    (void)expect(third, "joined with 1 player");
    (void)expect(host, "Dora joined");

    type(four, "net_disconnect");
    (void)expect(four, "left the match");
    (void)expect(host, "Cora left: it left");
    pass_time(0.1);
    ask(host, "net_status");
    line = expect(host, "people");
    Test_Check(strstr(line, "players 12 of 12, people 4") != NULL, line);
    type(host, "net_disconnect");
    (void)expect(host, "left the match");
    (void)expect(third, "the match is over: the host closed the match");
    for (int i = 0; i < s_open; i++) {
        stop_machine(&s_machines[i]);
    }
    stop_relay();
}

/* A match with a passphrase takes the right one alone. */
static void passphrase(void) {
    const uint16_t port = free_port();
    Machine *host = start_machine("Hosta");
    type(host, "net_passphrase abc");
    (void)expect(host, "usage: net_passphrase");
    type(host, "net_passphrase \"open sesame\"");
    (void)expect(host, "the next match asks for the passphrase");
    type(host, "net_host %u hopeless 0 1 4", port);
    (void)expect(host, "0 local seats");
    Machine *guest = start_machine("Bert");
    type(guest, "net_connect 127.0.0.1:%u 1 \"open barley\"", port);
    (void)expect(guest, "the match is over: the passphrase is wrong");
    type(guest, "net_connect 127.0.0.1:%u 1 \"open sesame\"", port);
    (void)expect(guest, "joined with 1 player");
    (void)expect(host, "Bert joined");
    ask(host, "net_status");
    Test_Check(strstr(expect(host, "local seats"), "local seats 0, local views 0") != NULL, "a host without seats draws nothing");
    /* Four more people fit on the machine but not in the match. */
    type(guest, "net_disconnect");
    (void)expect(guest, "left the match");
    (void)expect(host, "Bert left");
    stop_machine(guest);
    stop_machine(host);
}

/* Each command names its use when a word is wrong, and says so without a match. */
static void commands(void) {
    static const char *const wrong[][2] = {
        {"net_host 0", "usage: net_host"},
        {"net_host 27960 hopeless 9", "usage: net_host"},
        {"net_host 27960 hopeless 1 16", "usage: net_host"},
        {"net_host 27960 hopeless 1 1 17", "usage: net_host"},
        {"net_host 27960 nowhere", "net_host: no arena is named nowhere"},
        {"net_host 27960 hopeless 8 1 7", "net_host: 8 local seats do not fit in 7 players"},
        {"net_connect", "usage: net_connect"},
        {"net_connect example.org", "usage: net_connect"},
        {"net_connect 127.0.0.1 0", "usage: net_connect"},
        {"net_connect 127.0.0.1 9", "usage: net_connect"},
        {"net_disconnect now", "usage: net_disconnect"},
        {"net_disconnect", "no network match is running"},
        {"net_status all", "usage: net_status"},
        {"net_status", "no network match is running"},
        {"net_players all", "usage: net_players"},
        {"net_players", "no network match is running"},
        {"net_kick", "usage: net_kick"},
        {"net_kick peer99", "usage: net_kick"},
        {"net_kick 3", "no network match is running"},
        {"say", "usage: say"},
        {"say hello", "no network match is running"},
    };
    Machine *machine = start_machine("Hosta");
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        ask(machine, wrong[i][0]);
        (void)expect(machine, wrong[i][1]);
    }
    const uint16_t port = free_port();
    type(machine, "net_port %u; net_max_peers 1; net_max_players 6; net_rate 10; net_host", port);
    (void)expect(machine, "1 local seats, up to 1 other machines, 6 players");
    ask(machine, "net_host");
    (void)expect(machine, "leave it with net_disconnect");
    ask(machine, "net_kick 0");
    (void)expect(machine, "that is this machine");
    ask(machine, "net_kick 5");
    (void)expect(machine, "nobody plays in slot 5");
    ask(machine, "net_kick peer7");
    (void)expect(machine, "no machine 7 is in the match");
    ask(machine, "net_status");
    (void)expect(machine, "snapshots 10 a second");
    stop_machine(machine);
}

int main(int argc, char **argv) {
    const char *name = argc > 1 ? argv[1] : "";
    (void)signal(SIGPIPE, SIG_IGN);
    if (strcmp(name, "seats_0") == 0) {
        play(0);
    } else if (strcmp(name, "seats_10") == 0) {
        play(10);
    } else if (strcmp(name, "passphrase") == 0) {
        passphrase();
    } else if (strcmp(name, "commands") == 0) {
        commands();
    } else {
        Test_Check(0, "unknown case");
    }
    return 0;
}
