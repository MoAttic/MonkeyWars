/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller movies keyed to the guest's own poll count, so a replay is the same
 * run at any host speed. N64C_TAS_PLAY names a raw movie that replaces channel 0
 * (one "BUTTONS STICK_X STICK_Y" line per poll, hex buttons, decimal stick);
 * after its last line the live input source takes over (neutral when there is
 * none), and N64C_TAS_EXIT_AFTER polls later the process exits 0. N64C_TAS_RECORD appends every poll's channel 0 in the
 * same format, flushed per line, so a crash leaves the polls it reached.
 * N64C_TAS_SHOT_EVERY and N64C_TAS_SHOT_DIR ask the frame loop for a
 * picture every N polls, to compare with the oracle's at the same poll.
 * N64C_TAS_TRACE_DRAWS=POLL:PATH writes the draw trace of the first graphics task from poll POLL (n64c_dltrace.h).
 * N64C_TAS_HASH writes "<poll> <hash>" of all guest RDRAM at every poll and N64C_TAS_DUMP_AT=P with
 * N64C_TAS_DUMP_PATH writes RDRAM at poll P: two runs of one movie must give the same lines, and two dumps
 * at the first differing poll name the addresses that carry run-to-run state (seeds, clocks, host pointers). Both read
 * RDRAM with every word that points into host code as N64C_TAS_CODE_WORD (n64c_tas_canon_code), so the trace does
 * not depend on the host build's code layout: on ELF the code is [__executable_start, etext), on Windows the executable
 * sections the loaded image's PE headers name (n64c_tas_pe_code_range over __ImageBase).
 * N64C_TAS_STATE=<spec> (tas_state.h) reads the game state as typed elements, per symbol: N64C_TAS_STATE_HASH=<file>
 * writes "<poll> <symbol>:<hash> ..." (the symbols that changed) at every poll, and N64C_TAS_STATE_AT=P1,P2 with N64C_TAS_STATE_DIR=<dir> writes
 * the canonical bytes of every symbol at those polls (state-<poll>.bin), so two sides with different byte order compare.
 * N64C_INPUT=<path> is a live controller driven by another process (the TAS page): the port binds a Unix datagram
 * socket there ("@name": Linux abstract namespace). One input path, two sources: channel 0 comes from the movie until live input takes over, then from
 * the socket for the rest of the run. Without a movie live input holds from the first poll; with one, the datagram
 * "take" switches at the poll that reads it (the movie stops, N64C_TAS_EXIT_AFTER no longer applies, and the frame
 * loop drops to real time, n64c_tas_live_taken; until the first live pad comes the guest is held in that poll, no poll,
 * VI or clock, so a take never feeds it neutral pads nobody sent); the datagram "release" after a take hands the run back: neutral input from
 * the next poll (the input the run is given from then on, recorded like any other), the frame loop returns to the run's own speed (n64c_tas_live_released), the movie does not resume and
 * recording goes on; N64C_TAS_TAKE_AT=P makes the same switch by itself at poll P (the first
 * P polls come from the movie, poll P+1 on from the socket), so a retry from a chosen poll is exact. Each datagram "SEQ BUTTONS STICK_X STICK_Y" (decimal SEQ, hex
 * buttons) is the pad from the next poll on; pads sent before a take are dropped. Every poll reads all waiting
 * datagrams: the pad is the newest, plus any button held in an older one, so a press shorter than one poll still
 * reaches the game. Polls are recorded like any other (N64C_TAS_RECORD), so a run taken over mid-movie replays as
 * the movie's prefix plus the human's polls; n64c_tas_live_seq names the newest SEQ applied, which the live picture
 * carries so a viewer can time key -> frame.
 * The poll gate (on the same socket, with or without a take) holds the run on its own poll count: the datagram "hold"
 * stops the run before its next poll and waits on the socket (no timer) until one says otherwise; "step N" lets N more
 * polls through and holds again, "seek P" runs unpaced to poll P (P >= the polls taken) and holds there, "run" leaves
 * the hold at the run's own speed. N64C_TAS_HOLD_AT=P holds at poll P by itself (a seek from the start, which is how a
 * rewind is made: a new run held at the earlier poll). Held at poll P means P polls were taken and the next is not.
 * The log says "held at poll P" and "running from poll P". A run that never holds pays one compare per poll. */
#include "n64c_debug_switches.h"
#include "n64c_tas.h"
#include "../n64c_os.h"
#include "n64c_hook.h"
#include "../core/n64c_memory.h"
#include "../core/n64c_internal.h"
#include "tas_state.h"
#include "../core/n64c_wake.h"
#include "../os/n64c_host.h"
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#ifndef _WIN32
#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

