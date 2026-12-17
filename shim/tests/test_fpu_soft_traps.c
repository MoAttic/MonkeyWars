/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression tests for N64C_FPU_SOFT_TRAPS=1: hardware MXCSR and x87 FP traps stay masked across
 * thread init, all 256 guest FCSR control combinations, mask/restore, system reset, speculative
 * float divides hoisted before zero guards, sticky status flags, and Nav_SelectPlayerState with
 * zero ammo capacity. */
#define _GNU_SOURCE
#include "../core/n64c_internal.h"
#include "../core/n64c_memory.h"
#include "../core/n64c_system.h"
#include <fenv.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xmmintrin.h>

#if !defined(N64C_FPU_SOFT_TRAPS) || !N64C_FPU_SOFT_TRAPS
#error "test_fpu_soft_traps must be compiled with N64C_FPU_SOFT_TRAPS=1"
#endif

extern int n64c_test_nav_select_player_state_zero_capacity(unsigned char *ram);

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "FAIL:%d:%s\n", __LINE__, #x); exit(1); } } while (0)

static unsigned short read_x87_cw(void)
{
    unsigned short word = 0;
    __asm__ volatile("fnstcw %0" : "=m"(word));
    return word;
}

static void check_hw_traps_masked(void)
{
    CHECK(fegetexcept() == 0);
    CHECK((read_x87_cw() & 0x3Fu) == 0x3Fu);
    CHECK((_mm_getcsr() & (0x3Fu << 7)) == (0x3Fu << 7));
}

/* Explicit speculative float divide before the zero guard, matching what Clang -O2 hoists
 * when building without trapping math. */
static __attribute__((noinline)) float speculative_ammo_percent(int ammo_count, int capacity)
{
    volatile float raw = (float)ammo_count / (float)capacity * 100.0f;
    return (capacity != 0 && ammo_count != -1) ? raw : 100.0f;
}

/* Guarded source pattern from Nav_SelectPlayerState that optimizing compilers may hoist. */
static __attribute__((noinline)) float guarded_ammo_percent(int ammo_count, int capacity)
{
    if (capacity != 0 && ammo_count != -1) {
        return (float)ammo_count / (float)capacity * 100.0f;
    }
    return 100.0f;
}

static void failure(unsigned kind, const char *message)
{
    int fd[2];
    CHECK(pipe(fd) == 0);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        close(fd[0]);
        dup2(fd[1], 2);
        close(fd[1]);
        if (kind < 32) {
            (void)n64c_fpu_set_control(1u << kind);
        } else if (kind == 33) {
            _mm_setcsr(_mm_getcsr() | (1u << 15));
            (void)n64c_fpu_get_control();
        } else if (kind == 34) {
            _mm_setcsr(_mm_getcsr() ^ (1u << 13));
            (void)n64c_fpu_get_control();
        } else if (kind == 35) {
            _mm_setcsr(_mm_getcsr() ^ (1u << 9));
            (void)n64c_fpu_get_control();
        } else if (kind == 36) {
            (void)feenableexcept(FE_DIVBYZERO);
            (void)n64c_fpu_get_control();
        }
        _Exit(1);
    }
    close(fd[1]);
    char text[128] = {0};
    ssize_t bytes = read(fd[0], text, sizeof text - 1);
    close(fd[0]);
    CHECK(bytes >= 0);
    int status;
    CHECK(waitpid(pid, &status, 0) == pid);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 78);
    CHECK(strcmp(text, message) == 0);
}

static void *worker_thread_mode(void *arg)
{
    (void)arg;
    n64c_fpu_thread_start();
    int ok = (n64c_fpu_get_control() == 0x01000800u)
        && (fegetexcept() == 0)
        && ((read_x87_cw() & 0x3Fu) == 0x3Fu)
        && ((_mm_getcsr() & (0x3Fu << 7)) == (0x3Fu << 7))
        && (fegetround() == FE_TONEAREST)
        && ((_mm_getcsr() & ((1u << 15) | (1u << 6))) == ((1u << 15) | (1u << 6)));
    u32 prev = n64c_fpu_set_control(0x00000183u);
    ok = ok && (prev == 0x01000800u)
        && (n64c_fpu_get_control() == 0x00000183u)
        && (fegetexcept() == 0)
        && ((read_x87_cw() & 0x3Fu) == 0x3Fu)
        && ((_mm_getcsr() & (0x3Fu << 7)) == (0x3Fu << 7))
        && (fegetround() == FE_DOWNWARD)
        && ((_mm_getcsr() & ((1u << 15) | (1u << 6))) == 0);
    return (void *)(uintptr_t)ok;
}

