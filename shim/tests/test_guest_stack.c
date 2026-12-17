/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The guest thread stacks (os/n64c_host.h): the stacks sit at 0x60000000 when that range is free, and anywhere else in the band
 * below the guest windows when something already holds it (a graphics driver, an overlay or a DLL). A taken address never
 * stops a boot while the band has room; only a band with no room left is the named stop boot-missing: guest-stack-address.
 * Each case runs in a child copy of this program, so the band it fills and the stop it may reach end with it. The same file
 * runs on Linux and on Windows x86_64 (under wine when cross built). */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#include "../core/n64c_internal.h"
#include "../os/n64c_host.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__) || (defined(_WIN32) && defined(__x86_64__))
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
/* The game's named stop (boot/missing.c), which the shim names without a weak reference on Windows (n64c_diag.h). */
long long n64c_boot_missing(const char *symbol)
{
    fprintf(stderr, "boot-missing: %s\n", symbol);
    fflush(stderr);
    _Exit(78);
}
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

enum { SLOT_BYTES = 0x110000, STACK_BYTES = 0x100000, GUARD_BYTES = 0x10000, SLOTS = 64, GRANULE = 0x10000 };
#define PREFERRED ((uintptr_t)0x60000000u)
#define FLOOR ((uintptr_t)0x20000000u)
#define CEILING ((uintptr_t)0x80000000u)
#define TOTAL ((size_t)SLOTS * SLOT_BYTES)

extern unsigned int n64c_guest_word(const void *host);
extern void *n64c_guest_pointer(unsigned int word);

static int checks;
#define CHECK(value) do { checks++; if (!(value)) { fprintf(stderr, "FAIL guest_stack:%d: %s\n", __LINE__, #value); fflush(stderr); _Exit(1); } } while (0)