static int started;
static FILE *play, *record;
static long exit_after = -1, polls, played, take_at = -1;
static int play_done;
static long shot_every;
static const char *shot_dir;
static atomic_long shot_due = -1;
static FILE *trace, *hash;
static unsigned long long host_end;        /* the end of the host data every build of the pair reads as one word, 0 for the end of the code */
static FILE *skip_hash;                    /* N64C_TAS_SKIP_HASH: "<poll> <hash of range 0> <hash of range 1> ..." before the skip */
static N64cTasSkip skips[N64C_TAS_SKIP_MAX]; /* N64C_TAS_SKIP: the ranges the hash and dump leave out */
static int skip_count;
static uint64_t skip_hashes[N64C_TAS_SKIP_MAX];
static long dump_at = -1;
static const char *dump_path;
static struct ts_spec state;
static struct ts_polls state_at;
static struct ts_polls shot_at; /* N64C_TAS_SHOT_AT: polls that ask for a picture and for the window's own */
static FILE *state_hash;
static const char *state_dir;
static long draws_at = -1;
static const char *draws_path;
static int live = -1;
static int pads = 1; /* N64C_PADS: controllers the guest sees (1..MAXCONTROLLERS); a movie line holds that many pads */
static OSContPad live_pad[MAXCONTROLLERS];
static unsigned live_held[MAXCONTROLLERS];
static int live_fresh[MAXCONTROLLERS];
static atomic_int taken, released;
static int take_waiting; /* a take switched the source and no live pad came yet: the poll holds the guest until one does */
static atomic_ulong live_seq;
static long gate_until = -1;   /* hold once this many polls were taken; below 0 the gate is open */
static int gate_seeking;       /* running unpaced to gate_until */
static atomic_uint gate_epoch; /* moves when the gate closes or opens, so the frame loop restarts its pacing */

#ifdef _WIN32
/* Live input from another process is a Unix datagram socket (Linux and Android); the Windows build runs without it. */
static void live_open(const char *path)
{
    fprintf(stderr, "n64c-tas: no live input on Windows, input %s ignored\n", path);
}
static void live_drain(void) {}
static void gate_wait(void) {}
#else
/* "@name" is a Linux abstract socket (no file, no path length limit from the run folder); anything else a path.
 * A socket that cannot be bound leaves the run without live input (one warning), never stops it. */
static void live_open(const char *path)
{
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    size_t len = strlen(path);
    if (len >= sizeof addr.sun_path) {
        fprintf(stderr, "n64c-tas: input name too long, no live input: %s\n", path);
        return;
    }
    socklen_t size = sizeof addr;
    if (path[0] == '@') {
        memcpy(addr.sun_path + 1, path + 1, len - 1); /* sun_path[0] stays 0: the abstract namespace */
        size = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + len);
    } else {
        memcpy(addr.sun_path, path, len);
        unlink(path); /* a socket left by an earlier run of the same folder */
    }
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0 || bind(fd, (struct sockaddr *)&addr, size)) {
        fprintf(stderr, "n64c-tas: cannot bind input %s, no live input\n", path);
        if (fd >= 0) close(fd);
        return;
    }
    live = fd;
    fprintf(stderr, "n64c-tas: live input on %s\n", path);
}

/* Blocks until the socket has a datagram or a quit was asked (n64c_wake.h): the self pipe's end is polled beside the socket,
 * so the wake is a descriptor, not a timer or a flag read on a timer. The caller drains the socket and checks the quit. */
static void gate_wait(void)
{
    struct pollfd wait[2] = {{.fd = live, .events = POLLIN}, {.fd = n64c_wake_fd(), .events = POLLIN}};
    while (poll(wait, 2, -1) < 0 && errno == EINTR) {}
}

/* The gate's datagrams: "hold", "step N", "seek P", "run". 0 when `msg` is not one of them. */
static int gate_datagram(const char *msg)
{
    long n;
    if (!strcmp(msg, "hold")) {
        gate_until = polls;
    } else if (!strcmp(msg, "run")) {
        gate_until = -1;
        gate_seeking = 0;
    } else if (!strncmp(msg, "step", 4)) {
        if (sscanf(msg + 4, "%ld", &n) != 1) n = 1;
        if (n < 1) goto bad;
        gate_until = polls + n;
        gate_seeking = 0;
    } else if (!strncmp(msg, "seek ", 5)) {
        if (sscanf(msg + 5, "%ld", &n) != 1 || n < polls) goto bad;
        gate_until = n;
        gate_seeking = n > polls;
    } else {
        return 0;
    }
    atomic_fetch_add(&gate_epoch, 1);
    return 1;
bad:
    fprintf(stderr, "n64c-tas: bad gate datagram %s at poll %ld\n", msg, polls);
    return 1;
}

