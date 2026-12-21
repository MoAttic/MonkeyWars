/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies MonkeyWars startup adopts shimmy_runtime's generic portable CPU/worker budget API
 * across low-end Linux cgroup caps, Windows Job Object caps, and unconstrained hardware,
 * without touching any Linux-only cgroup files directly inside MonkeyWars. */
#include "sys/sys_cpu_budget.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks = 0;

static void check_impl(bool cond, const char *expr, int line) {
    ++g_checks;
    if (!cond) {
        fprintf(stderr, "FAIL line %d: %s\n", line, expr);
        exit(1);
    }
}

#define CHECK(cond) check_impl((cond), #cond, __LINE__)

typedef struct {
    char name[64];
    char value[64];
} FakeEnvEntry;

typedef struct {
    FakeEnvEntry entries[16];
    size_t count;
} FakeEnv;

static const char *fake_env_get(const char *name, void *userdata) {
    const FakeEnv *env = userdata;
    for (size_t i = 0; i < env->count; ++i) {
        if (strcmp(env->entries[i].name, name) == 0)
            return env->entries[i].value;
    }
    return NULL;
}

static bool fake_env_set(const char *name, const char *value, void *userdata) {
    FakeEnv *env = userdata;
    for (size_t i = 0; i < env->count; ++i) {
        if (strcmp(env->entries[i].name, name) == 0) {
            snprintf(env->entries[i].value, sizeof env->entries[i].value, "%s", value);
            return true;
        }
    }
    if (env->count >= sizeof env->entries / sizeof env->entries[0])
        return false;
    snprintf(env->entries[env->count].name, sizeof env->entries[env->count].name, "%s", name);
    snprintf(env->entries[env->count].value, sizeof env->entries[env->count].value, "%s", value);
    env->count++;
    return true;
}

static void test_live_probe(void) {
    ShimmyCpuBudget budget;
    memset(&budget, 0, sizeof budget);
    shimmy_runtime_probe_cpu_budget(&budget);
    CHECK(budget.online_cpus >= 1.0);
    CHECK(budget.effective_cpus > 0.0);
    CHECK(budget.recommended_workers >= 1);
}

static void test_low_end_fractional_budget(void) {
    /* 0.25 core throttled container or zero2w-class hardware. */
    double cgroup_cap = 0.0;
    CHECK(shimmy_runtime_parse_cgroup_v2_cpu_max("25000 100000\n", &cgroup_cap));
    CHECK(cgroup_cap > 0.24 && cgroup_cap < 0.26);

    ShimmyCpuBudget budget;
    shimmy_runtime_compute_cpu_budget(4.0, 0.0, cgroup_cap, &budget);
    CHECK(budget.is_low_end);
    CHECK(budget.effective_cpus > 0.24 && budget.effective_cpus < 0.26);
    CHECK(budget.recommended_workers == 1);

    FakeEnv env;
    memset(&env, 0, sizeof env);
    const int applied = Sys_ApplyCpuBudgetHintsWith(&budget, fake_env_get, fake_env_set, &env);
    CHECK(applied == 5);
    CHECK(fake_env_get("LP_NUM_THREADS", &env) != NULL && strcmp(fake_env_get("LP_NUM_THREADS", &env), "1") == 0);
    CHECK(fake_env_get("MESA_GLTHREAD", &env) != NULL && strcmp(fake_env_get("MESA_GLTHREAD", &env), "false") == 0);
    CHECK(fake_env_get("OMP_NUM_THREADS", &env) != NULL && strcmp(fake_env_get("OMP_NUM_THREADS", &env), "1") == 0);
}

static void test_preserves_user_env_overrides(void) {
    ShimmyCpuBudget budget;
    shimmy_runtime_compute_cpu_budget(2.0, 1.0, 0.0, &budget);
    CHECK(budget.is_low_end);
    CHECK(budget.recommended_workers == 1);

    FakeEnv env;
    memset(&env, 0, sizeof env);
    CHECK(fake_env_set("LP_NUM_THREADS", "3", &env));
    const int applied = Sys_ApplyCpuBudgetHintsWith(&budget, fake_env_get, fake_env_set, &env);
    CHECK(applied == 4);
    CHECK(strcmp(fake_env_get("LP_NUM_THREADS", &env), "3") == 0);
    CHECK(strcmp(fake_env_get("MESA_GLTHREAD", &env), "false") == 0);
}

static void test_win32_job_object_budget(void) {
    /* Windows Job Object hard cap at 25% of an 8-core host -> 2.0 effective CPUs (low-end threshold). */
    double win_cap = 0.0;
    CHECK(shimmy_runtime_parse_win32_cpu_rate_control(
        SHIMMY_WIN32_JOB_CPU_RATE_ENABLE | SHIMMY_WIN32_JOB_CPU_RATE_HARD_CAP, 2500u, 0u, 8.0, &win_cap));
    CHECK(win_cap > 1.99 && win_cap < 2.01);

    ShimmyCpuBudget budget;
    shimmy_runtime_compute_cpu_budget(8.0, 0.0, win_cap, &budget);
    CHECK(budget.is_low_end);
    CHECK(budget.recommended_workers == 1);

    FakeEnv env;
    memset(&env, 0, sizeof env);
    CHECK(Sys_ApplyCpuBudgetHintsWith(&budget, fake_env_get, fake_env_set, &env) == 5);
    CHECK(strcmp(fake_env_get("LP_NUM_THREADS", &env), "1") == 0);
}