static void test_thread_start_and_256_combinations(void)
{
    static const int modes[] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    static const unsigned sse_modes[] = {0, 3, 2, 1};

    CHECK(fesetenv(FE_DFL_ENV) == 0);
    CHECK(fesetround(FE_DOWNWARD) == 0);
    CHECK(feraiseexcept(FE_INEXACT) == 0);

    n64c_fpu_thread_start();
    CHECK(n64c_fpu_get_control() == 0x01000800u);
    CHECK(fegetround() == FE_TONEAREST);
    CHECK(((_mm_getcsr() >> 13) & 3u) == 0u);
    CHECK((_mm_getcsr() & ((1u << 15) | (1u << 6))) == ((1u << 15) | (1u << 6)));
    CHECK(fetestexcept(FE_ALL_EXCEPT) == 0);
    check_hw_traps_masked();

    /* Mirror SetN64_RunGameThread: __osSetFpcCsr(__osGetFpcCsr() | 0x400). */
    CHECK(n64c_fpu_set_control(n64c_fpu_get_control() | 0x400u) == 0x01000800u);
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    check_hw_traps_masked();

    u32 old = 0x01000c00u;
    for (u32 flush = 0; flush < 2; flush++) {
        for (u32 traps = 0; traps < 32; traps++) {
            for (u32 mode = 0; mode < 4; mode++) {
                u32 wanted = (flush << 24) | (traps << 7) | mode;
                CHECK(n64c_fpu_set_control(wanted) == old);
                CHECK(n64c_fpu_get_control() == wanted);
                CHECK(fegetround() == modes[mode]);
                CHECK(((_mm_getcsr() >> 13) & 3u) == sse_modes[mode]);
                CHECK(!!(_mm_getcsr() & (1u << 15)) == flush);
                CHECK(!!(_mm_getcsr() & (1u << 6)) == flush);
                check_hw_traps_masked();
                old = wanted;
            }
        }
    }
    CHECK(n64c_fpu_set_control(0) == old);
    check_hw_traps_masked();

    /* Hardware rounding mode works under soft traps. */
    for (unsigned mode = 0; mode < 4; mode++) {
        static const float expected[] = {2.0f, 1.0f, 2.0f, 1.0f};
        (void)n64c_fpu_set_control(mode | 0x00000c00u);
        volatile float input = 1.5f;
        volatile float rounded = nearbyintf(input);
        CHECK(rounded == expected[mode]);
        CHECK(n64c_fpu_get_control() == (mode | 0x00000c00u));
        check_hw_traps_masked();
    }

    /* Hardware FTZ/DAZ works under soft traps. */
    (void)n64c_fpu_set_control(0x01000c00u);
    volatile float one = 1.0f, tiny = 1.0e-40f, left = 1.0e-30f, right = 1.0e-10f;
    volatile float input_flushed = tiny * one;
    volatile float output_flushed = left * right;
    CHECK(input_flushed == 0.0f && output_flushed == 0.0f);
    check_hw_traps_masked();
    CHECK(n64c_fpu_get_control() == 0x01000c00u);

    (void)n64c_fpu_set_control(0x00000c00u);
    volatile float input_denorm = tiny * one;
    CHECK(input_denorm != 0.0f);
    check_hw_traps_masked();
    CHECK(n64c_fpu_get_control() == 0x00000c00u);

    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    (void)n64c_fpu_set_control(0);
}

static void test_mask_restore_and_reset(void)
{
    CHECK(fesetenv(FE_DFL_ENV) == 0);
    n64c_fpu_thread_start();
    (void)n64c_fpu_set_control(0x01000c01u);

    int saved = n64c_fp_traps_mask();
    check_hw_traps_masked();
    volatile float zero = 0.0f;
    volatile float nan_val = zero / zero;
    CHECK(isnan(nan_val));
    /* Simulate host driver changing rounding and FTZ temporarily. */
    _mm_setcsr((_mm_getcsr() & ~((3u << 13) | (1u << 15) | (1u << 6))));
    n64c_fp_traps_restore(saved);
    check_hw_traps_masked();
    CHECK(fetestexcept(FE_ALL_EXCEPT) == 0);
    CHECK(n64c_fpu_get_control() == 0x01000c01u);
    CHECK(fegetround() == FE_TOWARDZERO);
    CHECK((_mm_getcsr() & ((1u << 15) | (1u << 6))) == ((1u << 15) | (1u << 6)));

    /* Full system init + reset clears soft_trap_enables and restores host environment. */
    CHECK(fesetenv(FE_DFL_ENV) == 0);
    n64c_system_reset();
    CHECK(fesetround(FE_DOWNWARD) == 0);
    unsigned host_csr = _mm_getcsr();
    u32 initialized = 0, tv = 0, reset = 0, mem = 0, video = 0, rom = 0;
    u64 rate = 0;
    u8 nmi[64] = {0};
    N64cSystemGlobals globals = {&initialized, &tv, &reset, &mem, &video, &rate, nmi, &rom};
    char rom_path[] = "/tmp/n64c_soft_traps_rom_XXXXXX";
    int rom_fd = mkstemp(rom_path);
    CHECK(rom_fd >= 0);
    const u32 rom_clock = 62500000u;
    u8 rom_bytes[8] = {0, 0, 0, 0, (u8)(rom_clock >> 24), (u8)(rom_clock >> 16), (u8)(rom_clock >> 8), (u8)rom_clock};
    CHECK(write(rom_fd, rom_bytes, sizeof rom_bytes) == (ssize_t)sizeof rom_bytes);
    close(rom_fd);
    CHECK(n64c_pi_open(rom_path));
    unlink(rom_path);
    n64c_system_bind(&globals, 1, 0, 0x800000u);
    n64c_system_initialize();
    CHECK(n64c_fpu_get_control() == 0x01000800u);
    check_hw_traps_masked();
    (void)n64c_fpu_set_control(0x01000f82u);
    CHECK(n64c_fpu_get_control() == 0x01000f82u);
    check_hw_traps_masked();
    n64c_system_reset();
    CHECK(_mm_getcsr() == host_csr);
    CHECK(fegetround() == FE_DOWNWARD);
    CHECK(n64c_fpu_get_control() == 3u);
    check_hw_traps_masked();
    n64c_pi_close();
}