/* Drains the socket: a take switches the source; the newest pad wins, older held buttons count for this poll only. */
static void live_drain(void)
{
    char msg[64];
    for (;;) {
        ssize_t n = recv(live, msg, sizeof msg - 1, 0);
        if (n < 0) break;
        msg[n] = 0;
        if (gate_datagram(msg)) continue;
        if (!strncmp(msg, "take", 4)) {
            if (!atomic_exchange(&taken, 1)) {
                fprintf(stderr, "n64c-tas: live input took over at poll %ld\n", polls + 1);
                take_waiting = 1;
            }
            atomic_store(&released, 0);
            continue;
        }
        if (!strncmp(msg, "release", 7)) {
            if (atomic_load(&taken)) {
                atomic_store(&released, 1);
                atomic_store(&taken, 0);
                take_waiting = 0;
                memset(live_pad, 0, sizeof live_pad);
                memset(live_held, 0, sizeof live_held);
                memset(live_fresh, 0, sizeof live_fresh);
                fprintf(stderr, "n64c-tas: live input released at poll %ld\n", polls + 1);
            }
            continue;
        }
        unsigned long seq;
        unsigned buttons;
        int x, y, who = 0;
        int got = sscanf(msg, "%lu %x %d %d %d", &seq, &buttons, &x, &y, &who);
        if (got < 4 || buttons > 0xffff || x < -128 || x > 127 || y < -128 || y > 127 || who < 0 || who >= pads) {
            fprintf(stderr, "n64c-tas: bad live input %s\n", msg);
            continue;
        }
        if (!atomic_load(&taken)) continue;
        if (live_fresh[who]) live_held[who] |= live_pad[who].button;
        live_pad[who] = (OSContPad){.button = (u16)buttons, .stick_x = (s8)x, .stick_y = (s8)y};
        atomic_store(&live_seq, seq);
        live_fresh[who] = 1;
        take_waiting = 0;
    }
}

#endif /* _WIN32 */

static void start(void)
{
    started = 1;
    const char *path = n64c_debug_env(N64cDebugTasPlay);
    if (path && *path && !(play = fopen(path, "r"))) {
        fprintf(stderr, "n64c-tas: cannot read %s\n", path);
        _Exit(2);
    }
    path = n64c_debug_env(N64cDebugTasRecord);
    if (path && *path && !(record = fopen(path, "a"))) {
        fprintf(stderr, "n64c-tas: cannot append %s\n", path);
        _Exit(2);
    }
    const char *every = n64c_debug_env(N64cDebugTasShotEvery);
    shot_dir = n64c_debug_env(N64cDebugTasShotDir);
    if (every && *every && shot_dir && *shot_dir) shot_every = strtol(every, NULL, 10);
    if (shot_dir && *shot_dir) ts_polls_parse(n64c_debug_env(N64cDebugTasShotAt), &shot_at);
    path = n64c_debug_env(N64cDebugTasTrace);
    if (path && *path && !(trace = fopen(path, "w"))) {
        fprintf(stderr, "n64c-tas: cannot write %s\n", path);
        _Exit(2);
    }
    path = n64c_debug_env(N64cDebugTasHash);
    if (path && *path && !(hash = fopen(path, "w"))) {
        fprintf(stderr, "n64c-tas: cannot write %s\n", path);
        _Exit(2);
    }
    path = n64c_debug_env(N64cDebugTasSkip);
    if (path && *path && (skip_count = n64c_tas_skip_parse(path, skips, N64C_TAS_SKIP_MAX)) < 0) {
        fprintf(stderr, "n64c-tas: bad skip list %s\n", path); /* no switch name here: a release executable must not hold one */
        _Exit(2);
    }
    path = n64c_debug_env(N64cDebugTasHostEnd);
    if (path && *path) {
        char *end;
        host_end = strtoull(path, &end, 16);
        if (end == path || *end) {
            fprintf(stderr, "n64c-tas: bad host end %s\n", path);
            _Exit(2);
        }
    }
    path = n64c_debug_env(N64cDebugTasSkipHash);
    if (path && *path && !(skip_hash = fopen(path, "w"))) {
        fprintf(stderr, "n64c-tas: cannot write %s\n", path);
        _Exit(2);
    }
    const char *at = n64c_debug_env(N64cDebugTasDumpAt);
    dump_path = n64c_debug_env(N64cDebugTasDumpPath);
    if (at && *at) {
        if (!dump_path || !*dump_path) {
            fprintf(stderr, "n64c-tas: tas dump at needs tas dump path\n");
            _Exit(2);
        }
        dump_at = strtol(at, NULL, 10);
    }
    path = n64c_debug_env(N64cDebugTasState);
    if (path && *path) {
        if (ts_load(path, &state)) {
            fprintf(stderr, "n64c-tas: cannot read state spec %s\n", path);
            _Exit(2);
        }
        const char *out = n64c_debug_env(N64cDebugTasStateHash);
        if (out && *out && !(state_hash = fopen(out, "w"))) {
            fprintf(stderr, "n64c-tas: cannot write %s\n", out);
            _Exit(2);
        }
        state_dir = n64c_debug_env(N64cDebugTasStateDir);
        ts_polls_parse(n64c_debug_env(N64cDebugTasStateAt), &state_at);
    }
    path = n64c_debug_env(N64cDebugTasTraceDraws);
    if (path && *path) {
        char *end;
        draws_at = strtol(path, &end, 10);
        if (end == path || *end != ':' || !end[1] || draws_at < 0) {
            fprintf(stderr, "n64c-tas: tas trace draws must be POLL:PATH, got %s\n", path);
            _Exit(2);
        }
        draws_path = end + 1;
    }
    path = n64c_debug_env(N64cDebugInput);
    if (path && *path) {
        live_open(path);
        if (live >= 0 && !play) atomic_store(&taken, 1);
    }
    const char *hold = n64c_debug_env(N64cDebugTasHoldAt);
    if (hold && *hold) {
        char *end;
        long at = strtol(hold, &end, 10);
        if (*end || at < 0 || live < 0) {
            fprintf(stderr, "n64c-tas: tas hold at %s needs a poll number and input, ignored\n", hold);
        } else {
            gate_until = at;
            gate_seeking = at > 0;
        }
    }
    const char *count = n64c_debug_env(N64cDebugPads);
    if (count && *count) {
        long n = strtol(count, NULL, 10);
        if (n < 1 || n > MAXCONTROLLERS) {
            fprintf(stderr, "n64c-tas: pads is 1..%d, got %s\n", MAXCONTROLLERS, count);
            _Exit(2);
        }
        pads = (int)n;
    }
    const char *take = n64c_debug_env(N64cDebugTasTakeAt);
    if (take && *take && live >= 0) take_at = strtol(take, NULL, 10);
    const char *after = n64c_debug_env(N64cDebugTasExitAfter);
    if (after && *after) exit_after = strtol(after, NULL, 10);
}