static void test_high_core_leaves_env_untouched(void) {
    ShimmyCpuBudget budget;
    shimmy_runtime_compute_cpu_budget(8.0, 0.0, 0.0, &budget);
    CHECK(!budget.is_low_end);
    CHECK(budget.recommended_workers == 7);

    FakeEnv env;
    memset(&env, 0, sizeof env);
    CHECK(Sys_ApplyCpuBudgetHintsWith(&budget, fake_env_get, fake_env_set, &env) == 0);
    CHECK(fake_env_get("LP_NUM_THREADS", &env) == NULL);
    CHECK(fake_env_get("MESA_GLTHREAD", &env) == NULL);
}

static char *read_repo_file(const char *repo_root, const char *relative) {
    char path[1024];
    (void)snprintf(path, sizeof path, "%s/%s", repo_root, relative);
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "missing %s\n", relative);
        CHECK(false);
        return NULL;
    }
    char *buf = NULL;
    size_t len = 0, cap = 0;
    for (int c; (c = fgetc(f)) != EOF;) {
        if (len + 2 > cap) {
            cap = cap ? cap * 2 : 4096;
            char *grown = realloc(buf, cap);
            CHECK(grown != NULL);
            buf = grown;
        }
        buf[len++] = (char)c;
    }
    fclose(f);
    if (!buf)
        buf = calloc(1, 1);
    else
        buf[len] = '\0';
    CHECK(buf != NULL);
    return buf;
}

static void check_no_linux_cgroup_code(const char *repo_root, const char *relative) {
    char *text = read_repo_file(repo_root, relative);
    static const char *const banned[] = {
        "/sys/fs/cgroup",
        "/proc/self/cgroup",
        "cpu.max",
        "cfs_quota_us",
        "cfs_period_us",
        "LP_NUM_THREADS",
    };
    for (size_t i = 0; i < sizeof banned / sizeof banned[0]; ++i) {
        if (strstr(text, banned[i]) != NULL)
            fprintf(stderr, "forbidden platform-specific budget token in %s: %s\n", relative, banned[i]);
        CHECK(strstr(text, banned[i]) == NULL);
    }
    free(text);
}

static void test_source_invariants(const char *repo_root) {
    /* 1. Adapter delegates purely to shimmy_runtime with zero direct OS/cgroup code. */
    char *adapter = read_repo_file(repo_root, "code/sys/sys_cpu_budget.c");
    CHECK(strstr(adapter, "shimmy_runtime_probe_cpu_budget(") != NULL);
    CHECK(strstr(adapter, "shimmy_runtime_apply_low_end_env_hints(") != NULL);
    CHECK(strstr(adapter, "shimmy_runtime_apply_low_end_env_hints_with(") != NULL);
    free(adapter);

    /* 2. Desktop/Android game entry applies CPU budget hints early in main before SDL/GL/Mesa init. */
    char *entry = read_repo_file(repo_root, "code/sys/sys_game_entry.c");
    const char *proc_start = strstr(entry, "n64c_host_process_start(argc, argv)");
    const char *budget_call = strstr(entry, "Sys_ApplyCpuBudgetHints(NULL)");
    const char *entry_call = strstr(entry, "entry_main(rest_argc, rest, &runline)");
    const char *sdl_events = strstr(entry, "SDL_InitSubSystem(SDL_INIT_EVENTS)");
    CHECK(proc_start && budget_call && entry_call && sdl_events);
    CHECK(proc_start < budget_call && budget_call < entry_call && entry_call < sdl_events);
    free(entry);

    /* 3. Engine platform Sys_Init applies CPU budget hints before SDL_Init. */
    char *core = read_repo_file(repo_root, "code/sys/sys_core.c");
    const char *core_budget = strstr(core, "Sys_ApplyCpuBudgetHints(NULL)");
    const char *core_sdl = strstr(core, "SDL_Init(flags)");
    CHECK(core_budget && core_sdl && core_budget < core_sdl);
    free(core);

    /* 4. Zero Linux-only cgroup reads or hardcoded LP_NUM_THREADS hacks inside MonkeyWars. */
    static const char *const checked_files[] = {
        "code/sys/sys_cpu_budget.c",
        "code/sys/sys_core.c",
        "code/sys/sys_game_entry.c",
        "code/sys/android/android_game.c",
        "shim/boot/game_main.c",
        "shim/os/os_posix_proc.c",
        "shim/os/os_win32_proc.c",
    };
    for (size_t i = 0; i < sizeof checked_files / sizeof checked_files[0]; ++i)
        check_no_linux_cgroup_code(repo_root, checked_files[i]);
}

int main(int argc, char **argv) {
    const char *repo_root = (argc >= 2) ? argv[1] : ".";
    test_live_probe();
    test_low_end_fractional_budget();
    test_preserves_user_env_overrides();
    test_win32_job_object_budget();
    test_high_core_leaves_env_untouched();
    test_source_invariants(repo_root);
    printf("test_cpu_budget: %d checks passed\n", g_checks);
    return 0;
}