static void test_speculative_divide_and_sticky_flags(void)
{
    CHECK(fesetenv(FE_DFL_ENV) == 0);
    n64c_fpu_thread_start();
    (void)n64c_fpu_set_control(n64c_fpu_get_control() | 0x400u);
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    check_hw_traps_masked();

    /* Speculative divide by zero (10.0f / 0.0f -> FE_DIVBYZERO sticky flag). */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(speculative_ammo_percent(10, 0) == 100.0f);
    CHECK((fetestexcept(FE_DIVBYZERO) & FE_DIVBYZERO) == FE_DIVBYZERO);
    /* Subsequent __osGetFpcCsr / __osSetFpcCsr must not trip FPU-status. */
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    CHECK(n64c_fpu_set_control(0x01000c00u) == 0x01000c00u);
    check_hw_traps_masked();

    /* Speculative 0.0f / 0.0f (-> FE_INVALID sticky flag). */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(speculative_ammo_percent(0, 0) == 100.0f);
    CHECK((fetestexcept(FE_INVALID) & FE_INVALID) == FE_INVALID);
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    CHECK(n64c_fpu_set_control(0x01000c00u) == 0x01000c00u);
    check_hw_traps_masked();

    /* Guarded Nav_SelectPlayerState divide pattern under O2 optimization. */
    CHECK(feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(guarded_ammo_percent(10, 0) == 100.0f);
    CHECK(guarded_ammo_percent(0, 0) == 100.0f);
    CHECK(guarded_ammo_percent(-1, 0) == 100.0f);
    CHECK(guarded_ammo_percent(5, 20) == 25.0f);
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    check_hw_traps_masked();
}

static void test_pthread_isolation(void)
{
    CHECK(fesetenv(FE_DFL_ENV) == 0);
    n64c_fpu_thread_start();
    (void)n64c_fpu_set_control(0x01000c02u);
    pthread_t thread;
    void *result = NULL;
    CHECK(pthread_create(&thread, NULL, worker_thread_mode, NULL) == 0);
    CHECK(pthread_join(thread, &result) == 0 && (uintptr_t)result == 1);
    CHECK(n64c_fpu_get_control() == 0x01000c02u);
    check_hw_traps_masked();
}

static void test_nav_select_player_state(void)
{
    CHECK(fesetenv(FE_DFL_ENV) == 0);
    n64c_fpu_thread_start();
    (void)n64c_fpu_set_control(n64c_fpu_get_control() | 0x400u);
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    check_hw_traps_masked();

    unsigned char *ram = NULL;
#if __SIZEOF_POINTER__ > 4
    N64cMemoryConfig config = {0x400000, 0x1000, 48681812};
    (void)n64c_pi_open("/dev/zero");
    CHECK(n64c_memory_open(&config) != 0);
    ram = n64c_memory_ram(0, config.rdram_bytes);
    CHECK(ram != NULL);
#endif
    CHECK(n64c_test_nav_select_player_state_zero_capacity(ram) == 0);
    CHECK(n64c_fpu_get_control() == 0x01000c00u);
    check_hw_traps_masked();
#if __SIZEOF_POINTER__ > 4
    n64c_memory_close();
    n64c_pi_close();
#endif
}

int main(void)
{
    fenv_t saved;
    CHECK(fegetenv(&saved) == 0);

    test_thread_start_and_256_combinations();

    for (unsigned bit = 0; bit < 32; bit++) {
        if ((1u << bit) & ~0x01000f83u) {
            failure(bit, "boot-missing: system-FPU-unsupported-bits\n");
        }
    }
    failure(33, "boot-missing: system-FPU-flush-mismatch\n");
    failure(34, "boot-missing: system-FPU-rounding-mismatch\n");
    failure(35, "boot-missing: system-FPU-trap-mismatch\n");
    failure(36, "boot-missing: system-FPU-trap-mismatch\n");

    test_mask_restore_and_reset();
    test_pthread_isolation();
    test_speculative_divide_and_sticky_flags();
    test_nav_select_player_state();

    n64c_system_reset();
    CHECK(fesetenv(&saved) == 0);
    printf("FPU soft traps checks=%u; control combinations=256\n", checks);
    return 0;
}