/* Reads the next movie line into the pads (one "BUTTONS X Y" triple per pad); returns 0 at the end of the movie. */
static int next(OSContPad *pad)
{
    char line[256];
    while (fgets(line, sizeof line, play)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        const char *at = line;
        for (int i = 0; i < pads; i++) {
            unsigned buttons;
            int x, y, used = 0;
            if (sscanf(at, "%x %d %d%n", &buttons, &x, &y, &used) != 3 || buttons > 0xffff || x < -128 || x > 127 ||
                y < -128 || y > 127) {
                fprintf(stderr, "n64c-tas: bad movie line after poll %ld (%d pads): %s", played, pads, line);
                _Exit(2);
            }
            at += used;
            pad[i] = (OSContPad){0};
            pad[i].button = (u16)buttons;
            pad[i].stick_x = (s8)x;
            pad[i].stick_y = (s8)y;
        }
        if (strspn(at, " \t\r\n") != strlen(at)) {
            fprintf(stderr, "n64c-tas: movie line has more than %d pads after poll %ld: %s", pads, played, line);
            _Exit(2);
        }
        played++;
        return 1;
    }
    return 0;
}
/* Eight independent 32-bit lanes (multiply-xorshift), folded into 64 bits at the end: order sensitive, and the lanes
 * run in parallel (SIMD where the CPU has a 32-bit vector multiply), so hashing 8 MB every poll stays cheap. */