/* Hold [at, at+bytes) the way another module would: 1 when the test now owns exactly that range. */
static int occupy(uintptr_t at, size_t bytes)
{
#if defined(_WIN32)
    void *got = VirtualAlloc((void *)at, bytes, MEM_RESERVE, PAGE_NOACCESS);
    if (got && got != (void *)at) VirtualFree(got, 0, MEM_RELEASE);
    return got == (void *)at;
#else
    void *got = mmap((void *)at, bytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
    if (got != MAP_FAILED && got != (void *)at) munmap(got, bytes);
    return got == (void *)at;
#endif
}

/* The stacks of every slot lie in the band, clear of each held range, and each one can be written end to end. */
static void check_stacks(const uintptr_t *held, size_t held_count)
{
    unsigned char *first = n64c_host_guest_stack(0, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
    CHECK(first != NULL);
    uintptr_t lo = 0, hi = 0;
    CHECK(n64c_host_guest_stack_range(&lo, &hi));
    CHECK(lo % GRANULE == 0 && hi - lo == TOTAL);
    CHECK(lo >= FLOOR && hi <= CEILING);
    CHECK((uintptr_t)first == lo + GUARD_BYTES);
    for (size_t i = 0; i < held_count; i++) CHECK(held[i] + GRANULE <= lo || held[i] >= hi);
    for (int slot = 0; slot < SLOTS; slot += 21) {
        unsigned char *stack = n64c_host_guest_stack(slot, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
        CHECK(stack == first + (size_t)slot * SLOT_BYTES);
        stack[0] = 1;
        stack[STACK_BYTES - 1] = 2;
        CHECK(n64c_host_in_guest_stack((uintptr_t)stack) && n64c_host_in_guest_stack((uintptr_t)stack + STACK_BYTES - 1));
    }
    CHECK(!n64c_host_in_guest_stack(lo - 1) && !n64c_host_in_guest_stack(hi));
}

static void case_free(void)
{
    unsigned char *stack = n64c_host_guest_stack(0, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
    CHECK(stack == (unsigned char *)PREFERRED + GUARD_BYTES);
    check_stacks(NULL, 0);
}

/* What the driver did on the crash report's machine: 0x60000000 is held before the first guest thread starts. */
static void case_taken(void)
{
    const uintptr_t held[] = {PREFERRED};
    CHECK(occupy(PREFERRED, GRANULE));
    check_stacks(held, 1);
}

/* Every candidate from 0x60000000 up to the guest windows is cut by a held page every 32 MiB, and so are two 16 and 48 MiB
 * below it: the stacks go below the lower one, to the first hole of the band that is wide enough. */
static void case_many(void)
{
    uintptr_t held[32];
    size_t count = 0;
    for (uintptr_t at = PREFERRED; at < CEILING; at += 0x2000000u) {
        CHECK(occupy(at, GRANULE));
        held[count++] = at;
    }
    held[count++] = PREFERRED - 0x1000000u;
    CHECK(occupy(held[count - 1], GRANULE));
    held[count++] = PREFERRED - 0x3000000u;
    CHECK(occupy(held[count - 1], GRANULE));
    check_stacks(held, count);
    uintptr_t lo = 0, hi = 0;
    CHECK(n64c_host_guest_stack_range(&lo, &hi) && hi <= PREFERRED - 0x3000000u);
}

/* Guest threads run on the moved stacks, and the words of their locals lead back to the same locals. */
static unsigned seen;
static void local_words(void *arg)
{
    volatile int local[4] = {1, 2, 3, 4};
    CHECK(n64c_host_in_guest_stack((uintptr_t)&local[2]));
    const unsigned int word = n64c_guest_word((const void *)&local[2]);
    CHECK(word != 0);
    CHECK(n64c_guest_pointer(word) == (void *)&local[2]);
    seen |= (unsigned)(uintptr_t)arg;
}
static OSThread first_thread, second_thread;
static void case_sched(void)
{
    CHECK(occupy(PREFERRED, GRANULE));
    CHECK(occupy(PREFERRED + 0x4000000u, GRANULE));
    n64c_sched_reset();
    osCreateThread(&first_thread, 1, local_words, (void *)1, NULL, 20);
    osCreateThread(&second_thread, 2, local_words, (void *)2, NULL, 10);
    osStartThread(&first_thread);
    osStartThread(&second_thread);
    n64c_sched_run_idle();
    CHECK(seen == 3 && n64c_sched_alive() == 0);
    uintptr_t lo = 0, hi = 0;
    CHECK(n64c_host_guest_stack_range(&lo, &hi) && (hi <= PREFERRED || lo >= PREFERRED + GRANULE));
    n64c_sched_reset();
}

/* main reserves the stacks before SDL, OpenGL or an audio driver loads: a driver that asks for 0x60000000 afterwards does not
 * get it, and the first guest thread finds its stack at 0x60000000. */
static void case_early(void)
{
    CHECK(n64c_host_guest_stack_reserve(SLOT_BYTES));
    CHECK(!occupy(PREFERRED, GRANULE));
    CHECK(!occupy(PREFERRED + TOTAL - GRANULE, GRANULE));
    CHECK(n64c_host_guest_stack_reserve(SLOT_BYTES)); /* a second call keeps the range it holds */
    case_free();
}

/* Windows: the launching process reserved the stacks' range at 0x60000000 in the suspended program (os_win32.c); the program
 * takes that reservation over instead of scanning past it. */
static void case_adopt(void)
{
#if defined(_WIN32)
    CHECK(occupy(PREFERRED, TOTAL));
    SetEnvironmentVariableA("N64C_LAUNCHED", "1");
    _putenv("N64C_LAUNCHED=1");
    CHECK(n64c_host_guest_stack_reserve(SLOT_BYTES));
    case_free();
#endif
}

/* No hole of the stacks' size is left anywhere in the band: then, and only then, the boot stops with the named line. */
static void case_full(void)
{
    for (uintptr_t at = FLOOR; at < CEILING;) {
        if (CEILING - at >= 0x1000000u && occupy(at, 0x1000000u)) { at += 0x1000000u; continue; }
        (void)occupy(at, GRANULE);
        at += GRANULE;
    }
    (void)n64c_host_guest_stack(0, STACK_BYTES, SLOT_BYTES, GUARD_BYTES);
    _Exit(0); /* reached only when a stack was placed in a full band: the parent reads exit 0 as the failure */
}

static const struct { const char *name; void (*body)(void); } cases[] = {
    {"free", case_free}, {"taken", case_taken}, {"many", case_many}, {"sched", case_sched}, {"early", case_early},
    {"adopt", case_adopt}, {"full", case_full},
};

/* Runs this program on one case with its stderr in log, and returns the case's exit status. */
static int child(const char *self, const char *name, const char *log)
{
#if defined(_WIN32)
    const char *argv[] = {self, name, log, NULL};
    return (int)_spawnv(_P_WAIT, self, argv);
#else
    char *argv[] = {(char *)self, (char *)name, (char *)log, NULL};
    pid_t pid;
    if (posix_spawn(&pid, self, NULL, NULL, argv, environ) != 0) return -1;
    int status = 0;
    if (waitpid(pid, &status, 0) != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
}
static void read_log(const char *log, char *text, size_t cap)
{
    FILE *f = fopen(log, "rb");
    size_t used = f ? fread(text, 1, cap - 1, f) : 0;
    if (f) fclose(f);
    text[used] = 0;
}

/* The program image is linked at a fixed address, as the game's is (cmake/decomp.cmake links -no-pie), so its place does not
 * move from run to run. ELF e_type: 2 fixed, 3 relocatable. */
static void fixed_image(void)
{
#if defined(__linux__) && !defined(__ANDROID__)
    unsigned char header[18];
    FILE *f = fopen("/proc/self/exe", "rb");
    CHECK(f != NULL);
    CHECK(fread(header, 1, sizeof header, f) == sizeof header);
    fclose(f);
    CHECK(memcmp(header, "\177ELF", 4) == 0);
    CHECK((header[16] | header[17] << 8) == 2);
#endif
}

int main(int argc, char **argv)
{
    if (argc == 3) {
        if (!freopen(argv[2], "wb", stderr)) return 2;
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
            if (!strcmp(argv[1], cases[i].name)) {
                cases[i].body();
                printf("guest_stack %s: %d checks\n", cases[i].name, checks);
                return 0;
            }
        return 2;
    }
    char self[4096];
#if defined(_WIN32)
    const DWORD length = GetModuleFileNameA(NULL, self, sizeof self);
    CHECK(length > 0 && length < sizeof self);
    const char *dir = getenv("TEMP");
    char log[4096];
    snprintf(log, sizeof log, "%s\\n64c_guest_stack_%lu.log", dir ? dir : ".", (unsigned long)GetCurrentProcessId());
#else
    const ssize_t length = readlink("/proc/self/exe", self, sizeof self - 1);
    CHECK(length > 0);
    self[length] = 0;
    char log[256];
    snprintf(log, sizeof log, "/tmp/n64c_guest_stack_%ld.log", (long)getpid());
#endif
    fixed_image();
    char text[4096];
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const int status = child(self, cases[i].name, log);
        read_log(log, text, sizeof text);
        const int want = cases[i].body == case_full ? 78 : 0;
        if (status != want) fprintf(stderr, "case %s: exit %d, want %d\n%s", cases[i].name, status, want, text);
        CHECK(status == want);
        if (cases[i].body == case_taken || cases[i].body == case_many || cases[i].body == case_sched)
            CHECK(strstr(text, "guest-stack: 0x60000000 is taken") != NULL); /* the move is named in the log */
        if (cases[i].body == case_full) CHECK(strstr(text, "boot-missing: guest-stack-address") != NULL);
    }
    remove(log);
    printf("guest_stack: %d checks, %u cases\n", checks, (unsigned)(sizeof cases / sizeof cases[0]));
    return 0;
}
#else
int main(void)
{
    printf("guest_stack: the system places guest thread stacks on this host\n");
    return 0;
}
#endif