#if (defined(__i386__) || defined(__x86_64__)) && defined(__GNUC__) && !defined(_WIN32) /* no ifunc on PE */
__attribute__((target_clones("avx2", "sse4.1", "default")))
#endif
uint64_t n64c_tas_hash_bytes(const void *data, size_t bytes)
{
    const unsigned char *p = data;
    uint32_t lane[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    size_t i = 0;
    for (; i + 32 <= bytes; i += 32)
        for (int k = 0; k < 8; k++) {
            uint32_t w;
            memcpy(&w, p + i + 4 * k, 4);
            lane[k] = (lane[k] ^ w) * 0x9E3779B1u;
            lane[k] ^= lane[k] >> 15;
        }
    uint64_t h = 0x9E3779B97F4A7C15ull ^ bytes;
    for (int k = 0; k < 8; k++) h = (h ^ lane[k]) * 0xFF51AFD7ED558CCDull;
    for (; i < bytes; i++) h = (h ^ p[i]) * 0x100000001B3ull;
    return h ^ (h >> 32);
}

size_t n64c_tas_canon_code(uint32_t *words, size_t count, uintptr_t lo, uintptr_t hi)
{
    size_t n = 0;
    for (size_t i = 0; i < count; i++)
        if (words[i] >= lo && words[i] < hi) { words[i] = N64C_TAS_CODE_WORD; n++; }
    return n;
}

size_t n64c_tas_canon_pins(uint32_t *words, size_t count)
{
    size_t n = 0;
    for (size_t i = 0; i < count; i++)
        if ((words[i] & 0xFF000000u) == N64C_TAS_PIN_TAG) { words[i] = N64C_TAS_CODE_WORD; n++; }
    return n;
}

size_t n64c_tas_canon_stack(uint32_t *words, size_t count, uintptr_t lo, uintptr_t hi)
{
    size_t n = 0;
    for (size_t i = 0; i < count; i++)
        if (words[i] >= lo && words[i] < hi) { words[i] = N64C_TAS_STACK_WORD; n++; }
    return n;
}

size_t n64c_tas_canon_tokens(uint32_t *words, size_t count)
{
    size_t n = 0;
    for (size_t i = 0; i < count; i++)
        if ((words[i] & ~N64C_CALLBACK_MASK) == N64C_CALLBACK_TAG) { words[i] = N64C_TAS_CODE_WORD; n++; }
    return n;
}

/* An expression of hex numbers, + and * (* binds tighter) with [E] the guest word at address E. */
typedef struct { const uint32_t *words; size_t count; uint32_t base; } ExprRam;

static int expr_sum(const char **p, const ExprRam *ram, uint64_t *out);

static int expr_atom(const char **p, const ExprRam *ram, uint64_t *out)
{
    if (**p == '[') {
        uint64_t address;
        (*p)++;
        int rc = expr_sum(p, ram, &address);
        if (rc) return rc;
        if (**p != ']') return -1;
        (*p)++;
        if (!ram->words) { *out = 0; return 0; } /* a syntax check reads no word */
        if (address < ram->base || (address & 3) || (address - ram->base) / 4 >= ram->count) return -2;
        *out = ram->words[(address - ram->base) / 4];
        return 0;
    }
    char *end;
    unsigned long long v = strtoull(*p, &end, 16);
    if (end == *p || **p == '-' || **p == '+') return -1;
    *p = end;
    *out = v;
    return 0;
}

static int expr_product(const char **p, const ExprRam *ram, uint64_t *out)
{
    int rc = expr_atom(p, ram, out);
    while (!rc && **p == '*') {
        uint64_t next;
        (*p)++;
        if ((rc = expr_atom(p, ram, &next)) == 0) *out *= next;
    }
    return rc;
}

static int expr_sum(const char **p, const ExprRam *ram, uint64_t *out)
{
    int rc = expr_product(p, ram, out);
    while (!rc && (**p == '+' || **p == '-')) {
        uint64_t next;
        int minus = **p == '-';
        (*p)++;
        if ((rc = expr_product(p, ram, &next)) != 0) break;
        if (minus && ram->words && next > *out) return -2; /* an address below 0 reads nothing */
        *out = minus ? *out - next : *out + next;
    }
    return rc;
}

int n64c_tas_expr_eval(const char *p, const uint32_t *words, size_t count, uint32_t base, uint64_t *out)
{
    ExprRam ram = {words, count, base};
    int rc = expr_sum(&p, &ram, out);
    return rc ? rc : (*p ? -1 : 0);
}

void n64c_tas_skip_resolve(const uint32_t *words, size_t count, uint32_t base, const N64cTasSkip *in, int n, N64cTasSkip *out)
{
    for (int i = 0; i < n; i++) {
        uint64_t lo, size;
        N64cTasSkip fixed = {0, 0, "", ""};
        if (!in[i].start[0]) {
            out[i] = in[i];
        } else if (!n64c_tas_expr_eval(in[i].start, words, count, base, &lo) && !n64c_tas_expr_eval(in[i].size, words, count, base, &size) &&
                   size && !(lo & 3) && lo >= base && lo < 0x100000000ull) {
            fixed.lo = (uint32_t)lo;
            fixed.hi = (uint32_t)(lo + size > 0xFFFFFFFFull ? 0xFFFFFFFFull : lo + size);
            out[i] = fixed;
        } else {
            out[i] = fixed;
        }
    }
}

int n64c_tas_skip_parse(const char *spec, N64cTasSkip *out, int max)
{
    int n = 0;
    while (spec && *spec) {
        const char *colon = strchr(spec, ':'), *comma = strchr(spec, ',');
        if (colon && (!comma || colon < comma)) { /* START:SIZE, both expressions read at every poll */
            size_t start_len = (size_t)(colon - spec), size_len = comma ? (size_t)(comma - colon - 1) : strlen(colon + 1);
            uint64_t unused;
            if (n >= max || !start_len || !size_len || start_len >= N64C_TAS_EXPR_MAX || size_len >= N64C_TAS_EXPR_MAX) return -1;
            memset(&out[n], 0, sizeof out[n]);
            memcpy(out[n].start, spec, start_len);
            memcpy(out[n].size, colon + 1, size_len);
            if (n64c_tas_expr_eval(out[n].start, NULL, 0, 0, &unused) == -1 || n64c_tas_expr_eval(out[n].size, NULL, 0, 0, &unused) == -1) return -1;
            n++;
            spec = comma ? comma + 1 : colon + 1 + size_len;
            continue;
        }
        char *end;
        unsigned long lo = strtoul(spec, &end, 16);
        if (end == spec || *end != '-') return -1;
        spec = end + 1;
        unsigned long hi = strtoul(spec, &end, 16);
        if (end == spec || hi <= lo || hi > 0xFFFFFFFFul || (*end && *end != ',')) return -1;
        if (n >= max) return -1;
        memset(&out[n], 0, sizeof out[n]);
        out[n].lo = (uint32_t)lo;
        out[n].hi = (uint32_t)hi;
        n++;
        spec = *end ? end + 1 : end;
    }
    return n;
}

size_t n64c_tas_skip_apply(uint32_t *words, size_t count, uint32_t base, const N64cTasSkip *ranges, int n, uint64_t *hashes)
{
    size_t zeroed = 0;
    for (int r = 0; r < n; r++) {
        uint64_t lo = ranges[r].lo < base ? 0 : ((uint64_t)ranges[r].lo - base) / 4;
        uint64_t hi = ranges[r].hi < base ? 0 : ((uint64_t)ranges[r].hi - base + 3) / 4;
        if (hi > count) hi = count;
        if (lo >= hi) {
            if (hashes) hashes[r] = 0;
            continue;
        }
        if (hashes) hashes[r] = n64c_tas_hash_bytes(words + lo, (size_t)(hi - lo) * 4);
        memset(words + lo, 0, (size_t)(hi - lo) * 4);
        zeroed += (size_t)(hi - lo);
    }
    return zeroed;
}

/* The host code range of a loaded PE image (its in-memory headers at image): [*lo, *hi) spans every executable section.
 * Pure over the bytes, so it builds and is tested on every platform; answers 0 when image holds no PE with code. The
 * one range runs from the first executable byte to the last, so it also covers sections between code sections (MinGW
 * puts .data and .rdata between .text and .init): those hold host addresses that move with the build as well.
 * Declared here, not in n64c_tas.h: only ram_canonical on _WIN32 and test_tas.c call it. */
int n64c_tas_pe_code_range(const void *image, uintptr_t *lo, uintptr_t *hi);
static uint32_t pe_u32(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; } /* PE is little-endian */
static uint16_t pe_u16(const unsigned char *p) { uint16_t v; memcpy(&v, p, 2); return v; }
int n64c_tas_pe_code_range(const void *image, uintptr_t *lo, uintptr_t *hi)
{
    const unsigned char *b = image;
    if (!b || b[0] != 'M' || b[1] != 'Z') return 0;
    const unsigned char *nt = b + pe_u32(b + 0x3C);                  /* IMAGE_DOS_HEADER.e_lfanew */
    if (memcmp(nt, "PE\0\0", 4)) return 0;
    unsigned sections = pe_u16(nt + 6);                              /* IMAGE_FILE_HEADER.NumberOfSections */
    const unsigned char *sec = nt + 24 + pe_u16(nt + 20);            /* past the optional header */
    uint32_t first = UINT32_MAX, end = 0;
    for (unsigned i = 0; i < sections; i++, sec += 40) {             /* IMAGE_SECTION_HEADER */
        if (!(pe_u32(sec + 36) & 0x20000000u)) continue;             /* IMAGE_SCN_MEM_EXECUTE */
        uint32_t va = pe_u32(sec + 12), size = pe_u32(sec + 8);      /* VirtualAddress, VirtualSize */
        if (va < first) first = va;
        if (va + size > end) end = va + size;
    }
    if (first >= end) return 0;
    *lo = (uintptr_t)b + first;
    *hi = (uintptr_t)b + end;
    return 1;
}

#ifdef _WIN32
extern char __ImageBase[]; /* MinGW ld and lld: the loaded image's IMAGE_DOS_HEADER */
#else
extern char __executable_start[], etext[]; /* GNU ld and lld: the host image's first byte and the end of its code */
#endif

/* The RDRAM image the hash and dump read: guest data holds native function pointers (the game's callback tables are
 * compiled for the host), whose values move whenever any host code changes size. Each word that points into host code
 * reads as N64C_TAS_CODE_WORD, so two builds that differ only in host code give the same trace. */
static const void *ram_canonical(const void *ram, u32 size)
{
    static uint32_t *canon;
    static u32 canon_size;
    if (!ram) return NULL;
    if (canon_size != size) {
        free(canon);
        canon_size = (canon = malloc(size)) ? size : 0;
        if (!canon) { fprintf(stderr, "n64c-tas: no memory for the canonical RDRAM image\n"); _Exit(2); }
    }
    memcpy(canon, ram, size);
#ifdef _WIN32
    static uintptr_t code_lo, code_hi;
    if (!code_hi && !n64c_tas_pe_code_range(__ImageBase, &code_lo, &code_hi)) {
        fprintf(stderr, "n64c-tas: the host image's PE headers name no executable section\n");
        _Exit(2);
    }
    n64c_tas_canon_code(canon, size / 4, code_lo, code_hi);
#else
    /* With a host end the range holds the data of the image too, up to the same address on both builds of a pair: a host
       object a record points to reads as one word whichever build holds it, and a game constant between the two ends of the
       two images is never read as an address by one build only. */
    n64c_tas_canon_code(canon, size / 4, (uintptr_t)__executable_start, host_end ? (uintptr_t)host_end : (uintptr_t)etext);
#endif
    if (host_end) n64c_tas_canon_pins(canon, size / 4); /* the 64 bit build names such a host object by a pin token */
    n64c_tas_canon_tokens(canon, size / 4); /* a 64 bit build holds a callback token where a 32 bit one holds the code address */
    {
        uintptr_t stack_lo, stack_hi;
        if (n64c_host_guest_stack_range(&stack_lo, &stack_hi)) n64c_tas_canon_stack(canon, size / 4, stack_lo, stack_hi);
    }
    if (skip_count) {
        N64cTasSkip fixed[N64C_TAS_SKIP_MAX]; /* every range is read from the whole image before the first is zeroed */
        n64c_tas_skip_resolve(canon, size / 4, N64C_GUEST_KSEG0, skips, skip_count, fixed);
        n64c_tas_skip_apply(canon, size / 4, N64C_GUEST_KSEG0, fixed, skip_count, skip_hashes);
    }
    return canon;
}

static void ram_state(void)
{
    u32 size = n64c_memory_ram_size();
    const void *ram = ram_canonical(size ? n64c_memory_ram(0, size) : NULL, size);
    if (hash) {
        fprintf(hash, "%ld %016llx\n", polls, ram ? (unsigned long long)n64c_tas_hash_bytes(ram, size) : 0ull);
        fflush(hash);
    }
    if (skip_hash && ram) {
        fprintf(skip_hash, "%ld", polls);
        for (int r = 0; r < skip_count; r++) fprintf(skip_hash, " %016llx", (unsigned long long)skip_hashes[r]);
        fputc('\n', skip_hash);
        fflush(skip_hash);
    }
    if (polls == dump_at) {
        FILE *f = fopen(dump_path, "wb");
        if (!f || !ram || fwrite(ram, 1, size, f) != size || fclose(f)) {
            fprintf(stderr, "n64c-tas: dump at poll %ld to %s failed\n", polls, dump_path);
            _Exit(2);
        }
        fprintf(stderr, "n64c-tas: dumped %u bytes at poll %ld\n", size, polls);
    }
}

static void state_poll(void)
{
    static uint64_t *now;
    static uint32_t *prev;
    static int started;
    u32 size = n64c_memory_ram_size();
    const uint8_t *ram = size ? n64c_memory_ram(0, size) : NULL;
    if (!ram) return;
    if (state_hash) {
        if (!now) {
            now = calloc(state.nsymbols, sizeof *now);
            prev = calloc(state.nsymbols, sizeof *prev);
        }
        ts_hash(&state, ram, now);
        ts_trace_line(state_hash, polls, &state, now, prev, &started);
    }
    if (state_dir && ts_wanted(&state_at, polls)) {
        char path[1024];
        snprintf(path, sizeof path, "%s/state-%ld.bin", state_dir, polls);
        FILE *f = fopen(path, "wb");
        if (!f || ts_dump(&state, ram, f) || fclose(f)) {
            fprintf(stderr, "n64c-tas: state dump at poll %ld to %s failed\n", polls, path);
            _Exit(2);
        }
    }
}

/* Defined by the boot's frame loop (boot/frame.c): its closing frame-rate line, written before the process ends here. */
#ifdef _WIN32
void n64c_boot_run_ended(void); /* boot/frame.c, always linked into the Windows game */
#else
void n64c_boot_run_ended(void) __attribute__((weak));
#endif
int n64c_tas_pads(void)
{
    if (!started) start();
    return pads;
}
/* The gate is closed: wait on the socket until a datagram opens it. */
static void gate_hold(void)
{
    gate_seeking = 0;
    atomic_fetch_add(&gate_epoch, 1);
    fprintf(stderr, "n64c-tas: held at poll %ld\n", polls);
    fflush(stderr);
    while (gate_until >= 0 && polls >= gate_until && !n64c_wake_requested()) {
        gate_wait();
        live_drain();
    }
    atomic_fetch_add(&gate_epoch, 1);
    fprintf(stderr, "n64c-tas: running from poll %ld\n", polls);
    fflush(stderr);
}

/* A take switched channel 0 to the socket before any live pad came: the guest is held in this poll (no poll, VI or
 * clock, as the options screen holds it) until the first live pad or a release, so the switch never feeds the guest
 * neutral pads the player never sent, and the recorded movie holds only pads the run was given. */
static void take_hold(void)
{
    atomic_fetch_add(&gate_epoch, 1);
    fprintf(stderr, "n64c-tas: held for live input at poll %ld\n", polls);
    fflush(stderr);
    while (take_waiting && !n64c_wake_requested()) {
        gate_wait();
        live_drain();
    }
    atomic_fetch_add(&gate_epoch, 1);
    fprintf(stderr, "n64c-tas: running from poll %ld\n", polls);
    fflush(stderr);
}

void n64c_tas_poll(OSContPad *pad)
{
    if (!started) start();
    if (take_at >= 0 && polls >= take_at && !atomic_exchange(&taken, 1)) {
        fprintf(stderr, "n64c-tas: live input took over at poll %ld (tas take at)\n", polls + 1);
        take_waiting = live >= 0;
    }
    if (live >= 0) live_drain();
    for (;;) { /* a take drained while the gate holds is held for its first pad in this same poll, and the reverse */
        if (n64c_wake_requested()) { /* a quit was asked: no hold stands, the run goes on to the frame loop that closes it */
            if (gate_until >= 0 || take_waiting) {
                fprintf(stderr, "n64c-tas: quit asked, hold released at poll %ld\n", polls);
                fflush(stderr);
            }
            gate_until = -1;
            gate_seeking = 0;
            take_waiting = 0;
            break;
        }
        if (take_waiting) take_hold();
        else if (gate_until >= 0 && polls >= gate_until) gate_hold();
        else break;
    }
    if (play && !atomic_load(&taken) && !atomic_load(&released)) {
        if (!play_done && !next(pad)) {
            play_done = 1;
            fprintf(stderr, "n64c-tas: movie ended at poll %ld\n", played);
        }
        if (play_done) {
            if (exit_after >= 0 && polls - played >= exit_after) {
                fprintf(stderr, "n64c-tas: done polls=%ld\n", polls);
                if (N64C_LINKED(n64c_boot_run_ended))
                    n64c_boot_run_ended();
                fflush(stderr);
                if (__lsan_do_leak_check) /* _Exit skips LSan's atexit check: a sanitized run reports its leaks here */
                    __lsan_do_leak_check();
                _Exit(0);
            }
        }
    }
    if (atomic_load(&released))
        for (int i = 0; i < pads; i++) pad[i] = (OSContPad){0}; /* let go: neutral input, the run and its recording go on */
    else if (atomic_load(&taken))
        for (int i = 0; i < pads; i++) {
            pad[i] = live_pad[i];
            pad[i].button |= (u16)live_held[i];
            live_held[i] = 0;
            live_fresh[i] = 0;
        }
    polls++;
    if (hash || dump_at >= 0) ram_state();
    if (state.nruns) state_poll();
    if (trace) { fprintf(trace, "%ld %u\n", polls, (unsigned)n64c_vi_retrace_count()); fflush(trace); }
    if ((shot_every > 0 && polls % shot_every == 0) || ts_wanted(&shot_at, polls)) atomic_store(&shot_due, polls);
    if (n64c_trace_reach_tick) n64c_trace_reach_tick(polls); /* the reach stream (boot/trace.c), if this build has one */
    if (record) {
        for (int i = 0; i < pads; i++)
            fprintf(record, "%s%04x %d %d", i ? " " : "", pad[i].button, pad[i].stick_x, pad[i].stick_y);
        fputc('\n', record);
        fflush(record);
    }
}

long n64c_tas_poll_count(void)
{
    return polls;
}

/* The sanitizer runtime (a RAGE_DECOMP_SANITIZE build; nothing else calls this) calls this once per finished report
 * (ASan, UBSan) with its "SUMMARY: ..." line, in place of its own printing. The line goes to stderr as the runtime
 * would print it, followed by the controller poll the report belongs to, so tas play can file the report under its
 * movie and poll (decomp tas_sanitize). */
void __sanitizer_report_error_summary(const char *summary)
{
    fprintf(stderr, "%s\nn64c-san: poll=%ld\n", summary, polls);
    fflush(stderr);
}

FILE *n64c_tas_draw_trace(void)
{
    if (draws_at < 0 || polls < draws_at)
        return NULL;
    draws_at = -1;
    FILE *file = fopen(draws_path, "w");
    if (!file)
        fprintf(stderr, "n64c-tas: cannot write %s\n", draws_path);
    return file;
}
long n64c_tas_take_shot(void) { return atomic_exchange(&shot_due, -1); }
const char *n64c_tas_shot_dir(void) { return shot_dir; }
int n64c_tas_shot_window(long poll) { return ts_wanted(&shot_at, poll); }
unsigned long n64c_tas_live_seq(void) { return atomic_load(&live_seq); }
unsigned n64c_tas_gate_epoch(void) { return atomic_load(&gate_epoch); }
int n64c_tas_gate_seeking(void) { return gate_seeking; }
int n64c_tas_live_taken(void) { return atomic_load(&taken); }
int n64c_tas_live_released(void) { return atomic_load(&released); }
int n64c_tas_playing(void)
{
    const char *path = n64c_debug_env(N64cDebugTasPlay);
    return path != NULL && path[0] != '\0';
}
